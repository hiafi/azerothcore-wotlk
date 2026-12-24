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

// Custom: Class Advancement UI H5, saved builds (.agents/plans/classless-ui/h5-census/H5-BUILD-SPEC.md; rulings
// 151A-161A, decisions 162A-168A, marked `H5 ruling 16xA`). The pure rules are
// SavedBuilds.h; this file is the Player side.
//
// - A player character (never a headless session: bots, sims and drivers keep stock dual spec) has up to 5 named builds
//   in characters.character_saved_build. Exactly one is the build on, and the build on IS the live talent group: its
//   talents, spells, bars, glyphs and focus stay in the stock tables and are kept by the stock saves (155A). The other
//   rows hold their build whole; a row is written when its build is swapped out or created (New = a copy of the live
//   group, 155A).
// - H4 (183A): a build's enchant slots are its row's enchants column. They have no stock table, so the build on's row
//   is their only copy: custom_mystic_enchants.cpp writes it at every slot change (custom_mystic_enchants.h).
// - Swapping: LOAD starts the "Change Build" cast (222210, apps/dbc-tools/source/world/saved_builds.py); the build to
//   load waits in memory. The cast's SpellScript checks again and runs the load: snapshot the build on into its row,
//   clear the live group (bars, glyphs, talents, Hero purchases), learn the target's talents and purchases in a
//   fixpoint loop, then its focus, glyphs (161A, no item used) and bars, then the stock post-swap pass
//   (OnPlayerAfterSpecSlotChanged) and one transaction. A build that cannot load whole is reset (156).
// - Dual spec is retired for players (160B): the trainer options are hidden by conditions (pending world SQL), the dual
//   spec spells are refused to a player caster (CanPrepare), and a character that still has two talent groups (an alt
//   played as a bot) gets its second group converted at login.
//
// The "CBLD" addon protocol (same transport as CTAL / CABL: a whisper to self swallowed in OnPlayerCanUseChat; the
// replies are a LANG_ADDON whisper "CBLD\t<body>"; a body is at most 240 bytes):
//
//   C->S HELLO                      -> CFG, BL, GS*
//   C->S GET                        -> BL, GS*
//   C->S NEW;<name>                 -> BR;NEW;<code>;<id>, BL        a copy of the build on; does not swap
//   C->S RENAME;<id>;<name>         -> BR;RENAME;<code>;<id>, BL
//   C->S DELETE;<id>                -> BR;DELETE;<code>;<id>, BL
//   C->S LOAD;<id>                  -> BR;LOAD;<code>;<id>           0 = the cast started; then LOADED, or BR;LOAD;13
//   C->S GEAR;<id>;<setName>        -> BR;GEAR;<code>;<id>, BL, GS*   an empty setName clears the link
//   C->S RESET;<id>                 -> BR;RESET;<code>;<id>, BL, GS*   H6 (208A): the build on back to zero, at once
//   S->C CFG;<maxBuilds>;<maxNameBytes>;<castMs>
//   S->C BL;<part>/<parts>;<activeId>;<id>:<hasGear>:<name>,...      in saved order
//   S->C GS;<id>;<setName>          one per build with a gear link, the name last
//   S->C LOADED;<id>;<setName>      the load is done: the client equips setName (if any) and refreshes every view
//   S->C RST;<id>;<reason>          156 reset: 1 talent gone or changed, 2 ability gone, 3 cost or cap over budget,
//                                   4 level too low (a system chat line too)
//   S->C GLY;<id>;<glyphId>,...     H5 ruling 166A: the glyphs left out of the load (a chat line too)
//
// BR codes (SavedBuilds::Code): 0 ok, 1 in combat, 2 a boss of this instance is dead, 3 battleground or arena in
// progress, 4 dead, 5 build limit, 6 unknown build, 7 bad name, 8 duplicate name, 9 already the build on, 10 cannot
// delete the build on, 11 the cast could not start, 12 no such equipment set, 13 load interrupted, 14 disabled by
// config, 15 cannot delete the last build, 16 on a flight path or flying (a ground mount is dismounted), 17 the build's
// saved row is damaged, 18 only the build on can be reset (H6), 19 a reset or a talent removal while casting (H6),
// 20 busy (writes 200 ms apart, one load at a time), 21 malformed.
//
// Class Advancement UI H6 (.agents/plans/classless-ui/classless-ui.H6-POLISH.md): RESET (208A) clears what a load
// clears (talents and Hero purchases, every point refunded, the enchant slots, the glyphs) and keeps the stat focus,
// the action bars and the gear link; the edit rules of an enchant slot apply (CheckEdit). The talent window's plan
// (custom_talent_ui.cpp: talent abilities in the plan 209A, single-rank removals 210B-212A) applies through
// CustomSavedBuilds::ApplyTalentChange, the load's own talent steps (custom_saved_builds.h).
//
// All of this runs on the world thread: CMSG_MESSAGECHAT is PROCESS_THREADUNSAFE, spell effects and logout too.

#include "custom_saved_builds.h"
#include "Battleground.h"
#include "Chat.h"
#include "Config.h"
#include "DBCStores.h"
#include "DatabaseEnv.h"
#include "HeadlessSession.h"
#include "HeroAbilities.h"
#include "HeroMechanics.h"
#include "InstanceScript.h"
#include "Log.h"
#include "Map.h"
#include "Pet.h"
#include "Player.h"
#include "SavedBuilds.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "StringFormat.h"
#include "WorldPacket.h"
#include "WorldSession.h"
#include "custom_mystic_enchants.h"
#include <algorithm>
#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace SavedBuilds;

enum SavedBuildSpells : uint32
{
    SPELL_CHANGE_BUILD                  = 222210,   // apps/dbc-tools/source/world/saved_builds.py
    // Stock dual spec (160B: refused to a player caster)
    SPELL_TEACH_SPEC_SWITCHES           = 63680,
    SPELL_LEARN_SECOND_SPEC             = 63624,
    SPELL_ACTIVATE_SECONDARY_SPEC       = 63644,
    SPELL_ACTIVATE_PRIMARY_SPEC         = 63645,
    SPELL_LEARN_ACTIVATE_PRIMARY_SPEC   = 63706,
    SPELL_LEARN_ACTIVATE_SECONDARY_SPEC = 63707,
    // The ActivateSpec sweeps
    SPELL_TITANS_GRIP                   = 46917,
    SPELL_DUAL_WIELD                    = 674,
};

static std::string const BuildPrefix = "CBLD";

// The 3.3.5 client caps an addon message near 255 bytes including the prefix and the tab.
static std::size_t constexpr MaxBodySize = 240;

static std::chrono::milliseconds constexpr MinWriteInterval{ 200 };

// The event group of the cast watch (HeroAbilities.cpp holds 0xB6-0xB8).
static uint8 constexpr WATCH_EVENT_GROUP = 0xB9;

// A converted second talent group is talent group 1.
static uint8 constexpr SECOND_GROUP = 1;

