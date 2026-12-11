/*
 * mod-dungeon-bosses, Blackfathom Deeps D2: Ghamoo-ra (4887), the stub WP-S0 pre-wired (handoff
 * section 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest bfd
 * ghamoora info`. D2 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * GhamooraLogic.h.
 *
 *   slot      SLOT_GHAMOORA (0); ScriptName boss_ghamoora_rework (bound by source/npcs/blackfathom_deeps/ghamoora.py)
 *   numbers   BlackfathomDeepsRework::Health::kGhamoora (normal x2.0 on warrior 23; heroic per section 3.6)
 *   spells    kSpellsGhamoora 221060-221119; creatures 301926-301929 (jet stalker, orb, geyser)
 *   notes     on his island; the Spout center is kGhamooraSpoutCenter
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GhamooraLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using Ghamoora::kKey;

struct boss_ghamoora_rework : public BossAI
{
    explicit boss_ghamoora_rework(Creature* creature)
        : BossAI(creature, SLOT_GHAMOORA), _arena(ArenaFor(SLOT_GHAMOORA), LeashOptions(kKey))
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
        options.bossStateId = SLOT_GHAMOORA;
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
// `.dbtest bfd ghamoora <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_GHAMOORA, SLOT_GHAMOORA);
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

void AddSC_boss_ghamoora_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ghamoora_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
