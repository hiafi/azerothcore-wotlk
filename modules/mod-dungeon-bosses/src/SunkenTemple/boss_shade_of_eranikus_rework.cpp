/*
 * mod-dungeon-bosses, Sunken Temple D6: the Shade of Eranikus (5709), the stub WP-S0 pre-wired (handoff section 3.2):
 * the script name, the slot, the arena guard, NoAssist, the pull and death lines, the hard mode hooks (ShadeFight.h)
 * and `.dbtest sunk shade info|hardmode`. D6 fills it from the build spec and its digest (handoff section 3.5); the
 * pure half is ShadeOfEranikusLogic.h.
 *
 *   slot      SLOT_SHADE (8); ScriptName boss_shade_of_eranikus_rework (bound by
 *             source/npcs/sunken_temple/shade_of_eranikus.py)
 *   numbers   SunkenTempleRework::Health::kShade (section 3.6; HealthModifier::kShade); the hard mode's
 *             Health::kShadeHardMode is D6H's (OnEngage)
 *   spells    kSpellsShade 224060-224159; creatures 302160-302174
 *   notes     the main level's end boss (LFG 28); spawn 39842 kept. The instance keeps him NOT_SELECTABLE until slot 3
 *             is DONE (rule 144), decides the hard mode at his pull (DATA_SHADE_HM_PULL), lights the loot bit and
 *             writes SLOT_HM_SHADE at a hard mode kill; ShadeFight.h is the hard mode's hook header. The stock
 *             dragonkin pull (data 12) is dropped. Immunity: S0 binds row 1981 (-325 less INTERRUPT and SILENCE)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ShadeFight.h"
#include "ShadeOfEranikusLogic.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using ShadeOfEranikus::kKey;

struct boss_shade_of_eranikus_rework : public BossAI, public ShadeRework::ShadeFight
{
    explicit boss_shade_of_eranikus_rework(Creature* creature)
        : BossAI(creature, SLOT_SHADE), _arena(ArenaFor(SLOT_SHADE), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        // The stock flags (the gate is the instance's NOT_SELECTABLE until slot 3 is DONE, rule 144).
        me->RemoveUnitFlag(UNIT_FLAG_IMMUNE_TO_PC | UNIT_FLAG_IMMUNE_TO_NPC);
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
        options.bossStateId = SLOT_SHADE;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_SHADE_HM_PULL) != 0;
        if (_hardMode)
        {
            _package = ShadeRework::CreateWakeTheDreamer(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "shadehm", "no-package");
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
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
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
    // ShadeFight (ShadeFight.h): what D6 offers the hard mode package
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

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> players;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr)
                if (player->IsAlive() && player->IsInWorld() && !player->IsGameMaster())
                    players.push_back(player);
        return players;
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
    std::unique_ptr<ShadeRework::WakeTheDreamerPackage> _package;
    SunkenTempleShared::SummonSet _summons;
    std::vector<BossMechanics::MechanicHandle> _handles;
    bool _hardMode = false;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk shade <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, ShadeOfEranikus::kEntry, SLOT_SHADE);
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,                           SEC_GAMEMASTER, Console::No },
            { "hardmode", SunkenTempleTest::HandleShadeHardMode, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// ShadeFight.h's registry (the boss keeps it; the hard mode WP registers its factory).
namespace ShadeRework
{
    namespace
    {
        WakeTheDreamerFactory& Factory()
        {
            static WakeTheDreamerFactory factory;
            return factory;
        }
    }

    void RegisterWakeTheDreamer(WakeTheDreamerFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<WakeTheDreamerPackage> CreateWakeTheDreamer(ShadeFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool WakeTheDreamerRegistered()
    {
        return static_cast<bool>(Factory());
    }

    ShadeFight* FindShadeFight(Map* map)
    {
        if (!map || map->GetId() != kMapSunkenTemple)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_SHADE) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_shade_of_eranikus_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_shade_of_eranikus_rework()
{
    RegisterDungeonReworkCreatureAI(boss_shade_of_eranikus_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}
