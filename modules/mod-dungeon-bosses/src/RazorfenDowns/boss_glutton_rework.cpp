/*
 * mod-dungeon-bosses, Razorfen Downs D4: Glutton (8567), the stub WP-S0 pre-wired (handoff section 3.2): the script
 * name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest rfd glutton info`. D4 fills it from
 * the build spec and its digest (handoff section 3.5); the pure half is GluttonLogic.h.
 *
 *   slot      SLOT_GLUTTON (2); ScriptName boss_glutton_rework (bound by source/npcs/razorfen_downs/glutton.py)
 *   numbers   RazorfenDownsRework::Health::kGlutton (section 3.6; HealthModifier::kGlutton)
 *   spells    kSpellsGlutton 221820-221879; creatures 301982-301987 (the five corpses, Bile stalker)
 *   notes     stands still at kGluttonSpawn (the S0 rev removed his stock path, section 7 #19); the hall patrols are
 *             hidden; the feast is RazorfenDownsKit::Feast (P6) on the corpses at kGluttonCorpses
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GluttonLogic.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Glutton::kKey;

struct boss_glutton_rework : public BossAI
{
    explicit boss_glutton_rework(Creature* creature)
        : BossAI(creature, SLOT_GLUTTON), _arena(ArenaFor(SLOT_GLUTTON), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_GLUTTON;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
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
// `.dbtest rfd glutton <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Glutton::kEntry, SLOT_GLUTTON);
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

void AddSC_boss_glutton_rework()
{
    RegisterDungeonReworkCreatureAI(boss_glutton_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
