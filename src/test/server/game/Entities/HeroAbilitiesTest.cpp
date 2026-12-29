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

// Custom: Classless Hero HC6 - pins the ability selector's rules (decisions 46-50): who may learn and unlearn which
// spell, when. The rules take plain values, so no Player is needed. Class Advancement UI H3 adds the ability point
// economy (rulings 120-145): pools, caps, flavor, packages, talent thresholds, Automatic, bots skipping it; rulings
// 146-149A: a held talent keeps its prerequisite ability, Legion's Call replaces, level 10, Free by class.

#include "HeroAbilities.h"
#include "Generated/PaladinData.h"
#include "Generated/WarriorData.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"
#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{
using namespace Hero::Abilities;

constexpr uint32 FIREBALL = 133;        // a mage start spell
constexpr uint32 FROSTBOLT = 116;       // a mage trainer spell
constexpr uint32 HEROIC_STRIKE = 78;
constexpr uint32 TALENT_SPELL = 12345;
constexpr uint32 UNLISTED_SPELL = 99999;
constexpr uint32 NIGHT_ELF_ONLY = 20580;    // a faction spell

constexpr uint32 HUMAN_BIT = 1 << (RACE_HUMAN - 1);
constexpr uint32 NIGHTELF_BIT = 1 << (RACE_NIGHTELF - 1);

Ability MakeAbility(uint32 spell, uint8 classId, uint8 level, Kind kind = Kind::Trainer, uint32 raceMask = 0)
{
    Ability ability;
    ability.spell = spell;
    ability.classId = classId;
    ability.level = level;
    ability.kind = kind;
    ability.raceMask = raceMask;
    ability.skillLine = SkillLineForClass(classId);
    return ability;
}

// A level 20 human Hero out of combat that does not know the spell.
Context HeroContext()
{
    Context context;
    context.isHero = true;
    context.level = 20;
    context.raceMask = HUMAN_BIT;
    return context;
}

TEST(HeroAbilitiesTest, EveryClassHasItsOwnSkillLine)
{
    std::set<uint32> lines;
    for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST, CLASS_DEATH_KNIGHT,
                           CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID })
        lines.insert(SkillLineForClass(classId));

    EXPECT_EQ(lines.size(), 10u);
    EXPECT_EQ(SkillLineForClass(CLASS_WARRIOR), 1001u);
    EXPECT_EQ(SkillLineForClass(CLASS_DRUID), 1011u);
    EXPECT_EQ(lines.count(1010), 0u);   // the Hero's own id has no line
}

TEST(HeroAbilitiesTest, AHeroLearnsAnAbilityAtItsLevel)
{
    Ability const ability = MakeAbility(FROSTBOLT, CLASS_MAGE, 20);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, HeroContext()), Result::Ok);
}

TEST(HeroAbilitiesTest, TheLevelGateRefusesBelowTheAbilityLevelOnly)
{
    Ability ability = MakeAbility(FROSTBOLT, CLASS_MAGE, 21);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, HeroContext()), Result::Level);

    ability.level = 20;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, HeroContext()), Result::Ok);

    ability.level = 1;
    Context context = HeroContext();
    context.level = 1;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, OnlyAHeroUsesThePath)
{
    Ability const ability = MakeAbility(FIREBALL, CLASS_MAGE, 1, Kind::Start);
    Context context = HeroContext();
    context.isHero = false;
    EXPECT_EQ(ValidateLearn(FIREBALL, &ability, context), Result::NotHero);
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(FIREBALL, &ability, context), Result::NotHero);
}

TEST(HeroAbilitiesTest, ASpellOutsideTheTableIsUnknown)
{
    EXPECT_EQ(ValidateLearn(UNLISTED_SPELL, nullptr, HeroContext()), Result::Unknown);
    Context context = HeroContext();
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(UNLISTED_SPELL, nullptr, context), Result::Unknown);
}

TEST(HeroAbilitiesTest, TheSystemSpellsAreNeverLearnedOrUnlearned)
{
    for (uint32 spell : { 203052u, 203053u, 203055u })
    {
        EXPECT_TRUE(IsSystemSpell(spell));
        // Not in the table, and also when a (wrong) table row exists, and when the Hero holds it.
        Ability const row = MakeAbility(spell, CLASS_DEATH_KNIGHT, 1, Kind::Start);
        Context context = HeroContext();
        EXPECT_EQ(ValidateLearn(spell, nullptr, context), Result::SystemSpell) << spell;
        EXPECT_EQ(ValidateLearn(spell, &row, context), Result::SystemSpell) << spell;
        context.known = true;
        EXPECT_EQ(ValidateUnlearn(spell, nullptr, context), Result::SystemSpell) << spell;
        EXPECT_EQ(ValidateUnlearn(spell, &row, context), Result::SystemSpell) << spell;
    }

    EXPECT_FALSE(IsSystemSpell(FIREBALL));
    EXPECT_FALSE(IsSystemSpell(203054));    // the gap between the sync and the guard is not a system spell
}

// A parry gives a Hero no Overpower charge without Overpower Training: the passives a stock class gets from its line.
TEST(HeroAbilitiesTest, TheHiddenClassPassivesFollowTheirAbility)
{
    std::map<uint32, uint32> passives;
    for (ClassPassive const& entry : CLASS_PASSIVES)
    {
        EXPECT_TRUE(passives.emplace(entry.ability, entry.passive).second) << entry.ability;
        EXPECT_FALSE(IsSystemSpell(entry.passive)) << entry.passive;
    }

    std::map<uint32, uint32> const expected =
    {
        { WarriorData::SPELL_OVERPOWER, WarriorData::SPELL_OVERPOWER_TRAINING },
        { WarriorData::SPELL_VICTORY_RUSH, 32215 },     // Victorious State, a stock spell
        { PaladinData::SPELL_HOLY_SHOCK, PaladinData::SPELL_HOLY_SHOCK_RESOLVER },
    };
    EXPECT_EQ(passives, expected);
}

// H3: only a bot (and the GM bulk learn) still gets a talent ability through its talent only.
TEST(HeroAbilitiesTest, ATalentAbilityIsRefusedBothWaysForABot)
{
    Ability const ability = MakeAbility(TALENT_SPELL, CLASS_MAGE, 0, Kind::Talent);
    Context context = HeroContext();
    context.isBot = true;
    EXPECT_EQ(ValidateLearn(TALENT_SPELL, &ability, context), Result::TalentOnly);
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(TALENT_SPELL, &ability, context), Result::TalentOnly);
    // Refused before the combat and level checks, so the answer does not depend on the Hero's state.
    context.inCombat = true;
    EXPECT_EQ(ValidateUnlearn(TALENT_SPELL, &ability, context), Result::TalentOnly);
    context.level = 1;
    EXPECT_EQ(ValidateLearn(TALENT_SPELL, &ability, context), Result::TalentOnly);
}