struct PlayerBuilds
{
    std::vector<Build> builds;
    std::chrono::steady_clock::time_point lastWrite{};
    uint8 pending = 0;  // the build the running "Change Build" cast loads, 0 = none
    // Per build on: the buttons its load could not place; merged back into its row when it is swapped out (in memory
    // only, so a logout forgets them).
    std::unordered_map<uint8, std::vector<ActionEntry>> skippedActions;
};

static bool SavedBuildsEnabled = true;

// Human players with their builds read (login or the first CBLD message); erased at logout.
static std::unordered_map<ObjectGuid, PlayerBuilds> States;

static bool IsPlayerWithClient(Player const* player)
{
    return !IsHeadlessSession(player->GetSession());
}

static void SendBuildMessage(Player* player, std::string const& body)
{
    if (!IsPlayerWithClient(player))
        return;

    WorldPacket data;
    ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player, BuildPrefix + '\t' + body);
    player->SendDirectMessage(&data);
}

static void SendResult(Player* player, std::string_view verb, Code code, uint32 id)
{
    SendBuildMessage(player, Acore::StringFormat("BR;{};{};{}", verb, uint32(code), id));
}

static void SendList(Player* player, PlayerBuilds const& state)
{
    for (std::string const& body : BuildListBodies(state.builds, MaxBodySize))
        SendBuildMessage(player, body);

    for (Build const& build : state.builds)
        if (!build.equipmentSet.empty())
            SendBuildMessage(player, Acore::StringFormat("GS;{};{}", build.id, build.equipmentSet));
}

static void SendSystemLine(Player* player, std::string const& text)
{
    if (IsPlayerWithClient(player))
        ChatHandler(player->GetSession()).SendSysMessage(text);
}

static Build* FindMutable(PlayerBuilds& state, uint32 id)
{
    auto itr = std::find_if(state.builds.begin(), state.builds.end(), [id](Build const& b) { return b.id == id; });
    return itr != state.builds.end() ? &*itr : nullptr;
}

static Build* ActiveMutable(PlayerBuilds& state)
{
    auto itr = std::find_if(state.builds.begin(), state.builds.end(), [](Build const& b) { return b.active; });
    return itr != state.builds.end() ? &*itr : nullptr;
}

// ---- rows ----

static CharacterDatabasePreparedStatement* RowStatement(Player const* player, Build const& build)
{
    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_REP_SAVED_BUILD);
    stmt->SetData(0, player->GetGUID().GetCounter());
    stmt->SetData(1, build.id);
    stmt->SetData(2, build.sortOrder);
    stmt->SetData(3, build.name);
    stmt->SetData(4, uint8(build.active ? 1 : 0));
    // A damaged row is written back as read (only its name, order, active flag and gear link can change).
    stmt->SetData(5, build.damaged ? build.damaged->talents : SerializeTalents(build.data.talents));
    stmt->SetData(6, build.damaged ? build.damaged->purchases : SerializePurchases(build.data.purchases));
    stmt->SetData(7, build.damaged ? build.damaged->actions : SerializeActions(build.data.actions));
    stmt->SetData(8, build.data.focus);
    stmt->SetData(9, build.damaged ? build.damaged->glyphs : SerializeGlyphs(build.data.glyphs));
    stmt->SetData(10, build.equipmentSet);
    stmt->SetData(11, build.data.enchants);
    return stmt;
}

// ---- snapshots of a talent group ----

static std::vector<TalentRank> CaptureTalents(Player const* player, uint8 group)
{
    std::vector<TalentRank> talents;
    for (auto const& [spellId, talent] : player->GetTalentMap())
    {
        if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->IsInSpec(group))
            continue;

        TalentSpellPos const* talentPos = GetTalentSpellPos(spellId);
        if (!talentPos)
            continue;

        uint32 const rank = uint32(talentPos->rank) + 1;
        auto itr = std::find_if(talents.begin(), talents.end(),
            [&](TalentRank const& held) { return held.talent == talentPos->talent_id; });
        if (itr == talents.end())
            talents.push_back({ talentPos->talent_id, rank });
        else
            itr->rank = std::max(itr->rank, rank);
    }

    std::sort(talents.begin(), talents.end(),
        [](TalentRank const& a, TalentRank const& b) { return a.talent < b.talent; });
    return talents;
}

// The build on: the live talent group as it stands, with `enchants`, its enchant slots (H4, 183A: they have no stock
// table, so the build on's row holds their only copy and the caller passes them through).
static BuildData CaptureLive(Player* player, std::string enchants)
{
    BuildData data;
    uint8 const group = player->GetActiveSpec();
    data.talents = CaptureTalents(player, group);
    data.purchases = Hero::Abilities::PurchaseSpells(player, group);
    data.focus = Hero::FocusId(Hero::StoredFocus(player, group));
    for (uint8 slot = 0; slot < GLYPH_SLOTS; ++slot)
        data.glyphs[slot] = player->GetGlyph(slot);

    for (uint8 button = 0; button < MAX_BUTTONS; ++button)
        if (ActionButton const* action = player->GetActionButton(button))
            data.actions.push_back({ button, action->GetAction(), uint32(action->GetType()) });

    data.enchants = std::move(enchants);
    return data;
}

// ---- loading the builds list ----

static PlayerBuilds& EnsureBuilds(Player* player)
{
    auto [itr, inserted] = States.try_emplace(player->GetGUID());
    PlayerBuilds& state = itr->second;
    if (!inserted)
        return state;

    CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_SAVED_BUILDS);
    stmt->SetData(0, player->GetGUID().GetCounter());
    if (PreparedQueryResult result = CharacterDatabase.Query(stmt))
    {
        do
        {
            Field* fields = result->Fetch();
            Build build;
            build.id = fields[0].Get<uint8>();
            build.sortOrder = fields[1].Get<uint8>();
            build.name = fields[2].Get<std::string>();
            build.active = fields[3].Get<uint8>() != 0;
            RawColumns raw{ fields[4].Get<std::string>(), fields[5].Get<std::string>(), fields[6].Get<std::string>(),
                fields[8].Get<std::string>() };
            if (!ParseColumns(raw, build.data))
            {
                // Never loaded as empty: a later swap-out would write the empty build over the text a GM can repair.
                LOG_ERROR("entities.player", "character_saved_build: {} build {} has a malformed column; the build is "
                    "refused until the row is repaired", player->GetGUID().ToString(), build.id);
                build.damaged = std::move(raw);
            }

            build.data.focus = fields[7].Get<uint8>();
            build.equipmentSet = fields[9].Get<std::string>();
            build.data.enchants = fields[10].Get<std::string>();
            if (build.id)
                state.builds.push_back(std::move(build));
        } while (result->NextRow());
    }

    // H5 ruling 162A: a character with no build gets "Build 1", holding whatever the live group holds.
    if (state.builds.empty())
    {
        Build first;
        first.id = 1;
        first.sortOrder = 1;
        first.name = std::string(FIRST_BUILD_NAME);
        first.active = true;
        first.data = CaptureLive(player, "");
        CharacterDatabase.Execute(RowStatement(player, first));
        state.builds.push_back(std::move(first));
        return state;
    }

    // Exactly one active row; the rows are written back after a repair.
    if (Normalize(state.builds))
    {
        LOG_WARN("entities.player", "character_saved_build: {} did not have exactly one active build, repaired",
            player->GetGUID().ToString());
        for (Build const& build : state.builds)
            CharacterDatabase.Execute(RowStatement(player, build));
    }

    return state;
}

