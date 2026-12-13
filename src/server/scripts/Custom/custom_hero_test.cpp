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

// Custom: GM test toggles for the Classless Hero (.agents/plans/classless-hero/classless-hero.PLAN.md, stage HC0).
//
// .hero runes [on|off] makes the GM's own character answer IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY) true,
// the switch every rune and runic power path reads, so those paths can be tested on a non-DK before the Hero class
// exists. Not persisted: logout clears it. Off keeps the allocated runes, frozen, with converted runes reverted: an
// aura that converted a rune skips its own cleanup once the class check is false, and would leave a dangling pointer
// behind. On always resets the runes (InitRunes), also when already on. A Hero always has runes (custom_hero_class.cpp,
// HC3), so the toggle refuses a Hero and never touches its runes; it prints the Hero's server-side rune state instead.

#include "Chat.h"
#include "ChatCommand.h"
#include "HeroMechanics.h"
#include "Player.h"
#include "ScriptMgr.h"
#include <unordered_set>

using namespace Acore::ChatCommands;

namespace
{
    std::unordered_set<ObjectGuid> RuneTesters;
}

class Custom_HeroTest : public PlayerScript
{
public:
    Custom_HeroTest() : PlayerScript("Custom_HeroTest", { PLAYERHOOK_ON_PLAYER_IS_CLASS, PLAYERHOOK_ON_LOGOUT }) { }

    // Asked for every class check on every player: the empty set is the common case and returns at once.
    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context) override
    {
        if (RuneTesters.empty() || playerClass != CLASS_DEATH_KNIGHT || context != CLASS_CONTEXT_ABILITY)
            return std::nullopt;

        if (RuneTesters.count(player->GetGUID()))
            return true;

        return std::nullopt;
    }

    void OnPlayerLogout(Player* player) override
    {
        RuneTesters.erase(player->GetGUID());
    }
};

class Custom_HeroTestCommands : public CommandScript
{
public:
    Custom_HeroTestCommands() : CommandScript("Custom_HeroTestCommands") { }

    ChatCommandTable GetCommands() const override
    {
        static ChatCommandTable heroTable =
        {
            { "runes", HandleRunesCommand, SEC_GAMEMASTER, Console::No }
        };

        static ChatCommandTable commandTable =
        {
            { "hero", heroTable }
        };

        return commandTable;
    }

    static bool HandleRunesCommand(ChatHandler* handler, Optional<bool> enable)
    {
        Player* player = handler->GetPlayer();
        if (!player)
            return false;

        if (Hero::IsHero(player))
        {
            // Read-only: the server's rune state, to tell a server refusal from a client one (HC3 playtest).
            handler->SendSysMessage("A Hero always has runes; the rune test is for the other classes. Server runes:");
            for (uint8 i = 0; i < MAX_RUNES; ++i)
                handler->PSendSysMessage("  rune {}: type {} (base {}), cooldown {} ms, grace {} ms, {}", i,
                    uint32(player->GetCurrentRune(i)), uint32(player->GetBaseRune(i)), player->GetRuneCooldown(i),
                    player->GetGracePeriod(i), player->GetRuneCooldown(i) ? "recharging" : "ready");

            return true;
        }

        ObjectGuid guid = player->GetGUID();
        bool on = enable ? *enable : !RuneTesters.count(guid);
        if (on)
        {
            RuneTesters.insert(guid);
            player->InitRunes();
        }
        else if (RuneTesters.erase(guid))
        {
            for (uint8 i = 0; i < MAX_RUNES; ++i)
            {
                player->ConvertRune(i, player->GetBaseRune(i));
                player->SetRuneConvertAura(i, nullptr);
            }
        }

        handler->PSendSysMessage("Hero rune test: {}.", on ? "on" : "off");
        return true;
    }
};

void AddSC_custom_hero_test()
{
    new Custom_HeroTest();
    new Custom_HeroTestCommands();
}