TEST(HeroAbilitiesTest, CombatRefusesBothWays)
{
    Ability const ability = MakeAbility(FROSTBOLT, CLASS_MAGE, 4);
    Context context = HeroContext();
    context.inCombat = true;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Combat);
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(FROSTBOLT, &ability, context), Result::Combat);

    context.inCombat = false;
    EXPECT_EQ(ValidateUnlearn(FROSTBOLT, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, UnlearnNeedsNoLevelAndNoRace)
{
    // A Hero that holds a spell above its level (a GM learn) or of another race (a race change) may drop it.
    Ability const ability = MakeAbility(NIGHT_ELF_ONLY, CLASS_MAGE, 60, Kind::Trainer, NIGHTELF_BIT);
    Context context = HeroContext();
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(NIGHT_ELF_ONLY, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, AFactionAbilityNeedsItsRace)
{
    Ability const ability = MakeAbility(NIGHT_ELF_ONLY, CLASS_DRUID, 1, Kind::Start, NIGHTELF_BIT);
    Context context = HeroContext();
    EXPECT_EQ(ValidateLearn(NIGHT_ELF_ONLY, &ability, context), Result::Race);
    context.raceMask = NIGHTELF_BIT;
    EXPECT_EQ(ValidateLearn(NIGHT_ELF_ONLY, &ability, context), Result::Ok);

    // A mask of several races lets any of them in; a zero mask lets every race in.
    Ability const both = MakeAbility(NIGHT_ELF_ONLY, CLASS_DRUID, 1, Kind::Start, NIGHTELF_BIT | HUMAN_BIT);
    EXPECT_EQ(ValidateLearn(NIGHT_ELF_ONLY, &both, HeroContext()), Result::Ok);
    Ability const any = MakeAbility(FIREBALL, CLASS_MAGE, 1, Kind::Start, 0);
    EXPECT_EQ(ValidateLearn(FIREBALL, &any, HeroContext()), Result::Ok);
}

TEST(HeroAbilitiesTest, LearnRefusesAKnownSpellAndUnlearnAnUnknownOne)
{
    Ability const ability = MakeAbility(HEROIC_STRIKE, CLASS_WARRIOR, 1, Kind::Start);
    Context context = HeroContext();
    EXPECT_EQ(ValidateUnlearn(HEROIC_STRIKE, &ability, context), Result::NotKnown);
    context.known = true;
    EXPECT_EQ(ValidateLearn(HEROIC_STRIKE, &ability, context), Result::AlreadyKnown);
    EXPECT_EQ(ValidateUnlearn(HEROIC_STRIKE, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, AnAbilityNeedsTheSpellsItRequires)
{
    // Claw needs Cat Form: the trainer's rule, kept for the selector.
    Ability const ability = MakeAbility(1082, CLASS_DRUID, 20);
    Context context = HeroContext();
    context.requirementsMet = false;
    EXPECT_EQ(ValidateLearn(1082, &ability, context), Result::Requires);

    // After the level (a Hero below it is told the level) and before combat and "already known".
    context.level = 5;
    EXPECT_EQ(ValidateLearn(1082, &ability, context), Result::Level);
    context.level = 20;
    context.inCombat = true;
    EXPECT_EQ(ValidateLearn(1082, &ability, context), Result::Requires);

    context.requirementsMet = true;
    context.inCombat = false;
    EXPECT_EQ(ValidateLearn(1082, &ability, context), Result::Ok);

    // Unlearn does not look at it.
    context.known = true;
    context.requirementsMet = false;
    EXPECT_EQ(ValidateUnlearn(1082, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, StartAbilitiesAreSelectableLikeTrainerOnes)
{
    Ability const ability = MakeAbility(FIREBALL, CLASS_MAGE, 1, Kind::Start);
    Context context = HeroContext();
    context.level = 1;
    EXPECT_EQ(ValidateLearn(FIREBALL, &ability, context), Result::Ok);
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(FIREBALL, &ability, context), Result::Ok);
}

TEST(HeroAbilitiesTest, EveryResultHasADistinctToken)
{
    std::set<std::string> tokens;
    for (Result result : { Result::Ok, Result::NotHero, Result::Unknown, Result::TalentOnly, Result::Race,
                           Result::Level, Result::Combat, Result::AlreadyKnown, Result::NotKnown, Result::SystemSpell,
                           Result::Refused, Result::Requires, Result::Points, Result::CategoryCap,
                           Result::FlavorPoints, Result::Threshold, Result::Automatic, Result::Prerequisite,
                           Result::Replaced })
        tokens.insert(ResultToken(result));

    EXPECT_EQ(tokens.size(), 19u);
    EXPECT_STREQ(ResultToken(Result::Prerequisite), "prerequisite");
    EXPECT_STREQ(ResultToken(Result::Replaced), "replaced");
    EXPECT_STREQ(ResultToken(Result::Points), "points");
    EXPECT_STREQ(ResultToken(Result::CategoryCap), "cap");
    EXPECT_STREQ(ResultToken(Result::FlavorPoints), "flavor");
    EXPECT_STREQ(ResultToken(Result::Threshold), "threshold");
    EXPECT_STREQ(ResultToken(Result::Automatic), "automatic");
}

TEST(HeroAbilitiesTest, ASpellKnownInAnySpecKeepsItsLine)
{
    // Dual spec: a talent spell known only in spec 2 (specMask 2) must keep the class line, or dropping the skill
    // (Player::SetSkill removes the line's spells from every spec) would delete it.
    EXPECT_TRUE(IsKnownInAnySpec(false, 1));
    EXPECT_TRUE(IsKnownInAnySpec(false, 2));
    EXPECT_TRUE(IsKnownInAnySpec(false, 3));
    EXPECT_FALSE(IsKnownInAnySpec(false, 0));
    EXPECT_FALSE(IsKnownInAnySpec(true, 3));
}

TEST(HeroAbilitiesTest, TheLineFollowsTheSpellsOnIt)
{
    EXPECT_EQ(DecideLineAction(true, false, true), LineAction::Grant);
    EXPECT_EQ(DecideLineAction(true, true, true), LineAction::Keep);
    EXPECT_EQ(DecideLineAction(true, true, false), LineAction::Drop);
    EXPECT_EQ(DecideLineAction(true, false, false), LineAction::Keep);
}

TEST(HeroAbilitiesTest, AnEmptyTableNeverDropsALine)
{
    // The startup load found no rows: every Hero would read as knowing nothing.
    EXPECT_EQ(DecideLineAction(false, true, false), LineAction::Keep);
    EXPECT_EQ(DecideLineAction(false, false, true), LineAction::Keep);
    EXPECT_EQ(DecideLineAction(false, true, true), LineAction::Keep);
}

TEST(HeroAbilitiesTest, UnlearnTakesTheDependentsAlongOnce)
{
    // Cat Form 768 <- Rip 1079, Rake 1822; Rake <- Rip (a dependent of a dependent, reached twice).
    auto dependents = [](uint32 spell) -> std::vector<uint32>
    {
        switch (spell)
        {
            case 768:  return { 1079, 1822 };
            case 1822: return { 1079 };
            default:   return {};
        }
    };

    EXPECT_EQ(UnlearnClosure(768, dependents), (std::vector<uint32>{ 768, 1079, 1822 }));
    EXPECT_EQ(UnlearnClosure(1822, dependents), (std::vector<uint32>{ 1822, 1079 }));
    EXPECT_EQ(UnlearnClosure(1079, dependents), (std::vector<uint32>{ 1079 }));
}

TEST(HeroAbilitiesTest, UnlearnClosureSurvivesACycle)
{
    auto dependents = [](uint32 spell) -> std::vector<uint32> { return { spell == 1 ? 2u : 1u }; };
    EXPECT_EQ(UnlearnClosure(1, dependents), (std::vector<uint32>{ 1, 2 }));
}

TEST(HeroAbilitiesTest, TheKnownListSplitsIntoShortMessages)
{
    std::vector<uint32> spells;
    for (uint32 i = 0; i < 300; ++i)
        spells.push_back(100000 + i);   // 6 digits each

    std::size_t constexpr maxBody = 240;
    std::vector<std::string> chunks = SplitKnown(spells, maxBody);
    ASSERT_GT(chunks.size(), 1u);
    std::string joined;
    for (std::string const& chunk : chunks)
    {
        EXPECT_FALSE(chunk.empty());
        EXPECT_LE(chunk.size() + 9, maxBody);   // "KN;nn/nn;" in front
        joined += (joined.empty() ? "" : ",") + chunk;
    }

    // Nothing lost, nothing doubled, order kept.
    std::string expected;
    for (uint32 spell : spells)
        expected += (expected.empty() ? "" : ",") + std::to_string(spell);

    EXPECT_EQ(joined, expected);
}

TEST(HeroAbilitiesTest, AnEmptyKnownListIsOneEmptyChunk)
{
    std::vector<std::string> chunks = SplitKnown({}, 240);
    ASSERT_EQ(chunks.size(), 1u);
    EXPECT_TRUE(chunks[0].empty());
}

TEST(HeroAbilitiesTest, TheProtocolCodesAreThePinnedResultNumbers)
{
    // The CABL AR codes (custom_hero_abilities.cpp) are these numbers; the future window reads them.
    EXPECT_EQ(int(Result::Ok), 0);
    EXPECT_EQ(int(Result::NotHero), 1);
    EXPECT_EQ(int(Result::Unknown), 2);
    EXPECT_EQ(int(Result::TalentOnly), 3);
    EXPECT_EQ(int(Result::Race), 4);
    EXPECT_EQ(int(Result::Level), 5);
    EXPECT_EQ(int(Result::Combat), 6);
    EXPECT_EQ(int(Result::AlreadyKnown), 7);
    EXPECT_EQ(int(Result::NotKnown), 8);
    EXPECT_EQ(int(Result::SystemSpell), 9);
    EXPECT_EQ(int(Result::Refused), 10);
    EXPECT_EQ(int(Result::Requires), 11);
    EXPECT_EQ(int(Result::Points), 12);
    EXPECT_EQ(int(Result::CategoryCap), 13);
    EXPECT_EQ(int(Result::FlavorPoints), 14);
    EXPECT_EQ(int(Result::Threshold), 15);
    EXPECT_EQ(int(Result::Automatic), 16);
    EXPECT_EQ(int(Result::Prerequisite), 17);
    EXPECT_EQ(int(Result::Replaced), 18);
}

TEST(HeroAbilitiesTest, TheTableFindsAbilitiesBySpell)
{
    SetTable({ MakeAbility(FIREBALL, CLASS_MAGE, 1, Kind::Start),
               MakeAbility(HEROIC_STRIKE, CLASS_WARRIOR, 1, Kind::Start) });
    ASSERT_EQ(GetTable().size(), 2u);
    ASSERT_NE(Find(FIREBALL), nullptr);
    EXPECT_EQ(Find(FIREBALL)->classId, CLASS_MAGE);
    EXPECT_EQ(Find(HEROIC_STRIKE)->classId, CLASS_WARRIOR);
    EXPECT_EQ(Find(UNLISTED_SPELL), nullptr);

    // Loading again replaces the table.
    SetTable({ MakeAbility(FROSTBOLT, CLASS_MAGE, 4) });
    EXPECT_EQ(GetTable().size(), 1u);
    EXPECT_EQ(Find(FIREBALL), nullptr);
    EXPECT_NE(Find(FROSTBOLT), nullptr);

    SetTable({});
    EXPECT_TRUE(GetTable().empty());
}

// HC10: LearnAllAvailable's class filter. 0 takes every row (`.learn all my class`); a class id only that class's rows
// (a Hero bot's profile kit). The level, race and talent rules still come after it (ValidateLearn).
TEST(HeroAbilitiesTest, TheClassFilterKeepsOneClassOrAll)
{
    Ability const fireball = MakeAbility(FIREBALL, CLASS_MAGE, 1);
    Ability const heroicStrike = MakeAbility(HEROIC_STRIKE, CLASS_WARRIOR, 1);

    EXPECT_TRUE(PassesClassFilter(fireball, 0));
    EXPECT_TRUE(PassesClassFilter(heroicStrike, 0));
    EXPECT_TRUE(PassesClassFilter(fireball, CLASS_MAGE));
    EXPECT_FALSE(PassesClassFilter(heroicStrike, CLASS_MAGE));
    EXPECT_FALSE(PassesClassFilter(fireball, CLASS_WARRIOR));

    // A talent row of the filtered class passes the filter but is still never learnable for a bot (the factory's
    // LearnAllAvailable builds a bot context).
    Ability const talent = MakeAbility(FROSTBOLT, CLASS_MAGE, 0, Kind::Talent);
    EXPECT_TRUE(PassesClassFilter(talent, CLASS_MAGE));
    Context context;
    context.isHero = true;
    context.level = 80;
    context.isBot = true;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &talent, context), Result::TalentOnly);
}

// ---- H3: the ability point economy ----

Ability MakeEconomy(uint32 spell, Category category, uint8 cost, uint16 package = 0, uint8 level = 1)
{
    Ability ability = MakeAbility(spell, CLASS_MAGE, level);
    ability.category = category;
    ability.cost = cost;
    ability.package = package;
    return ability;
}

Ability MakeTalentAbility(uint32 spell, uint32 talent, Category category = Category::Core, uint8 cost = 2)
{
    Ability ability = MakeAbility(spell, CLASS_MAGE, 0, Kind::Talent);
    ability.talent = talent;
    ability.category = category;
    ability.cost = cost;
    return ability;
}

// A human Hero context with the pools of `owned`.
Context EconomyContext(uint8 level, std::vector<Ability const*> const& owned)
{
    Context context = HeroContext();
    context.level = level;
    context.points = CountPoints(level, owned);
    return context;
}

TEST(HeroAbilitiesTest, AbilityPointsAreTenPlusOnePerLevel)
{
    // Ruling 128: 70 at 60, 90 at 80.
    EXPECT_EQ(AbilityPointsForLevel(1), 11u);
    EXPECT_EQ(AbilityPointsForLevel(60), 70u);
    EXPECT_EQ(AbilityPointsForLevel(80), 90u);
    EXPECT_EQ(FLAVOR_POINTS, 6u);
}

TEST(HeroAbilitiesTest, OnlyFiveCategoriesHaveACap)
{
    EXPECT_EQ(CategoryCapOf(Category::Core), 0u);
    EXPECT_EQ(CategoryCapOf(Category::Buff), 8u);
    EXPECT_EQ(CategoryCapOf(Category::Utility), 10u);
    EXPECT_EQ(CategoryCapOf(Category::Cooldown), 8u);
    EXPECT_EQ(CategoryCapOf(Category::Defensive), 8u);
    EXPECT_EQ(CategoryCapOf(Category::Mobility), 6u);
    EXPECT_EQ(CategoryCapOf(Category::Flavor), 0u);
    EXPECT_EQ(CategoryCapOf(Category::Free), 0u);
}

TEST(HeroAbilitiesTest, APurchaseIsAPackageATalentOrOneRow)
{
    Ability const single = MakeEconomy(FROSTBOLT, Category::Core, 2);
    Ability const member = MakeEconomy(FIREBALL, Category::Core, 3, 27);
    Ability const talentRowA = MakeTalentAbility(200835, 1282);
    Ability const talentRowB = MakeTalentAbility(50589, 1282);
    Ability packagedTalent = MakeTalentAbility(20911, 1431, Category::Buff);
    packagedTalent.package = 9;

    EXPECT_EQ(PurchaseKey(single), FROSTBOLT);
    EXPECT_EQ(PurchaseKey(member), PURCHASE_PACKAGE | 27u);
    // The two rows of talent 1282 are one purchase.
    EXPECT_EQ(PurchaseKey(talentRowA), PurchaseKey(talentRowB));
    EXPECT_EQ(PurchaseKey(talentRowA), PURCHASE_TALENT | 1282u);
    // The package wins over the talent (Blessing of Sanctuary, package 9).
    EXPECT_EQ(PurchaseKey(packagedTalent), PURCHASE_PACKAGE | 9u);
    // The kinds never collide.
    EXPECT_NE(PURCHASE_PACKAGE | 1u, PURCHASE_TALENT | 1u);
    EXPECT_NE(PurchaseKey(single), PURCHASE_TALENT | FROSTBOLT);
}

TEST(HeroAbilitiesTest, SpentPointsCountEveryOwnedPurchaseOnce)
{
    Ability const core = MakeEconomy(1, Category::Core, 2);
    Ability const buff = MakeEconomy(2, Category::Buff, 2);
    Ability const memberA = MakeEconomy(3, Category::Buff, 3, 3);   // Paladin Auras: two members known, cost once
    Ability const memberB = MakeEconomy(4, Category::Buff, 3, 3);
    Ability const flavor = MakeEconomy(5, Category::Flavor, 2);
    Ability const sense = MakeEconomy(6, Category::Flavor, 1);
    Ability const free = MakeEconomy(7, Category::Free, 0);
    Ability const talentA = MakeTalentAbility(8, 1282, Category::Cooldown);
    Ability const talentB = MakeTalentAbility(9, 1282, Category::Cooldown);

    std::vector<Ability const*> const owned = { &core, &buff, &memberA, &memberB, &flavor, &sense, &free, &talentA,
                                                &talentB };
    Points const points = CountPoints(20, owned);
    EXPECT_EQ(points.total, 30u);
    EXPECT_EQ(points.spent, 2u + 2u + 3u + 2u);
    EXPECT_EQ(points.flavorTotal, 6u);
    EXPECT_EQ(points.flavorSpent, 3u);
    EXPECT_EQ(points.byCategory[uint8(Category::Core)], 2u);
    EXPECT_EQ(points.byCategory[uint8(Category::Buff)], 5u);
    EXPECT_EQ(points.byCategory[uint8(Category::Cooldown)], 2u);
    EXPECT_EQ(points.byCategory[uint8(Category::Flavor)], 3u);
    EXPECT_EQ(points.byCategory[uint8(Category::Free)], 0u);

    // Nothing owned: the whole pool is left (an unlearn refunds by deriving spent from what is known).
    Points const empty = CountPoints(20, {});
    EXPECT_EQ(empty.spent, 0u);
    EXPECT_EQ(empty.total, 30u);
}

TEST(HeroAbilitiesTest, ALearnNeedsTheAbilityPointsLeft)
{
    // Level 1: 11 points. Five Core purchases at 2 spend 10; a sixth would need 12.
    std::vector<Ability> owned;
    for (uint32 spell = 1; spell <= 5; ++spell)
        owned.push_back(MakeEconomy(spell, Category::Core, 2));

    std::vector<Ability const*> pointers;
    for (Ability const& ability : owned)
        pointers.push_back(&ability);

    Context context = EconomyContext(1, pointers);
    Ability const twoPoints = MakeEconomy(FROSTBOLT, Category::Core, 2);
    Ability const onePoint = MakeEconomy(FIREBALL, Category::Core, 1);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &twoPoints, context), Result::Points);
    EXPECT_EQ(ValidateLearn(FIREBALL, &onePoint, context), Result::Ok);    // exactly the last point

    // A level later the 12th point is there.
    context = EconomyContext(2, pointers);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &twoPoints, context), Result::Ok);
}

