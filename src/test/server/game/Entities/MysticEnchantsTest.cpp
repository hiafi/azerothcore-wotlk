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

// Custom: Class Advancement UI H4, enchants - pins the pure rules (MysticEnchants.h, SavedBuilds.h CheckEdit): the
// slot count by level (181), the slots text, the slot rules with the duplicate rule (197A, H4 ruling 207A), the clause
// gating mask (190A) and its requirement groups, the proc chance multiplier (198B: 15%), the LIB message, and for the
// classless enchants P1 OriginalOf and which taught spells to teach and remove. No Player or world is needed.

#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
using namespace MysticEnchants;

// The Evoker's clause requirements, as write_mystic_enchants.py generates them.
std::vector<ClauseRequirements> const EvokerClauses = {
    { { { RequirementKind::Spell, SPELL_MISSILE_BARRAGE_R1 }, { RequirementKind::Spell, SPELL_BRAIN_FREEZE_R1 } } },
    { { { RequirementKind::Spell, SPELL_BRAIN_FREEZE_R1 } } },
    { { { RequirementKind::Spell, SPELL_MISSILE_BARRAGE_R1 } } },
};

uint32 MaskOwning(std::set<uint32> const& owned)
{
    return ClauseMask(EvokerClauses, [&owned](Requirement const& requirement)
    {
        return requirement.kind == RequirementKind::Spell && owned.contains(requirement.value);
    });
}

TEST(MysticEnchantsTest, CodesKeepTheProtocolNumbers)
{
    EXPECT_EQ(uint32(Code::Ok), 0u);
    EXPECT_EQ(uint32(Code::InCombat), 1u);
    EXPECT_EQ(uint32(Code::BossDead), 2u);
    EXPECT_EQ(uint32(Code::Battleground), 3u);
    EXPECT_EQ(uint32(Code::Dead), 4u);
    EXPECT_EQ(uint32(Code::Mounted), 16u);
    EXPECT_EQ(uint32(Code::Busy), 20u);
    EXPECT_EQ(uint32(Code::Malformed), 21u);
    EXPECT_EQ(uint32(Code::NotInLibrary), 30u);
    EXPECT_EQ(uint32(Code::SlotLocked), 31u);
    EXPECT_EQ(uint32(Code::BadSlot), 32u);
    EXPECT_EQ(uint32(Code::AlreadySlotted), 33u);
    EXPECT_EQ(uint32(Code::EnchantsOff), 34u);
}

TEST(MysticEnchantsTest, OneSlotPerTenLevelsFromThirty)
{
    EXPECT_EQ(SlotCount(1), 0);
    EXPECT_EQ(SlotCount(29), 0);
    EXPECT_EQ(SlotCount(30), 1);
    EXPECT_EQ(SlotCount(39), 1);
    EXPECT_EQ(SlotCount(40), 2);
    EXPECT_EQ(SlotCount(59), 3);
    EXPECT_EQ(SlotCount(60), 4);
    EXPECT_EQ(SlotCount(70), 5);
    EXPECT_EQ(SlotCount(79), 5);
    EXPECT_EQ(SlotCount(80), 6);
    EXPECT_EQ(SlotCount(255), 6);
}

TEST(MysticEnchantsTest, UnlockLevels)
{
    EXPECT_EQ(SlotUnlockLevel(1), 30);
    EXPECT_EQ(SlotUnlockLevel(4), 60);
    EXPECT_EQ(SlotUnlockLevel(6), 80);
    EXPECT_EQ(NextUnlockLevel(1), 30);
    EXPECT_EQ(NextUnlockLevel(30), 40);
    EXPECT_EQ(NextUnlockLevel(65), 70);
    EXPECT_EQ(NextUnlockLevel(79), 80);
    EXPECT_EQ(NextUnlockLevel(80), 0);
}