// ---- the swap checks (154A) ----

static bool BattlegroundRunning(Player const* player)
{
    Battleground const* bg = player->GetBattleground();
    return bg && bg->GetStatus() == STATUS_IN_PROGRESS;
}

// Inside a dungeon or raid only until its first boss dies (154A). A map without an InstanceScript sets no bit: the
// swap stays allowed there.
static bool InstanceBossDead(Player const* player)
{
    Map const* map = player->GetMap();
    if (!map || !map->IsDungeon())
        return false;

    InstanceScript const* instance = player->GetInstanceScript();
    return instance && instance->GetCompletedEncounterMask() != 0;
}

static SwapState MakeSwapState(Player const* player, PlayerBuilds const& state, uint32 id, bool forCast)
{
    Build const* target = FindBuild(state.builds, id);
    SwapState swap;
    swap.enabled = SavedBuildsEnabled && IsPlayerWithClient(player);
    swap.targetExists = target != nullptr;
    swap.targetActive = target && target->active;
    swap.loadPending = !forCast && state.pending != 0;
    swap.teleportingFar = player->IsBeingTeleportedFar();
    swap.alive = player->IsAlive();
    swap.inCombat = player->IsInCombat();
    swap.battlegroundRunning = BattlegroundRunning(player);  // H5 ruling 167A
    swap.bossDead = InstanceBossDead(player);
    swap.targetDamaged = target && target->damaged;
    // Stock Activate Spec (63644) has no SPELL_ATTR0_ALLOW_WHILE_MOUNTED: the client dismounts on the ground first and
    // fails on a flight path or in the air. LOAD dismounts a ground mount itself (HandleLoad).
    swap.flying = player->IsInFlight() || (player->IsMounted() && player->IsFlying());
    return swap;
}

static SpellCastResult CastResultOf(Code code)
{
    switch (code)
    {
        case Code::Ok:
            return SPELL_CAST_OK;
        case Code::Dead:
            return SPELL_FAILED_CASTER_DEAD;
        case Code::InCombat:
            return SPELL_FAILED_AFFECTING_COMBAT;
        case Code::Battleground:
            return SPELL_FAILED_NOT_IN_BATTLEGROUND;
        case Code::BossDead:
            return SPELL_FAILED_NOT_HERE;
        case Code::Mounted:
            return SPELL_FAILED_NOT_MOUNTED;
        default:
            return SPELL_FAILED_DONT_REPORT;
    }
}

// ---- the load ----

static uint32 CurrentTalentRank(Player const* player, TalentEntry const* talentInfo)
{
    for (uint8 rank = 0; rank < MAX_TALENT_RANK; ++rank)
        if (talentInfo->RankID[rank] && player->HasTalent(talentInfo->RankID[rank], player->GetActiveSpec()))
            return rank + 1;

    return 0;
}

// The spell of a glyph, 0 for none.
static uint32 GlyphSpell(uint32 glyph)
{
    GlyphPropertiesEntry const* entry = glyph ? sGlyphPropertiesStore.LookupEntry(glyph) : nullptr;
    return entry ? entry->SpellId : 0;
}

// The HandleRemoveGlyph steps for every slot of the live group: the aura, the auras it triggered, the slot.
static void RemoveLiveGlyphs(Player* player)
{
    for (uint8 slot = 0; slot < GLYPH_SLOTS; ++slot)
    {
        if (uint32 const spellId = GlyphSpell(player->GetGlyph(slot)))
        {
            player->RemoveAurasDueToSpell(spellId);
            player->RemoveOwnedAuras([spellId](Aura const* aura)
            {
                SpellInfo const* triggeredBy = aura->GetTriggeredByAuraSpellInfo();
                return triggeredBy && triggeredBy->Id == spellId;
            });
            player->SendLearnPacket(spellId, false);
        }

        player->SetGlyph(slot, 0, true);
    }
}

// 161A, H5 ruling 166A: the build's glyphs without the items, after the socket level, slot type and unique checks; the
// ones that do not fit are returned (left out, never a reset).
static std::vector<uint32> ApplyGlyphs(Player* player, Glyphs const& glyphs)
{
    GlyphFit const fit = FitGlyphs(glyphs, player->GetLevel(), [player](std::size_t slot, uint32 glyph)
    {
        GlyphPropertiesEntry const* glyphEntry = sGlyphPropertiesStore.LookupEntry(glyph);
        if (!glyphEntry || !sSpellMgr->GetSpellInfo(glyphEntry->SpellId))
            return false;

        GlyphSlotEntry const* slotEntry = sGlyphSlotStore.LookupEntry(player->GetGlyphSlot(uint8(slot)));
        return !slotEntry || slotEntry->TypeFlags == glyphEntry->TypeFlags;
    });

    for (uint8 slot = 0; slot < GLYPH_SLOTS; ++slot)
    {
        uint32 const glyph = fit.load[slot];
        if (!glyph)
            continue;

        uint32 const spellId = GlyphSpell(glyph);
        player->SendLearnPacket(spellId, true);
        player->CastSpell(player, spellId,
            TriggerCastFlags(TRIGGERED_FULL_MASK & ~(TRIGGERED_IGNORE_SHAPESHIFT | TRIGGERED_IGNORE_CASTER_AURASTATE)));
        player->SetGlyph(slot, glyph, true);
    }

    return fit.dropped;
}

// Every button of the live group replaced by the build's; a button the player cannot use (a spell it does not know,
// an item that no longer exists) is skipped by addActionButton and returned.
static std::vector<ActionEntry> ApplyActions(Player* player, std::vector<ActionEntry> const& actions)
{
    for (uint8 button = 0; button < MAX_BUTTONS; ++button)
        if (player->GetActionButton(button))
            player->removeActionButton(button);

    std::vector<ActionEntry> skipped;
    for (ActionEntry const& action : actions)
        if (!player->addActionButton(uint8(action.button), action.action, uint8(action.type)))
            skipped.push_back(action);

    player->SendActionButtons(1);
    return skipped;
}

// Talents by (tab, row, column) so the row gate and stock DependsOn are met in one pass; an unknown talent goes last.
static void SortForLearning(std::vector<TalentRank>& talents)
{
    auto const key = [](TalentRank const& talent)
    {
        TalentEntry const* info = sTalentStore.LookupEntry(talent.talent);
        return info ? std::make_tuple(info->TalentTab, info->Row, info->Col) : std::make_tuple(~0u, ~0u, ~0u);
    };

    std::stable_sort(talents.begin(), talents.end(),
        [&](TalentRank const& a, TalentRank const& b) { return key(a) < key(b); });
}

// Every rank spell of `talents` (the auras a talent change may leave behind are keyed by them).
static void InsertRankSpells(std::unordered_set<uint32>& spells, std::vector<TalentRank> const& talents)
{
    for (TalentRank const& talent : talents)
        if (TalentEntry const* info = sTalentStore.LookupEntry(talent.talent))
            for (uint32 rankSpell : info->RankID)
                if (rankSpell)
                    spells.insert(rankSpell);
}

