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

// Custom: classless enchants W11, Thermal Void - the cloth armor on a real player with worn items: WantedClothArmor
// with the real clause check, Sync, the real aura handlers of 228321 (143) and Rockbiter Weapon (142), and
// Player::UpdateArmor. Not covered: Sync's cast of a missing 228321 and its amount script, which need the spell store
// and the scripts. The pure rules are EnchantThermalVoidTest.cpp.

#include "EnchantThermalVoid.h"
#include "IntegrationTestFixture.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "MysticEnchants.h"
#include "ObjectMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfoTestHelper.h"
#include "gtest/gtest.h"
#include <memory>
#include <vector>

namespace
{
using namespace MysticEnchants;

enum TestItems : uint32
{
    ROBE = 1,
    CLOAK,
    HOOD,
    PLATE_LEGS,
    PLATE_CHEST,
    TEST_ITEMS_END
};

constexpr int32 ROBE_ARMOR = 150;
constexpr int32 CLOAK_ARMOR = 50;
constexpr int32 HOOD_ARMOR = 90;
constexpr int32 PLATE_ARMOR = 1000;
constexpr int32 ICE_ARMOR = 435;

class TestItem : public Item
{
public:
    explicit TestItem(uint32 entry)
    {
        _InitValues();
        SetEntry(entry);
        SetUInt32Value(ITEM_FIELD_MAXDURABILITY, 100);
        SetUInt32Value(ITEM_FIELD_DURABILITY, 100);
    }
};

class ClothPlayer : public TestPlayer
{
public:
    using TestPlayer::TestPlayer;

    // Its attack power readers need more world than the fixture has.
    void UpdateAttackPowerAndDamage(bool /*ranged*/ = false) override { }

    void Wear(uint8 slot, uint32 entry)
    {
        TakeOff(slot);
        m_items[slot] = new TestItem(entry);
    }

    void TakeOff(uint8 slot)
    {
        delete m_items[slot];
        m_items[slot] = nullptr;
    }

    void SetDurability(uint8 slot, uint32 durability)
    {
        m_items[slot]->SetUInt32Value(ITEM_FIELD_DURABILITY, durability);
    }

    void Know(uint32 spellId)
    {
        auto* spell = new PlayerSpell();
        spell->State = PLAYERSPELL_UNCHANGED;
        spell->Active = true;
        spell->specMask = SPEC_MASK_ALL;
        m_spells[spellId] = spell;
    }
};

class EnchantThermalVoidArmorTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();

        AddTemplate(ROBE, ITEM_SUBCLASS_ARMOR_CLOTH, INVTYPE_ROBE, ROBE_ARMOR);
        AddTemplate(CLOAK, ITEM_SUBCLASS_ARMOR_CLOTH, INVTYPE_CLOAK, CLOAK_ARMOR);
        AddTemplate(HOOD, ITEM_SUBCLASS_ARMOR_CLOTH, INVTYPE_HEAD, HOOD_ARMOR);
        AddTemplate(PLATE_LEGS, ITEM_SUBCLASS_ARMOR_PLATE, INVTYPE_LEGS, PLATE_ARMOR);
        AddTemplate(PLATE_CHEST, ITEM_SUBCLASS_ARMOR_PLATE, INVTYPE_CHEST, PLATE_ARMOR);

        // The store holds pointers and nothing in the fixture fills it; the old one comes back in TearDown.
        _store = const_cast<std::vector<ItemTemplate*>*>(sObjectMgr->GetItemTemplateStoreFast());
        _saved = *_store;
        _store->assign(_templates.size(), nullptr);
        for (std::size_t entry = ROBE; entry < _templates.size(); ++entry)
            (*_store)[entry] = &_templates[entry];

        // As mystic_enchant_clause has it: Ice Armor, Rockbiter Weapon and a cloth chest.
        Definition definition;
        definition.id = ENCHANT_THERMAL_VOID;
        definition.aura = ThermalVoid::SPELL_THERMAL_VOID_AURA;
        definition.clauses = { {
            { { RequirementKind::Spell, ThermalVoid::SPELL_ICE_ARMOR } },
            { { RequirementKind::Spell, ThermalVoid::SPELL_ROCKBITER_WEAPON } },
            { { RequirementKind::ClothChest, 0 } } } };
        SetDefinitionsForTest({ definition });