TEST(MysticEnchantsTest, SlotsTextParses)
{
    Slots const empty{};
    EXPECT_EQ(ParseSlots(""), empty);                       // an H5 row written before H4
    EXPECT_EQ(ParseSlots("0,0,0,0,0,0"), empty);

    Slots full{ 1, 0, 7, 0, 0, 65535 };
    EXPECT_EQ(ParseSlots("1,0,7,0,0,65535"), full);
    EXPECT_EQ(SerializeSlots(full), "1,0,7,0,0,65535");
    EXPECT_EQ(ParseSlots(SerializeSlots(full)), full);
    EXPECT_EQ(SerializeSlots(empty), "0,0,0,0,0,0");

    Slots shortText{ 3, 2 };
    EXPECT_EQ(ParseSlots("3,2"), shortText);                // missing entries are empty slots

    EXPECT_FALSE(ParseSlots("1,2,3,4,5,6,7"));             // more than six
    EXPECT_FALSE(ParseSlots("1,,0"));
    EXPECT_FALSE(ParseSlots("a"));
    EXPECT_FALSE(ParseSlots("1;2"));
    EXPECT_FALSE(ParseSlots("-1"));
    EXPECT_FALSE(ParseSlots("65536"));                      // the library column is a SMALLINT UNSIGNED
}

TEST(MysticEnchantsTest, SlotRules)
{
    Slots slots{ 1, 2, 0, 0, 0, 0 };
    // Not a slot.
    EXPECT_EQ(CheckSlot(slots, 0, 3, 80, true), Code::BadSlot);
    EXPECT_EQ(CheckSlot(slots, 7, 3, 80, true), Code::BadSlot);
    // Not in the library (an id 0 is no enchant).
    EXPECT_EQ(CheckSlot(slots, 3, 3, 80, false), Code::NotInLibrary);
    EXPECT_EQ(CheckSlot(slots, 3, 0, 80, true), Code::NotInLibrary);
    // 181: slot 3 opens at 50.
    EXPECT_EQ(CheckSlot(slots, 3, 3, 49, true), Code::SlotLocked);
    EXPECT_EQ(CheckSlot(slots, 3, 3, 50, true), Code::Ok);
    EXPECT_EQ(CheckSlot(slots, 1, 3, 29, true), Code::SlotLocked);
    // H4 ruling 207A: the same enchant in another slot is refused; in its own slot it is no change.
    EXPECT_EQ(CheckSlot(slots, 3, 1, 80, true), Code::AlreadySlotted);
    EXPECT_EQ(CheckSlot(slots, 1, 1, 80, true), Code::Ok);
    EXPECT_EQ(CheckSlot(slots, 2, 1, 80, true), Code::AlreadySlotted);
    // 197A: replacing a slotted enchant with another library enchant.
    EXPECT_EQ(CheckSlot(slots, 1, 3, 80, true), Code::Ok);
}

TEST(MysticEnchantsTest, DuplicateRuleIgnoresTheChangedSlot)
{
    Slots const slots{ 1, 0, 0, 0, 0, 4 };
    EXPECT_TRUE(SlottedElsewhere(slots, 2, 1));
    EXPECT_FALSE(SlottedElsewhere(slots, 1, 1));
    EXPECT_TRUE(SlottedElsewhere(slots, 1, 4));
    EXPECT_FALSE(SlottedElsewhere(slots, 6, 4));
    EXPECT_FALSE(SlottedElsewhere(slots, 3, 9));
}

TEST(MysticEnchantsTest, UnslotAnySlotNumber)
{
    EXPECT_EQ(CheckUnslot(1), Code::Ok);
    EXPECT_EQ(CheckUnslot(6), Code::Ok);    // a locked slot may be emptied too
    EXPECT_EQ(CheckUnslot(0), Code::BadSlot);
    EXPECT_EQ(CheckUnslot(7), Code::BadSlot);
}

TEST(MysticEnchantsTest, ActiveEnchantsAreOpenLibrarySlotsOnce)
{
    Slots const slots{ 1, 2, 3, 0, 5, 6 };
    auto const all = [](uint32) { return true; };
    EXPECT_EQ(ActiveEnchants(slots, 29, all), std::vector<uint32>{});
    EXPECT_EQ(ActiveEnchants(slots, 30, all), std::vector<uint32>{ 1 });
    EXPECT_EQ(ActiveEnchants(slots, 50, all), (std::vector<uint32>{ 1, 2, 3 }));
    EXPECT_EQ(ActiveEnchants(slots, 80, all), (std::vector<uint32>{ 1, 2, 3, 5, 6 }));

    // A slot naming an enchant the library lost (a GM unlearn) is off.
    EXPECT_EQ(ActiveEnchants(slots, 80, [](uint32 id) { return id != 2; }), (std::vector<uint32>{ 1, 3, 5, 6 }));

    // The same enchant twice (a hand-edited row) is on once.
    Slots const twice{ 4, 4, 0, 0, 0, 0 };
    EXPECT_EQ(ActiveEnchants(twice, 80, all), std::vector<uint32>{ 4 });
}