// The ActivateSpec sweeps resetTalents lacks: auras the old talents and glyphs triggered (`removedAuras`: their
// spells), single-target auras of spells no longer held, shapeshift boosts; then Titan's Grip, dual wield and the
// off-hand check the caller deferred (SetDeferOffhandCheck(true)) before resetTalents.
static void SweepAfterTalentChange(Player* player, std::unordered_set<uint32> const& removedAuras)
{
    if (!removedAuras.empty())
        player->RemoveOwnedAuras([&removedAuras](Aura const* aura)
        {
            SpellInfo const* triggeredBy = aura->GetTriggeredByAuraSpellInfo();
            return triggeredBy && removedAuras.contains(triggeredBy->Id);
        });

    Unit::AuraList& singleTarget = player->GetSingleCastAuras();
    for (auto itr = singleTarget.begin(); itr != singleTarget.end();)
    {
        Aura* aura = *itr;
        if (!player->HasActiveSpell(aura->GetId()) && !player->HasTalent(aura->GetId(), player->GetActiveSpec()) &&
            !aura->GetCastItemGUID())
        {
            aura->Remove();
            itr = singleTarget.begin();
        }
        else
            ++itr;
    }

    for (AuraEffect* effect : player->GetAuraEffectsByType(SPELL_AURA_MOD_SHAPESHIFT))
    {
        effect->HandleShapeshiftBoosts(player, false);
        effect->HandleShapeshiftBoosts(player, true);
    }

    if (!player->HasTalent(SPELL_TITANS_GRIP, player->GetActiveSpec()) && player->CanTitanGrip())
        player->SetCanTitanGrip(false);

    if (!player->HasSpell(SPELL_DUAL_WIELD) && player->CanDualWield())
        player->SetCanDualWield(false);

    player->SetDeferOffhandCheck(false);
    player->AutoUnequipOffhandIfNeed();
}

static bool LearnTalentRank(Player* player, TalentRank const& talent)
{
    TalentEntry const* info = sTalentStore.LookupEntry(talent.talent);
    if (!info || talent.rank < 1 || talent.rank > MAX_TALENT_RANK || !info->RankID[talent.rank - 1])
        return false;

    player->LearnTalent(talent.talent, talent.rank - 1);
    return CurrentTalentRank(player, info) >= talent.rank;
}

static bool BuyPurchase(Player* player, uint32 spell)
{
    Hero::Abilities::Result const result = Hero::Abilities::LearnAbility(player, spell);
    return result == Hero::Abilities::Result::Ok || result == Hero::Abilities::Result::AlreadyKnown;
}

static ResetReason ReasonFor(Player const* player, BuildData const& data, Leftovers const& leftovers)
{
    bool levelTooLow = TalentRankTotal(data.talents) > player->CalculateTalentsPoints();
    bool abilityGone = false;
    for (uint32 spell : leftovers.purchases)
    {
        Hero::Abilities::Ability const* ability = Hero::Abilities::Find(spell);
        abilityGone = abilityGone || !ability;
        levelTooLow = levelTooLow || (ability && player->GetLevel() < Hero::Abilities::RequiredLevel(*ability));
    }

    return PickResetReason(levelTooLow, !leftovers.talents.empty(), abilityGone);
}

static char const* ResetText(ResetReason reason)
{
    switch (reason)
    {
        case ResetReason::TalentChanged:
            return "a talent it held is gone or changed";
        case ResetReason::AbilityGone:
            return "an ability it held is gone";
        case ResetReason::OverBudget:
            return "its abilities cost more points than you have, or go over a category's cap";
        case ResetReason::LevelTooLow:
            return "it needs more talent points or a higher level than you have";
    }

    return "it no longer fits";
}

static std::string GlyphNames(Player const* player, std::vector<uint32> const& glyphs)
{
    std::string names;
    for (uint32 glyph : glyphs)
    {
        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(GlyphSpell(glyph));
        if (!names.empty())
            names += ", ";

        names += spellInfo ? spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()] : std::to_string(glyph);
    }

    return names;
}

static std::string TalentNames(Player const* player, std::vector<TalentRank> const& talents)
{
    std::string names;
    for (TalentRank const& talent : talents)
    {
        TalentEntry const* info = sTalentStore.LookupEntry(talent.talent);
        SpellInfo const* spellInfo = info ? sSpellMgr->GetSpellInfo(info->RankID[0]) : nullptr;
        if (!names.empty())
            names += ", ";

        names += spellInfo ? spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()] :
            std::to_string(talent.talent);
        names += Acore::StringFormat(" {}", talent.rank);
    }

    return names;
}

