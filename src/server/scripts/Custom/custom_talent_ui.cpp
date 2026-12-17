/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: Class Advancement window bridge (classless-ui U2, .agents/plans/classless-ui/classless-ui.PLAN.md section 5).
//
// The client's talent window (patch-X) reads and learns talents through addon messages under the "CTAL" prefix
// instead of the stock talent Lua API, which only knows the player's own class (the Hero class will need every tab).
//
// Client -> server: SendAddonMessage("CTAL", body, "WHISPER", UnitName("player")). The whisper to self is caught in
// OnPlayerCanUseChat and swallowed, so it never reaches real chat.
// Server -> client: a LANG_ADDON whisper from the player to the player, "CTAL\t<body>", read from CHAT_MSG_ADDON.
//
//   C->S HELLO                                   -> CFG, OPT, then ST
//   C->S GET                                     -> ST
//   C->S LEARN;<part>/<parts>;<entry>,...        entry: <talentId>:<rank> (raise to rank, or stage a talent ability
//                                                with rank 1) or -<talentId>:<rank> (H6: lower to rank, 0 = unlearn)
//                                                -> (after the last part) LR, then SMSG_TALENTS_INFO, then ST
//   S->C CFG;<classes>;<rowGate>;<group>/<groups>
//                                                classes: the class token, all ten for a Hero or with the GM
//                                                toggle; rowGate: points per row, 5 (a Hero: 2)
//   S->C OPT;<unlearn>                           H6: 1 when the plan may lower learned ranks (210B: the Classless
//                                                realm), else 0. A separate message: older clients ignore it
//   S->C ST;<part>/<parts>;<talentId>:<rank>,...  learned talents of the active group, rank 1-based
//   S->C LR;<code>;<talentId>;<learnedCount>[;<detail>]
//
// LR codes: 0 OK, 1 not enough points, 2 other class's tree, 3 row gate, 4 DependsOn not met, 5 unknown talent or
// rank (also a refusal LearnTalent made that the checks here did not predict, e.g. a script veto), 6 busy or rate
// limited, 7 malformed, 8 every entry was already at or above its rank (nothing to do), 9 a talent ability: a human
// Hero buys it with ability points over CABL, never with a talent point (classless-ui H3, ruling 120).
// H6 codes carry a detail field (older clients never get them: they send no removal and no ability entry): 10 a
// removal where unlearning is off (detail 0), 11 a removal would cost a higher row its row gate (detail: that
// talent), 12 another held talent depends on it (detail: that talent), 13 a bought talent ability would lose its tree
// threshold (detail: the ability's talent), 14 a staged talent ability refused (detail: the CABL AR code, 15 = its
// tree is short of the threshold even with the plan), 15 the removal cannot run now (detail: the CBLD code of an edit,
// CustomSavedBuilds::CheckRespec: combat, dead, a boss down, casting, ...), 16 something refused while the plan ran
// and every change it made was taken back (detail 0), 17 a plan with a removal where a kept talent no longer fits
// today's data (row, prerequisite, rank, class tree, now a talent ability; the talent named): it would be lost in the
// relearn, so the player resets the build instead, 18 the plan failed and the rollback could not restore everything
// (detail: the talent points and purchases lost, logged as an error).
//
// Classless UI H6 (.agents/plans/classless-ui/classless-ui.H6-POLISH.md). On the Classless realm and for every Hero a
// plan is judged whole before anything is applied (TalentPlan.h): talent abilities in the plan (209A: staged points
// count toward the threshold), single-rank removals (210B Classless realm only, 211A refused while something needs the
// point, 212A additions and removals in one Learn). It then applies through CustomSavedBuilds::ApplyTalentChange, the
// talent steps of a saved build load: with a removal, resetTalents and the plan's ranks learned back (stock removal
// for every talent spell, multi-rank talents end one rank lower); then the staged abilities are bought. All or
// nothing: anything refused on the way (a script veto the checks did not predict) restores the talents held before
// (only when they changed), takes back the abilities this plan bought and buys back what they replaced (147A).
// Elsewhere (Classic stock classes) LEARN runs as before.
//
// classless-ui H3: OnPlayerCanLearnTalent refuses that talent point on every path (CTAL, the stock CMSG_LEARN_TALENT
// and preview talents); bots (headless sessions) are exempt (125A). A DependsOn on a talent ability is met when the
// Hero knows the bought ability (Hero::Abilities::KnowsTalentAbility, here and in Player::LearnTalent).
//
// Off the Classless realm, for a stock class, LEARN entries run in the order sent and stop at the first failure (as
// before H6); Player::LearnTalent stays the authority, the checks before it only pick the error code. The first part of
// a LEARN is rate limited (200 ms per player); the later parts are not (the client sends them in one burst) but must
// arrive in order. HELLO and GET are always answered.
//
// All of this runs on the world thread: CMSG_MESSAGECHAT is PROCESS_THREADUNSAFE, and so are commands and logout.

