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

// Custom: classless enchants W11, Serpent Form - each damage bonus once, on real units: the done bonuses that name the
// Physical school, the crit damage at both places a crit is sized, and the taken modifiers of the splash and the burst.

#include "DruidMechanics.h"
#include "EnchantSerpentForm.h"
#include "IntegrationTestFixture.h"
#include "RogueMechanics.h"
#include "SpellAuras.h"
#include "SpellInfoTestHelper.h"
#include "gtest/gtest.h"
#include <memory>
#include <vector>

namespace
{
using namespace MysticEnchants;

constexpr uint32 TAKEN_DEBUFF = 900201;
constexpr uint32 SHRED = 5221;
constexpr uint32 FOUR[] = { SerpentForm::SPELL_SERPENT_STRIKE, SerpentForm::SPELL_PUNCTURE,
    SerpentForm::SPELL_SERPENT_VENOM, SerpentForm::SPELL_VENOMOUS_FURY };

class EnchantSerpentFormDamageTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();
        _duration.Duration[0] = -1;
        _duration.Duration[1] = -1;
        _duration.Duration[2] = -1;

        _druid = CreateTestPlayer();
        _druid->SetByteValue(UNIT_FIELD_BYTES_0, 1, CLASS_DRUID);
        _druid->SetFaction(TEST_FACTION_HOSTILE_TO_MONSTERS);
        _druid->SetLevel(80);
        _target = CreateTestCreature(2, 12346, TEST_FACTION_HOSTILE_TO_ALL);
        _other = CreateTestCreature(3, 12347, TEST_FACTION_HOSTILE_TO_ALL);
    }

    void TearDown() override
    {
        _druid->RemoveAllAuras();
        _target->RemoveAllAuras();
        _other->RemoveAllAuras();
        IntegrationTestFixture::TearDown();
    }

    // One aura effect with the row's own type and school, so a stock reader that takes it too would show up as twice.
    void Give(Unit* on, uint32 spellId, uint8 effIndex, AuraType type, int32 amount, int32 schoolMask)
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(spellId)
            .WithEffect(effIndex, SPELL_EFFECT_APPLY_AURA, type)
            .WithEffectBasePoints(effIndex, amount)
            .WithEffectMiscValue(effIndex, schoolMask)
            .BuildUnique());
        _spells.back()->DurationEntry = &_duration;
        ASSERT_NE(_druid->AddAura(_spells.back().get(), 1 << effIndex, on), nullptr);
    }

    void GiveSavageRoar()
    {
        Give(_druid, SerpentForm::SPELL_SAVAGE_ROAR_BONUS, EFFECT_0, SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, 30,
            SPELL_SCHOOL_MASK_NORMAL);
    }

    void GiveNaturalist()
    {
        Give(_druid, SerpentForm::SPELL_NATURALIST_R2, EFFECT_1, SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, 10,
            SPELL_SCHOOL_MASK_NORMAL);
    }

    void GivePredatoryInstincts()
    {
        Give(_druid, Druid::SPELL_PREDATORY_INSTINCTS_R3, EFFECT_0, SPELL_AURA_MOD_CRIT_DAMAGE_BONUS, 15,
            SPELL_SCHOOL_MASK_NORMAL);
    }

    void GiveNatureTaken(Unit* on, int32 pct)
    {
        Give(on, TAKEN_DEBUFF, EFFECT_0, SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, pct, SPELL_SCHOOL_MASK_NATURE);
    }

    SpellInfo const* Melee(uint32 spellId, uint32 schoolMask = SPELL_SCHOOL_MASK_NATURE)
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(spellId)
            .WithSpellFamilyName(SPELLFAMILY_DRUID)
            .WithSchoolMask(schoolMask)
            .WithDmgClass(SPELL_DAMAGE_CLASS_MELEE)
            .WithEffect(0, SPELL_EFFECT_SCHOOL_DAMAGE)
            .BuildUnique());
        return _spells.back().get();
    }

    SpellInfo const* DeadlyPoison()
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(RogueData::SPELL_DEADLY_POISON)
            .WithSpellFamilyName(SPELLFAMILY_ROGUE)
            .WithSchoolMask(SPELL_SCHOOL_MASK_NATURE)
            .WithEffect(0, SPELL_EFFECT_APPLY_AURA, SPELL_AURA_PERIODIC_DAMAGE)
            .BuildUnique());
        return _spells.back().get();
    }

    float Done(SpellInfo const* spell, DamageEffectType type)
    {
        return _druid->SpellPctDamageModsDone(_target, spell, type);
    }

    // A direct crit of 1000 before the crit; what the target resists is counted in.
    uint32 DirectCrit(SpellInfo const* spell)
    {
        SpellNonMeleeDamage info(_druid, _target, spell, spell->GetSchoolMask());
        _druid->CalculateSpellDamageTaken(&info, 1000, spell, BASE_ATTACK, true);
        return info.damage + info.resist + info.absorb;
    }

    TestPlayer* _druid = nullptr;
    TestCreature* _target = nullptr;
    TestCreature* _other = nullptr;
    SpellDurationEntry _duration{};
    std::vector<std::unique_ptr<SpellInfo>> _spells;
};

