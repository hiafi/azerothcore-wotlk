/*
 * mod-dungeon-bosses, Maraudon D9: Princess Theradras (12201), the stub WP-S0 pre-wired (handoff section 3.2): the
 * script name, the slot, the arena guard, NoAssist, the pull and death lines, the hard mode hooks (TheradrasFight.h)
 * and `.dbtest mara theradras info`. D9 fills it from the build spec and its digest (handoff section 3.5); the pure
 * half is TheradrasLogic.h.
 *
 *   slot      SLOT_THERADRAS (7); ScriptName boss_princess_theradras_rework (bound by
 *             source/npcs/maraudon/princess_theradras.py)
 *   numbers   MaraudonRework::Health::kTheradras (section 3.6; HealthModifier::kTheradras); the hard mode's
 *             Health::kMother is D9H's (OnEngage)
 *   spells    kSpellsTheradras 222830-222909; creatures 302092-302099
 *   notes     Pristine's end boss (LFG 273); her stock spawn 55342 is kept (section 7 #24 B; the S0 rev drops path
 *             553420). Zaetar's Remains GO 301600 (kRemains) is D9's. The instance summons Zaetar's Spirit 12238 at
 *             her DONE (the stock SmartAI's point; its row is inert once she is C++): D9 never summons it. The
 *             instance decides the hard mode at her pull (DATA_HARD_MODE_PULL), lights the loot bit and takes the
 *             Amulet of Union at the kill; TheradrasFight.h is the hard mode's hook header. Immunity: S0 binds the
 *             stock -326; D9 writes row 1980 (kImmunityTheradras) in its rev and switches princess_theradras.py's
 *             binding
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "Map.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "TheradrasFight.h"
#include "TheradrasLogic.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using Theradras::kKey;

struct boss_princess_theradras_rework : public BossAI, public TheradrasRework::TheradrasFight
{
    explicit boss_princess_theradras_rework(Creature* creature)
        : BossAI(creature, SLOT_THERADRAS), _arena(ArenaFor(SLOT_THERADRAS), LeashOptions(kKey))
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
        options.bossStateId = SLOT_THERADRAS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;
        if (_hardMode)
        {
            _package = TheradrasRework::CreateMotherOfTheCentaur(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "mother", "no-package");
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={} hardmode={}",
            killer ? killer->GetName() : "none", _hardMode ? 1 : 0));
        Cleanup(true);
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
        if (_package)
            _package->OnUpdate(*this, diff);
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TheradrasFight (TheradrasFight.h): what D9 offers the hard mode package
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
    std::unique_ptr<TheradrasRework::MotherOfTheCentaurPackage> _package;
    MaraudonShared::SummonSet _summons;
    std::vector<BossMechanics::MechanicHandle> _handles;
    bool _hardMode = false;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara theradras <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Theradras::kEntry, SLOT_THERADRAS);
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

// TheradrasFight.h's registry (D9 keeps it; D9H registers its factory).
namespace TheradrasRework
{
    namespace
    {
        MotherOfTheCentaurFactory& Factory()
        {
            static MotherOfTheCentaurFactory factory;
            return factory;
        }
    }

    void RegisterMotherOfTheCentaur(MotherOfTheCentaurFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<MotherOfTheCentaurPackage> CreateMotherOfTheCentaur(TheradrasFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool MotherOfTheCentaurRegistered()
    {
        return static_cast<bool>(Factory());
    }

    TheradrasFight* FindTheradrasFight(Map* map)
    {
        if (!map || map->GetId() != kMapMaraudon)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_THERADRAS) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_princess_theradras_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_princess_theradras_rework()
{
    RegisterDungeonReworkCreatureAI(boss_princess_theradras_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
