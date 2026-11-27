/*
 * mod-dungeon-bosses, Uldaman D4: the Obsidian Sentinel (7023), SP 1066-1378, Build spec 1295; handoff section 3.5
 * D4 row. WP-S0's placeholder: melee, the arena leash, NoAssist every tick, the pull line and `.dbtest uldaman
 * sentinel info`. Off until bound (kBound): its own DT file binds it and its own rev drops its SmartAI (section 2
 * and 3 stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D4): the directives, Reforging Shard 301225, heroic mirrors; its own DT file binds it and its own rev
 * drops his SmartAI (7023, 3 rows; S0 left section 2 stock this half). Pure half: ObsidianSentinelLogic.h
 * (namespace UldamanSentinel); host test tests/uldaman_sentinel_test.cpp; spells only inside
 * UldamanRework::kSpellsSentinel.
 */
#include "ArenaGuard.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "ObsidianSentinelLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "sentinel";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D4): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_obsidian_sentinel_rework : public BossAI
{
    explicit boss_obsidian_sentinel_rework(Creature* creature)
        : BossAI(creature, BOSS_OBSIDIAN_SENTINEL), _arena(SentinelArena(), LeashOptions(kKey))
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
        return UldamanTest::ShowBossInfo(handler, NPC_OBSIDIAN_SENTINEL, BOSS_OBSIDIAN_SENTINEL);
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

void AddSC_boss_obsidian_sentinel_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_obsidian_sentinel_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("sentinel", TestCommands());
}
