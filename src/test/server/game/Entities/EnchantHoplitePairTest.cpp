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

// Custom: classless enchants W11, Hoplite - the pairing through the core's own checks on a real player: FindEquipSlot,
// CanEquipItem in both directions and while the items load, and AutoUnequipOffhandIfNeed. Each of the four hooks has a
// test that fails without it. The pure rule is EnchantHopliteTest.cpp.

#include "EnchantHoplite.h"
#include "HunterMechanics.h"
#include "IntegrationTestFixture.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "gtest/gtest.h"
#include <array>
#include <cstdlib>
#include <vector>

namespace
{
using namespace MysticEnchants;

enum TestItems : uint32
{
    POLEARM = 1,
    SHIELD,
    BOOK,
    STAFF,
    JUNK,
    MAX_TEST_ITEM,
};

// A bare Item has no value array yet, and Item::Create wants the template and the owner.
class TestItem : public Item
{
public:
    TestItem(uint32 entry, uint8 slot)
    {
        _InitValues();
        SetEntry(entry);
        SetUInt32Value(ITEM_FIELD_STACK_COUNT, 1);
        SetSlot(slot);
    }
};

class HoplitePlayer : public TestPlayer
{
public:
    using TestPlayer::TestPlayer;

    void Wear(uint8 slot, uint32 entry)
    {
        delete m_items[slot];
        m_items[slot] = new TestItem(entry, slot);
    }

    void FillBackpack()
    {
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
            Wear(slot, JUNK);
    }

    void KnowThrust()
    {
        auto* spell = new PlayerSpell();
        spell->State = PLAYERSPELL_TEMPORARY;       // as MysticEnchants teaches it
        spell->Active = true;
        spell->specMask = SPEC_MASK_ALL;
        m_spells[Hoplite::SPELL_THRUST] = spell;
    }

    void KnowSkill(uint32 skill)
    {
        uint8 const pos = uint8(mSkillStatus.size());
        mSkillStatus.emplace(skill, SkillStatusData(pos, SKILL_UNCHANGED));
        SetUInt32Value(PLAYER_SKILL_VALUE_INDEX(pos), MAKE_SKILL_VALUE(1, 1));
    }
};

class EnchantHoplitePairTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();

        SetTemplate(POLEARM, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_POLEARM, INVTYPE_2HWEAPON);
        SetTemplate(SHIELD, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD, INVTYPE_SHIELD);
        SetTemplate(BOOK, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_MISC, INVTYPE_HOLDABLE);
        SetTemplate(STAFF, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_STAFF, INVTYPE_2HWEAPON);
        SetTemplate(JUNK, ITEM_CLASS_MISC, 0, INVTYPE_NON_EQUIP);

        // The store holds pointers and nothing in the fixture fills it; the old one comes back in TearDown.
        _store = const_cast<std::vector<ItemTemplate*>*>(sObjectMgr->GetItemTemplateStoreFast());
        _saved = *_store;
        _store->assign(MAX_TEST_ITEM, nullptr);
        for (uint32 entry = POLEARM; entry < MAX_TEST_ITEM; ++entry)
            (*_store)[entry] = &_templates[entry];

        auto* session = new WorldSession(1, std::string("Hoplite"), 0, nullptr, SEC_PLAYER,
            EXPANSION_WRATH_OF_THE_LICH_KING, 0, LOCALE_enUS, 0, false, false, 0);
        session->InitRBACDataForTest();
        _player = new HoplitePlayer(session);
        _player->ForceInitValues(1);
        session->SetPlayer(_player);
        _player->SetSession(session);
        _player->setRace(RACE_HUMAN);
        _player->SetByteValue(UNIT_FIELD_BYTES_0, 1, CLASS_WARRIOR);
        for (uint32 skill : { SKILL_POLEARMS, SKILL_SHIELD, SKILL_STAVES })
            _player->KnowSkill(skill);
    }

    void TearDown() override
    {
        *_store = _saved;
        IntegrationTestFixture::TearDown();
    }

    void SetTemplate(uint32 entry, uint32 itemClass, uint32 subClass, uint32 inventoryType)
    {
        ItemTemplate& proto = _templates[entry];
        proto.ItemId = entry;
        proto.Class = itemClass;
        proto.SubClass = subClass;
        proto.InventoryType = inventoryType;
        proto.AllowableClass = 0xFFFFFFFF;
        proto.AllowableRace = 0xFFFFFFFF;
        proto.Stackable = 1;
    }

    // `loading`: as Player::_LoadInventory asks for a saved item.
    InventoryResult CanEquip(uint8 slot, uint32 entry, bool loading = false)
    {
        TestItem item(entry, NULL_SLOT);
        uint16 dest = 0;
        InventoryResult const result = _player->CanEquipItem(slot, dest, &item, false, !loading);
        if (result == EQUIP_ERR_OK)
        {
            EXPECT_EQ(dest, (INVENTORY_SLOT_BAG_0 << 8) | slot);
        }

        return result;
    }

    uint8 FreeSlot(uint32 entry)
    {
        return _player->FindEquipSlot(&_templates[entry], NULL_SLOT, false);
    }

    // The process of a death test: the saved pair, loaded on the classless realm without the taught spell. 0 is right.
    [[noreturn]] void LoadOnTheClasslessRealm()
    {
        _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
        int failed = 0;
        if (!Hunter::IsClasslessRealm())
            failed = 1;
        else if (CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD, true) != EQUIP_ERR_OK)
            failed = 2;
        else if (CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD) != EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED)
            failed = 3;
        else if (CanEquip(EQUIPMENT_SLOT_OFFHAND, BOOK, true) != EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED)
            failed = 4;

        std::_Exit(failed);
    }

    HoplitePlayer* _player = nullptr;
    std::array<ItemTemplate, MAX_TEST_ITEM> _templates{};
    std::vector<ItemTemplate*>* _store = nullptr;
    std::vector<ItemTemplate*> _saved;
};