TEST(HeroAbilitiesTest, ACategoryCapCountsPointsNotAbilities)
{
    // Mobility caps at 6: three 2-point purchases fill it, even with points left.
    Ability const a = MakeEconomy(1, Category::Mobility, 2);
    Ability const b = MakeEconomy(2, Category::Mobility, 2);
    Ability const blink = MakeEconomy(FROSTBOLT, Category::Mobility, 2);
    Context context = EconomyContext(80, { &a, &b });
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &blink, context), Result::Ok);       // 4 + 2 = 6, at the cap

    Ability const c = MakeEconomy(3, Category::Mobility, 2);
    context = EconomyContext(80, { &a, &b, &c });
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &blink, context), Result::CategoryCap);

    // A 3-point Buff package with 6 Buff spent would pass 8.
    Ability const buffA = MakeEconomy(4, Category::Buff, 2);
    Ability const buffB = MakeEconomy(5, Category::Buff, 2);
    Ability const buffC = MakeEconomy(6, Category::Buff, 2);
    Ability const auras = MakeEconomy(FIREBALL, Category::Buff, 3, 3);
    context = EconomyContext(80, { &buffA, &buffB, &buffC });
    EXPECT_EQ(ValidateLearn(FIREBALL, &auras, context), Result::CategoryCap);

    // Core has no cap.
    std::vector<Ability> cores;
    for (uint32 spell = 10; spell < 40; ++spell)
        cores.push_back(MakeEconomy(spell, Category::Core, 2));

    std::vector<Ability const*> pointers;
    for (Ability const& ability : cores)
        pointers.push_back(&ability);

    Ability const fireBlast = MakeEconomy(HEROIC_STRIKE, Category::Core, 2);
    EXPECT_EQ(ValidateLearn(HEROIC_STRIKE, &fireBlast, EconomyContext(80, pointers)), Result::Ok);
}

