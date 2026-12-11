/*
 * mod-dungeon-bosses, Razorfen Kraul: the `.dbtest kraul <key> <subcommand>` GM command shell (handoff section 3.2
 * item 8), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 47 under "dbtest kraul"
 * (shell 16 of kMaxShells 24, nested under the shared `.dbtest` root). The shell owns `.dbtest kraul` itself plus
 * `list` and `state` (the 10 boss states, then the rolls, the hard mode, Agathelos's walk, Willix's defense and the end
 * goblin); WP-S0 adds `spawn`, `hardmode`, `door`, `willix`, `body`, `go`, `where`, `slot` and `reset`
 * (RazorfenKraulTestCommand.cpp). Each WP registers its own table from its AddSC_ function under its key (the S0 stubs
 * register `info` already):
 *
 *     roogug (D1)  jargba (D2)  aggem (D3)  ramtusk (D4)  halmgar (D5)  agathelos (D6)  hunter (D7)  charlga (D8)
 *     allies (D8H)  tainted (D9)
 *
 * The handoff's "`.dbtest kraul boss <name> <mechanic>`" is `.dbtest kraul <boss key> <mechanic>` here (the Stockade
 * and Uldaman shape: one table per boss, each WP's own); `slot <id> <state>` sets a slot.
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleSwig(ChatHandler* handler)
 *         {
 *             Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_ROOGUG);
 *             if (!boss)
 *                 return false;
 *             // fire a Swig ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& RoogugTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "swig", HandleSwig, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_roogug_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_roogug_rework, RazorfenKraulRework::kInstanceScriptName);
 *         RazorfenKraulTest::RegisterBoss("roogug", RoogugTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "RazorfenKraulRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace RazorfenKraulTest
{
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(RazorfenKraulRework::kTestCommand, key, subcommands);
    }

    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, RazorfenKraulRework::kTestCommand, entry);
    }

    inline bool RequireKraul(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, RazorfenKraulRework::kTestCommand);
    }

    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, RazorfenKraulRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 47 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // The `state` lines after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