TEST_F(EnchantSerpentFormDamageTest, TheDoneBonusesCountOnceForHitsAndTicksAsForTheOriginals)
{
    GiveSavageRoar();
    GiveNaturalist();
    for (DamageEffectType type : { SPELL_DIRECT_DAMAGE, DOT })
    {
        for (uint32 id : FOUR)
            EXPECT_NEAR(Done(Melee(id), type), 1.43f, 0.001f) << id;

        EXPECT_NEAR(Done(Melee(SHRED, SPELL_SCHOOL_MASK_NORMAL), type), 1.43f, 0.001f);
        EXPECT_NEAR(Done(Melee(SerpentForm::SPELL_POISONOUS_STRIKE), type), 1.0f, 0.001f);
    }
}

TEST_F(EnchantSerpentFormDamageTest, NothingChangesWithoutTheBonuses)
{
    for (uint32 id : FOUR)
    {
        SpellInfo const* spell = Melee(id);
        EXPECT_NEAR(Done(spell, SPELL_DIRECT_DAMAGE), 1.0f, 0.001f) << id;
        EXPECT_EQ(DirectCrit(spell), 2000u) << id;
    }
}

TEST_F(EnchantSerpentFormDamageTest, TheCritBonusCountsOnceForHitsTicksAndTheSplash)
{
    GivePredatoryInstincts();
    for (uint32 id : { FOUR[0], FOUR[1], FOUR[2], FOUR[3], uint32(SerpentForm::SPELL_VENOMOUS_FURY_SPLASH) })
    {
        SpellInfo const* spell = Melee(id);
        EXPECT_NEAR(DirectCrit(spell), 2300, 1) << id;
        EXPECT_NEAR(Unit::SpellCriticalDamageBonus(_druid, spell, 1000, _target), 2300, 1) << id;
    }

    SpellInfo const* shred = Melee(SHRED, SPELL_SCHOOL_MASK_NORMAL);
    EXPECT_NEAR(Unit::SpellCriticalDamageBonus(_druid, shred, 1000, _target), 2300, 1);

    SpellInfo const* poison = Melee(SerpentForm::SPELL_POISONOUS_STRIKE);
    EXPECT_EQ(DirectCrit(poison), 2000u);
    EXPECT_EQ(Unit::SpellCriticalDamageBonus(_druid, poison, 1000, _target), 2000u);
}

TEST_F(EnchantSerpentFormDamageTest, TheSplashTakesEachModifierOnce)
{
    GiveSavageRoar();
    GiveNatureTaken(_target, 30);
    GiveNatureTaken(_other, 10);
    SpellInfo const* fury = Melee(SerpentForm::SPELL_VENOMOUS_FURY);

    // 1000 before every modifier: x1.3 Savage Roar, x1.3 taken by the main target.
    float const neutral = SerpentForm::NeutralHitOn(_druid, _target, fury, 1690);
    EXPECT_NEAR(neutral, 1000.0f, 1.0f);

    // Half of it, Savage Roar once again.
    int32 const passed = SerpentForm::SplashValue(neutral, SerpentForm::TargetDoneMultiplier(_druid, _other, fury));
    EXPECT_NEAR(passed, 650, 1);
    // The other target's own +10%, once.
    EXPECT_NEAR(SerpentForm::SplashHit(_druid, _other, fury, passed), 715, 2);
    EXPECT_EQ(SerpentForm::SplashHit(_druid, _other, fury, 0), 0);
}

TEST_F(EnchantSerpentFormDamageTest, TheBurstTakesTheTargetsModifiersAndExecutionerOnce)
{
    GiveSavageRoar();       // the poison's own ticks do not take it, nor does the burst
    GiveNatureTaken(_target, 30);
    SpellInfo const* poison = DeadlyPoison();
    EXPECT_NEAR(SerpentForm::BurstHit(_druid, _target, poison, 1000), 1300, 1);
    EXPECT_EQ(SerpentForm::BurstHit(_druid, _target, poison, 0), 0);

    Give(_druid, RogueData::SPELL_EXECUTIONER, EFFECT_0, SPELL_AURA_DUMMY, 10, 0);
    EXPECT_NEAR(SerpentForm::BurstHit(_druid, _target, poison, 1000), 1300, 1);
    _target->SetHealth(_target->GetMaxHealth() / 10);
    EXPECT_NEAR(SerpentForm::BurstHit(_druid, _target, poison, 1000), 1430, 1);
}
}
