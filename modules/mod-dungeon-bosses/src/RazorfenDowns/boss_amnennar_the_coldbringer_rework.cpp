/*
 * mod-dungeon-bosses, Razorfen Downs D6: Amnennar the Coldbringer (7358), the stub WP-S0 pre-wired (handoff section
 * 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines, the hard mode hooks
 * (AmnennarFight.h) and `.dbtest rfd amnennar info`. D6 fills it from the build spec and its digest (handoff section
 * 3.5); the pure half is AmnennarLogic.h.
 *
 *   slot      SLOT_AMNENNAR (3); ScriptName boss_amnennar_the_coldbringer_rework (bound by
 *             source/npcs/razorfen_downs/amnennar_the_coldbringer.py)
 *   numbers   RazorfenDownsRework::Health::kAmnennar (section 3.6; HealthModifier::kAmnennar); The Long Cold's
 *             Health::kLongCold is D6H's (OnEngage)
 *   spells    kSpellsAmnennar 221900-221979; creatures 301989-301991 (storm, shadow spectre, Death and Decay stalker)
 *   notes     the instance summons the end NPC at his DONE (both difficulties), decides the hard mode at his pull
 *             (DATA_LONG_COLD_PULL) and lights the loot bit; AmnennarFight.h is the hard mode's hook header; the
 *             room's one exit is kAmnennarExit
 */

#include "AmnennarFight.h"
#include "AmnennarLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "RazorfenDownsRework.h"
#include "RazorfenDownsShared.h"
#include "RazorfenDownsTestCommand.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenDownsRework;
using Amnennar::kKey;

struct boss_amnennar_the_coldbringer_rework : public BossAI, public AmnennarRework::AmnennarFight
{
    explicit boss_amnennar_the_coldbringer_rework(Creature* creature)
        : BossAI(creature, SLOT_AMNENNAR), _arena(ArenaFor(SLOT_AMNENNAR), LeashOptions(kKey))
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
        options.bossStateId = SLOT_AMNENNAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_LONG_COLD_PULL) != 0;
        if (_hardMode)
        {
            _package = AmnennarRework::CreateAmnennarHardMode(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "longcold", "no-package");
        }
        OnBossPull(me, kKey, _hardMode);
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
        Cleanup(true);
        BossAI::JustDied(killer);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenDownsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (_package)
            _package->OnUpdate(*this, diff);
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AmnennarFight (AmnennarFight.h): what D6 offers the hard mode package
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return DungeonKit::IsHeroicMap(me); }
    bool HardMode() const override { return _hardMode; }
    uint64 ClockMs() const override { return _fightMs; }
    DungeonKit::ArenaGuard* Guard() override { return &_arena; }
    bool Live() const { return me->IsAlive() && me->IsInCombat(); }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        Creature* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
            : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        if (!summon)
            return nullptr;
        _summons.Add(summon);
        if (zoneInCombat)
            summon->SetInCombatWithZone();
        return summon;
    }

    void Track(BossMechanics::MechanicHandle handle) override
    {
        if (handle)
            _handles.push_back(handle);
    }

    void Log(char const* mechanic, std::string const& detail) override
    {
        LogFiring(me, kKey, mechanic, uint32(_fightMs), detail);
    }

private:
    void Cleanup(bool won = false)
    {
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _hardMode = false;
        _summons.DespawnAll(me);
        for (BossMechanics::MechanicHandle const& h : _handles)
            if (h)
                Mechanic::Cancel(me, h);
        _handles.clear();
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    std::unique_ptr<AmnennarRework::AmnennarHardMode> _package;
    RazorfenDownsShared::SummonSet _summons;
    std::vector<BossMechanics::MechanicHandle> _handles;
    bool _hardMode = false;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest rfd amnennar <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenDownsTest::ShowBossInfo(handler, NPC_AMNENNAR, SLOT_AMNENNAR);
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

// AmnennarFight.h's registry (D6 keeps it; D6H registers its factory).
namespace AmnennarRework
{
    namespace
    {
        AmnennarHardModeFactory& Factory()
        {
            static AmnennarHardModeFactory factory;
            return factory;
        }
    }

    void RegisterAmnennarHardMode(AmnennarHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<AmnennarHardMode> CreateAmnennarHardMode(AmnennarFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool AmnennarHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    AmnennarFight* FindAmnennarFight(Map* map)
    {
        if (!map || map->GetId() != kMapRazorfenDowns)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_AMNENNAR) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_amnennar_the_coldbringer_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_amnennar_the_coldbringer_rework()
{
    RegisterDungeonReworkCreatureAI(boss_amnennar_the_coldbringer_rework, RazorfenDownsRework::kInstanceScriptName);
    RazorfenDownsTest::RegisterBoss(kKey, TestCommands());
}
