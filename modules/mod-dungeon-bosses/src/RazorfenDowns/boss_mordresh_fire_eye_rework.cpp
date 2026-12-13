/*
 * mod-dungeon-bosses, Razorfen Downs D3: Mordresh Fire Eye (7357), the stub WP-S0 pre-wired (handoff section 3.2): the
 * script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest rfd mordresh info`. D3 fills
 * it from the build spec and its digest (handoff section 3.5); the pure half is MordreshLogic.h.
 *
 *   slot      SLOT_MORDRESH (1); ScriptName boss_mordresh_fire_eye_rework (bound by
 *             source/npcs/razorfen_downs/mordresh_fire_eye.py)
 *   numbers   RazorfenDownsRework::Health::kMordresh (section 3.6; HealthModifier::kMordresh)
 *   spells    kSpellsMordresh 221760-221819; creatures 301979-301981 (Faithful, Flaming, cluster stalker)
 *   notes     on his mound (spawn 87187, kMordreshSpawn); the fight spot is kMordreshFoot; the 22 stock skeletons
 *             around the mound are hidden by the S0 rev (section 7 #18); Malcin stands at kMalcinSpot (Q's)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "MordreshLogic.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Mordresh::kKey;

struct boss_mordresh_fire_eye_rework : public BossAI
{
    explicit boss_mordresh_fire_eye_rework(Creature* creature)
        : BossAI(creature, SLOT_MORDRESH), _arena(ArenaFor(SLOT_MORDRESH), LeashOptions(kKey))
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
        options.bossStateId = SLOT_MORDRESH;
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
// `.dbtest rfd mordresh <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Mordresh::kEntry, SLOT_MORDRESH);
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

void AddSC_boss_mordresh_fire_eye_rework()
{
    RegisterDungeonReworkCreatureAI(boss_mordresh_fire_eye_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
