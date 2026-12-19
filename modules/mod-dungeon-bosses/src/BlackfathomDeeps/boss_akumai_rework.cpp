/*
 * mod-dungeon-bosses, Blackfathom Deeps D8: Aku'mai (4829), slot 7 (encounter 226, the run's end), normal at 24, heroic
 * at 60, and the hard mode's host (AkumaiFight.h; the package The Void is D8H's akumai_hard_mode.cpp). Build spec:
 * docs/dungeons/blackfathom-deeps-rework.md "Aku'mai" (S:1206-1425), rulings 46-55; handoff section 3.5 D8, 3.6, 3.8
 * (superseded by the user's GPS pools), 3.9 row 10, section 10. Bound by apps/dbc-tools
 * source/npcs/blackfathom_deeps/akumai.py (S0's binding, her spells, the pool 301950, the Corrosive Globule 301951 and
 * the puddle 301954); numbers and rules in AkumaiLogic.h; health BlackfathomDeepsRework.h Health::kAkumai.
 *
 *   Pull        she keeps her stock patrol out of combat; the tank drags her to the neck (kAkumaiTankSpot: the bots'
 *               home park, tag 1033). The four Cleansing Pools rise at the pull (kAkumaiPools, the user's GPS).
 *   Blast       Corrosive Blast every 20 s from 8 s: a 3 s must-land bar; 1 (heroic 2) marked players, the tank
 *               included, unmarked first (emote 0 each); a 30 yd 60 degree cone from her toward where each stood,
 *               locked at the mark (F66), three passes a second apart (30% / 60% over the breath, a Corrosion
 *               stack a pass, Weakened on normal; tag 1030).
 *   Spit        Corrosive Spit every 20 s from 18 s: a glob at every player's feet, 4 yd, 2 s (20% / 40%, a stack,
 *               Weakened on normal; tag 1032). Heroic: a puddle each, 20 s at 2% a second, never on a pool (F67; tag
 *               1036, a stalker 301954 with the goo look).
 *   Bite        her victim in melee every 10 s (heroic 8 s): a stack. Cloud: a 1 s must-land bar every 30 s from
 *               25 s: a stack on every player.
 *   Corrosion   D8's ledger is the truth, the aura follows (rule 25): 1% (heroic 1.5%) of the reference row a second a
 *               stack; no cap but the technical ceiling (rule 48, logged). Never dispelled.
 *   Pools       2 s in a pool (3 yd, several players at once) washes every stack; each stack rises at the rim as a
 *               Corrosive Globule that goes for its washer. Heroic: 8 washes a pool, the glow shrinks a step a wash,
 *               then dark (emote 1, the void disc; tag 1034). Bots: a registry Soak a pool (count 5, MissedSoak Never,
 *               OneClaimPerBot, ClaimAt normal 3 / heroic 4, the tank 5, ClaimRank = washes left, NoClaimDuring the
 *               Blast; tag 1031). The tank's bot leads her to the best pool at its own rule (F71) and home after.
 *   Globules    kill order oldest first (P5, PublishAgeLadder); heroic: they swell from 7 s and burst at 10 s (20%
 *               and a stack of their kind on everyone; tag 1035).
 *   Hard mode   the instance's DATA_VOID_PULL: D8H's package through AkumaiFight (stack defs, the Void kit, refills).
 *
 * Rule 108: every floor shape is NoTelegraph behind Akumai::Tune::kDrawFloorMarkers until V's smoke answer. Every
 * firing logs one INFO line "blackfathom-deeps-build akumai <mechanic> hp=<pct> t=<s> ..."; `.dbtest bfd akumai
 * <mechanic>` fires one (blast, spit, cloud, bite), `stack <n>` adds stacks, `pools` and `state` print the fight.
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "AkumaiFight.h"
#include "AkumaiLogic.h"
#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicRegistry.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace Akumai;
using Akumai::kKey;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    // A registry shape that lives for the fight (a pool's Soak, a park): DwellSoaks' and PuddleField's whole fight.
    Milliseconds constexpr kWholeFight{ 4 * 3600 * 1000 };

    // V: the dark pool's disc (CDI 90927, the Zul'Gurub void disc; _visuals.py DISPLAY_DARK_POOL_DISC).
    uint32 constexpr kDisplayDarkPool = 90927;

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The Dire Maul hard mode health set (the Razorfen Kraul Charlga precedent): a summon's health by the script.
    void SetCreatureHealth(Creature* creature, uint32 health)
    {
        if (!creature || !health || !creature->IsAlive())
            return;
        creature->SetCreateHealth(health);
        creature->SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE, static_cast<float>(health));
        creature->UpdateMaxHealth();
        creature->SetHealth(creature->GetMaxHealth());
    }

    // A floor shape's marker (rule 108): drawn in `color` only once the smoke says the decal shows on this water.
    void FloorMarker(MechanicRef& ref, BossMechanics::Color color)
    {
        if (Tune::kDrawFloorMarkers)
            ref.Color(color);
        else
            ref.NoTelegraph();
    }
}

// Aku'mai 4829
struct boss_akumai_rework : public BossAI, public AkumaiRework::AkumaiFight
{
    explicit boss_akumai_rework(Creature* creature)
        : BossAI(creature, SLOT_AKUMAI), _arena(ArenaFor(SLOT_AKUMAI), LeashOptions(kKey)),
          _bounds(FloorBounds(SLOT_AKUMAI)), _bars(kLogDungeon, kKey), _washLedger(Tune::kPoolGraceMs),
          _numbers(NumbersFor(false))
    {
        ResetDefs(false);
    }

    // The AI of `boss` when it runs this script (lambdas keep the boss's guid only).
    static boss_akumai_rework* From(WorldObject const* ref, ObjectGuid boss)
    {
        if (!ref)
            return nullptr;
        Creature* creature = ObjectAccessor::GetCreature(*ref, boss);
        if (!creature || !creature->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_akumai_rework*>(creature->AI());
    }

    // FindAkumaiFight: the fight is live from her pull to the encounter's end.
    bool Live() const { return _engaged; }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup("reset", false);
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

        Cleanup("pull", false);     // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _numbers = NumbersFor(_heroic);
        _kit = KitSpells();
        ResetDefs(_heroic);
        _engaged = true;
        _blastAt = Tune::kBlastFirstMs;
        _spitAt = Tune::kSpitFirstMs;
        _cloudAt = Tune::kCloudFirstMs;
        _biteAt = _numbers.biteEveryMs;
        _tickAt = Tune::kStackTickMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_AKUMAI;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        // The hard mode (section 3.7): the instance decided at the slot's IN_PROGRESS (inside BossAI's engage).
        _hardMode = instance && instance->GetData(DATA_VOID_PULL) != 0;
        if (_hardMode)
        {
            _package = AkumaiRework::CreateAkumaiHardMode(*this);
            if (!_package)
                DungeonKit::LogMechanic(kLogDungeon, kKey, "void", "no-package");
        }
        RaisePools();
        Describe();
        SetPark(-1, "pull");
        Mechanic::NoteNextCastIn(me, _kit.blastBar, Ms(Tune::kBlastFirstMs));
        OnBossPull(me, kKey, _hardMode);
        Log("engage", Acore::StringFormat("heroic={} hardmode={} package={} who={} pools={} washes={}",
            _heroic ? 1 : 0, _hardMode ? 1 : 0, _package ? 1 : 0, who ? who->GetName() : "-", _pools.size(),
            _numbers.poolWashes));
        if (_package)
            _package->OnEngage(*this);
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_engaged)
            Log("evade", Acore::StringFormat("reason={} washes={} globules={} bursts={} dark={}", uint32(why),
                _washes, _globulesRaised, _bursts, _darkPools));
        Cleanup("evade", false);
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} blasts={} spits={} clouds={} bites={} "
            "washes={} stacks_washed={} globules={} bursts={} dark={} puddles={}", killer ? killer->GetName() : "none",
            _blasts, _spits, _clouds, _bites, _washes, _stacksWashed, _globulesRaised, _bursts, _darkPools,
            _puddlesMade));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death", true);
    }

    // The pools, the puddles and the globules are D8's (the SummonSet, rule 87): never zoned in by BossAI.
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            _summons.Remove(summon->GetGUID());
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_BLAST:
                _blastAt = _now;
                break;
            case ACTION_TEST_SPIT:
                _spitAt = _now;
                break;
            case ACTION_TEST_CLOUD:
                _cloudAt = _now;
                break;
            case ACTION_TEST_BITE:
                _biteAt = _now;
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_BLASTS:
                return _blasts;
            case DATA_TEST_SPITS:
                return _spits;
            case DATA_TEST_CLOUDS:
                return _clouds;
            case DATA_TEST_BITES:
                return _bites;
            case DATA_TEST_WASHES:
                return _washes;
            case DATA_TEST_GLOBULES_RAISED:
                return _globulesRaised;
            case DATA_TEST_GLOBULES_LIVE:
                return uint32(_globules.size());
            case DATA_TEST_BURSTS:
                return _bursts;
            case DATA_TEST_DARK_POOLS:
                return _darkPools;
            case DATA_TEST_PUDDLES:
                return uint32(_puddles.size());
            default:
                return 0;
        }
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The clock, the stacks, the pools, the globules, the puddles and the park move every tick, bar or not.
        _now += diff;
        UpdateLobs();
        UpdatePuddles();
        UpdateStacks();
        UpdatePools(diff);
        UpdateGlobules();
        UpdatePark(diff);
        if (_package)
            _package->OnUpdate(*this, diff);
        if (!_engaged)
            return;
        if (_laddersDirty)
            PublishLadders();

        // Instants: the Spit and the Bite never wait on a bar (the timers keep them 10 s from the Blast).
        if (_now >= _spitAt)
            DoSpit();
        if (_now >= _biteAt)
            TryBite();

        if (auto r = _bars.Check(me))      // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        if (_bars.Busy(me))
            return;
        if (Breathing())
            return;     // the breath holds her (no swing, no other cast; she faced the first cone at its start)
        if (_now >= _blastAt && StartBlast())
            return;
        if (_now >= _cloudAt && StartCloud())
            return;
        DoMeleeAttackIfReady();
    }

    // `.dbtest bfd akumai state`.
    std::string DescribeState() const
    {
        uint32 corrosion = 0;
        uint32 seep = 0;
        for (auto const& [guid, n] : _stacks[KindIndex(StackKind::Corrosion)])
            corrosion += n;
        for (auto const& [guid, n] : _stacks[KindIndex(StackKind::Seep)])
            seep += n;
        std::string pools;
        for (PoolRec const& p : _pools)
            pools += Acore::StringFormat("{}{}", pools.empty() ? "" : "/", p.dark ? std::string("dark")
                : std::to_string(p.left));
        std::string text = Acore::StringFormat("engaged={} heroic={} hard={} kit={} now={} | blast in {} spit in {} "
            "cloud in {} bite in {} breathing={} | pools={} park={} | stacks corrosion={} ({} players) seep={} ({}) | "
            "globules live={} raised={} bursts={} | puddles={} | washes={} washed={} blasts={} spits={} clouds={} "
            "bites={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _package ? 1 : 0, _kit.name, _now, Until(_blastAt),
            Until(_spitAt), Until(_cloudAt), Until(_biteAt), Breathing() ? 1 : 0, pools.empty() ? "-" : pools,
            _parkPool < 0 ? std::string("home") : std::to_string(_parkPool), corrosion,
            _stacks[KindIndex(StackKind::Corrosion)].size(), seep, _stacks[KindIndex(StackKind::Seep)].size(),
            _globules.size(), _globulesRaised, _bursts, _puddles.size(), _washes, _stacksWashed, _blasts, _spits,
            _clouds, _bites);
        if (_package)
            text += " | " + _package->Describe();
        return text;
    }

    // `.dbtest bfd akumai pools`.
    std::string DescribePools(WorldObject const* from) const
    {
        std::string text;
        for (std::size_t i = 0; i < _pools.size(); ++i)
        {
            PoolRec const& p = _pools[i];
            text += Acore::StringFormat("{}pool {} at ({:.1f}, {:.1f}, {:.1f}) left={} dark={} rank={} dist={:.1f}",
                text.empty() ? "" : "\n", i, p.at.GetPositionX(), p.at.GetPositionY(), p.at.GetPositionZ(), p.left,
                p.dark ? 1 : 0, PoolClaimRank(Limited(), p.dark ? 0 : p.left),
                from ? from->GetExactDist2d(p.at.GetPositionX(), p.at.GetPositionY()) : 0.f);
        }
        return text.empty() ? std::string("no pools (not engaged)") : text;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AkumaiFight (AkumaiFight.h): what D8 offers the hard mode package
    // ----------------------------------------------------------------------------------------------------------------
    Creature* Boss() override { return me; }
    InstanceScript* Instance() override { return instance; }
    bool Heroic() const override { return _heroic; }
    bool HardMode() const override { return _hardMode; }
    uint64 ClockMs() const override { return _now; }

    Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs, bool zoneInCombat) override
    {
        TempSummon* summon = me->SummonCreature(entry, at, despawnMs ? TEMPSUMMON_TIMED_DESPAWN
            : TEMPSUMMON_MANUAL_DESPAWN, despawnMs);
        if (!summon)
            return nullptr;
        _summons.Add(summon);
        if (zoneInCombat)
            summon->SetInCombatWithZone();
        return summon;
    }

    void Track(MechanicHandle handle) override
    {
        if (handle)
            _handles.push_back(handle);
    }

    void Log(char const* mechanic, std::string const& detail) override
    {
        LogFiring(me, kKey, mechanic, _now, detail);
    }

    std::vector<Player*> FightPlayers() override
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player))
                out.push_back(player);
        }
        return out;
    }

    AkumaiNumbers& Numbers() override { return _numbers; }

    uint32 RefFlatOn(Unit const* target, float pct) override
    {
        return DungeonKit::RefFlatOn(me, target, pct);
    }

    void Say(uint8 group, WorldObject const* target) override
    {
        Talk(group, target);
    }

    uint32 Stacks(Unit const* unit, StackKind kind) const override
    {
        if (!unit)
            return 0;
        auto const& ledger = _stacks[KindIndex(kind)];
        auto it = ledger.find(unit->GetGUID());
        return it == ledger.end() ? 0 : it->second;
    }

    uint32 AddStacks(Unit* unit, StackKind kind, int32 delta) override
    {
        Player* player = unit ? unit->ToPlayer() : nullptr;
        StackDef const& def = _defs[KindIndex(kind)];
        if (!player || !def.Set() || !CountsAsPlayer(player))
            return 0;
        StackChange const change = StacksAfter(Stacks(player, kind), delta);
        auto& ledger = _stacks[KindIndex(kind)];
        if (change.stacks)
            ledger[player->GetGUID()] = change.stacks;
        else
            ledger.erase(player->GetGUID());
        if (change.capped)
            Log("stack-ceiling", Acore::StringFormat("player={} kind={} ceiling={}", player->GetName(),
                uint32(kind), Tune::kStackCeiling));
        SyncAura(player, def.auraSpell, change.stacks);
        return change.stacks;
    }

    void SetStackDef(StackKind kind, StackDef const& def) override
    {
        StackDef const before = _defs[KindIndex(kind)];
        _defs[KindIndex(kind)] = def;
        if (!def.Set())
        {
            for (auto const& [guid, n] : _stacks[KindIndex(kind)])
                if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                    player->RemoveAurasDueToSpell(before.auraSpell);
            _stacks[KindIndex(kind)].clear();
        }
        Log("stack-def", Acore::StringFormat("kind={} aura={} tick={} pct={:.2f} globule={} wash={}/{}", uint32(kind),
            def.auraSpell, def.tickSpell, def.tickPct, def.globuleEntry, def.washAt, def.tankWashAt));
        if (_engaged)
            RegisterPoolSoaks("stack-def");     // the ClaimAt terms changed
    }

    StackDef const& StackDefOf(StackKind kind) const override { return _defs[KindIndex(kind)]; }

    void SetKit(KitSpells const& kit) override
    {
        _kit = kit;
        Log("kit", Acore::StringFormat("name={} stack={} school={}", kit.name ? kit.name : "-", uint32(kit.stack),
            uint32(kit.school)));
    }

    KitSpells const& Kit() const override { return _kit; }

    uint32 PoolCount() const override { return uint32(_pools.size()); }

    Position PoolSpot(uint32 index) const override
    {
        if (index < _pools.size())
            return _pools[index].at;
        Point3 const& p = kAkumaiPools[index % kAkumaiPools.size()];
        return Position(p.x, p.y, p.z, p.o);
    }

    uint32 WashesLeft(uint32 index) const override
    {
        return index < _pools.size() && Limited() && !_pools[index].dark ? _pools[index].left : 0;
    }

    bool PoolDark(uint32 index) const override
    {
        return index < _pools.size() && _pools[index].dark;
    }

    void RefillPool(uint32 index, uint32 washes, char const* why) override
    {
        if (index >= _pools.size())
            return;
        PoolRec& p = _pools[index];
        bool const wasDark = p.dark;
        p.left = washes;
        p.dark = Limited() && washes == 0;
        if (Creature* pool = ObjectAccessor::GetCreature(*me, p.stalker))
        {
            if (wasDark && !p.dark)
                pool->SetDisplayId(pool->GetNativeDisplayId());
            ShowGlow(p, pool);
        }
        if (p.soak)
            Mechanic::SetClaimRank(me, p.soak, PoolClaimRank(Limited(), p.dark ? 0 : p.left));
        Log("pool-refill", Acore::StringFormat("pool={} left={} was_dark={} why={}", index, p.left, wasDark ? 1 : 0,
            why ? why : "-"));
    }

    void RefreshDescriptors() override
    {
        Describe();
    }

    // `.dbtest bfd akumai stack <n>`: n Corrosion stacks on `player` (the GM's test of the tick, the wash and the
    // bots' rule).
    uint32 TestStacks(Player* player, uint32 n)
    {
        return _engaged && player ? AddStacks(player, StackKind::Corrosion, int32(n)) : 0;
    }

private:
    struct PoolRec
    {
        ObjectGuid stalker;
        Position at;
        uint32 left = 0;
        bool dark = false;
        float fullScale = 1.f;
        MechanicHandle soak;
    };

    struct GlobuleRec
    {
        ObjectGuid guid;
        StackKind kind = StackKind::Corrosion;
        uint32 born = 0;
        uint32 stage = 0;
        float baseScale = 1.f;
    };

    struct PuddleRec
    {
        ObjectGuid stalker;
        MechanicHandle zone;
        uint32 until = 0;           // 0: stays the fight
    };

    struct LobRec
    {
        Position at;
        uint32 launchAt = 0;
        uint32 landAt = 0;
        uint32 lobSpell = 0;
        bool puddle = false;
        PuddleSpec spec;            // R-1 Q7 A: the puddle of the kit it was thrown with
    };

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    bool Limited() const { return _numbers.poolWashes > 0; }
    bool Breathing() const { return _now < _breathUntil; }

    void ResetDefs(bool heroic)
    {
        _defs[KindIndex(StackKind::Corrosion)] = CorrosionDef(heroic);
        _defs[KindIndex(StackKind::Seep)] = StackDef();
    }

    // The aura follows the ledger up to its own cap (R-1-C n2: a ledger past it is not synced again every tick).
    void SyncAura(Player* player, uint32 aura, uint32 stacks)
    {
        if (!player || !aura || !player->IsAlive())
            return;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(aura);
        uint32 const want = ShownStacks(stacks, info ? info->StackAmount : 0);
        uint32 const shown = DungeonKit::Stacks(player, aura);
        if (shown != want)
            DungeonKit::AddStacks(player, aura, int32(want) - int32(shown), player);
    }

    uint32 TotalStacks(Player const* player) const
    {
        uint32 total = 0;
        for (std::size_t k = 0; k < kStackKinds; ++k)
            total += Stacks(player, StackKind(k));
        return total;
    }

    // Rule 17 everywhere: the tank row on the tank.
    void Hurts(MechanicRef& ref, float pct, uint8 school, uint32 spell)
    {
        ref.Damage(pct).TankDamage(pct).School(school).Spell(spell);
    }

    // A registry hit's stack (OnHit): the boss's guid only (the lambda outlives nothing).
    std::function<void(Unit*)> StackOnHit(StackKind kind)
    {
        return [boss = me->GetGUID(), kind](Unit* hit)
        {
            if (auto* ai = From(hit, boss))
                ai->AddStacks(hit, kind, 1);
        };
    }

    // ---- the descriptor and the kill order (P5) ------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;    // no interrupt, no dispel (the kick table: nothing; Corrosion is washed only)
        if (_package)
            _package->DescribeExtra(*this, d);
        Mechanic::Describe(me, std::move(d));
        // Describe replaces every row: the ladders write theirs again.
        _published.clear();
        _voidPublished.clear();
        PublishLadders();
    }

    void PublishLadders()
    {
        _laddersDirty = false;
        BlackfathomDeepsShared::AgeLadderSpec corrosive;
        corrosive.top = Tune::kLadderTop;
        corrosive.floor = Tune::kLadderFloor;
        BlackfathomDeepsShared::PublishAgeLadder(me, _ladder, _published, corrosive);
        BlackfathomDeepsShared::AgeLadderSpec voidSpec;
        voidSpec.top = Tune::kVoidLadderTop;
        voidSpec.floor = Tune::kVoidLadderFloor;
        BlackfathomDeepsShared::PublishAgeLadder(me, _voidLadder, _voidPublished, voidSpec);
    }

    BlackfathomDeepsShared::AgeLadder& LadderOf(StackKind kind)
    {
        return kind == StackKind::Seep ? _voidLadder : _ladder;
    }

    // ---- the bars (rule 86) --------------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_BLAST:
                if (r.Landed())
                {
                    // The breath: the cones were registered at the mark and resolve now; she holds her aim.
                    _breathUntil = _now + Tune::kBlastBreathMs;
                    me->SetFacingTo(_breathFacing);
                    me->CastSpell(me, _blastLook, true);
                    Log("blast-breath", Acore::StringFormat("facing={:.2f}", _breathFacing));
                }
                else
                    // The cones are the registry's and land anyway; a must-land bar is never cast twice.
                    Log("blast-bar-end", Acore::StringFormat("end={}", uint32(r.end)));
                return;
            case BAR_CLOUD:
                if (r.Landed())
                {
                    CloudLanded();
                    return;
                }
                if (r.retryMs)
                    _cloudAt = _now + r.retryMs;    // must land: again shortly
                return;
            default:
                return;
        }
    }

    // ---- Corrosive Blast -----------------------------------------------------------------------------------------

    // Rule 46 and 93: distinct players, the tank included, the unmarked first, at random.
    std::vector<Player*> PickMarks(uint32 count)
    {
        std::vector<Player*> players = FightPlayers();
        Acore::Containers::RandomShuffle(players);
        std::stable_partition(players.begin(), players.end(),
            [](Player const* p) { return !p->HasAura(SPELL_BLAST_MARK); });
        if (players.size() > count)
            players.resize(count);
        return players;
    }

    bool StartBlast()
    {
        std::vector<Player*> const marks = PickMarks(_numbers.blastMarks);
        if (marks.empty())
        {
            _blastAt = _now + Tune::kBarRetryMs;
            return false;
        }
        DungeonKit::BarSpec const spec{ .spell = _kit.blastBar, .tag = BAR_BLAST, .name = "blast",
            .retryMs = Tune::kBarRetryMs };
        if (_bars.Start(me, me, spec) != DungeonKit::BarStart::Started)
        {
            _blastAt = _now + DungeonKit::BarLatch::RetryMs(spec);
            return false;
        }
        _blastAt = NextDue(_blastAt, _numbers.blastEveryMs, _now);
        ++_blasts;
        _blastLook = _kit.blastLook;
        float const pass = BlastPassPct(_numbers.blastPct);
        std::string names;
        for (std::size_t i = 0; i < marks.size(); ++i)
        {
            Player* target = marks[i];
            float const facing = me->GetAngle(target->GetPositionX(), target->GetPositionY());
            if (i == 0)
                _breathFacing = facing;
            Talk(TEXT_BLAST_MARK, target);
            me->CastSpell(target, SPELL_BLAST_MARK, true);
            // F66: the cone is locked where the target stood at the mark, from where she stood.
            Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), facing);
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
                Tune::kBlastConeDeg, Tune::kBlastConeYd), Ms(Tune::kBlastMarkMs));
            ref.Persistent(Ms(Tune::kBlastBreathMs), Ms(Tune::kBlastTickMs));
            Hurts(ref, pass, _kit.school, _kit.blastHit);
            if (_numbers.blastWeakened)
                ref.WeakenedOncePerPlayer();
            ref.OnHit(StackOnHit(_kit.stack)).Within(_bounds).Tag(TAG_BLAST).NoCross();
            FloorMarker(ref, BossMechanics::Color::Red);
            Track(ref.Handle());
            names += Acore::StringFormat("{}{}{}", names.empty() ? "" : ",", target->GetName(),
                target == me->GetVictim() ? "(tank)" : "");
        }
        Mechanic::NoteNextCastIn(me, _kit.blastBar, Ms(_numbers.blastEveryMs));
        Log("blast", Acore::StringFormat("count={} marks={} pass_pct={:.1f} weakened={} kit={}", _blasts, names, pass,
            _numbers.blastWeakened ? 1 : 0, _kit.name));
        return true;
    }

    // ---- Corrosive Spit ------------------------------------------------------------------------------------------

    void DoSpit()
    {
        _spitAt = NextDue(_spitAt, _numbers.spitEveryMs, _now);
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        ++_spits;
        for (Player* player : players)
        {
            Position const at = player->GetPosition();
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSpitRadiusYd,
                Ms(Tune::kSpitWarnMs));
            Hurts(ref, _numbers.spitPct, _kit.school, _kit.spitHit);
            if (_numbers.spitWeakened)
                ref.Weakened();
            ref.OnHit(StackOnHit(_kit.stack)).Within(_bounds).Tag(TAG_SPIT);
            FloorMarker(ref, BossMechanics::Color::Red);
            Track(ref.Handle());
            LobRec lob;
            lob.at = at;
            lob.launchAt = _now + LobLaunchDelayMs(me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()));
            lob.landAt = _now + Tune::kSpitWarnMs;
            lob.lobSpell = _kit.spitLob;
            lob.puddle = _numbers.puddles;
            lob.spec = PuddleFor(_kit, _numbers.puddleLifeMs);
            _lobs.push_back(lob);
        }
        Mechanic::NoteNextCastIn(me, _kit.spitLob, Ms(_numbers.spitEveryMs));
        Log("spit", Acore::StringFormat("count={} players={} pct={:.0f} puddles={} kit={}", _spits, players.size(),
            _numbers.spitPct, _numbers.puddles ? 1 : 0, _kit.name));
    }

    // The globs in flight (launched to land as the warning ends) and the heroic puddles they leave.
    void UpdateLobs()
    {
        for (auto it = _lobs.begin(); it != _lobs.end();)
        {
            if (it->lobSpell && _now >= it->launchAt)
            {
                me->CastSpell(it->at.GetPositionX(), it->at.GetPositionY(), it->at.GetPositionZ(), it->lobSpell,
                    true);
                it->lobSpell = 0;
            }
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            if (it->puddle)
                AddPuddle(it->at, it->spec);
            it = _lobs.erase(it);
        }
    }

    // A landed glob's puddle, of the kit it was thrown with (R-1 Q7 A: a hard mode lob thrown before 50% stays a fading
    // Nature puddle when it lands after the Void kit swap).
    void AddPuddle(Position const& at, PuddleSpec const& spec)
    {
        if (!PuddleClearOfPools(at.GetPositionX(), at.GetPositionY(), kAkumaiPools))
        {
            Log("puddle-off-pool", Acore::StringFormat("at=({:.1f}, {:.1f})", at.GetPositionX(), at.GetPositionY()));
            return;
        }
        if (_puddles.size() >= Tune::kMaxPuddles)
        {
            if (!_puddleCapLogged)      // R-1-C n1: once a pull
                Log("puddle-capped", Acore::StringFormat("max={}", Tune::kMaxPuddles));
            _puddleCapLogged = true;
            return;
        }
        bool const stays = spec.stays;
        uint32 const lifeMs = spec.lifeMs;
        BossMechanics::Eligibility players;
        players.playersOnly = true;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kPuddleRadiusYd,
            Ms(Tune::kPuddleArmMs));
        ref.Persistent(stays ? kWholeFight : Ms(lifeMs), Ms(Tune::kPuddleTickMs));
        Hurts(ref, _numbers.puddlePct, spec.school, spec.hit);
        ref.Eligible(players).Within(_bounds).Tag(spec.tag);
        FloorMarker(ref, BossMechanics::Color::Red);
        PuddleRec rec;
        rec.zone = ref.Handle();
        rec.until = stays ? 0 : _now + Tune::kPuddleArmMs + lifeMs;
        if (TempSummon* stalker = me->SummonCreature(NPC_SPIT_PUDDLE, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetReactState(REACT_PASSIVE);
            if (spec.look)
                stalker->CastSpell(stalker, spec.look, true);
            _summons.Add(stalker);
            rec.stalker = stalker->GetGUID();
        }
        _puddles.push_back(rec);
        ++_puddlesMade;
        Log("puddle", Acore::StringFormat("at=({:.1f}, {:.1f}) live={} stays={} school={}", at.GetPositionX(),
            at.GetPositionY(), _puddles.size(), stays ? 1 : 0, uint32(spec.school)));
    }

    void UpdatePuddles()
    {
        for (auto it = _puddles.begin(); it != _puddles.end();)
        {
            if (!it->until || _now < it->until)
            {
                ++it;
                continue;
            }
            if (it->zone)
                Mechanic::Cancel(me, it->zone);
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, it->stalker))
                stalker->DespawnOrUnsummon();
            it = _puddles.erase(it);
        }
    }

    // ---- Corrosive Bite and Corrosive Cloud ----------------------------------------------------------------------

    void TryBite()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
        {
            _biteAt = _now + Tune::kBiteRetryMs;
            return;
        }
        _biteAt = NextDue(_biteAt, _numbers.biteEveryMs, _now);
        ++_bites;
        me->CastSpell(victim, _kit.biteLook, true);
        uint32 const stacks = AddStacks(victim, _kit.stack, 1);
        Log("bite", Acore::StringFormat("count={} victim={} stacks={} kit={}", _bites, victim->GetName(), stacks,
            _kit.name));
    }

    bool StartCloud()
    {
        DungeonKit::BarSpec const spec{ .spell = _kit.cloudBar, .tag = BAR_CLOUD, .name = "cloud",
            .retryMs = Tune::kBarRetryMs };
        if (_bars.Start(me, me, spec) != DungeonKit::BarStart::Started)
        {
            _cloudAt = _now + DungeonKit::BarLatch::RetryMs(spec);
            return false;
        }
        _cloudAt = NextDue(_cloudAt, _numbers.cloudEveryMs, _now);
        _cloudKind = _kit.stack;
        _cloudLook = _kit.cloudLook;
        Mechanic::NoteNextCastIn(me, _kit.cloudBar, Ms(_numbers.cloudEveryMs));
        return true;
    }

    void CloudLanded()
    {
        ++_clouds;
        me->CastSpell(me, _cloudLook, true);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
            if (AddStacks(player, _cloudKind, 1))
                ++hit;
        Log("cloud", Acore::StringFormat("count={} players={} kind={}", _clouds, hit, uint32(_cloudKind)));
    }

    // ---- the stacks: the tick and the aura (rule 25) -------------------------------------------------------------

    void UpdateStacks()
    {
        if (_now < _tickAt)
            return;
        _tickAt = NextDue(_tickAt, Tune::kStackTickMs, _now);
        PruneTracked();
        uint32 hits = 0;
        for (std::size_t k = 0; k < kStackKinds; ++k)
        {
            StackDef const& def = _defs[k];
            auto& ledger = _stacks[k];
            for (auto it = ledger.begin(); it != ledger.end();)
            {
                Player* player = ObjectAccessor::GetPlayer(*me, it->first);
                if (!player || !player->IsAlive() || player->GetMapId() != me->GetMapId())
                {
                    // A death or a leaver ends its stacks (a corpse keeps no ledger to come back to).
                    it = ledger.erase(it);
                    continue;
                }
                SyncAura(player, def.auraSpell, it->second);
                if (def.tickSpell && def.tickPct > 0.f && me->IsInCombatWith(player))
                {
                    int32 const amount = int32(DungeonKit::RefFlatOn(me, player, TickPct(def.tickPct, it->second)));
                    if (amount > 0)
                    {
                        me->CastCustomSpell(player, def.tickSpell, &amount, nullptr, nullptr, true);
                        ++hits;
                    }
                }
                ++it;
            }
        }
        ++_ticks;
        if (hits && _ticks % 10 == 1)
            Log("corrosion-tick", Acore::StringFormat("count={} players={}", _ticks, hits));
    }

    // R-1-C m3: the tracked handles the registry no longer holds (resolved, expired, canceled) leave the list on the
    // 1 s tick, so it holds only the live ones for the fight's Cleanup.
    void PruneTracked()
    {
        BossMechanics::Registry const* reg = BossMechanics::Registry::Get(me->GetMap());
        if (!reg)
        {
            _handles.clear();       // no registry on the map: nothing of ours is live
            return;
        }
        PruneHandles(_handles, [reg](MechanicHandle const& h) { return h && reg->Find(h.id) != nullptr; });
    }

    // ---- the Cleansing Pools -------------------------------------------------------------------------------------

    void RaisePools()
    {
        for (std::size_t i = 0; i < kAkumaiPools.size(); ++i)
        {
            Point3 const& spot = kAkumaiPools[i];
            PoolRec rec;
            rec.at = Position(spot.x, spot.y, spot.z, spot.o);
            rec.left = _numbers.poolWashes;
            if (TempSummon* pool = me->SummonCreature(NPC_CLEANSING_POOL, rec.at, TEMPSUMMON_MANUAL_DESPAWN))
            {
                pool->SetReactState(REACT_PASSIVE);
                rec.stalker = pool->GetGUID();
                rec.fullScale = pool->GetObjectScale();     // the template's scale: disc_scale(3)
                _summons.Add(pool);
            }
            else
                Log("pool-summon-failed", Acore::StringFormat("pool={}", i));
            _pools.push_back(rec);
        }
        RegisterPoolSoaks("pull");
    }

    // F70 (BM-B1): a bot claims a pool at its own stacks (one term a set kind, the tank's threshold its own).
    BossMechanics::BotCondition WashCondition() const
    {
        BossMechanics::BotCondition cond;
        for (StackDef const& def : _defs)
        {
            if (!def.Set())
                continue;
            if (!cond.Set())
                cond = BossMechanics::BotCondition::Stacks(def.auraSpell, def.washAt);
            else
                cond.Or(def.auraSpell, def.washAt);
            cond.Tank(def.tankWashAt);
        }
        return cond;
    }

    // One registry Soak a pool for the bots (the wash itself is D8's poll): several washers, never during a Blast,
    // the most water first, a dark pool closed (rank 0). Registered at the pull and when a stack def changes only.
    void RegisterPoolSoaks(char const* why)
    {
        BossMechanics::BotCondition const cond = WashCondition();
        for (std::size_t i = 0; i < _pools.size(); ++i)
        {
            PoolRec& p = _pools[i];
            if (p.soak)
                Mechanic::Cancel(me, p.soak);
            MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(p.at), Tune::kPoolRadiusYd,
                Tune::kPoolSoakCount, kWholeFight);
            ref.MissedSoak(BossMechanics::MissedSoakMode::Never).OneClaimPerBot().ClaimAt(cond)
                .ClaimRank(PoolClaimRank(Limited(), p.dark ? 0 : p.left)).NoClaimDuring(TAG_BLAST)
                .ZTolerance(Tune::kPoolZBandYd).Within(_bounds).Tag(TAG_POOL);
            FloorMarker(ref, BossMechanics::Color::Blue);
            p.soak = ref.Handle();
        }
        Log("pool-soaks", Acore::StringFormat("why={} pools={} terms={}", why, _pools.size(), cond.terms.size()));
    }

    void ShowGlow(PoolRec const& p, Creature* pool)
    {
        if (!pool || p.dark)
            return;
        pool->SetObjectScale(p.fullScale * PoolGlowFraction(p.left, _numbers.poolWashes));
    }

    // Every kPoolPollMs: who stands in a pool with stacks (DwellLedger; a step out past the grace restarts it).
    void UpdatePools(uint32 diff)
    {
        _poolPollMs += diff;
        if (_poolPollMs < Tune::kPoolPollMs)
            return;
        uint32 const step = _poolPollMs;
        _poolPollMs = 0;
        std::vector<std::pair<ObjectGuid, std::size_t>> done;
        for (Player* player : FightPlayers())
        {
            std::optional<std::size_t> const at = TotalStacks(player) ? PoolAt(player->GetPositionX(),
                player->GetPositionY(), player->GetPositionZ(), kAkumaiPools) : std::nullopt;
            bool const in = at && *at < _pools.size() && !_pools[*at].dark;
            uint32 const dwell = _washLedger.Tick(player->GetGUID().GetRawValue(), in, step);
            if (in && dwell >= Tune::kPoolDwellMs)
                done.emplace_back(player->GetGUID(), *at);
        }
        for (auto const& [guid, index] : done)
        {
            _washLedger.Reset(guid.GetRawValue());
            if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                Wash(player, index);
        }
    }

    void Wash(Player* player, std::size_t index)
    {
        PoolRec& p = _pools[index];
        if (p.dark)
            return;
        WashTake const take = TakeWash(Stacks(player, StackKind::Corrosion), Stacks(player, StackKind::Seep), p.left,
            Limited());
        if (!take.Total())
            return;
        AddStacks(player, StackKind::Seep, -int32(take.seep));
        AddStacks(player, StackKind::Corrosion, -int32(take.corrosion));
        ++_washes;
        _stacksWashed += take.Total();
        uint32 raised = 0;
        for (uint32 i = 0; i < take.seep; ++i)
            raised += RaiseGlobule(StackKind::Seep, player, p) ? 1 : 0;
        for (uint32 i = 0; i < take.corrosion; ++i)
            raised += RaiseGlobule(StackKind::Corrosion, player, p) ? 1 : 0;
        if (Limited())
        {
            p.left = WashesAfter(p.left, take.Total());
            if (p.soak)
                Mechanic::SetClaimRank(me, p.soak, PoolClaimRank(true, p.left));
            Creature* pool = ObjectAccessor::GetCreature(*me, p.stalker);
            if (p.left == 0)
                GoDark(index, pool);
            else
                ShowGlow(p, pool);
        }
        Log("wash", Acore::StringFormat("pool={} by={} tank={} bot={} corrosion={} seep={} raised={} left={} "
            "still={}", index, player->GetName(), player == me->GetVictim() ? 1 : 0, IsBotPlayer(player) ? 1 : 0,
            take.corrosion, take.seep, raised, Limited() ? std::to_string(p.left) : std::string("-"),
            TotalStacks(player)));
    }

    void GoDark(std::size_t index, Creature* pool)
    {
        PoolRec& p = _pools[index];
        p.dark = true;
        ++_darkPools;
        if (pool)
        {
            pool->SetDisplayId(kDisplayDarkPool);
            pool->SetObjectScale(p.fullScale);
        }
        Talk(TEXT_POOL_DARK);
        Log("pool-dark", Acore::StringFormat("pool={} tag={} dark={}", index, uint32(TAG_DARK_POOL), _darkPools));
    }

    // ---- the globules --------------------------------------------------------------------------------------------

    bool RaiseGlobule(StackKind kind, Player* washer, PoolRec const& pool)
    {
        StackDef const& def = _defs[KindIndex(kind)];
        if (!def.globuleEntry)
            return false;
        if (_globules.size() >= Tune::kMaxGlobules)
        {
            Log("globule-capped", Acore::StringFormat("max={} kind={}", Tune::kMaxGlobules, uint32(kind)));
            return false;
        }
        float const angle = frand(0.f, 2.f * float(M_PI));
        float const r = Tune::kPoolRadiusYd + Tune::kGlobuleRimYd;
        Position const at(pool.at.GetPositionX() + r * std::cos(angle), pool.at.GetPositionY() + r * std::sin(angle),
            pool.at.GetPositionZ(), angle + float(M_PI));
        TempSummon* globule = me->SummonCreature(def.globuleEntry, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        if (!globule)
            return false;
        _summons.Add(globule);
        if (def.globuleEntry == NPC_CORROSIVE_GLOBULE)
            SetCreatureHealth(globule, _numbers.globuleHealth);
        globule->SetInCombatWithZone();
        globule->AddThreat(washer, Tune::kGlobuleThreat);
        if (globule->IsAIEnabled)
            globule->AI()->AttackStart(washer);
        GlobuleRec rec;
        rec.guid = globule->GetGUID();
        rec.kind = kind;
        rec.born = _now;
        rec.baseScale = globule->GetObjectScale();
        _globules.push_back(rec);
        LadderOf(kind).Add(rec.guid.GetRawValue(), _now);
        _laddersDirty = true;
        ++_globulesRaised;
        return true;
    }

    // The dead ones leave the ladder; heroic: the swell from 7 s and the burst at 10 s.
    void UpdateGlobules()
    {
        for (auto it = _globules.begin(); it != _globules.end();)
        {
            Creature* globule = ObjectAccessor::GetCreature(*me, it->guid);
            if (!globule || !globule->IsAlive())
            {
                LadderOf(it->kind).Remove(it->guid.GetRawValue());
                _laddersDirty = true;
                it = _globules.erase(it);
                continue;
            }
            if (!_numbers.globulesBurst)
            {
                ++it;
                continue;
            }
            uint32 const stage = GlobuleStage(_now - it->born, _numbers.globuleBurstMs);
            if (stage == 3)
            {
                Burst(globule, *it);
                LadderOf(it->kind).Remove(it->guid.GetRawValue());
                _laddersDirty = true;
                it = _globules.erase(it);
                continue;
            }
            if (stage != it->stage)
            {
                it->stage = stage;
                globule->SetObjectScale(it->baseScale * (1.f + Tune::kGlobuleSwellStep * float(stage)));
            }
            ++it;
        }
    }

    // Heroic: a stack of its kind on every player and burstPct (unavoidable, no Weakened).
    void Burst(Creature* globule, GlobuleRec const& rec)
    {
        StackDef const& def = _defs[KindIndex(rec.kind)];
        GuidSet targets;
        std::vector<Player*> const players = FightPlayers();
        for (Player* player : players)
            targets.insert(player->GetGUID());
        if (!targets.empty() && def.burstSpell)
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = _numbers.burstPct;
            spec.tankPct = _numbers.burstPct;   // rule 17
            spec.school = def.burstSchool;
            spec.spellId = def.burstSpell;
            spec.weakened = false;
            spec.tag = TAG_BURST;
            Track(DungeonKit::RegistryHit(me, targets, spec));
        }
        for (Player* player : players)
            AddStacks(player, rec.kind, 1);
        globule->CastSpell(globule, SPELL_BURST_LOOK, true);
        globule->DespawnOrUnsummon(Milliseconds(500));
        ++_bursts;
        Log("burst", Acore::StringFormat("count={} kind={} players={} age={}", _bursts, uint32(rec.kind),
            players.size(), _now - rec.born));
    }

    // ---- the tank park (F71; rule 92: a park registers only when it moves) ---------------------------------------

    bool TankWantsWash(Player const* tank) const
    {
        for (std::size_t k = 0; k < kStackKinds; ++k)
        {
            StackDef const& def = _defs[k];
            if (def.Set() && def.tankWashAt && Stacks(tank, StackKind(k)) >= def.tankWashAt)
                return true;
        }
        return false;
    }

    int32 BestParkPool() const
    {
        std::array<PoolChoice, 4> choices{};
        for (std::size_t i = 0; i < choices.size(); ++i)
        {
            if (i >= _pools.size())
            {
                choices[i].dark = true;
                continue;
            }
            choices[i].left = _pools[i].left;
            choices[i].dark = _pools[i].dark;
            choices[i].distYd = me->GetExactDist2d(_pools[i].at.GetPositionX(), _pools[i].at.GetPositionY());
        }
        std::optional<std::size_t> const best = BestPool(choices, Limited());
        return best ? int32(*best) : -1;
    }

    void UpdatePark(uint32 diff)
    {
        _parkCheckMs += diff;
        if (_parkCheckMs < Tune::kParkCheckMs)
            return;
        _parkCheckMs = 0;
        Unit* victim = me->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        int32 want = _parkPool;
        if (!tank)
            want = -1;
        else if (_parkPool < 0)
            want = TankWantsWash(tank) ? BestParkPool() : -1;
        else if (!TotalStacks(tank))
            want = -1;      // washed: home
        else if (_pools[_parkPool].dark)
            want = TankWantsWash(tank) ? BestParkPool() : -1;
        if (want != _parkPool || !_park)
            SetPark(want, tank ? tank->GetName().c_str() : "-");
    }

    void SetPark(int32 pool, char const* why)
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _parkPool = pool;
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        Position spot(kAkumaiTankSpot.x, kAkumaiTankSpot.y, kAkumaiTankSpot.z, kAkumaiTankSpot.o);
        float radius = Tune::kHomeParkYd;
        if (pool >= 0 && std::size_t(pool) < _pools.size())
        {
            spot = _pools[pool].at;
            radius = Tune::kPoolRadiusYd;
        }
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(spot), radius, kWholeFight);
        ref.ParkTogether(me);
        if (pool < 0)
            ref.ParkClear();    // home: out of every lasting hazard (the heroic puddles)
        ref.NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        Log("park", Acore::StringFormat("to={} at=({:.1f}, {:.1f}) r={:.1f} why={} tag={}", pool < 0
            ? std::string("home") : "pool" + std::to_string(pool), spot.GetPositionX(), spot.GetPositionY(), radius,
            why ? why : "-", uint32(TAG_PARK)));
    }

    // RB-1: everything of the pull in one place: the package (OnEnd first, while the fight still answers), the bars,
    // the registry handles, the pools and their Soaks, the park, the globules, the puddles, the lobs, the stacks on
    // the players, the clocks and the counters.
    void Cleanup(char const* why, bool won)
    {
        bool const was = _engaged;
        if (_package)
        {
            _package->OnEnd(*this, won);
            _package.reset();
        }
        _hardMode = false;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        for (MechanicHandle const& h : _handles)
            if (h)
                Mechanic::Cancel(me, h);
        _handles.clear();
        _puddleCapLogged = false;
        for (PoolRec const& p : _pools)
            if (p.soak)
                Mechanic::Cancel(me, p.soak);
        _pools.clear();
        for (PuddleRec const& p : _puddles)
            if (p.zone)
                Mechanic::Cancel(me, p.zone);
        _puddles.clear();
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _parkPool = -1;
        _lobs.clear();
        _summons.DespawnAll(me);
        _globules.clear();
        _ladder.Clear();
        _voidLadder.Clear();
        _published.clear();
        _voidPublished.clear();
        _laddersDirty = false;
        _washLedger.Clear();
        for (std::size_t k = 0; k < kStackKinds; ++k)
        {
            for (auto const& [guid, n] : _stacks[k])
                if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                    player->RemoveAurasDueToSpell(_defs[k].auraSpell);
            _stacks[k].clear();
        }
        ResetDefs(_heroic);
        _kit = KitSpells();
        _numbers = NumbersFor(_heroic);
        _engaged = false;
        _now = 0;
        _blastAt = _spitAt = _cloudAt = _biteAt = _tickAt = 0;
        _breathUntil = 0;
        _breathFacing = 0.f;
        _poolPollMs = 0;
        _parkCheckMs = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", Acore::StringFormat("why={} won={} washes={} "
                "globules={} bursts={} dark={}", why, won ? 1 : 0, _washes, _globulesRaised, _bursts, _darkPools));
        _blasts = _spits = _clouds = _bites = _washes = _stacksWashed = 0;
        _globulesRaised = _bursts = _darkPools = _puddlesMade = _ticks = 0;
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::BarLatch _bars;
    BlackfathomDeepsShared::DwellLedger _washLedger;
    BlackfathomDeepsShared::SummonSet _summons;
    BlackfathomDeepsShared::AgeLadder _ladder;
    BlackfathomDeepsShared::AgeLadder _voidLadder;
    std::vector<uint64> _published;
    std::vector<uint64> _voidPublished;
    std::unique_ptr<AkumaiRework::AkumaiHardMode> _package;
    std::vector<MechanicHandle> _handles;
    AkumaiNumbers _numbers;
    KitSpells _kit;
    std::array<StackDef, kStackKinds> _defs{};
    std::array<std::map<ObjectGuid, uint32>, kStackKinds> _stacks;
    std::vector<PoolRec> _pools;
    std::vector<GlobuleRec> _globules;
    std::vector<PuddleRec> _puddles;
    std::vector<LobRec> _lobs;
    MechanicHandle _park;
    int32 _parkPool = -1;           // -1: home (the tank spot)
    StackKind _cloudKind = StackKind::Corrosion;
    uint32 _cloudLook = SPELL_CLOUD_LOOK;
    uint32 _blastLook = SPELL_BLAST_LOOK;
    bool _heroic = false;
    bool _hardMode = false;
    bool _engaged = false;
    bool _laddersDirty = false;
    bool _puddleCapLogged = false;  // R-1-C n1: "puddle-capped" once a pull
    uint32 _now = 0;                // ms since the pull: every timer of the fight
    uint32 _blastAt = 0;
    uint32 _spitAt = 0;
    uint32 _cloudAt = 0;
    uint32 _biteAt = 0;
    uint32 _tickAt = 0;
    uint32 _breathUntil = 0;
    float _breathFacing = 0.f;
    uint32 _poolPollMs = 0;
    uint32 _parkCheckMs = 0;
    uint32 _blasts = 0;
    uint32 _spits = 0;
    uint32 _clouds = 0;
    uint32 _bites = 0;
    uint32 _washes = 0;
    uint32 _stacksWashed = 0;
    uint32 _globulesRaised = 0;
    uint32 _bursts = 0;
    uint32 _darkPools = 0;
    uint32 _puddlesMade = 0;
    uint32 _ticks = 0;
};

// Corrosive Globule 301951: risen from a pool with its washer's threat; slow, melee only (the burst is the boss's).
struct npc_corrosive_globule_rework : public ScriptedAI
{
    explicit npc_corrosive_globule_rework(Creature* creature) : ScriptedAI(creature) { }

    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        me->DespawnOrUnsummon();    // its fight is over (nobody left, or the boss reset)
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: adds too, before UpdateVictim
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd akumai <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_akumai_rework* AkumaiAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_AKUMAI);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_akumai_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Aku'mai does not run boss_akumai_rework.");
        return ai;
    }

    boss_akumai_rework* EngagedAI(ChatHandler* handler)
    {
        boss_akumai_rework* ai = AkumaiAI(handler);
        if (ai && !ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Aku'mai is not in combat: pull her first.");
            return nullptr;
        }
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_akumai_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        ai->DoAction(action);
        handler->PSendSysMessage("akumai {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_AKUMAI, SLOT_AKUMAI);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_akumai_rework* ai = AkumaiAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("akumai: {}", ai->DescribeState());
        return true;
    }

    bool HandlePools(ChatHandler* handler)
    {
        boss_akumai_rework* ai = AkumaiAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("akumai pools:\n{}", ai->DescribePools(handler->GetPlayer()));
        return true;
    }

    // `stack <n>`: n Corrosion stacks on the selected player (or the GM's own target self).
    bool HandleStack(ChatHandler* handler, Optional<uint32> count)
    {
        boss_akumai_rework* ai = EngagedAI(handler);
        if (!ai)
            return false;
        Player* player = handler->getSelectedPlayerOrSelf();
        uint32 const stacks = ai->TestStacks(player, count.value_or(1));
        handler->PSendSysMessage("akumai stack: {} has {} Corrosion.", player ? player->GetName() : "-", stacks);
        return true;
    }

    bool HandleBlast(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BLAST, "blast"); }
    bool HandleSpit(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPIT, "spit"); }
    bool HandleCloud(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CLOUD, "cloud"); }
    bool HandleBite(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BITE, "bite"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "pools", HandlePools, SEC_GAMEMASTER, Console::No },
            { "stack", HandleStack, SEC_GAMEMASTER, Console::No },
            { "blast", HandleBlast, SEC_GAMEMASTER, Console::No },
            { "spit",  HandleSpit,  SEC_GAMEMASTER, Console::No },
            { "cloud", HandleCloud, SEC_GAMEMASTER, Console::No },
            { "bite",  HandleBite,  SEC_GAMEMASTER, Console::No },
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
    RegisterDungeonReworkCreatureAI(npc_corrosive_globule_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
