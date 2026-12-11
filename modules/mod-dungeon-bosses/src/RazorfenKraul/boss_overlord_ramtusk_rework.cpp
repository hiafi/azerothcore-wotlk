/*
 * mod-dungeon-bosses, Razorfen Kraul D4: Overlord Ramtusk (4420), the War Banner; the Spearhides 4438 are his
 * (npc_rfk_spearhide_rework, bound in place). WP-S0's stub (handoff section 3.2 item 7): the AI shell D4 starts from,
 * bound by apps/dbc-tools source/npcs/razorfen_kraul/overlord_ramtusk.py and the S0 rev
 * (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it fights
 * as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h RamtuskArena), the pull line, NoAssist every
 * tick. D4 fills: the War Banner 301885, the Reclaim charge (RazorfenKraulKit::LaneCharge), the Spearhides' Spear Throw
 * (their AI below), the heroic Totemic 301886 and Berserker 301887, the summons in a SummonSet (W15); its texts
 * (_common.py helpers), descriptors, `.dbtest kraul ramtusk` subcommands and DC contract. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:550-719); pure rules RamtuskLogic.h. Mirrored stock code (AGENTS.md credit
 * rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "RamtuskLogic.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "ramtusk";
}

struct boss_overlord_ramtusk_rework : public BossAI
{
    explicit boss_overlord_ramtusk_rework(Creature* creature)
        : BossAI(creature, BOSS_RAMTUSK), _arena(RamtuskArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_RAMTUSK;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        _arena.Reset();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "death", Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        BossAI::JustDied(killer);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::ArenaGuard _arena;
};

// D4's Razorfen Spearhides (4438, spawns 87387 and 87388; bound in place by the S0 rev, their stock Thorns Aura,
// Whirling Barrage and flee dropped): plain melee adds until D4 fills them (Spear Throw in turn).
struct npc_rfk_spearhide_rework : public ScriptedAI
{
    explicit npc_rfk_spearhide_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul ramtusk <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_RAMTUSK, BOSS_RAMTUSK);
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

void AddSC_boss_overlord_ramtusk_rework()
{
    RegisterDungeonReworkCreatureAI(boss_overlord_ramtusk_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_spearhide_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("ramtusk", TestCommands());
}
