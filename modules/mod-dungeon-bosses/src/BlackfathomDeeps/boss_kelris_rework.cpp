/*
 * mod-dungeon-bosses, Blackfathom Deeps D6: Twilight Lord Kelris (4832), "the Dreamer". Build spec
 * docs/dungeons/blackfathom-deeps-rework.md "Twilight Lord Kelris" (S:916-1063, Build spec 1034-1063; rulings 36 to
 * 41, 57); handoff section 3.5 D6 digest and the kick table, 3.6, 3.8, 3.9 row 8, 3.11 (KT-BFD F52, F55) and
 * section 10. WP-S0's shell (the slot, the arena leash, the pull line, NoAssist, `.dbtest bfd kelris info`) is kept;
 * bound by apps/dbc-tools source/npcs/blackfathom_deeps/twilight_lord_kelris.py. Pure rules and numbers:
 * KelrisLogic.h.
 *
 *   The Dream    first at 12 s, then every 20 s: a 1.5 s bar that must land, with his stock "Sleep..." yell, at a
 *                random non-tank (heroic: two). Each dreamer gets the emote "%s draws $n into his meditation!" and
 *                the Wailing Caverns dream kit's Dreaming (phase 2, the ghost look, the overlay) for at most 12 s.
 *   The light    25-30 yd from the dreamer on the hall floor (10 yd from the other light): reached in the dream,
 *                the dreamer wakes clean with Lucid (+30% damage and healing done, 10 s). Heroic (Blind Dream): the
 *                light burns in the waking world only, says the dreamer's name, and while an awake player stands on
 *                it (3 yd) its twin stands in the dream for the dreamer to reach. The bots seat one on each light:
 *                ranged DPS first, never the tank, the healer last.
 *   Nightmares   4 a dreamer (heroic 6, 8, 10, 12 and on, +2 a cast; technical ceiling 24) drift across the way to
 *                the light. A dreamer's touch wakes one into a Waking Nightmare (800, heroic 7,500) in the waking
 *                world, which goes for the healer.
 *   Timeout      12 s in the dream: Rude Awakening, 40% (heroic 80%) Shadow and Weakened.
 *   Mind Blast   a 2 s kickable bar at his victim every 8 s (heroic 10 s): 30% (heroic 50%) Shadow on landing.
 *
 * Boss data: kill order Waking Nightmare (3), then Kelris; kick Mind Blast (2, heroic 3). He holds his evade while a
 * living group member dreams (rule 77, the kit's HoldsEvade), and runs the dream's beats while he holds. Every timer
 * runs on the AI's own clock (ms since the pull); every firing logs one INFO line
 * "blackfathom-deeps-build kelris <mechanic> hp=<pct> t=<s> ...";
 * `.dbtest bfd kelris info|state|dream|mindblast|wake` fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): none; the dream is this repo's Wailing Caverns kit (KT-WC), the touch
 * and the twin are KT-BFD's (DungeonKitTouch.h).
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitDream.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "DungeonKitSoaks.h"
#include "DungeonKitTouch.h"
#include "KelrisLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MechanicProviders.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace Kelris;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::DreamWake;
using DungeonKit::IsHeroicMap;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Rule 86: both bars use the kit's latch. The Dream must land (Nature, no interrupt flags: a stopped one is tried
    // again); Mind Blast is the kick (Shadow).
    constexpr DungeonKit::BarSpec kDreamBar{ .spell = SPELL_THE_DREAM, .tag = BAR_DREAM, .name = "the-dream",
        .kickable = false, .retryMs = Tune::kRetryMs };
    constexpr DungeonKit::BarSpec kMindBlastBar{ .spell = SPELL_MIND_BLAST, .tag = BAR_MIND_BLAST,
        .name = "mind-blast", .kickable = true, .retryMs = Tune::kRetryMs };

    enum KelrisPoints : uint32
    {
        POINT_DRIFT_A               = 1,
        POINT_DRIFT_B               = 2,
    };

    char const* WakeName(DreamWake why)
    {
        switch (why)
        {
            case DreamWake::Job:        return "light";
            case DreamWake::Door:       return "door";
            case DreamWake::Timer:      return "timeout";
            case DreamWake::Died:       return "died";
            case DreamWake::Left:       return "left";
            case DreamWake::Lost:       return "lost";
            case DreamWake::Evade:      return "evade";
            case DreamWake::Reset:      return "reset";
            case DreamWake::OwnerDied:  return "owner-died";
            case DreamWake::FightEnd:   return "fight-end";
            case DreamWake::WakeAll:    return "wake-all";
            case DreamWake::Script:     return "script";
        }
        return "?";
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The kit units: the Waking Light and its dream twin (301943, 301946: rooted, passive, a look and a name) and a
// Nightmare (301944: passive, drifting between the two points Kelris gives it). Kelris owns their lives.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_kelris_light_rework : public ScriptedAI
{
    explicit npc_bfd_kelris_light_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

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
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
    }
};

struct npc_bfd_kelris_nightmare_rework : public ScriptedAI
{
    explicit npc_bfd_kelris_nightmare_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    // Kelris's order: walk between `a` and `b` at `speed` yd a second, first toward `b` (towardB) or `a`.
    void SetDrift(Position const& a, Position const& b, bool towardB, float speed)
    {
        _a = a;
        _b = b;
        _speed = speed;
        _drifting = true;
        Go(towardB);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && (id == POINT_DRIFT_A || id == POINT_DRIFT_B))
            _arrived = true;    // the turn is taken on the next tick (no new move inside the movement's callback)
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (!_drifting)
            return;
        _legMs += diff;
        // Arrived, or a leg that never reported (blocked, a lost spline): turn back the other way.
        if (_arrived || _legMs >= _legLimitMs)
            Go(!_towardB);
    }

private:
    void Go(bool towardB)
    {
        _towardB = towardB;
        _arrived = false;
        _legMs = 0;
        Position const& to = towardB ? _b : _a;
        float const dist = me->GetExactDist2d(to.GetPositionX(), to.GetPositionY());
        _legLimitMs = uint32(dist / std::max(_speed, 0.1f) * 1000.f) + 2000;
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(towardB ? POINT_DRIFT_B : POINT_DRIFT_A, to, FORCED_MOVEMENT_NONE, _speed);
    }

    Position _a;
    Position _b;
    float _speed = Tune::kDriftYdPerSec;
    uint32 _legMs = 0;
    uint32 _legLimitMs = 0;
    bool _towardB = true;
    bool _arrived = false;
    bool _drifting = false;
};

// The add a touch makes (301945): a plain melee add in the waking world; Kelris sets its body and its first target.
struct npc_bfd_waking_nightmare_rework : public ScriptedAI
{
    explicit npc_bfd_waking_nightmare_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        DoMeleeAttackIfReady();
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Twilight Lord Kelris
// ---------------------------------------------------------------------------------------------------------------------
struct boss_kelris_rework : public BossAI
{
    enum class TestMechanic : uint8
    {
        Dream,
        MindBlast,
        Wake,
    };

    explicit boss_kelris_rework(Creature* creature)
        : BossAI(creature, SLOT_KELRIS), _arena(ArenaFor(SLOT_KELRIS), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _room(ArenaFor(SLOT_KELRIS))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup(DreamWake::Reset);
        _Reset();
        if (me->IsAlive())
        {
            me->SetFullHealth();    // rule 47 (RB-71)
            me->SetStandState(UNIT_STAND_STATE_KNEEL);     // the stock meditation (template addon bytes1 8)
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup(DreamWake::Reset);      // a `.dbtest` firing out of combat may have left something behind
        _now = 0;
        _heroic = IsHeroicMap(me);
        me->SetStandState(UNIT_STAND_STATE_STAND);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_KELRIS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        ArmDream();
        StartTouch();
        Describe();
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        _dreamAt = Tune::kDreamFirstMs;
        _mindBlastAt = Tune::kMindBlastFirstMs;
        _live = true;
        Log("engage", Acore::StringFormat("heroic={} who={} dreamers={} nightmares={} mind-blast-every={}ms",
            _heroic ? 1 : 0, who ? who->GetName() : "-", Dreamers(_heroic), NightmaresPerDreamer(_heroic, 0),
            Tune::kMindBlastEveryMs(_heroic)));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (_dream.Armed() && _dream.HoldsEvade(me, why))
            return;     // rule 77: a living group member dreams; he holds (the dream's beats run on)
        Cleanup(DreamWake::Evade);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(TEXT_DEATH);
        LogFiring(me, kKey, "death", uint32(_now), Acore::StringFormat("dreams={} dreamers={} lucid={} timeouts={} "
            "touches={} wakers={} waker-kills={} lit={} mind-blasts={} kicks={} killer={}", _casts, _dreamersTotal,
            _lucids, _timeouts, _touchesTotal, _wakersTotal, _wakerKills, _litTotal, _mindBlasts, _kicks,
            killer ? killer->GetName() : "none"));
        Cleanup(DreamWake::OwnerDied);
        BossAI::JustDied(killer);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summons (one SummonSet per kind; BossAI's list is never used, so no kit unit is zoned into the fight)
    // ----------------------------------------------------------------------------------------------------------------
    void JustSummoned(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_WAKING_LIGHT:
            case NPC_WAKING_LIGHT_TWIN:
                _lights.Add(summon);
                break;
            case NPC_NIGHTMARE:
                _nightmares.Add(summon);
                break;
            case NPC_WAKING_NIGHTMARE:
                _wakers.Add(summon);
                break;
            default:
                break;
        }
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        if (summon->GetEntry() != NPC_WAKING_NIGHTMARE)
            return;
        ++_wakerKills;
        uint32 const alive = _wakers.CountAlive(me);
        Log("waker-killed", Acore::StringFormat("by={} standing={}", killer ? killer->GetName() : "-",
            alive ? alive - 1 : 0));
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _lights.Remove(guid);
        _nightmares.Remove(guid);
        _wakers.Remove(guid);
        _touch.Remove(guid);
        BossAI::SummonedCreatureDespawn(summon);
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

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))              // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        bool const fighting = UpdateVictim();
        if (!_live || (!fighting && !_dream.Holding(me)))
            return;
        if (fighting && !_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading (the release wakes everyone)

        // The dream's beats run every tick, fighting or holding (rule 77: every living player dreams).
        _now += diff;
        _dream.Update(me, diff);
        DrainWakes();
        _touch.Update(me, diff);
        DrainTouches();
        for (Slot& slot : _slots)
            if (slot.twin.Active())
                slot.twin.Update(me, diff);
        _soaks.Update(me, diff);
        DrainLights();
        DrainWakes();
        UpdateSeats(diff);
        if (!fighting)
            return;

        if (!_bars.Busy(me))
        {
            if (_now >= _dreamAt)
                StartDream();
            else if (_now >= _mindBlastAt)
                StartMindBlast();
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Dream
    // ----------------------------------------------------------------------------------------------------------------

    // The Wailing Caverns kit's dream (Dreaming 219440, its overlay 219441, the clean wake's look 219444), 12 s.
    void ArmDream()
    {
        DungeonKit::DreamSpec spec;
        spec.aura = kKitDreaming;
        spec.overlay = kKitDreamOverlay;
        spec.overlays = { kKitDreamOverlay };
        spec.phaseMask = DungeonKit::kDreamPhase;
        spec.limit = Ms(Tune::kDreamLimitMs);
        spec.wakeLook = kKitDreamWake;
        // Queued: the outcome runs on this tick's drain, never inside the kit's own loop.
        spec.onWake = [this](Player* /*player*/, ObjectGuid guid, DreamWake why)
        {
            _wakes.emplace_back(guid, why);
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        _dream.Arm(me, std::move(spec));
    }

    // F52: a dreamer touching a nightmare (4 yd) wakes it into a Waking Nightmare; queued to the drain.
    void StartTouch()
    {
        DungeonKit::MovingTouchSpec spec;
        spec.radius = Tune::kNightmareRadiusYd;
        spec.onTouch = [](Creature* owner, Creature* unit, Player* who)
        {
            if (boss_kelris_rework* ai = AIOf(owner))
                ai->_touched.emplace_back(unit->GetGUID(), who->GetGUID());
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "nightmare";
        _touch.Start(DungeonKit::DreamTouchSpec(std::move(spec)));
    }

    // The bar at the first pick; the picks are held for its landing.
    void StartDream()
    {
        std::vector<Player*> const picks = PickDreamers();
        if (picks.empty())
        {
            _dreamAt = NextDue(_dreamAt, _now, Tune::kDreamEveryMs);
            Log("dream-skipped", "no awake non-tank player");
            return;
        }
        if (_bars.Start(me, picks.front(), kDreamBar) != DungeonKit::BarStart::Started)
        {
            _dreamAt = _now + DungeonKit::BarLatch::RetryMs(kDreamBar);
            return;
        }
        _picked.clear();
        std::string who;
        for (Player* p : picks)
        {
            _picked.push_back(p->GetGUID());
            who += Acore::StringFormat("{}{}", who.empty() ? "" : ",", p->GetName());
        }
        Talk(TEXT_SLEEP);
        _dreamAt = NextDue(_dreamAt, _now, Tune::kDreamEveryMs);
        Log("dream-cast", Acore::StringFormat("cast={} picks={} bar={}ms", _casts + 1, who, Tune::kDreamCastMs));
    }

    // Random non-tanks (ruling 40: never the tank, by role or as his victim), awake, alive; heroic two.
    std::vector<Player*> PickDreamers()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = true;
        rule.tankIfAlone = false;
        rule.maxRange = Tune::kDreamRangeYd;
        BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p)
                continue;
            if (DungeonKit::IsDreaming(p) || roles.Get(me, p) == BossMechanics::Role::Tank)
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        }
        return DungeonKit::PickPlayers(me, rule, Dreamers(_heroic));
    }

    // The bar landed: every pick still awake and alive dreams (a free slot each).
    void LandDream()
    {
        uint32 const cast = _casts++;
        uint32 const count = NightmaresPerDreamer(_heroic, cast);
        if (NightmaresAtCeiling(_heroic, cast) && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("nightmare-ceiling", Acore::StringFormat("held at {} a dreamer (rule 48)", count));
        }
        std::vector<ObjectGuid> const picked = std::move(_picked);
        _picked.clear();
        for (ObjectGuid const& guid : picked)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!p || !p->IsAlive() || p->IsGameMaster() || p->GetMap() != me->GetMap() || DungeonKit::IsDreaming(p))
                continue;
            std::optional<std::size_t> const slot = FreeSlot();
            if (!slot)
                break;
            StartSlot(*slot, p, cast, count);
        }
    }

    void StartSlot(std::size_t i, Player* dreamer, uint32 cast, uint32 count)
    {
        DungeonKit::DreamEnter const entered = _dream.Enter(me, dreamer, Ms(Tune::kDreamLimitMs));
        if (entered != DungeonKit::DreamEnter::Entered)
        {
            Log("dream-refused", Acore::StringFormat("on={} why={}", dreamer->GetName(),
                DungeonKit::kDreamEnterNames[std::size_t(entered)]));
            return;
        }
        Talk(TEXT_DREAM, dreamer);
        Slot& slot = _slots[i];
        slot = Slot();
        slot.used = true;
        slot.dreamer = dreamer->GetGUID();
        slot.cast = cast;
        ++_dreamersTotal;

        std::optional<Position> const spot = PickLightSpot(dreamer, i);
        slot.spot = spot ? *spot : dreamer->GetPosition();
        if (!spot)
            Log("light-refused", Acore::StringFormat("on={} no floor spot: the light stands at the dreamer",
                dreamer->GetName()));

        if (_heroic)
            StartAwakeLight(i, dreamer);
        else
            StartDreamLight(i);

        SpawnNightmares(i, dreamer, count);
        Log("dream", Acore::StringFormat("cast={} slot={} on={} bot={} light=({:.1f}, {:.1f}, {:.1f}) dist={:.1f} "
            "nightmares={} blind={}", cast + 1, i, dreamer->GetName(), IsBotPlayer(dreamer) ? 1 : 0,
            slot.spot.GetPositionX(), slot.spot.GetPositionY(), slot.spot.GetPositionZ(),
            dreamer->GetExactDist2d(slot.spot.GetPositionX(), slot.spot.GetPositionY()), slot.nightmares.size(),
            _heroic ? 1 : 0));
    }

    std::optional<std::size_t> FreeSlot() const
    {
        for (std::size_t i = 0; i < _slots.size(); ++i)
            if (!_slots[i].used)
                return i;
        return std::nullopt;
    }

    std::optional<std::size_t> SlotOf(ObjectGuid dreamer) const
    {
        for (std::size_t i = 0; i < _slots.size(); ++i)
            if (_slots[i].used && _slots[i].dreamer == dreamer)
                return i;
        return std::nullopt;
    }

    // 25-30 yd from the dreamer on the hall's floor (the dreamer's height), 10 yd from the other light, reachable.
    std::optional<Position> PickLightSpot(Player* dreamer, std::size_t i) const
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = Vec2{ dreamer->GetPositionX(), dreamer->GetPositionY() };
        rules.minRange = Tune::kLightMinYd;
        rules.maxRange = Tune::kLightMaxYd;
        for (std::size_t j = 0; j < _slots.size(); ++j)
            if (j != i && _slots[j].used)
                rules.awayFrom.push_back(Vec2{ _slots[j].spot.GetPositionX(), _slots[j].spot.GetPositionY() });
        rules.minFromAway = Tune::kLightApartYd;
        DungeonKit::FloorProbe probe;
        probe.z = dreamer->GetPositionZ();
        probe.reachable = true;     // the dreamer (and heroic, its seat) must walk there
        return DungeonKit::PickFloorSpot(dreamer, &_room, rules, probe);
    }

    // Normal: the light stands in the dream; the dreamer reaching it (3 yd) wakes clean.
    void StartDreamLight(std::size_t i)
    {
        Slot& slot = _slots[i];
        Creature* light = _dream.SummonDream(me, NPC_WAKING_LIGHT, slot.spot);
        if (!light)
        {
            Log("light-refused", "summon refused");
            return;
        }
        light->CastSpell(light, SPELL_WAKING_LIGHT_LOOK, true);
        slot.light = light->GetGUID();
        slot.dreamSoak = AddDreamSoak(i, light);
    }

    // Heroic (Blind Dream): the light burns awake, says its dreamer's name, and lights its dream twin while an awake
    // player stands on it.
    void StartAwakeLight(std::size_t i, Player* dreamer)
    {
        Slot& slot = _slots[i];
        Creature* light = me->SummonCreature(NPC_WAKING_LIGHT, slot.spot, TEMPSUMMON_MANUAL_DESPAWN);
        if (!light)
        {
            Log("light-refused", "summon refused");
            return;
        }
        light->CastSpell(light, SPELL_WAKING_LIGHT_LOOK, true);
        if (light->IsAIEnabled)
            light->AI()->Talk(LIGHT_TEXT_MARK, dreamer);
        slot.light = light->GetGUID();

        DungeonKit::OccupancyTwinSpec spec;
        spec.spot = slot.spot;
        spec.radius = Tune::kLightReachYd;
        spec.zBand = Tune::kLightZBand;
        spec.darkAfterMs = Tune::kSeatDarkAfterMs;
        spec.awakeOnly = true;
        spec.creatureEntry = NPC_WAKING_LIGHT_TWIN;
        spec.twinAt = slot.spot;
        spec.phaseMask = DungeonKit::kDreamPhase;
        spec.onLit = [i](Creature* owner, WorldObject* twin, Player* occupant)
        {
            if (boss_kelris_rework* ai = AIOf(owner))
                ai->OnLit(i, twin, occupant);
        };
        spec.onDark = [i](Creature* owner, ObjectGuid twin)
        {
            if (boss_kelris_rework* ai = AIOf(owner))
                ai->OnDark(i, twin);
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "light-twin";
        if (!slot.twin.Start(me, std::move(spec)))
            Log("twin-refused", Acore::StringFormat("slot={}", i));
    }

    void OnLit(std::size_t i, WorldObject* twin, Player* occupant)
    {
        Slot& slot = _slots[i];
        ++_litTotal;
        Creature* body = twin ? twin->ToCreature() : nullptr;
        if (body)
        {
            body->CastSpell(body, SPELL_WAKING_LIGHT_LOOK, true);
            slot.twinGuid = body->GetGUID();
            if (!slot.dreamSoak)
                slot.dreamSoak = AddDreamSoak(i, body);
        }
        Log("light-lit", Acore::StringFormat("slot={} by={} bot={} twin={}", i,
            occupant ? occupant->GetName() : "-", occupant && IsBotPlayer(occupant) ? 1 : 0, body ? 1 : 0));
    }

    void OnDark(std::size_t i, ObjectGuid twin)
    {
        Slot& slot = _slots[i];
        if (!twin.IsEmpty())
            _soaks.CancelOn(me, twin);
        slot.dreamSoak = 0;
        slot.twinGuid = ObjectGuid::Empty;
        Log("light-dark", Acore::StringFormat("slot={}", i));
    }

    // The dreamer's way out: a touch Soak (dwell 0) for the dreamer only, in the dream (TAG_LIGHT).
    uint32 AddDreamSoak(std::size_t i, Unit* anchor)
    {
        DungeonKit::DwellSoakSpec spec;
        spec.radius = Tune::kLightReachYd;
        spec.zBand = Tune::kLightZBand;
        spec.dwell = Ms(0);
        spec.who.carriers = GuidSet{ _slots[i].dreamer };
        spec.who.auraSpell = kKitDreaming;
        spec.who.minStacks = 1;
        spec.oneClaimPerBot = false;
        spec.color = BossMechanics::Color::Green;
        spec.tag = TAG_LIGHT;
        spec.configure = [](MechanicRef& ref)
        {
            ref.PhaseMask(DungeonKit::kDreamPhase);
        };
        Map* map = me->GetMap();
        ObjectGuid const self = me->GetGUID();
        spec.onDone = [map, self](Player* taker, Unit* /*anchor*/)
        {
            boss_kelris_rework* ai = From(map, self);
            if (ai && taker)
                ai->_reached.push_back(taker->GetGUID());
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "light";
        uint32 const id = _soaks.Add(me, anchor, std::move(spec));
        if (!id)
            Log("light-soak-refused", Acore::StringFormat("slot={}", i));
        return id;
    }

    // The dreamers who reached their light: a clean wake (Lucid on the drain of the kit's onWake).
    void DrainLights()
    {
        std::vector<ObjectGuid> const reached = std::move(_reached);
        _reached.clear();
        for (ObjectGuid const& guid : reached)
            if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                _dream.Wake(me, p, DreamWake::Job);
    }

    // The kit's wakes: Lucid on a clean one, Rude Awakening on the timer; the slot's units go either way.
    void DrainWakes()
    {
        std::vector<std::pair<ObjectGuid, DreamWake>> const wakes = std::move(_wakes);
        _wakes.clear();
        for (auto const& [guid, why] : wakes)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            bool const alive = p && p->IsAlive() && !p->IsGameMaster() && p->GetMap() == me->GetMap();
            WakeOutcome const outcome = OutcomeOf(why);
            if (alive && outcome == WakeOutcome::Lucid)
            {
                p->CastSpell(p, SPELL_LUCID, true);
                ++_lucids;
            }
            else if (alive && outcome == WakeOutcome::Timeout)
            {
                float const pct = Tune::kTimeoutPct(_heroic);
                DungeonKit::RegistryHitSpec spec;
                spec.pct = pct;
                spec.tankPct = pct;
                spec.school = SPELL_SCHOOL_SHADOW;
                spec.spellId = SPELL_RUDE_AWAKENING;
                spec.weakened = Tune::kTimeoutWeakened(_heroic);
                spec.tag = TAG_TIMEOUT;
                DungeonKit::RegistryHit(me, GuidSet{ guid }, spec);
                ++_timeouts;
            }
            std::optional<std::size_t> const slot = SlotOf(guid);
            char const* const result = outcome == WakeOutcome::Lucid ? "lucid"
                : outcome == WakeOutcome::Timeout ? "timeout" : "none";
            Log("dream-end", Acore::StringFormat("on={} why={} outcome={} slot={}", p ? p->GetName() : "-",
                WakeName(why), result, slot ? int32(*slot) : -1));
            if (slot)
                ClearSlot(*slot);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Nightmares
    // ----------------------------------------------------------------------------------------------------------------

    void SpawnNightmares(std::size_t i, Player* dreamer, uint32 count)
    {
        Slot& slot = _slots[i];
        Vec2 const from{ dreamer->GetPositionX(), dreamer->GetPositionY() };
        Vec2 const to{ slot.spot.GetPositionX(), slot.spot.GetPositionY() };
        float const z = dreamer->GetPositionZ();
        for (Drift const& d : NightmareDrifts(from, to, count, Tune::kDriftAmplitudeYd))
        {
            Vec2 const center{ (d.a.x + d.b.x) * 0.5f, (d.a.y + d.b.y) * 0.5f };
            Position const a = FloorPoint(d.a, center, z);
            Position const b = FloorPoint(d.b, center, z);
            Position const start = FloorPoint(d.start, center, z);
            Creature* n = _dream.SummonDream(me, NPC_NIGHTMARE, start);
            if (!n)
            {
                Log("nightmare-refused", "summon refused");
                continue;
            }
            if (auto* ai = n->IsAIEnabled ? dynamic_cast<npc_bfd_kelris_nightmare_rework*>(n->AI()) : nullptr)
                ai->SetDrift(a, b, d.towardB, Tune::kDriftYdPerSec);
            _touch.Add(n);
            Nightmare nightmare;
            nightmare.guid = n->GetGUID();
            nightmare.zone = NightmareZone(n);
            slot.nightmares.push_back(nightmare);
        }
    }

    // The bots' keep-away: a 4 yd Circle on the drifter, no damage (the touch is the cost), dream side only.
    MechanicHandle NightmareZone(Creature* n)
    {
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(static_cast<Unit const*>(n)),
            Tune::kNightmareRadiusYd, Ms(Tune::kDriftPollMs));
        if (!ref.IsValid())
            return MechanicHandle();
        ref.Persistent(Ms(Tune::kDreamLimitMs + Tune::kDreamCastMs), Ms(Tune::kDriftPollMs)).Damage(0.f)
            .TankDamage(0.f).NoTelegraph().Within(FloorBounds(SLOT_KELRIS)).Tag(TAG_NIGHTMARE);
        DungeonKit::ApplySide(ref, DungeonKit::DreamSide::Dream, kKitDreaming);
        return ref.Handle();
    }

    // `p` on the floor near `z`; off it (a ledge, the water), pulled in halfway toward `center`, then `center`.
    Position FloorPoint(Vec2 p, Vec2 center, float z) const
    {
        for (int k = 0; k < 4; ++k)
        {
            float const h = me->GetMapHeight(p.x, p.y, z + Tune::kDriftFloorBandYd);
            if (std::fabs(h - z) <= Tune::kDriftFloorBandYd)
                return Position(p.x, p.y, h, 0.f);
            p = Vec2{ (p.x + center.x) * 0.5f, (p.y + center.y) * 0.5f };
        }
        return Position(center.x, center.y, z, 0.f);
    }

    // A dreamer touched a nightmare: it leaves the dream and a Waking Nightmare stands up awake, for the healer.
    void DrainTouches()
    {
        std::vector<std::pair<ObjectGuid, ObjectGuid>> const touched = std::move(_touched);
        _touched.clear();
        for (auto const& [nightmareGuid, playerGuid] : touched)
        {
            ForgetNightmare(nightmareGuid);
            Creature* n = ObjectAccessor::GetCreature(*me, nightmareGuid);
            if (!n)
                continue;
            ++_touchesTotal;
            Creature* add = DungeonKit::WakeAsAdd(me, n, NPC_WAKING_NIGHTMARE, 1, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
                Tune::kWakingCorpseMs, kLogDungeon, kKey);
            Player* by = ObjectAccessor::GetPlayer(*me, playerGuid);
            if (!add)
            {
                Log("waker-refused", Acore::StringFormat("by={}", by ? by->GetName() : "-"));
                continue;
            }
            ++_wakersTotal;
            DungeonKit::Flex::SetHealth(add, Tune::kWakingHealth(_heroic), true);
            Player* target = WakerTarget();
            if (target)
            {
                add->GetThreatMgr().AddThreat(target, 1000.f, nullptr, true, true);
                if (add->IsAIEnabled)
                    add->AI()->AttackStart(target);
            }
            Log("waker", Acore::StringFormat("by={} health={} target={} healer={}", by ? by->GetName() : "-",
                add->GetMaxHealth(), target ? target->GetName() : "-", target && IsHealer(target) ? 1 : 0));
        }
    }

    void ForgetNightmare(ObjectGuid guid)
    {
        _touch.Remove(guid);
        for (Slot& slot : _slots)
        {
            for (auto it = slot.nightmares.begin(); it != slot.nightmares.end(); ++it)
            {
                if (it->guid != guid)
                    continue;
                if (it->zone)
                    Mechanic::Cancel(me, it->zone);
                slot.nightmares.erase(it);
                return;
            }
        }
    }

    bool IsHealer(Player const* p) const
    {
        return BossMechanics::GetRoleProvider().Get(me, p) == BossMechanics::Role::Healer;
    }

    // The awake healer nearest to him; none: a random awake non-tank (the tank if he is alone).
    Player* WakerTarget()
    {
        Player* best = nullptr;
        float bestDist = 0.f;
        std::vector<std::uint64_t> exclude;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!p || !p->IsAlive() || p->IsGameMaster())
                continue;
            if (DungeonKit::IsDreaming(p))
            {
                exclude.push_back(p->GetGUID().GetRawValue());
                continue;
            }
            if (!IsHealer(p))
                continue;
            float const dist = me->GetExactDist2d(p);
            if (!best || dist < bestDist)
            {
                best = p;
                bestDist = dist;
            }
        }
        if (best)
            return best;
        DungeonKit::PickRule rule;
        rule.nonTank = true;
        rule.tankIfAlone = true;
        rule.exclude = std::move(exclude);
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, rule, 1);
        return picks.empty() ? nullptr : picks.front();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic seats: a bot on each awake light (ranged DPS first, never the tank, the healer last)
    // ----------------------------------------------------------------------------------------------------------------
    void UpdateSeats(uint32 diff)
    {
        if (!_heroic)
            return;
        if (_seatPollMs > diff)
        {
            _seatPollMs -= diff;
            return;
        }
        _seatPollMs = Tune::kSeatPollMs;

        std::array<std::uint64_t, Tune::kSlots> seats{};
        std::array<bool, Tune::kSlots> need{};
        Position const* ref = nullptr;
        for (std::size_t i = 0; i < Tune::kSlots; ++i)
        {
            seats[i] = _slots[i].seatBot;
            need[i] = _slots[i].used && !_slots[i].light.IsEmpty();
            if (need[i] && !ref)
                ref = &_slots[i].spot;
        }

        std::vector<std::uint64_t> order;
        if (ref)
            order = DungeonKit::PortalBotOrder(SeatCandidates(*ref), SeatRules(), uint32(Tune::kSlots * 8));

        std::array<std::uint64_t, Tune::kSlots> const next = AssignSeats(seats, need, order);
        for (std::size_t i = 0; i < Tune::kSlots; ++i)
        {
            Slot& slot = _slots[i];
            if (next[i] == slot.seatBot && (slot.seatSoak || !next[i]))
                continue;
            if (slot.seatSoak)
                _soaks.Cancel(me, slot.seatSoak);
            slot.seatSoak = 0;
            slot.seatBot = next[i];
            if (!next[i])
                continue;   // never an empty carrier set (that would be everyone)
            Creature* light = ObjectAccessor::GetCreature(*me, slot.light);
            if (!light)
                continue;
            slot.seatSoak = AddSeatSoak(light, ObjectGuid(next[i]));
            Player* bot = ObjectAccessor::GetPlayer(*me, ObjectGuid(next[i]));
            Log("seat", Acore::StringFormat("slot={} bot={} soak={}", i, bot ? bot->GetName() : "-",
                slot.seatSoak ? 1 : 0));
        }
    }

    // Every player on the map as the kit's portal order sees them (role, bot, alive, dreaming, his victim).
    std::vector<DungeonKit::PortalCandidate> SeatCandidates(Position const& at) const
    {
        BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
        Unit const* victim = me->GetVictim();
        std::vector<DungeonKit::PortalCandidate> all;
        for (MapReference const& mref : me->GetMap()->GetPlayers())
        {
            Player* p = mref.GetSource();
            if (!p || p->IsGameMaster())
                continue;
            DungeonKit::PortalCandidate c;
            c.guid = p->GetGUID().GetRawValue();
            BossMechanics::Role const role = roles.Get(me, p);
            if (role == BossMechanics::Role::Tank)
                c.role = DungeonKit::PortalRole::Tank;
            else if (role == BossMechanics::Role::Healer)
                c.role = DungeonKit::PortalRole::Healer;
            else
                c.role = BossMechanics::IsMeleeDamageDealer(p) ? DungeonKit::PortalRole::Melee
                    : DungeonKit::PortalRole::Ranged;
            c.bot = IsBotPlayer(p);
            c.alive = p->IsAlive();
            c.dreaming = DungeonKit::IsDreaming(p);
            c.victim = p == victim;
            c.distYd = p->GetExactDist2d(at.GetPositionX(), at.GetPositionY());
            all.push_back(c);
        }
        return all;
    }

    // The awake seat: a held Soak on the light for the named bot only, awake side (TAG_SEAT). It never completes
    // (60 s against a 12 s dream): the bot stands on it until the dream ends.
    uint32 AddSeatSoak(Creature* light, ObjectGuid bot)
    {
        DungeonKit::DwellSoakSpec spec;
        spec.radius = Tune::kLightReachYd;
        spec.zBand = Tune::kLightZBand;
        spec.dwell = Ms(Tune::kSeatDwellMs);
        spec.who.carriers = GuidSet{ bot };
        spec.excludeAura = kKitDreaming;
        spec.oneClaimPerBot = true;
        spec.color = BossMechanics::Color::Yellow;
        spec.tag = TAG_SEAT;
        spec.configure = [](MechanicRef& ref)
        {
            ref.PhaseMask(1);
        };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "seat";
        return _soaks.Add(me, light, std::move(spec));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mind Blast and the bars
    // ----------------------------------------------------------------------------------------------------------------
    void StartMindBlast()
    {
        Unit* victim = me->GetVictim();
        if (!victim || !victim->IsPlayer() || !me->IsWithinDistInMap(victim, Tune::kMindBlastRangeYd))
        {
            _mindBlastAt = _now + Tune::kRetryMs;
            return;
        }
        if (_bars.Start(me, victim, kMindBlastBar) == DungeonKit::BarStart::Started)
            _mindBlastAt = NextDue(_mindBlastAt, _now, Tune::kMindBlastEveryMs(_heroic));
        else
            _mindBlastAt = _now + DungeonKit::BarLatch::RetryMs(kMindBlastBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_DREAM)
        {
            if (r.Landed())
                LandDream();
            else
            {
                _picked.clear();
                if (r.retryMs)
                    _dreamAt = _now + r.retryMs;    // must land: tried again (new picks)
            }
            return;
        }
        if (r.tag != BAR_MIND_BLAST)
            return;
        if (r.Landed())
            MindBlastLanded(ObjectGuid(r.target));
        else if (r.CountsAsKick())
        {
            ++_kicks;
            Log("mind-blast-kicked", Acore::StringFormat("n={}", _kicks));
        }
        if (r.retryMs)
            _mindBlastAt = _now + r.retryMs;
    }

    void MindBlastLanded(ObjectGuid targetGuid)
    {
        Player* target = targetGuid.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, targetGuid);
        if (!target || !target->IsAlive() || target->IsGameMaster())
            return;
        float const pct = Tune::kMindBlastPct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_SHADOW;
        spec.spellId = SPELL_MIND_BLAST_HIT;
        spec.weakened = false;
        spec.tag = TAG_MIND_BLAST;
        DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec);
        ++_mindBlasts;
        Log("mind-blast", Acore::StringFormat("on={} pct={:.0f} n={}", target->GetName(), pct, _mindBlasts));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (Build spec "Boss data", the kick table): the Waking Nightmares first, then Kelris; kick Mind Blast
    // (rewarded on normal, expected on heroic).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_WAKING_NIGHTMARE), Tune::kWakingPriority);
        d.interrupts.emplace_back(uint32(NPC_KELRIS), uint32(SPELL_MIND_BLAST), Tune::kMindBlastKickPriority(_heroic));
        Mechanic::Describe(me, std::move(d));
    }

    // One dream's units and shapes: the light (and its twin and seat), the nightmares and their zones.
    void ClearSlot(std::size_t i)
    {
        Slot& slot = _slots[i];
        if (slot.twin.Active())
            slot.twin.Stop(me);
        if (slot.dreamSoak)
            _soaks.Cancel(me, slot.dreamSoak);
        if (slot.seatSoak)
            _soaks.Cancel(me, slot.seatSoak);
        bool const inWorld = me->IsInWorld();
        for (Nightmare const& n : slot.nightmares)
        {
            if (n.zone)
                Mechanic::Cancel(me, n.zone);
            _touch.Remove(n.guid);
            if (inWorld)
                if (Creature* c = ObjectAccessor::GetCreature(*me, n.guid))
                    c->DespawnOrUnsummon();
        }
        if (inWorld && !slot.light.IsEmpty())
            if (Creature* c = ObjectAccessor::GetCreature(*me, slot.light))
                c->DespawnOrUnsummon();
        slot = Slot();
    }

    // RB-1: every flag, shape, unit, latch, aura and clock of a pull, in one place (reset, evade, death, a new pull).
    // The dream is released only once armed: the release sweeps every dream aura on the map.
    void Cleanup(DreamWake why)
    {
        _live = false;
        if (_dream.Armed())
            _dream.ReleaseAll(me, why);
        _bars.Cancel(me);
        _bars.Reset();
        for (std::size_t i = 0; i < _slots.size(); ++i)
            ClearSlot(i);
        _touch.Clear();
        _soaks.Clear(me);
        if (me->IsInWorld())
        {
            _lights.DespawnAll(me);     // W15: the set is swapped out before the first despawn
            _nightmares.DespawnAll(me);
            _wakers.DespawnAll(me);
        }
        _lights.Clear();
        _nightmares.Clear();
        _wakers.Clear();
        _wakes.clear();
        _touched.clear();
        _reached.clear();
        _picked.clear();
        _now = 0;
        _dreamAt = kNever;
        _mindBlastAt = kNever;
        _seatPollMs = 0;
        _casts = 0;
        _dreamersTotal = _lucids = _timeouts = _touchesTotal = _wakersTotal = _wakerKills = _litTotal = 0;
        _mindBlasts = _kicks = 0;
        _ceilingLogged = false;
        _arena.Reset();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd kelris` entry points
    // ----------------------------------------------------------------------------------------------------------------

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_live)
            return "Kelris must be in combat (the fight's clock and his threat list drive every firing).";
        switch (mechanic)
        {
            case TestMechanic::Dream:
                _dreamAt = _now;
                break;
            case TestMechanic::MindBlast:
                _mindBlastAt = _now;
                break;
            case TestMechanic::Wake:
                if (!_dream.Count())
                    return "Nobody dreams.";
                for (ObjectGuid const& guid : _dream.Dreamers())
                    _reached.push_back(guid);   // the next tick wakes them clean (Lucid)
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        std::string slots;
        for (std::size_t i = 0; i < _slots.size(); ++i)
        {
            Slot const& s = _slots[i];
            if (!s.used)
                continue;
            Player* p = ObjectAccessor::GetPlayer(*me, s.dreamer);
            slots += Acore::StringFormat(" [{}: {} left={}ms nightmares={} lit={} seat={}]", i, p ? p->GetName() : "-",
                _dream.LeftMs(s.dreamer), s.nightmares.size(), s.twin.Lit() ? 1 : 0, s.seatBot ? 1 : 0);
        }
        uint64 const nextDream = _dreamAt == kNever || _dreamAt < _now ? 0 : (_dreamAt - _now) / 1000;
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} dreams={} dreaming={} lucid={} timeouts={} touches={} "
            "wakers={} standing={} mind-blasts={} kicks={} bar={} next-dream={}s{}", _now / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), _casts, _dream.Count(), _lucids, _timeouts, _touchesTotal, _wakersTotal,
            _wakers.CountAlive(me), _mindBlasts, _kicks, _bars.Name(), nextDream, slots);
    }

private:
    struct Nightmare
    {
        ObjectGuid guid;
        MechanicHandle zone;
    };

    // One dreamer's dream (heroic: two at once).
    struct Slot
    {
        bool used = false;
        ObjectGuid dreamer;
        ObjectGuid light;                   // normal: in the dream; heroic: the awake light
        ObjectGuid twinGuid;                // heroic: the lit twin
        Position spot;
        uint32 cast = 0;
        uint32 dreamSoak = 0;               // the dreamer's touch on the light (heroic: on the lit twin)
        uint32 seatSoak = 0;                // heroic: the seat bot's hold on the awake light
        std::uint64_t seatBot = 0;
        DungeonKit::OccupancyTwin twin;
        std::vector<Nightmare> nightmares;
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_now), detail);
    }

    static boss_kelris_rework* AIOf(Creature* owner)
    {
        if (!owner || !owner->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_kelris_rework*>(owner->AI());
    }

    static boss_kelris_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        return AIOf(map->GetCreature(guid));
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::Arena const _room;
    DungeonKit::DreamWorld _dream;
    DungeonKit::MovingTouch _touch;
    DungeonKit::DwellSoaks _soaks;
    std::array<Slot, Tune::kSlots> _slots;
    BlackfathomDeepsShared::SummonSet _lights;
    BlackfathomDeepsShared::SummonSet _nightmares;
    BlackfathomDeepsShared::SummonSet _wakers;
    std::vector<std::pair<ObjectGuid, DreamWake>> _wakes;           // the kit's onWake, drained each tick
    std::vector<std::pair<ObjectGuid, ObjectGuid>> _touched;        // (nightmare, dreamer), drained each tick
    std::vector<ObjectGuid> _reached;                               // dreamers on their light, drained each tick
    std::vector<ObjectGuid> _picked;                                // the Dream bar's picks, until it lands
    uint64 _now = 0;                        // ms since the pull: every timer of the fight
    uint64 _dreamAt = kNever;
    uint64 _mindBlastAt = kNever;
    uint32 _seatPollMs = 0;
    uint32 _casts = 0;
    uint32 _dreamersTotal = 0;
    uint32 _lucids = 0;
    uint32 _timeouts = 0;
    uint32 _touchesTotal = 0;
    uint32 _wakersTotal = 0;
    uint32 _wakerKills = 0;
    uint32 _litTotal = 0;
    uint32 _mindBlasts = 0;
    uint32 _kicks = 0;
    bool _heroic = false;
    bool _live = false;                     // the pull ran and the fight is on
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd kelris <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_kelris_rework* FindKelrisAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_KELRIS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_kelris_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Kelris is not running boss_kelris_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_kelris_rework::TestMechanic mechanic, char const* what)
    {
        boss_kelris_rework* ai = FindKelrisAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Kelris: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_KELRIS, SLOT_KELRIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_kelris_rework* ai = FindKelrisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Kelris: {}", ai->TestState());
        return true;
    }

    bool HandleDream(ChatHandler* handler)
    {
        return Fire(handler, boss_kelris_rework::TestMechanic::Dream,
            "the Dream (its 1.5 s bar at a random non-tank)");
    }

    bool HandleMindBlast(ChatHandler* handler)
    {
        return Fire(handler, boss_kelris_rework::TestMechanic::MindBlast, "Mind Blast (its 2 s bar at his victim)");
    }

    bool HandleWake(ChatHandler* handler)
    {
        return Fire(handler, boss_kelris_rework::TestMechanic::Wake, "a clean wake of every dreamer (Lucid)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "dream",     HandleDream,     SEC_GAMEMASTER, Console::No },
            { "mindblast", HandleMindBlast, SEC_GAMEMASTER, Console::No },
            { "wake",      HandleWake,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_kelris_rework()
{
    DungeonKit::AddSC_dungeon_kit_dream();     // idempotent: the dream's sweeps (Wailing Caverns calls it too)
    RegisterDungeonReworkCreatureAI(boss_kelris_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_kelris_light_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_kelris_nightmare_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_waking_nightmare_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}
