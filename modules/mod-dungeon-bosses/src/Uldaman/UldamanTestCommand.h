/*
 * mod-dungeon-bosses, Uldaman: the `.dbtest uldaman <key> <subcommand>` GM command shell (handoff section 3.2 item
 * 11), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 70 under "dbtest uldaman" (shell
 * 11 of 12, nested under the shared `.dbtest` root). The shell owns `.dbtest uldaman` itself plus `list` and `state`
 * (the 10 boss states, then the Keystone, the Seal, the doors, the trial, the chest, the End NPC, the hard mode and the
 * section); WP-S0 adds `section`, `release`, `hardmode`, `trial`, `chest`, `endnpc`, `doors`, `go`, `where` and `boss`
 * (UldamanTestCommand.cpp). Each WP registers its own table from its AddSC_ function under its key (the S0 stubs
 * register `info` already):
 *
 *     revelosh (D1)  dwarves (D2)  ironaya (D3)  sentinel (D4)  stonekeeper (D5)  galgann (D6)  grimlok (D7)
 *     keepers (D8)  archaedas (D9)  makers (D9H)
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleSurge(ChatHandler* handler)
 *         {
 *             Creature* boss = UldamanTest::FindBoss(handler, NPC_REVELOSH);
 *             if (!boss)
 *                 return false;
 *             // fire a Wild Surge ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& ReveloshTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
 *                 { "surge", HandleSurge, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_revelosh_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_revelosh_rework, UldamanRework::kInstanceScriptName);
 *         UldamanTest::RegisterBoss("revelosh", ReveloshTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "UldamanRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace UldamanTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(UldamanRework::kTestCommand, key, subcommands);
    }

    // The creature a subcommand acts on: the selected creature when its entry is `entry`, else the nearest one alive
    // within 200 yd of the GM. Sends an error and returns nullptr when there is none or the GM is not in Uldaman.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, UldamanRework::kTestCommand, entry);
    }

    // Sends an error and returns false when the GM is not on map 70.
    inline bool RequireUldaman(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, UldamanRework::kTestCommand);
    }

    // Prints the unit's entry, health, boss state (bossStateId) and combat state: a ready-made `info` body.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, UldamanRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script; sends an error and returns nullptr when there is none or the GM is not in Uldaman.
    InstanceScript* GmInstance(ChatHandler* handler);

    // The instance's lines of `.dbtest uldaman state` after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
