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

#include "HeroAbilities.h"
#include "Chat.h"
#include "DBCStores.h"
#include "DeathKnightMechanics.h"
#include "HeroMechanics.h"
#include "HunterMechanics.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldSession.h"
#include <algorithm>
#include <utility>

namespace Hero::Abilities
{
    namespace
    {
        // The event group of the queued SyncLines (one per player, coalesced).
        constexpr uint8 SYNC_EVENT_GROUP = 0xB6;

        // The event group of the queued SyncFree + SyncLines (149A; its own group, so a later line-only request does
        // not cancel it).
        constexpr uint8 FREE_SYNC_EVENT_GROUP = 0xB8;

        // The stock class ids that have a Hero line: 1-9 and 11 (the Hero itself, 10, has none).
        constexpr bool HasLine(uint8 classId) { return classId >= 1 && classId <= 11 && classId != Hero::CLASS_HERO; }

        // The event group of the queued 140A threshold check (one per player, coalesced).
        constexpr uint8 THRESHOLD_EVENT_GROUP = 0xB7;

        // A learn spell teaches a learn spell at most this deep (Metamorphosis: 59672 -> 59673 -> 50589).
        constexpr uint8 MAX_LEARN_DEPTH = 4;

        // The human Heroes the economy applies to.
        bool InEconomy(Player const* player)
        {
            return Hero::IsHero(player) && !SkipsEconomy(player);
        }

        // The spells the Hero needs before `spellId` and does not know (active group): spell_required, and the
        // trainer's ReqAbility that spell_required does not hold (Greater Blessing of Might needs Blessing of Might),
        // folded into hero_ability by write_class_advancement.py.
        std::vector<uint32> MissingRequirements(Player const* player, uint32 spellId)
        {
            std::vector<uint32> missing;
            for (auto const& [spell, required] : sSpellMgr->GetSpellsRequiredForSpellBounds(spellId))
                if (!player->HasSpell(required))
                    missing.push_back(required);

            Ability const* ability = Find(spellId);
            if (ability && ability->reqSpell && !player->HasSpell(ability->reqSpell))
                missing.push_back(ability->reqSpell);

            return missing;
        }

        // Talent points the active group has in a talent tab (the row gate's count; a bought talent ability is no
        // talent, so it never counts, 127A).
        uint32 TreePoints(Player const* player, uint32 talentTab)
        {
            uint32 points = 0;
            uint8 const spec = player->GetActiveSpec();
            for (auto const& [spellId, talent] : player->GetTalentMap())
            {
                if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->IsInSpec(spec))
                    continue;

                if (TalentSpellPos const* talentPos = GetTalentSpellPos(spellId))
                    if (TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentPos->talent_id))
                        if (talentInfo->TalentTab == talentTab)
                            points += talentPos->rank + 1;
            }