// The load sequence (CENSUS-SERVER "Recommended build" 1.1-1.10). The caller checked the swap rules.
static void LoadBuild(Player* player, PlayerBuilds& state, uint32 targetId)
{
    Build* outgoing = ActiveMutable(state);
    Build* target = FindMutable(state, targetId);
    if (!outgoing || !target || target->active || target->damaged)
        return;

    // 2. The build on keeps every change (155A): its snapshot goes to its row, with the buttons its own load could not
    // place back on the slots still empty (a talent button after a 156 reset survives until the talent is relearned).
    outgoing->data = CaptureLive(player, outgoing->data.enchants);
    outgoing->damaged.reset();
    if (auto skipped = state.skippedActions.find(outgoing->id); skipped != state.skippedActions.end())
    {
        MergeSkippedActions(outgoing->data.actions, skipped->second);
        state.skippedActions.erase(skipped);
    }

    // Like ActivateSpec: the pet and other summons go (resummoned by hand), the client clears its bars first.
    if (Pet* pet = player->GetPet())
        player->RemovePet(pet, PET_SAVE_NOT_IN_SLOT);

    player->ClearAllReactives();
    player->UnsummonAllTotems();
    player->RemoveAllControlled();
    player->SendActionButtons(2);

    // The talent and glyph spells the build on had: auras they triggered go at the end unless the target has them too.
    std::unordered_set<uint32> removedAuras;
    InsertRankSpells(removedAuras, outgoing->data.talents);
    for (uint32 glyph : outgoing->data.glyphs)
        if (uint32 const spellId = GlyphSpell(glyph))
            removedAuras.insert(spellId);

    // 4-6. Clear the live group: glyphs, talents (refunded), Hero purchases (refunded). resetTalents drops Titan's
    // Grip; the off-hand check waits until the target's talents are learned, as in ActivateSpec, so a two-hander stays
    // in the off-hand between two Titan's Grip builds.
    player->SetDeferOffhandCheck(true);
    RemoveLiveGlyphs(player);
    player->resetTalents(true);
    Hero::Abilities::ClearActiveGroup(player);

    // 7. The fixpoint loop. A stock class has no purchases to buy.
    BuildData data = target->data;
    if (!Hero::IsHero(player))
        data.purchases.clear();

    std::vector<TalentRank> talents = data.talents;
    SortForLearning(talents);
    Leftovers const leftovers = LoadFixpoint(std::move(talents), data.purchases,
        [player](TalentRank const& talent) { return LearnTalentRank(player, talent); },
        [player](uint32 spell) { return BuyPurchase(player, spell); });

    // 156 (H5 ruling 163A): a build that cannot load whole loses its talents and purchases, every point refunded; its
    // focus, bars, glyphs and gear link stay.
    bool const reset = !leftovers.empty();
    ResetReason reason = ResetReason::OverBudget;
    if (reset)
    {
        reason = ReasonFor(player, data, leftovers);
        player->resetTalents(true);
        Hero::Abilities::ClearActiveGroup(player);
        target->data.talents.clear();
        target->data.purchases.clear();
        LOG_INFO("entities.player", "Saved builds: {} build {} could not load whole (reason {}), reset",
            player->GetGUID().ToString(), target->id, uint32(reason));
    }

    // H4 (183A): the build's enchants, after the purchases and before focus and glyphs (kept through a 156 reset).
    CustomMysticEnchants::ApplyLoadedBuild(player, target->data.enchants);

    // 8. Focus (its row change rides the swap's transaction), glyphs, bars.
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    if (Hero::IsHero(player))
    {
        Optional<Hero::StatFocus> const focus = Hero::FocusFromId(data.focus);
        Hero::RestoreFocus(player, player->GetActiveSpec(), focus ? *focus : Hero::StatFocus::None, trans);
    }

    std::vector<uint32> const droppedGlyphs = ApplyGlyphs(player, data.glyphs);
    if (std::vector<ActionEntry> skipped = ApplyActions(player, data.actions); !skipped.empty())
        state.skippedActions[target->id] = std::move(skipped);

    // The ActivateSpec sweeps resetTalents lacks (SweepAfterTalentChange), then power and Righteous Fury like a spec
    // swap (Player::ActivateSpec).
    for (TalentRank const& talent : target->data.talents)
        if (TalentEntry const* info = sTalentStore.LookupEntry(talent.talent))
            for (uint32 rankSpell : info->RankID)
                removedAuras.erase(rankSpell);

    for (uint32 glyph : data.glyphs)
        removedAuras.erase(GlyphSpell(glyph));

    SweepAfterTalentChange(player, removedAuras);

    Powers const power = player->getPowerType();
    if (power != POWER_MANA)
        player->SetPower(POWER_MANA, 0);

    player->SetPower(power, 0);

    // Patch 3.2.0: switching spec removes Righteous Fury (stock ActivateSpec).
    if (player->IsClass(CLASS_PALADIN, CLASS_CONTEXT_ABILITY))
        player->RemoveAurasDueToSpell(25780);

    // 9. Free talent points and the talent packet, then every class and Hero post-swap refresh (the CABL state too).
    player->InitTalentForLevel();
    sScriptMgr->OnPlayerAfterSpecSlotChanged(player, player->GetActiveSpec());

    // 10. One transaction: the live group, the outgoing row (now a stored build) and the target (now the build on).
    outgoing->active = false;
    target->active = true;
    player->SaveToDB(trans, false, false);
    trans->Append(RowStatement(player, *outgoing));
    trans->Append(RowStatement(player, *target));
    CharacterDatabase.CommitTransaction(trans);

    LOG_INFO("entities.player", "Saved builds: {} loaded build {} ({}), stored build {}", player->GetGUID().ToString(),
        target->id, target->name, outgoing->id);

    if (reset)
    {
        SendBuildMessage(player, Acore::StringFormat("RST;{};{}", target->id, uint32(reason)));
        SendSystemLine(player, Acore::StringFormat("Your build \"{}\" could not load whole: {}. Its talents and "
            "abilities were reset and every point refunded; its stat focus, action bars and glyphs were kept.",
            target->name, ResetText(reason)));
    }

    if (!droppedGlyphs.empty())
    {
        std::string ids;
        for (uint32 glyph : droppedGlyphs)
            ids += (ids.empty() ? "" : ",") + std::to_string(glyph);

        SendBuildMessage(player, Acore::StringFormat("GLY;{};{}", target->id, ids));
        SendSystemLine(player, Acore::StringFormat("Glyphs left out of \"{}\" (socket locked or no longer valid): {}.",
            target->name, GlyphNames(player, droppedGlyphs)));
    }

    SendList(player, state);
    SendBuildMessage(player, Acore::StringFormat("LOADED;{};{}", target->id, target->equipmentSet));
}

// The spell's effect: the pending load, if any (no pending entry = no-op).
static void RunPendingLoad(Player* player)
{
    auto itr = States.find(player->GetGUID());
    if (itr == States.end() || !itr->second.pending)
        return;

    PlayerBuilds& state = itr->second;
    uint32 const id = state.pending;
    state.pending = 0;
    if (CheckSwap(MakeSwapState(player, state, id, true)) != Code::Ok)
    {
        SendResult(player, "LOAD", Code::Interrupted, id);
        return;
    }

    LoadBuild(player, state, id);
}

// While a load is pending: a cast that is gone without the effect having run was interrupted or failed (BR 13).
static void WatchCast(Player* player)
{
    player->m_Events.AddEventAtOffset([player]()
    {
        auto itr = States.find(player->GetGUID());
        if (itr == States.end() || !itr->second.pending)
            return;

        if (player->FindCurrentSpellBySpellId(SPELL_CHANGE_BUILD))
        {
            WatchCast(player);
            return;
        }

        uint32 const id = itr->second.pending;
        itr->second.pending = 0;
        SendResult(player, "LOAD", Code::Interrupted, id);
    }, 250ms, WATCH_EVENT_GROUP);
}

// ---- 160B: a second talent group at login (H5 ruling 168A) ----

static std::vector<ActionEntry> StoredActionsOfGroup(Player const* player, uint8 group)
{
    std::vector<ActionEntry> actions;
    CharacterDatabasePreparedStatement* stmt =
        CharacterDatabase.GetPreparedStatement(CHAR_SEL_SAVED_BUILD_ACTIONS_SPEC);
    stmt->SetData(0, player->GetGUID().GetCounter());
    stmt->SetData(1, group);
    if (PreparedQueryResult result = CharacterDatabase.Query(stmt))
    {
        do
        {
            Field* fields = result->Fetch();
            actions.push_back({ fields[0].Get<uint8>(), fields[1].Get<uint32>(), fields[2].Get<uint8>() });
        } while (result->NextRow());
    }

    return actions;
}

// Group 1's talents, its group-only spells (Hero purchases, spells its talents taught) and its focus row, so a later
// bot dual spec starts clean; its glyph row goes with the next glyph save (a group count of 1 writes group 0 only).
static void ClearSecondGroupLeftovers(Player* player, CharacterDatabaseTransaction trans)
{
    uint8 const mask = 1 << SECOND_GROUP;
    std::vector<uint32> talents;
    for (auto const& [spellId, talent] : player->GetTalentMap())
        if (talent && talent->State != PLAYERSPELL_REMOVED && (talent->specMask & mask))
            talents.push_back(spellId);

    for (uint32 spellId : talents)
        player->_removeTalent(spellId, mask);

    std::vector<uint32> spells;
    for (auto const& [spellId, spell] : player->GetSpellMap())
        if (spell->State != PLAYERSPELL_REMOVED && (spell->specMask & mask) && !(spell->specMask & 1))
            spells.push_back(spellId);

    for (uint32 spellId : spells)
        player->removeSpell(spellId, mask, false, false);

    Hero::RestoreFocus(player, SECOND_GROUP, Hero::StatFocus::None, trans);
    player->SetNeedToSaveGlyphs(true);
}