#include "Chat.h"
#include "ChatCommand.h"
#include "Config.h"
#include "DBCStores.h"
#include "HeadlessSession.h"
#include "HeroAbilities.h"
#include "HeroMechanics.h"
#include "HunterMechanics.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellMgr.h"
#include "StringConvert.h"
#include "StringFormat.h"
#include "TalentPlan.h"
#include "Tokenize.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "custom_mystic_enchants.h"
#include "custom_saved_builds.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    std::string const TalentPrefix = "CTAL";

    // The 3.3.5 client caps an addon message near 255 bytes including the prefix and the tab.
    std::size_t constexpr MaxBodySize = 240;

    // A LEARN plan holds at most this many entries over all its parts, in at most this many parts.
    std::size_t constexpr MaxPlanEntries = 255;
    uint32 constexpr MaxPlanParts = 32;

    std::chrono::milliseconds constexpr MinRequestInterval{ 200 };

    enum LearnResult : uint32
    {
        LEARN_RESULT_OK              = 0,
        LEARN_RESULT_NO_POINTS       = 1,
        LEARN_RESULT_OTHER_CLASS     = 2,
        LEARN_RESULT_ROW_GATE        = 3,
        LEARN_RESULT_DEPENDS_ON      = 4,
        LEARN_RESULT_UNKNOWN         = 5,
        LEARN_RESULT_BUSY            = 6,
        LEARN_RESULT_MALFORMED       = 7,
        LEARN_RESULT_ALREADY_KNOWN   = 8,
        LEARN_RESULT_ABILITY_TALENT  = 9,
        // H6 (TalentPlan::Code 10-14 are the same numbers)
        LEARN_RESULT_UNLEARN_OFF     = 10,
        LEARN_RESULT_ABILITY_REFUSED = 14,
        LEARN_RESULT_UNLEARN_STATE   = 15,
        LEARN_RESULT_ROLLED_BACK     = 16,
        LEARN_RESULT_STALE           = 17,  // a kept talent no longer fits today's data: reset the build instead
        LEARN_RESULT_ROLLBACK_FAILED = 18   // detail: talent points and purchases that could not be restored
    };

    // TalentPlan::Code values are sent as LR codes as they are.
    static_assert(uint32(TalentPlan::Code::NoPoints) == LEARN_RESULT_NO_POINTS);
    static_assert(uint32(TalentPlan::Code::RowGate) == LEARN_RESULT_ROW_GATE);
    static_assert(uint32(TalentPlan::Code::DependsOn) == LEARN_RESULT_DEPENDS_ON);
    static_assert(uint32(TalentPlan::Code::Unknown) == LEARN_RESULT_UNKNOWN);
    static_assert(uint32(TalentPlan::Code::AlreadyKnown) == LEARN_RESULT_ALREADY_KNOWN);
    static_assert(uint32(TalentPlan::Code::UnlearnRealm) == LEARN_RESULT_UNLEARN_OFF);
    static_assert(uint32(TalentPlan::Code::UnlearnRowGate) == 11 && uint32(TalentPlan::Code::UnlearnDepends) == 12 &&
        uint32(TalentPlan::Code::UnlearnThreshold) == 13);
    static_assert(uint32(TalentPlan::Code::AbilityThreshold) == LEARN_RESULT_ABILITY_REFUSED);
    static_assert(uint32(TalentPlan::Code::Stale) == LEARN_RESULT_STALE);

    // Client class tokens in the order CFG lists them for a Hero or with the GM toggle on.
    std::array<std::pair<uint8, char const*>, 10> constexpr ClassTokens =
    { {
        { CLASS_WARRIOR,      "WARRIOR"     },
        { CLASS_PALADIN,      "PALADIN"     },
        { CLASS_HUNTER,       "HUNTER"      },
        { CLASS_ROGUE,        "ROGUE"       },
        { CLASS_PRIEST,       "PRIEST"      },
        { CLASS_DEATH_KNIGHT, "DEATHKNIGHT" },
        { CLASS_SHAMAN,       "SHAMAN"      },
        { CLASS_MAGE,         "MAGE"        },
        { CLASS_WARLOCK,      "WARLOCK"     },
        { CLASS_DRUID,        "DRUID"       },
    } };

    struct PlanEntry
    {
        uint32 talentId;
        uint32 rank;            // 1-based target rank (a removal: the rank left, 0 = unlearned)
        bool removal = false;   // H6: "-<talentId>:<rank>"
    };

    struct TalentUIState
    {
        std::chrono::steady_clock::time_point lastRequest{};
        bool allClasses = false;    // GM toggle: CFG lists all ten classes
        bool learning = false;      // a LEARN is executing
        uint32 planParts = 0;       // parts of the buffered plan, 0 = no plan buffered
        uint32 nextPart = 0;        // next part expected
        uint32 discardParts = 0;    // remaining parts of a dropped plan, swallowed silently
        std::vector<PlanEntry> plan;

        void ResetPlan()
        {
            planParts = 0;
            nextPart = 0;
            plan.clear();
            plan.shrink_to_fit();
        }
    };

    struct
    {
        bool enabled = true;
    } Settings;

    std::unordered_map<ObjectGuid, TalentUIState> States;

    void SendTalentMessage(Player* player, std::string const& body)
    {
        WorldSession* session = player->GetSession();
        if (!session || session->IsSocketClosed())
            return;

        WorldPacket data;
        ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player, TalentPrefix + '\t' + body);
        player->SendDirectMessage(&data);
    }

    void SendLearnResult(Player* player, uint32 code, uint32 talentId, uint32 learnedCount)
    {
        SendTalentMessage(player, Acore::StringFormat("LR;{};{};{}", code, talentId, learnedCount));
    }

    // H6 codes (10 and up) carry a detail field; the pre-H6 codes never do, so an older client still reads them.
    void SendLearnResult(Player* player, uint32 code, uint32 talentId, uint32 learnedCount, uint32 detail)
    {
        SendTalentMessage(player, Acore::StringFormat("LR;{};{};{};{}", code, talentId, learnedCount, detail));
    }

    // 210B: single-rank removals on the Classless realm only, for a player with a client (bots never use them).
    bool MayUnlearn(Player* player)
    {
        return Hunter::IsClasslessRealm() && !IsHeadlessSession(player->GetSession());
    }

    bool AcceptRequest(TalentUIState& state)
    {
        auto const now = std::chrono::steady_clock::now();
        if (state.lastRequest.time_since_epoch().count() && now - state.lastRequest < MinRequestInterval)
            return false;

        state.lastRequest = now;
        return true;
    }

    char const* ClassToken(uint8 classId)
    {
        for (auto const& [id, token] : ClassTokens)
            if (id == classId)
                return token;
        return nullptr;
    }

    std::string BuildCfgBody(Player* player, bool allClasses)
    {
        std::string classes;
        if (allClasses || Hero::IsHero(player)) // classless-ui H1: a Hero sees every class's trees
        {
            for (auto const& [id, token] : ClassTokens)
            {
                if (!classes.empty())
                    classes += ',';
                classes += token;
            }
        }
        else if (char const* token = ClassToken(player->getClass()))
            classes = token;

        return Acore::StringFormat("CFG;{};{};{}/{}", classes, Hero::TalentRowGate(player),
            uint32(player->GetActiveSpec()) + 1, uint32(player->GetSpecsCount()));
    }

    // Learned talents of the active group, the way Player::BuildPlayerTalentsInfoData walks the talent map. Keyed by
    // talent id, lowest rank kept (the rank Player::LearnTalent and CurrentTalentRank read), so each talent appears
    // once and in id order.
    std::map<uint32, uint32> CollectActiveTalents(Player* player)
    {
        std::map<uint32, uint32> talents;
        uint8 const spec = player->GetActiveSpec();
        for (auto const& [spellId, talent] : player->GetTalentMap())
        {
            if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->IsInSpec(spec))
                continue;

            TalentSpellPos const* talentPos = GetTalentSpellPos(spellId);
            if (!talentPos)
                continue;

            uint32 const rank = uint32(talentPos->rank) + 1;
            auto [itr, inserted] = talents.try_emplace(talentPos->talent_id, rank);
            if (!inserted)
                itr->second = std::min(itr->second, rank);
        }
        return talents;
    }

    std::vector<std::string> BuildStBodies(Player* player)
    {
        // "ST;" + "<part>/<parts>;" with up to three digits each.
        std::size_t constexpr HeaderReserve = 3 + 3 + 1 + 3 + 1;

        std::vector<std::string> payloads(1);
        for (auto const& [talentId, rank] : CollectActiveTalents(player))
        {
            std::string const item = Acore::StringFormat("{}:{}", talentId, rank);
            std::string& current = payloads.back();
            if (!current.empty() && HeaderReserve + current.size() + 1 + item.size() > MaxBodySize)
                payloads.emplace_back(item);
            else
            {
                if (!current.empty())
                    current += ',';
                current += item;
            }
        }

        std::vector<std::string> bodies;
        bodies.reserve(payloads.size());
        for (std::size_t i = 0; i < payloads.size(); ++i)
            bodies.push_back(Acore::StringFormat("ST;{}/{};{}", i + 1, payloads.size(), payloads[i]));
        return bodies;
    }

    void SendTalentState(Player* player)
    {
        for (std::string const& body : BuildStBodies(player))
            SendTalentMessage(player, body);
    }

    uint32 CurrentTalentRank(Player* player, TalentEntry const* talentInfo)
    {
        for (uint8 rank = 0; rank < MAX_TALENT_RANK; ++rank)
            if (talentInfo->RankID[rank] && player->HasTalent(talentInfo->RankID[rank], player->GetActiveSpec()))
                return rank + 1;
        return 0;
    }

    // The reason Player::LearnTalent would refuse this entry, in the order the handoff ranks them, or OK. Mirrors its
    // checks only to pick an error code.
    uint32 DiagnoseLearn(Player* player, TalentEntry const* talentInfo, uint32 rank, uint32 currentRank)
    {
        if (!talentInfo || rank < 1 || rank > MAX_TALENT_RANK)
            return LEARN_RESULT_UNKNOWN;

        uint32 const spellId = talentInfo->RankID[rank - 1];
        SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
        // LearnTalent spends the points before addTalent rejects an invalid spell, so refuse it here first.
        if (!spellInfo || !SpellMgr::IsSpellValid(spellInfo))
            return LEARN_RESULT_UNKNOWN;

        TalentTabEntry const* talentTabInfo = sTalentTabStore.LookupEntry(talentInfo->TalentTab);
        if (!talentTabInfo)
            return LEARN_RESULT_UNKNOWN;

        // Classless Hero HC10 (ruling 77B): a Hero may learn talents in any stock class's trees, as LearnTalent does.
        if ((player->getClassMask() & talentTabInfo->ClassMask) == 0 && !Hero::MayLearnTalentTab(player, talentTabInfo))
            return LEARN_RESULT_OTHER_CLASS;

        // classless-ui H3 (120): a human Hero buys a talent ability with ability points
        if (Hero::Abilities::RefusesTalentPoint(player, talentInfo->TalentID))
            return LEARN_RESULT_ABILITY_TALENT;

        if (player->GetFreeTalentPoints() < rank - currentRank)
            return LEARN_RESULT_NO_POINTS;

        if (talentInfo->DependsOn > 0)
        {
            if (TalentEntry const* depTalentInfo = sTalentStore.LookupEntry(talentInfo->DependsOn))
            {
                bool hasEnoughRank = false;
                for (uint8 depRank = talentInfo->DependsOnRank; depRank < MAX_TALENT_RANK; ++depRank)
                {
                    if (depTalentInfo->RankID[depRank] &&
                        player->HasTalent(depTalentInfo->RankID[depRank], player->GetActiveSpec()))
                    {
                        hasEnoughRank = true;
                        break;
                    }
                }

                // classless-ui H3: a talent ability bought with ability points meets it (as in Player::LearnTalent)
                hasEnoughRank = hasEnoughRank || Hero::Abilities::KnowsTalentAbility(player, talentInfo->DependsOn);
                if (!hasEnoughRank)
                    return LEARN_RESULT_DEPENDS_ON;
            }
        }

        if (talentInfo->Row > 0)
        {
            uint32 spentPoints = 0;
            uint8 const spec = player->GetActiveSpec();
            for (auto const& [spellIdInMap, talent] : player->GetTalentMap())
            {
                if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->IsInSpec(spec))
                    continue;

                if (TalentSpellPos const* talentPos = GetTalentSpellPos(spellIdInMap))
                    if (TalentEntry const* itrTalentInfo = sTalentStore.LookupEntry(talentPos->talent_id))
                        if (itrTalentInfo->TalentTab == talentInfo->TalentTab)
                            spentPoints += talentPos->rank + 1;
            }

            if (spentPoints < talentInfo->Row * Hero::TalentRowGate(player)) // the Hero's 2N gate (classless-ui H1)
                return LEARN_RESULT_ROW_GATE;
        }

        return LEARN_RESULT_OK;
    }

    void ExecuteStockPlan(Player* player, std::vector<PlanEntry> const& plan)
    {
        // H6: a removal is never sent where OPT said 0; refused whole, nothing applied.
        for (PlanEntry const& entry : plan)
        {
            if (entry.removal)
            {
                SendLearnResult(player, LEARN_RESULT_UNLEARN_OFF, entry.talentId, 0, 0);
                player->SendTalentsInfoData(false);
                SendTalentState(player);
                return;
            }
        }

        uint32 learnedCount = 0;
        uint32 skippedCount = 0;
        uint32 failCode = LEARN_RESULT_OK;
        uint32 failTalentId = 0;

        for (PlanEntry const& entry : plan)
        {
            TalentEntry const* talentInfo = sTalentStore.LookupEntry(entry.talentId);
            uint32 const currentRank = talentInfo ? CurrentTalentRank(player, talentInfo) : 0;

            // Already at or above the target: skipped, the plan goes on.
            if (talentInfo && entry.rank >= 1 && entry.rank <= MAX_TALENT_RANK && currentRank >= entry.rank)
            {
                ++skippedCount;
                continue;
            }

            uint32 code = DiagnoseLearn(player, talentInfo, entry.rank, currentRank);
            if (code == LEARN_RESULT_OK)
            {
                player->LearnTalent(entry.talentId, entry.rank - 1);
                if (CurrentTalentRank(player, talentInfo) != entry.rank)
                    code = LEARN_RESULT_UNKNOWN;
            }

            if (code != LEARN_RESULT_OK)
            {
                failCode = code;
                failTalentId = entry.talentId;
                break;
            }

            ++learnedCount;
        }

        if (failCode == LEARN_RESULT_OK)
        {
            uint32 const lastTalentId = plan.empty() ? 0 : plan.back().talentId;
            if (!learnedCount && skippedCount)
                SendLearnResult(player, LEARN_RESULT_ALREADY_KNOWN, lastTalentId, 0);
            else
                SendLearnResult(player, LEARN_RESULT_OK, lastTalentId, learnedCount);
        }
        else
            SendLearnResult(player, failCode, failTalentId, learnedCount);

        player->SendTalentsInfoData(false);
        SendTalentState(player);
    }

    // ---- H6: the whole plan (Classless realm, every Hero) ----

    uint32 MaxRankOf(TalentEntry const* talentInfo)
    {
        uint32 maxRank = 0;
        for (uint8 rank = 0; rank < MAX_TALENT_RANK; ++rank)
            if (talentInfo->RankID[rank])
                maxRank = rank + 1;

        return maxRank;
    }

    std::optional<TalentPlan::Talent> PlanTalent(Player* player, uint32 talentId)
    {
        TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentId);
        if (!talentInfo)
            return std::nullopt;

        TalentPlan::Talent talent;
        talent.id = talentId;
        talent.tab = talentInfo->TalentTab;
        talent.row = talentInfo->Row;
        talent.maxRank = MaxRankOf(talentInfo);
        talent.dependsOn = talentInfo->DependsOn;
        talent.dependsOnRank = talentInfo->DependsOn ? talentInfo->DependsOnRank + 1 : 0;
        talent.ability = Hero::Abilities::RefusesTalentPoint(player, talentId);
        return talent;
    }

    // The talents whose bought ability the active group owns (a human Hero's; nobody else buys them).
    std::set<uint32> OwnedTalentAbilities(Player* player)
    {
        std::set<uint32> owned;
        for (Hero::Abilities::Ability const& row : Hero::Abilities::GetTable())
            if (row.kind == Hero::Abilities::Kind::Talent && row.talent && !owned.contains(row.talent) &&
                Hero::Abilities::RefusesTalentPoint(player, row.talent) &&
                Hero::Abilities::KnowsTalentAbility(player, row.talent))
                owned.insert(row.talent);

        return owned;
    }

    // The member spell a staged talent ability is bought through: its first row this race may have (LearnAbility of
    // any member buys the whole purchase). 0 when none fits.
    uint32 AbilitySpellOf(Player* player, uint32 talentId)
    {
        for (Hero::Abilities::Ability const* row : Hero::Abilities::TalentRows(talentId))
            if (!row->raceMask || (row->raceMask & player->getRaceMask()))
                return row->spell;

        return 0;
    }

    uint32 TreePointsOf(std::map<uint32, uint32> const& ranks, uint32 talentTab)
    {
        uint32 points = 0;
        for (auto const& [talentId, rank] : ranks)
            if (TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentId))
                if (talentInfo->TalentTab == talentTab)
                    points += rank;

        return points;
    }

    std::vector<SavedBuilds::TalentRank> ToTalentRanks(std::map<uint32, uint32> const& ranks)
    {
        std::vector<SavedBuilds::TalentRank> talents;
        for (auto const& [talentId, rank] : ranks)
            talents.push_back({ talentId, rank });

        return talents;
    }

    void FinishPlan(Player* player)
    {
        player->SendTalentsInfoData(false);
        SendTalentState(player);
    }

    // The checks TalentPlan cannot make, per entry that raises a talent: its class tree and its rank spell, as
    // DiagnoseLearn makes them. OK, or the code and the talent.
    std::pair<uint32, uint32> CheckEntries(Player* player, std::vector<PlanEntry> const& plan)
    {
        for (PlanEntry const& entry : plan)
        {
            if (entry.removal)
                continue;

            TalentEntry const* talentInfo = sTalentStore.LookupEntry(entry.talentId);
            TalentTabEntry const* talentTabInfo = talentInfo ? sTalentTabStore.LookupEntry(talentInfo->TalentTab) :
                nullptr;
            if (!talentTabInfo)
                return { LEARN_RESULT_UNKNOWN, entry.talentId };

            if ((player->getClassMask() & talentTabInfo->ClassMask) == 0 &&
                !Hero::MayLearnTalentTab(player, talentTabInfo))
                return { LEARN_RESULT_OTHER_CLASS, entry.talentId };

            if (Hero::Abilities::RefusesTalentPoint(player, entry.talentId) || entry.rank < 1 ||
                entry.rank > MAX_TALENT_RANK)
                continue;

            uint32 const spellId = talentInfo->RankID[entry.rank - 1];
            SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            if (!spellInfo || !SpellMgr::IsSpellValid(spellInfo))
                return { LEARN_RESULT_UNKNOWN, entry.talentId };
        }

        return { LEARN_RESULT_OK, 0 };
    }

    // M1 (H6 review): a removal relearns every kept talent through LearnTalent. The checks TalentPlan cannot make on
    // each of them: its class tree and its rank spell. The first talent that would not come back, else 0.
    uint32 StaleTalent(Player* player, std::map<uint32, uint32> const& ranks)
    {
        for (auto const& [talentId, rank] : ranks)
        {
            TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentId);
            TalentTabEntry const* talentTabInfo = talentInfo ? sTalentTabStore.LookupEntry(talentInfo->TalentTab) :
                nullptr;
            if (!talentTabInfo || rank < 1 || rank > MAX_TALENT_RANK)
                return talentId;

            if ((player->getClassMask() & talentTabInfo->ClassMask) == 0 &&
                !Hero::MayLearnTalentTab(player, talentTabInfo))
                return talentId;

            uint32 const spellId = talentInfo->RankID[rank - 1];
            SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            if (!spellInfo || !SpellMgr::IsSpellValid(spellInfo))
                return talentId;
        }

        return 0;
    }

    // All or nothing (209A) after an apply left something out, which validation should have ruled out: the talents
    // held before come back (only when they changed), then the abilities this plan bought go (after the talents, so
    // no held talent depends on them any more, 146A), then the purchases they replaced (147A) are bought back. If
    // the talents cannot all come back, the more complete of the two talent states stays, it is logged as an error
    // and the client is told what was lost (LR 18).
    void RollBack(Player* player, TalentPlan::State const& state, TalentPlan::Outcome const& outcome,
                  std::vector<uint32> const& purchasesBefore, SavedBuilds::Leftovers const& leftovers)
    {
        LOG_WARN("scripts.custom", "CTAL: {} plan refused while applying ({} talents, {} abilities left), rolling "
            "back", player->GetGUID().ToString(), leftovers.talents.size(), leftovers.purchases.size());

        bool keptPlan = false;
        std::map<uint32, uint32> const applied = CollectActiveTalents(player);
        if (applied != state.ranks)
        {
            SavedBuilds::Leftovers const lost = CustomSavedBuilds::ApplyTalentChange(player,
                ToTalentRanks(state.ranks), {}, true);
            if (!lost.talents.empty() &&
                TalentPlan::Detail::Total(CollectActiveTalents(player)) < TalentPlan::Detail::Total(applied))
            {
                // The old state lost more than the failed plan: the plan's state, as applied, is the more complete.
                CustomSavedBuilds::ApplyTalentChange(player, ToTalentRanks(applied), {}, true);
                keptPlan = true;
            }
        }

        bool abilitiesChanged = false;
        if (!keptPlan)
        {
            for (uint32 talentId : outcome.stagedAbilities)
                if (Hero::Abilities::KnowsTalentAbility(player, talentId))
                {
                    Hero::Abilities::UnlearnAbility(player, AbilitySpellOf(player, talentId));
                    abilitiesChanged = true;
                }
        }

        std::vector<uint32> const owned = Hero::Abilities::PurchaseSpells(player, player->GetActiveSpec());
        uint32 lostPurchases = 0;
        for (uint32 spell : purchasesBefore)
        {
            if (std::find(owned.begin(), owned.end(), spell) != owned.end())
                continue;

            if (Hero::Abilities::LearnAbility(player, spell) == Hero::Abilities::Result::Ok)
                abilitiesChanged = true;
            else
                ++lostPurchases;
        }

        if (abilitiesChanged)
            sScriptMgr->OnPlayerAfterSpecSlotChanged(player, player->GetActiveSpec());

        uint32 const pointsBefore = TalentPlan::Detail::Total(state.ranks);
        uint32 const pointsNow = TalentPlan::Detail::Total(CollectActiveTalents(player));
        uint32 const lostPoints = keptPlan || pointsNow >= pointsBefore ? 0 : pointsBefore - pointsNow;

        uint32 failed = leftovers.talents.empty() ? 0 : leftovers.talents.front().talent;
        if (!failed && !leftovers.purchases.empty())
            if (Hero::Abilities::Ability const* ability = Hero::Abilities::Find(leftovers.purchases.front()))
                failed = ability->talent;

        if (keptPlan || lostPoints || lostPurchases)
        {
            LOG_ERROR("scripts.custom", "CTAL: {} plan rollback incomplete: {} ({} talent points, {} purchases not "
                "restored)", player->GetGUID().ToString(), keptPlan ? "the applied plan kept" : "the old state kept",
                lostPoints, lostPurchases);
            SendLearnResult(player, LEARN_RESULT_ROLLBACK_FAILED, failed, 0, lostPoints + lostPurchases);
        }
        else
            SendLearnResult(player, LEARN_RESULT_ROLLED_BACK, failed, 0, 0);

        FinishPlan(player);
    }

    void ExecuteWholePlan(Player* player, std::vector<PlanEntry> const& plan)
    {
        if (auto const [code, talentId] = CheckEntries(player, plan); code != LEARN_RESULT_OK)
        {
            SendLearnResult(player, code, talentId, 0);
            FinishPlan(player);
            return;
        }

        TalentPlan::State state;
        for (auto const& [talentId, rank] : CollectActiveTalents(player))
            state.ranks[talentId] = rank;

        state.ownedAbilities = OwnedTalentAbilities(player);
        state.freePoints = player->GetFreeTalentPoints();
        state.rowGate = Hero::TalentRowGate(player);
        state.mayUnlearn = MayUnlearn(player);

        std::vector<TalentPlan::Change> changes;
        changes.reserve(plan.size());
        for (PlanEntry const& entry : plan)
            changes.push_back({ entry.talentId, entry.rank, entry.removal });

        TalentPlan::Outcome const outcome = TalentPlan::Evaluate(state, changes,
            [player](uint32 talentId) { return PlanTalent(player, talentId); });

        switch (outcome.code)
        {
            case TalentPlan::Code::Ok:
                break;
            case TalentPlan::Code::AbilityThreshold:
                SendLearnResult(player, LEARN_RESULT_ABILITY_REFUSED, outcome.talent, 0,
                    uint32(Hero::Abilities::Result::Threshold));
                FinishPlan(player);
                return;
            case TalentPlan::Code::UnlearnRealm:
            case TalentPlan::Code::UnlearnRowGate:
            case TalentPlan::Code::UnlearnDepends:
            case TalentPlan::Code::UnlearnThreshold:
                SendLearnResult(player, uint32(outcome.code), outcome.talent, 0, outcome.blocker);
                FinishPlan(player);
                return;
            default:
                SendLearnResult(player, uint32(outcome.code), outcome.talent, 0);
                FinishPlan(player);
                return;
        }

        // A removal is a respec of the build on: the edit rules of a saved build (combat, dead, a boss down, casting,
        // ...), and every kept talent must come back through LearnTalent (M1).
        if (!outcome.removed.empty())
        {
            if (SavedBuilds::Code const edit = CustomSavedBuilds::CheckRespec(player); edit != SavedBuilds::Code::Ok)
            {
                SendLearnResult(player, LEARN_RESULT_UNLEARN_STATE, outcome.removed.front(), 0, uint32(edit));
                FinishPlan(player);
                return;
            }

            if (uint32 const stale = StaleTalent(player, outcome.ranks))
            {
                SendLearnResult(player, LEARN_RESULT_STALE, stale, 0);
                FinishPlan(player);
                return;
            }
        }

        // 209A: each staged ability through the CABL rules, its tree counted with the plan's ranks and the ability
        // points of the abilities staged before it spent.
        std::vector<uint32> purchases;
        Hero::Abilities::Points staged;
        for (uint32 talentId : outcome.stagedAbilities)
        {
            uint32 const spell = AbilitySpellOf(player, talentId);
            Hero::Abilities::Ability const* ability = spell ? Hero::Abilities::Find(spell) : nullptr;
            TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentId);
            if (!ability || !talentInfo)
            {
                SendLearnResult(player, LEARN_RESULT_ABILITY_REFUSED, talentId, 0,
                    uint32(spell ? Hero::Abilities::Result::Unknown : Hero::Abilities::Result::Race));
                FinishPlan(player);
                return;
            }

            Hero::Abilities::Context context = Hero::Abilities::MakeContext(player, spell);
            context.requirementsMet = true;     // a purchase brings its requirements, as LearnAbility checks it
            context.treePoints = TreePointsOf(outcome.ranks, talentInfo->TalentTab);
            context.points.spent += staged.spent;
            context.points.flavorSpent += staged.flavorSpent;
            for (uint8 category = 0; category < Hero::Abilities::CATEGORY_COUNT; ++category)
                context.points.byCategory[category] += staged.byCategory[category];

            Hero::Abilities::Result const result = Hero::Abilities::ValidateLearn(spell, ability, context);
            if (result != Hero::Abilities::Result::Ok)
            {
                SendLearnResult(player, LEARN_RESULT_ABILITY_REFUSED, talentId, 0, uint32(result));
                FinishPlan(player);
                return;
            }

            if (ability->category == Hero::Abilities::Category::Flavor)
                staged.flavorSpent += ability->cost;
            else if (ability->category != Hero::Abilities::Category::Free)
            {
                staged.spent += ability->cost;
                staged.byCategory[uint8(ability->category)] += ability->cost;
            }

            purchases.push_back(spell);
        }

        // Apply: with a removal the talents are reset and learned back at the plan's ranks; then the abilities.
        bool const reset = !outcome.removed.empty();
        std::vector<uint32> const purchasesBefore = Hero::Abilities::PurchaseSpells(player, player->GetActiveSpec());
        SavedBuilds::Leftovers const leftovers = CustomSavedBuilds::ApplyTalentChange(player,
            ToTalentRanks(outcome.ranks), purchases, reset);

        if (!leftovers.empty())
        {
            RollBack(player, state, outcome, purchasesBefore, leftovers);
            return;
        }

        uint32 changed = uint32(outcome.removed.size() + outcome.stagedAbilities.size());
        for (auto const& [talentId, rank] : outcome.ranks)
            if (rank > TalentPlan::Detail::RankOf(state.ranks, talentId))
                ++changed;

        SendLearnResult(player, LEARN_RESULT_OK, plan.empty() ? 0 : plan.back().talentId, changed);
        FinishPlan(player);
    }

    void ExecutePlan(Player* player, std::vector<PlanEntry> const& plan)
    {
        if (Hunter::IsClasslessRealm() || Hero::IsHero(player))
            ExecuteWholePlan(player, plan);
        else
            ExecuteStockPlan(player, plan);
    }

    // "<talentId>:<rank>,..." (H6: a removal "-<talentId>:<rank>") appended to `plan`. False on any bad entry or when
    // the plan would exceed its cap.
    bool ParsePlanEntries(std::string_view text, std::vector<PlanEntry>& plan)
    {
        for (std::string_view item : Acore::Tokenize(text, ',', false))
        {
            bool const removal = !item.empty() && item.front() == '-';
            if (removal)
                item.remove_prefix(1);

            std::vector<std::string_view> pair = Acore::Tokenize(item, ':', true);
            if (pair.size() != 2)
                return false;

            Optional<uint32> talentId = Acore::StringTo<uint32>(pair[0]);
            Optional<uint32> rank = Acore::StringTo<uint32>(pair[1]);
            if (!talentId || !rank || plan.size() >= MaxPlanEntries)
                return false;

            plan.push_back({ *talentId, *rank, removal });
        }
        return true;
    }

    // "<part>/<parts>" with 1 <= part <= parts <= MaxPlanParts.
    bool ParsePart(std::string_view text, uint32& part, uint32& parts)
    {
        std::vector<std::string_view> pair = Acore::Tokenize(text, '/', true);
        if (pair.size() != 2)
            return false;

        Optional<uint32> partValue = Acore::StringTo<uint32>(pair[0]);
        Optional<uint32> partsValue = Acore::StringTo<uint32>(pair[1]);
        if (!partValue || !partsValue || *partValue < 1 || *partValue > *partsValue || *partsValue > MaxPlanParts)
            return false;

        part = *partValue;
        parts = *partsValue;
        return true;
    }

    void HandleLearn(Player* player, TalentUIState& state, std::vector<std::string_view> const& fields)
    {
        uint32 part = 0;
        uint32 parts = 0;
        bool const partOk = fields.size() == 3 && ParsePart(fields[1], part, parts);

        // A continuation of a plan already dropped (rate limited or malformed): swallowed, one LR per plan.
        if (partOk && part > 1 && !state.planParts && state.discardParts)
        {
            --state.discardParts;
            return;
        }

        if (!partOk)
        {
            LOG_DEBUG("scripts.custom", "CTAL: malformed LEARN header from {}", player->GetGUID().ToString());
            state.ResetPlan();
            state.discardParts = 0;
            SendLearnResult(player, LEARN_RESULT_MALFORMED, 0, 0);
            return;
        }

        if (part == 1)
        {
            state.ResetPlan();
            state.discardParts = 0;
            if (state.learning || !AcceptRequest(state))
            {
                state.discardParts = parts - 1;
                SendLearnResult(player, LEARN_RESULT_BUSY, 0, 0);
                return;
            }

            state.planParts = parts;
            state.nextPart = 1;
        }

        if (!state.planParts || parts != state.planParts || part != state.nextPart ||
            !ParsePlanEntries(fields[2], state.plan))
        {
            LOG_DEBUG("scripts.custom", "CTAL: malformed or out of order LEARN part {}/{} from {}", part, parts,
                player->GetGUID().ToString());
            // Parts still to come for the plan in progress; a stray part with no plan discards nothing.
            uint32 const discard = state.planParts ? state.planParts - state.nextPart : 0;
            state.ResetPlan();
            state.discardParts = discard;
            SendLearnResult(player, LEARN_RESULT_MALFORMED, 0, 0);
            return;
        }

        if (part < parts)
        {
            ++state.nextPart;
            return;
        }

        std::vector<PlanEntry> plan = std::move(state.plan);
        state.ResetPlan();

        state.learning = true;
        ExecutePlan(player, plan);

        // ExecutePlan cannot log the player out, but look the state up again rather than trust the reference.
        auto itr = States.find(player->GetGUID());
        if (itr != States.end())
            itr->second.learning = false;
    }

    void HandleTalentMessage(Player* player, std::string_view body)
    {
        std::vector<std::string_view> fields = Acore::Tokenize(body, ';', true);
        if (fields.empty())
            return;

        TalentUIState& state = States[player->GetGUID()];
        std::string_view const command = fields[0];
        // HELLO and GET are cheap reads and always answered: a dropped HELLO left a reopened window waiting for a CFG
        // that never came (U2 review M1). Only LEARN is rate-limited.
        if (command == "HELLO")
        {
            SendTalentMessage(player, BuildCfgBody(player, state.allClasses));
            SendTalentMessage(player, Acore::StringFormat("OPT;{}", MayUnlearn(player) ? 1 : 0));
            SendTalentState(player);
        }
        else if (command == "GET")
            SendTalentState(player);
        else if (command == "LEARN")
            HandleLearn(player, state, fields);
        else
            LOG_DEBUG("scripts.custom", "CTAL: unknown message from {}", player->GetGUID().ToString());
    }
}

