/*
 * mod-dungeon-bosses, Razorfen Downs D2: Tuten'kash (7355), the stub WP-S0 pre-wired (handoff section 3.2): the script
 * name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest rfd tutenkash info`. D2 fills it
 * from the build spec and its digest (handoff section 3.5); the pure half is TutenkashLogic.h.
 *
 *   slot      SLOT_TUTENKASH (0); ScriptName boss_tutenkash_rework (bound by source/npcs/razorfen_downs/tutenkash.py)
 *   numbers   RazorfenDownsRework::Health::kTutenkash (section 3.6; HealthModifier::kTutenkash)
 *   spells    kSpellsTutenkash 221700-221759; creatures 301976-301978 (strand anchor, stalkers)
 *   notes     a summon: the gong's one ring (section 7 #15 A) brings him to kWebFightSpot with the web Fiends and
 *             Reavers; the instance tracks him by guid (kGuidTutenkash) and sets the gong phase 3 at his slot's DONE
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "TutenkashLogic.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Tutenkash::kKey;

struct boss_tutenkash_rework : public BossAI
{
    explicit boss_tutenkash_rework(Creature* creature)
        : BossAI(creature, SLOT_TUTENKASH), _arena(ArenaFor(SLOT_TUTENKASH), LeashOptions(kKey))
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
        options.bossStateId = SLOT_TUTENKASH;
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
// `.dbtest rfd tutenkash <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, Tutenkash::kEntry, SLOT_TUTENKASH);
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

void AddSC_boss_tutenkash_rework()
{
    RegisterDungeonReworkCreatureAI(boss_tutenkash_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