TEST(HeroAbilitiesTest, TheMissingPointsComeBeforeTheCap)
{
    // Out of points and at the cap: Points (the order the client reports).
    Ability const a = MakeEconomy(1, Category::Mobility, 6);
    Ability const b = MakeEconomy(2, Category::Core, 5);
    Ability const blink = MakeEconomy(FROSTBOLT, Category::Mobility, 2);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &blink, EconomyContext(1, { &a, &b })), Result::Points);
}

TEST(HeroAbilitiesTest, FlavorHasItsOwnPool)
{
    Ability const portals = MakeEconomy(1, Category::Flavor, 2, 27);
    Ability const refreshment = MakeEconomy(2, Category::Flavor, 2, 25);
    Ability const slowFall = MakeEconomy(FROSTBOLT, Category::Flavor, 2);
    Ability const senseDemons = MakeEconomy(FIREBALL, Category::Flavor, 1);

    // Flavor spends no ability points: a Hero with no ability points left still buys flavor.
    std::vector<Ability> cores;
    for (uint32 spell = 10; spell < 15; ++spell)
        cores.push_back(MakeEconomy(spell, Category::Core, 2));

    std::vector<Ability const*> pointers = { &portals, &refreshment };
    for (Ability const& ability : cores)
        pointers.push_back(&ability);

    Context context = EconomyContext(1, pointers);
    EXPECT_EQ(context.points.spent, 10u);
    EXPECT_EQ(context.points.flavorSpent, 4u);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &slowFall, context), Result::Ok);    // 4 + 2 = 6

    Ability const third = MakeEconomy(3, Category::Flavor, 1);
    pointers.push_back(&third);
    context = EconomyContext(1, pointers);
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &slowFall, context), Result::FlavorPoints);
    EXPECT_EQ(ValidateLearn(FIREBALL, &senseDemons, context), Result::Ok);  // the last flavor point
}

