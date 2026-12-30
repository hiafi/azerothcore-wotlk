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

// Custom: classless enchants W11, Thermal Void - the armor written to the player: the aura type of 228321 (143) against
// Rockbiter Weapon's percent (142), through the real aura handlers and Player::UpdateArmor. The amount's rule is
// EnchantThermalVoidTest.cpp.

#include "EnchantThermalVoid.h"
#include "IntegrationTestFixture.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfoTestHelper.h"
#include "gtest/gtest.h"
#include <memory>
#include <vector>

namespace
{
using namespace MysticEnchants;

constexpr uint32 CLOTH = 726;               // the item armor of the design's example
constexpr uint32 PLATE = 1000;
constexpr int32 ROCKBITER_PCT = 60;
constexpr float ICE_ARMOR = 435.0f;

// Armor only: its attack power readers need more world than the fixture has.
class ArmorPlayer : public TestPlayer
{
public:
    using TestPlayer::TestPlayer;

    void UpdateAttackPowerAndDamage(bool /*ranged*/ = false) override { }
};

class EnchantThermalVoidArmorTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();

        auto* session = new WorldSession(1, std::string("Cloth"), 0, nullptr, SEC_PLAYER,
            EXPANSION_WRATH_OF_THE_LICH_KING, 0, LOCALE_enUS, 0, false, false, 0);
        session->InitRBACDataForTest();
        _player = new ArmorPlayer(session);
        _player->ForceInitValues(1);
        session->SetPlayer(_player);
        _player->SetSession(session);
        _player->SetMap(CreateTestPlayer(2)->GetMap());     // the fixture's map
        _player->AddToWorld();
    }

    void TearDown() override
    {
        _player->RemoveFromWorld();
        IntegrationTestFixture::TearDown();
    }

    // The effect of an aura on the player, put on through its handler as a stat recount does.
    AuraEffect* Apply(uint32 spellId, AuraType type, int32 amount)
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(spellId)
            .WithEffect(0, SPELL_EFFECT_APPLY_AURA, type)
            .WithEffectBasePoints(0, amount)
            .WithEffectMiscValue(0, SPELL_SCHOOL_MASK_NORMAL)
            .BuildUnique());
        Aura* aura = Aura::TryCreate(_spells.back().get(), 1, _player, _player);
        AuraEffect* effect = aura ? aura->GetEffect(0) : nullptr;
        if (effect)
            effect->HandleEffect(_player, AURA_EFFECT_HANDLE_STAT, true);

        return effect;
    }

    uint32 Armor()
    {
        _player->UpdateArmor();
        return _player->GetArmor();
    }

    ArmorPlayer* _player = nullptr;
    std::vector<std::unique_ptr<SpellInfo>> _spells;
};

TEST_F(EnchantThermalVoidArmorTest, RockbiterMultipliesTheClothBonusAndNotTheIceArmor)
{
    // Agility gives two armor a point; the fixture's player has none.
    ASSERT_EQ(Armor(), 0u);
    _player->HandleStatFlatModifier(UNIT_MOD_ARMOR, BASE_VALUE, float(CLOTH + PLATE), true);
    _player->HandleStatFlatModifier(UNIT_MOD_ARMOR, TOTAL_VALUE, ICE_ARMOR, true);

    ASSERT_NE(Apply(900001, SPELL_AURA_MOD_BASE_RESISTANCE_PCT, ROCKBITER_PCT), nullptr);
    EXPECT_NEAR(Armor(), (CLOTH + PLATE) * 1.6 + 435, 1.0);

    AuraEffect* cloth = Apply(ThermalVoid::SPELL_CLOTH_ARMOR, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE,
        ThermalVoid::ClothArmorBonus(CLOTH));
    ASSERT_NE(cloth, nullptr);
    EXPECT_NEAR(Armor(), (4 * CLOTH + PLATE) * 1.6 + 435, 1.0);     // the plate counts once

    // Taken off, nothing stays.
    cloth->HandleEffect(_player, AURA_EFFECT_HANDLE_STAT, false);
    EXPECT_NEAR(Armor(), (CLOTH + PLATE) * 1.6 + 435, 1.0);
}
}
