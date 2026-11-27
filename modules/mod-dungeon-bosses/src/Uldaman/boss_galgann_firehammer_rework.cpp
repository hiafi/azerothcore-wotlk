/*
 * mod-dungeon-bosses, Uldaman D6: Galgann Firehammer (7291), SP 1618-1872, Build spec 1804; handoff section 3.5 D6
 * row. WP-S0's placeholder: melee, the arena leash, NoAssist every tick, the pull line and `.dbtest uldaman galgann
 * info`. Off until bound (kBound): its own DT file binds it and its own rev drops its SmartAI (section 2 and 3
 * stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D6): the Blasting Charges 301235 and fuse heads 301236 (CrawlPickups), the cave-ins, firebombs, Choking
 * Smoke; his DT file binds him, his rev drops SmartAI rows 1-4 (line 0 kept). Pure half: GalgannLogic.h (namespace
 * UldamanGalgann); host test tests/uldaman_galgann_test.cpp; spells only inside UldamanRework::kSpellsGalgann.
 */
#include "ArenaGuard.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GalgannLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "galgann";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D6): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_galgann_firehammer_rework : public BossAI
{
    explicit boss_galgann_firehammer_rework(Creature* creature)
        : BossAI(creature, BOSS_GALGANN), _arena(GalgannArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        _arena.Reset();
        BossAI::JustDied(killer);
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
        return UldamanTest::ShowBossInfo(handler, NPC_GALGANN, BOSS_GALGANN);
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

void AddSC_boss_galgann_firehammer_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_galgann_firehammer_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("galgann", TestCommands());
}
