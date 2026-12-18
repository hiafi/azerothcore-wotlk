/*
 * mod-dungeon-bosses, Maraudon: the `.dbtest mara <key> <subcommand>` GM command shell (handoff section 3.2), the
 * shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 349 under "dbtest mara" (nested under the
 * shared `.dbtest` root). The shell owns `.dbtest mara` itself plus `list` and `state` (the 8 boss states, then the
 * sections, the rare, the Spewer and the hard mode); WP-S0 adds `status`, `rare`, `hardmode`, `boss`, `go`, `where`,
 * `slot`, `spewer` and `reset` (MaraudonTestCommand.cpp). Each WP registers its own table from its AddSC_ function
 * under its key (the S0 stubs register `info` already):
 *
 *     noxxion (D1)  razorlash (D2)  vyletongue (D3)  meshlok (D4)  celebras (D5)  rotgrip (D6)  landslide (D7)
 *     gizlock (D8)  theradras (D9)  mother (D9H: the hard mode)  bound (D9H: Zaetar's Bound Spirit)
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleSpores(ChatHandler* handler)
 *         {
 *             Creature* boss = MaraudonTest::FindBoss(handler, MaraudonRework::NPC_NOXXION);
 *             if (!boss)
 *                 return false;
 *             // fire the spores ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& NoxxionTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "spores", HandleSpores, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_noxxion_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_noxxion_rework, MaraudonRework::kInstanceScriptName);
 *         MaraudonTest::RegisterBoss("noxxion", NoxxionTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_MARAUDON_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "MaraudonRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace MaraudonTest
{
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(MaraudonRework::kTestCommand, key, subcommands);
    }

    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, MaraudonRework::kTestCommand, entry);
    }

    inline bool RequireMara(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, MaraudonRework::kTestCommand);
    }

    // bossStateId: the slot, or MaraudonRework::kBossCount for a boss with none (Meshlok, the hard mode's units).
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, MaraudonRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 349 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // The `state` lines after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
