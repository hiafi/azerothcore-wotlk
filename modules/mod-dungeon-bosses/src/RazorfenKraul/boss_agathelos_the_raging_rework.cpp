/*
 * mod-dungeon-bosses, Razorfen Kraul D6: Agathelos the Raging (4422), behind the ward door; the stub already walks him
 * (the door SmartAI's SetData(1, 0), s7 #14 A, #24 A). WP-S0's stub (handoff section 3.2 item 7): the AI shell D6
 * starts from, bound by apps/dbc-tools source/npcs/razorfen_kraul/agathelos_the_raging.py and the S0 rev
 * (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it fights
 * as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h AgathelosArena), the pull line, NoAssist
 * every tick. D6 fills: the Gore lunge (RazorfenKraulKit::LaneCharge), Tusk Sweep, Left for Dead, Hoofbeats, his fight
 * at the stop; keep the walk (or replace it) and its two reports; its texts (_common.py helpers), descriptors, `.dbtest
 * kraul agathelos` subcommands and DC contract. Build spec docs/dungeons/razorfen-kraul-rework.md (S:782-917); pure
 * rules AgathelosLogic.h. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "AgathelosLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <cmath>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "agathelos";
}

struct boss_agathelos_the_raging_rework : public BossAI
{
    explicit boss_agathelos_the_raging_rework(Creature* creature)
        : BossAI(creature, BOSS_AGATHELOS), _arena(AgathelosArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
        _walker.Stop(me);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_AGATHELOS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        _walker.Stop(me);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        _arena.Reset();
        _walker.Stop(me);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "death", Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        BossAI::JustDied(killer);
    }

    // The door's SmartAI (kept, s7 #14 A) sends SetData(1, 0) once the Ward Keepers are dead (`.dbtest kraul door
    // open` too): he walks from his pen to his stop (s7 #24 A) and the instance saves the state (Walking, then
    // AtStop); a reload past Penned is the instance's (it places him at the stop).
    void SetData(uint32 id, uint32 /*value*/) override
    {
        if (id != kAgathelosWalkDataId || !me->IsAlive() || me->IsInCombat() || !instance
            || instance->GetData(DATA_AGATHELOS_WALK) != WALK_PENNED)
            return;
        Position stop(kAgathelosStop.x, kAgathelosStop.y, kAgathelosStop.z, kAgathelosStop.o);
        float const floor = me->GetMapHeight(stop.GetPositionX(), stop.GetPositionY(), stop.GetPositionZ() + 2.f);
        if (floor > INVALID_HEIGHT && std::fabs(floor - stop.GetPositionZ()) < 3.f)
            stop.m_positionZ = floor;
        RazorfenKraulKit::WalkSpec spec;
        spec.reach = 1.5f;
        spec.stuckMs = 0;           // the path is 94 yd through the door: no stuck call
        spec.combatMovementOff = false;
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            walker->SetHomePosition(walker->GetPosition());
            walker->SetFacingTo(kAgathelosStop.o);
            if (InstanceScript* script = walker->GetInstanceScript())
                script->SetData(DATA_AGATHELOS_WALK, WALK_AT_STOP);
        };
        if (!_walker.StartAt(me, stop, spec))
            return;
        instance->SetData(DATA_AGATHELOS_WALK, WALK_WALKING);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "walk", "start");
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        _walker.Update(me, diff);     // the walk to his stop (out of combat)
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::ArenaGuard _arena;
    RazorfenKraulKit::Walker _walker;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul agathelos <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_AGATHELOS, BOSS_AGATHELOS);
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

void AddSC_boss_agathelos_the_raging_rework()
{
    RegisterDungeonReworkCreatureAI(boss_agathelos_the_raging_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("agathelos", TestCommands());
}
