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

// Custom: the Classless Hero class, class 10 (.agents/plans/classless-hero/classless-hero.PLAN.md, stage HC2).
//
// - The creation gate (decision 2A, plan section 3.3): a Classic realm refuses a Hero to every account but a GM's;
//   a Classless realm (Custom.Realm.Classless) refuses every other class. The server half of the realm split: the
//   create screen shows the Hero button on every realm.
// - First login: the start outfit (the Warrior's, ruling 5A) is stored at creation, before the Hero knows any weapon
//   skill, so its weapon lands in the backpack. Custom_WeaponProficiency grants the weapon skills on login (the
//   Hero's SkillRaceClassInfo rows, apps/dbc-tools/source/world/hero_class.py), and this equips the weapon once.
// The creation data (stats, start position, action bar, skills, racials) is world-DB and dbc-tools data, not code.

#include "AccountMgr.h"
#include "HeroMechanics.h"
#include "HunterMechanics.h"
#include "Item.h"
#include "Player.h"
#include "Realm.h"
#include "ScriptMgr.h"
#include "World.h"
#include "WorldSession.h"
#include "WorldSessionMgr.h"

class Custom_HeroCreationGate : public AccountScript
{
public:
    Custom_HeroCreationGate()
        : AccountScript("Custom_HeroCreationGate", { ACCOUNTHOOK_CAN_ACCOUNT_CREATE_CHARACTER }) { }

    bool CanAccountCreateCharacter(uint32 accountId, uint8 /*charRace*/, uint8 charClass) override
    {
        // The creating session's security level; the login DB only when no session is found.
        WorldSession const* session = sWorldSessionMgr->FindSession(accountId);
        uint32 const security = session ? uint32(session->GetSecurity())
                                         : AccountMgr::GetSecurity(accountId, realm.Id.Realm);
        bool const gameMaster = AccountMgr::IsGMAccount(security);
        return Hero::MayCreateCharacter(charClass, Hunter::IsClasslessRealm(), gameMaster);
    }
};

class Custom_HeroFirstLogin : public PlayerScript
{
public:
    Custom_HeroFirstLogin() : PlayerScript("Custom_HeroFirstLogin", { PLAYERHOOK_ON_FIRST_LOGIN }) { }

    void OnPlayerFirstLogin(Player* player) override
    {
        if (!Hero::IsHero(player))
            return;

        // The second pass of Player::Create, for the weapons only: equip each backpack weapon that now fits a slot.
        for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < INVENTORY_SLOT_ITEM_END; ++slot)
        {
            Item* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot);
            if (!item || item->GetTemplate()->Class != ITEM_CLASS_WEAPON)
                continue;

            uint16 dest;
            if (player->CanEquipItem(NULL_SLOT, dest, item, false) != EQUIP_ERR_OK)
                continue;

            player->RemoveItem(INVENTORY_SLOT_BAG_0, slot, true);
            player->EquipItem(dest, item, true);
        }
    }
};

void AddSC_custom_hero()
{
    new Custom_HeroCreationGate();
    new Custom_HeroFirstLogin();
}
