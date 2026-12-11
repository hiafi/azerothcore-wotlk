/*
 * mod-dungeon-bosses, Blackfathom Deeps D8: Aku'mai (4829), the stub WP-S0 pre-wired (handoff
 * section 3.2): the script name, the slot, the arena guard, NoAssist, the pull and death lines and `.dbtest bfd
 * akumai info`. D8 fills it from the build spec and its digest (handoff section 3.5); the pure half is
 * AkumaiLogic.h.
 *
 *   slot      SLOT_AKUMAI (7); ScriptName boss_akumai_rework (bound by source/npcs/blackfathom_deeps/akumai.py)
 *   numbers   BlackfathomDeepsRework::Health::kAkumai (normal x2.0 on warrior 24; heroic per section 3.6)
 *   spells    kSpellsAkumai 221420-221479; creatures 301950-301956 (pool stalker, Corrosive Globule; Void Globule and
 *             Voidspawn are D8H's)
 *   notes     her pools are kAkumaiPools [GPS]; the instance writes data 5 and 6 and the altar at her DONE, and decides
 *             the hard mode at her pull (DATA_VOID_PULL); AkumaiFight.h is the hard mode's hook header
 */

#include "AkumaiFight.h"
#include "AkumaiLogic.h"
#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using Akumai::kKey;

struct boss_akumai_rework : public BossAI, public AkumaiRework::AkumaiFight
{
    explicit boss_akumai_rework(Creature* creature)
        : BossAI(creature, SLOT_AKUMAI), _arena(ArenaFor(SLOT_AKUMAI), LeashOptions(kKey))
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
        options.bossStateId = SLOT_AKUMAI;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_VOID_PULL) != 0;
        if (_hardMode)
        {
            _package = AkumaiRework::CreateAkumaiHardMode(*this);
            if (_package)
                _package->OnEngage(*this);
            else
                DungeonKit::LogMechanic(kLogDungeon, kKey, "void", "no-package");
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
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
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
    // AkumaiFight (AkumaiFight.h): what D8 offers the hard mode package
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return DungeonKit::IsHeroicMap(me); }
    bool HardMode() const override { return _hardMode; }
    uint64 ClockMs() const override { return _fightMs; }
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
    std::unique_ptr<AkumaiRework::AkumaiHardMode> _package;
    BlackfathomDeepsShared::SummonSet _summons;
    std::vector<BossMechanics::MechanicHandle> _handles;
    bool _hardMode = false;
    uint64 _fightMs = 0;                    // ms since the pull: every timer of the fight
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd akumai <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_AKUMAI, SLOT_AKUMAI);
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

// AkumaiFight.h's registry (D8 keeps it; D8H registers its factory).
namespace AkumaiRework
{
    namespace
    {
        AkumaiHardModeFactory& Factory()
        {
            static AkumaiHardModeFactory factory;
            return factory;
        }
    }

    void RegisterAkumaiHardMode(AkumaiHardModeFactory factory)
    {
        Factory() = std::move(factory);
    }

    std::unique_ptr<AkumaiHardMode> CreateAkumaiHardMode(AkumaiFight& fight)
    {
        return Factory() ? Factory()(fight) : nullptr;
    }

    bool AkumaiHardModeRegistered()
    {
        return static_cast<bool>(Factory());
    }

    AkumaiFight* FindAkumaiFight(Map* map)
    {
        if (!map || map->GetId() != kMapBlackfathomDeeps)
            return nullptr;
        InstanceMap* instanceMap = map->ToInstanceMap();
        InstanceScript* script = instanceMap ? instanceMap->GetInstanceScript() : nullptr;
        Creature* boss = script ? script->GetCreature(kGuidBossBase + SLOT_AKUMAI) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        auto* ai = dynamic_cast<boss_akumai_rework*>(boss->AI());
        return ai && ai->Live() ? ai : nullptr;
    }
}

void AddSC_boss_akumai_rework()
{
    RegisterDungeonReworkCreatureAI(boss_akumai_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
