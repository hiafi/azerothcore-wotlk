/*
 * mod-dungeon-bosses, Maraudon D1: Noxxion (13282), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines and
 * `.dbtest mara noxxion info`. D1 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is NoxxionLogic.h.
 *
 *   slot      SLOT_NOXXION (0); ScriptName boss_noxxion_rework (bound by
 *             source/npcs/maraudon/noxxion.py)
 *   numbers   MaraudonRework::Health::kNoxxion (section 3.6; HealthModifier::kNoxxion)
 *   spells    kSpellsNoxxion 222300-222369; creatures 302030-302037
 *   notes     in his pond (spawn 54445, kNoxxionSpawn; a 0.6 yd wade); the Corruption Spewer 178570 (kSpewerSpot) is
 *             the instance's (opened at his DONE); the S0 rev drops his stock SmartAI rows 2 to 11 (the split, the
 *             Spewer write, the instance write); his room is capped 50 yd (NoxxionArena)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "NoxxionLogic.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Noxxion::kKey;

struct boss_noxxion_rework : public BossAI
{
    explicit boss_noxxion_rework(Creature* creature)
        : BossAI(creature, SLOT_NOXXION), _arena(ArenaFor(SLOT_NOXXION), LeashOptions(kKey))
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
        options.bossStateId = SLOT_NOXXION;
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
// `.dbtest mara noxxion <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Noxxion::kEntry, SLOT_NOXXION);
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

void AddSC_boss_noxxion_rework()
{
    RegisterDungeonReworkCreatureAI(boss_noxxion_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
