/*
 * mod-dungeon-bosses, Dire Maul: the `.dbtest diremaul <key> <subcommand>` GM command shell (handoff section 3.2), the
 * shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 429 under "dbtest diremaul" (nested under
 * the shared `.dbtest` root). The shell owns `.dbtest diremaul` itself plus `list` and `state` (the 18 slot states,
 * then the words, the section, the favors, the hard modes, the pods and the chests); WP-S0 adds `section`, `hardmode`,
 * `east pods`, `west gate|limiter`, `north favors|yield`, `chests`, `go`, `where` and `boss`
 * (DireMaulTestCommand.cpp). Each boss WP registers its own table from its AddSC_ function under its key:
 *
 *     zevrim (D1)  hydrospawn (D2)  lethtendris (D3)  alzzin (D4)  grove (D4H)  tendris (D5)  illyanna (D6)
 *     kalendris (D7)  prince (D8)  immolthar (D9)  chains (D9H)  moldar (D10)  kreeg (D11)  fengus (D12)
 *     slipkik (D13)  kromcrush (D14)  gordok (D15)  court (D15H)
 *
 * A hard mode registers its own key (RegisterBoss refuses a duplicate of its boss's). The README's "Dire Maul
 * `.dbtest diremaul` subcommands" table lists every key's subcommands.
 *
 * A WP adds its subcommands like the Uldaman ones (UldamanTestCommand.h shows the pattern):
 *
 *     void AddSC_boss_zevrim_thornhoof_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_zevrim_thornhoof_rework, DireMaulRework::kInstanceScriptName);
 *         DireMaulTest::RegisterBoss("zevrim", ZevrimTestCommands());
 *     }
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DireMaulRework.h"
#include "DungeonTestCommand.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace DireMaulTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(DireMaulRework::kTestCommand, key, subcommands);
    }

    // The selected creature when its entry is `entry`, else the nearest one alive within 200 yd of the GM.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, DireMaulRework::kTestCommand, entry);
    }

    // Sends an error and returns false when the GM is not on map 429.
    inline bool RequireDireMaul(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, DireMaulRework::kTestCommand);
    }

    // Prints the unit's entry, health, boss state (bossStateId) and combat state: a ready-made `info` body.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, DireMaulRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script; sends an error and returns nullptr when there is none or the GM is not in Dire Maul.
    InstanceScript* GmInstance(ChatHandler* handler);

    // The instance's lines of `.dbtest diremaul state` after the slot states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
