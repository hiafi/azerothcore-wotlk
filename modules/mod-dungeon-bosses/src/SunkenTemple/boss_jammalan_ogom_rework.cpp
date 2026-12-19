/*
 * mod-dungeon-bosses, Sunken Temple D4: Jammal'an the Prophet (5710) and Ogom the Wretched (5711), the stubs WP-S0
 * pre-wired (handoff section 3.2): the script names, the shared slot, the arena guard, NoAssist, the pull and death
 * lines and `.dbtest sunk jammalan info`. D4 fills it from the build spec and its digest (handoff section 3.5); the
 * pure half is JammalanOgomLogic.h.
 *
 *   slot      SLOT_JAMMALAN (3) for both; DONE at the SECOND death only (rule 149): the stub's JustDied skips BossAI's
 *             DONE while the partner lives. ScriptNames boss_jammalan_rework, boss_ogom_rework (bound by
 *             source/npcs/sunken_temple/jammalan_ogom.py)
 *   numbers   SunkenTempleRework::Health::kJammalanOgomEach (HealthModifier::kJammalan / kOgom)
 *   spells    kSpellsJammalan 223860-223959; creatures 302145-302149
 *   notes     the instance credits encounter 488 by spell 224500 at slot 3 DONE and opens the Shade's gate; it clears
 *             IMMUNE_TO_PC on both (FS flag 11). The stock Hex of Jammal'an spell script is inert (S0); D4 rebuilds the
 *             hex. Immunity: S0 binds row 1981 (-325 less INTERRUPT and SILENCE) for both
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "JammalanOgomLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using JammalanOgom::kKey;

struct boss_jammalan_rework : public BossAI
{
    explicit boss_jammalan_rework(Creature* creature)
        : BossAI(creature, SLOT_JAMMALAN), _arena(ArenaFor(SLOT_JAMMALAN), LeashOptions(kKey))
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
        options.bossStateId = SLOT_JAMMALAN;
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
        // Slot 3 goes DONE at the SECOND death only (rule 149): the first one leaves the encounter running.
        if (PartnerAlive())
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "first-death", me->GetName());
            return;
        }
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
    bool PartnerAlive() const
    {
        Creature const* other = instance ? instance->GetCreature(kGuidOgom) : nullptr;
        return other && other->IsAlive();
    }

    void Cleanup()
    {
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

struct boss_ogom_rework : public BossAI
{
    explicit boss_ogom_rework(Creature* creature)
        : BossAI(creature, SLOT_JAMMALAN), _arena(ArenaFor(SLOT_JAMMALAN), LeashOptions(kKey))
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
        options.bossStateId = SLOT_JAMMALAN;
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
        // Slot 3 goes DONE at the SECOND death only (rule 149): the first one leaves the encounter running.
        if (PartnerAlive())
        {
            DungeonKit::LogMechanic(kLogDungeon, kKey, "first-death", me->GetName());
            return;
        }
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
    bool PartnerAlive() const
    {
        Creature const* other = instance ? instance->GetCreature(kGuidBossBase + SLOT_JAMMALAN) : nullptr;
        return other && other->IsAlive();
    }

    void Cleanup()
    {
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk jammalan <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        bool const jammalan = SunkenTempleTest::ShowBossInfo(handler, JammalanOgom::kEntryJammalan, SLOT_JAMMALAN);
        bool const ogom = SunkenTempleTest::ShowBossInfo(handler, JammalanOgom::kEntryOgom, SLOT_JAMMALAN);
        return jammalan || ogom;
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

void AddSC_boss_jammalan_ogom_rework()
{
    RegisterDungeonReworkCreatureAI(boss_jammalan_rework, SunkenTempleRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(boss_ogom_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
