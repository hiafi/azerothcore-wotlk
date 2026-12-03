/*
 * mod-dungeon-bosses, T1 world bosses: the `.wbtest` GM command (HANDOFF section 3.2 item 12; SEC_GAMEMASTER,
 * security level 2, as `.dbtest`). Its own root command: the world bosses live on two continents, and a `.dbtest`
 * shell holds one map.
 * WP-WS0's subcommands (WorldBossesTestCommand.cpp):
 *
 *   .wbtest spawn <azuregos|kazzak> [here|spot|patrol]   summon the real entry (rework AI, 600 s lootable corpse,
 *                                                         despawned after 15 min idle): at the GM (default), at the
 *                                                         open test spot (A2 / K2), or at the stock path's first node
 *                                                         walking the patrol
 *   .wbtest go <azuregos|kazzak|a2|k2> [spot|spawn|patrol] teleport to the test spot (default), the stock spawn row or
 *                                                         the path's first node (any map)
 *   .wbtest pull                                          ACTION_PULL on the boss: Azuregos's gossip path without the
 *                                                         gossip, an attack on the nearest player for Kazzak
 *   .wbtest count <n>                                     a test floor on the held count (0 removes it)
 *   .wbtest health <pct>                                  the test health scale, 1..100 (100 removes it)
 *   .wbtest clock <s>                                     the boss's fight clock (Kazzak's Doom Clock) to <s> left
 *   .wbtest state                                         the live fights, then the boss's frame and its own lines
 *   .wbtest ground [radius]                               the ground rule around the boss: 8 bearings from 0 at
 *                                                         `radius` (25), each verdict, and a 3-8 yd ring pick
 *   .wbtest despawn                                       end the fight (reason gm) and unsummon a summoned boss
 *   .wbtest force [off]                                   open (close) a 10 min window in which pull, count, health,
 *                                                         clock and mech may act on the real spawn row (logged)
 *   .wbtest mech <boss> <mechanic>                        one mechanic now: each boss WP's own table
 *
 * "The boss" is the selected creature when it is a world boss, else the nearest living one within 200 yd of the GM
 * (state and despawn: living or dead). Pull, count, health, clock and mech (everything through FindBossAI) refuse a
 * real spawn row outside its `.wbtest force` window.
 * A boss WP registers its mechanic table from its AddSC_ function:
 *
 *     using namespace Acore::ChatCommands;
 *     namespace
 *     {
 *         bool HandleVacuum(ChatHandler* handler)
 *         {
 *             Creature* boss = WorldBossTest::FindBoss(handler, WorldBossesRework::NPC_AZUREGOS);
 *             if (!boss)
 *                 return false;
 *             // fire the Arcane Vacuum now ...
 *             return true;
 *         }
 *
 *         ChatCommandTable const& AzuregosMechCommands()
 *         {
 *             static ChatCommandTable const commands =
 *             {
 *                 { "vacuum", HandleVacuum, SEC_GAMEMASTER, Console::No },
 *             };
 *             return commands;
 *         }
 *     }
 *
 *     void AddSC_boss_azuregos_rework()
 *     {
 *         RegisterCreatureAI(boss_azuregos_rework);
 *         WorldBossTest::RegisterMechanics(WorldBossesRework::kAzuregos.key, AzuregosMechCommands());
 *     }
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSSES_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSSES_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"

class ChatHandler;
class Creature;

namespace WorldBossKit
{
    class OpenWorldBossAI;
}

namespace WorldBossTest
{
    // `.wbtest mech <bossKey> <subcommand>`. `bossKey` must outlive the process (the contract's WorldBossInfo::key);
    // `subcommands` must live for the process (a function-local static). A second registration of a key is ignored
    // with an error log. Call from the boss's AddSC_ function (the command table is built after every AddSC_).
    void RegisterMechanics(char const* bossKey, Acore::ChatCommands::ChatCommandTable const& subcommands);

    // The world boss a subcommand acts on: the selected creature when it is a world boss (of `entry`, 0: either),
    // else the nearest one within 200 yd of the GM (alive only with `alive`). Sends an error and returns nullptr when
    // there is none.
    Creature* FindBoss(ChatHandler* handler, uint32 entry = 0, bool alive = true);
    // FindBoss's AI (nullptr with the same error). Refuses a real spawn row outside its `.wbtest force` window (an
    // error, nullptr): every acting subcommand, the boss files' mech tables included, goes through here.
    WorldBossKit::OpenWorldBossAI* FindBossAI(ChatHandler* handler, uint32 entry = 0, bool alive = true);
}

#endif
