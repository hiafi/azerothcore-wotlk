/*
 * mod-dungeon-bosses, Razorfen Downs D1: The Idol (slot 4, encounter 1179), the stub WP-S0 pre-wired (handoff section
 * 3.2): the controller on Belnistrasz 8516 (npc_belnistrasz_rework) and Plaguemaw the Rotting 7356
 * (boss_plaguemaw_rework, the event's last unit): the script names, the arena guard, NoAssist, the pull and death
 * lines, the slot's DONE at Plaguemaw's death and `.dbtest rfd idol info`. D1 fills it from the build spec and its
 * digest (handoff section 3.5); the pure half is IdolLogic.h.
 *
 *   slot      SLOT_IDOL (4), the controller's: IN_PROGRESS at "Begin the ritual" (his gossip 5300066, D1's option),
 *             DONE at Plaguemaw's death, NOT_STARTED by its own wipe end (FF flag 15, rule 112). The instance writes
 *             the fires DONE and summons the brazier (quest 3525's ender) at DONE; quest 3525's credit is D1's.
 *   ScriptNames npc_belnistrasz_rework (Belnistrasz, moved by the S0 rev to kChannelPoint with npcflag 3 and gossip
 *             5300066) and boss_plaguemaw_rework (7356, a summon), both bound by source/npcs/razorfen_downs/the_idol.py
 *   numbers   RazorfenDownsRework::Health::kPlaguemaw (section 3.6; HealthModifier::kPlaguemaw)
 *   spells    kSpellsIdol 221600-221699; creatures 301970-301975 (Patron, Flamecaller, Captain, Chef, the oven and
 *             mouth triggers)
 *   notes     waves from the four exits kIdolExits; the stock escort, Fireball and Frost Nova go (S:113-121); the
 *             stock npc_belnistrasz script stays in the core, unbound (a boot "not assigned" line)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "IdolLogic.h"
#include "InstanceScript.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Idol::kKey;

// ---------------------------------------------------------------------------------------------------------------------
// The controller (Belnistrasz)
// ---------------------------------------------------------------------------------------------------------------------

struct npc_belnistrasz_rework : public ScriptedAI
{
    explicit npc_belnistrasz_rework(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override { }

    // D1: his gossip's "Begin the ritual" (refused while a hostile stock unit lives in the room, section 7 #21 A)
    // writes slot 4 IN_PROGRESS and starts the waves; its own wipe end writes NOT_STARTED (rule 112).
    void DoAction(int32 action) override
    {
        if (action != Idol::kActionPlaguemawDied)
            return;
        InstanceScript* instance = RfdInstance(me);
        if (!instance)
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "end", "plaguemaw dead: slot 4 DONE");
        instance->SetBossState(SLOT_IDOL, DONE);
    }

    void UpdateAI(uint32 /*diff*/) override { }
};

// ---------------------------------------------------------------------------------------------------------------------
// Plaguemaw the Rotting (the event's last unit)
// ---------------------------------------------------------------------------------------------------------------------

struct boss_plaguemaw_rework : public ScriptedAI
{
    explicit boss_plaguemaw_rework(Creature* creature)
        : ScriptedAI(creature), _arena(ArenaFor(SLOT_IDOL), LeashOptions("plaguemaw"))
    {
    }

    void Reset() override
    {
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        Cleanup();
        _fightMs = 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_IDOL;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        ScriptedAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "plaguemaw-death", uint32(_fightMs), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        Cleanup();
        // The controller ends the event (FF F15): it owns slot 4.
        if (InstanceScript* instance = RfdInstance(me))
            if (Creature* controller = instance->GetCreature(kGuidBelnistrasz))
                if (controller->IsAIEnabled)
                    controller->AI()->DoAction(Idol::kActionPlaguemawDied);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    void Cleanup()
    {
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd idol <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Idol::kPlaguemawEntry, SLOT_IDOL);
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

void AddSC_boss_the_idol_rework()
{
    RegisterDungeonReworkCreatureAI(npc_belnistrasz_rework, RazorfenDownsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_plaguemaw_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
