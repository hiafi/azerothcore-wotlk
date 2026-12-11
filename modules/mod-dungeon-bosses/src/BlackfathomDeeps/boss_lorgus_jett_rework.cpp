/*
 * mod-dungeon-bosses, Blackfathom Deeps D5: Lorgus Jett (12902), the stub WP-S0 pre-wired (handoff
 * section 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest bfd
 * lorgus info`. D5 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * LorgusJettLogic.h.
 *
 *   slot      SLOT_LORGUS (3); ScriptName boss_lorgus_jett_rework (bound by
 *             source/npcs/blackfathom_deeps/lorgus_jett.py)
 *   numbers   BlackfathomDeepsRework::Health::kLorgus (normal x2.0 on paladin 24; heroic per section 3.6)
 *   spells    kSpellsLorgus 221240-221299; creatures 301940-301942 (Stormcall and Grounding totems)
 *   notes     the Hellcaller 26288 and the Myrmidon 26287 beside him hidden (section 7 #18)
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "LorgusJettLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using LorgusJett::kKey;

struct boss_lorgus_jett_rework : public BossAI
{
    explicit boss_lorgus_jett_rework(Creature* creature)
        : BossAI(creature, SLOT_LORGUS), _arena(ArenaFor(SLOT_LORGUS), LeashOptions(kKey))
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
        options.bossStateId = SLOT_LORGUS;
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
// `.dbtest bfd lorgus <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_LORGUS, SLOT_LORGUS);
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

void AddSC_boss_lorgus_jett_rework()
{
    RegisterDungeonReworkCreatureAI(boss_lorgus_jett_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
