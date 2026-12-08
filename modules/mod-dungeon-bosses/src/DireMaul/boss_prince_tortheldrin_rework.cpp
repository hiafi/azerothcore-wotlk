/*
 * mod-dungeon-bosses, Dire Maul D8: Prince Tortheldrin (11486), "Borrowed Power, with a spellblade's kit". Build spec
 * docs/dungeons/dire-maul-2-west.md "Prince Tortheldrin" (PT1-PT8, Build spec 759-816), hub rulings 47-50, 112, 114
 * and 130; handoff section 3.5 D8 digest, 3.6, 3.8 (NAVMESH West 4), 3.9 row 8, section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/prince_tortheldrin.py (SmartAI off: S0's rev dropped his hostility rows 0-1, the D8 rev drops
 * rows 2-7). He is hostile on sight (ruling 47; S0's template faction 14); his DONE opens the West gate (the
 * instance). Pure rules: PrinceLogic.h.
 *
 *   PT1 Spellblade: fire at the pull, then frost, then arcane, 12 s each (an emote and the blades' glow). His melee
 *       hits carry it: fire leaves a 4 s burn on the one hit, frost a 4 s 30% slow, arcane ignores armor (the aura).
 *   PT2-PT4 each enchant ends in its finisher (one, plus one per Borrowed Power, 1.5 s apart, the last landing as the
 *       enchant ends; rule 48 ceiling 7 a set): Flame Sweep (a 10 yd half circle on his facing, 2 s, 60% / 90% Fire,
 *       the tank included, R2 B), Frost Lance (a 4 by 30 yd lane from him through his tank, fixed at the
 *       bar's start, 2 s, 50% / 80% Frost and a 50% slow for 4 s), Arcane Step (he blinks to the farthest player and
 *       whirls, an 8 yd circle where he lands, 2 s, 60% / 90% Arcane; then he goes back to his tank). Every finisher is
 *       x (1 + 15% a Borrowed Power).
 *   PT5 Draught of the Demon from 20 s, every 30 s (heroic 25 s): a yell, the marked spot 20 yd from him (heroic two,
 *       on opposite sides; NAVMESH bearings) and 2 s later the stream runs 8 s from it to him while he stands and
 *       drinks (rooted from the mark to the end). Landing for the full time: +1 Borrowed Power (+15% damage, one more
 *       finisher a set, no cap). The enchant clock stands still from the mark to the end, so no finisher lands during
 *       a draught; a draught waits for a set in flight.
 *   PT6 Steal the Stream: a player in the stream takes 10% / 15% Arcane a second and cuts it off; 5 of the 8 s held
 *       (in all) and it is stolen: no stack, he is Starved 8 s (+25% damage taken a stolen stream), the thief (who
 *       held it longest) gains Stolen Power (+20% damage and healing, 15 s) and Overcharged (45 s / 60 s). The stream
 *       kills an Overcharged player at its next second, and an Overcharged player never blocks it.
 *   PT7 Counterspell from 14 s, every 20 s, between finishers and never in a draught: a 2 s bar aimed at everyone (a
 *       yell); as it ends every player casting or channeling a cast-time spell is stopped, takes 30% / 50% Arcane and
 *       has that school locked 4 s / 6 s (the engine's interrupt effect; a cast it cannot interrupt is stopped with no
 *       lockout). Instants are safe.
 *   PT8 dual-wield melee and Thrash (stock 674 and 3417, kept: the script casts them on reset).
 *
 * Boss data: no interrupt, dispel or kill order; the stream is a one-seat Soak a stream (OneClaimPerBot, Overcharged
 * excluded and kept out, normal roleLast Healer; heroic everyone), the Counterspell a Quiet window on his bar (BM-Z1
 * F49). Every firing logs one INFO line "dire-maul-build prince <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul
 * prince ...` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was eight SmartAI rows; Dual Wield and Thrash are
 * stock spells cast as the stock rows did).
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
#include "DungeonKitWalls.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PrinceLogic.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulPrince;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "prince";
    // His bars are cast triggered (TRIGGERED_IGNORE_GCD): the cast time and the bar stay, a GCD never refuses one.
    // None is kickable (InterruptFlags 0: the kick table, "the Prince: none").
    TriggerCastFlags constexpr kBarCastFlags = TRIGGERED_IGNORE_GCD;
    float constexpr kHeightSearchYd = 5.f;
    float constexpr kHeightBandYd = 4.f;
    float constexpr kEyeHeightYd = 2.f;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }
}

struct boss_prince_tortheldrin_rework : public BossAI
{
    // A stream of one draught (heroic: two at once).
    struct Stream
    {
        ObjectGuid source;
        Vec2 spot;
        float z = 0.f;
        Beam beam;
        StreamLedger ledger;
        MechanicHandle soak;
        ObjectGuid beamTarget;
        uint32 polls = 0;
        bool ended = false;
    };

    enum class DraughtPhase : uint8
    {
        None,
        Warning,    // the marked spot, 2 s
        Stream,     // 8 s
    };

    struct MeleeHit
    {
        ObjectGuid victim;
        Enchant enchant = Enchant::Fire;
    };

    explicit boss_prince_tortheldrin_rework(Creature* creature)
        : BossAI(creature, BOSS_PRINCE), _arena(PrinceArena(), LeashOptions(kKey)), _floor(PrinceArena()),
          _bounds(BoundsOf(PrinceBotArena()))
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
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            Passives();             // stock rows 2 and 3: Dual Wield and Thrash on reset
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_PRINCE;
        Mechanic::BeginEncounter(me, options);
        Passives();
        _enchants.Start();
        EnterEnchant(Enchant::Fire, false);
        _draughtDue = Tune::kDraughtFirstMs;
        _counterDue = Tune::kCounterFirstMs;
        _arena.Engage(me);
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        Log("pull", Acore::StringFormat("heroic={} enchant=fire streams={}", _heroic ? 1 : 0,
            Tune::kStreams(_heroic)));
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
        Log("death", Acore::StringFormat("stacks={} draughts={} stolen={} landed={} sets={} finishers={} counters={} "
            "caught={} killed={} killer={}", _stacks, _draughts, _stolen, _landed, _sets, _finishers, _counters,
            _caught, _overchargedKills, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        BossAI::JustSummoned(summon);
        if (!summon || summon->GetEntry() != NPC_STREAM_SOURCE)
            return;
        summon->SetReactState(REACT_PASSIVE);
        summon->SetControlled(true, UNIT_STATE_ROOT);
        summon->CastSpell(summon, SPELL_STREAM_SPOT, true);
    }

    // PT1: his melee hits carry the enchant (queued: no aura work inside the damage hook, rule 41).
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageDealt(victim, damage, type, mask);
        if (!me->IsEngaged() || type != DIRECT_DAMAGE || !damage || !(mask & SPELL_SCHOOL_MASK_NORMAL) || !victim
            || !victim->IsPlayer())
            return;
        Enchant const e = _enchants.Current();
        if (e == Enchant::Arcane)
            return;     // the arcane blades' armor bypass is the aura's
        if (_meleeHits.size() < 16)
            _meleeHits.push_back({ victim->GetGUID(), e });
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        if (spell->Id == SPELL_COUNTERSPELL && _counterBarAt)
        {
            _counterBarAt = 0;
            ResolveCounterspell();
        }
    }

    // A bar ended early: only his own cut (a later bar) can do it; the Counterspell's Quiet goes with it (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell || spell->Id != SPELL_COUNTERSPELL || !_counterBarAt)
            return;
        _counterBarAt = 0;
        CancelHandle(_counterQuiet);
        Log("counterspell-stopped", "the bar was cut: nobody caught");
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the Athenaeum floor, or nobody on it for 10 s: evading

        ApplyMeleeHits();
        UpdateDraught(diff);
        UpdateEnchants(diff);
        UpdateCounterspell();
        Reassert(diff);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT1 the enchants, PT2-PT4 the finishers
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateEnchants(uint32 diff)
    {
        EnchantClock::Step const step = _enchants.Tick(diff, _draught != DraughtPhase::None, _stacks);
        if (step.setStarted)
        {
            ++_sets;
            _setEnchant = _enchants.Current();
            if (step.ceilingHit)
                Log("finisher-ceiling", Acore::StringFormat("stacks={} set={} (rule 48: the technical ceiling)",
                    _stacks, _enchants.SetSize()));
        }
        for (uint32 index : step.finishers)
            FireFinisher(_setEnchant, index);
        if (step.changedTo)
            EnterEnchant(*step.changedTo, true);
    }

    void EnterEnchant(Enchant e, bool announce)
    {
        SetEnchantAura(e);
        Talk(EnchantEmote(e));
        if (announce)
            Log("enchant", Acore::StringFormat("into={} n={} stacks={}", EnchantName(e), _enchants.Changes(), _stacks));
    }

    void SetEnchantAura(Enchant e)
    {
        for (Enchant other : { Enchant::Fire, Enchant::Frost, Enchant::Arcane })
            if (other != e)
                me->RemoveAurasDueToSpell(EnchantAura(other));
        if (!me->HasAura(EnchantAura(e)))
            me->CastSpell(me, EnchantAura(e), true);
    }

    void ApplyMeleeHits()
    {
        if (_meleeHits.empty())
            return;
        std::vector<MeleeHit> const hits = std::move(_meleeHits);
        _meleeHits.clear();
        for (MeleeHit const& hit : hits)
        {
            Player* victim = PlayerOf(hit.victim);
            if (!victim)
                continue;
            me->CastSpell(victim, hit.enchant == Enchant::Fire ? SPELL_BLADE_BURN : SPELL_BLADE_CHILL, true);
        }
    }

    // One finisher of the set (`index` 0 is the first). The registry owns each hit; the bar is the look (a later
    // finisher's bar cuts the one before, its shape still lands).
    void FireFinisher(Enchant e, uint32 index)
    {
        float const pct = FinisherPct(e, _heroic, _stacks);
        bool ok = false;
        switch (e)
        {
            case Enchant::Fire:
                ok = FlameSweep(pct);
                break;
            case Enchant::Frost:
                ok = FrostLance(pct);
                break;
            case Enchant::Arcane:
                ok = ArcaneStep(pct);
                break;
        }
        if (ok)
            ++_finishers;
        Log(FinisherName(e), Acore::StringFormat("index={} of={} stacks={} pct={:.0f} ok={}", index,
            _enchants.SetSize(), _stacks, pct, ok ? 1 : 0));
    }

    void CastBarLook(uint32 spellId)
    {
        SpellCastResult const result = me->CastSpell(me, spellId, kBarCastFlags);
        if (result != SPELL_CAST_OK)
            Log("bar-refused", Acore::StringFormat("spell={} result={}", spellId, uint32(result)));
    }

    // PT2: the half circle on his facing. R2 B (user 2026-12-07): it hits the tank too (mechanics include the tank;
    // the spec's Frontal spared him); his bot tank holds the facing from the group and steps out like the rest.
    bool FlameSweep(float pct)
    {
        CastBarLook(SPELL_FLAME_SWEEP);
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kSweepArcDeg, Tune::kSweepYd, Ms(Tune::kFinisherWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_FLAME_SWEEP_HIT).HoldTankFacing()
            .Tag(kTagFlameSweep);
        return Track(ref.Handle());
    }

    // PT3: the lane from him through his tank, fixed at the bar's start (the tank steps out of it).
    bool FrostLance(float pct)
    {
        Unit* target = me->GetVictim();
        if (!target)
            if (Player* nearest = NearestRoomPlayer())
                target = nearest;
        if (!target)
            return false;
        CastBarLook(SPELL_FROST_LANCE);
        Position const from = me->GetPosition();
        float const facing = me->GetAngle(target);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(from), facing, Tune::kLanceLengthYd,
            Tune::kLanceWidthYd, Ms(Tune::kFinisherWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FROST).Spell(SPELL_FROST_LANCE_HIT)
            .Rider(SPELL_FROST_LANCE_SLOW).Within(_bounds).Tag(kTagFrostLance);
        return Track(ref.Handle());
    }

    // PT4: he blinks to the farthest player in the room (1.5 yd short) and whirls there: an 8 yd circle on the spot.
    bool ArcaneStep(float pct)
    {
        Player* farthest = FarthestRoomPlayer();
        if (!farthest)
            return false;
        Vec2 const at = DungeonKit::PlaneOf(me);
        Vec2 const p = DungeonKit::PlaneOf(farthest);
        float const d = DungeonKit::Distance(at, p);
        Vec2 land = StepLanding(at, p);
        float z = me->GetMap()->GetHeight(me->GetPhaseMask(), land.x, land.y,
            farthest->GetPositionZ() + kHeightSearchYd);
        if (z <= INVALID_HEIGHT || std::fabs(z - farthest->GetPositionZ()) > kHeightBandYd
            || !_floor.Contains(land, z)
            || !farthest->IsWithinLOS(land.x, land.y, z + kEyeHeightYd))
        {
            land = p;
            z = farthest->GetPositionZ();
        }
        me->CastSpell(me, SPELL_ARCANE_STEP_BLINK, true);
        me->NearTeleportTo(land.x, land.y, z, DungeonKit::BearingTo(land, p));
        me->CastSpell(me, SPELL_ARCANE_STEP_BLINK, true);
        CastBarLook(SPELL_ARCANE_STEP);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(Position(land.x, land.y, z, 0.f)), Tune::kStepYd,
            Ms(Tune::kFinisherWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_ARCANE).Spell(SPELL_ARCANE_STEP_HIT).Tag(kTagArcaneStep);
        Log("arcane-step-blink", Acore::StringFormat("to={} dist={:.1f}", farthest->GetName(), d));
        return Track(ref.Handle());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT5 Draught of the Demon, PT6 Steal the Stream
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateDraught(uint32 diff)
    {
        switch (_draught)
        {
            case DraughtPhase::None:
                if (_clockMs >= _draughtDue && DraughtMayStart(_enchants.SetInFlight(), _counterBarAt != 0))
                    StartDraught();
                return;
            case DraughtPhase::Warning:
                if (_clockMs >= _streamAt)
                    StartStreams();
                return;
            case DraughtPhase::Stream:
                PollStreams(diff);
                return;
        }
    }

    // The mark: the yell, the source(s) 20 yd out, the bots' Soak with its 2 s lead; he stands still from here.
    void StartDraught()
    {
        _draughtDue = NextDue(_draughtDue, Tune::kDraughtEveryMs(_heroic), _clockMs);
        ++_draughts;
        uint32 const count = Tune::kStreams(_heroic);
        Map* map = me->GetMap();
        float const z0 = me->GetPositionZ();
        auto ok = [this, map, z0](Vec2 s)
        {
            float const z = map->GetHeight(me->GetPhaseMask(), s.x, s.y, z0 + kHeightSearchYd);
            return z > INVALID_HEIGHT && std::fabs(z - z0) <= kHeightBandYd
                && me->IsWithinLOS(s.x, s.y, z + kEyeHeightYd);
        };
        SourcePick pick = PickSources(DungeonKit::PlaneOf(me), count,
            [](uint32 n) { return n ? urand(0, n - 1) : 0; }, ok);
        if (pick.spots.empty())
        {
            // NAVMESH: from anywhere on the floor some bearing holds; this is the engine refusing every one.
            pick = PickSources(DungeonKit::PlaneOf(me), count, [](uint32) { return 0u; });
            Log("source-fallback", Acore::StringFormat("spots={}", pick.spots.size()));
        }
        if (pick.spots.empty())
        {
            Log("draught-skipped", "no floor for a source");
            return;
        }

        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);
        _rooted = true;
        Talk(YELL_DRAUGHT);
        _streams.clear();
        Vec2 const boss = DungeonKit::PlaneOf(me);
        for (Vec2 const spot : pick.spots)
        {
            float z = map->GetHeight(me->GetPhaseMask(), spot.x, spot.y, z0 + kHeightSearchYd);
            if (z <= INVALID_HEIGHT)
                z = kFloorZ;
            Stream s;
            s.spot = spot;
            s.z = z;
            s.beam = StreamBeam(spot, boss);
            if (Creature* source = me->SummonCreature(NPC_STREAM_SOURCE, spot.x, spot.y, z,
                DungeonKit::BearingTo(spot, boss), TEMPSUMMON_MANUAL_DESPAWN))
                s.source = source->GetGUID();
            s.soak = StreamSoak(s);
            _streams.push_back(std::move(s));
        }
        _draught = DraughtPhase::Warning;
        _streamAt = _clockMs + Tune::kDraughtWarnMs;
        Log("draught", Acore::StringFormat("n={} streams={} yd={:.0f} bearing={:.0f} stacks={}", _draughts,
            _streams.size(), pick.yd, pick.bearing, _stacks));
    }

    // The bots' seat: the beam as a one-seat Soak, held through the stream; Overcharged players are not eligible and
    // keep out; normal: the healer last. The script judges the hold (MissedSoak Never).
    MechanicHandle StreamSoak(Stream const& s)
    {
        BossMechanics::Eligibility who;
        who.excludeAuras.push_back(SPELL_OVERCHARGED);
        Position const from(s.beam.from.x, s.beam.from.y, s.z, 0.f);
        Position const to(s.beam.to.x, s.beam.to.y, me->GetPositionZ(), 0.f);
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Shapes::Line(BossMechanics::Anchor(from),
            BossMechanics::Anchor(to), Tune::kStreamWidthYd), 1, Ms(Tune::kDraughtWarnMs));
        ref.Persistent(Ms(Tune::kStreamMs), Ms(Tune::kStreamTickMs)).Eligible(who).OneClaimPerBot()
            .KeepOutIneligible().HealerWithinTankReach().MissedSoak(BossMechanics::MissedSoakMode::Never)
            .Within(_bounds).Tag(kTagStream);
        if (!_heroic)
        {
            BossMechanics::Ordering order;
            order.roleLast = BossMechanics::Role::Healer;
            ref.Order(order);
        }
        return ref.Handle();
    }

    void StartStreams()
    {
        _draught = DraughtPhase::Stream;
        _pollMs = 0;
        SpellCastResult const result = me->CastSpell(me, SPELL_DRAUGHT, kBarCastFlags);
        if (result != SPELL_CAST_OK)
            Log("drink-refused", Acore::StringFormat("result={} (he still stands; the streams run)", uint32(result)));
        for (Stream& s : _streams)
            AimBeam(s, me);
    }

    void PollStreams(uint32 diff)
    {
        _pollMs += diff;
        while (_pollMs >= Tune::kStreamPollMs && _draught == DraughtPhase::Stream)
        {
            _pollMs -= Tune::kStreamPollMs;
            std::vector<Player*> const room = RoomPlayers();
            for (Stream& s : _streams)
                if (!s.ended)
                    PollStream(s, room);
            if (std::all_of(_streams.begin(), _streams.end(), [](Stream const& s) { return s.ended; }))
                EndDraught("done");
        }
    }

    void PollStream(Stream& s, std::vector<Player*> const& room)
    {
        ++s.polls;
        std::vector<Player*> inBeam;
        std::vector<uint64> blockers;
        Player* nearest = nullptr;
        float nearestYd = 0.f;
        for (Player* player : room)
        {
            if (!InBeam(s.beam, DungeonKit::PlaneOf(player), player->GetPositionZ(), s.z))
                continue;
            inBeam.push_back(player);
            if (player->HasAura(SPELL_OVERCHARGED))
                continue;
            blockers.push_back(player->GetGUID().GetRawValue());
            float const yd = DungeonKit::Distance(s.spot, DungeonKit::PlaneOf(player));
            if (!nearest || yd < nearestYd)
            {
                nearest = player;
                nearestYd = yd;
            }
        }
        if (s.polls % (Tune::kStreamTickMs / Tune::kStreamPollMs) == 0)
            StreamTick(inBeam);
        AimBeam(s, nearest ? static_cast<Unit*>(nearest) : static_cast<Unit*>(me));
        StreamVerdict const v = s.ledger.Poll(Tune::kStreamPollMs, blockers);
        if (v == StreamVerdict::Stolen)
            StreamStolen(s);
        else if (v == StreamVerdict::Landed)
            StreamLanded(s);
    }

    // A second of the stream: everyone in it takes 10% / 15% Arcane; an Overcharged player is killed.
    void StreamTick(std::vector<Player*> const& inBeam)
    {
        GuidSet hit;
        for (Player* player : inBeam)
        {
            if (player->HasAura(SPELL_OVERCHARGED))
            {
                ++_overchargedKills;
                Log("overcharged-killed", Acore::StringFormat("player={}", player->GetName()));
                DungeonKit::FinishLethalStrike(me, player);
                continue;
            }
            hit.insert(player->GetGUID());
        }
        if (hit.empty())
            return;
        float const pct = Tune::kStreamPctPerSec(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_ARCANE;
        spec.spellId = SPELL_STREAM_HIT;
        spec.weakened = false;
        spec.tag = kTagStreamHit;
        Track(DungeonKit::RegistryHit(me, hit, spec));
    }

    void AimBeam(Stream& s, Unit* target)
    {
        Creature* source = s.source ? ObjectAccessor::GetCreature(*me, s.source) : nullptr;
        if (!source || !target)
            return;
        if (s.beamTarget == target->GetGUID() && source->FindCurrentSpellBySpellId(SPELL_STREAM_BEAM))
            return;
        source->InterruptNonMeleeSpells(false);
        source->CastSpell(target, SPELL_STREAM_BEAM, true);
        s.beamTarget = target->GetGUID();
    }

    void StreamStolen(Stream& s)
    {
        ++_stolen;
        Player* thief = PlayerOfRaw(s.ledger.Thief());
        DungeonKit::AddStacks(me, SPELL_STARVED, 1, me, Tune::kStreams(_heroic));
        if (thief)
        {
            me->CastSpell(thief, SPELL_STOLEN_POWER, true);
            me->CastSpell(thief, SPELL_OVERCHARGED, true);
            if (!_heroic)
                DungeonKit::ShortenAura(thief, SPELL_OVERCHARGED, me->GetGUID(), Ms(Tune::kOverchargedMs(false)));
        }
        if (!_stolenYelled)
        {
            Talk(YELL_STOLEN);
            _stolenYelled = true;
        }
        Log("stream-stolen", Acore::StringFormat("thief={} held={}ms by-thief={}ms age={}ms starved={}",
            thief ? thief->GetName() : std::string("-"), s.ledger.HeldMs(), s.ledger.HeldBy(s.ledger.Thief()),
            s.ledger.AgeMs(), DungeonKit::Stacks(me, SPELL_STARVED, me->GetGUID())));
        EndStream(s);
    }

    void StreamLanded(Stream& s)
    {
        ++_landed;
        ++_stacks;
        DungeonKit::AddStacks(me, SPELL_BORROWED_POWER, int32(ShownStacks(_stacks))
            - int32(DungeonKit::Stacks(me, SPELL_BORROWED_POWER, me->GetGUID())), me, Tune::kBorrowedClientCap);
        if (!_borrowedYelled)
        {
            Talk(YELL_BORROWED);
            _borrowedYelled = true;
        }
        Log("stream-landed", Acore::StringFormat("held={}ms stacks={} finishers-a-set={}", s.ledger.HeldMs(), _stacks,
            FinishersFor(_stacks).n));
        EndStream(s);
    }

    void EndStream(Stream& s)
    {
        s.ended = true;
        CancelHandle(s.soak);
        if (Creature* source = s.source ? ObjectAccessor::GetCreature(*me, s.source) : nullptr)
            source->DespawnOrUnsummon();
        s.source.Clear();
    }

    void EndDraught(char const* how)
    {
        for (Stream& s : _streams)
            if (!s.ended)
                EndStream(s);
        _streams.clear();
        if (me->FindCurrentSpellBySpellId(SPELL_DRAUGHT))
            me->InterruptSpell(CURRENT_CHANNELED_SPELL);
        if (_rooted)
        {
            me->SetControlled(false, UNIT_STATE_ROOT);
            _rooted = false;
        }
        _draught = DraughtPhase::None;
        _stolenYelled = false;
        _borrowedYelled = false;
        Log("draught-end", Acore::StringFormat("how={} stacks={} next={}s", how, _stacks,
            _draughtDue > _clockMs ? (_draughtDue - _clockMs) / 1000 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT7 Counterspell
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateCounterspell()
    {
        if (_counterBarAt)
        {
            // Rule 15: a bar gone with no callback lands nothing and takes its Quiet with it.
            if (!me->FindCurrentSpellBySpellId(SPELL_COUNTERSPELL)
                && _clockMs > _counterBarAt + Tune::kCounterCastMs + Tune::kBarLostSlackMs)
            {
                _counterBarAt = 0;
                CancelHandle(_counterQuiet);
                Log("counterspell-lost", "the bar ended with no callback");
            }
            return;
        }
        if (_clockMs < _counterDue || _clockMs < _counterRetryAt)
            return;
        uint32 const toDraught = _draughtDue > _clockMs ? uint32(_draughtDue - _clockMs) : 0;
        if (!CounterMayStart(_enchants.SetInFlight(), _draught != DraughtPhase::None,
            me->HasUnitState(UNIT_STATE_CASTING), _enchants.MsToSet(_stacks), toDraught))
            return;
        StartCounterspell();
    }

    bool StartCounterspell()
    {
        SpellCastResult const result = me->CastSpell(me, SPELL_COUNTERSPELL, kBarCastFlags);
        if (result != SPELL_CAST_OK)
        {
            _counterRetryAt = _clockMs + Tune::kRetryMs;
            Log("counterspell-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _counterDue = NextDue(_counterDue, Tune::kCounterEveryMs, _clockMs);
        _counterBarAt = _clockMs ? _clockMs : 1;
        CancelHandle(_counterQuiet);
        _counterQuiet = Mechanic::Quiet(me, GuidSet(), Ms(0), Ms(Tune::kCounterCastMs)).Tag(kTagCounterspell);
        Talk(YELL_COUNTERSPELL);
        ++_counters;
        return true;
    }

    // The bar ended: every player in the room casting or channeling a cast-time spell now is caught.
    void ResolveCounterspell()
    {
        _counterQuiet = MechanicHandle();       // its window resolves on its own
        GuidSet caught;
        uint32 locked = 0;
        uint32 const lockSpell = _heroic ? SPELL_COUNTER_LOCK_H : SPELL_COUNTER_LOCK;
        for (Player* player : RoomPlayers())
        {
            if (!player->IsNonMeleeSpellCast(false, false, true))
                continue;
            caught.insert(player->GetGUID());
            me->CastSpell(player, lockSpell, TRIGGERED_FULL_MASK);
            if (player->IsNonMeleeSpellCast(false, false, true))
                player->InterruptNonMeleeSpells(false);     // a cast the interrupt effect cannot take: no lockout
            else
                ++locked;
        }
        _caught += uint32(caught.size());
        if (!caught.empty())
        {
            float const pct = CounterPct(_heroic, _stacks);
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = SPELL_SCHOOL_ARCANE;
            spec.spellId = SPELL_COUNTER_HIT;
            spec.weakened = false;
            spec.tag = kTagCounterHit;
            Track(DungeonKit::RegistryHit(me, caught, spec));
        }
        Log("counterspell", Acore::StringFormat("caught={} locked={} lock={}ms pct={:.0f}", caught.size(), locked,
            Tune::kCounterLockMs(_heroic), CounterPct(_heroic, _stacks)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 25 and the stock passives
    // ----------------------------------------------------------------------------------------------------------------

    void Passives()
    {
        // 674 is a plain effect (no aura): HasAura never sees it, so it is gated on the flag it sets (R-1-W m9).
        if (!me->CanDualWield())
            me->CastSpell(me, SPELL_DUAL_WIELD, true);
        if (!me->HasAura(SPELL_THRASH))
            me->CastSpell(me, SPELL_THRASH, true);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        Passives();
        SetEnchantAura(_enchants.Current());
        uint32 const want = ShownStacks(_stacks);
        uint32 const have = DungeonKit::Stacks(me, SPELL_BORROWED_POWER, me->GetGUID());
        if (want != have)
            DungeonKit::AddStacks(me, SPELL_BORROWED_POWER, int32(want) - int32(have), me, Tune::kBorrowedClientCap);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul prince` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Enchant,
        Sweep,
        Lance,
        Step,
        Draught,
        Counterspell,
        Borrowed,
        Overcharge,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "The Prince must be in combat (his clock runs from the pull).";
        switch (mechanic)
        {
            case TestMechanic::Enchant:
                EnterEnchant(_enchants.ForceChange(), true);
                break;
            case TestMechanic::Sweep:
                FireFinisher(Enchant::Fire, 0);
                break;
            case TestMechanic::Lance:
                FireFinisher(Enchant::Frost, 0);
                break;
            case TestMechanic::Step:
                FireFinisher(Enchant::Arcane, 0);
                break;
            case TestMechanic::Draught:
                if (_draught != DraughtPhase::None)
                    return "A draught is running.";
                _draughtDue = _clockMs;
                StartDraught();
                break;
            case TestMechanic::Counterspell:
                if (_counterBarAt || me->HasUnitState(UNIT_STATE_CASTING))
                    return "He is casting already.";
                if (!StartCounterspell())
                    return "The bar was refused.";
                break;
            case TestMechanic::Borrowed:
            {
                ++_stacks;
                Reassert(Tune::kReassertMs);
                Log("borrowed-test", Acore::StringFormat("stacks={}", _stacks));
                break;
            }
            case TestMechanic::Overcharge:
                if (!CountsAsPlayer(who))
                    return "Select a living player.";
                me->CastSpell(who, SPELL_OVERCHARGED, true);
                if (!_heroic)
                    DungeonKit::ShortenAura(who, SPELL_OVERCHARGED, me->GetGUID(), Ms(Tune::kOverchargedMs(false)));
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} enchant={} elapsed={}ms set={}/{} stacks={} draught={} "
            "next-draught={}s next-counter={}s draughts={} stolen={} landed={} sets={} finishers={} counters={} "
            "caught={} killed={}", _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(),
            EnchantName(_enchants.Current()), _enchants.ElapsedMs(), _enchants.SetFired(), _enchants.SetSize(), _stacks,
            _draught == DraughtPhase::None ? "none" : _draught == DraughtPhase::Warning ? "warning" : "stream",
            _draughtDue > _clockMs ? (_draughtDue - _clockMs) / 1000 : 0,
            _counterDue > _clockMs ? (_counterDue - _clockMs) / 1000 : 0, _draughts, _stolen, _landed, _sets,
            _finishers, _counters, _caught, _overchargedKills);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    Player* PlayerOf(ObjectGuid guid) const
    {
        Player* player = guid ? ObjectAccessor::GetPlayer(*me, guid) : nullptr;
        return CountsAsPlayer(player) && player->IsInMap(me) ? player : nullptr;
    }

    Player* PlayerOfRaw(uint64 raw) const
    {
        if (!raw)
            return nullptr;
        for (Player* player : RoomPlayers())
            if (player->GetGUID().GetRawValue() == raw)
                return player;
        return nullptr;
    }

    // Every living player on the Athenaeum floor (rule 5: the polygon and its z band), on the threat list or not (a
    // healer who has not healed yet still blocks a stream and still casts into a Counterspell).
    std::vector<Player*> RoomPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && _floor.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    Player* FarthestRoomPlayer() const
    {
        Player* best = nullptr;
        float bestYd = -1.f;
        for (Player* player : RoomPlayers())
        {
            float const yd = me->GetExactDist2d(player);
            if (yd > bestYd)
            {
                best = player;
                bestYd = yd;
            }
        }
        return best;
    }

    Player* NearestRoomPlayer() const
    {
        Player* best = nullptr;
        float bestYd = 0.f;
        for (Player* player : RoomPlayers())
        {
            float const yd = me->GetExactDist2d(player);
            if (!best || yd < bestYd)
            {
                best = player;
                bestYd = yd;
            }
        }
        return best;
    }

    bool Track(MechanicHandle handle)
    {
        if (!handle)
            return false;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest hits resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
        return true;
    }

    void CancelHandle(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = MechanicHandle();
    }

    // RB-1: every aura, unit, handle, root, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (Stream& s : _streams)
            if (!s.ended)
                EndStream(s);
        _streams.clear();
        CancelHandle(_counterQuiet);
        for (uint32 spell : { uint32(SPELL_ENCHANT_FIRE), uint32(SPELL_ENCHANT_FROST), uint32(SPELL_ENCHANT_ARCANE),
            uint32(SPELL_BORROWED_POWER), uint32(SPELL_STARVED) })
            me->RemoveAurasDueToSpell(spell);
        if (instance)
            for (uint32 spell : { uint32(SPELL_BLADE_BURN), uint32(SPELL_BLADE_CHILL), uint32(SPELL_FROST_LANCE_SLOW),
                uint32(SPELL_STOLEN_POWER), uint32(SPELL_OVERCHARGED) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        if (_rooted)
        {
            me->SetControlled(false, UNIT_STATE_ROOT);
            _rooted = false;
        }
        _enchants = EnchantClock();
        _setEnchant = Enchant::Fire;
        _draught = DraughtPhase::None;
        _meleeHits.clear();
        _clockMs = 0;
        _draughtDue = 0;
        _streamAt = 0;
        _counterDue = 0;
        _counterBarAt = 0;
        _counterRetryAt = 0;
        _pollMs = 0;
        _reassertMs = 0;
        _stacks = 0;
        _draughts = 0;
        _stolen = 0;
        _landed = 0;
        _sets = 0;
        _finishers = 0;
        _counters = 0;
        _caught = 0;
        _overchargedKills = 0;
        _stolenYelled = false;
        _borrowedYelled = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _floor;
    BossMechanics::SpotBounds const _bounds;
    EnchantClock _enchants;
    Enchant _setEnchant = Enchant::Fire;
    DraughtPhase _draught = DraughtPhase::None;
    std::vector<Stream> _streams;
    std::vector<MeleeHit> _meleeHits;
    std::vector<MechanicHandle> _live;
    MechanicHandle _counterQuiet;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _draughtDue = 0;
    uint64 _streamAt = 0;
    uint64 _counterDue = 0;
    uint64 _counterBarAt = 0;       // the bar's start (0: none)
    uint64 _counterRetryAt = 0;
    uint32 _pollMs = 0;
    uint32 _reassertMs = 0;
    uint32 _stacks = 0;             // Borrowed Power (no cap; the aura shows at most 255)
    uint32 _draughts = 0;
    uint32 _stolen = 0;
    uint32 _landed = 0;
    uint32 _sets = 0;
    uint32 _finishers = 0;
    uint32 _counters = 0;
    uint32 _caught = 0;
    uint32 _overchargedKills = 0;
    bool _heroic = false;
    bool _rooted = false;
    bool _stolenYelled = false;
    bool _borrowedYelled = false;
};

namespace
{
    boss_prince_tortheldrin_rework* FindPrinceAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulPrince::NPC_PRINCE);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_prince_tortheldrin_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "The Prince is not running boss_prince_tortheldrin_rework (check the ScriptName).");
        return ai;
    }

    using Test = boss_prince_tortheldrin_rework::TestMechanic;

    bool Fire(ChatHandler* handler, Test mechanic, char const* what)
    {
        boss_prince_tortheldrin_rework* ai = FindPrinceAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("The Prince: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, DireMaulPrince::NPC_PRINCE, BOSS_PRINCE);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_prince_tortheldrin_rework* ai = FindPrinceAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("The Prince: {}", ai->TestState());
        return true;
    }

    bool HandleEnchant(ChatHandler* handler)
    {
        return Fire(handler, Test::Enchant, "the next enchant (PT1, now)");
    }

    bool HandleSweep(ChatHandler* handler)
    {
        return Fire(handler, Test::Sweep, "Flame Sweep (PT2)");
    }

    bool HandleLance(ChatHandler* handler)
    {
        return Fire(handler, Test::Lance, "Frost Lance (PT3, through his tank)");
    }

    bool HandleStep(ChatHandler* handler)
    {
        return Fire(handler, Test::Step, "Arcane Step (PT4, to the farthest player)");
    }

    bool HandleDraught(ChatHandler* handler)
    {
        return Fire(handler, Test::Draught, "Draught of the Demon (PT5, now)");
    }

    bool HandleCounterspell(ChatHandler* handler)
    {
        return Fire(handler, Test::Counterspell, "Counterspell (PT7, the 2 s bar)");
    }

    bool HandleBorrowed(ChatHandler* handler)
    {
        return Fire(handler, Test::Borrowed, "one Borrowed Power (PT5)");
    }

    bool HandleOvercharge(ChatHandler* handler)
    {
        return Fire(handler, Test::Overcharge, "Overcharged on the selected player (PT6)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",         HandleInfo,         SEC_GAMEMASTER, Console::No },
            { "state",        HandleState,        SEC_GAMEMASTER, Console::No },
            { "enchant",      HandleEnchant,      SEC_GAMEMASTER, Console::No },
            { "sweep",        HandleSweep,        SEC_GAMEMASTER, Console::No },
            { "lance",        HandleLance,        SEC_GAMEMASTER, Console::No },
            { "step",         HandleStep,         SEC_GAMEMASTER, Console::No },
            { "draught",      HandleDraught,      SEC_GAMEMASTER, Console::No },
            { "counterspell", HandleCounterspell, SEC_GAMEMASTER, Console::No },
            { "borrowed",     HandleBorrowed,     SEC_GAMEMASTER, Console::No },
            { "overcharge",   HandleOvercharge,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_prince_tortheldrin_rework()
{
    RegisterDungeonReworkCreatureAI(boss_prince_tortheldrin_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("prince", TestCommands());
}
