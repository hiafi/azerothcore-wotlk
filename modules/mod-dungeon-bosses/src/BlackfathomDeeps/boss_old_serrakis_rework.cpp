/*
 * mod-dungeon-bosses, Blackfathom Deeps D7: Old Serra'kis (4830), the stub WP-S0 pre-wired (handoff
 * section 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest bfd
 * serrakis info`. D7 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * OldSerrakisLogic.h.
 *
 *   slot      SLOT_SERRAKIS (5); ScriptName boss_old_serrakis_rework (bound by
 *             source/npcs/blackfathom_deeps/old_serrakis.py)
 *   numbers   BlackfathomDeepsRework::Health::kSerrakis (normal x2.0 on warrior 24; heroic per section 3.6)
 *   spells    kSpellsSerrakis 221360-221419; creatures 301947-301949 (Frenzied Threshfin)
 *   notes     the Forgotten Pool is swim-only [GPS]; the Threshfin 27416 hidden (section 7 #18)
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "OldSerrakisLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using OldSerrakis::kKey;

struct boss_old_serrakis_rework : public BossAI
{
    explicit boss_old_serrakis_rework(Creature* creature)
        : BossAI(creature, SLOT_SERRAKIS), _arena(ArenaFor(SLOT_SERRAKIS), LeashOptions(kKey))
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
        options.bossStateId = SLOT_SERRAKIS;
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
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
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
// `.dbtest bfd serrakis <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_SERRAKIS, SLOT_SERRAKIS);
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

void AddSC_boss_old_serrakis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_old_serrakis_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
