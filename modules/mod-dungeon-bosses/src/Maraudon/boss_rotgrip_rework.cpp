/*
 * mod-dungeon-bosses, Maraudon D6: Rotgrip (13596), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines and
 * `.dbtest mara rotgrip info`. D6 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is RotgripLogic.h.
 *
 *   slot      SLOT_ROTGRIP (6); ScriptName boss_rotgrip_rework (bound by
 *             source/npcs/maraudon/rotgrip.py)
 *   numbers   MaraudonRework::Health::kRotgrip (section 3.6; HealthModifier::kRotgrip)
 *   spells    kSpellsRotgrip 222620-222689; creatures 302070-302075
 *   notes     Pristine's first (ruling 3); spawn 89002 moved by the S0 rev to kRotgripSpot (MovementType 0, path
 *             890020 dropped); the room is capped 40 yd and keeps the trunk split (kTrunkSplit) outside (rule 139)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "RotgripLogic.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Rotgrip::kKey;

struct boss_rotgrip_rework : public BossAI
{
    explicit boss_rotgrip_rework(Creature* creature)
        : BossAI(creature, SLOT_ROTGRIP), _arena(ArenaFor(SLOT_ROTGRIP), LeashOptions(kKey))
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
        options.bossStateId = SLOT_ROTGRIP;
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
// `.dbtest mara rotgrip <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Rotgrip::kEntry, SLOT_ROTGRIP);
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

void AddSC_boss_rotgrip_rework()
{
    RegisterDungeonReworkCreatureAI(boss_rotgrip_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
