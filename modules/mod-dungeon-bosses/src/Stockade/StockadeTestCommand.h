/*
 * mod-dungeon-bosses, Stormwind Stockade: the `.dbtest stockade <key> <subcommand>` GM command shell (handoff section
 * 3.2 item 11), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 34 under
 * "dbtest stockade" (shell 13 of kMaxShells 16, nested under the shared `.dbtest` root). The shell owns
 * `.dbtest stockade` itself plus `list` and `state` (the 7 boss states, then the rescued mask, the trios, Bruegal's
 * roll, the Bazil gate, the door roster and the hard mode); WP-S0 adds `hostages`, `spawn`, `gate`, `hardmode`,
 * `roster`, `go`, `where`, `slot` and `reset` (StockadeTestCommand.cpp). Each WP registers its own table from its
 * AddSC_ function under its key (the S0 stubs register `info` already, `state` for the hard mode):
 *
 *     targorr (D1)  bruegal (D2)  dextren (D3)  kam (D4)  hamhock (D5)  bazil (D6)  stormroom (D6H)
 *
 * The handoff's "`.dbtest stockade boss <boss> <mechanic>`" is `.dbtest stockade <boss key> <mechanic>` here (the
 * Uldaman shape); `slot <id> <state>` sets a slot.
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleChop(ChatHandler* handler)
 *         {
 *             Creature* boss = StockadeTest::FindBoss(handler, NPC_TARGORR);
 *             if (!boss)
 *                 return false;
 *             // fire a Chop ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& TargorrTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "chop", HandleChop, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_targorr_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_targorr_rework, StockadeRework::kInstanceScriptName);
 *         StockadeTest::RegisterBoss("targorr", TargorrTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_STOCKADE_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "StockadeRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace StockadeTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(StockadeRework::kTestCommand, key, subcommands);
    }

    // The creature a subcommand acts on: the selected creature when its entry is `entry`, else the nearest one alive
    // within 200 yd of the GM. Sends an error and returns nullptr when there is none or the GM is not in the Stockade.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, StockadeRework::kTestCommand, entry);
    }

    // Sends an error and returns false when the GM is not on map 34.
    inline bool RequireStockade(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, StockadeRework::kTestCommand);
    }

    // Prints the unit's entry, health, boss state (bossStateId) and combat state: a ready-made `info` body.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, StockadeRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script; sends an error and returns nullptr when there is none or the GM is not in the Stockade.
    InstanceScript* GmInstance(ChatHandler* handler);

    // The instance's lines of `.dbtest stockade state` after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