// Group 0 stays the build on (a bot's "switch 2" left the player's own build there); group 1 becomes a saved build when
// a slot is free (H5 ruling 168A), else it is dropped and the player told which talents were lost.
static void ConvertSecondGroup(Player* player, PlayerBuilds& state)
{
    BuildData data;
    data.talents = CaptureTalents(player, SECOND_GROUP);
    data.purchases = Hero::Abilities::PurchaseSpells(player, SECOND_GROUP);
    data.actions = StoredActionsOfGroup(player, SECOND_GROUP);
    data.focus = Hero::FocusId(Hero::StoredFocus(player, SECOND_GROUP));
    for (uint8 slot = 0; slot < GLYPH_SLOTS; ++slot)
        data.glyphs[slot] = player->GetGlyphOfSpec(SECOND_GROUP, slot);

    bool const kept = KeepsConvertedGroup(state.builds.size()) && NextBuildId(state.builds) != 0;
    Build converted;
    if (kept)
    {
        converted.id = NextBuildId(state.builds);
        converted.sortOrder = NextSortOrder(state.builds);
        converted.name = UniqueName(CONVERTED_BUILD_NAME, state.builds);
        converted.data = std::move(data);
    }

    // ActivateSpec(0) first when group 1 was on; its bars load from group 0's rows.
    player->UpdateSpecCount(1);

    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    ClearSecondGroupLeftovers(player, trans);
    player->SaveToDB(trans, false, false);
    if (kept)
        trans->Append(RowStatement(player, converted));

    CharacterDatabase.CommitTransaction(trans);

    if (kept)
    {
        LOG_INFO("entities.player", "Saved builds: {} second talent group converted into build {}",
            player->GetGUID().ToString(), converted.id);
        SendSystemLine(player, Acore::StringFormat("Dual specialization is retired: your second talent "
            "specialization was saved as the build \"{}\". Swap builds in the Class Advancement window.",
            converted.name));
        state.builds.push_back(std::move(converted));
        return;
    }

    LOG_INFO("entities.player", "Saved builds: {} second talent group dropped (5 builds saved, H5 ruling 168A)",
        player->GetGUID().ToString());
    SendSystemLine(player, Acore::StringFormat("Dual specialization is retired, and your second talent specialization "
        "could not be saved: you already have {} builds. Talents lost: {}.", MAX_BUILDS,
        data.talents.empty() ? std::string("none") : TalentNames(player, data.talents)));
}

// ---- the protocol ----

static bool AcceptWrite(PlayerBuilds& state)
{
    auto const now = std::chrono::steady_clock::now();
    if (state.lastWrite.time_since_epoch().count() && now - state.lastWrite < MinWriteInterval)
        return false;

    state.lastWrite = now;
    return true;
}

static Optional<uint32> ParseId(std::string_view text)
{
    std::optional<uint32> const id = ParseNumber(text);
    if (!id || !*id || *id > MAX_BUILD_ID)
        return {};

    return *id;
}

// "<first>;<rest>" with the rest taken whole (a name or a set name may hold anything but the separators the name
// rules refuse).
static std::pair<std::string_view, std::string_view> SplitFirst(std::string_view text)
{
    std::size_t const pos = text.find(';');
    if (pos == std::string_view::npos)
        return { text, {} };

    return { text.substr(0, pos), text.substr(pos + 1) };
}

static void HandleNew(Player* player, PlayerBuilds& state, std::string_view name)
{
    std::string checked;
    Code code = CheckNew(state.builds.size());
    if (code == Code::Ok)
        code = CheckName(name, state.builds, 0, checked);

    uint8 const id = code == Code::Ok ? NextBuildId(state.builds) : 0;
    if (code == Code::Ok && !id)
        code = Code::Limit;

    if (code != Code::Ok)
    {
        SendResult(player, "NEW", code, 0);
        return;
    }

    // 155A: a copy of the build on; it does not swap.
    Build build;
    build.id = id;
    build.sortOrder = NextSortOrder(state.builds);
    build.name = std::move(checked);
    Build const* active = ActiveBuild(state.builds);
    build.data = CaptureLive(player, active ? active->data.enchants : "");     // H4 (183A): the enchants are copied too
    if (active)
        build.equipmentSet = active->equipmentSet;      // the gear link is part of the copy

    CharacterDatabase.Execute(RowStatement(player, build));
    state.builds.push_back(std::move(build));
    SendResult(player, "NEW", Code::Ok, id);
    SendList(player, state);
}

// H5 ruling 165A: rename anywhere, in combat too.
static void HandleRename(Player* player, PlayerBuilds& state, std::string_view rest)
{
    auto const [idText, name] = SplitFirst(rest);
    Optional<uint32> const id = ParseId(idText);
    Build* build = id ? FindMutable(state, *id) : nullptr;
    if (!build)
    {
        SendResult(player, "RENAME", id ? Code::Unknown : Code::Malformed, id.value_or(0));
        return;
    }

    std::string checked;
    Code const code = CheckName(name, state.builds, build->id, checked);
    if (code == Code::Ok)
    {
        build->name = std::move(checked);
        CharacterDatabase.Execute(RowStatement(player, *build));
    }

    SendResult(player, "RENAME", code, build->id);
    SendList(player, state);
}

// H5 ruling 165A: delete anywhere, never the build on, never the last build.
static void HandleDelete(Player* player, PlayerBuilds& state, uint32 id)
{
    Code const code = CheckDelete(state.builds, id, state.pending != 0);
    if (code == Code::Ok)
    {
        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_SAVED_BUILD);
        stmt->SetData(0, player->GetGUID().GetCounter());
        stmt->SetData(1, uint8(id));
        CharacterDatabase.Execute(stmt);
        std::erase_if(state.builds, [id](Build const& build) { return build.id == id; });
        state.skippedActions.erase(uint8(id));
    }

    SendResult(player, "DELETE", code, id);
    SendList(player, state);
}

static void HandleLoad(Player* player, PlayerBuilds& state, uint32 id)
{
    Code code = CheckSwap(MakeSwapState(player, state, id, false));
    if (code == Code::Ok)
    {
        // Like the stock client before Activate Spec: a ground mount is dismounted (flying was refused above).
        if (player->IsMounted())
            player->RemoveAurasByType(SPELL_AURA_MOUNTED);

        // H5 ruling 164A: the 5 s "Change Build" cast; its SpellScript runs the load.
        state.pending = uint8(id);
        if (player->CastSpell(player, SPELL_CHANGE_BUILD, false) != SPELL_CAST_OK)
        {
            state.pending = 0;
            code = Code::CastFailed;
        }
        else
            WatchCast(player);
    }

    SendResult(player, "LOAD", code, id);
}