        _duration.Duration[0] = -1;
        _duration.Duration[1] = -1;
        _duration.Duration[2] = -1;

        auto* session = new WorldSession(1, std::string("Cloth"), 0, nullptr, SEC_PLAYER,
            EXPANSION_WRATH_OF_THE_LICH_KING, 0, LOCALE_enUS, 0, false, false, 0);
        session->InitRBACDataForTest();
        _player = new ClothPlayer(session);
        _player->ForceInitValues(1);
        session->SetPlayer(_player);
        _player->SetSession(session);
        _player->SetMap(CreateTestPlayer(2)->GetMap());     // the fixture's map
        _player->AddToWorld();

        // Known, so the clause stays usable when the aura is off: the aura itself must be asked for.
        _player->Know(ThermalVoid::SPELL_ICE_ARMOR);
        _player->Know(ThermalVoid::SPELL_ROCKBITER_WEAPON);
        _player->Wear(EQUIPMENT_SLOT_CHEST, ROBE);
        _player->Wear(EQUIPMENT_SLOT_BACK, CLOAK);
        _player->Wear(EQUIPMENT_SLOT_LEGS, PLATE_LEGS);
        Give(ThermalVoid::SPELL_THERMAL_VOID_AURA);
        Give(ThermalVoid::SPELL_ICE_ARMOR);
        Give(ThermalVoid::SPELL_ROCKBITER_WEAPON, SPELL_AURA_MOD_BASE_RESISTANCE_PCT, 60);
    }

    void TearDown() override
    {
        _player->RemoveAllAuras();
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
            _player->TakeOff(slot);

        _player->RemoveFromWorld();
        SetDefinitionsForTest({});
        *_store = _saved;
        IntegrationTestFixture::TearDown();
    }

    void AddTemplate(uint32 entry, uint32 subClass, uint32 inventoryType, uint32 armor)
    {
        _templates.resize(TEST_ITEMS_END);
        _templates[entry].ItemId = entry;
        _templates[entry].Class = ITEM_CLASS_ARMOR;
        _templates[entry].SubClass = subClass;
        _templates[entry].InventoryType = inventoryType;
        _templates[entry].Armor = armor;
    }

    void Give(uint32 spellId, AuraType type = SPELL_AURA_DUMMY, int32 amount = 0)
    {
        _spells.push_back(SpellInfoBuilder()
            .WithId(spellId)
            .WithEffect(0, SPELL_EFFECT_APPLY_AURA, type)
            .WithEffectBasePoints(0, amount)
            .WithEffectMiscValue(0, SPELL_SCHOOL_MASK_NORMAL)
            .BuildUnique());
        _spells.back()->DurationEntry = &_duration;
        ASSERT_NE(_player->AddAura(_spells.back().get(), 0x1, _player), nullptr);
    }

    // 228321 with a wrong amount, which Sync must correct.
    void GiveStaleClothArmor()
    {
        Give(ThermalVoid::SPELL_CLOTH_ARMOR, SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE, 1);
    }

    int32 Wanted() const { return ThermalVoid::WantedClothArmor(_player); }

    uint32 Armor()
    {
        _player->UpdateArmor();
        return _player->GetArmor();
    }

    ClothPlayer* _player = nullptr;
    SpellDurationEntry _duration{};
    std::vector<std::unique_ptr<SpellInfo>> _spells;
    std::vector<ItemTemplate> _templates;
    std::vector<ItemTemplate*>* _store = nullptr;
    std::vector<ItemTemplate*> _saved;
};

TEST_F(EnchantThermalVoidArmorTest, TheClothCountsTheCloakIncludedAndThePlateDoesNot)
{
    EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + CLOAK_ARMOR));

    _player->Wear(EQUIPMENT_SLOT_HEAD, HOOD);
    EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + CLOAK_ARMOR + HOOD_ARMOR));

    _player->TakeOff(EQUIPMENT_SLOT_BACK);
    EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + HOOD_ARMOR));
}

TEST_F(EnchantThermalVoidArmorTest, ABrokenItemDoesNotCountAndABrokenChestEndsIt)
{
    _player->Wear(EQUIPMENT_SLOT_HEAD, HOOD);
    _player->SetDurability(EQUIPMENT_SLOT_HEAD, 0);
    EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + CLOAK_ARMOR));

    _player->SetDurability(EQUIPMENT_SLOT_CHEST, 0);
    EXPECT_EQ(Wanted(), 0);

    _player->SetDurability(EQUIPMENT_SLOT_CHEST, 100);
    _player->SetDurability(EQUIPMENT_SLOT_HEAD, 100);
    EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + CLOAK_ARMOR + HOOD_ARMOR));
}

