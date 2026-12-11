/*
 * mod-dungeon-bosses, Razorfen Kraul D8: Charlga Razorflank (4421), the run's end (Finder credit 443) and the hard
 * mode's host (CharlgaFight.h). WP-S0's stub (handoff section 3.2 item 7): the AI shell D8 starts from, bound by
 * apps/dbc-tools source/npcs/razorfen_kraul/charlga_razorflank.py and the S0 rev (rev_skeleton_razorfen_kraul.sql: the
 * ScriptName, AIName '' and the stock SmartAI rows dropped). As shipped it fights as a plain melee boss: the slot, the
 * arena leash (RazorfenKraulRework.h CharlgaArena), the pull line, NoAssist every tick. D8 fills: her pools and stains
 * (301891, 301892), Chain Bolt and Purity behind the BarLatch, Out-drink Her, the stock lines (creature_text 4421
 * kept), CharlgaFight on her AI (FindCharlgaFight below returns nullptr until then), the hard mode pull
 * (DATA_HARD_MODE_PULL: the package, 520,000 health, the LethalGuard fall and rise); its texts (_common.py helpers),
 * descriptors, `.dbtest kraul charlga` subcommands and DC contract. Build spec docs/dungeons/razorfen-kraul-rework.md
 * (S:974-1171); pure rules CharlgaLogic.h. Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "CharlgaFight.h"
#include "CharlgaLogic.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include <memory>
#include <utility>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;

namespace
{
    char constexpr kKey[] = "charlga";
}

struct boss_charlga_razorflank_rework : public BossAI
{
    explicit boss_charlga_razorflank_rework(Creature* creature)
        : BossAI(creature, BOSS_CHARLGA), _arena(CharlgaArena(), LeashOptions(kKey))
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
        // The instance decided at slot 4 IN_PROGRESS (BossAI's engage above) whether this pull is the hard mode and lit
        // the loot bit; D8 builds D8H's package here (CreateCharlgaHardMode) and sets 520,000 health.
        bool const hardMode = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_CHARLGA;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey, hardMode);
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

// CharlgaFight.h's registry (D8 keeps it; D8H registers its factory).
namespace RazorfenKraulCharlga
{
    namespace
    {
        CharlgaHardModeFactory& Factory()
        {
            static CharlgaHardModeFactory factory;
            return factory;
        }
    }

    void RegisterCharlgaHardMode(CharlgaHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<CharlgaHardMode> CreateCharlgaHardMode(CharlgaFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool CharlgaHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    // The stub's AI does not implement CharlgaFight yet (D8 does): nullptr until then.
    CharlgaFight* FindCharlgaFight(Map* /*map*/)
    {
        return nullptr;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul charlga <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_CHARLGA, BOSS_CHARLGA);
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

void AddSC_boss_charlga_razorflank_rework()
{
    RegisterDungeonReworkCreatureAI(boss_charlga_razorflank_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("charlga", TestCommands());
}
