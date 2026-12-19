/*
 * mod-dungeon-bosses, Sunken Temple D2: Weaver (5720), the stub WP-S0 pre-wired (handoff section 3.2): the script name,
 * the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest sunk weaver info`. D2 fills it from the
 * build spec and its digest (handoff section 3.5); the pure half is WeaverLogic.h.
 *
 *   slot      SLOT_WEAVER; ScriptName boss_weaver_rework (bound by source/npcs/sunken_temple/weaver.py)
 *   numbers   SunkenTempleRework::Health::kWeaver (section 3.6; HealthModifier::kWeaver)
 *   spells    kSpellsWeaver 223680-223759; creatures 302130-302134
 *   notes     the ring's end boss (LFG 341, last_encounter 487); spawn 239021 moved by the S0 rev to kWeaverSpot (phase
 *             1, no path, no formation); his room is WeaverArena; immunity -325 kept
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "WeaverLogic.h"

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using Weaver::kKey;

struct boss_weaver_rework : public BossAI
{
    explicit boss_weaver_rework(Creature* creature)
        : BossAI(creature, SLOT_WEAVER), _arena(ArenaFor(SLOT_WEAVER), LeashOptions(kKey))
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
        options.bossStateId = SLOT_WEAVER;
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
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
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
// `.dbtest sunk weaver <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, Weaver::kEntry, SLOT_WEAVER);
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

void AddSC_boss_weaver_rework()
{
    RegisterDungeonReworkCreatureAI(boss_weaver_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
