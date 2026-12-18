/*
 * mod-dungeon-bosses, Maraudon D5: Celebras the Cursed (12225), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines and
 * `.dbtest mara celebras info`. D5 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is CelebrasLogic.h.
 *
 *   slot      SLOT_CELEBRAS (3); ScriptName boss_celebras_the_cursed_rework (bound by
 *             source/npcs/maraudon/celebras_the_cursed.py)
 *   numbers   MaraudonRework::Health::kCelebras (section 3.6; HealthModifier::kCelebras)
 *   spells    kSpellsCelebras 222550-222619; creatures 302060-302069
 *   notes     Purple's end boss (ruling 1: LFG 272 moves here, WP-H); spawn 55104 (kCelebrasSpawn) on the island
 *             (kCelebrasIsland, room capped 60 yd); the instance summons Celebras the Redeemed 13716 at his DONE (the
 *             stock SmartAI's point; its row is inert once he is C++): D5 never summons it
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "CelebrasLogic.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <string>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Celebras::kKey;

struct boss_celebras_the_cursed_rework : public BossAI
{
    explicit boss_celebras_the_cursed_rework(Creature* creature)
        : BossAI(creature, SLOT_CELEBRAS), _arena(ArenaFor(SLOT_CELEBRAS), LeashOptions(kKey))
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
        options.bossStateId = SLOT_CELEBRAS;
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
// `.dbtest mara celebras <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Celebras::kEntry, SLOT_CELEBRAS);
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

void AddSC_boss_celebras_the_cursed_rework()
{
    RegisterDungeonReworkCreatureAI(boss_celebras_the_cursed_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
