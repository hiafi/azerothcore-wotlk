/*
 * mod-dungeon-bosses, Maraudon D8: Tinkerer Gizlock (13601), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines and
 * `.dbtest mara gizlock info`. D8 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is GizlockLogic.h.
 *
 *   slot      SLOT_GIZLOCK (5); ScriptName boss_tinkerer_gizlock_rework (bound by
 *             source/npcs/maraudon/tinkerer_gizlock.py)
 *   numbers   MaraudonRework::Health::kGizlock (section 3.6; HealthModifier::kGizlock)
 *   spells    kSpellsGizlock 222760-222829; creatures 302084-302091
 *   notes     spawn 56538 moved by the S0 rev to kGizlockSpot (ruling 6, section 7 #18 A); the four Subterranean
 *             Diemetradons there (56539-56542) are hidden by the S0 rev (spawnMask 0); the room is capped 30 yd
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GizlockLogic.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Gizlock::kKey;

struct boss_tinkerer_gizlock_rework : public BossAI
{
    explicit boss_tinkerer_gizlock_rework(Creature* creature)
        : BossAI(creature, SLOT_GIZLOCK), _arena(ArenaFor(SLOT_GIZLOCK), LeashOptions(kKey))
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
        options.bossStateId = SLOT_GIZLOCK;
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
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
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
// `.dbtest mara gizlock <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Gizlock::kEntry, SLOT_GIZLOCK);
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

void AddSC_boss_tinkerer_gizlock_rework()
{
    RegisterDungeonReworkCreatureAI(boss_tinkerer_gizlock_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