TEST_F(EnchantThermalVoidArmorTest, NothingWithAPlateChest)
{
    _player->Wear(EQUIPMENT_SLOT_CHEST, PLATE_CHEST);
    EXPECT_EQ(Wanted(), 0);
}

TEST_F(EnchantThermalVoidArmorTest, NothingWithoutIceArmor)
{
    _player->RemoveAurasDueToSpell(ThermalVoid::SPELL_ICE_ARMOR);
    EXPECT_EQ(Wanted(), 0);
}

TEST_F(EnchantThermalVoidArmorTest, NothingWithoutRockbiter)
{
    _player->RemoveAurasDueToSpell(ThermalVoid::SPELL_ROCKBITER_WEAPON);
    EXPECT_EQ(Wanted(), 0);
}

TEST_F(EnchantThermalVoidArmorTest, NothingWithoutTheEnchant)
{
    _player->RemoveAurasDueToSpell(ThermalVoid::SPELL_THERMAL_VOID_AURA);
    EXPECT_EQ(Wanted(), 0);
}

TEST_F(EnchantThermalVoidArmorTest, NothingInAFormThatMultipliesItemArmor)
{
    for (ShapeshiftForm form : { FORM_BEAR, FORM_DIREBEAR, FORM_DARK_APOTHEOSIS, FORM_METAMORPHOSIS, FORM_MOONKIN,
        FORM_TREE })
    {
        _player->SetShapeshiftForm(form);
        EXPECT_EQ(Wanted(), 0) << "form " << uint32(form);
        // The rest of the enchant stays.
        EXPECT_TRUE(ThermalVoid::IsReady(_player, ThermalVoid::CLAUSE_CLOTH)) << "form " << uint32(form);
    }

    for (ShapeshiftForm form : { FORM_NONE, FORM_DEFENSIVESTANCE, FORM_CAT })
    {
        _player->SetShapeshiftForm(form);
        EXPECT_EQ(Wanted(), 3 * (ROBE_ARMOR + CLOAK_ARMOR)) << "form " << uint32(form);
    }
}

TEST_F(EnchantThermalVoidArmorTest, SyncWritesTheArmorRockbiterMultiplies)
{
    int32 const items = ROBE_ARMOR + CLOAK_ARMOR + PLATE_ARMOR;     // the fixture does not apply the items' own armor
    _player->HandleStatFlatModifier(UNIT_MOD_ARMOR, BASE_VALUE, float(items), true);
    _player->HandleStatFlatModifier(UNIT_MOD_ARMOR, TOTAL_VALUE, float(ICE_ARMOR), true);
    double const before = items * 1.6 + ICE_ARMOR;
    ASSERT_NEAR(Armor(), before, 1.0);

    GiveStaleClothArmor();
    ThermalVoid::Sync(_player);
    // Four times the cloth, the plate once, Ice Armor's own armor not multiplied.
    EXPECT_NEAR(Armor(), (4 * (ROBE_ARMOR + CLOAK_ARMOR) + PLATE_ARMOR) * 1.6 + ICE_ARMOR, 1.0);

    // The cloak comes off (its own armor stays in `items` here): the bonus follows.
    _player->TakeOff(EQUIPMENT_SLOT_BACK);
    ThermalVoid::Sync(_player);
    EXPECT_NEAR(Armor(), (items + 3 * ROBE_ARMOR) * 1.6 + ICE_ARMOR, 1.0);

    _player->SetShapeshiftForm(FORM_DIREBEAR);
    ThermalVoid::Sync(_player);
    EXPECT_FALSE(_player->HasAura(ThermalVoid::SPELL_CLOTH_ARMOR));
    EXPECT_NEAR(Armor(), before, 1.0);
}

TEST_F(EnchantThermalVoidArmorTest, SyncTakesItOffWithIceArmor)
{
    GiveStaleClothArmor();
    _player->RemoveAurasDueToSpell(ThermalVoid::SPELL_ICE_ARMOR);
    ThermalVoid::Sync(_player);
    EXPECT_FALSE(_player->HasAura(ThermalVoid::SPELL_CLOTH_ARMOR));
}
}
