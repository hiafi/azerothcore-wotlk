/*
 * mod-dungeon-bosses, Razorfen Downs: the `.dbtest rfd <key> <subcommand>` GM command shell (handoff section 3.2),
 * the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 129 under "dbtest rfd" (nested under
 * the shared `.dbtest` root). The shell owns `.dbtest rfd` itself plus `list` and `state` (the 5 boss states, then the
 * gong, the fires, the rare and the hard mode); WP-S0 adds `spawn`, `gong`, `fires`, `rare`, `hardmode`, `go`,
 * `where`, `slot` and `reset` (RazorfenDownsTestCommand.cpp). Each WP registers its own table from its AddSC_ function
 * under its key (the S0 stubs register `info` already):
 *
 *     idol (D1)  tutenkash (D2)  mordresh (D3)  glutton (D4)  ragglesnout (D5)  amnennar (D6)
 *     longcold (D6H: the hard mode)  phylactery (D6H: the Coldbringer's Phylactery)
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleBlast(ChatHandler* handler)
 *         {
 *             Creature* boss = RazorfenDownsTest::FindBoss(handler, NPC_MORDRESH);
 *             if (!boss)
 *                 return false;
 *             // fire a Blast ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& MordreshTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "blast", HandleBlast, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_mordresh_fire_eye_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_mordresh_fire_eye_rework, RazorfenDownsRework::kInstanceScriptName);
 *         RazorfenDownsTest::RegisterBoss("mordresh", MordreshTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "RazorfenDownsRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace RazorfenDownsTest
{
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(RazorfenDownsRework::kTestCommand, key, subcommands);
    }

    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, RazorfenDownsRework::kTestCommand, entry);
    }

    inline bool RequireRfd(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, RazorfenDownsRework::kTestCommand);
    }

    // bossStateId: the slot, or RazorfenDownsRework::kBossCount for a boss with none (the rare, Plaguemaw).
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, RazorfenDownsRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 129 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // The `state` lines after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
