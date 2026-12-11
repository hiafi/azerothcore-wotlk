/*
 * mod-dungeon-bosses, Razorfen Kraul D3: Aggem Thorncurse (4424), moved onto the trunk; the Boar Spirit 6021 is his
 * (npc_rfk_boar_spirit_rework, bound in place). WP-S0's stub (handoff section 3.2 item 7): the AI shell D3 starts from,
 * bound by apps/dbc-tools source/npcs/razorfen_kraul/aggem_thorncurse.py and the S0 rev
 * (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it fights
 * as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h AggemArena), the pull line, NoAssist every
 * tick. D3 fills: the boar lanes (RazorfenKraulKit::LaneCharge, W24), the Boar Spirit's kit (its AI below), the curse
 * carriers, the move of spawn 87357 to (2170.9, 1543.5) o 4.69 (rule 95), the summons in a RazorfenKraulKit::SummonSet
 * (W15); its texts (_common.py helpers), descriptors, `.dbtest kraul aggem` subcommands and DC contract. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:413-548); pure rules AggemLogic.h. Mirrored stock code (AGENTS.md credit
 * rule): none.
 */

#include "AggemLogic.h"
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

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "aggem";
}

struct boss_aggem_thorncurse_rework : public BossAI
{
    explicit boss_aggem_thorncurse_rework(Creature* creature)
        : BossAI(creature, BOSS_AGGEM), _arena(AggemArena(), LeashOptions(kKey))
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
        options.bossStateId = BOSS_AGGEM;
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

// D3's Boar Spirit (6021; Aggem's summon, bound in place by the S0 rev): a plain melee add until D3 fills it.
struct npc_rfk_boar_spirit_rework : public ScriptedAI
{
    explicit npc_rfk_boar_spirit_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul aggem <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_AGGEM, BOSS_AGGEM);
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

void AddSC_boss_aggem_thorncurse_rework()
{
    RegisterDungeonReworkCreatureAI(boss_aggem_thorncurse_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_boar_spirit_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("aggem", TestCommands());
}
