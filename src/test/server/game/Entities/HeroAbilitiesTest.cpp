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
// spell, when. The rules take plain values, so no Player is needed.

#include "HeroAbilities.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"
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

TEST(HeroAbilitiesTest, ATalentAbilityIsRefusedBothWays)
{
    Ability const ability = MakeAbility(TALENT_SPELL, CLASS_MAGE, 0, Kind::Talent);
    Context context = HeroContext();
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
                           Result::Refused, Result::Requires })
        tokens.insert(ResultToken(result));

    EXPECT_EQ(tokens.size(), 12u);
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

} // namespace