TEST(MysticEnchantsTest, EvokerClauseGating)
{
    // 190A: each clause works alone when its requirement is owned.
    EXPECT_EQ(MaskOwning({}), 0u);
    EXPECT_EQ(MaskOwning({ SPELL_MISSILE_BARRAGE_R1 }), 0b101u);    // clause 1 (its Missile Barrage half) and 3
    EXPECT_EQ(MaskOwning({ SPELL_BRAIN_FREEZE_R1 }), 0b011u);       // clause 1 (its Brain Freeze half) and 2
    EXPECT_EQ(MaskOwning({ SPELL_MISSILE_BARRAGE_R1, SPELL_BRAIN_FREEZE_R1 }), 0b111u);
    EXPECT_EQ(MaskOwning({ 133, 5143 }), 0u);                       // Fireball and Arcane Missiles alone: nothing

    uint32 const mask = MaskOwning({ SPELL_BRAIN_FREEZE_R1 });
    EXPECT_TRUE(HasClause(mask, EVOKER_CLAUSE_PROC_CHANCE));
    EXPECT_TRUE(HasClause(mask, EVOKER_CLAUSE_CRIT));
    EXPECT_FALSE(HasClause(mask, EVOKER_CLAUSE_HASTE));
    EXPECT_FALSE(HasClause(mask, 0));
    EXPECT_FALSE(HasClause(0xFFFFFFFFu, 33));
}

TEST(MysticEnchantsTest, ClauseWithoutRequirementIsAlwaysUsable)
{
    std::vector<ClauseRequirements> const clauses = { {}, { { { RequirementKind::Spell, 100 } } } };
    EXPECT_EQ(ClauseMask(clauses, [](Requirement const&) { return false; }), 0b01u);
    EXPECT_EQ(ClauseMask(clauses, [](Requirement const&) { return true; }), 0b11u);
}

TEST(MysticEnchantsTest, EveryGroupIsNeededAndAnyOfAGroupMeetsIt)
{
    Requirement const shadowfury{ RequirementKind::Spell, 30283 };
    Requirement const shadowBolt{ RequirementKind::Spell, 686 };
    Requirement const shadowburn{ RequirementKind::Spell, 17877 };
    ClauseRequirements const clause = { { shadowfury }, { shadowBolt, shadowburn } };
    auto const usable = [&clause](std::vector<Requirement> const& met)
    {
        return ClauseUsable(clause, [&met](Requirement const& requirement)
        {
            return std::find(met.begin(), met.end(), requirement) != met.end();
        });
    };

    EXPECT_FALSE(usable({}));
    EXPECT_FALSE(usable({ shadowfury }));
    EXPECT_FALSE(usable({ shadowBolt, shadowburn }));
    EXPECT_TRUE(usable({ shadowfury, shadowBolt }));
    EXPECT_TRUE(usable({ shadowfury, shadowburn }));
}

