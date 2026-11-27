/*
 * mod-dungeon-bosses, Uldaman D7: Grimlok (4854) and his basilisk (301244), SP 1873-2141, Build spec 2067; handoff
 * section 3.5 D7 row. WP-S0's placeholder: melee, the arena leash, NoAssist every tick, the pull line and `.dbtest
 * uldaman grimlok info`. Off until bound (kBound): its own DT file binds it and its own rev drops its SmartAI
 * (section 2 and 3 stay stock until their WPs land; S0 report).
 *
 * TODO(WP-D7): the totems 301240-301243, the fields, Chain Bolt, Bloodlust; the basilisk 301244 (its template, guid
 * 27529's entry change with spawnMask 3 and its AI are D7's: S0 left them out this half); his DT file binds him,
 * his rev drops SmartAI rows 2-6 (lines 0-1 kept). Pure half: GrimlokLogic.h (namespace UldamanGrimlok); host test
 * tests/uldaman_grimlok_test.cpp; spells only inside UldamanRework::kSpellsGrimlok.
 */
#include "ArenaGuard.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "GrimlokLogic.h"
#include "ScriptedCreature.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"

using namespace Acore::ChatCommands;
using namespace UldamanRework;

namespace
{
    char constexpr kKey[] = "grimlok";

    // Registered only once bound (R-1-FW m-4): a registered name no row binds logs "is not assigned" at boot.
    // TODO(WP-D7): true in the same change as the DT file's binding (test_uldaman_npcs.py pins the pair).
    bool constexpr kBound = false;
}

struct boss_grimlok_rework : public BossAI
{
    explicit boss_grimlok_rework(Creature* creature)
        : BossAI(creature, BOSS_GRIMLOK), _arena(GrimlokArena(), LeashOptions(kKey))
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
        return UldamanTest::ShowBossInfo(handler, NPC_GRIMLOK, BOSS_GRIMLOK);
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

void AddSC_boss_grimlok_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_grimlok_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("grimlok", TestCommands());
}
