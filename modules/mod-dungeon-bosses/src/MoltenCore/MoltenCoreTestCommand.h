/*
 * mod-dungeon-bosses, Molten Core: the `.dbtest mc <key> <subcommand>` GM command shell (WP-S0; HANDOFF section 3.2
 * item 8), the shared kit's generic shell (Kit/DungeonTestCommand.h) registered for map 409 under "dbtest mc". The
 * shell owns `.dbtest mc` itself plus `list` and `state` (the ten slots, then the runes, the brands, the latch and the
 * raid frame's knobs); WP-S0 adds (MoltenCoreTestCommand.cpp):
 *
 *   .dbtest mc <boss> [heroic] [brands=<mask>] [pull] [health N]
 *        any order. heroic: refuse unless the raid is heroic (a command cannot change a map's difficulty). brands=:
 *        these brands are held (0 to 127, decimal or 0x hex; bit 0 Kress, 1 Mohn, 2 Blaz, 3 Mazj, 4 Zeth, 5 Koro,
 *        6 Theri; heroic only) until the next boss fight ends or `brands clear`. health: the raid frame's test health
 *        percent for the next pull. pull: pull him now. With no word: his `info`.
 *   .dbtest mc ragnaros hardmode          all seven brands held for his next pull, so it is the hard mode (heroic)
 *   .dbtest mc trash <pull> [brands=<mask>] [health N]   the trash frame's handler (RegisterTrashPull)
 *   .dbtest mc brands [<mask>|clear]      show the brands, or hold a mask as above
 *   .dbtest mc rune <name|boss> <douse|burn>   douse a rune (the click's rules), or light a dead boss's again
 *   .dbtest mc slot <0-9> <0-4>           set a slot's state, past the DONE guard (3 DONE runs the kill's rune work)
 *   .dbtest mc embers <boss>              grant his embers now, as at his kill (refused once he is DONE)
 *   .dbtest mc chest <mask>               a brand chest for that latch at the selected creature
 *   .dbtest mc health <pct>, count <n>    the raid frame's knobs for the next pull
 *   .dbtest mc go <place>                 teleport: entrance, a boss's gather point, after-<boss>, pool
 *   .dbtest mc lockout                    read only: the instance id, difficulty, reset and each player's bind
 *
 * A boss WP registers its own table under its key from its AddSC_ function. The stubs do it already with BossRun and
 * `info`; add lines, keep the "" one (it is `[heroic] [brands=] [pull] [health N]`):
 *
 *     ChatCommandTable const& TestCommands()
 *     {
 *         static ChatCommandTable const commands =
 *         {
 *             { "", McTest::BossRun<SLOT_GARR>, SEC_GAMEMASTER, Console::No },
 *             { "info", McTest::BossInfo<SLOT_GARR>, SEC_GAMEMASTER, Console::No },
 *             { "call", HandleCall, SEC_GAMEMASTER, Console::No },
 *         };
 *         return commands;
 *     }
 *     ... McTest::RegisterBoss(kBossKeys[SLOT_GARR], TestCommands());
 *
 * No subcommand may start with heroic, brands, pull or health: the engine matches prefixes, and would take that word.
 * A mechanic with a key of its own (`.dbtest mc trap`) registers the same way under "trap" (a literal, once per raid).
 * Handlers are plain functions (ChatCommandBuilder takes a function reference), with typed arguments after the
 * ChatHandler*.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TEST_COMMAND_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TEST_COMMAND_H

#include "ChatCommand.h"
#include "Define.h"
#include "DungeonTestCommand.h"
#include "MoltenCoreRework.h"

class ChatHandler;
class Creature;
class InstanceScript;

namespace McTest
{
    // `key` must be a string literal (the command map keeps the pointer); `subcommands` must live for the process (a
    // function-local static). Call from the WP's AddSC_ function.
    inline void RegisterBoss(char const* key, Acore::ChatCommands::ChatCommandTable const& subcommands)
    {
        DungeonTest::RegisterBoss(MoltenCoreRework::kTestCommand, key, subcommands);
    }

    // The creature a subcommand acts on: the selected one when its entry is `entry`, else the nearest alive within
    // 200 yd of the GM. An error and nullptr when there is none or the GM is not in Molten Core.
    inline Creature* FindBoss(ChatHandler* handler, uint32 entry)
    {
        return DungeonTest::FindBoss(handler, MoltenCoreRework::kTestCommand, entry);
    }

    inline bool RequireMoltenCore(ChatHandler* handler)
    {
        return DungeonTest::RequireMap(handler, MoltenCoreRework::kTestCommand);
    }

    // bossStateId: the slot, or kBossCount for a unit with none.
    inline bool ShowBossInfo(ChatHandler* handler, uint32 entry, uint32 bossStateId)
    {
        return DungeonTest::ShowBossInfo(handler, MoltenCoreRework::kTestCommand, entry, bossStateId);
    }

    // The GM's instance script on map 409 (an error message and nullptr elsewhere).
    InstanceScript* GmInstance(ChatHandler* handler);

    // A slot's boss on the GM's map, alive or dead; nullptr when it is not in the map.
    Creature* SlotCreature(ChatHandler* handler, uint32 slot);

    // The `state` lines after the boss states.
    void PrintRunState(ChatHandler* handler, InstanceScript const* instance);

    // The body of `.dbtest mc <boss> [heroic] [brands=<mask>] [pull] [health N]`.
    bool RunBoss(ChatHandler* handler, uint32 slot, Acore::ChatCommands::Tail options);

    // The options without a boss (`trash`): heroic, brands= and health checked and armed. False after an error.
    bool ApplyRunOptions(ChatHandler* handler, MoltenCoreRework::RunOptions const& options);

    template <uint32 Slot>
    bool BossRun(ChatHandler* handler, Acore::ChatCommands::Tail options)
    {
        return RunBoss(handler, Slot, options);
    }

    template <uint32 Slot>
    bool BossInfo(ChatHandler* handler)
    {
        return ShowBossInfo(handler, MoltenCoreRework::kBossEntries[Slot], Slot);
    }

    // `.dbtest mc ragnaros hardmode` (his stub lists it).
    bool ArmHardMode(ChatHandler* handler);

    // `.dbtest mc trash <pull>`: the trash frame (KT-MC's Trash.cpp) hands its pull here once, from its AddSC_
    // function. `pull` is 1 to 33 (HANDOFF section 3.13); the options are applied before the call. Without a handler
    // the command says so.
    using TrashPull = bool (*)(ChatHandler* handler, uint32 pull);
    void RegisterTrashPull(TrashPull handler);
}

#endif
