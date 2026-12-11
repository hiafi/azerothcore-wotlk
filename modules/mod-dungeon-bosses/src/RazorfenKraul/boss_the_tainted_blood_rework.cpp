/*
 * mod-dungeon-bosses, Razorfen Kraul D9: The Tainted Blood (301898), the new mini boss of the lower caves (S0 declares
 * 301898; D9 owns its numbers, its spawn under guid 3018980 and the vial drop). WP-S0's stub (handoff section 3.2 item
 * 7): the AI shell D9 starts from, bound by apps/dbc-tools source/npcs/razorfen_kraul/the_tainted_blood.py and the S0
 * rev (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it
 * fights as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h TaintedBloodArena), the pull line,
 * NoAssist every tick. D9 fills: the Clots 301899 (RazorfenKraulKit::Walker), the tainted puddles 301900 (a KT
 * PuddleField), Curse of Blood behind the BarLatch, his spawn (guid 3018980, the respawn veto's key) and the heroic
 * vial drop; its texts (_common.py helpers), descriptors, `.dbtest kraul tainted` subcommands and DC contract. Build
 * spec docs/dungeons/razorfen-kraul-rework.md (S:1173-1217); pure rules TaintedBloodLogic.h. Mirrored stock code
 * (AGENTS.md credit rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TaintedBloodLogic.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "tainted";
}

struct boss_the_tainted_blood_rework : public BossAI
{
    explicit boss_the_tainted_blood_rework(Creature* creature)
        : BossAI(creature, BOSS_TAINTED_BLOOD), _arena(TaintedBloodArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_TAINTED_BLOOD;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        _arena.Reset();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "death", Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        BossAI::JustDied(killer);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::ArenaGuard _arena;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul tainted <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_TAINTED_BLOOD, BOSS_TAINTED_BLOOD);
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

void AddSC_boss_the_tainted_blood_rework()
{
    RegisterDungeonReworkCreatureAI(boss_the_tainted_blood_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("tainted", TestCommands());
}