TEST(MysticEnchantsTest, RequirementKindsAreTold)
{
    // The same number as another kind is another requirement (an enchant 2 is not a spell 2).
    std::vector<ClauseRequirements> const clauses = {
        { { { RequirementKind::Spell, 2 } } },
        { { { RequirementKind::OffhandWeapon, 0 } } },
        { { { RequirementKind::Enchant, ENCHANT_PURE_SHADOW } } },
        { { { RequirementKind::Shield, 0 } } },
        { { { RequirementKind::StatFocus, 222203 } } },
        { { { RequirementKind::Polearm, 0 } } },
        { { { RequirementKind::ClothChest, 0 } } },
    };
    auto const only = [&clauses](RequirementKind kind)
    {
        return ClauseMask(clauses, [kind](Requirement const& requirement) { return requirement.kind == kind; });
    };

    EXPECT_EQ(only(RequirementKind::Spell), 0b001u);
    EXPECT_EQ(only(RequirementKind::OffhandWeapon), 0b010u);
    EXPECT_EQ(only(RequirementKind::Enchant), 0b100u);
    EXPECT_EQ(only(RequirementKind::Shield), 0b1000u);  // an off-hand weapon is not a shield
    EXPECT_EQ(only(RequirementKind::StatFocus), 0b10000u);
    EXPECT_EQ(only(RequirementKind::Polearm), 0b100000u);
    EXPECT_EQ(only(RequirementKind::ClothChest), 0b1000000u);

    // The numbers in the table (lib/mystic_enchants_types.py KIND_POLEARM, KIND_CLOTH_CHEST).
    EXPECT_EQ(uint8(RequirementKind::Polearm), 5);
    EXPECT_EQ(uint8(RequirementKind::ClothChest), 6);
}

TEST(MysticEnchantsTest, OnlyAClauseAuraThatNeedsAFocusFollowsIt)
{
    auto const spirit = [](Requirement const& r) { return r.kind == RequirementKind::StatFocus && r.value == 222203; };
    auto const strength = [](Requirement const& r)
    {
        return r.kind == RequirementKind::StatFocus && r.value == 222200;
    };
    ClauseRequirements const conversion = { { { RequirementKind::StatFocus, 222203 } } };
    EXPECT_TRUE(NeedsFocus(conversion));
    EXPECT_TRUE(ClauseAuraOn(conversion, spirit));
    EXPECT_FALSE(ClauseAuraOn(conversion, strength));

    // Every other clause aura is on while the enchant is on, usable or not
    ClauseRequirements const plain = { { { RequirementKind::Spell, 686 } } };
    EXPECT_FALSE(NeedsFocus(plain));
    EXPECT_FALSE(NeedsFocus({}));
    EXPECT_TRUE(ClauseAuraOn(plain, strength));
    EXPECT_TRUE(ClauseAuraOn({}, strength));
    EXPECT_FALSE(ClauseAuraOn({ {}, plain.front() }, spirit));  // a group with no valid row

    // Beside a focus, only the focus decides the aura; the clause itself needs both
    ClauseRequirements const both = { { { RequirementKind::StatFocus, 222203 } }, { { RequirementKind::Spell, 686 } } };
    EXPECT_TRUE(ClauseAuraOn(both, spirit));
    EXPECT_FALSE(ClauseUsable(both, spirit));
}

TEST(MysticEnchantsTest, AGroupWithNoValidRequirementIsNeverMet)
{
    std::vector<ClauseRequirements> const clauses = { { {} }, { {}, { { RequirementKind::Spell, 100 } } } };
    EXPECT_EQ(ClauseMask(clauses, [](Requirement const&) { return true; }), 0u);
}

TEST(MysticEnchantsTest, AnAddedSpellCountsAsItsOriginal)
{
    EnchantSpellMap added;
    added[226361] = { ENCHANT_ICE_LASH, 226361, 60103, true, 7 };
    added[226342] = { ENCHANT_HARBINGER, 226342, 0, true, 11 };
    EXPECT_EQ(OriginalIn(added, 226361), 60103u);
    EXPECT_EQ(OriginalIn(added, 226342), 226342u);  // it counts as nothing else
    EXPECT_EQ(OriginalIn(added, 60103), 60103u);
    EXPECT_EQ(OriginalIn(added, 0), 0u);
    EXPECT_EQ(OriginalIn({}, 133), 133u);
}

