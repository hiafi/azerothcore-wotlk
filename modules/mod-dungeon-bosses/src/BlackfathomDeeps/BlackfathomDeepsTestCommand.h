/*
 * mod-dungeon-bosses, Blackfathom Deeps: the `.dbtest bfd <key> <subcommand>` GM command shell (handoff section 3.1,
 * section 3.2), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 48 under "dbtest bfd"
 * (nested under the shared `.dbtest` root). The shell owns `.dbtest bfd` itself plus `list` and `state` (the 8 boss
 * states, then the fires, the portal, the shrine, the altar and the hard mode); WP-S0 adds `spawn`, `fires`,
 * `hardmode`, `go`, `where`, `slot` and `reset` (BlackfathomDeepsTestCommand.cpp). Each WP registers its own table from
 * its AddSC_ function under its key (the S0 stubs register `info` already):
 *
 *     baron (D1)  ghamoora (D2)  sarevess (D3)  gelihast (D4)  lorgus (D5)  kelris (D6)  serrakis (D7)
 *     akumai (D8)  void (D8H: the hard mode)  reliquary (D8H: the Twilight Reliquary)
 *
 * The handoff's "`.dbtest bfd <boss> <key>`" (swell, surge, fling, spout, orb, web, march, net, shield, dream, murk,
 * rush, wash, reliquary, void) is `.dbtest bfd <boss key> <mechanic>` here, each WP's own table; `slot <id> <state>`
 * sets a slot and `spawn baron` respawns Baron.
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleSwell(ChatHandler* handler)
 *         {
 *             Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_BARON);
 *             if (!boss)
 *                 return false;
 *             // fire a Swell ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& BaronTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "swell", HandleSwell, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_baron_aquanis_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_baron_aquanis_rework, BlackfathomDeepsRework::kInstanceScriptName);
 *         BlackfathomDeepsTest::RegisterBoss("baron", BaronTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_TEST_COMMAND_H

#include "BlackfathomDeepsRework.h"
#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace BlackfathomDeepsTest
{
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(BlackfathomDeepsRework::kTestCommand, key, subcommands);
    }

    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, BlackfathomDeepsRework::kTestCommand, entry);
    }

    inline bool RequireBfd(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, BlackfathomDeepsRework::kTestCommand);
    }

    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, BlackfathomDeepsRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 48 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // The `state` lines after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
