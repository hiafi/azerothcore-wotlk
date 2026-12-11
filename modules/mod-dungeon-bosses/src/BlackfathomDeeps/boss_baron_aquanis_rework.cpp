/*
 * mod-dungeon-bosses, Blackfathom Deeps D1: Baron Aquanis (12876), the stub WP-S0 pre-wired (handoff
 * section 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest bfd
 * baron info`. D1 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * BaronAquanisLogic.h.
 *
 *   slot      SLOT_BARON (4); ScriptName boss_baron_aquanis_rework (bound by
 *             source/npcs/blackfathom_deeps/baron_aquanis.py)
 *   numbers   BlackfathomDeepsRework::Health::kBaron (normal x2.0 on paladin 23 (his stock 24 rank 2 set to 23 rank 1);
 *             heroic per section 3.6)
 *   spells    kSpellsBaron 221000-221059; creatures 301922-301925 (the rock stalkers)
 *   notes     hovering at his new spawn over the first pool (the S0 rev, guid 3019580); the rocks and the hop links are
 *             BM-B1's
 */

#include "ArenaGuard.h"
#include "BaronAquanisLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using BaronAquanis::kKey;

struct boss_baron_aquanis_rework : public BossAI
{
    explicit boss_baron_aquanis_rework(Creature* creature)
        : BossAI(creature, SLOT_BARON), _arena(ArenaFor(SLOT_BARON), LeashOptions(kKey))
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
        options.bossStateId = SLOT_BARON;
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
// `.dbtest bfd baron <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_BARON, SLOT_BARON);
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

void AddSC_boss_baron_aquanis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_baron_aquanis_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
