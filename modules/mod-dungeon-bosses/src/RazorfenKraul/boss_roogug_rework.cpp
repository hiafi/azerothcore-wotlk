/*
 * mod-dungeon-bosses, Razorfen Kraul D1: Roogug (6168), the teaching boss, moved onto the trunk. WP-S0's stub (handoff
 * section 3.2 item 7): the AI shell D1 starts from, bound by apps/dbc-tools source/npcs/razorfen_kraul/roogug.py and
 * the S0 rev (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As
 * shipped it fights as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h RoogugArena), the pull
 * line, NoAssist every tick. D1 fills: the slicks (301880 on a KT PuddleField), the Swig and the Pour, the heroic
 * Controlled Burn, the move of spawn 87346 to (2018.5, 1508.9) o 1.93 (rule 95, its own SQL), every bar through
 * DungeonKit::BarLatch; its texts (_common.py helpers), descriptors, `.dbtest kraul roogug` subcommands and DC
 * contract. Build spec docs/dungeons/razorfen-kraul-rework.md (S:89-244); pure rules RoogugLogic.h. Mirrored stock code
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
#include "RoogugLogic.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "roogug";
}

struct boss_roogug_rework : public BossAI
{
    explicit boss_roogug_rework(Creature* creature)
        : BossAI(creature, BOSS_ROOGUG), _arena(RoogugArena(), LeashOptions(kKey))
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
        options.bossStateId = BOSS_ROOGUG;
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
// `.dbtest kraul roogug <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_ROOGUG, BOSS_ROOGUG);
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

void AddSC_boss_roogug_rework()
{
    RegisterDungeonReworkCreatureAI(boss_roogug_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("roogug", TestCommands());
}