TEST(HeroAbilitiesTest, AFreeAbilityIsAutomaticBothWays)
{
    Ability const runicFocus = MakeEconomy(61455, Category::Free, 0);
    Context context = HeroContext();
    EXPECT_EQ(ValidateLearn(61455, &runicFocus, context), Result::Automatic);
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(61455, &runicFocus, context), Result::Automatic);
    // Refused before combat, so the answer does not depend on the Hero's state.
    context.inCombat = true;
    EXPECT_EQ(ValidateUnlearn(61455, &runicFocus, context), Result::Automatic);

    // Below its level it is not due yet; once known it is known.
    Ability const leveled = MakeEconomy(61455, Category::Free, 0, 0, 55);
    context = HeroContext();
    EXPECT_EQ(ValidateLearn(61455, &leveled, context), Result::Level);
    context.level = 60;
    context.known = true;
    EXPECT_EQ(ValidateLearn(61455, &leveled, context), Result::AlreadyKnown);
}

TEST(HeroAbilitiesTest, ATalentAbilityNeedsItsTreeThreshold)
{
    // Ruling 120: a Hero buys Mortal Strike with ability points once its tree has 2N talent points.
    Ability const mortalStrike = MakeTalentAbility(12294, 135);
    Context context = HeroContext();
    context.points = CountPoints(20, {});
    context.threshold = TalentThreshold(6, 2);
    EXPECT_EQ(context.threshold, 12u);

    context.treePoints = 11;
    EXPECT_EQ(ValidateLearn(12294, &mortalStrike, context), Result::Threshold);
    context.treePoints = 12;
    EXPECT_EQ(ValidateLearn(12294, &mortalStrike, context), Result::Ok);

    // A row 0 talent ability has no threshold.
    context.treePoints = 0;
    context.threshold = TalentThreshold(0, 2);
    EXPECT_EQ(ValidateLearn(12294, &mortalStrike, context), Result::Ok);

    // It costs ability points like any purchase.
    context.points = CountPoints(0, {});
    context.points.spent = 9;
    EXPECT_EQ(ValidateLearn(12294, &mortalStrike, context), Result::Points);

    // A human Hero unlearns it (the refund is derived).
    context = HeroContext();
    context.known = true;
    EXPECT_EQ(ValidateUnlearn(12294, &mortalStrike, context), Result::Ok);
}

TEST(HeroAbilitiesTest, TheEconomyChecksComeAfterTheHC6Ones)
{
    // Level, requirements, combat and an owned purchase answer before the points do.
    Ability const ability = MakeEconomy(FROSTBOLT, Category::Core, 2, 0, 30);
    Context context = HeroContext();
    context.points = CountPoints(1, {});
    context.points.spent = context.points.total;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Level);
    context.level = 30;
    context.requirementsMet = false;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Requires);
    context.requirementsMet = true;
    context.inCombat = true;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Combat);
    context.inCombat = false;
    context.known = true;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::AlreadyKnown);
    context.known = false;
    EXPECT_EQ(ValidateLearn(FROSTBOLT, &ability, context), Result::Points);
}

TEST(HeroAbilitiesTest, BotsSkipTheEconomy)
{
    // 125A: no points, no caps, no flavor pool, no threshold, Free learnable; a talent ability only by talent.
    Context context = HeroContext();
    context.isBot = true;
    context.points = CountPoints(1, {});
    context.points.spent = 500;
    context.points.flavorSpent = 500;
    context.points.byCategory[uint8(Category::Mobility)] = 500;
    context.treePoints = 0;
    context.threshold = 20;

    Ability const core = MakeEconomy(1, Category::Core, 2);
    Ability const mobility = MakeEconomy(2, Category::Mobility, 2);
    Ability const flavor = MakeEconomy(3, Category::Flavor, 2);
    Ability const free = MakeEconomy(4, Category::Free, 0);
    Ability const talent = MakeTalentAbility(5, 135);
    EXPECT_EQ(ValidateLearn(1, &core, context), Result::Ok);
    EXPECT_EQ(ValidateLearn(2, &mobility, context), Result::Ok);
    EXPECT_EQ(ValidateLearn(3, &flavor, context), Result::Ok);
    EXPECT_EQ(ValidateLearn(4, &free, context), Result::Ok);
    EXPECT_EQ(ValidateLearn(5, &talent, context), Result::TalentOnly);

    context.known = true;
    EXPECT_EQ(ValidateUnlearn(4, &free, context), Result::Ok);
    EXPECT_EQ(ValidateUnlearn(5, &talent, context), Result::TalentOnly);
}

TEST(HeroAbilitiesTest, AMemberIsEligibleByRaceLevelAndThreshold)
{
    Ability const leveled = MakeEconomy(1, Category::Core, 2, 18, 40);
    EXPECT_FALSE(MemberEligible(leveled, 39, HUMAN_BIT, 0, 0));
    EXPECT_TRUE(MemberEligible(leveled, 40, HUMAN_BIT, 0, 0));

    Ability faction = MakeEconomy(2, Category::Core, 2, 18, 1);
    faction.raceMask = NIGHTELF_BIT;
    EXPECT_FALSE(MemberEligible(faction, 80, HUMAN_BIT, 0, 0));
    EXPECT_TRUE(MemberEligible(faction, 80, NIGHTELF_BIT, 0, 0));

    Ability const talent = MakeTalentAbility(3, 1431);
    EXPECT_FALSE(MemberEligible(talent, 80, HUMAN_BIT, 9, 10));
    EXPECT_TRUE(MemberEligible(talent, 80, HUMAN_BIT, 10, 10));
}

TEST(HeroAbilitiesTest, APackageGrantsEveryMemberDueNowRequirementsFirst)
{
    // Package: Blessing of Might (level 4), Greater Blessing of Might (level 52, needs Blessing of Might), and a
    // member the Hero already knows.
    Ability const might = MakeEconomy(19740, Category::Buff, 2, 4, 4);
    Ability const greater = MakeEconomy(25782, Category::Buff, 2, 4, 52);
    Ability const known = MakeEconomy(99, Category::Buff, 2, 4, 1);
    std::vector<Ability const*> const members = { &greater, &might, &known };
    std::map<uint32, std::vector<uint32>> missing = { { 25782, { 19740 } } };
    auto missingOf = [&](uint32 spell) { return missing.count(spell) ? missing[spell] : std::vector<uint32>{}; };

    auto at = [&](uint8 level)
    {
        return GrantableMembers(members, [level](Ability const& member)
        {
            return member.spell != 99 && MemberEligible(member, level, HUMAN_BIT, 0, 0);
        }, missingOf);
    };

    EXPECT_TRUE(at(1).empty());                                         // no member due: the learn is refused
    EXPECT_EQ(at(20), std::vector<uint32>({ 19740 }));                  // the rest comes at its level (sync)
    EXPECT_EQ(at(60), std::vector<uint32>({ 19740, 25782 }));           // the requirement comes first

    // A requirement outside the package the Hero lacks keeps the member back.
    missing[25782] = { 777 };
    EXPECT_EQ(at(60), std::vector<uint32>({ 19740 }));
}