            return points;
        }

        // A talent ability's tree points and threshold (the active group). A missing talent reads as unreachable.
        TalentHolding Holding(Player const* player, uint32 key, uint32 talentId)
        {
            TalentHolding holding;
            holding.key = key;
            TalentEntry const* talentInfo = sTalentStore.LookupEntry(talentId);
            if (!talentInfo)
            {
                holding.threshold = UINT32_MAX;
                return holding;
            }

            holding.treePoints = TreePoints(player, talentInfo->TalentTab);
            holding.threshold = TalentThreshold(talentInfo->Row, Hero::TalentRowGate(player));
            return holding;
        }

        void CollectTaught(SpellInfo const* spellInfo, uint8 depth, std::vector<uint32>& spells)
        {
            for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            {
                if (spellInfo->Effects[i].Effect != SPELL_EFFECT_LEARN_SPELL)
                    continue;

                SpellInfo const* taught = sSpellMgr->GetSpellInfo(spellInfo->Effects[i].TriggerSpell);
                if (!taught)
                    continue;

                if (taught->HasEffect(SPELL_EFFECT_LEARN_SPELL))
                {
                    if (depth < MAX_LEARN_DEPTH)
                        CollectTaught(taught, depth + 1, spells);
                }
                else if (std::find(spells.begin(), spells.end(), taught->Id) == spells.end())
                    spells.push_back(taught->Id);
            }
        }

        // What buying a talent ability teaches: the talent's rank spell, or for a LEARN_SPELL talent (Metamorphosis,
        // Tree of Life, Dark Apotheosis, Legion's Call, Between the Eyes) every spell it teaches, hidden siblings
        // with no hero_ability row (59673's spells, 200864, 203957) included, as Player::_addTalentAurasAndSpells
        // teaches them.
        std::vector<uint32> TalentSpells(Ability const& row)
        {
            std::vector<uint32> spells;
            TalentEntry const* talentInfo = sTalentStore.LookupEntry(row.talent);
            SpellInfo const* rank = talentInfo ? sSpellMgr->GetSpellInfo(talentInfo->RankID[0]) : nullptr;
            if (rank && rank->HasEffect(SPELL_EFFECT_LEARN_SPELL))
                CollectTaught(rank, 0, spells);
            else if (rank)
                spells.push_back(rank->Id);

            if (std::find(spells.begin(), spells.end(), row.spell) == spells.end())
                spells.push_back(row.spell);

            return spells;
        }

        // The spells a member of a purchase stands for.
        std::vector<uint32> MemberSpells(Ability const& member)
        {
            if (member.kind == Kind::Talent && member.talent)
                return TalentSpells(member);

            return { member.spell };
        }

        // Every spell a purchase teaches, once each, appended to `spells`.
        void AppendPurchaseSpells(uint32 key, std::vector<uint32>& spells)
        {
            for (Ability const* member : PurchaseMembers(key))
                for (uint32 id : MemberSpells(*member))
                    if (std::find(spells.begin(), spells.end(), id) == spells.end())
                        spells.push_back(id);
        }

        bool OwnsPurchase(Player const* player, uint32 key)
        {
            for (Ability const* member : PurchaseMembers(key))
                if (OwnsRow(player, *member))
                    return true;

            return false;
        }

        // The keys of every purchase the active group owns, in table order.
        std::vector<uint32> OwnedPurchases(Player const* player)
        {
            std::vector<uint32> keys;
            for (Ability const& ability : GetTable())
            {
                if (!OwnsRow(player, ability))
                    continue;

                uint32 const key = PurchaseKey(ability);
                if (std::find(keys.begin(), keys.end(), key) == keys.end())
                    keys.push_back(key);
            }

            return keys;
        }

        // Whether the spell is known in any talent group (the line rules' and the Free rows' view, 149A).
        bool KnownInAnyGroup(Player const* player, uint32 spellId)
        {
            auto itr = player->GetSpellMap().find(spellId);
            return itr != player->GetSpellMap().end() &&
                IsKnownInAnySpec(itr->second->State == PLAYERSPELL_REMOVED, itr->second->specMask);
        }

        // The talents of a purchase's talent ability members.
        std::vector<uint32> PurchaseTalents(uint32 key)
        {
            std::vector<uint32> talents;
            for (Ability const* member : PurchaseMembers(key))
                if (member->kind == Kind::Talent && member->talent &&
                    std::find(talents.begin(), talents.end(), member->talent) == talents.end())
                    talents.push_back(member->talent);

            return talents;
        }

        // 147A: a talent ability the active group owns takes this purchase away (Legion's Call: Inferno).
        bool IsReplaced(Player const* player, uint32 key)
        {
            for (Ability const* member : PurchaseMembers(key))
                if (member->replacedBy && KnowsTalentAbility(player, member->replacedBy))
                    return true;

            return false;
        }

        // 147A: the owned purchases buying `key` takes away (rows naming one of its talents in replacedBy).
        std::vector<uint32> ReplacedBy(Player const* player, uint32 key)
        {
            std::vector<uint32> const talents = PurchaseTalents(key);
            std::vector<uint32> replaced;
            for (Ability const& row : GetTable())
            {
                if (!row.replacedBy || std::find(talents.begin(), talents.end(), row.replacedBy) == talents.end() ||
                    !OwnsRow(player, row))
                    continue;

                uint32 const replacedKey = PurchaseKey(row);
                if (std::find(replaced.begin(), replaced.end(), replacedKey) == replaced.end())
                    replaced.push_back(replacedKey);
            }

            return replaced;
        }

        // 146A: the talents the active group holds, with what each depends on.
        std::vector<HeldTalent> HeldTalents(Player const* player)
        {
            std::vector<HeldTalent> held;
            uint8 const spec = player->GetActiveSpec();
            for (auto const& [spellId, talent] : player->GetTalentMap())
            {
                if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->IsInSpec(spec))
                    continue;

                if (TalentEntry const* talentInfo = sTalentStore.LookupEntry(talent->talentID))
                    held.push_back({ talent->talentID, talentInfo->DependsOn });
            }

            return held;
        }

        // The members of a purchase the Hero may be granted now in the active group (unknown, eligible, their
        // requirements known or granted with them).
        std::vector<uint32> Grantable(Player const* player, uint32 key)
        {
            uint8 const level = player->GetLevel();
            uint32 const raceMask = player->getRaceMask();
            return GrantableMembers(PurchaseMembers(key), [&](Ability const& member)
            {
                if (player->HasSpell(member.spell))
                    return false;

                TalentHolding const holding = member.kind == Kind::Talent ? Holding(player, key, member.talent) :
                    TalentHolding();
                return MemberEligible(member, level, raceMask, holding.treePoints, holding.threshold);
            }, [player](uint32 spell) { return MissingRequirements(player, spell); });
        }

        // learnSpell for one talent group mask: the same hooks and packet, but no GetLearnSpellSpecMask (a Hero's
        // purchase belongs to the active group, 139A) and no learning of requiring spells into the group.
        bool GrantSpell(Player* player, uint32 spellId, uint8 specMask)
        {
            if (!sScriptMgr->OnPlayerCanLearnSpell(player, spellId))
                return false;

            if (!player->addSpell(spellId, specMask, true))
                return false;

            sScriptMgr->OnPlayerLearnSpell(player, spellId);
            if (player->IsInWorld())
                player->SendLearnPacket(spellId, true);

            return true;
        }

        // The spells these members (row spells) stand for, once each.
        std::vector<uint32> SpellsOfMembers(std::span<uint32 const> members)
        {
            std::vector<uint32> spells;
            for (uint32 spell : members)
                if (Ability const* member = Find(spell))
                    for (uint32 id : MemberSpells(*member))
                        if (std::find(spells.begin(), spells.end(), id) == spells.end())
                            spells.push_back(id);

            return spells;
        }

        // Grants the spells of these members in the active group, each on its own (package sync: a member a script
        // refuses stays out, the rest come). Returns how many spells were added.
        uint32 GrantMembers(Player* player, std::span<uint32 const> members)
        {
            uint32 granted = 0;
            for (uint32 id : SpellsOfMembers(members))
                if (GrantSpell(player, id, player->GetActiveSpecMask()))
                    ++granted;

            return granted;
        }

        // The purchases dropping `roots` takes from the active group: the roots and every owned purchase that needs
        // one of their spells (52A, by purchase), once each. Free purchases never go.
        std::vector<uint32> PurchaseClosure(Player const* player, std::vector<uint32> const& roots)
        {
            std::vector<uint32> drop;
            for (uint32 root : roots)
            {
                std::vector<uint32> closure = UnlearnClosure(root, [player](uint32 key)
                {
                    std::vector<uint32> dependents;
                    auto addIfOwned = [&](uint32 id)
                    {
                        Ability const* dependent = Find(id);
                        if (!dependent || dependent->category == Category::Free || !OwnsRow(player, *dependent))
                            return;

                        uint32 const dependentKey = PurchaseKey(*dependent);
                        if (dependentKey != key)
                            dependents.push_back(dependentKey);
                    };

                    for (Ability const* member : PurchaseMembers(key))
                    {
                        auto [begin, end] = sSpellMgr->GetSpellsRequiringSpellBounds(member->spell);
                        for (auto itr = begin; itr != end; ++itr)
                            addIfOwned(itr->second);

                        for (Ability const& other : GetTable())
                            if (other.reqSpell == member->spell)
                                addIfOwned(other.spell);
                    }

                    return dependents;
                });

                for (uint32 key : closure)
                    if (std::find(drop.begin(), drop.end(), key) == drop.end())
                        drop.push_back(key);
            }

            return drop;
        }

        // Removes these purchases (a PurchaseClosure) from the active group.
        void RemovePurchases(Player* player, std::vector<uint32> const& drop)
        {
            // A spell a purchase still owned also teaches stays (a hidden spell of two talent abilities).
            std::vector<uint32> dropped;
            std::vector<uint32> kept;
            for (uint32 key : drop)
                AppendPurchaseSpells(key, dropped);

            for (uint32 key : OwnedPurchases(player))
                if (std::find(drop.begin(), drop.end(), key) == drop.end())
                    AppendPurchaseSpells(key, kept);

            uint8 const activeMask = player->GetActiveSpecMask();
            for (uint32 id : SpellsToRemove(dropped, kept))
                player->removeSpell(id, activeMask, false);
        }

        // Drops whole purchases from the active group with their 52A closure.
        void DropPurchases(Player* player, std::vector<uint32> const& roots)
        {
            RemovePurchases(player, PurchaseClosure(player, roots));
        }

        // 146A: a talent the active group holds that depends on a talent ability among `drop`, 0 when none does.
        uint32 BlockingTalent(Player const* player, std::vector<uint32> const& drop)
        {
            std::vector<uint32> talents;
            for (uint32 key : drop)
                for (uint32 talent : PurchaseTalents(key))
                    talents.push_back(talent);

            if (talents.empty())
                return 0;

            std::vector<HeldTalent> const held = HeldTalents(player);
            return HeldDependent(held, talents);
        }

        char const* NameOf(Player const* player, uint32 spellId)
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            return spellInfo ? spellInfo->SpellName[player->GetSession()->GetSessionDbcLocale()] : "?";
        }

        // 147A: tells the Hero what buying `key` took away (a system message; the client redraws from KN and PTS).
        void TellReplaced(Player* player, uint32 key, std::vector<uint32> const& replaced)
        {
            std::vector<uint32> const talents = PurchaseTalents(key);
            TalentEntry const* talentInfo = talents.empty() ? nullptr : sTalentStore.LookupEntry(talents.front());
            char const* talentName = talentInfo ? NameOf(player, talentInfo->RankID[0]) : "?";
            ChatHandler handler(player->GetSession());
            for (uint32 replacedKey : replaced)
            {
                std::span<Ability const* const> members = PurchaseMembers(replacedKey);
                if (!members.empty())
                    handler.PSendSysMessage("{} replaces {}: it was unlearned and its points refunded.", talentName,
                        NameOf(player, members.front()->spell));
            }
        }

        // The reason a purchase with no member to grant is refused: the asked member's own reason, or, when only a
        // fellow member stands in the way (Greater Blessing of Sanctuary needs Blessing of Sanctuary), a talent
        // threshold the purchase misses.
        Result RefusalReason(Player const* player, uint32 spellId, Ability const* ability)
        {
            Result result = ValidateLearn(spellId, ability, MakeContext(player, spellId));
            if (result != Result::Requires && result != Result::Ok)
                return result;

            uint32 const key = PurchaseKey(*ability);
            for (Ability const* member : PurchaseMembers(key))
            {
                if (member->kind != Kind::Talent)
                    continue;

                TalentHolding const holding = Holding(player, key, member->talent);
                if (holding.treePoints < holding.threshold)
                    return Result::Threshold;
            }

            return result == Result::Ok ? Result::Refused : result;
        }

        // The bot / GM path: the HC6 rules, one spell, every group.
        Result LearnOneSpell(Player* player, uint32 spellId, Ability const* ability)
        {
            Result result = ValidateLearn(spellId, ability, MakeContext(player, spellId, false));
            if (result != Result::Ok)
                return result;

            player->learnSpell(spellId);
            if (!player->HasSpell(spellId))
                return Result::Refused;

            // The line first, so the client has the tab when the spellbook rebuilds.
            uint32 const line = SkillLineForClass(ability->classId);
            if (!player->HasSkill(line))
                player->LearnDefaultSkill(line, 0);

            RefreshMechanics(player);
            return Result::Ok;
        }

        Result UnlearnOneSpell(Player* player, uint32 spellId, Ability const* ability)
        {
            Result result = ValidateUnlearn(spellId, ability, MakeContext(player, spellId, false));
            if (result != Result::Ok)
                return result;

            // removeSpell only takes a talent's dependents along, so the abilities that need this one (spell_required,
            // or the trainer's ReqAbility in hero_ability) go with it: a spell that needs a spell the Hero no longer
            // has would be dead in the book.
            std::vector<uint32> remove = UnlearnClosure(spellId, [player](uint32 spell)
            {
                std::vector<uint32> dependents;
                auto addIfKnownAbility = [&](uint32 id)
                {
                    Ability const* dependent = Find(id);
                    if (dependent && dependent->kind != Kind::Talent && player->HasSpell(id))
                        dependents.push_back(id);
                };

                auto [begin, end] = sSpellMgr->GetSpellsRequiringSpellBounds(spell);
                for (auto itr = begin; itr != end; ++itr)
                    addIfKnownAbility(itr->second);

                for (Ability const& other : GetTable())
                    if (other.reqSpell == spell)
                        addIfKnownAbility(other.spell);

                return dependents;
            });

            for (uint32 id : remove)
                player->removeSpell(id, SPEC_MASK_ALL, false);

            // Drops the class line if that was its last spell, and refreshes the class mechanics.
            SyncLines(player);
            return Result::Ok;
        }
    }

    bool SkipsEconomy(Player const* player)
    {
        WorldSession const* session = player->GetSession();
        return !session || session->IsSocketClosed();
    }

    void IndexTaughtSpells()
    {
        std::vector<std::pair<uint32, uint32>> spellKeys;
        for (Ability const& ability : GetTable())
            if (Find(ability.spell) == &ability)    // a spell listed twice keeps its first row
                for (uint32 id : MemberSpells(ability))
                    spellKeys.emplace_back(id, PurchaseKey(ability));

        SetTaughtSpells(spellKeys);
    }

    bool OwnsRow(Player const* player, Ability const& row)
    {
        return player->HasSpell(row.spell) && ShowsOwnership(row, PurchasesTeaching(row.spell));
    }

    Points GetPoints(Player const* player)
    {
        std::vector<Ability const*> owned;
        if (Hero::IsHero(player))
            for (Ability const& ability : GetTable())
                if (OwnsRow(player, ability))
                    owned.push_back(&ability);

        return CountPoints(player->GetLevel(), owned);
    }

    Context MakeContext(Player const* player, uint32 spellId, bool economy)
    {
        Context context;
        context.isHero = Hero::IsHero(player);
        context.level = player->GetLevel();
        context.raceMask = player->getRaceMask();
        context.inCombat = player->IsInCombat();
        context.known = player->HasSpell(spellId);
        // The trainer's rule (Trainer::Spell): every spell in spell_required (and the ReqAbility) must be known.
        context.requirementsMet = MissingRequirements(player, spellId).empty();
        context.isBot = !economy || SkipsEconomy(player);

        Ability const* ability = Find(spellId);
        if (context.isBot || !context.isHero || !ability)
            return context;

        // Owned through a row no other purchase teaches: a spell another purchase taught is no proof (review H3 H1).
        uint32 const key = PurchaseKey(*ability);
        context.known = OwnsPurchase(player, key);
        context.points = GetPoints(player);
        context.replaced = IsReplaced(player, key);
        // 147A: a buy is checked after the refund of what it takes away (LearnAbility drops it once granted).
        if (!context.known)
        {
            std::vector<Ability const*> dropped;
            for (uint32 droppedKey : PurchaseClosure(player, ReplacedBy(player, key)))
                if (!PurchaseMembers(droppedKey).empty())
                    dropped.push_back(PurchaseMembers(droppedKey).front());

            context.points = AfterRefund(context.points, dropped);
        }
        if (ability->kind == Kind::Talent)
        {
            TalentHolding const holding = Holding(player, key, ability->talent);
            context.treePoints = holding.treePoints;
            context.threshold = holding.threshold;
        }

        return context;
    }

    void RefreshMechanics(Player* player)
    {
        if (Hunter::IsHunterActor(player))
            Hunter::OnBeastMasteryTalentsChanged(player);

        DeathKnight::EnsureHeroRuneHaste(player);
        DeathKnight::EnsureHeroObliterateGuard(player, 0);
        SyncClassPassives(player);
    }

    void SyncClassPassives(Player* player)
    {
        if (!Hero::IsHero(player))
            return;

        for (ClassPassive const& entry : CLASS_PASSIVES)
        {
            if (!player->HasSpell(entry.ability))
                player->RemoveAurasDueToSpell(entry.passive);
            else if (!player->HasAura(entry.passive))
                player->AddAura(entry.passive, player);
        }
    }

    void SyncLines(Player* player)
    {
        if (!Hero::IsHero(player))
            return;

        // No table (the startup load found no rows): do nothing. An empty table must never read as "the Hero knows
        // nothing", which would drop every line and, with it, every class spell.
        bool const tableLoaded = !GetTable().empty();
        if (!tableLoaded)
            return;

        for (uint8 classId = 1; classId <= 11; ++classId)
        {
            if (!HasLine(classId))
                continue;

            // "Holds" is decided from the line's own SkillLineAbility rows against the spell map in every spec: that
            // is exactly what dropping the skill removes spells from (Player::SetSkill), so a drop loses nothing, and
            // it does not depend on the hero_ability table agreeing with the rows.
            uint32 const line = SkillLineForClass(classId);
            bool holdsSpell = false;
            for (SkillLineAbilityEntry const* pAbility : GetSkillLineAbilitiesBySkillLine(line))
            {
                auto itr = player->GetSpellMap().find(pAbility->Spell);
                if (itr != player->GetSpellMap().end() &&
                    IsKnownInAnySpec(itr->second->State == PLAYERSPELL_REMOVED, itr->second->specMask))
                {
                    holdsSpell = true;
                    break;
                }
            }

            switch (DecideLineAction(tableLoaded, player->HasSkill(line), holdsSpell))
            {
                case LineAction::Grant:
                    player->LearnDefaultSkill(line, 0);
                    break;
                case LineAction::Drop:
                    player->SetSkill(line, 0, 0, 0);
                    break;
                case LineAction::Keep:
                    break;
            }
        }

        RefreshMechanics(player);
    }

    void ScheduleSync(Player* player, bool syncFree)
    {
        if (!Hero::IsHero(player))
            return;

        uint8 const group = syncFree ? FREE_SYNC_EVENT_GROUP : SYNC_EVENT_GROUP;
        player->m_Events.CancelEventGroup(group);
        player->m_Events.AddEventAtOffset([player, syncFree]()
        {
            if (!player->IsInWorld())
                return;

            // SyncFree returns at once for bots and Classic (InEconomy).
            if (syncFree)
                SyncFree(player);

            SyncLines(player);
        }, 1ms, group);
    }

    Result LearnAbility(Player* player, uint32 spellId)
    {
        Ability const* ability = Find(spellId);
        if (!ability || !InEconomy(player))
            return LearnOneSpell(player, spellId, ability);

        // A human Hero buys the purchase: every member it may have now, in the active group (139A); the rest come as
        // they reach their level (SyncPurchases).
        uint32 const key = PurchaseKey(*ability);
        std::vector<uint32> const grant = Grantable(player, key);
        if (grant.empty())
            return RefusalReason(player, spellId, ability);

        // The rules read the asked member when it is granted now, else the first member granted (same category and
        // cost); its requirements come with the purchase.
        uint32 const checked = std::find(grant.begin(), grant.end(), spellId) != grant.end() ? spellId : grant.front();
        Context context = MakeContext(player, checked);
        context.requirementsMet = true;
        Result result = ValidateLearn(checked, Find(checked), context);
        if (result != Result::Ok)
            return result;

        // All or none: a member a script or the spell system refuses takes back what this purchase granted, so no
        // half purchase stays charged.
        uint8 const activeMask = player->GetActiveSpecMask();
        std::vector<uint32> const spells = SpellsOfMembers(grant);
        bool const granted = GrantAllOrNone(spells, [player](uint32 id) { return player->HasSpell(id); },
            [player, activeMask](uint32 id) { GrantSpell(player, id, activeMask); },
            [player, activeMask](uint32 id) { player->removeSpell(id, activeMask, false); });
        if (!granted || !player->HasSpell(checked))
        {
            SyncLines(player);
            return Result::Refused;
        }

        uint32 const line = SkillLineForClass(ability->classId);
        if (!player->HasSkill(line))
            player->LearnDefaultSkill(line, 0);

        // 147A: a talent ability takes away what it replaces (Legion's Call: Inferno and Ritual of Doom), refunded.
        std::vector<uint32> const replaced = ReplacedBy(player, key);
        if (!replaced.empty())
        {
            DropPurchases(player, replaced);
            TellReplaced(player, key, replaced);
        }

        // 149A: the first ability of a class brings its Free rows (Runic Focus). SyncLines also refreshes the
        // class mechanics.
        SyncFree(player);
        SyncLines(player);
        return Result::Ok;
    }

    Result UnlearnAbility(Player* player, uint32 spellId)
    {
        Ability const* ability = Find(spellId);
        if (!ability || !InEconomy(player))
            return UnlearnOneSpell(player, spellId, ability);

        // 146A: a talent the group holds keeps the talent abilities it depends on (the whole closure is checked).
        std::vector<uint32> const drop = PurchaseClosure(player, { PurchaseKey(*ability) });
        Context context = MakeContext(player, spellId);
        context.talentDepends = BlockingTalent(player, drop) != 0;
        Result result = ValidateUnlearn(spellId, ability, context);
        if (result != Result::Ok)
            return result;

        RemovePurchases(player, drop);

        // 149A: the last ability of a class takes its Free rows along. SyncLines drops the class line if that was its
        // last spell, and refreshes the class mechanics.
        SyncFree(player);
        SyncLines(player);
        return Result::Ok;
    }

    uint32 SyncPurchases(Player* player)
    {
        if (!InEconomy(player) || GetTable().empty())
            return 0;

        uint32 granted = 0;
        for (uint32 key : OwnedPurchases(player))
            if (PurchaseMembers(key).size() > 1)
                granted += GrantMembers(player, Grantable(player, key));

        return granted + SyncFree(player);
    }

    uint32 SyncFree(Player* player)
    {
        if (!InEconomy(player) || GetTable().empty())
            return 0;

        // Free (121A, 145A): every group, at its level, for the Hero's races; kept by the reset. 149A: only while the
        // Hero knows, in any group, a bought ability of the row's class.
        uint32 changed = 0;
        uint8 const level = player->GetLevel();
        uint32 const raceMask = player->getRaceMask();
        auto const knows = [player](uint32 spell) { return KnownInAnyGroup(player, spell); };
        for (Ability const& ability : GetTable())
        {
            if (ability.category != Category::Free)
                continue;

            if (!FreeRowWanted(ability, GetTable(), knows))
            {
                if (KnownInAnyGroup(player, ability.spell))
                {
                    player->removeSpell(ability.spell, SPEC_MASK_ALL, false);
                    ++changed;
                }

                continue;
            }

            if (MemberEligible(ability, level, raceMask, 0, 0) && MissingRequirements(player, ability.spell).empty() &&
                GrantSpell(player, ability.spell, SPEC_MASK_ALL))
                ++changed;
        }

        return changed;
    }

    uint32 DropLostThresholds(Player* player)
    {
        if (!InEconomy(player))
            return 0;

        std::vector<TalentHolding> holdings;
        for (uint32 key : OwnedPurchases(player))
            for (Ability const* member : PurchaseMembers(key))
                if (member->kind == Kind::Talent && member->talent)
                    holdings.push_back(Holding(player, key, member->talent));

        std::vector<uint32> const drop = PurchasesBelowThreshold(holdings);
        if (drop.empty())
            return 0;

        DropPurchases(player, drop);
        SyncFree(player);
        SyncLines(player);
        return uint32(drop.size());
    }

    void ScheduleThresholdCheck(Player* player, void (*onDropped)(Player*))
    {
        if (!InEconomy(player))
            return;

        player->m_Events.CancelEventGroup(THRESHOLD_EVENT_GROUP);
        player->m_Events.AddEventAtOffset([player, onDropped]()
        {
            if (player->IsInWorld() && DropLostThresholds(player) && onDropped)
                onDropped(player);
        }, 1ms, THRESHOLD_EVENT_GROUP);
    }

    void ReapplyPassives(Player* player)
    {
        SyncClassPassives(player);

        // Only a human Hero holds per-group abilities; a bot's are in every group.
        if (!InEconomy(player))
            return;

        for (Ability const& ability : GetTable())
        {
            if (!player->HasSpell(ability.spell) || player->HasAura(ability.spell))
                continue;

            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(ability.spell);
            if (spellInfo && spellInfo->IsPassive() && player->IsNeedCastPassiveSpellAtLearn(spellInfo))
                player->CastSpell(player, ability.spell, true);
        }
    }

    bool KnowsTalentAbility(Player const* player, uint32 talentId)
    {
        if (!Hero::IsHero(player))
            return false;

        for (Ability const* row : TalentRows(talentId))
            if (OwnsRow(player, *row))
                return true;

        return false;
    }

    bool RefusesTalentPoint(Player const* player, uint32 talentId)
    {
        return InEconomy(player) && !TalentRows(talentId).empty();
    }

    ResetOutcome DeployReset(Player* player)
    {
        ResetOutcome outcome;
        if (!InEconomy(player) || GetTable().empty())
            return outcome;

        // The talent abilities this pass unlearns: every one the Hero knows in any group that no group holds as a
        // talent (those keep their spells, below).
        std::vector<uint32> asTalents;
        for (auto const& [spellId, talent] : player->GetTalentMap())
            if (talent && talent->State != PLAYERSPELL_REMOVED && talent->specMask &&
                !TalentRows(talent->talentID).empty())
                asTalents.push_back(talent->talentID);

        std::vector<uint32> unlearnedTalents;
        for (Ability const& ability : GetTable())
            if (ability.kind == Kind::Talent && KnownInAnyGroup(player, ability.spell) &&
                std::find(asTalents.begin(), asTalents.end(), ability.talent) == asTalents.end() &&
                std::find(unlearnedTalents.begin(), unlearnedTalents.end(), ability.talent) == unlearnedTalents.end())
                unlearnedTalents.push_back(ability.talent);

        // 141A: a talent ability bought with a talent point is refunded with the talents. 146A: a held talent that
        // depends on a talent ability this pass unlearns goes with the talents too, as no unlearn may leave it dead.
        // resetTalents resets the active group only; no live Hero has a second group, so a talent ability held in an
        // inactive group is left as it is, with its spells (below), and logged.
        std::vector<HeldTalent> const held = HeldTalents(player);
        outcome.talentReset = DeployTalentReset(held, unlearnedTalents,
            [](uint32 talent) { return !TalentRows(talent).empty(); });
        if (outcome.talentReset != TalentReset::None)
        {
            player->resetTalents(true);
            player->SendTalentsInfoData(false);
        }

        // The talent abilities still held as talents (an inactive group): their spells belong to the talent.
        std::vector<uint32> heldTalents;
        for (auto const& [spellId, talent] : player->GetTalentMap())
        {
            if (!talent || talent->State == PLAYERSPELL_REMOVED || !talent->specMask ||
                TalentRows(talent->talentID).empty())
                continue;

            heldTalents.push_back(talent->talentID);
            LOG_WARN("entities.player", "Hero ability reset: {} holds talent ability {} as a talent in an inactive "
                "talent group; the talent and its spells are kept", player->GetGUID().ToString(), talent->talentID);
        }

        // 124A: every ability in every group, system spells (never table rows) and Free rows kept.
        for (Ability const& ability : GetTable())
        {
            if (ability.category == Category::Free)
                continue;

            if (ability.kind == Kind::Talent &&
                std::find(heldTalents.begin(), heldTalents.end(), ability.talent) != heldTalents.end())
                continue;

            bool removed = false;
            for (uint32 id : MemberSpells(ability))
            {
                auto itr = player->GetSpellMap().find(id);
                if (itr == player->GetSpellMap().end() ||
                    !IsKnownInAnySpec(itr->second->State == PLAYERSPELL_REMOVED, itr->second->specMask))
                    continue;

                player->removeSpell(id, SPEC_MASK_ALL, false);
                removed = true;
            }

            if (removed)
                ++outcome.unlearned;
        }

        SyncPurchases(player);
        SyncLines(player);
        return outcome;
    }

    std::vector<uint32> PurchaseSpells(Player const* player, uint8 group)
    {
        std::vector<uint32> spells;
        if (!Hero::IsHero(player))
            return spells;

        std::vector<uint32> keys;
        for (Ability const& ability : GetTable())
        {
            if (ability.category == Category::Free)
                continue;

            // OwnsRow for any group: known there, and taught by no other purchase
            auto itr = player->GetSpellMap().find(ability.spell);
            if (itr == player->GetSpellMap().end() || itr->second->State == PLAYERSPELL_REMOVED ||
                !itr->second->IsInSpec(group) || !ShowsOwnership(ability, PurchasesTeaching(ability.spell)))
                continue;

            uint32 const key = PurchaseKey(ability);
            if (std::find(keys.begin(), keys.end(), key) != keys.end())
                continue;

            keys.push_back(key);
            spells.push_back(ability.spell);
        }

        return spells;
    }

    uint32 ClearActiveGroup(Player* player)
    {
        if (!InEconomy(player) || GetTable().empty())
            return 0;

        std::vector<uint32> const owned = OwnedPurchases(player);
        RemovePurchases(player, owned);
        SyncFree(player);
        SyncLines(player);
        return uint32(owned.size());
    }

    uint32 LearnAllAvailable(Player* player, uint8 onlyClass)
    {
        if (!Hero::IsHero(player))
            return 0;

        // A spell that needs another one (Demoralizing Roar needs Bear Form) can come before it in the table, so go
        // round until a pass learns nothing.
        uint32 learned = 0;
        bool progress = true;
        while (progress)
        {
            progress = false;
            for (Ability const& ability : GetTable())
            {
                if (!PassesClassFilter(ability, onlyClass))
                    continue;

                Context context = MakeContext(player, ability.spell, false);
                context.inCombat = false;   // a GM tool: combat does not stop it
                if (ValidateLearn(ability.spell, &ability, context) != Result::Ok)
                    continue;

                player->learnSpell(ability.spell);
                if (player->HasSpell(ability.spell))
                {
                    ++learned;
                    progress = true;
                }
            }
        }

        SyncLines(player);
        return learned;
    }

    bool LearnAllMyClassCommand(ChatHandler* handler)
    {
        handler->PSendSysMessage("Learned {} Hero abilities.", LearnAllAvailable(handler->GetPlayer()));
        return true;
    }
}
