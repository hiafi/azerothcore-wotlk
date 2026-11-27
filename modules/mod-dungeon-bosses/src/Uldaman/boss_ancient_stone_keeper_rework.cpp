/*
 * mod-dungeon-bosses, Uldaman D5: the Ancient Stone Keeper (7206), SP 1379-1617, Build spec 1555; handoff section
 * 3.5 D5 row. WP-S0's placeholder: melee, the arena leash, NoAssist every tick, the pull line and `.dbtest uldaman
 * stonekeeper info`. Off until bound (kBound): its own DT file binds it and its own rev drops its SmartAI (section
 * 2 and 3 stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D5): the gales (Hide with the six pillars as blockers, BM-U's time-ordered regions), wind stalkers
 * 301230, Sand Storms, the heroic Veering Gale; his DT file binds him, his rev drops SmartAI rows 0-2 (his patrol
 * 275530 stays; the Steward patrols are stopped by the S0 rev). Pure half: AncientStoneKeeperLogic.h (namespace
 * UldamanStoneKeeper); host test tests/uldaman_keeper_test.cpp; spells only inside
 * UldamanRework::kSpellsStoneKeeper.
 */
#include "ArenaGuard.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "AncientStoneKeeperLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "stonekeeper";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D5): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_ancient_stone_keeper_rework : public BossAI
{
    explicit boss_ancient_stone_keeper_rework(Creature* creature)
        : BossAI(creature, BOSS_ANCIENT_STONE_KEEPER), _arena(StoneKeeperArena(), LeashOptions(kKey))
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

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_ANCIENT_STONE_KEEPER, BOSS_ANCIENT_STONE_KEEPER);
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

void AddSC_boss_ancient_stone_keeper_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_ancient_stone_keeper_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("stonekeeper", TestCommands());
}