// 157A: the link names one of the player's Equipment Manager sets; an empty name clears it.
static void HandleGear(Player* player, PlayerBuilds& state, std::string_view rest)
{
    auto const [idText, setName] = SplitFirst(rest);
    Optional<uint32> const id = ParseId(idText);
    Build* build = id ? FindMutable(state, *id) : nullptr;
    if (!build)
    {
        SendResult(player, "GEAR", id ? Code::Unknown : Code::Malformed, id.value_or(0));
        return;
    }

    Code code = Code::Ok;
    if (!setName.empty())
    {
        EquipmentSets const& sets = player->GetEquipmentSets();
        bool const exists = std::any_of(sets.begin(), sets.end(), [&](auto const& entry)
        {
            return entry.second.state != EQUIPMENT_SET_DELETED && entry.second.Name == setName;
        });
        if (!exists)
            code = Code::NoGearSet;
    }

    if (code == Code::Ok)
    {
        build->equipmentSet = std::string(setName);
        CharacterDatabase.Execute(RowStatement(player, *build));
    }

    SendResult(player, "GEAR", code, build->id);
    SendList(player, state);
}

// H6 ruling 208A: the build on back to zero, the clears a load makes (LoadBuild 4-6): glyphs, talents and Hero
// purchases (every point refunded), the enchant slots. The stat focus, the action bars (a button of a spell no longer
// known stays, as after a 156 reset) and the gear link stay. Saved at once, so a relog finds the build empty.
static void ResetLive(Player* player, Build& active)
{
    std::unordered_set<uint32> removedAuras;
    InsertRankSpells(removedAuras, CaptureTalents(player, player->GetActiveSpec()));
    for (uint8 slot = 0; slot < GLYPH_SLOTS; ++slot)
        if (uint32 const spellId = GlyphSpell(player->GetGlyph(slot)))
            removedAuras.insert(spellId);

    // As a load: summons a talent spell made (totems, controlled guardians) go; resetTalents dismisses the pet.
    player->UnsummonAllTotems();
    player->RemoveAllControlled();

    player->SetDeferOffhandCheck(true);
    RemoveLiveGlyphs(player);
    player->resetTalents(true);
    Hero::Abilities::ClearActiveGroup(player);
    CustomMysticEnchants::ApplyLoadedBuild(player, "");
    SweepAfterTalentChange(player, removedAuras);

    // Free talent points and the talent packet, then the class and Hero refreshes a swap runs (the CABL state too).
    player->InitTalentForLevel();
    sScriptMgr->OnPlayerAfterSpecSlotChanged(player, player->GetActiveSpec());

    active.data = CaptureLive(player, "");
    active.damaged.reset();
    CharacterDatabaseTransaction trans = CharacterDatabase.BeginTransaction();
    player->SaveToDB(trans, false, false);
    trans->Append(RowStatement(player, active));
    CharacterDatabase.CommitTransaction(trans);

    LOG_INFO("entities.player", "Saved builds: {} reset build {} ({})", player->GetGUID().ToString(), active.id,
        active.name);
}

static void HandleReset(Player* player, PlayerBuilds& state, uint32 id)
{
    Build* active = ActiveMutable(state);
    Code const code = active && active->id == id ? CustomSavedBuilds::CheckRespec(player) : Code::NotActive;
    if (code == Code::Ok)
        ResetLive(player, *active);

    SendResult(player, "RESET", code, id);
    SendList(player, state);
}

static void HandleBuildMessage(Player* player, std::string_view body)
{
    auto const [verb, rest] = SplitFirst(body);
    bool const isWrite = verb == "NEW" || verb == "RENAME" || verb == "DELETE" || verb == "LOAD" || verb == "GEAR" ||
        verb == "RESET";
    if (!SavedBuildsEnabled)
    {
        if (isWrite)
            SendResult(player, verb, Code::Disabled, 0);

        return;
    }

    PlayerBuilds& state = EnsureBuilds(player);
    if (verb == "HELLO")
    {
        SendBuildMessage(player, Acore::StringFormat("CFG;{};{};{}", MAX_BUILDS, MAX_NAME_BYTES, CAST_MS));
        SendList(player, state);
        return;
    }

    if (verb == "GET")
    {
        SendList(player, state);
        return;
    }

    if (!isWrite)
    {
        LOG_DEBUG("scripts.custom", "CBLD: unknown message from {}", player->GetGUID().ToString());
        return;
    }

    if (!AcceptWrite(state))
    {
        SendResult(player, verb, Code::Busy, 0);
        return;
    }

    if (verb == "NEW")
    {
        HandleNew(player, state, rest);
        return;
    }

    if (verb == "RENAME")
    {
        HandleRename(player, state, rest);
        return;
    }

    if (verb == "GEAR")
    {
        HandleGear(player, state, rest);
        return;
    }

    Optional<uint32> const id = ParseId(rest);
    if (!id)
    {
        SendResult(player, verb, Code::Malformed, 0);
        return;
    }

    if (verb == "DELETE")
        HandleDelete(player, state, *id);
    else if (verb == "RESET")
        HandleReset(player, state, *id);
    else
        HandleLoad(player, state, *id);
}

// ---- H4: the enchant slots of the build on (custom_mystic_enchants.h) ----

namespace CustomSavedBuilds
{
    std::string const* ActiveEnchants(Player* player)
    {
        if (!IsPlayerWithClient(player))
            return nullptr;

        Build const* active = ActiveBuild(EnsureBuilds(player).builds);
        return active ? &active->data.enchants : nullptr;
    }

    std::optional<std::string> PeekActiveEnchants(Player const* player)
    {
        if (!IsPlayerWithClient(player))
            return std::nullopt;

        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_SEL_SAVED_BUILDS);
        stmt->SetData(0, player->GetGUID().GetCounter());
        PreparedQueryResult result = CharacterDatabase.Query(stmt);
        if (!result)
            return std::nullopt;

        std::vector<Build> builds;
        do
        {
            Field* fields = result->Fetch();
            Build build;
            build.id = fields[0].Get<uint8>();
            build.sortOrder = fields[1].Get<uint8>();
            build.active = fields[3].Get<uint8>() != 0;
            build.data.enchants = fields[10].Get<std::string>();
            if (build.id)
                builds.push_back(std::move(build));
        } while (result->NextRow());