TEST_F(EnchantHoplitePairTest, AShieldGoesOnBesideAPolearm)
{
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD), EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED);

    _player->KnowThrust();
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD), EQUIP_ERR_OK);
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, BOOK), EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED);
}

TEST_F(EnchantHoplitePairTest, NoShieldBesideAStaff)
{
    _player->KnowThrust();
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, STAFF);
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD), EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED);
    EXPECT_EQ(FreeSlot(SHIELD), NULL_SLOT);
}

// With a free bag slot the core allows the two-hander either way and moves the shield; full bags tell the two apart.
TEST_F(EnchantHoplitePairTest, APolearmGoesOnBesideAShieldWithFullBags)
{
    _player->Wear(EQUIPMENT_SLOT_OFFHAND, SHIELD);
    _player->FillBackpack();
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_MAINHAND, POLEARM), EQUIP_ERR_INVENTORY_FULL);

    _player->KnowThrust();
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_MAINHAND, POLEARM), EQUIP_ERR_OK);
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_MAINHAND, STAFF), EQUIP_ERR_INVENTORY_FULL);
}

TEST_F(EnchantHoplitePairTest, TheOffHandSlotIsOfferedBesideAPolearm)
{
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    EXPECT_EQ(FreeSlot(SHIELD), NULL_SLOT);

    _player->KnowThrust();
    EXPECT_EQ(FreeSlot(SHIELD), EQUIPMENT_SLOT_OFFHAND);
    EXPECT_EQ(FreeSlot(BOOK), NULL_SLOT);
}

// Without the hook the check takes the shield off, which this player has too little world for: the test crashes there.
// For that reason nothing here covers the shield that does move to the bags (no taught spell).
TEST_F(EnchantHoplitePairTest, TheZoneCheckLeavesTheShieldOn)
{
    _player->KnowThrust();
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    _player->Wear(EQUIPMENT_SLOT_OFFHAND, SHIELD);

    Item* shield = _player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    _player->AutoUnequipOffhandIfNeed();
    EXPECT_EQ(_player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND), shield);
}

// Off the classless realm, which is what the test build reads without a config, a load asks for the spell as well.
TEST_F(EnchantHoplitePairTest, ASavedPairNeedsTheSpellOnClassic)
{
    if (Hunter::IsClasslessRealm())
        GTEST_SKIP() << "Custom.Realm.Classless is set";

    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD, true), EQUIP_ERR_CANT_EQUIP_WITH_TWOHANDED);

    _player->KnowThrust();
    EXPECT_EQ(CanEquip(EQUIPMENT_SLOT_OFFHAND, SHIELD, true), EQUIP_ERR_OK);
}

// The realm is read once per process, so the classless one gets its own: a "threadsafe" death test starts the test
// binary again for this test alone, with the option in the environment.
TEST_F(EnchantHoplitePairTest, ASavedPairLoadsWithoutTheSpellOnTheClasslessRealm)
{
#if defined(GTEST_HAS_DEATH_TEST) && !defined(_WIN32)
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    char const* option = "AC_CUSTOM_REALM_CLASSLESS";
    setenv(option, "1", 1);
    EXPECT_EXIT(LoadOnTheClasslessRealm(), testing::ExitedWithCode(0), "");
    unsetenv(option);
#else
    GTEST_SKIP() << "no death tests here";
#endif
}
}
