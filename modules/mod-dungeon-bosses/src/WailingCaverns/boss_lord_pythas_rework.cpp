/*
 * mod-dungeon-bosses, Wailing Caverns D4: Lord Pythas (3670), the south section's teacher and the third Shared Dream
 * lord, normal (level 20) and heroic (60). Build spec: docs/dungeons/wailing-caverns-rework.md "## Lord Pythas" (Build
 * spec) and "## The Shared Dream"; handoff section 3.5 D4 digest, rules 76-84, the kick table, 3.6, 3.8, 3.9 rows 1
 * and 5, s7 #12 A, #21 A, #28 A, s10. Replaces SmartAI 3670 rows 0-5 (the S0 rev drops them: Lightning Bolt 9532,
 * Druid's Slumber 8040 and Thunderclap 8147 became this slice's copies, Healing Touch 5187 is removed (ruling 35), the
 * aggro line is said here, the death's instance data 1 = 3 is the rework instance's slot 3 DONE). Bound by S0's
 * apps/dbc-tools source/npcs/wailing_caverns/lord_pythas.py binding; the numbers in PythasLogic.h; the texts and the
 * two rod objects in rev_lord_pythas_wailing_caverns.sql.
 *
 * The rules (PythasLogic.h's header has the whole kit): the swing clock (every third swing, landed or thrown as a
 * Lightning Bolt, starts a Thunderstorm), the Thunderclap (heroic: after a Storm Leap), and Druid's Slumber: the Dream
 * Portal, the cloud and the Lightning Rod a dreamer plants, the rod that swallows the next 3 storms (heroic: then
 * overloads); heroic adds the growing storms, charged ground, his rising swing speed and the Eye of the Storm.
 *
 * The Shared Dream is KT-WC's kit through FangLordDream.h, wired as D1 Lady Anacondra proved it: one
 * DungeonKit::DreamFight armed at the pull from LordDreamFight(me, LORD_PYTHAS), this fight's callbacks added before
 * Arm, every end path through the bundle guarded by Armed() and an _ending flag, the rod a DungeonKit::ObjectJobs job
 * made a dream job by DreamJob (its completions queued and handled after its Update), the bots' Fragment rule through
 * Describe. The heroic Fragment of Nightmare stands up with each portal (the bundle's OpenPortal, rule 79).
 *
 * Every firing logs one INFO line "wailing-caverns-build pythas <mechanic> hp=<pct> t=<s> ..."; `.dbtest wailing
 * pythas <mechanic>` fires one (storm, clap, slumber, leap, eye, rod, overload) and `state` prints the clocks.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitObjectJobs.h"
#include "FangLordDream.h"
#include "GameObject.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PythasLogic.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <list>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsPythas;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "pythas";

    // Registered once bound: S0's lord_pythas.py binds 3670 to boss_lord_pythas_rework; this WP's DT rows declare the
    // slice and the three helpers in the same change.
    bool constexpr kBound = true;

    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    uint32 constexpr kDiscAfterLandMs = 1000;       // a normal circle's disc stays this long for the strike's look
    uint32 constexpr kLookStalkerMs = 2500;         // the overload's strike stalker
    float constexpr kFloorProbeAboveYd = 8.f;       // the grid's vmap probe starts this far above his spawn

    enum PythasActions : int32
    {
        ACTION_TEST_STORM = 1,
        ACTION_TEST_CLAP,
        ACTION_TEST_SLUMBER,
        ACTION_TEST_LEAP,
        ACTION_TEST_EYE,
        ACTION_TEST_ROD,
        ACTION_TEST_OVERLOAD,
    };

    enum PythasData : uint32
    {
        DATA_TEST_ENGAGED = 1,
        DATA_TEST_STORMS,
        DATA_TEST_ROD_STORMS,
    };

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool Counts(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }

    Vec2 V(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    uint32 RandBelow(uint32 n)
    {
        return n ? urand(0, n - 1) : 0;
    }
}

// CLEAR6 bug 3: his own leash is the room grown by kPythasBossLeashOutsetYd, so a tank on the room's edge never
// leaves him outside it; the bots' bounds stay the room.
static DungeonKit::ArenaGuardOptions PythasLeashOptions()
{
    DungeonKit::ArenaGuardOptions leash = LeashOptions(kKey);
    leash.bossLeashArena = PythasBossLeashArena();
    return leash;
}

struct boss_lord_pythas_rework : public BossAI
{
    explicit boss_lord_pythas_rework(Creature* creature)
        : BossAI(creature, BOSS_PYTHAS), _arena(PythasArena(), PythasLeashOptions()), _room(PythasArena()),
        _bounds(FloorBounds(BOSS_PYTHAS))
    {
    }

    void Reset() override
    {
        // Before _Reset: the Fragment reports, every dreamer wakes (rule 77). Only once armed: the bundle's release
        // sweeps every dream aura on the map, and a spawn's Reset must never wake another fight's dreamers (D1's
        // pitfall 1).
        _ending = true;         // the release's wakes are no event of the fight (OnDreamerWoke, OnPortalClosed)
        if (_dream.Armed())
            _dream.Reset(me);
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _now = 0;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_PYTHAS;
        Mechanic::BeginEncounter(me, options);

        // The dream (rule 77): KT-WC's bundle from FangLordDream.h, with this fight's callbacks wired in before Arm
        // (the bundle copies the spec).
        DreamPlanNow const plan = DreamPlanFor(me, LORD_PYTHAS);
        _slumberEveryMs = plan.everyMs;
        _slumberAt = plan.firstMs > Tune::kSlumberCastMs ? plan.firstMs - Tune::kSlumberCastMs : 0;
        DungeonKit::DreamFightSpec spec = LordDreamFight(me, LORD_PYTHAS);
        spec.portal.tag = TAG_PORTAL;
        spec.portal.mustMeet = Tune::kPortalMustMeet;      // R-C11 A (CLEAR6; reverses C1 A)
        spec.dream.onEnter = [this](Player* dreamer) { OnDreamerEntered(dreamer); };    // every entry (D3 note 4)
        spec.portal.onClosed = [this](uint32 taken) { OnPortalClosed(taken); };
        spec.dream.onWake = [this](Player* player, ObjectGuid guid, DungeonKit::DreamWake why)
        {
            OnDreamerWoke(player, guid, why);
        };
        _dream.Arm(me, std::move(spec));

        _clapAt = Tune::kClapFirstMs;
        _eyeAt = _heroic ? Tune::kEyeFirstMs : kNever;
        BuildGrid();
        Describe();
        _arena.Engage(me);
        LogPy("engage", Acore::StringFormat("heroic={} who={} places={} first-portal={}ms dream={}ms fragment={} "
            "swing={}ms floor-cells={}", _heroic ? 1 : 0, who ? who->GetName() : "-", plan.places, plan.firstMs,
            plan.dreamLimitMs, plan.fragment ? 1 : 0, me->GetAttackTime(BASE_ATTACK), _grid.FloorCount()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.HoldsEvade(me, why))
            return;     // s10 #9 A, rule 77: a living group member dreams; he holds
        LogPy("evade", Acore::StringFormat("reason={} storms={} swings={} rod-storms={}", uint32(why), _storms,
            _swingsTotal, _rodStormsTotal));
        _ending = true;
        if (_dream.Armed())
            _dream.Evaded(me);  // portal shut, Fragment stood down, every dreamer woken
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogPy("death", Acore::StringFormat("killer={} storms={} swings={} bolts={} claps={} portals={} dreamers={} "
            "rods={} rod-storms={} overloads={} eyes={} leaps={}", killer ? killer->GetName() : "-", _storms,
            _swingsTotal, _bolts, _claps, _portals, _dreamersTotal, _rodsPlanted, _rodStormsTotal, _overloads, _eyes,
            _leaps));
        _ending = true;
        if (_dream.Armed())
            _dream.OwnerDied(me);   // the Fragment is lost with its lord (rule 79); the instance marks it at DONE
        Cleanup("death");
        BossAI::JustDied(killer);
    }

    // His kit units (discs, the cloud, the rod's anchor, the Fragment) are tracked for the cleanup and kept passive: no
    // zone in combat (BossAI's default would pull them in before the dream's phase change; KT-WC's note).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        _dream.OnSummonDied(me, summon);    // the Fragment killed: reported (rule 79)
        BossAI::SummonedCreatureDies(summon, killer);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_STORM:
                StartStorm("test");
                break;
            case ACTION_TEST_CLAP:
                _clapAt = _now;
                break;
            case ACTION_TEST_SLUMBER:
                _slumberAt = _now;
                break;
            case ACTION_TEST_LEAP:
                if (_heroic)
                    _clapAt = _now;
                else
                    StartBar(Bar::Leap);
                break;
            case ACTION_TEST_EYE:
                if (_heroic)
                    _eyeAt = _now;
                else
                    StartBar(Bar::Eye);
                break;
            case ACTION_TEST_ROD:
                PlantRodAt(PickRodSpot(), nullptr, "test");
                break;
            case ACTION_TEST_OVERLOAD:
                if (_rod.up)
                    ScheduleOverload("test");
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
            case DATA_TEST_STORMS:
                return _storms;
            case DATA_TEST_ROD_STORMS:
                return _rod.up ? _rod.stormsLeft : 0;
            default:
                return 0;
        }
    }

    // `.dbtest wailing pythas state`.
    std::string DescribeState()
    {
        return Acore::StringFormat("engaged={} heroic={} t={}s | swings={} storm#{} live-storms={} circles={} | "
            "clap in {} slumber in {} eye in {} | bar={} | rod={} left={} overload={} | dream-rod={} dreamers={} "
            "portal={} | haste-stacks={} attack={}ms | bolts={} claps={} portals={} rods={} overloads={} eyes={} "
            "leaps={}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000, _clock.swings, _storms, _activeStorms.size(),
            _landings.size(), Until(_clapAt, _now), Until(_slumberAt, _now), Until(_eyeAt, _now), BarName(_bar.bar),
            _rod.up ? 1 : 0, _rod.stormsLeft, _overload.pending ? 1 : 0, _dreamRod.up ? 1 : 0,
            _dream.World().Count(), _dream.Portal().IsOpen() ? "open" : "shut",
            DungeonKit::Stacks(me, SPELL_THE_STORM_NEVER_ENDS), me->GetAttackTime(BASE_ATTACK), _bolts, _claps,
            _portals, _rodsPlanted, _overloads, _eyes, _leaps);
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        bool const fighting = UpdateVictim();
        if (!fighting && !_dream.Holding(me))
            return;
        if (!_engaged)
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off his room, or nobody in it for 10 s: evading (the release wakes everyone)

        // The dream, the rod, the storms and their landings move every tick, cast or not; while he holds (every
        // living player dreams) only these run (rule 77: the dream-side beats; the storm falls in the dream too).
        _now += diff;
        _dream.Update(me, diff);
        _rodJobs.Update(me, diff);
        FlushRodDone();
        UpdateStorms();
        UpdateLandings();
        UpdateRod();
        if (!fighting)
            return;

        UpdateLeapFlight();
        CheckBar();     // R-1-S M1 / R-1-N M1: a bar that ended with no hook is cleared before the gate
        if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None || _leap.flying || _leap.waiting)
            return;
        Bar const next = NextBar(_heroic, _now >= _slumberAt, _now >= _clapAt, _now >= _eyeAt);
        if (next != Bar::None)
        {
            StartBar(next);
            if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None)
                return;
        }
        Swing();
    }

    // A bar finished: its effect lands (the clap's and the Eye's hits are the registry's, on the same clock).
    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell)
            return;
        Bar const bar = _bar.bar;
        _bar = BarState{};
        switch (bar)
        {
            case Bar::Slumber:
                OpenPortal();
                break;
            case Bar::Eye:
                me->SetEmoteState(EMOTE_ONESHOT_NONE);
                _eyeLandAt.reset();
                break;
            default:
                break;
        }
    }

    // No bar of his can be interrupted (InterruptFlags 0); if one fails anyway (a death, a charm) its registry shape
    // is canceled and the bar is tried again in a second.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (!spell || !_engaged || _bar.bar == Bar::None || spell->Id != _bar.spell || !me->IsAlive())
            return;
        LogPy("bar-failed", Acore::StringFormat("bar={}", BarName(_bar.bar)));
        DropBar();
    }

    // R-1-N M1: a bar can end with neither OnSpellCast nor OnSpellFailed (Spell::_cast re-runs CheckCast at the bar's
    // end and only finishes on a failure; every bar of his is on himself, so this is a guard, not a known path). A bar
    // with no cast of its spell running is lost: handled as a failed one.
    void CheckBar()
    {
        if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell))
            return;
        LogPy("bar-lost", Acore::StringFormat("bar={} (the cast ended without landing)", BarName(_bar.bar)));
        DropBar();
    }

    // A failed or lost bar: its registry shape canceled, the bar tried again in a second.
    void DropBar()
    {
        if (_bar.shape)
            Mechanic::Cancel(me, _bar.shape);
        switch (_bar.bar)
        {
            case Bar::Slumber:
                _slumberAt = _now + Tune::kBarRetryMs;
                break;
            case Bar::Clap:
                _clapAt = _now + Tune::kBarRetryMs;
                break;
            case Bar::Leap:
                _clapAt = _now + Tune::kBarRetryMs;
                _leap = Leap{};
                break;
            case Bar::Eye:
                me->SetEmoteState(EMOTE_ONESHOT_NONE);
                _eyeAt = _now + Tune::kBarRetryMs;
                _eyeLandAt.reset();
                break;
            default:
                break;
        }
        _bar = BarState{};
    }

    // Heroic Storm Leap: the Bait resolved (the registry's farthest eligible player); he leaps to them.
    void LeapResolved(ObjectGuid picked)
    {
        if (!_engaged || !me->IsAlive())
            return;
        _leap.waiting = false;
        Player* target = picked.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, picked);
        if (!Counts(target) || DungeonKit::IsDreaming(target)
            || !_room.Contains(V(target->GetPosition()), target->GetPositionZ()))
            target = FarthestAwakeInRoom();
        if (!target)
        {
            LogPy("leap-none", "no awake player in his room: he claps where he stands");
            _leap.flying = true;
            _leap.landAt = _now;
            return;
        }
        float const dist = me->GetExactDist2d(target);
        DungeonKit::JumpTo(me, target->GetPosition(), Tune::kLeapSpeedXY, Tune::kLeapMinSpeedZ);
        _leap.flying = true;
        _leap.landAt = _now + LeapFlightMs(dist);
        ++_leaps;
        Talk(EMOTE_LEAP, target);
        LogPy("leap", Acore::StringFormat("target={} dist={:.1f} picked={} flight={}ms", target->GetName(), dist,
            target->GetGUID() == picked ? 1 : 0, _leap.landAt - _now));
    }

private:
    struct BarState
    {
        Bar bar = Bar::None;
        uint32 spell = 0;
        MechanicHandle shape;           // the registry shape the bar warns of (the clap, the Eye)
    };

    struct Storm
    {
        uint32 index = 0;
        uint32 count = 0;               // both worlds
        uint32 dreamCount = 0;          // heroic: dream only
        uint32 everyMs = 0;
        uint32 nextAt = 0;
        uint32 spawned = 0;
        uint32 dreamSpawned = 0;
        std::vector<bool> aimed;
        GuidSet aimedAt;                // players already aimed at this storm
        bool onRod = false;
        bool lastOfRod = false;
    };

    struct Landing
    {
        Position at;
        uint32 landAt = 0;
        bool dream = false;             // dream only (heroic extras)
        ObjectGuid disc;
        MechanicHandle marker;
    };

    struct DreamRod
    {
        bool up = false;
        Position at;
        ObjectGuid object;
        ObjectGuid cloud;
        uint32 job = 0;
    };

    struct PlantedRod
    {
        bool up = false;
        Position at;
        ObjectGuid object;
        ObjectGuid anchor;
        uint32 stormsLeft = 0;
        uint32 endAt = kNever;          // its last storm's last landing
    };

    struct Overload
    {
        bool pending = false;
        uint32 startAt = kNever;
        uint32 landAt = kNever;
        bool registered = false;
        MechanicHandle marker;
        ObjectGuid disc;
    };

    struct Leap
    {
        bool waiting = false;           // the Bait registered, its resolve not seen yet
        uint32 resolveBy = 0;           // past this with no resolve: he claps where he stands
        bool flying = false;
        uint32 landAt = 0;
    };

    void LogPy(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
            uint32(me->GetHealthPct()), _now / 1000, detail.empty() ? "" : " ", detail));
    }

    // A registry callback that reaches this AI through the map (guids only in the lambda; the Fenrus pattern).
    template <class Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnPythas(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (result.fizzled || !map)
                return;
            Creature* pythas = map->GetCreature(guid);
            if (!pythas || !pythas->IsAlive() || !pythas->IsAIEnabled)
                return;
            if (auto* ai = dynamic_cast<boss_lord_pythas_rework*>(pythas->AI()))
                fn(*ai, result);
        };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's players and the floor
    // ----------------------------------------------------------------------------------------------------------------

    // The players of his fight: alive, in combat with him or dreaming his dream (either world: a dreamer's threat ref
    // is offline); `awakeOnly` leaves the dreamers out (rule 78).
    std::vector<Player*> FightPlayers(bool awakeOnly) const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!Counts(p) || !(p->IsInCombatWith(me) || _dream.World().IsDreaming(p)))
                continue;
            if (awakeOnly && DungeonKit::IsDreaming(p))
                continue;
            out.push_back(p);
        }
        return out;
    }

    Player* FarthestAwakeInRoom() const
    {
        Player* best = nullptr;
        float bestDist = -1.f;
        for (Player* p : FightPlayers(true))
        {
            if (!_room.Contains(V(p->GetPosition()), p->GetPositionZ()))
                continue;
            float const d = me->GetExactDist2d(p);
            if (d > bestDist || (d == bestDist && best && p->GetGUID() < best->GetGUID()))
            {
                bestDist = d;
                best = p;
            }
        }
        return best;
    }

    // Rule 82, s7 #21 A: his room's 1 yd floor cells (the room polygon and z band, the vmap floor) and their clearance,
    // read once a pull.
    void BuildGrid()
    {
        if (_grid.Size())
            return;
        Map* map = me->GetMap();
        float const zMin = _room.ZMin();
        float const zMax = _room.ZMax();
        float const probeZ = std::min(zMax, kPythasSpawn.z + kFloorProbeAboveYd);
        Arena const room = _room;
        std::span<Vec2 const> const polygon(room.regions.front().polygon);
        _grid = BuildFloorGrid(polygon, [map, room, zMin, probeZ](Vec2 c) -> std::optional<float>
        {
            float const h = map->GetHeight(kPhaseAwake, c.x, c.y, probeZ, true, probeZ - zMin);
            if (h <= INVALID_HEIGHT + 1.f || !room.Contains(c, h))
                return std::nullopt;
            return h;
        });
        LogPy("floor-grid", Acore::StringFormat("cells={} floor={} sqyd", _grid.Size(), _grid.FloorCount()));
    }

    // A uniform floor spot in a ring round `center` on his level (rule 82); nullopt when no cell qualifies.
    // `avoid`: a live portal no cell may land a storm circle over (R-C11 A).
    std::optional<Position> PickFloor(Vec2 center, float minYd, float maxYd, float clearYd, float refZ,
        std::optional<Vec2> avoid = std::nullopt) const
    {
        std::vector<std::size_t> cells = CellsInRing(_grid, center, minYd, maxYd, refZ, Tune::kSameLevelYd, clearYd);
        DropCellsNearPortal(_grid, cells, avoid);
        std::optional<std::size_t> const cell = PickCell(cells, RandBelow);
        if (!cell)
            return std::nullopt;
        Vec2 const p = Jitter(_grid.Center(*cell), float(rand_norm()), float(rand_norm()));
        return Position(p.x, p.y, _grid.z[*cell], 0.f);
    }

    std::optional<float> FloorZAt(Vec2 p, float refZ) const
    {
        std::optional<std::size_t> const i = _grid.IndexOf(p);
        if (!i || !_grid.Has(*i) || std::fabs(_grid.z[*i] - refZ) > Tune::kSameLevelYd)
            return std::nullopt;
        return _grid.z[*i];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PY1 the swing clock (F37): every swing ready either lands (melee) or is thrown as a Lightning Bolt when nobody
    // is in reach; both count. A cast (the bars) holds it: the wind-ups are not swings.
    // ----------------------------------------------------------------------------------------------------------------
    void Swing()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !me->isAttackReady(BASE_ATTACK))
            return;
        bool const thrown = !me->IsWithinMeleeRange(victim);
        if (thrown)
            ThrowBolt(victim);
        else
            me->AttackerStateUpdate(victim);
        me->resetAttackTimer(BASE_ATTACK);
        ++_swingsTotal;
        uint32 const stacks = _clock.OnSwing();
        if (stacks)
        {
            DungeonKit::AddStacks(me, SPELL_GATHERING_STORM, 1, me, Tune::kSwingsPerStorm);
            if (stacks >= 2 && !me->HasAura(SPELL_GATHERING_STORM_ORBS))
                me->CastSpell(me, SPELL_GATHERING_STORM_ORBS, true);
            return;
        }
        me->RemoveAurasDueToSpell(SPELL_GATHERING_STORM);
        me->RemoveAurasDueToSpell(SPELL_GATHERING_STORM_ORBS);
        StartStorm(thrown ? "thrown" : "swing");
    }

    // PY5: a swing's damage as a bolt at his victim (a copy of 9532, instant, triggered).
    void ThrowBolt(Unit* victim)
    {
        int32 const bp = int32(me->CalculateDamage(BASE_ATTACK, false, true));
        me->CastCustomSpell(victim, SPELL_LIGHTNING_BOLT, &bp, nullptr, nullptr, true);
        ++_bolts;
        LogPy("bolt", Acore::StringFormat("target={} dmg={} dist={:.1f} bolts={}", victim->GetName(), bp,
            me->GetExactDist2d(victim), _bolts));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PY1 the Thunderstorm
    // ----------------------------------------------------------------------------------------------------------------
    void StartStorm(char const* why)
    {
        Storm s;
        s.index = ++_storms;
        s.count = StormCircles(_heroic, s.index);
        s.dreamCount = DreamExtraCircles(_heroic, s.count);
        s.everyMs = CircleEveryMs(s.count);
        s.nextAt = _now;
        s.aimed = AimedCircles(s.count, Tune::kAimedPerStorm, RandBelow);
        if (_rod.up && _rod.stormsLeft > 0)
        {
            s.onRod = true;
            --_rod.stormsLeft;
            s.lastOfRod = _rod.stormsLeft == 0;
            ++_rodStormsTotal;
        }
        _activeStorms.push_back(s);
        LogPy("storm", Acore::StringFormat("why={} n={} circles={} dream-extra={} every={}ms on-rod={} rod-left={}",
            why, s.index, s.count, s.dreamCount, s.everyMs, s.onRod ? 1 : 0, _rod.up ? _rod.stormsLeft : 0));
    }

    void UpdateStorms()
    {
        for (auto it = _activeStorms.begin(); it != _activeStorms.end();)
        {
            Storm& s = *it;
            while (_now >= s.nextAt && (s.spawned < s.count || s.dreamSpawned < s.dreamCount))
            {
                if (s.spawned < s.count)
                {
                    SpawnCircle(s, s.spawned, false);
                    ++s.spawned;
                }
                if (s.dreamSpawned < s.dreamCount)
                {
                    SpawnCircle(s, s.dreamSpawned, true);
                    ++s.dreamSpawned;
                }
                s.nextAt += s.everyMs;
            }
            if (s.spawned >= s.count && s.dreamSpawned >= s.dreamCount)
            {
                StormDone(s);
                it = _activeStorms.erase(it);
            }
            else
                ++it;
        }
    }

    // The storm's last circle is out: heroic, he swings 5% faster; the rod's third storm sets its end.
    void StormDone(Storm const& s)
    {
        if (_heroic)
            DungeonKit::AddStacks(me, SPELL_THE_STORM_NEVER_ENDS, 1, me, Tune::kHasteStackCeiling);
        if (s.lastOfRod && _rod.up)
            _rod.endAt = _now + Tune::kCircleWarnMs;
        LogPy("storm-done", Acore::StringFormat("n={} haste-stacks={} attack={}ms", s.index,
            DungeonKit::Stacks(me, SPELL_THE_STORM_NEVER_ENDS), me->GetAttackTime(BASE_ATTACK)));
    }

    // Where circle `i` of storm `s` falls: on the rod (while it swallows storms), at an aimed player's feet, or a
    // uniform floor spot within 20 yd of him (rule 82).
    std::optional<Position> CircleSpot(Storm& s, uint32 i, bool dream, char const*& how)
    {
        if (s.onRod && !dream && _rod.up)
        {
            how = "rod";
            return _rod.at;
        }
        std::optional<Vec2> const portal = dream ? std::nullopt : LivePortal();      // R-C11 A: off the live portal
        if (!dream && i < s.aimed.size() && s.aimed[i])
        {
            // The tank included (s7 #30 h A); both worlds (the storm falls in the dream too); a player not yet aimed
            // at by this storm first; never one at the live portal (R-C11 A: a random spot instead).
            std::vector<Player*> pool = FightPlayers(false);
            std::erase_if(pool, [&portal](Player* p) { return !ClearOfPortal(V(p->GetPosition()), portal); });
            std::vector<Player*> fresh;
            for (Player* p : pool)
                if (s.aimedAt.find(p->GetGUID()) == s.aimedAt.end())
                    fresh.push_back(p);
            std::vector<Player*> const& from = fresh.empty() ? pool : fresh;
            if (!from.empty())
            {
                Player* target = from[RandBelow(uint32(from.size()))];
                s.aimedAt.insert(target->GetGUID());
                how = "aimed";
                return target->GetPosition();
            }
        }
        how = dream ? "dream" : "random";
        std::optional<Position> spot = PickFloor(V(me->GetPosition()), 0.f, Tune::kStormDiscYd, 0.f,
            me->GetPositionZ(), portal);
        if (!spot && portal)
            spot = PickFloor(V(me->GetPosition()), 0.f, Tune::kStormDiscYd, 0.f, me->GetPositionZ());

        if (!spot)
        {
            how = "fallback";
            LogPy("floor-fallback", Acore::StringFormat("what=circle at=({:.1f}, {:.1f}) no floor within {:.0f} yd",
                me->GetPositionX(), me->GetPositionY(), Tune::kStormDiscYd));
            spot = me->GetPosition();
        }
        return spot;
    }

    void SpawnCircle(Storm& s, uint32 i, bool dream)
    {
        char const* how = "random";
        std::optional<Position> const spot = CircleSpot(s, i, dream, how);
        if (!spot)
            return;
        float const pct = Tune::kCirclePct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*spot), Tune::kCircleRadiusYd,
            Ms(Tune::kCircleWarnMs));
        if (!ref.IsValid())
            return;
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_THUNDERSTORM).Weakened()
            .Within(_bounds).Tag(dream ? TAG_STORM_DREAM : TAG_STORM);
        ApplyDreamSide(ref, dream ? DungeonKit::DreamSide::Dream : DungeonKit::DreamSide::Both);   // rule 78
        Landing l;
        l.at = *spot;
        l.landAt = _now + Tune::kCircleWarnMs;
        l.dream = dream;
        l.marker = ref.Handle();
        if (Creature* disc = Disc(*spot, Tune::kCircleRadiusYd, dream ? kPhaseDream : kPhaseBoth,
            Tune::kCircleWarnMs + (_heroic ? Tune::kChargedLifeMs : kDiscAfterLandMs)))
            l.disc = disc->GetGUID();
        _landings.push_back(l);
        if (s.index <= 2 || i == 0)
            LogPy("circle", Acore::StringFormat("n={} i={} how={} dream={} at=({:.1f}, {:.1f})", s.index, i, how,
                dream ? 1 : 0, spot->GetPositionX(), spot->GetPositionY()));
    }

    Creature* Disc(Position const& at, float radius, uint32 phaseMask, uint32 lifeMs)
    {
        if (_liveDiscs >= Tune::kLiveDiscCap)
        {
            if (!_discCapLogged)
                LogPy("disc-cap", Acore::StringFormat("live={} (the looks only; the circles still land)",
                    _liveDiscs));
            _discCapLogged = true;
            return nullptr;
        }
        TempSummon* disc = me->SummonCreature(NPC_STORM_DISC, at, TEMPSUMMON_TIMED_DESPAWN, lifeMs);
        if (!disc)
            return nullptr;
        disc->SetPhaseMask(phaseMask, true);
        disc->SetDisplayId(kDisplayLightningDisc, DiscScale(radius));   // one call: a display change resets the scale
        ++_liveDiscs;
        return disc;
    }

    // A circle lands: the strike's look; heroic, 5 s of charged ground in its world.
    void UpdateLandings()
    {
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Landing const l = *it;
            it = _landings.erase(it);
            if (_liveDiscs)
                --_liveDiscs;
            if (Creature* disc = l.disc.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, l.disc))
                disc->CastSpell(disc, SPELL_STORM_STRIKE_LOOK, true);
            if (!_heroic)
                continue;
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(l.at), Tune::kCircleRadiusYd,
                Ms(Tune::kChargedTickMs));
            if (!ref.IsValid())
                continue;
            ref.Persistent(Ms(Tune::kChargedLifeMs - Tune::kChargedTickMs), Ms(Tune::kChargedTickMs))
                .Damage(Tune::kChargedPct).TankDamage(Tune::kChargedPct).School(SPELL_SCHOOL_NATURE)
                .Spell(SPELL_CHARGED_GROUND).NoFillTimer().Within(_bounds).Tag(TAG_CHARGED);
            ApplyDreamSide(ref, l.dream ? DungeonKit::DreamSide::Dream : DungeonKit::DreamSide::Both);
            Track(ref.Handle());
        }
    }

    void Track(MechanicHandle h)
    {
        if (!h)
            return;
        _handles.push_back(h);
        if (_handles.size() > Tune::kLiveHandleCap)
            _handles.erase(_handles.begin());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bars: Druid's Slumber, the Thunderclap, heroic Storm Leap and the Eye of the Storm
    // ----------------------------------------------------------------------------------------------------------------
    bool CastBar(Bar bar, uint32 spell)
    {
        SpellCastResult const r = me->CastSpell(me, spell, false);
        if (r != SPELL_CAST_OK)
        {
            LogPy("bar-refused", Acore::StringFormat("bar={} result={}", BarName(bar), uint32(r)));
            return false;
        }
        _bar.bar = bar;
        _bar.spell = spell;
        _bar.shape = {};
        return true;
    }

    void StartBar(Bar bar)
    {
        switch (bar)
        {
            case Bar::Slumber:
                _slumberAt = _now + _slumberEveryMs;
                Talk(EMOTE_SLUMBER);
                Talk(SAY_SLUMBER);
                if (!CastBar(Bar::Slumber, SPELL_DRUIDS_SLUMBER))
                    _slumberAt = _now + Tune::kBarRetryMs;
                else
                    LogPy("slumber", Acore::StringFormat("next={}ms", _slumberEveryMs));
                break;
            case Bar::Clap:
                _clapAt = _now + Tune::kClapEveryMs(_heroic);
                StartClap("timer");
                break;
            case Bar::Leap:
                _clapAt = _now + Tune::kClapEveryMs(_heroic);
                StartLeap();
                break;
            case Bar::Eye:
            {
                uint32 const want = _now;
                std::optional<uint32> const overloadLand = _overload.pending ? std::optional<uint32>(_overload.landAt)
                    : std::nullopt;
                uint32 const start = EyeStartAt(want, overloadLand);
                if (start > _now)
                {
                    _eyeAt = start;
                    LogPy("eye-delayed", Acore::StringFormat("by={}ms overload-land-in={}ms", start - _now,
                        Until(_overload.landAt, _now)));
                    return;
                }
                _eyeAt = _now + Tune::kEyeEveryMs;
                StartEye();
                break;
            }
            default:
                break;
        }
    }

    // PY2: the 2 s wind-up (he stands still; the bar is not a swing), then 10 yd round him: a RunOut measured from him
    // on every awake player of the fight (rule 78: the clap is the waking world's), the Magic slow as its rider.
    void StartClap(char const* why)
    {
        GuidSet awake;
        for (Player* p : FightPlayers(true))
            awake.insert(p->GetGUID());
        if (awake.empty())
        {
            LogPy("clap-skipped", "nobody awake");
            return;
        }
        if (!CastBar(Bar::Clap, SPELL_THUNDERCLAP))
        {
            _clapAt = _now + Tune::kBarRetryMs;
            return;
        }
        float const pct = Tune::kClapPct(_heroic);
        MechanicRef ref = Mechanic::RunOut(me, nullptr, Tune::kClapRadiusYd, Ms(Tune::kClapWindupMs));
        ref.Targets(awake).From(BossMechanics::MeasuredFrom::Owner).Damage(pct).TankDamage(pct)
            .School(SPELL_SCHOOL_NATURE).Spell(SPELL_THUNDERCLAP_HIT).Weakened().Rider(SPELL_THUNDERCLAP_SLOW)
            .Within(_bounds).Tag(TAG_CLAP);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);
        _bar.shape = ref.Handle();
        ++_claps;
        LogPy("clap", Acore::StringFormat("why={} pct={:.0f} awake={} claps={}", why, pct, awake.size(), _claps));
    }

    // PY2 heroic: the leap's bar and its Bait (the farthest awake player); the jump on the resolve, the clap at the
    // landing (UpdateLeapFlight).
    void StartLeap()
    {
        if (FightPlayers(true).empty())
        {
            LogPy("leap-skipped", "nobody awake");
            return;
        }
        if (!CastBar(Bar::Leap, SPELL_STORM_LEAP))
        {
            _clapAt = _now + Tune::kBarRetryMs;
            return;
        }
        MechanicRef ref = Mechanic::Bait(me, BossMechanics::BaitRule::Farthest(), Tune::kLeapOthersYd,
            Ms(Tune::kLeapBarMs));
        ref.Within(_bounds).Tag(TAG_LEAP)
            .OnResolve(OnPythas([](boss_lord_pythas_rework& ai, BossMechanics::ResolveResult const& r)
            {
                ai.LeapResolved(r.picked);
            }));
        ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);
        _bar.shape = ref.Handle();
        _leap = Leap{};
        _leap.waiting = true;
        _leap.resolveBy = _now + Tune::kLeapBarMs + Tune::kLeapFlightPadMs + 1000;
        LogPy("leap-bar", Acore::StringFormat("others={:.0f}yd", Tune::kLeapOthersYd));
    }

    void UpdateLeapFlight()
    {
        if (_leap.waiting && _now >= _leap.resolveBy)
        {
            LogPy("leap-unresolved", "no Bait resolve: he claps where he stands");
            _leap = Leap{};
            _leap.flying = true;
            _leap.landAt = _now;
        }
        if (!_leap.flying || _now < _leap.landAt)
            return;
        _leap = Leap{};
        me->CastSpell(me, SPELL_STORM_LEAP_LAND, true);
        StartClap("leap");
    }

    // PY4 heroic: the 2.5 s spin, then 6-25 yd round him (awake only).
    void StartEye()
    {
        if (!CastBar(Bar::Eye, SPELL_EYE_OF_THE_STORM))
        {
            _eyeAt = _now + Tune::kBarRetryMs;
            return;
        }
        me->SetEmoteState(Emote(kEmoteStateWhirlwind));
        MechanicRef ref = Mechanic::Donut(me, BossMechanics::Anchor(static_cast<Unit const*>(me)), Tune::kEyeInnerYd,
            Tune::kEyeOuterYd, Ms(Tune::kEyeCastMs));
        ref.Damage(Tune::kEyePct).TankDamage(Tune::kEyePct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_EYE_HIT)
            .Weakened().Within(_bounds).Tag(TAG_EYE);
        ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);
        _bar.shape = ref.Handle();
        _eyeLandAt = _now + Tune::kEyeCastMs;
        ++_eyes;
        Talk(EMOTE_EYE);
        LogPy("eye", Acore::StringFormat("eyes={} overload-pending={}", _eyes, _overload.pending ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PY3 the Shared Dream: the portal, the cloud and the rod in the dream, the rod planted, its storms, the overload
    // ----------------------------------------------------------------------------------------------------------------

    // s7 #21 A: the plan's spot while he stands 10-20 yd from it, else the floor point 15 yd from him nearest it.
    Position PortalSpot() const
    {
        DreamPlanNow const plan = DreamPlanFor(me, LORD_PYTHAS);
        Vec2 const him = V(me->GetPosition());
        if (PlanSpotFits(DungeonKit::Distance(him, V(plan.portal))))
            return plan.portal;
        for (Vec2 const& c : PortalRing(him, V(plan.portal)))
            if (std::optional<float> const z = FloorZAt(c, me->GetPositionZ()))
                return Position(c.x, c.y, *z, std::atan2(him.y - c.y, him.x - c.x));
        LogPy("portal-spot-fallback", "no floor 15 yd round him: the plan's spot");
        return plan.portal;
    }

    // s7 #21 A: the cloud and the rod 20-25 yd from him, uniform over the floor cells of the ring (heroic first with
    // the overload's 15 yd clearance), widened to 15-30 yd when none (logged), NM's default spot last.
    Position PickRodSpot()
    {
        Vec2 const him = V(me->GetPosition());
        for (RodRing const& ring : RodRings(_heroic))
        {
            if (std::optional<Position> const spot = PickFloor(him, ring.minYd, ring.maxYd, ring.clearYd,
                me->GetPositionZ()))
            {
                LogPy("rod-spot", Acore::StringFormat("ring={} at=({:.1f}, {:.1f}) dist={:.1f} bearing-from-spawn="
                    "{:.0f}", ring.name, spot->GetPositionX(), spot->GetPositionY(),
                    DungeonKit::Distance(him, V(*spot)), BearingFromSpawnDeg(V(*spot))));
                if (std::string_view(ring.name) != "ring" && std::string_view(ring.name) != "ring-clear15")
                    LogPy("rod-spot-widened", ring.name);
                return *spot;
            }
        }
        float z = me->GetPositionZ();
        if (std::optional<float> const fz = FloorZAt(Tune::kRodDefault, z))
            z = *fz;
        LogPy("rod-spot-fallback", "no floor cell in any ring: NM's default (13.3, -232.6)");
        return Position(Tune::kRodDefault.x, Tune::kRodDefault.y, z, 0.f);
    }

    // The open portal's spot (R-C11 A: the storm keeps off it), nullopt while none is open.
    std::optional<Vec2> LivePortal()
    {
        return _dream.Portal().IsOpen() ? _portalAt : std::nullopt;
    }

    void OpenPortal()
    {
        Position const at = PortalSpot();
        GameObject* portal = _dream.OpenPortal(me, at);
        _portalAt = V(at);
        ++_portals;
        LogPy("portal", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) ok={} fragment={}", at.GetPositionX(),
            at.GetPositionY(), at.GetPositionZ(), portal ? 1 : 0, _dream.Carried().IsUp() ? 1 : 0));
        if (portal)
            OpenDreamRod();
    }

    // The cloud (a stalker with SV 8999) and the rod (GO 301549, the 1 s use) under it in the dream; a dream job: the
    // humans' use, the dreaming bots' held 1 s Soak (eligible Dreaming, drawn in phase 2).
    void OpenDreamRod()
    {
        DropDreamRod("replaced");
        Position const at = PickRodSpot();
        GameObject* rod = _dream.World().SummonDreamObject(me, GO_LIGHTNING_ROD, at, kPhaseDream,
            Tune::kDreamObjectLifeSec);
        if (!rod)
        {
            LogPy("rod-refused", "the dream rod did not summon");
            return;
        }
        _dreamRod.up = true;
        _dreamRod.at = at;
        _dreamRod.object = rod->GetGUID();
        if (Creature* cloud = _dream.World().SummonDream(me, NPC_STORM_CLOUD, at, kPhaseDream))
        {
            cloud->CastSpell(cloud, SPELL_STORM_CLOUD, true);
            _dreamRod.cloud = cloud->GetGUID();
        }
        DungeonKit::ObjectJobSpec spec;
        spec.useSpell = SPELL_PLANT_THE_ROD;
        spec.doneAura = SPELL_ROD_PLANTED;
        spec.useRangeYd = Tune::kRodUseRangeYd;
        spec.radius = Tune::kRodSoakYd;
        spec.dwell = Ms(Tune::kRodUseMs);
        spec.tag = TAG_ROD;
        spec.onDone = [this](Player* taker, GameObject* /*object*/)
        {
            _rodDone.push_back(taker ? taker->GetGUID() : ObjectGuid::Empty);    // handled after the jobs' Update
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "rod";
        _dreamRod.job = _rodJobs.Open(me, rod, DreamJob(std::move(spec)));
        if (_dreamRod.job)
            _rodJobs.NameForBots(me, _dreamRod.job);
        LogPy("dream-rod", Acore::StringFormat("at=({:.1f}, {:.1f}) job={}", at.GetPositionX(), at.GetPositionY(),
            _dreamRod.job));
    }

    void DropDreamRod(char const* why)
    {
        if (!_dreamRod.up)
            return;
        if (_dreamRod.job)
            _rodJobs.Close(me, _dreamRod.job);
        if (GameObject* go = ObjectAccessor::GetGameObject(*me, _dreamRod.object))
            go->DespawnOrUnsummon();
        if (Creature* cloud = ObjectAccessor::GetCreature(*me, _dreamRod.cloud))
            cloud->DespawnOrUnsummon();
        LogPy("dream-rod-gone", why);
        _dreamRod = DreamRod{};
    }

    // The rod's completions caught in the jobs' Update this tick (never mutate a job from its own onDone: D1's
    // pitfall 3): the planter wakes clean (the job), the rod stands in the waking world.
    void FlushRodDone()
    {
        if (_rodDone.empty())
            return;
        std::vector<ObjectGuid> done;
        done.swap(_rodDone);
        for (ObjectGuid const& guid : done)
        {
            if (!_dreamRod.up)
                continue;
            Player* planter = guid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, guid);
            Position const at = _dreamRod.at;
            _dreamRod.job = 0;              // the job closed itself (closeOnDone)
            DropDreamRod("planted");
            PlantRodAt(at, planter, "job");
            if (planter)
                _dream.World().Wake(me, planter, DungeonKit::DreamWake::Job);
        }
    }

    void PlantRodAt(Position const& at, Player* planter, char const* why)
    {
        if (_rod.up)
            FinishRod("replaced");
        GameObject* rod = _dream.World().SummonDreamObject(me, GO_PLANTED_ROD, at, kPhaseAwake,
            Tune::kPlantedLifeSec);
        _rod = PlantedRod{};
        _rod.up = true;
        _rod.at = at;
        _rod.object = rod ? rod->GetGUID() : ObjectGuid::Empty;
        _rod.stormsLeft = Tune::kRodStorms;
        if (TempSummon* anchor = me->SummonCreature(NPC_ROD_ANCHOR, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            anchor->SetPhaseMask(kPhaseAwake, true);
            anchor->CastSpell(anchor, SPELL_ROD_CHARGE, true);
            _rod.anchor = anchor->GetGUID();
        }
        ++_rodsPlanted;
        Talk(EMOTE_ROD);
        LogPy("rod-planted", Acore::StringFormat("why={} by={} bot={} at=({:.1f}, {:.1f}) storms={} rods={}", why,
            planter ? planter->GetName() : "-", planter && IsBotPlayer(planter) ? 1 : 0, at.GetPositionX(),
            at.GetPositionY(), _rod.stormsLeft, _rodsPlanted));
    }

    // The rod's last storm has landed: normal, it is spent; heroic, it overloads.
    void UpdateRod()
    {
        if (_rod.up && _rod.endAt != kNever && _now >= _rod.endAt && !_overload.pending)
        {
            if (_heroic)
                ScheduleOverload("third-storm");
            else
                FinishRod("spent");
        }
        if (!_overload.pending)
            return;
        if (!_overload.registered && _now >= _overload.startAt)
            RegisterOverload();
        if (_overload.registered && _now >= _overload.landAt)
        {
            if (Creature* anchor = ObjectAccessor::GetCreature(*me, _rod.anchor))
                anchor->CastSpell(anchor, SPELL_STORM_STRIKE_LOOK, true);
            ++_overloads;
            LogPy("overload-landed", Acore::StringFormat("overloads={}", _overloads));
            _overload = Overload{};
            FinishRod("overloaded");
        }
    }

    // PY3 heroic: 15 yd round the rod, 3 s, landing never within 3 s of the Eye (either side, PythasLogic.h).
    void ScheduleOverload(char const* why)
    {
        if (!_rod.up || _overload.pending)
            return;
        std::optional<uint32> eyeLand = _eyeLandAt;
        if (!eyeLand && _eyeAt != kNever)
            eyeLand = _eyeAt + Tune::kEyeCastMs;
        uint32 const land = OverloadLandAt(_now + Tune::kOverloadWarnMs, eyeLand);
        _overload.pending = true;
        _overload.landAt = land;
        _overload.startAt = land - Tune::kOverloadWarnMs;
        _rod.endAt = kNever;
        LogPy("overload-scheduled", Acore::StringFormat("why={} land-in={}ms eye-land-in={}", why, land - _now,
            eyeLand ? Until(*eyeLand, _now) : std::string("none")));
    }

    void RegisterOverload()
    {
        _overload.registered = true;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(_rod.at), Tune::kOverloadRadiusYd,
            Ms(Tune::kOverloadWarnMs));
        if (ref.IsValid())
        {
            ref.Damage(Tune::kOverloadPct).TankDamage(Tune::kOverloadPct).School(SPELL_SCHOOL_NATURE)
                .Spell(SPELL_ROD_OVERLOAD).Weakened().Within(_bounds).Tag(TAG_OVERLOAD);
            ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);      // the rod stands in the waking world
            _overload.marker = ref.Handle();
        }
        if (Creature* disc = Disc(_rod.at, Tune::kOverloadRadiusYd, kPhaseAwake, Tune::kOverloadWarnMs + 500))
            _overload.disc = disc->GetGUID();
        LogPy("overload", Acore::StringFormat("at=({:.1f}, {:.1f}) r={:.0f} pct={:.0f}", _rod.at.GetPositionX(),
            _rod.at.GetPositionY(), Tune::kOverloadRadiusYd, Tune::kOverloadPct));
    }

    void FinishRod(char const* why)
    {
        if (!_rod.up)
            return;
        if (_overload.pending)
        {
            if (_overload.marker)
                Mechanic::Cancel(me, _overload.marker);
            if (Creature* disc = ObjectAccessor::GetCreature(*me, _overload.disc))
                disc->DespawnOrUnsummon();
            _overload = Overload{};
        }
        if (GameObject* go = ObjectAccessor::GetGameObject(*me, _rod.object))
            go->DespawnOrUnsummon();
        if (Creature* anchor = ObjectAccessor::GetCreature(*me, _rod.anchor))
            anchor->DespawnOrUnsummon(Ms(kLookStalkerMs));
        LogPy("rod-gone", Acore::StringFormat("why={} storms-left={}", why, _rod.stormsLeft));
        _rod = PlantedRod{};
        for (Storm& s : _activeStorms)
            s.lastOfRod = false;
    }

    // The world's onEnter: the job is the rod already lying under the cloud.
    void OnDreamerEntered(Player* dreamer)
    {
        if (!dreamer)
            return;
        ++_dreamersTotal;
        LogPy("dreamer", Acore::StringFormat("dreamer={} bot={} rod={}", dreamer->GetName(),
            IsBotPlayer(dreamer) ? 1 : 0, _dreamRod.up ? 1 : 0));
        if (!_dreamRod.up)
            OpenDreamRod();
    }

    // The world's onWake (after the kit's Fragment report). The stake is the storm itself: an unplanted rod leaves no
    // shelter; the dream's rod goes when its dream is over.
    void OnDreamerWoke(Player* /*player*/, ObjectGuid guid, DungeonKit::DreamWake why)
    {
        LogPy("dream-woke", Acore::StringFormat("dreamer={} why={} rod-planted={}", guid.ToString(),
            DungeonKit::DreamWakeName(why), why == DungeonKit::DreamWake::Job ? 1 : 0));
        if (!_engaged || _ending)
            return;     // the fight's end (D1's pitfall 2): Cleanup clears the rods
        if (!_dream.Portal().IsOpen() && _dream.World().Count() == 0)
            DropDreamRod("dream-over");
    }

    // The portal's onClosed: nobody went in, so the storm goes unchecked (no rod this cycle).
    void OnPortalClosed(uint32 taken)
    {
        LogPy("portal-closed", Acore::StringFormat("taken={} {}", taken, taken ? "" : "storm-unchecked"));
        if (!_engaged || _ending)
            return;
        if (!taken || _dream.World().Count() == 0)
            DropDreamRod(taken ? "dream-over" : "nobody-went");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------
    void Describe()
    {
        BossMechanics::Descriptor d;
        // s7 #28 A: no interrupt on this boss; his bars cannot be interrupted (do not spend a kick on them). The clap's
        // slow is Magic: a dispel is the reward.
        for (uint32 spell : { uint32(SPELL_DRUIDS_SLUMBER), uint32(SPELL_THUNDERCLAP), uint32(SPELL_STORM_LEAP),
            uint32(SPELL_EYE_OF_THE_STORM) })
            d.interrupts.emplace_back(uint32(NPC_PYTHAS), spell, uint8(0));
        d.dispels.emplace_back(uint32(SPELL_THUNDERCLAP_SLOW), 1);
        _dream.Describe(d);     // s10 #12 A: the bots never attack the Fragment of Nightmare
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: everything of the pull in one place: the bar, the storms, the landings, the rods, the overload, his auras,
    // the clocks and counters, the leash. The dream bundle's end paths run before this.
    void Cleanup(char const* why)
    {
        bool const casting = _bar.bar != Bar::None;
        if (_bar.shape)
            Mechanic::Cancel(me, _bar.shape);
        _bar = BarState{};
        if (casting && me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        me->SetEmoteState(EMOTE_ONESHOT_NONE);
        for (Landing const& l : _landings)
        {
            if (l.marker)
                Mechanic::Cancel(me, l.marker);
            if (Creature* disc = l.disc.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, l.disc))
                disc->DespawnOrUnsummon();
        }
        _landings.clear();
        for (MechanicHandle const& h : _handles)
            Mechanic::Cancel(me, h);
        _handles.clear();
        _activeStorms.clear();
        _rodJobs.Clear(me);
        _dreamRod.job = 0;
        DropDreamRod(why);
        FinishRod(why);
        _rodDone.clear();
        for (uint32 aura : { uint32(SPELL_GATHERING_STORM), uint32(SPELL_GATHERING_STORM_ORBS),
            uint32(SPELL_THE_STORM_NEVER_ENDS) })
            me->RemoveAurasDueToSpell(aura);
        if (_engaged)
            LogPy("cleanup", Acore::StringFormat("why={}", why));
        _engaged = false;
        _now = 0;
        _clock = SwingClock{};
        _leap = Leap{};
        _overload = Overload{};
        _eyeLandAt.reset();
        _clapAt = _slumberAt = _eyeAt = kNever;
        _storms = _swingsTotal = _bolts = _claps = _portals = _dreamersTotal = _rodsPlanted = _rodStormsTotal = 0;
        _overloads = _eyes = _leaps = 0;
        _liveDiscs = 0;
        _discCapLogged = false;
        _arena.Reset();
        _ending = false;
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    FloorGrid _grid;
    DungeonKit::DreamFight _dream;
    DungeonKit::ObjectJobs _rodJobs;
    std::vector<ObjectGuid> _rodDone;
    std::list<Storm> _activeStorms;
    std::vector<Landing> _landings;
    std::vector<MechanicHandle> _handles;
    DreamRod _dreamRod;
    PlantedRod _rod;
    Overload _overload;
    Leap _leap;
    BarState _bar;
    SwingClock _clock;
    std::optional<uint32> _eyeLandAt;
    uint32 _now = 0;
    uint32 _clapAt = kNever;
    uint32 _slumberAt = kNever;
    uint32 _eyeAt = kNever;
    uint32 _slumberEveryMs = 30000;
    uint32 _storms = 0;
    uint32 _swingsTotal = 0;
    uint32 _bolts = 0;
    uint32 _claps = 0;
    uint32 _portals = 0;
    std::optional<Vec2> _portalAt;
    uint32 _dreamersTotal = 0;
    uint32 _rodsPlanted = 0;
    uint32 _rodStormsTotal = 0;
    uint32 _overloads = 0;
    uint32 _eyes = 0;
    uint32 _leaps = 0;
    uint32 _liveDiscs = 0;
    bool _discCapLogged = false;
    bool _ending = false;               // an end path (reset, evade, death) is releasing the dream
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_lord_pythas_rework* PythasAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_PYTHAS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lord_pythas_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Lord Pythas does not run boss_lord_pythas_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_lord_pythas_rework* ai = PythasAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Lord Pythas is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("pythas {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_PYTHAS, BOSS_PYTHAS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lord_pythas_rework* ai = PythasAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("pythas: {}", ai->DescribeState());
        return true;
    }

    bool HandleStorm(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STORM, "storm"); }
    bool HandleClap(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CLAP, "clap"); }
    bool HandleSlumber(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SLUMBER, "slumber"); }
    bool HandleLeap(ChatHandler* handler) { return Fire(handler, ACTION_TEST_LEAP, "leap"); }
    bool HandleEye(ChatHandler* handler) { return Fire(handler, ACTION_TEST_EYE, "eye"); }
    bool HandleRod(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ROD, "rod"); }
    bool HandleOverload(ChatHandler* handler) { return Fire(handler, ACTION_TEST_OVERLOAD, "overload"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "storm",    HandleStorm,    SEC_GAMEMASTER, Console::No },
            { "clap",     HandleClap,     SEC_GAMEMASTER, Console::No },
            { "slumber",  HandleSlumber,  SEC_GAMEMASTER, Console::No },
            { "leap",     HandleLeap,     SEC_GAMEMASTER, Console::No },
            { "eye",      HandleEye,      SEC_GAMEMASTER, Console::No },
            { "rod",      HandleRod,      SEC_GAMEMASTER, Console::No },
            { "overload", HandleOverload, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lord_pythas_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_lord_pythas_rework, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("pythas", TestCommands());
}
