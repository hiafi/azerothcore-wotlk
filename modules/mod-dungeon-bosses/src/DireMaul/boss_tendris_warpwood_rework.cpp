/*
 * mod-dungeon-bosses, Dire Maul D5: Tendris Warpwood (11489), "The Ancients Rise" (hub rulings 35-39). Build spec
 * docs/dungeons/dire-maul-2-west.md "Tendris Warpwood" (TW1-TW7, Build spec 174-227); handoff section 3.5 D5 digest,
 * 3.6, 3.8 (his hall, NAVMESH West 1), section 7 #11 (the seven stock Ironbark Protectors leave his formation: this
 * WP's rev), section 10. Bound by apps/dbc-tools source/npcs/dire_maul/tendris_warpwood.py (SmartAI off; this WP's
 * rev drops his four SmartAI rows: Trample 5568, Grasping Vines 22924, Entangle 22994 and the aggro say). Pure rules:
 * TendrisLogic.h.
 *
 *   TW1 Ancients, Rise at the pull, then every 20 s (heroic: as each Trample lands, R19 B, user 2026-12-08, CLEAR1):
 *       a 2 s marker and an emote (the first bed is called by his stock aggro yell), then 3 Warpwood Saplings
 *       (301655, 3,000 / 5,000, rooted) break out within 6 yd of a point 15 to 25 yd from him. A Sapling alive
 *       after 15 s (heroic 12 s) hardens into an Ironbark Protector (301656, 25,000 / 45,000, melee and TW6).
 *       Heroic: one more Sapling and 1.5 yd wider each bed, no design cap.
 *   TW2 Trample at 8 s, then every 12 s: a 3 s bar, he stands still, then 12 yd round him takes 60% (heroic 90%),
 *       the tank included. Every Sapling inside dies at once; a Protector is not harmed (heroic: it loses half its
 *       health).
 *   TW3 Grasping Vines before every second Trample: a 2 s kickable bar (yell line 3). Landed: everyone within 15 yd
 *       takes 30% (heroic 50%) and a 3 s root (ruling 37), and his Trample starts at once.
 *   TW4 Entangle at 10 s, then every 15 s: 4 yd eruptions under two random players (the tank included), 2 s warning,
 *       50% (heroic 70%) Nature, and anyone caught is pulled to his feet. No root.
 *   TW5 heroic Seeds on the Wind: every Sapling a Trample kills throws a seed 15 yd outward; a seed sprouts into a new
 *       Sapling after 10 s unless a player (never the tank) stands on it for 2 s, which bursts it for 15% to them.
 *       Heroic Saplings take 90% less damage from players (No Other Tool).
 *   TW6 the Protector's Trample: a 2 s bar every 10 s, 8 yd round it, 40% (heroic 60%).
 *   TW7 his stock melee and the Protectors' melee.
 *
 * Boss data: the kill order (a Protector, then a Sapling outside his next Trample on normal, then him; heroic Saplings
 * are ignored), the interrupt list (Grasping Vines), the tank spot (within 6 yd of the newest bed's center until a
 * Trample starts: BM Park, re-registered per bed, canceled at the cast), the heroic seeds (one-seat dwell Soaks, the
 * tank excluded). Every firing logs one INFO line "dire-maul-build tendris <mechanic> ... hp=<pct> t=<s>";
 * `.dbtest diremaul tendris info|state|bed|trample|vines|entangle|grow` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock).
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was four SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitSoaks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "TendrisLogic.h"
#include "ThreatManager.h"
#include <algorithm>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulTendris;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "tendris";
    uint8 constexpr kSchoolPhysical = 0;    // SPELL_SCHOOL_NORMAL
    uint8 constexpr kSchoolNature = 3;      // SPELL_SCHOOL_NATURE
    uint8 constexpr kKickVines = 3;         // the interrupt list's only entry

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    float Rand01()
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return std::uniform_real_distribution<float>(0.f, 1.f)(rng) * 0.999999f;
    }

    // The vmap floor under (x, y) inside his hall's z band (rule 51), else the DB floor.
    float FloorZ(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kFloorZ + 3.f, true, 6.f);
        return z >= kRoomZMin && z <= kRoomZMax ? z : kFloorZ;
    }

    // What the heroic seeds' dwell Soaks report (queued: RB-64, the destruction runs in the boss's next UpdateAI).
    struct SeedEvent
    {
        enum class Kind : uint8
        {
            Stamped,
            Sprouted,
            Lost,
        };

        Kind kind = Kind::Lost;
        ObjectGuid seed;
        ObjectGuid taker;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
// Warpwood Sapling (301655): rooted and harmless; Tendris grows, tramples and despawns it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_warpwood_sapling : public ScriptedAI
{
    explicit npc_dm_warpwood_sapling(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Ironbark Protector (301656, not the stock 11459): melee; Tendris drives its Trample (TW6) and despawns it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_warpwood_protector : public ScriptedAI
{
    explicit npc_dm_warpwood_protector(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override { }

    // Nobody left to fight: it was part of a pull that is over (Tendris despawns the rest).
    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        me->DespawnOrUnsummon();
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
        if (!UpdateVictim())
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }
};

struct boss_tendris_warpwood_rework : public BossAI
{
private:
    struct PendingBed
    {
        uint32 index = 0;
        Vec2 center;
        float radius = 0.f;
        uint32 saplings = 0;
        uint64 breakAt = 0;
    };

    struct SaplingRec
    {
        ObjectGuid guid;
        uint64 bornMs = 0;
        uint32 bed = 0;
        Vec2 at;
        bool sprouted = false;
        uint32 scaleStep = 0;
    };

    struct ProtectorRec
    {
        ObjectGuid guid;
        uint64 nextMs = 0;
        uint64 landAt = 0;
        MechanicHandle zone;
    };

    struct SeedRec
    {
        ObjectGuid guid;
        Vec2 at;
    };

public:
    explicit boss_tendris_warpwood_rework(Creature* creature)
        : BossAI(creature, BOSS_TENDRIS), _arena(TendrisArena(), LeashOptions(kKey)),
          _seedEvents(std::make_shared<std::vector<SeedEvent>>()), _pulls(std::make_shared<std::vector<ObjectGuid>>())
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
        _heroic = IsHeroicMap(me);
        _bounds = BoundsOf(TendrisArena());
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_TENDRIS;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);

        _bedDue = Tune::kBedFirstMs;
        _trampleDue = Tune::kTrampleFirstMs;
        _entangleDue = Tune::kEntangleFirstMs;
        Talk(YELL_AGGRO);   // stock line 0: it calls the first bed
        OnBossPull(me, kKey);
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
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("beds={} saplings={} trampled={} by-hand={} grown={} tramples={} vines={} "
            "kicked={} entangles={} seeds={} stamped={} sprouted={} killer={}", _beds, _saplingsSpawned, _trampled,
            _byHand, _grown, _trampleNumber, _vinesLanded, _vinesKicked, _entangles, _seedsThrown, _stamped,
            _sprouted, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    // The Saplings and Protectors are his to zone into combat; the seeds are scenery under a Soak.
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        if (me->IsEngaged() && (summon->GetEntry() == NPC_SAPLING || summon->GetEntry() == NPC_PROTECTOR))
            DoZoneInCombat(summon);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody in it for 10 s: evading

        _seeds.Update(me, diff);
        HandleSeedEvents();
        HandlePulls();
        UpdateBed();
        UpdateSaplings();
        UpdateProtectors();
        UpdateTrample();
        UpdateEntangle();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // A Trample or Vines bar finished.
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (spell && spell->Id == SPELL_VINES_CAST && _vinesCasting)
        {
            _vinesCasting = false;
            LandVines();
        }
    }

    // Rule 15: a kicked Vines ends its hold (the Trample keeps its own time); a lost Trample bar cancels its circle.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell)
            return;
        if (spell->Id == SPELL_VINES_CAST && _vinesCasting)
        {
            _vinesCasting = false;
            ++_vinesKicked;
            Log("vines-kicked", Acore::StringFormat("n={} trample-due={}s", _vinesKicked,
                _trampleDue > _clockMs ? (_trampleDue - _clockMs) / 1000 : 0));
        }
        else if (spell->Id == SPELL_TRAMPLE_CAST && _trampleLandAt)
        {
            _trampleLandAt = 0;
            if (_trampleZone)
                Mechanic::Cancel(me, _trampleZone);
            _trampleZone = MechanicHandle();
            _trampleNow = true;     // try again at once (rule 15: a refusal retries in 1 s)
            Log("trample-lost", "the bar ended early");
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW1 Ancients, Rise
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBed()
    {
        if (_pendingBed && _clockMs >= _pendingBed->breakAt)
        {
            PendingBed const bed = *_pendingBed;
            _pendingBed.reset();
            BreakBed(bed);
        }
        if (_clockMs >= _bedDue && !_pendingBed)
        {
            StartBed();
            _bedDue = NextBedDue(_heroic, _bedDue, _clockMs);
        }
    }

    void StartBed()
    {
        uint32 const index = _beds++;
        BedSize const size = BedSizeOf(_heroic, index);
        if (size.ceilingHit && !_bedCeilingLogged)
        {
            _bedCeilingLogged = true;
            Log("bed-ceiling", Acore::StringFormat("saplings={} radius={:.1f} (rule 48: technical ceiling)",
                size.saplings, size.radius));
        }
        BedCenter const center = PickBedCenter(Rand01, DungeonKit::PlaneOf(me), size.radius);
        float const z = FloorZ(me, center.at);
        if (index)
            Talk(EMOTE_BED);
        MechanicRef marker = Mechanic::Circle(me, BossMechanics::Anchor(Position(center.at.x, center.at.y, z)),
            size.radius, Ms(Tune::kBedMarkerMs));
        marker.Decoy().Color(BossMechanics::Color::Green).Tag(kTagBedMarker);
        _pendingBed = PendingBed{ index, center.at, size.radius, size.saplings, _clockMs + Tune::kBedMarkerMs };
        _newestBed = index;
        _newestCenter = center.at;
        if (!_trampleLandAt)
            Park(center.at);
        Log("bed", Acore::StringFormat("n={} at=({:.1f}, {:.1f}) pick={} saplings={} radius={:.1f} from-him={:.1f}",
            index + 1, center.at.x, center.at.y, BedPickName(center.pick), size.saplings, size.radius,
            DungeonKit::Distance(center.at, DungeonKit::PlaneOf(me))));
    }

    void BreakBed(PendingBed const& bed)
    {
        std::vector<Vec2> const spots = SaplingSpots(Rand01, bed.center, bed.radius, bed.saplings);
        uint32 made = 0;
        for (Vec2 const& at : spots)
            if (SummonSapling(at, bed.index, false))
                ++made;
        Log("bed-break", Acore::StringFormat("n={} saplings={} of {}", bed.index + 1, made, bed.saplings));
    }

    // One Sapling at `at` (a bed's or a sprouted seed's), under the live adds' ceiling (rule 48).
    bool SummonSapling(Vec2 at, uint32 bed, bool sprouted)
    {
        if (_saplings.size() + _protectors.size() >= Tune::kLiveAddsCeiling)
        {
            if (!_addsCeilingLogged)
            {
                _addsCeilingLogged = true;
                Log("adds-ceiling", Acore::StringFormat("live={} (rule 48: technical ceiling)",
                    Tune::kLiveAddsCeiling));
            }
            return false;
        }
        DungeonKit::WaveSpec spec;
        spec.entry = NPC_SAPLING;
        spec.health = Tune::kSaplingHealth(_heroic);
        spec.type = TEMPSUMMON_MANUAL_DESPAWN;
        spec.passive = true;
        std::vector<Creature*> const made = DungeonKit::SummonWave(me, spec,
            { Position(at.x, at.y, FloorZ(me, at), DungeonKit::BearingTo(at, DungeonKit::PlaneOf(me))) }, summons);
        if (made.empty())
            return false;
        Creature* sapling = made.front();
        sapling->SetObjectScale(Tune::kSaplingScaleFrom);
        sapling->CastSpell(sapling, SPELL_BED_LOOK, true);
        sapling->CastSpell(sapling, SPELL_SAPLING_GROWTH, true);
        if (Aura* growth = sapling->GetAura(SPELL_SAPLING_GROWTH))
        {
            growth->SetMaxDuration(int32(Tune::kGrowMs(_heroic)));
            growth->SetDuration(int32(Tune::kGrowMs(_heroic)));
        }
        if (_heroic)
            sapling->CastSpell(sapling, SPELL_SAPLING_BARK, true);
        _saplings.push_back({ sapling->GetGUID(), _clockMs, bed, at, sprouted, 0 });
        ++_saplingsSpawned;
        return true;
    }

    // Growth, hand kills and the hardening into Protectors.
    void UpdateSaplings()
    {
        uint32 grew = 0;
        for (auto it = _saplings.begin(); it != _saplings.end();)
        {
            Creature* sapling = ObjectAccessor::GetCreature(*me, it->guid);
            if (!sapling || !sapling->IsAlive())
            {
                ++_byHand;      // a Trample kill leaves the list before the corpse is seen
                if (sapling)
                    sapling->DespawnOrUnsummon(Milliseconds(2000));
                it = _saplings.erase(it);
                continue;
            }
            uint32 const age = uint32(std::min<uint64>(_clockMs - it->bornMs, 0xFFFFFFFFu));
            uint32 const growMs = Tune::kGrowMs(_heroic);
            if (age >= growMs)
            {
                Position const at = sapling->GetPosition();
                sapling->DespawnOrUnsummon();
                it = _saplings.erase(it);
                if (Harden(at))
                    ++grew;
                continue;
            }
            uint32 const step = age / Tune::kGrowStepMs;
            if (step != it->scaleStep)
            {
                it->scaleStep = step;
                sapling->SetObjectScale(SaplingScale(age, growMs));
            }
            ++it;
        }
        if (grew)
        {
            Talk(EMOTE_GROWS);
            Log("grow", Acore::StringFormat("protectors={} live={}", grew, _protectors.size()));
        }
    }

    bool Harden(Position const& at)
    {
        DungeonKit::WaveSpec spec;
        spec.entry = NPC_PROTECTOR;
        spec.health = Tune::kProtectorHealth(_heroic);
        spec.type = TEMPSUMMON_MANUAL_DESPAWN;
        std::vector<Creature*> const made = DungeonKit::SummonWave(me, spec, { at }, summons);
        if (made.empty())
            return false;
        Creature* protector = made.front();
        protector->CastSpell(protector, SPELL_BED_LOOK, true);
        if (Unit* tank = me->GetVictim())
            protector->AI()->AttackStart(tank);     // rule 19: the tank first
        _protectors.push_back({ protector->GetGUID(), _clockMs + Tune::kProtTrampleFirstMs, 0, MechanicHandle() });
        ++_grown;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The tank spot: Park on the newest bed (F39)
    // ----------------------------------------------------------------------------------------------------------------

    void Park(Vec2 center)
    {
        CancelPark();
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Position(center.x, center.y,
            FloorZ(me, center))), Tune::kParkRadiusYd, Ms(Tune::kParkLifeMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(kTagBedPark);
        _park = ref.Handle();
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = MechanicHandle();
    }

    bool NewestBedLives() const
    {
        for (SaplingRec const& s : _saplings)
            if (s.bed == _newestBed && !s.sprouted)
                return true;
        return _pendingBed.has_value();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW2 Trample and TW3 Grasping Vines
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateTrample()
    {
        if (_trampleLandAt && _clockMs >= _trampleLandAt)
            LandTrample();
        if (_trampleLandAt || _vinesCasting || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        uint32 const next = _trampleNumber + 1;
        if (VinesBefore(next) && _vinesFor != next && _clockMs >= VinesStartFor(_trampleDue)
            && _clockMs < _trampleDue && _clockMs >= _vinesRetryAt)
        {
            StartVines(next);
            return;
        }
        if ((_trampleNow || _clockMs >= _trampleDue) && _clockMs >= _trampleRetryAt)
            StartTrample();
    }

    bool StartTrample()
    {
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_TRAMPLE_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            _trampleRetryAt = _clockMs + Tune::kRetryMs;    // rule 15
            Log("trample-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        bool const early = _trampleNow;
        _trampleNow = false;
        ++_trampleNumber;
        CancelPark();       // the tank steps out with everyone else
        float const pct = Tune::kTramplePct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kTrampleRadiusYd,
            Ms(Tune::kTrampleCastMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_TRAMPLE_HIT)
            .Color(BossMechanics::Color::Red).Within(_bounds).Tag(kTagTrample);
        _trampleZone = ref.Handle();
        _trampleLandAt = _clockMs + Tune::kTrampleCastMs;
        _trampleDue = NextDue(_trampleDue, Tune::kTrampleEveryMs, _clockMs);
        Log("trample", Acore::StringFormat("n={} pct={:.0f} early={} bed-dist={:.1f}", _trampleNumber, pct,
            early ? 1 : 0, DungeonKit::Distance(_newestCenter, DungeonKit::PlaneOf(me))));
        return true;
    }

    // The circle lands (the registry hits the players): the Saplings inside die, heroic seeds fly and heroic
    // Protectors inside lose half their health.
    void LandTrample()
    {
        _trampleLandAt = 0;
        _trampleZone = MechanicHandle();
        me->CastSpell(me, SPELL_TRAMPLE_LOOK, true);
        Vec2 const boss = DungeonKit::PlaneOf(me);
        std::vector<Vec2> killedAt;
        for (auto it = _saplings.begin(); it != _saplings.end();)
        {
            Creature* sapling = ObjectAccessor::GetCreature(*me, it->guid);
            if (sapling && sapling->IsAlive() && InTrample(boss, DungeonKit::PlaneOf(sapling)))
            {
                killedAt.push_back(DungeonKit::PlaneOf(sapling));
                Unit::Kill(me, sapling);
                sapling->DespawnOrUnsummon(Milliseconds(2000));
                it = _saplings.erase(it);
                continue;
            }
            ++it;
        }
        _trampled += uint32(killedAt.size());
        uint32 crushed = 0;
        if (_heroic)
        {
            for (Vec2 const& at : killedAt)
                ThrowSeed(at);
            for (ProtectorRec const& rec : _protectors)
            {
                Creature* protector = ObjectAccessor::GetCreature(*me, rec.guid);
                if (!protector || !protector->IsAlive() || !InTrample(boss, DungeonKit::PlaneOf(protector)))
                    continue;
                uint32 const cut = std::max<uint32>(1u, uint32(protector->CountPctFromMaxHealth(
                    Tune::kTrampleProtectorCutPct)));
                Unit::DealDamage(me, protector, cut, nullptr, DIRECT_DAMAGE, SPELL_SCHOOL_MASK_NORMAL, nullptr, false);
                ++crushed;
            }
        }
        if (BedFollowsTrample(_heroic))
        {
            _bedDue = _clockMs;     // R19 B: heroic lays the next bed now (it parks the tank on it)
            UpdateBed();            // a bed still breaking (never at the 12 s beat) lays it on the tick it breaks
        }
        if (!_park && NewestBedLives())
            Park(_newestCenter);
        Log("trample-land", Acore::StringFormat("n={} saplings-killed={} protectors-cut={} seeds-live={}",
            _trampleNumber, killedAt.size(), crushed, _seedRecs.size()));
    }

    void StartVines(uint32 trampleNumber)
    {
        me->StopMoving();
        SpellCastResult const result = me->CastSpell(me, SPELL_VINES_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            _vinesRetryAt = _clockMs + Tune::kRetryMs;  // rule 15; given up once the Trample is due
            Log("vines-refused", Acore::StringFormat("result={}", uint32(result)));
            return;
        }
        _vinesFor = trampleNumber;
        _vinesCasting = true;
        Talk(YELL_VINES);
        Log("vines", Acore::StringFormat("before-trample={}", trampleNumber));
    }

    // Landed: everyone within 15 yd (the tank included) takes the hit and the 3 s root; the Trample starts at once.
    void LandVines()
    {
        GuidSet targets;
        for (Player* player : FightPlayers())
            if (DungeonKit::Distance(DungeonKit::PlaneOf(player), DungeonKit::PlaneOf(me)) <= Tune::kVinesRadiusYd)
                targets.insert(player->GetGUID());
        float const pct = Tune::kVinesPct(_heroic);
        if (!targets.empty())
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = kSchoolNature;
            spec.spellId = SPELL_VINES_HIT;
            spec.weakened = false;
            spec.rider = SPELL_VINES_ROOT;
            spec.tag = kTagVines;
            Track(DungeonKit::RegistryHit(me, targets, spec));
        }
        ++_vinesLanded;
        _trampleNow = true;
        Log("vines-land", Acore::StringFormat("hit={} pct={:.0f}", targets.size(), pct));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW4 Entangle
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateEntangle()
    {
        if (_clockMs < _entangleDue)
            return;
        if (StartEntangle())
            _entangleDue = NextDue(_entangleDue, Tune::kEntangleEveryMs, _clockMs);
        else
            _entangleDue = _clockMs + Tune::kRetryMs;
    }

    bool StartEntangle()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;   // the tank included
        ExcludeOffFloor(rule);
        std::vector<Player*> const targets = DungeonKit::PickPlayers(me, rule, Tune::kEntangleTargets);
        if (targets.empty())
            return false;
        float const pct = Tune::kEntanglePct(_heroic);
        std::shared_ptr<std::vector<ObjectGuid>> pulls = _pulls;
        std::string who;
        for (Player* p : targets)
        {
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(p->GetPosition()), Tune::kEntangleRadiusYd,
                Ms(Tune::kEntangleWarnMs));
            ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_ENTANGLE_HIT)
                .Color(BossMechanics::Color::Red).Within(_bounds).Tag(kTagEntangle)
                .OnHit([pulls](Unit* hit)
                {
                    if (hit && hit->IsPlayer())
                        pulls->push_back(hit->GetGUID());   // RB-64: the pull runs in his next UpdateAI
                });
            Track(ref.Handle());
            who += Acore::StringFormat("{}{}{}", who.empty() ? "" : ",", p->GetName(),
                p == me->GetVictim() ? "(tank)" : "");
        }
        ++_entangles;
        Log("entangle", Acore::StringFormat("n={} targets={} pct={:.0f}", _entangles, who, pct));
        return true;
    }

    // Anyone caught is pulled to his feet (rule 44: the landing is on his floor).
    void HandlePulls()
    {
        if (_pulls->empty())
            return;
        std::vector<ObjectGuid> const pulls = std::move(*_pulls);
        _pulls->clear();
        for (ObjectGuid const& guid : pulls)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player) || !player->IsInMap(me))
                continue;
            Vec2 const at = PullSpot(DungeonKit::PlaneOf(me), DungeonKit::PlaneOf(player));
            float const facing = DungeonKit::BearingTo(at, DungeonKit::PlaneOf(me));
            DungeonKit::JumpTo(player, Position(at.x, at.y, FloorZ(me, at), facing), Tune::kPullSpeedXY,
                Tune::kPullMinSpeedZ);
            Log("entangle-pull", Acore::StringFormat("player={} to=({:.1f}, {:.1f})", player->GetName(), at.x, at.y));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW5 heroic Seeds on the Wind
    // ----------------------------------------------------------------------------------------------------------------

    void ThrowSeed(Vec2 sapling)
    {
        if (_seedRecs.size() >= Tune::kLiveSeedsCeiling)
        {
            if (!_seedCeilingLogged)
            {
                _seedCeilingLogged = true;
                Log("seed-ceiling", Acore::StringFormat("live={} (rule 48: technical ceiling)", _seedRecs.size()));
            }
            return;
        }
        SeedSpot const spot = PickSeedSpot(Rand01, DungeonKit::PlaneOf(me), sapling);
        if (spot.pick == SeedPick::None)
        {
            Log("seed-none", Acore::StringFormat("from=({:.1f}, {:.1f})", sapling.x, sapling.y));
            return;
        }
        Position const at(spot.at.x, spot.at.y, FloorZ(me, spot.at));
        Creature* seed = me->SummonCreature(NPC_SEED, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!seed)
            return;
        seed->SetReactState(REACT_PASSIVE);
        seed->SetControlled(true, UNIT_STATE_ROOT);
        seed->SetObjectScale(Tune::kSeedLookScale);

        DungeonKit::DwellSoakSpec spec;
        spec.radius = Tune::kSeedRadiusYd;
        spec.dwell = Ms(Tune::kSeedDwellMs);
        spec.life = Ms(Tune::kSeedLifeMs);
        spec.count = 1;
        spec.who.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;    // never the tank
        spec.oneClaimPerBot = true;
        spec.color = BossMechanics::Color::Yellow;
        spec.tag = kTagSeed;
        BossMechanics::SpotBounds const bounds = _bounds;
        spec.configure = [bounds](MechanicRef& ref) { ref.Within(bounds); };
        std::shared_ptr<std::vector<SeedEvent>> events = _seedEvents;
        ObjectGuid const seedGuid = seed->GetGUID();
        spec.onDone = [events, seedGuid](Player* taker, Unit* /*anchor*/)
        {
            events->push_back({ SeedEvent::Kind::Stamped, seedGuid, taker ? taker->GetGUID() : ObjectGuid::Empty });
        };
        spec.onExpire = [events](ObjectGuid anchor) { events->push_back({ SeedEvent::Kind::Sprouted, anchor, {} }); };
        spec.onLost = [events](ObjectGuid anchor) { events->push_back({ SeedEvent::Kind::Lost, anchor, {} }); };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "seed";
        if (!_seeds.Add(me, seed, std::move(spec)))
        {
            seed->DespawnOrUnsummon();
            return;
        }
        _seedRecs.push_back({ seedGuid, spot.at });
        ++_seedsThrown;
        Log("seed", Acore::StringFormat("at=({:.1f}, {:.1f}) pick={} live={}", spot.at.x, spot.at.y,
            SeedPickName(spot.pick), _seedRecs.size()));
    }

    void HandleSeedEvents()
    {
        if (_seedEvents->empty())
            return;
        std::vector<SeedEvent> const events = std::move(*_seedEvents);
        _seedEvents->clear();
        for (SeedEvent const& e : events)
        {
            auto it = std::find_if(_seedRecs.begin(), _seedRecs.end(),
                [&e](SeedRec const& r) { return r.guid == e.seed; });
            if (it == _seedRecs.end())
                continue;
            Vec2 const at = it->at;
            _seedRecs.erase(it);
            if (Creature* seed = ObjectAccessor::GetCreature(*me, e.seed))
                seed->DespawnOrUnsummon();
            switch (e.kind)
            {
                case SeedEvent::Kind::Stamped:
                {
                    Player* taker = ObjectAccessor::GetPlayer(*me, e.taker);
                    if (CountsAsPlayer(taker))
                    {
                        DungeonKit::RegistryHitSpec spec;
                        spec.pct = Tune::kSeedBurstPct;
                        spec.tankPct = Tune::kSeedBurstPct;
                        spec.school = kSchoolNature;
                        spec.spellId = SPELL_SEED_BURST;
                        spec.weakened = false;
                        spec.tag = kTagSeed;
                        Track(DungeonKit::RegistryHit(me, GuidSet{ taker->GetGUID() }, spec));
                    }
                    ++_stamped;
                    Log("seed-stamped", Acore::StringFormat("by={} live={}", taker ? taker->GetName() : "gone",
                        _seedRecs.size()));
                    break;
                }
                case SeedEvent::Kind::Sprouted:
                    SummonSapling(at, _newestBed, true);     // it casts the bed look itself (R-1-W n7)
                    ++_sprouted;
                    Log("seed-sprouted", Acore::StringFormat("at=({:.1f}, {:.1f}) live={}", at.x, at.y,
                        _seedRecs.size()));
                    break;
                case SeedEvent::Kind::Lost:
                    break;
            }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TW6 the Protectors' Trample
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateProtectors()
    {
        float const pct = Tune::kProtTramplePct(_heroic);
        for (auto it = _protectors.begin(); it != _protectors.end();)
        {
            Creature* protector = ObjectAccessor::GetCreature(*me, it->guid);
            if (!protector || !protector->IsAlive())
            {
                if (it->zone)
                    Mechanic::Cancel(me, it->zone);     // dead mid-cast: no hit from its corpse
                if (protector)
                    protector->DespawnOrUnsummon(Milliseconds(5000));
                ++_protectorsKilled;
                it = _protectors.erase(it);
                continue;
            }
            if (it->landAt && _clockMs >= it->landAt)
            {
                it->landAt = 0;
                it->zone = MechanicHandle();
                protector->CastSpell(protector, SPELL_TRAMPLE_LOOK, true);
            }
            if (!it->landAt && _clockMs >= it->nextMs && !protector->HasUnitState(UNIT_STATE_CASTING))
            {
                protector->StopMoving();
                SpellCastResult const result = protector->CastSpell(protector, SPELL_PROT_TRAMPLE_CAST, false);
                if (result != SPELL_CAST_OK)
                    it->nextMs = _clockMs + Tune::kRetryMs;     // rule 15
                else
                {
                    MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(protector),
                        Tune::kProtTrampleRadiusYd, Ms(Tune::kProtTrampleCastMs));
                    ref.Damage(pct).TankDamage(pct).School(kSchoolPhysical).Spell(SPELL_PROT_TRAMPLE_HIT)
                        .Color(BossMechanics::Color::Red).Within(_bounds).Tag(kTagProtTrample);
                    it->zone = ref.Handle();
                    Track(it->zone);
                    it->landAt = _clockMs + Tune::kProtTrampleCastMs;
                    it->nextMs = NextDue(it->nextMs, Tune::kProtTrampleEveryMs, _clockMs);
                    ++_protTramples;
                }
            }
            ++it;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Bots", "Boss data")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        using BossMechanics::Condition;
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_PROTECTOR, 3, BossMechanics::Who::Dps);
        if (_heroic)
            d.ignores.emplace_back(NPC_SAPLING);     // No Other Tool: only his Trample works
        else
            d.targets.emplace_back(NPC_SAPLING, 2, BossMechanics::Who::Dps,
                Condition::Not(Condition::NearUnit(NPC_TENDRIS, Tune::kTrampleRadiusYd)));
        d.targets.emplace_back(NPC_TENDRIS, 1, BossMechanics::Who::Dps);
        d.interrupts.emplace_back(NPC_TENDRIS, SPELL_VINES_CAST, kKickVines,
            Ms(Tune::kTrampleEveryMs * Tune::kVinesEveryTramples));
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul tendris` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Bed,
        Trample,
        Vines,
        Entangle,
        Grow,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Tendris must be in combat (the picks read his threat list).";
        switch (mechanic)
        {
            case TestMechanic::Bed:
                if (_pendingBed)
                    return "A bed is breaking out already.";
                StartBed();
                break;
            case TestMechanic::Trample:
                if (_trampleLandAt || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting.";
                if (!StartTrample())
                    return "The Trample bar was refused.";
                break;
            case TestMechanic::Vines:
                if (_trampleLandAt || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting.";
                StartVines(_trampleNumber + 1);
                if (!_vinesCasting)
                    return "The Vines bar was refused.";
                break;
            case TestMechanic::Entangle:
                if (!StartEntangle())
                    return "No Entangle (nobody on his floor).";
                break;
            case TestMechanic::Grow:
                for (SaplingRec& s : _saplings)
                    s.bornMs = _clockMs > Tune::kGrowMs(_heroic) ? _clockMs - Tune::kGrowMs(_heroic) : 0;
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} beds={} saplings={} protectors={} seeds={} tramples={} "
            "trampled={} by-hand={} grown={} vines={} kicked={} entangles={} stamped={} sprouted={} next-bed={}s "
            "next-trample={}s next-entangle={}s", _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _beds,
            _saplings.size(), _protectors.size(), _seedRecs.size(), _trampleNumber, _trampled, _byHand, _grown,
            _vinesLanded, _vinesKicked, _entangles, _stamped, _sprouted, Until(_bedDue), Until(_trampleDue),
            Until(_entangleDue));
    }

private:
    uint64 Until(uint64 due) const
    {
        return due > _clockMs ? (due - _clockMs) / 1000 : 0;
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // Players on his threat list on his floor (rule 5).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && InRoomBand(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // Rule 5: players off his floor (the ramp, the level above) are never picked.
    void ExcludeOffFloor(DungeonKit::PickRule& rule) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !InRoomBand(DungeonKit::PlaneOf(unit), unit->GetPositionZ()))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _seeds.Clear(me);
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        CancelPark();
        if (_trampleZone)
            Mechanic::Cancel(me, _trampleZone);
        _trampleZone = MechanicHandle();
        for (SaplingRec const& s : _saplings)
            if (Creature* c = ObjectAccessor::GetCreature(*me, s.guid))
                c->DespawnOrUnsummon();
        for (ProtectorRec const& p : _protectors)
            if (Creature* c = ObjectAccessor::GetCreature(*me, p.guid))
                c->DespawnOrUnsummon();
        for (SeedRec const& s : _seedRecs)
            if (Creature* c = ObjectAccessor::GetCreature(*me, s.guid))
                c->DespawnOrUnsummon();
        summons.DespawnAll();
        _saplings.clear();
        _protectors.clear();
        _seedRecs.clear();
        _seedEvents->clear();
        _pulls->clear();
        if (instance)
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_VINES_ROOT);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        _pendingBed.reset();
        _newestBed = 0;
        _newestCenter = PlaneOf(kSpawn);
        _clockMs = 0;
        _bedDue = 0;
        _trampleDue = 0;
        _trampleLandAt = 0;
        _trampleRetryAt = 0;
        _entangleDue = 0;
        _vinesRetryAt = 0;
        _vinesFor = 0;
        _trampleNumber = 0;
        _trampleNow = false;
        _vinesCasting = false;
        _beds = 0;
        _saplingsSpawned = 0;
        _trampled = 0;
        _byHand = 0;
        _grown = 0;
        _protectorsKilled = 0;
        _protTramples = 0;
        _vinesLanded = 0;
        _vinesKicked = 0;
        _entangles = 0;
        _seedsThrown = 0;
        _stamped = 0;
        _sprouted = 0;
        _bedCeilingLogged = false;
        _addsCeilingLogged = false;
        _seedCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::DwellSoaks _seeds;
    std::shared_ptr<std::vector<SeedEvent>> _seedEvents;    // the seeds' Soak callbacks, handled next tick
    std::shared_ptr<std::vector<ObjectGuid>> _pulls;        // players an Entangle caught, pulled next tick
    BossMechanics::SpotBounds _bounds;
    std::vector<MechanicHandle> _live;      // Entangles, Protector Tramples, registry hits
    MechanicHandle _park;
    MechanicHandle _trampleZone;
    std::optional<PendingBed> _pendingBed;
    std::vector<SaplingRec> _saplings;
    std::vector<ProtectorRec> _protectors;
    std::vector<SeedRec> _seedRecs;
    uint32 _newestBed = 0;
    Vec2 _newestCenter;
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _bedDue = 0;
    uint64 _trampleDue = 0;
    uint64 _trampleLandAt = 0;
    uint64 _trampleRetryAt = 0;
    uint64 _entangleDue = 0;
    uint64 _vinesRetryAt = 0;
    uint32 _vinesFor = 0;                   // the Trample number the last Vines bar preceded
    uint32 _trampleNumber = 0;              // Trample bars that took
    bool _trampleNow = false;               // a landed Vines: the Trample starts at once
    bool _vinesCasting = false;
    uint32 _beds = 0;
    uint32 _saplingsSpawned = 0;
    uint32 _trampled = 0;
    uint32 _byHand = 0;
    uint32 _grown = 0;
    uint32 _protectorsKilled = 0;
    uint32 _protTramples = 0;
    uint32 _vinesLanded = 0;
    uint32 _vinesKicked = 0;
    uint32 _entangles = 0;
    uint32 _seedsThrown = 0;
    uint32 _stamped = 0;
    uint32 _sprouted = 0;
    bool _heroic = false;
    bool _bedCeilingLogged = false;
    bool _addsCeilingLogged = false;
    bool _seedCeilingLogged = false;
};

namespace
{
    boss_tendris_warpwood_rework* FindTendrisAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_TENDRIS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_tendris_warpwood_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Tendris is not running boss_tendris_warpwood_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_tendris_warpwood_rework::TestMechanic mechanic, char const* what)
    {
        boss_tendris_warpwood_rework* ai = FindTendrisAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Tendris: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_TENDRIS, BOSS_TENDRIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_tendris_warpwood_rework* ai = FindTendrisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Tendris: {}", ai->TestState());
        return true;
    }

    bool HandleBed(ChatHandler* handler)
    {
        return Fire(handler, boss_tendris_warpwood_rework::TestMechanic::Bed,
            "Ancients, Rise (TW1: a bed 15-25 yd from him; the tank's park moves to it)");
    }

    bool HandleTrample(ChatHandler* handler)
    {
        return Fire(handler, boss_tendris_warpwood_rework::TestMechanic::Trample,
            "Trample (TW2: 3 s bar, 12 yd; Saplings inside die; heroic seeds)");
    }

    bool HandleVines(ChatHandler* handler)
    {
        return Fire(handler, boss_tendris_warpwood_rework::TestMechanic::Vines,
            "Grasping Vines (TW3: 2 s kickable bar; landed, 15 yd hit and root, then a Trample)");
    }

    bool HandleEntangle(ChatHandler* handler)
    {
        return Fire(handler, boss_tendris_warpwood_rework::TestMechanic::Entangle,
            "Entangle (TW4: two 4 yd eruptions, the caught pulled to his feet)");
    }

    bool HandleGrow(ChatHandler* handler)
    {
        return Fire(handler, boss_tendris_warpwood_rework::TestMechanic::Grow,
            "growth (every live Sapling hardens into a Protector now)");
    }

    ChatCommandTable const& TendrisTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "bed",      HandleBed,      SEC_GAMEMASTER, Console::No },
            { "trample",  HandleTrample,  SEC_GAMEMASTER, Console::No },
            { "vines",    HandleVines,    SEC_GAMEMASTER, Console::No },
            { "entangle", HandleEntangle, SEC_GAMEMASTER, Console::No },
            { "grow",     HandleGrow,     SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_tendris_warpwood_rework()
{
    RegisterDungeonReworkCreatureAI(boss_tendris_warpwood_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_warpwood_sapling, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_warpwood_protector, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("tendris", TendrisTestCommands());
}