TEST(MysticEnchantsTest, TaughtSpellsFollowTheEnchantsThatAreOn)
{
    std::vector<uint32> const taught = { 10, 20, 30, 40 };
    std::set<uint32> known;
    std::set<uint32> temporary;
    auto const change = [&](std::vector<uint32> const& wanted)
    {
        return ChangeTaught(wanted, taught, [&known](uint32 spell) { return known.contains(spell); },
            [&temporary](uint32 spell) { return temporary.contains(spell); });
    };

    // Turned on: taught, once each.
    EXPECT_EQ(change({ 10, 20, 10 }).teach, (std::vector<uint32>{ 10, 20 }));
    EXPECT_TRUE(change({ 10, 20 }).remove.empty());

    // No change while it stays on.
    known = temporary = { 10, 20 };
    EXPECT_TRUE(change({ 10, 20 }).teach.empty());
    EXPECT_TRUE(change({ 10, 20 }).remove.empty());

    // One turned off, another on.
    EXPECT_EQ(change({ 20, 30 }).teach, std::vector<uint32>{ 30 });
    EXPECT_EQ(change({ 20, 30 }).remove, std::vector<uint32>{ 10 });

    // A spell also known permanently stays, and one that is no enchant's is never touched.
    known = { 10, 40, 99 };
    temporary = { 10, 99 };
    EXPECT_EQ(change({}).remove, std::vector<uint32>{ 10 });
    EXPECT_TRUE(change({ 40 }).teach.empty());
}

TEST(MysticEnchantsTest, ProcChanceMultipliesLikeProcChance)
{
    // H4 ruling 198B ruled 15%: listed x (1 + Proc Chance) x 1.15.
    EXPECT_FLOAT_EQ(ProcChanceMultiplier(15), 1.15f);
    EXPECT_NEAR(35.0f * ProcChanceMultiplier(15), 40.25f, 1e-4);            // Missile Barrage on Arcane Blast
    // its half roll (Frostbolt, Fireball, Barrage)
    EXPECT_NEAR(35.0f * ProcChanceMultiplier(15) * 0.5f, 20.125f, 1e-4);
    EXPECT_NEAR(30.0f * ProcChanceMultiplier(15), 34.5f, 1e-4);             // Brain Freeze rank 3 (GS5 P2)
    EXPECT_NEAR(35.0f * (1.0f + 20.0f / 100.0f) * ProcChanceMultiplier(15), 48.3f, 1e-4);  // with 20% Proc Chance
    EXPECT_FLOAT_EQ(ProcChanceMultiplier(0), 1.0f);
    EXPECT_FLOAT_EQ(ProcChanceMultiplier(-10), 1.0f);
}

TEST(MysticEnchantsTest, EditRulesFollowTheSwapOrder)
{
    using SavedBuilds::EditState;
    EXPECT_EQ(SavedBuilds::CheckEdit(EditState{}), Code::Ok);

    EditState state;
    state.loadPending = true;
    state.alive = false;
    state.inCombat = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::Busy);
    state.loadPending = false;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::Dead);
    state.alive = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::InCombat);
    state.inCombat = false;
    state.flying = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::Mounted);
    state.flying = false;
    state.battlegroundRunning = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::Battleground);
    state.battlegroundRunning = false;
    state.bossDead = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(state), Code::BossDead);

    EditState teleport;
    teleport.teleportingFar = true;
    EXPECT_EQ(SavedBuilds::CheckEdit(teleport), Code::Busy);
}

TEST(MysticEnchantsTest, LibraryBodies)
{
    EXPECT_EQ(LibraryBodies({}, 240), std::vector<std::string>{ "LIB;1/1;" });

    std::vector<std::pair<uint32, uint32>> const one = { { 1, 7 } };
    EXPECT_EQ(LibraryBodies(one, 240), std::vector<std::string>{ "LIB;1/1;1:7" });

    std::vector<std::pair<uint32, uint32>> many;
    for (uint32 id = 1; id <= 60; ++id)
        many.emplace_back(id, 0xFFFFFFFFu);

    std::vector<std::string> const bodies = LibraryBodies(many, 240);
    ASSERT_GT(bodies.size(), 1u);
    std::size_t entries = 0;
    for (std::size_t i = 0; i < bodies.size(); ++i)
    {
        EXPECT_LE(bodies[i].size(), 240u);
        std::string const head = "LIB;" + std::to_string(i + 1) + '/' + std::to_string(bodies.size()) + ';';
        EXPECT_EQ(bodies[i].rfind(head, 0), 0u);
        std::string const payload = bodies[i].substr(head.size());
        entries += SavedBuilds::SplitItems(payload, ',').size();
    }

    EXPECT_EQ(entries, many.size());
}
}
