/*
 * mod-dungeon-bosses, Razorfen Kraul D2: Death Speaker Jargba (4428), the Stolen Bodies. WP-S0's stub (handoff section
 * 3.2 item 7): the AI shell D2 starts from, bound by apps/dbc-tools source/npcs/razorfen_kraul/death_speaker_jargba.py
 * and the S0 rev (rev_skeleton_razorfen_kraul.sql: the ScriptName, AIName '' and the stock SmartAI rows dropped). As
 * shipped it fights as a plain melee boss: the slot, the arena leash (RazorfenKraulRework.h JargbaArena), the pull
 * line, NoAssist every tick. D2 fills: Dominate Mind (a copy), the Stolen Body 301882 (Clone Me! 45204 cast by the
 * player, s7 #10 A; `.dbtest kraul body` probes it), the body kit by role, the bodies in a RazorfenKraulKit::SummonSet
 * (W15); its texts (_common.py helpers), descriptors, `.dbtest kraul jargba` subcommands and DC contract. Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:246-411); pure rules JargbaLogic.h. Mirrored stock code (AGENTS.md credit
 * rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "JargbaLogic.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "jargba";
}

struct boss_death_speaker_jargba_rework : public BossAI
{
    explicit boss_death_speaker_jargba_rework(Creature* creature)
        : BossAI(creature, BOSS_JARGBA), _arena(JargbaArena(), LeashOptions(kKey))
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
        options.bossStateId = BOSS_JARGBA;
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
// `.dbtest kraul jargba <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_JARGBA, BOSS_JARGBA);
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

void AddSC_boss_death_speaker_jargba_rework()
{
    RegisterDungeonReworkCreatureAI(boss_death_speaker_jargba_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("jargba", TestCommands());
}
