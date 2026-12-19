/*
 * mod-dungeon-bosses, Sunken Temple: the `.dbtest sunk <key> <subcommand>` GM command shell (handoff section 3.2),
 * the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 109 under "dbtest sunk" (nested under
 * the shared `.dbtest` root). The shell owns `.dbtest sunk` itself plus `list` and `state` (the 17 slot states, then
 * the sections, the statues and both hard modes); WP-S0 adds `status`, `statues`, `boss`, `go`, `where`, `slot` and
 * `reset` (SunkenTempleTestCommand.cpp). Each WP registers its own table from its AddSC_ function under its key (the
 * S0 stubs register `info` already):
 *
 *     dreamscythe (D1)  weaver (D2)  pair (D3)  jammalan (D4)  avatar (D5)  shade (D6)  shadehm (D6H)  atal (D7)
 *     atalhm (D7H)  defenders (D8)
 *
 * The D6 and D7 stubs list `hardmode` in their tables already: `.dbtest sunk shade hardmode [show|arm|clear]` and
 * `.dbtest sunk atal hardmode [show|arm|clear]` (HandleShadeHardMode / HandleAtalHardMode below).
 *
 * A WP adds its subcommands like this (in its own .cpp):
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleMist(ChatHandler* handler)
 *         {
 *             Creature* boss = SunkenTempleTest::FindBoss(handler, SunkenTempleRework::NPC_DREAMSCYTHE);
 *             if (!boss)
 *                 return false;
 *             // fire the mist ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& TestCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
 *                 { "mist", HandleMist, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler* as in any AzerothCore command (Optional<std::string>, Tail, ...).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "Optional.h"
#include "SunkenTempleRework.h"
#include <string>

class ChatHandler;
class Creature;
class InstanceScript;

namespace SunkenTempleTest
{
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(SunkenTempleRework::kTestCommand, key, subcommands);
    }

    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, SunkenTempleRework::kTestCommand, entry);
    }

    inline bool RequireSunk(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, SunkenTempleRework::kTestCommand);
    }

    // bossStateId: the slot, or SunkenTempleRework::kBossCount for a unit with none (the adds, the Avatar's helpers).
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, SunkenTempleRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 109 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // The `state` lines after the boss states: the sections, the statues and both hard modes.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);

    // `.dbtest sunk shade hardmode [show|arm|clear]`: the Wake the Dreamer flag (heroic only to arm; never while the
    // Shade fights or once he is DONE). The Essence Font's real path is D6H's.
    bool HandleShadeHardMode(ChatHandler* handler, Optional<std::string> verb);

    // `.dbtest sunk atal hardmode [show|arm|clear]`: The Wardens Return flag (heroic only to arm; never while
    // Atal'alarion fights or once he is DONE). The sixth statue is the real path (the instance's).
    bool HandleAtalHardMode(ChatHandler* handler, Optional<std::string> verb);
}

#endif
