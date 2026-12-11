/*
 * mod-dungeon-bosses, Razorfen Kraul D5: Earthcaller Halmgar (4842), the 30% rare (the instance's saved roll;
 * HoldAbsentRoll below). WP-S0's stub (handoff section 3.2 item 7): the AI shell D5 starts from, bound by
 * apps/dbc-tools source/npcs/razorfen_kraul/earthcaller_halmgar.py and the S0 rev (rev_skeleton_razorfen_kraul.sql: the
 * ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it fights as a plain melee boss: the slot, the
 * arena leash (RazorfenKraulRework.h HalmgarArena), the pull line, NoAssist every tick. D5 fills: his own Stone Rumbler
 * 301889 and Earthbind Totem 301890 (s7 #12 A), the slam and its walk-out, the summons in a SummonSet (W15); its texts
 * (_common.py helpers), descriptors, `.dbtest kraul halmgar` subcommands and DC contract. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:721-780); pure rules HalmgarLogic.h. Mirrored stock code (AGENTS.md credit
 * rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "HalmgarLogic.h"
#include "InstanceScript.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "halmgar";
}

struct boss_earthcaller_halmgar_rework : public BossAI
{
    explicit boss_earthcaller_halmgar_rework(Creature* creature)
        : BossAI(creature, BOSS_HALMGAR), _arena(HalmgarArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();           // after _Reset: its KillAllEvents cancels a despawn queued before it
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_HALMGAR;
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

    // The saved roll is the instance's (s7 #17 A): an absent one keeps him away until his slot is DONE. The instance
    // despawns him at his create (a queued despawn _Reset cancels on his first update) and its watch backs this up;
    // this queues it again from Reset(), which also runs when he respawns (CreatureAI::JustRespawned calls Reset).
    void HoldAbsentRoll()
    {
        if (!instance || !me->IsInWorld())
            return;
        uint32 const roll = instance->GetData(RollDataOf(BOSS_HALMGAR));
        if (!RareDespawnNow(roll, SlotState(instance, BOSS_HALMGAR), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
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

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul halmgar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_HALMGAR, BOSS_HALMGAR);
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

void AddSC_boss_earthcaller_halmgar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_earthcaller_halmgar_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("halmgar", TestCommands());
}
