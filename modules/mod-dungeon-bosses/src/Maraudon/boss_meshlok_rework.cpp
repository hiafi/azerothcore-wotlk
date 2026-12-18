/*
 * mod-dungeon-bosses, Maraudon D4: Meshlok the Harvester (12237), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the absent roll's hold, the arena guard, NoAssist, the pull and death lines and
 * `.dbtest mara meshlok info`. D4 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is MeshlokLogic.h.
 *
 *   slot      none (a rare: no DungeonEncounter row); ScriptName boss_meshlok_rework (bound by
 *             source/npcs/maraudon/meshlok.py)
 *   numbers   MaraudonRework::Health::kMeshlok (section 3.6; HealthModifier::kMeshlok)
 *   spells    kSpellsMeshlok 222510-222549; creatures 302054-302059
 *   notes     the rare (section 7 #13 A: no DungeonEncounter row, no slot); spawn 203506 moved by the S0 rev to
 *             ruling 5's point (kMeshlokSpot; path 2035060 dropped, the stock 85% despawn row deleted); the roll is the
 *             instance's (DATA_MESHLOK_ROLL, 15% present, rolled once and saved): the instance despawns him at create
 *             when absent and its watch backs that up; his Reset holds it too. His death sets DATA_MESHLOK_KILLED (the
 *             instance's OnUnitDeath). The room is MeshlokArena() (capped 50 yd). Immunity: S0 binds the stock -231;
 *             D4 writes row 1979 (kImmunityMeshlok) in its rev and switches meshlok.py's binding
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "MeshlokLogic.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Meshlok::kKey;

struct boss_meshlok_rework : public ScriptedAI
{
    explicit boss_meshlok_rework(Creature* creature)
        : ScriptedAI(creature), _arena(MeshlokArena(), LeashOptions(kKey))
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
        InstanceScript* instance = MaraInstance(me);
        if (!instance || !me->IsInWorld())
            return;
        if (!MeshlokDespawnNow(instance->GetData(DATA_MESHLOK_ROLL), me->IsAlive(), me->IsInCombat()))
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
// `.dbtest mara meshlok <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Meshlok::kEntry, kBossCount);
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

void AddSC_boss_meshlok_rework()
{
    RegisterDungeonReworkCreatureAI(boss_meshlok_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