TEST(HeroAbilitiesTest, APackagedTalentAbilityHoldsItsPackageBack)
{
    // Package 9: Blessing of Sanctuary (talent ability) and Greater Blessing of Sanctuary (needs it).
    Ability sanctuary = MakeTalentAbility(20911, 1431, Category::Buff);
    sanctuary.package = 9;
    Ability const greater = MakeEconomy(25899, Category::Buff, 2, 9, 60);
    std::vector<Ability const*> const members = { &sanctuary, &greater };
    auto missingOf = [](uint32 spell) { return spell == 25899 ? std::vector<uint32>{ 20911 } : std::vector<uint32>{}; };

    auto with = [&](uint32 treePoints)
    {
        return GrantableMembers(members, [treePoints](Ability const& member)
        {
            return MemberEligible(member, 60, HUMAN_BIT, treePoints, 10);
        }, missingOf);
    };

    EXPECT_TRUE(with(9).empty());
    EXPECT_EQ(with(10), std::vector<uint32>({ 20911, 25899 }));
}

TEST(HeroAbilitiesTest, AResetDropsOnlyThePurchasesBelowTheirThreshold)
{
    // 140A: after a reset the tree points shrink; every purchase that lost its threshold goes, once.
    std::vector<TalentHolding> const holdings =
    {
        { PURCHASE_TALENT | 135u, 4, 12 },      // dropped
        { PURCHASE_TALENT | 1282u, 20, 20 },    // kept, exactly at its threshold
        { PURCHASE_TALENT | 1282u, 20, 20 },    // the second row of the same talent
        { PURCHASE_PACKAGE | 9u, 0, 10 },       // a package with a talent ability member
        { PURCHASE_PACKAGE | 9u, 0, 10 },
        { PURCHASE_TALENT | 77u, 0, 0 },        // row 0 never drops
    };

    EXPECT_EQ(PurchasesBelowThreshold(holdings),
              std::vector<uint32>({ PURCHASE_TALENT | 135u, PURCHASE_PACKAGE | 9u }));
    EXPECT_TRUE(PurchasesBelowThreshold({}).empty());
}

TEST(HeroAbilitiesTest, TheDropClosureWorksOnPurchases)
{
    // 52A by purchase: dropping Bear Form's package takes the package that needs one of its spells, once each.
    std::map<uint32, std::vector<uint32>> const dependents =
    {
        { PURCHASE_PACKAGE | 35u, { PURCHASE_PACKAGE | 36u, 5229 } },   // Bear Form -> Mangle, Enrage
        { PURCHASE_PACKAGE | 36u, { PURCHASE_PACKAGE | 35u } },         // a cycle is harmless
    };

    std::vector<uint32> const closure = UnlearnClosure(PURCHASE_PACKAGE | 35u, [&](uint32 key)
    {
        auto itr = dependents.find(key);
        return itr != dependents.end() ? itr->second : std::vector<uint32>{};
    });
    EXPECT_EQ(closure, std::vector<uint32>({ PURCHASE_PACKAGE | 35u, PURCHASE_PACKAGE | 36u, 5229 }));
}

TEST(HeroAbilitiesTest, TheProtocolCarriesTheEconomy)
{
    EXPECT_EQ(EconomyConfigBody(), "10;1;6;8,10,8,8,6;10");     // the last field: the talent ability level (148A)

    Ability const core = MakeEconomy(1, Category::Core, 2);
    Ability const utility = MakeEconomy(2, Category::Utility, 2);
    Ability const mobility = MakeEconomy(3, Category::Mobility, 2);
    Ability const flavor = MakeEconomy(4, Category::Flavor, 2);
    Ability const free = MakeEconomy(5, Category::Free, 0);
    std::vector<Ability const*> const owned = { &core, &utility, &mobility, &flavor, &free };
    EXPECT_EQ(PointsBody(CountPoints(60, owned)), "PTS;70;6;6;2;2,0,2,0,0,2");
    EXPECT_EQ(PointsBody(CountPoints(1, {})), "PTS;11;0;6;0;0,0,0,0,0,0");
}

TEST(HeroAbilitiesTest, TheTableIndexesPurchasesAndTalents)
{
    Ability might = MakeEconomy(19740, Category::Buff, 2, 4, 4);
    Ability greater = MakeEconomy(25782, Category::Buff, 2, 4, 52);
    Ability const single = MakeEconomy(FROSTBOLT, Category::Core, 2);
    Ability const rowA = MakeTalentAbility(200835, 1282);
    Ability const rowB = MakeTalentAbility(200836, 1282);
    Ability packaged = MakeTalentAbility(20911, 1431, Category::Buff);
    packaged.package = 9;
    SetTable({ might, greater, single, rowA, rowB, packaged, MakeEconomy(FROSTBOLT, Category::Buff, 9) });

    ASSERT_EQ(PurchaseMembers(PURCHASE_PACKAGE | 4u).size(), 2u);
    EXPECT_EQ(PurchaseMembers(PURCHASE_PACKAGE | 4u)[0]->spell, 19740u);
    EXPECT_EQ(PurchaseMembers(PURCHASE_PACKAGE | 4u)[1]->spell, 25782u);
    // A spell listed twice keeps its first row (Core, not the duplicate's Buff).
    ASSERT_EQ(PurchaseMembers(FROSTBOLT).size(), 1u);
    EXPECT_EQ(PurchaseMembers(FROSTBOLT)[0]->category, Category::Core);
    EXPECT_EQ(PurchaseMembers(PURCHASE_TALENT | 1282u).size(), 2u);
    EXPECT_TRUE(PurchaseMembers(PURCHASE_TALENT | 1431u).empty());      // its package holds it
    EXPECT_EQ(PurchaseMembers(PURCHASE_PACKAGE | 9u).size(), 1u);
    EXPECT_TRUE(PurchaseMembers(12345).empty());

    // TalentRows: the DependsOn fallback and the talent point veto read it, whatever the purchase.
    EXPECT_EQ(TalentRows(1282).size(), 2u);
    ASSERT_EQ(TalentRows(1431).size(), 1u);
    EXPECT_EQ(TalentRows(1431)[0]->spell, 20911u);
    EXPECT_TRUE(TalentRows(87).empty());

    SetTable({});
    EXPECT_TRUE(PurchaseMembers(PURCHASE_PACKAGE | 4u).empty());
    EXPECT_TRUE(TalentRows(1282).empty());
}

// Review H3 H1: Metamorphosis (talent 1886) and Dark Apotheosis (talent 1282) both teach Immolation Aura 50589 and
// two hidden spells. Knowing a spell another purchase teaches is no proof of ownership.
TEST(HeroAbilitiesTest, ASpellTwoPurchasesTeachShowsNoOwnership)
{
    Ability const metamorphosis = MakeTalentAbility(47241, 1886);
    Ability const apotheosis = MakeTalentAbility(200835, 1282);
    Ability const immolation = MakeTalentAbility(50589, 1282);  // the reviewed data: a row of 1282 too
    uint32 const meta = PurchaseKey(metamorphosis);
    uint32 const apo = PurchaseKey(apotheosis);
    std::vector<uint32> const onlyApo = { apo };
    std::vector<uint32> const both = { meta, apo };

    EXPECT_TRUE(ShowsOwnership(apotheosis, onlyApo));
    EXPECT_TRUE(ShowsOwnership(immolation, onlyApo));
    EXPECT_FALSE(ShowsOwnership(immolation, both));
    EXPECT_FALSE(ShowsOwnership(metamorphosis, onlyApo));
    EXPECT_TRUE(ShowsOwnership(apotheosis, {}));    // no index yet: as before
}

