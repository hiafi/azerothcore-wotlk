/*
 * mod-dungeon-bosses, Sunken Temple D8: the six statue Defenders (Gasher 5713, Zul'Lor 5716, Zolo 5712, Loro 5714,
 * Hukku 5715, Mijan 5717), the stub WP-S0 pre-wired (handoff section 3.2): one script for all six (the slot by entry),
 * the arena guard (the Defender's ledge), NoAssist, the pull and death lines and `.dbtest sunk defenders info [1-6]`.
 * D8 fills it from the build spec and its digest (handoff section 3.5); the pure half is DefendersLogic.h; the powers
 * are KT-ST's SunkenTempleKit.h (DefenderPowers).
 *
 *   slots     SLOT_DEFENDER_FIRST + statue - 1 (9 to 14; DefenderSlot(entry)); ScriptName boss_atalai_defender_rework
 *             (bound by source/npcs/sunken_temple/defenders.py)
 *   numbers   SunkenTempleRework::Health::kStatueDefender (HealthModifier::kDefenderWarrior / Paladin / Mage)
 *   spells    kSpellsDefenders 224310-224369; creatures 302210-302219
 *   notes     spawns moved by the S0 rev to kDefenderSpots (their statues' ledges); a Defender's DONE makes his statue
 *             usable (the instance's statue puzzle, rule 145). The stock SmartAI rows that set data 11 are D8's to drop
 *             (rule 151). Immunity: S0 binds row 1982 (-93 plus STUN)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DefendersLogic.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using Defenders::kKey;

struct boss_atalai_defender_rework : public BossAI
{
    explicit boss_atalai_defender_rework(Creature* creature)
        : BossAI(creature, DefenderSlot(creature->GetEntry())), _arena(ArenaFor(_slot), LeashOptions(kKey))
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
        options.bossStateId = _slot;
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

    uint32 const _slot = DefenderSlot(me->GetEntry());     // 9 to 14 (kBossCount off a Defender)
    DungeonKit::ArenaGuard _arena;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk defenders <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler, Optional<uint32> statue)
    {
        uint32 const n = statue ? *statue : 1;
        if (n < 1 || n > kStatueCount)
        {
            handler->SendErrorMessage("Usage: .dbtest sunk defenders info [1-6]");
            return false;
        }
        return SunkenTempleTest::ShowBossInfo(handler, kDefenderEntries[n - 1], SLOT_DEFENDER_FIRST + n - 1);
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

void AddSC_defenders_sunken_temple_rework()
{
    RegisterDungeonReworkCreatureAI(boss_atalai_defender_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
