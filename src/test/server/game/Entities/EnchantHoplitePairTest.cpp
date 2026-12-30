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

// Custom: classless enchants W11, Hoplite - the pairing as the core asks it, on a real player with worn items: the
// taught spell, both directions, and AutoUnequipOffhandIfNeed, which runs at every zone change and login. The rule is
// EnchantHopliteTest.cpp.

#include "EnchantHoplite.h"
#include "IntegrationTestFixture.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "ObjectMgr.h"
#include "gtest/gtest.h"
#include <algorithm>
#include <vector>

namespace
{
using namespace MysticEnchants;

constexpr uint32 POLEARM = 1;
constexpr uint32 SHIELD = 2;
constexpr uint32 BOOK = 3;
constexpr uint32 STAFF = 4;

class HoplitePlayer : public TestPlayer
{
public:
    using TestPlayer::TestPlayer;

    void Wear(uint8 slot, uint32 entry)
    {
        delete m_items[slot];
        m_items[slot] = new Item();
        m_items[slot]->SetEntry(entry);
    }

    void KnowThrust()
    {
        auto* spell = new PlayerSpell();
        spell->State = PLAYERSPELL_TEMPORARY;       // as MysticEnchants teaches it
        spell->Active = true;
        spell->specMask = SPEC_MASK_ALL;
        m_spells[Hoplite::SPELL_THRUST] = spell;
    }
};

class EnchantHoplitePairTest : public IntegrationTestFixture
{
protected:
    void SetUp() override
    {
        IntegrationTestFixture::SetUp();

        AddTemplate(POLEARM, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_POLEARM, INVTYPE_2HWEAPON);
        AddTemplate(SHIELD, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD, INVTYPE_SHIELD);
        AddTemplate(BOOK, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_MISC, INVTYPE_HOLDABLE);
        AddTemplate(STAFF, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_STAFF, INVTYPE_2HWEAPON);

        // The store holds pointers and nothing in the fixture fills it; the old one comes back in TearDown.
        _store = const_cast<std::vector<ItemTemplate*>*>(sObjectMgr->GetItemTemplateStoreFast());
        _saved = *_store;
        _store->assign(_templates.size(), nullptr);
        for (std::size_t entry = 1; entry < _templates.size(); ++entry)
            (*_store)[entry] = &_templates[entry];

        auto* session = new WorldSession(1, std::string("Hoplite"), 0, nullptr, SEC_PLAYER,
            EXPANSION_WRATH_OF_THE_LICH_KING, 0, LOCALE_enUS, 0, false, false, 0);
        session->InitRBACDataForTest();
        _player = new HoplitePlayer(session);
        _player->ForceInitValues(1);
        session->SetPlayer(_player);
        _player->SetSession(session);
    }

    void TearDown() override
    {
        *_store = _saved;
        IntegrationTestFixture::TearDown();
    }

    void AddTemplate(uint32 entry, uint32 itemClass, uint32 subClass, uint32 inventoryType)
    {
        _templates.resize(std::max<std::size_t>(_templates.size(), entry + 1));
        _templates[entry].ItemId = entry;
        _templates[entry].Class = itemClass;
        _templates[entry].SubClass = subClass;
        _templates[entry].InventoryType = inventoryType;
    }

    HoplitePlayer* _player = nullptr;
    std::vector<ItemTemplate> _templates;
    std::vector<ItemTemplate*>* _store = nullptr;
    std::vector<ItemTemplate*> _saved;
};

TEST_F(EnchantHoplitePairTest, TheTaughtTemporarySpellPairsBothWays)
{
    ASSERT_TRUE(sObjectMgr->GetItemTemplate(SHIELD));
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    EXPECT_FALSE(Hoplite::PairsOffhand(_player, &_templates[SHIELD]));

    _player->KnowThrust();
    EXPECT_TRUE(Hoplite::PairsOffhand(_player, &_templates[SHIELD]));
    EXPECT_FALSE(Hoplite::PairsOffhand(_player, &_templates[BOOK]));

    EXPECT_FALSE(Hoplite::PairsMainhand(_player, &_templates[POLEARM]));    // no shield worn yet
    _player->Wear(EQUIPMENT_SLOT_OFFHAND, SHIELD);
    EXPECT_TRUE(Hoplite::PairsMainhand(_player, &_templates[POLEARM]));
    EXPECT_FALSE(Hoplite::PairsMainhand(_player, &_templates[STAFF]));
}

TEST_F(EnchantHoplitePairTest, ALoadOffTheClasslessRealmStillAsksForTheSpell)
{
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    EXPECT_FALSE(Hoplite::PairsOffhand(_player, &_templates[SHIELD], true));
}

TEST_F(EnchantHoplitePairTest, TheZoneCheckLeavesTheShieldOn)
{
    _player->KnowThrust();
    _player->Wear(EQUIPMENT_SLOT_MAINHAND, POLEARM);
    _player->Wear(EQUIPMENT_SLOT_OFFHAND, SHIELD);

    Item* shield = _player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    _player->AutoUnequipOffhandIfNeed();
    EXPECT_EQ(_player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND), shield);
}
}