        // The row EnsureBuilds will take as the build on, without writing the repair.
        Normalize(builds);
        Build const* active = ActiveBuild(builds);
        return active ? std::optional<std::string>(active->data.enchants) : std::nullopt;
    }

    bool SetActiveEnchants(Player* player, std::string const& enchants)
    {
        if (!IsPlayerWithClient(player))
            return false;

        Build* active = ActiveMutable(EnsureBuilds(player));
        if (!active)
            return false;

        active->data.enchants = enchants;
        CharacterDatabasePreparedStatement* stmt =
            CharacterDatabase.GetPreparedStatement(CHAR_UPD_SAVED_BUILD_ENCHANTS);
        stmt->SetData(0, enchants);
        stmt->SetData(1, player->GetGUID().GetCounter());
        stmt->SetData(2, active->id);
        CharacterDatabase.Execute(stmt);
        return true;
    }

    Code CheckEdit(Player const* player)
    {
        auto itr = States.find(player->GetGUID());
        EditState edit;
        edit.loadPending = itr != States.end() && itr->second.pending != 0;
        edit.teleportingFar = player->IsBeingTeleportedFar();
        edit.alive = player->IsAlive();
        edit.inCombat = player->IsInCombat();
        edit.flying = player->IsInFlight() || (player->IsMounted() && player->IsFlying());
        edit.battlegroundRunning = BattlegroundRunning(player);
        edit.bossDead = InstanceBossDead(player);
        return SavedBuilds::CheckEdit(edit);
    }

    Code CheckRespec(Player const* player)
    {
        Code const code = CheckEdit(player);
        if (code != Code::Ok)
            return code;

        return player->IsNonMeleeSpellCast(false, false, true) ? Code::Casting : Code::Ok;
    }

    Leftovers ApplyTalentChange(Player* player, std::vector<TalentRank> talents, std::vector<uint32> const& purchases,
                                bool reset)
    {
        uint8 const group = player->GetActiveSpec();
        std::unordered_set<uint32> removedAuras;
        if (reset)
        {
            InsertRankSpells(removedAuras, CaptureTalents(player, group));
            player->SetDeferOffhandCheck(true);
            player->resetTalents(true);
        }

        SortForLearning(talents);
        Leftovers leftovers = LoadFixpoint(std::move(talents), purchases,
            [player](TalentRank const& talent) { return LearnTalentRank(player, talent); },
            [player](uint32 spell) { return BuyPurchase(player, spell); });

        if (reset)
        {
            // The ranks held again keep what they trigger; a rank stepped down from does not.
            for (TalentRank const& talent : CaptureTalents(player, group))
                if (TalentEntry const* info = sTalentStore.LookupEntry(talent.talent))
                    removedAuras.erase(info->RankID[talent.rank - 1]);

            SweepAfterTalentChange(player, removedAuras);
        }

        player->InitTalentForLevel();
        if (reset || !purchases.empty())
            sScriptMgr->OnPlayerAfterSpecSlotChanged(player, group);

        return leftovers;
    }
}

// ---- scripts ----

class Custom_SavedBuildsConfig : public WorldScript
{
public:
    Custom_SavedBuildsConfig() : WorldScript("Custom_SavedBuildsConfig", { WORLDHOOK_ON_AFTER_CONFIG_LOAD }) { }

    void OnAfterConfigLoad(bool /*reload*/) override
    {
        SavedBuildsEnabled = sConfigMgr->GetOption<bool>("Custom.SavedBuilds.Enable", true);
    }
};

class Custom_SavedBuilds : public PlayerScript
{
public:
    Custom_SavedBuilds() : PlayerScript("Custom_SavedBuilds",
        { PLAYERHOOK_ON_LOGIN, PLAYERHOOK_ON_LOGOUT, PLAYERHOOK_ON_DELETE_FROM_DB,
          PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT }) { }

    using PlayerScript::OnPlayerCanUseChat;

    // H5 ruling 162A: the builds are read (and "Build 1" created) at login; a second talent group is converted (160B).
    // The conversion runs with the switch off too: the dual spec spells are refused either way, so a second group would
    // otherwise be stranded behind them.
    void OnPlayerLogin(Player* player) override
    {
        if (!IsPlayerWithClient(player) || (!SavedBuildsEnabled && player->GetSpecsCount() <= 1))
            return;

        PlayerBuilds& state = EnsureBuilds(player);
        if (player->GetSpecsCount() > 1)
            ConvertSecondGroup(player, state);
    }

    void OnPlayerLogout(Player* player) override
    {
        States.erase(player->GetGUID());
    }

    void OnPlayerDeleteFromDB(CharacterDatabaseTransaction trans, uint32 guid) override
    {
        CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_SAVED_BUILDS);
        stmt->SetData(0, guid);
        trans->Append(stmt);
    }

    // Every whisper to self under the prefix is swallowed, enabled or not; a headless session gets no answer.
    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 language, std::string& msg, Player* receiver) override
    {
        if (language != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player ||
            msg.compare(0, BuildPrefix.size() + 1, BuildPrefix + '\t') != 0)
            return true;

        if (IsPlayerWithClient(player))
            HandleBuildMessage(player, std::string_view(msg).substr(BuildPrefix.size() + 1));

        return false;
    }
};

// 160B: the stock dual spec spells are refused to a player caster (gossip leftovers, a GM .cast, /usetalents, the
// client's SetActiveTalentGroup, a self-bot's "talents switch 2"). Bots (headless) keep them. Not gated on the config
// switch: dual spec is retired either way (the trainer options are hidden by world data).
class Custom_SavedBuildsDualSpec : public AllSpellScript
{
public:
    Custom_SavedBuildsDualSpec() : AllSpellScript("Custom_SavedBuildsDualSpec", { ALLSPELLHOOK_CAN_PREPARE }) { }

    bool CanPrepare(Spell* spell, SpellCastTargets const* /*targets*/, AuraEffect const* /*triggeredByAura*/) override
    {
        switch (spell->GetSpellInfo()->Id)
        {
            case SPELL_TEACH_SPEC_SWITCHES:
            case SPELL_LEARN_SECOND_SPEC:
            case SPELL_ACTIVATE_SECONDARY_SPEC:
            case SPELL_ACTIVATE_PRIMARY_SPEC:
            case SPELL_LEARN_ACTIVATE_PRIMARY_SPEC:
            case SPELL_LEARN_ACTIVATE_SECONDARY_SPEC:
                break;
            default:
                return true;
        }

        Player const* player = spell->GetCaster() ? spell->GetCaster()->ToPlayer() : nullptr;
        return !player || !IsPlayerWithClient(player);
    }
};

// 222210 - Change Build
class spell_custom_change_build : public SpellScript
{
    PrepareSpellScript(spell_custom_change_build);

    // The swap rules again (at the start and at the end of the cast); no pending build is a silent failure.
    SpellCastResult CheckCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (!player)
            return SPELL_FAILED_DONT_REPORT;

        auto itr = States.find(player->GetGUID());
        if (itr == States.end() || !itr->second.pending)
            return SPELL_FAILED_DONT_REPORT;

        return CastResultOf(CheckSwap(MakeSwapState(player, itr->second, itr->second.pending, true)));
    }

    void HandleScript(SpellEffIndex effIndex)
    {
        PreventHitDefaultEffect(effIndex);
        Player* player = GetHitPlayer();
        if (player && player == GetCaster())
            RunPendingLoad(player);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_change_build::CheckCast);
        OnEffectHitTarget += SpellEffectFn(spell_custom_change_build::HandleScript, EFFECT_0,
            SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

void AddSC_custom_saved_builds()
{
    new Custom_SavedBuildsConfig();
    new Custom_SavedBuilds();
    new Custom_SavedBuildsDualSpec();
    RegisterSpellScript(spell_custom_change_build);
}