class Custom_TalentUIConfig : public WorldScript
{
public:
    Custom_TalentUIConfig() : WorldScript("Custom_TalentUIConfig", { WORLDHOOK_ON_AFTER_CONFIG_LOAD }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        Settings.enabled = sConfigMgr->GetOption<bool>("Custom.TalentUI.Enable", true);
    }
};

class Custom_TalentUI : public PlayerScript
{
public:
    Custom_TalentUI() : PlayerScript("Custom_TalentUI",
        { PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_CAN_LEARN_TALENT }) { }

    using PlayerScript::OnPlayerCanUseChat;

    // classless-ui H3 (120): never a talent point on a talent ability for a human Hero, whatever path asks (the
    // window on or off); bots keep buying them with talent points (125A).
    bool OnPlayerCanLearnTalent(Player* player, TalentEntry const* talent, uint32 /*rank*/) override
    {
        return !Hero::Abilities::RefusesTalentPoint(player, talent->TalentID);
    }

    // Every whisper to self under the prefix is swallowed, whether the window is enabled or not.
    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language, std::string& msg, Player* receiver) override
    {
        if (language != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player ||
            msg.compare(0, TalentPrefix.size() + 1, TalentPrefix + '\t') != 0)
            return true;

        if (Settings.enabled)
            HandleTalentMessage(player, std::string_view(msg).substr(TalentPrefix.size() + 1));
        return false;
    }

    void OnPlayerLogout(Player* player) override
    {
        States.erase(player->GetGUID());
    }
};

