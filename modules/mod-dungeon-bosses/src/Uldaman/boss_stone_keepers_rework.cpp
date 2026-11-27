/*
 * mod-dungeon-bosses, Uldaman D8: the Stone Keepers (4857 x4) and the trial controller (301250), SP 2142-2372,
 * Build spec 2309; handoff section 3.5 D8 row. WP-S0's placeholder: melee, the arena leash, NoAssist every tick,
 * the pull line and `.dbtest uldaman keepers info`. Off until bound (kBound): its own DT file binds it and its own
 * rev drops its SmartAI (section 2 and 3 stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D8): the trial: the woken Keeper answers the stock altar's SetData(1, 1) and sends Set(DATA_TRIAL_STATE,
 * TRIAL_RUNNING) (the instance summons the controller 301250 at the altar), the controller owns the registry and
 * the descriptor (rule 31), powers by spawn (kKeeperSpawns), the heir rule, the credit spell 215030 (declared in
 * D8's DT file) and Set(DATA_TRIAL_STATE, TRIAL_DONE) at the fourth death (the instance: slot 8, the credit, the
 * door, the chest 301400 / 301401 whose templates are D8's), RB-26; the DT binding and the rev dropping the four
 * per-guid SmartAI blocks (36 rows) are D8's. Pure half: StoneKeepersLogic.h (namespace UldamanKeepers); host test
 * tests/uldaman_keepers_test.cpp; spells only inside UldamanRework::kSpellsStoneKeepers.
 */
#include "ArenaGuard.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "StoneKeepersLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "keepers";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D8): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_stone_keeper_rework : public ScriptedAI
{
    explicit boss_stone_keeper_rework(Creature* creature)
        : ScriptedAI(creature), _arena(KeepersHallArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _arena.Reset();
    }

    void JustEngagedWith(Unit* /*who*/) override
    {
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        ScriptedAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _arena.Reset();
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::ArenaGuard _arena;
};

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_STONE_KEEPER, BOSS_STONE_KEEPERS);
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_stone_keepers_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_stone_keeper_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("keepers", TestCommands());
}
