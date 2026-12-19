/*
 * mod-dungeon-bosses, Sunken Temple D3: Morphaz (5719) and Hazzas (5722), the stubs WP-S0 pre-wired (handoff section
 * 3.2): the script names, the slots, the arena guard, NoAssist, the pull and death lines and `.dbtest sunk pair info`.
 * D3 fills it from the build spec and its digest (handoff section 3.5); the pure half is MorphazHazzasLogic.h.
 *
 *   slots     SLOT_MORPHAZ (5), SLOT_HAZZAS (6); ScriptNames boss_morphaz_rework, boss_hazzas_rework (bound by
 *             source/npcs/sunken_temple/morphaz_hazzas.py)
 *   numbers   SunkenTempleRework::Health::kPairPool (one pool; HealthModifier::kMorphaz / kHazzas)
 *   spells    kSpellsPair 223760-223859; creatures 302135-302144
 *   notes     the ring (LFG 341); spawns 33657 / 33658 moved by the S0 rev to kPairSpot (phase 1: D3 owns any phase
 *             change; no path, no formation); their room is PairArena; immunity -325 kept
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "MorphazHazzasLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using MorphazHazzas::kKey;

struct boss_morphaz_rework : public BossAI
{
    explicit boss_morphaz_rework(Creature* creature)
        : BossAI(creature, SLOT_MORPHAZ), _arena(ArenaFor(SLOT_MORPHAZ), LeashOptions(kKey))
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
        options.bossStateId = SLOT_MORPHAZ;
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

struct boss_hazzas_rework : public BossAI
{
    explicit boss_hazzas_rework(Creature* creature)
        : BossAI(creature, SLOT_HAZZAS), _arena(ArenaFor(SLOT_HAZZAS), LeashOptions(kKey))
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
        options.bossStateId = SLOT_HAZZAS;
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
// `.dbtest sunk pair <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        bool const morphaz = SunkenTempleTest::ShowBossInfo(handler, MorphazHazzas::kEntryMorphaz, SLOT_MORPHAZ);
        bool const hazzas = SunkenTempleTest::ShowBossInfo(handler, MorphazHazzas::kEntryHazzas, SLOT_HAZZAS);
        return morphaz || hazzas;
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

void AddSC_boss_morphaz_hazzas_rework()
{
    RegisterDungeonReworkCreatureAI(boss_morphaz_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_hazzas_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