TEST(HeroAbilitiesTest, TheTableIndexesWhichPurchasesTeachASpell)
{
    SetTable({ MakeTalentAbility(47241, 1886), MakeTalentAbility(200835, 1282) });
    uint32 const meta = PURCHASE_TALENT | 1886u;
    uint32 const apo = PURCHASE_TALENT | 1282u;
    std::vector<std::pair<uint32, uint32>> const taught = {
        { 47241, meta }, { 59671, meta }, { 54785, meta }, { 50589, meta },
        { 200835, apo }, { 50589, apo }, { 54785, apo }, { 200839, apo }, { 59671, apo }, { 200835, apo } };
    SetTaughtSpells(taught);

    ASSERT_EQ(PurchasesTeaching(50589).size(), 2u);
    EXPECT_EQ(PurchasesTeaching(50589)[0], meta);
    EXPECT_EQ(PurchasesTeaching(50589)[1], apo);
    ASSERT_EQ(PurchasesTeaching(200835).size(), 1u);    // listed twice, kept once
    EXPECT_TRUE(ShowsOwnership(*Find(200835), PurchasesTeaching(200835)));
    EXPECT_TRUE(ShowsOwnership(*Find(47241), PurchasesTeaching(47241)));
    EXPECT_TRUE(PurchasesTeaching(FROSTBOLT).empty());

    SetTable({});
    EXPECT_TRUE(PurchasesTeaching(50589).empty());      // SetTable clears the index
}

TEST(HeroAbilitiesTest, ADroppedPurchaseKeepsTheSpellsAnOwnedOneTeaches)
{
    // Dropping Dark Apotheosis while Metamorphosis is owned.
    std::vector<uint32> const dropped = { 200835, 50589, 54785, 200839, 59671 };
    std::vector<uint32> const kept = { 47241, 59671, 54785, 50589 };
    EXPECT_EQ(SpellsToRemove(dropped, kept), (std::vector<uint32>{ 200835, 200839 }));
    // Nothing else owned: every spell goes, once each.
    std::vector<uint32> const twice = { 200835, 50589, 50589 };
    EXPECT_EQ(SpellsToRemove(twice, {}), (std::vector<uint32>{ 200835, 50589 }));
    EXPECT_TRUE(SpellsToRemove({}, kept).empty());
}

// Review H3 L8: a member a script refuses takes back what the purchase granted in that call.
TEST(HeroAbilitiesTest, APurchaseIsGrantedAllOrNone)
{
    std::set<uint32> known = { 50589 };     // a hidden spell another purchase taught
    std::set<uint32> refused;
    std::vector<uint32> calls;
    std::vector<uint32> revoked;
    auto isKnown = [&](uint32 spell) { return known.count(spell) != 0; };
    auto grant = [&](uint32 spell)
    {
        calls.push_back(spell);
        if (!refused.count(spell))
            known.insert(spell);
    };
    auto revoke = [&](uint32 spell)
    {
        revoked.push_back(spell);
        known.erase(spell);
    };

    std::vector<uint32> const spells = { 200835, 50589, 54785, 200839 };
    EXPECT_TRUE(GrantAllOrNone(spells, isKnown, grant, revoke));
    EXPECT_EQ(calls, (std::vector<uint32>{ 200835, 54785, 200839 }));  // the known one is skipped
    EXPECT_TRUE(revoked.empty());

    known = { 50589 };
    refused = { 200839 };
    EXPECT_FALSE(GrantAllOrNone(spells, isKnown, grant, revoke));
    EXPECT_EQ(revoked, (std::vector<uint32>{ 54785, 200835 }));        // newest first, never the known one
    EXPECT_EQ(known, (std::set<uint32>{ 50589 }));

    revoked.clear();
    refused = { 200835 };
    EXPECT_FALSE(GrantAllOrNone(spells, isKnown, grant, revoke));
    EXPECT_TRUE(revoked.empty());
    EXPECT_TRUE(GrantAllOrNone({}, isKnown, grant, revoke));
}

// Ruling 148A: a talent ability needs level 10 (talent points start there) besides its tree threshold.
TEST(HeroAbilitiesTest, ATalentAbilityNeedsLevelTen)
{
    Ability const devastate = MakeTalentAbility(20243, 1666);
    EXPECT_EQ(RequiredLevel(devastate), TALENT_ABILITY_LEVEL);
    EXPECT_EQ(TALENT_ABILITY_LEVEL, 10);

    Context context = EconomyContext(9, {});
    context.threshold = TalentThreshold(0, 2);
    EXPECT_EQ(ValidateLearn(20243, &devastate, context), Result::Level);
    context.level = 10;
    EXPECT_EQ(ValidateLearn(20243, &devastate, context), Result::Ok);
    EXPECT_FALSE(MemberEligible(devastate, 9, HUMAN_BIT, 0, 0));
    EXPECT_TRUE(MemberEligible(devastate, 10, HUMAN_BIT, 0, 0));

    // Other rows keep their own level, low ones included.
    Ability const fireball = MakeEconomy(FIREBALL, Category::Core, 2);
    EXPECT_EQ(RequiredLevel(fireball), 1);
    context.level = 1;
    EXPECT_EQ(ValidateLearn(FIREBALL, &fireball, context), Result::Ok);

    // A bot still answers TalentOnly first.
    context.isBot = true;
    EXPECT_EQ(ValidateLearn(20243, &devastate, context), Result::TalentOnly);
}

// Ruling 146A: a held talent whose DependsOn is a bought talent ability keeps that ability (Mage 1843 on Arcane Power).
TEST(HeroAbilitiesTest, AHeldTalentKeepsTheAbilityItDependsOn)
{
    std::vector<HeldTalent> const held = { { 1844, 0 }, { 1843, 87 }, { 1849, 1735 } };
    EXPECT_EQ(HeldDependent(held, std::vector<uint32>{ 87 }), 1843u);
    EXPECT_EQ(HeldDependent(held, std::vector<uint32>{ 36, 1735 }), 1849u);
    EXPECT_EQ(HeldDependent(held, std::vector<uint32>{ 36 }), 0u);
    EXPECT_EQ(HeldDependent(held, std::vector<uint32>{}), 0u);
    EXPECT_EQ(HeldDependent({}, std::vector<uint32>{ 87 }), 0u);
    // A talent with no DependsOn never blocks (DependsOn 0 is no talent).
    EXPECT_EQ(HeldDependent(held, std::vector<uint32>{ 0 }), 0u);

    Ability const arcanePower = MakeTalentAbility(12042, 87);
    Context context = HeroContext();
    context.known = true;
    context.talentDepends = true;
    EXPECT_EQ(ValidateUnlearn(12042, &arcanePower, context), Result::Prerequisite);
    // Combat and an unknown spell answer first.
    context.inCombat = true;
    EXPECT_EQ(ValidateUnlearn(12042, &arcanePower, context), Result::Combat);
    context.inCombat = false;
    context.known = false;
    EXPECT_EQ(ValidateUnlearn(12042, &arcanePower, context), Result::NotKnown);
    context.known = true;
    context.talentDepends = false;
    EXPECT_EQ(ValidateUnlearn(12042, &arcanePower, context), Result::Ok);
}

