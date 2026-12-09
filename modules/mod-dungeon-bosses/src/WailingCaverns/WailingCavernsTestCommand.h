/*
 * mod-dungeon-bosses, Wailing Caverns: the `.dbtest wailing <key> <subcommand>` GM command shell (handoff section 3.2
 * item 10), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 43 under "dbtest wailing"
 * (nested under the shared `.dbtest` root; the 15th shell). The shell owns `.dbtest wailing` itself plus `list` and
 * `state` (the 10 slot states, then the awakening, the Fragments, the hard mode, the rare and the dream look); WP-S0
 * adds `section`, `dream look`, `fragments`, `awaken`, `hardmode`, `ledge`, `spawn`, `go`, `where`, `boss` and `reset`
 * (WailingCavernsTestCommand.cpp). Each boss WP registers its own table from its AddSC_ function under its key
 * (WailingCavernsRework.h kBossKeys):
 *
 *     anacondra (D1)  cobrahn (D3)  kresh (D2)  pythas (D4)  skum (D5)  serpentis (D7)  verdan (D8)  mutanus (D9)
 *     dragon (D6)  wakeall (D9H)
 *
 *     void AddSC_boss_lady_anacondra_rework()
 *     {
 *         RegisterDungeonReworkCreatureAI(boss_lady_anacondra_rework, WailingCavernsRework::kInstanceScriptName);
 *         WailingCavernsTest::RegisterBoss("anacondra", AnacondraTestCommands());
 *     }
 *
 * `.dbtest wailing dream enter|wake` belong to KT-WC's dream helper: KT-WC names the calls in its report and the
 * orchestrator adds them to S0's `dream` table (a shared-file request).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "WailingCavernsRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace WailingCavernsTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(WailingCavernsRework::kTestCommand, key, subcommands);
    }

    // The selected creature when its entry is `entry`, else the nearest one alive within 200 yd of the GM.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, WailingCavernsRework::kTestCommand, entry);
    }

    // Sends an error and returns false when the GM is not on map 43.
    inline bool RequireWailingCaverns(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, WailingCavernsRework::kTestCommand);
    }

    // Prints the unit's entry, health, boss state (bossStateId) and combat state: a ready-made `info` body.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, WailingCavernsRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script; sends an error and returns nullptr when there is none or the GM is not in the caverns.
    InstanceScript* GmInstance(ChatHandler* handler);

    // The instance's lines of `.dbtest wailing state` after the slot states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);
}

#endif