class Custom_TalentUICommands : public CommandScript
{
public:
    Custom_TalentUICommands() : CommandScript("Custom_TalentUICommands") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable talentUITable =
        {
            { "allclasses", HandleAllClassesCommand, SEC_GAMEMASTER, Console::No }
        };

        static ChatCommandTable commandTable =
        {
            { "talentui", talentUITable }
        };

        return commandTable;
    }

    // Toggles (or sets) whether CFG lists all ten classes for the GM's own session. Not persisted; a stock class
    // learning another class's talents still fails with code 2. A Hero always sees all ten (classless-ui H1).
    static bool HandleAllClassesCommand(ChatHandler* handler, Optional<bool> enable)
    {
        Player* player = handler->GetPlayer();
        if (!player)
            return false;

        TalentUIState& state = States[player->GetGUID()];
        state.allClasses = enable ? *enable : !state.allClasses;
        handler->PSendSysMessage("Talent window all classes: {}. Reopen the window to see the change.{}",
            state.allClasses ? "on" : "off", Hero::IsHero(player) ? " A Hero always sees all ten classes." : "");
        return true;
    }
};

void AddSC_custom_talent_ui()
{
    new Custom_TalentUIConfig();
    new Custom_TalentUI();
    new Custom_TalentUICommands();
}