// Ruling 147A: Legion's Call takes Inferno and Ritual of Doom away; they cannot be bought while it is held.
TEST(HeroAbilitiesTest, AReplacedAbilityCannotBeBought)
{
    Ability inferno = MakeEconomy(1122, Category::Cooldown, 2, 0, 50);
    inferno.replacedBy = 60092;
    Context context = EconomyContext(60, {});
    EXPECT_EQ(ValidateLearn(1122, &inferno, context), Result::Ok);
    context.replaced = true;
    EXPECT_EQ(ValidateLearn(1122, &inferno, context), Result::Replaced);

    // The HC6 checks answer first; the points come after.
    context.level = 49;
    EXPECT_EQ(ValidateLearn(1122, &inferno, context), Result::Level);
    context.level = 60;
    context.points.spent = context.points.total;
    EXPECT_EQ(ValidateLearn(1122, &inferno, context), Result::Replaced);

    // Bots keep the stock rule (the talent script removes the spells), not this one.
    context.isBot = true;
    EXPECT_EQ(ValidateLearn(1122, &inferno, context), Result::Ok);
}

// Ruling 147A (review 2 L1): Legion's Call is checked after the refund of Inferno and Ritual of Doom, so a Hero at the
// Cooldown cap or out of points because of them can still buy it.
TEST(HeroAbilitiesTest, ABuyIsCheckedAfterTheRefundOfWhatItReplaces)
{
    Ability inferno = MakeEconomy(1122, Category::Cooldown, 2, 0, 50);
    inferno.replacedBy = 60092;
    Ability ritual = MakeEconomy(18540, Category::Flavor, 2, 0, 60);
    ritual.replacedBy = 60092;
    Ability const cooldowns = MakeEconomy(1, Category::Cooldown, 3, 31);    // a 3-point Cooldown package
    Ability const moreCooldowns = MakeEconomy(2, Category::Cooldown, 3, 32);
    Ability const legionsCall = MakeTalentAbility(200831, 60092, Category::Cooldown, 2);

    // Cooldown at 8 of 8, Inferno among it: the cap refuses before the refund and not after it.
    std::vector<Ability const*> const owned = { &inferno, &ritual, &cooldowns, &moreCooldowns };
    Context context = EconomyContext(60, owned);
    EXPECT_EQ(ValidateLearn(200831, &legionsCall, context), Result::CategoryCap);
    context.points = AfterRefund(context.points, std::vector<Ability const*>{ &inferno, &ritual });
    EXPECT_EQ(context.points.byCategory[uint8(Category::Cooldown)], 6u);
    EXPECT_EQ(context.points.spent, 6u);
    EXPECT_EQ(context.points.flavorSpent, 0u);
    EXPECT_EQ(context.points.byCategory[uint8(Category::Flavor)], 0u);
    EXPECT_EQ(context.points.total, 70u);   // the totals stay
    EXPECT_EQ(ValidateLearn(200831, &legionsCall, context), Result::Ok);

    // Out of points with Inferno: the refund pays for the buy.
    std::vector<Ability> cores;
    for (uint32 spell = 10; spell < 19; ++spell)
        cores.push_back(MakeEconomy(spell, Category::Core, 2));

    std::vector<Ability const*> pointers = { &inferno };
    for (Ability const& ability : cores)
        pointers.push_back(&ability);

    context = EconomyContext(10, pointers);     // 20 points, 20 spent
    EXPECT_EQ(ValidateLearn(200831, &legionsCall, context), Result::Points);
    context.points = AfterRefund(context.points, std::vector<Ability const*>{ &inferno });
    EXPECT_EQ(ValidateLearn(200831, &legionsCall, context), Result::Ok);

    // A purchase counted twice (two rows) refunds once, and nothing goes below zero.
    Points const none = AfterRefund(CountPoints(10, {}), std::vector<Ability const*>{ &inferno, &inferno });
    EXPECT_EQ(none.spent, 0u);
    EXPECT_EQ(none.byCategory[uint8(Category::Cooldown)], 0u);
    Points const once = AfterRefund(CountPoints(10, std::vector<Ability const*>{ &inferno, &cooldowns }),
                                    std::vector<Ability const*>{ &inferno, &inferno });
    EXPECT_EQ(once.spent, 3u);
    EXPECT_EQ(once.byCategory[uint8(Category::Cooldown)], 3u);
}

// Rulings 141A and 146A (review 2 L3): the deploy reset resets the talents when a talent ability is held as a talent,
// or when a held talent depends on a talent ability the reset unlearns (Mage 1843 on Arcane Power, talent 87).
TEST(HeroAbilitiesTest, TheDeployResetKeepsNoTalentWithoutItsAbility)
{
    std::set<uint32> const talentAbilities = { 87, 1735 };
    auto isTalentAbility = [&](uint32 talent) { return talentAbilities.count(talent) != 0; };

    std::vector<HeldTalent> const plain = { { 1844, 0 }, { 36, 0 } };
    EXPECT_EQ(DeployTalentReset(plain, std::vector<uint32>{ 87 }, isTalentAbility), TalentReset::None);
    EXPECT_EQ(DeployTalentReset({}, std::vector<uint32>{ 87 }, isTalentAbility), TalentReset::None);

    // 141A: Arcane Power held as a talent.
    std::vector<HeldTalent> const asTalent = { { 1844, 0 }, { 87, 0 }, { 1843, 87 } };
    EXPECT_EQ(DeployTalentReset(asTalent, std::vector<uint32>{}, isTalentAbility), TalentReset::TalentAbility);

    // 146A: 1843 held, Arcane Power bought with points and unlearned by the reset.
    std::vector<HeldTalent> const dependent = { { 1844, 0 }, { 1843, 87 } };
    EXPECT_EQ(DeployTalentReset(dependent, std::vector<uint32>{ 1735, 87 }, isTalentAbility),
              TalentReset::Dependent);
    // Arcane Power not unlearned (not known, or kept as an inactive group's talent): the talents stay.
    EXPECT_EQ(DeployTalentReset(dependent, std::vector<uint32>{ 1735 }, isTalentAbility), TalentReset::None);
}

// Ruling 149A: a Free row (Runic Focus) only while the Hero knows a bought ability of its class.
TEST(HeroAbilitiesTest, AFreeRowNeedsAnAbilityOfItsClass)
{
    Ability runicFocus = MakeEconomy(61455, Category::Free, 0);
    runicFocus.classId = CLASS_DEATH_KNIGHT;
    Ability icyTouch = MakeEconomy(45477, Category::Core, 2);
    icyTouch.classId = CLASS_DEATH_KNIGHT;
    Ability const fireball = MakeEconomy(FIREBALL, Category::Core, 2);
    std::vector<Ability> const table = { runicFocus, icyTouch, fireball };

    std::set<uint32> known;
    auto knows = [&](uint32 spell) { return known.count(spell) != 0; };
    EXPECT_FALSE(FreeRowWanted(runicFocus, table, knows));
    known = { FIREBALL };
    EXPECT_FALSE(FreeRowWanted(runicFocus, table, knows));
    known = { 61455 };     // the Free row itself does not keep itself
    EXPECT_FALSE(FreeRowWanted(runicFocus, table, knows));
    known = { 45477 };
    EXPECT_TRUE(FreeRowWanted(runicFocus, table, knows));
}

} // namespace
