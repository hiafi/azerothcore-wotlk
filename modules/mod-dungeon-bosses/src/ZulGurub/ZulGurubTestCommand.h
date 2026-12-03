/*
 * mod-dungeon-bosses, Zul'Gurub: the `.dbtest zg <key> <subcommand>` GM command shell (HANDOFF section 3.2.5, Df-3),
 * the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 309 under "dbtest zg" (shell 12 of
 * kMaxShells 16, nested under the shared `.dbtest` root). The shell owns `.dbtest zg` itself plus `list` and `state`
 * (the 19 boss states, then the offerings, the pull latches, the aspects, the ladder, the summons and the raid frame's
 * knobs and live fight); WP-S0 adds (ZulGurubTestCommand.cpp; DC-ZG's contract):
 *
 *   .dbtest zg health <pct>                    the raid frame's test health scale, 1..100 (100 clears), for the next
 *                                              raid boss pull in this instance only (refused while a fight runs)
 *   .dbtest zg count <n>                       the held count for the next pull, exactly n (0 clears; 0..80)
 *   .dbtest zg pull <boss>                     pull now: the raid frame's PullNow (the nearest living non-GM player on
 *                                              the map); a stock AI (wave 2 unbound) attacks that player
 *   .dbtest zg summon <edge|gahz>              the item summon (Df-36: lootable, credited, logged as a test)
 *   .dbtest zg hardmode <priest|hakkar> <on|off>  a priest's offering (heroic only, never while it fights or is dead);
 *                                              hakkar: the aspect override, on = all five, off = none
 *   .dbtest zg aspects <0-5|clear>             Hakkar's aspects for his next pull: the first n loa in drink order, or
 *                                              back to the earned ones (refused while he fights; not saved)
 *   .dbtest zg lockout                         read only: the instance id, difficulty, reset time and each player on
 *                                              the map with their bind (perm or not)
 *   .dbtest zg wave                            the wave switch and each encounter's live ScriptName
 *   .dbtest zg go <place>                      teleport: entrance, the ten bosses, altar-hireek .. altar-bethekk
 *   .dbtest zg boss <slot> <state>             set a slot's state (0 NOT_STARTED, 1 IN_PROGRESS, 3 DONE ...)
 *
 * Boss keys (kBossKeys): jeklik venoxis marli arlokk thekal hakkar mandokir jindo gahzranka edge; the hard mode WPs'
 * keys (kHardModeKeys): jeklikhm venoxishm marlihm arlokkhm thekalhm hakkarhm. Each WP registers its own table from
 * its AddSC_ function under its key (the S0 stubs register `info` already):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleDive(ChatHandler* handler)
 *         {
 *             Creature* boss = ZgTest::FindBoss(handler, ZulGurubRework::NPC_JEKLIK);
 *             if (!boss)
 *                 return false;
 *             // fire a Dive now ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& JeklikTestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "dive", HandleDive, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_jeklik_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_jeklik_rework, ZulGurubRework::kInstanceScriptName);
 *         ZgTest::RegisterBoss("jeklik", JeklikTestCommands());
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<uint32>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_ZUL_GURUB_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_ZUL_GURUB_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "ZulGurubRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace ZgTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(ZulGurubRework::kTestCommand, key, subcommands);
    }

    // The creature a subcommand acts on: the selected creature when its entry is `entry`, else the nearest one alive
    // within 200 yd of the GM. Sends an error and returns nullptr when there is none or the GM is not in Zul'Gurub.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, ZulGurubRework::kTestCommand, entry);
    }

    // Sends an error and returns false when the GM is not on map 309.
    inline bool RequireZulGurub(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, ZulGurubRework::kTestCommand);
    }

    // Prints the unit's entry, health, boss state (bossStateId) and combat state: a ready-made `info` body.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, ZulGurubRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script; sends an error and returns nullptr when there is none or the GM is not in Zul'Gurub.
    InstanceScript* GmInstance(ChatHandler* handler);

    // A boss slot's creature on the GM's map (the instance's slot key), alive or dead; nullptr when not in the map.
    Creature* SlotCreature(ChatHandler* handler, uint32 slot);

    // The instance's lines of `.dbtest zg state` after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);

    // A boss table's `hardmode <on|off>` body (a priest's offering through the GM path; hakkar: the aspect override).
    bool ArmHardMode(ChatHandler* handler, uint32 slot, bool on);
}

#endif
