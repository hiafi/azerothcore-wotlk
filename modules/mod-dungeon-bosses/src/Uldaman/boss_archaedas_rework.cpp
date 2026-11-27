/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas (2748), SP 2373-2686, Build spec 2602; handoff section 3.5 D9 row.
 * WP-S0's placeholder: melee, the arena leash, NoAssist every tick, the pull line and `.dbtest uldaman archaedas
 * info`. Off until bound (kBound): its own DT file binds it and its own rev drops its SmartAI (section 2 and 3
 * stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D9): the altar's SetData(1, 1) as the pull (the stock spell script writes slot 7 IN_PROGRESS first: the
 * instance maps data id 2 to slot 7), the marchers, Guardians, Warders (kWarderPosts), Tremor, Hardening,
 * ArchaedasFight.h (this file implements its registry; the verdict to DATA_HARD_MODE_VERDICT), the statues
 * re-stoned on reset; the End NPC is the instance's; his DT binding, the rev dropping his 29 rows and the earthen
 * rows are D9's. Pure half: ArchaedasLogic.h (namespace UldamanArchaedas); host test
 * tests/uldaman_archaedas_test.cpp; spells only inside UldamanRework::kSpellsArchaedas.
 */
#include "ArenaGuard.h"
#include "ArchaedasFight.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "ArchaedasLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <memory>
#include <utility>

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "archaedas";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D9): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_archaedas_rework : public BossAI
{
    explicit boss_archaedas_rework(Creature* creature)
        : BossAI(creature, BOSS_ARCHAEDAS), _arena(ArchaedasChamberArena(), LeashOptions(kKey))
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        _arena.Engage(me);
        OnBossPull(me, kKey);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        _arena.Reset();
        BossAI::JustDied(killer);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::ArenaGuard _arena;
};

// ArchaedasFight.h's registry (TODO(WP-D9): FindArchaedasFight returns the running fight).
namespace UldamanArchaedas
{
    namespace
    {
        ArchaedasHardModeFactory& Factory()
        {
            static ArchaedasHardModeFactory factory;
            return factory;
        }
    }

    void RegisterArchaedasHardMode(ArchaedasHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<ArchaedasHardMode> CreateArchaedasHardMode(ArchaedasFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    ArchaedasFight* FindArchaedasFight(Map* /*map*/)
    {
        return nullptr;
    }
}

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_ARCHAEDAS, BOSS_ARCHAEDAS);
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

void AddSC_boss_archaedas_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_archaedas_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("archaedas", TestCommands());
}
