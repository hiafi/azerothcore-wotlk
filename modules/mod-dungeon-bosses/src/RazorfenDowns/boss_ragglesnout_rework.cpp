/*
 * mod-dungeon-bosses, Razorfen Downs D5: Ragglesnout (7354, the rare), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the arena guard, NoAssist, the absent roll's hold, the pull and death lines and `.dbtest rfd
 * ragglesnout info`. D5 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * RagglesnoutLogic.h.
 *
 *   slot      none (a rare: no DungeonEncounter row); ScriptName boss_ragglesnout_rework (bound by
 *             source/npcs/razorfen_downs/ragglesnout.py; the stock SmartAI rows, the despawn row among them, are
 *             dropped by the S0 rev)
 *   numbers   RazorfenDownsRework::Health::kRagglesnout (section 3.6; HealthModifier::kRagglesnout)
 *   spells    kSpellsRagglesnout 221880-221899; creature 301988 (the burst stalker)
 *   notes     the roll is the instance's (DATA_RAGGLESNOUT_ROLL, 30% present, rolled once and saved, section 7 #17 A):
 *             the instance despawns him at create when absent and its watch backs that up; his Reset holds it too.
 *             His death sets DATA_RAGGLESNOUT_KILLED (the instance's OnUnitDeath). His pack (7 units) is hidden by the
 *             S0 rev (section 7 #23 A); the room is RagglesnoutArena() (the nook and the cave to the leash spot)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "RagglesnoutLogic.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Ragglesnout::kKey;

struct boss_ragglesnout_rework : public ScriptedAI
{
    explicit boss_ragglesnout_rework(Creature* creature)
        : ScriptedAI(creature), _arena(RagglesnoutArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();
    }

    // The saved roll is the instance's: an absent one keeps him away. The instance despawns him at his create and its
    // watch backs this up; this queues it again from Reset(), which also runs when he respawns.
    void HoldAbsentRoll()
    {
        InstanceScript* instance = RfdInstance(me);
        if (!instance || !me->IsInWorld())
            return;
        if (!RareDespawnNow(instance->GetData(DATA_RAGGLESNOUT_ROLL), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        // No boss state: the registry encounter ends on his death, evade or despawn.
        Mechanic::BeginEncounter(me, BossMechanics::EncounterOptions{});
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        Cleanup();
        ScriptedAI::JustDied(killer);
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
// `.dbtest rfd ragglesnout <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        // No slot: the state line reads TO_BE_DECIDED; `.dbtest rfd state` prints the roll and the kill flag.
        return RazorfenDownsTest::ShowBossInfo(handler, Ragglesnout::kEntry, kBossCount);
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

void AddSC_boss_ragglesnout_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ragglesnout_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
