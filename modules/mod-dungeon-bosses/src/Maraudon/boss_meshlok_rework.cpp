/*
 * mod-dungeon-bosses, Maraudon D4: Meshlok the Harvester (12237), the 15% rare, normal (46) and heroic (60). Build
 * spec docs/dungeons/maraudon-rework.md "Meshlok the Harvester (rare)" (S:720-869, Build spec 837), decisions 14-19,
 * ruling 5; handoff sections 3.5 D4 digest, 3.6, 3.8, 3.9 (G1 row 4), 3.11 (P1 BarLatch, P3 KillOrderBook, P4 Feast,
 * P9 FollowThenLand), 7 #9 A, #13 A and section 10. Bound by apps/dbc-tools source/npcs/maraudon/meshlok.py (S0's
 * binding with immunity 1979, his spells, the Bog Pod 302054); numbers and rules in MeshlokLogic.h
 * (tests/mara_meshlok_test.cpp). His stock SmartAI rows go (row 0 in S0's rev, rows 1-2 in rev_meshlok_maraudon.sql).
 *
 *   Sow         from 8 s, every 15 s: the emote (line 0), his scatter look and a spore burst of 8% (heroic 15%) on
 *               every fight player. One random player, the tank included, carries a seed for 6 s (the debuff and a
 *               3 yd circle that follows them, tag 1266); it drops where they stand (rule 133 floor filter), shows
 *               on the ground for 3 s (a Decoy circle, tag 1267) and a Bog Pod sprouts there. A non-tank carrier's
 *               bot keeps a 15 yd RunOut from him (tag 1260). The tank's seed: at the drop a hidden tank-only 17 yd
 *               zone on it for the 3 s (tag 1261), so the bot tank drags him off before it sprouts.
 *               Heroic Bumper Crop: every fight player carries one, all toward ONE Stack 16 yd from him (4 yd, tag
 *               1262; FF flag 12: a RunOut group would keep the carriers apart); the tank's zone then covers the
 *               pile (17 yd plus its spread). No stack spot on the floor: plain RunOuts, logged.
 *   Pods        rooted, no attacks (npc_mara_bog_pod_rework), 2,500 (heroic 6,000). From its sprout each pulses 3%
 *               (heroic 4%) on every fight player every 3 s while it lives. Ripe 15 s after its sprout (the Ripe
 *               aura: size and tint). The bots' kill order lists every pod above him (KillOrderBook, the oldest
 *               first; heroic AoE allowed on the pile). A pod killed before it ripens gives him nothing.
 *   Harvest     a ripe pod, or one that sprouted within 12 yd of him (eaten at once): he leaves his target, walks to
 *               the nearest (DungeonKit::Feast, BossWalks; the emote line 1, or line 2 for a pod at his feet), casts
 *               the 2 s Harvest bar, heals 8% (heroic 10%) and gains a Fattened stack (+15% damage done, cap 4;
 *               heroic +20%, no design cap, RB-121 ceiling 40, logged) and grows 10% a stack (visual cap 1.4 /
 *               1.5). Then he goes back to his target. No Stomp, Strike or melee while he walks or eats.
 *   War Stomp   from 14 s, every 20 s: the 2 s bar (no stun) and one registry Circle of 8 yd round him that lands
 *               with the bar: 35% (heroic 60%) and Weakened, the tank included (tag 1264). The stomp look on him.
 *   Strike      the stock 13446 on his target every 5 to 7 s.
 *
 * Every timer runs on the AI's own clock (MeshlokLogic.h NextBeat). Cleanup (a reset, an evade, his death) takes back
 * every pod, seed, shape, bar and stack. Every firing logs one INFO line "maraudon-build meshlok <mechanic> ..."
 * (LogFiring); `.dbtest mara meshlok <sub>` fires one (sow, stomp, ripe) or prints the fight (state).
 *
 * Mirrored stock code (AGENTS.md credit rule): the meal's stand-still (REACT_PASSIVE, the target cleared, then
 * resetAttackTimer, REACT_AGGRESSIVE and the victim again) follows Razorfen Downs' Glutton, which took it from
 * AzerothCore's boss_lurker_below.cpp (src/server/scripts/Outland/CoilfangReservoir/SerpentShrine), authors Andrew
 * (Nyeriah) <47818697+Nyeriah@users.noreply.github.com> and Dan (elthehablo). The stock SmartAI's Strike (13446) and
 * cadence are kept as data; nothing else is mirrored.
 *
 *   slot      none (a rare: no DungeonEncounter row, section 7 #13 A); his kill is the instance's DATA_MESHLOK_KILLED,
 *             set here in JustDied (a real kill; a despawn never sets it, R-1-FW M1)
 *   notes     the roll is the instance's (DATA_MESHLOK_ROLL, 15% present, rolled once and saved): the instance
 *             despawns him at create when absent and its watch backs that up; his Reset holds it too. The room is
 *             MeshlokArena() (capped 50 yd)
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFeast.h"
#include "DungeonKitFields.h"
#include "DungeonKitKillOrder.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MeshlokLogic.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Meshlok;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Vec2 PlaneAt(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    // A player the fight acts on: in the world, alive, not a game master.
    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The two bars (rule 86, P1): neither is kickable (the kick table: none for Meshlok).
    constexpr DungeonKit::BarSpec kStompBar{ .spell = SPELL_WAR_STOMP, .tag = TAG_BAR_WAR_STOMP, .name = "war-stomp",
        .kickable = false };
    constexpr DungeonKit::BarSpec kHarvestBar{ .spell = SPELL_HARVEST, .tag = TAG_BAR_HARVEST, .name = "harvest",
        .kickable = false };
}

struct boss_meshlok_rework : public ScriptedAI
{
    explicit boss_meshlok_rework(Creature* creature)
        : ScriptedAI(creature), _arena(MeshlokArena(), LeashOptions(kKey))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
        HoldAbsentRoll();
    }

    // The saved roll is the instance's: an absent one keeps him away. The instance despawns him at his create and its
    // watch backs this up; this queues it again from Reset(), which also runs when he respawns.
    void HoldAbsentRoll()
    {
        InstanceScript* instance = MaraInstance(me);
        if (!instance || !me->IsInWorld())
            return;
        if (!MeshlokDespawnNow(instance->GetData(DATA_MESHLOK_ROLL), me->IsAlive(), me->IsInCombat()))
            return;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "roll", "absent (despawned at reset)");
        me->DespawnOrUnsummon(Milliseconds(kRareDespawnDelayMs));
    }

    void JustEngagedWith(Unit* who) override
    {
        ScriptedAI::JustEngagedWith(who);
        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        _engaged = true;
        // No boss state: the registry encounter ends on his death, evade or despawn.
        Mechanic::BeginEncounter(me, BossMechanics::EncounterOptions{});
        _arena.Engage(me);
        Mechanic::Describe(me, BossMechanics::Descriptor{});    // no kick, no dispel; the pods' kill order below
        ConfigurePodOrder();
        _sowDue = Tune::kSowFirstMs;
        _stompDue = Tune::kStompFirstMs;
        _strikeDue = Tune::kStrikeFirstMs;
        OnBossPull(me, kKey);
        Mechanic::NoteNextCastIn(me, SPELL_WAR_STOMP, Ms(Tune::kStompFirstMs));
        Log("engage", Acore::StringFormat("by={} heroic={} players={}", who ? who->GetName() : "none",
            _heroic ? 1 : 0, FightPlayers().size()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        ScriptedAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("sows={} seeds={} sprouted={} short={} killed={} meals={} stacks={} "
            "stomps={} killer={}", _sows, _seeds, _sprouted, _short, _podsKilled, _meals, _feast.Stacks(), _stomps,
            killer ? killer->GetName() : "none"));
        Cleanup();
        // R-1-FW M1: only a real kill sets the flag. A forced despawn (the absent roll, the watch, Reset) runs the
        // instance's OnUnitDeath too, so the instance has no setter there.
        if (InstanceScript* instance = MaraInstance(me))
            instance->SetData(DATA_MESHLOK_KILLED, 1);
        ScriptedAI::JustDied(killer);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        if (auto r = _bars.Check(me))       // every tick, before the gate (rule 86)
            OnBarEnded(*r);

        UpdateSprouts();
        UpdatePods();
        _podOrder.Update(me, diff);
        if (_clockMs >= _sowDue)
            SowBeat();

        if (_feast.Active())
        {
            _feast.Update(me, diff);
            return;     // walking to a pod or eating it: no Stomp, no Strike, no melee
        }
        if (_bars.Busy(me))
            return;
        if (StartMeal())
            return;
        if (_clockMs >= _stompDue && StartStomp())
            return;
        if (_clockMs >= _strikeDue)
            Strike();
        if (!_bars.Busy(me) && !me->HasReactState(REACT_PASSIVE))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara meshlok` entry points (the numbers are the map's difficulty)
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Sow,
        Stomp,
        Ripe,
    };

    // An empty string when fired; otherwise why not. `who` is the GM's selected player (or the GM).
    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!_engaged || !me->IsEngaged())
            return "Meshlok must be in combat (the picks read his threat list, the mechanics his encounter).";
        switch (mechanic)
        {
            case TestMechanic::Sow:
            {
                std::vector<Player*> carriers;
                if (CountsAsPlayer(who) && !_heroic)
                    carriers.push_back(who);
                else
                    carriers = PickCarriers();
                if (carriers.empty())
                    return "Nobody to carry a seed.";
                Sow(carriers, "gm");
                break;
            }
            case TestMechanic::Stomp:
                if (_feast.Active() || _bars.Busy(me))
                    return "He is eating or casting already.";
                if (!StartStomp())
                    return "The engine refused the bar.";
                break;
            case TestMechanic::Ripe:
            {
                uint32 ripened = 0;
                for (Pod& pod : _pods)
                    if (!pod.ripe)
                    {
                        pod.sproutMs = _clockMs > Tune::kRipeMs ? _clockMs - Tune::kRipeMs : 0;
                        ++ripened;
                    }
                if (!ripened)
                    return "No unripe pod.";
                break;
            }
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        uint32 ripe = 0;
        for (Pod const& pod : _pods)
            ripe += pod.ripe ? 1 : 0;
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} pods={} ripe={} sprouting={} feast={} stacks={} "
            "scale={:.2f} sows={} seeds={} sprouted={} short={} killed={} meals={} stomps={} next: sow {} ms, stomp "
            "{} ms, strike {} ms", _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _pods.size(), ripe,
            _sprouts.size(), _feast.Active() ? 1 : 0, _feast.Stacks(), me->GetObjectScale(), _sows, _seeds,
            _sprouted, _short, _podsKilled, _meals, _stomps, Until(_sowDue), Until(_stompDue), Until(_strikeDue));
    }

    // The kill order's score (lower first): the pod's sprout time, so the one nearest ripe is first.
    float PodScore(ObjectGuid pod) const
    {
        for (Pod const& p : _pods)
            if (p.guid == pod)
                return float(p.sproutMs);
        return float(_clockMs);
    }

    static boss_meshlok_rework* AIOf(Unit* unit)
    {
        Creature* boss = unit ? unit->ToCreature() : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_meshlok_rework*>(boss->AI());
    }

private:
    struct Pod
    {
        ObjectGuid guid;
        uint64 sproutMs = 0;
        uint64 pulseAt = 0;
        bool ripe = false;
        bool eatNow = false;            // sprouted within 12 yd of him
    };

    struct Sprout
    {
        Position at;
        uint64 dueMs = 0;
        bool tankSeed = false;
    };

    struct Tracked
    {
        MechanicHandle handle;
        uint64 untilMs = 0;
    };

    void Log(char const* what, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, what, uint32(_clockMs), detail);
    }

    uint64 Until(uint64 due) const
    {
        return due > _clockMs ? due - _clockMs : 0;
    }

    // The players on his threat list the fight acts on (boss AoEs hit only in-combat enemies).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    BossMechanics::SpotBounds Bounds() const
    {
        return BoundsOf(MeshlokArena());
    }

    void Track(MechanicHandle handle, uint64 lifeMs)
    {
        if (!handle)
            return;
        std::erase_if(_live, [this](Tracked const& t) { return t.untilMs < _clockMs; });
        _live.push_back({ handle, _clockMs + lifeMs + 1000 });
    }

    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnMeshlok(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            Creature* boss = map ? map->GetCreature(guid) : nullptr;
            if (boss_meshlok_rework* ai = AIOf(boss))
                fn(*ai, result);
        };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Sow and Bumper Crop
    // ----------------------------------------------------------------------------------------------------------------

    std::vector<Player*> PickCarriers()
    {
        std::vector<Player*> const players = FightPlayers();
        uint32 const count = SeedsPerSow(_heroic, uint32(players.size()));
        if (!count)
            return {};
        if (_heroic)
            return players;
        if (Player* p = RandomPlayer(me))       // rule 93: the tank included
            return { p };
        return {};
    }

    void SowBeat()
    {
        std::vector<Player*> const carriers = PickCarriers();
        if (carriers.empty())
        {
            Log("sow-none", "nobody to carry a seed (again in 1 s)");
            _sowDue = _clockMs + Tune::kRetryMs;
            return;
        }
        _sowDue = NextBeat(_sowDue, _clockMs, Tune::kSowEveryMs);
        Sow(carriers, "beat");
    }

    void Sow(std::vector<Player*> const& carriers, char const* why)
    {
        Talk(EMOTE_SOW);
        me->CastSpell(me, SPELL_SOW_LOOK, true);
        float const sporePct = Tune::kSporesPct(_heroic);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, sporePct));
            if (amount <= 0)
                continue;
            me->CastCustomSpell(p, SPELL_SPORES, &amount, nullptr, nullptr, true);
            ++hit;
        }

        // Heroic Bumper Crop: one stack spot for every carrier (FF flag 12), or plain RunOuts when none is found.
        std::optional<Position> pile;
        if (_heroic && carriers.size() > 1)
        {
            pile = PickPile();
            if (pile)
            {
                BossMechanics::Eligibility who;
                for (Player* p : carriers)
                    who.carriers.insert(p->GetGUID());
                MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(*pile), Tune::kPileRadiusYd,
                    Ms(Tune::kSeedCarryMs));
                if (ref.IsValid())
                {
                    ref.Eligible(who).Within(Bounds()).Tag(TAG_BUMPER_CROP);
                    Track(ref.Handle(), Tune::kSeedCarryMs);
                    _pileAt = *pile;
                }
                else
                    pile.reset();
            }
            if (!pile)
                Log("crop-no-pile", "no stack spot on the floor 16 yd out: each carrier runs alone");
        }
        if (!pile)
            _pileAt.reset();

        Unit const* tank = FightTank();
        std::string names;
        for (Player* p : carriers)
        {
            CarrySeed(p, p == tank, pile.has_value());
            names += " " + p->GetName();
        }
        ++_sows;
        _seeds += uint32(carriers.size());
        Log("sow", Acore::StringFormat("why={} seeds={} spores={:.0f}% hit={} pile={} carriers:{}", why,
            carriers.size(), sporePct, hit, pile ? Acore::StringFormat("({:.1f}, {:.1f})", pile->GetPositionX(),
            pile->GetPositionY()) : std::string("-"), names));
    }

    // The tank: his victim, or during a meal (StandStill clears his target, so GetVictim() is null for the whole walk
    // and meal) the threat list's current victim (R-1-A m2: a Sow then still gives the tank the tank seed).
    Unit* FightTank()
    {
        if (Unit* victim = me->GetVictim())
            return victim;
        return me->GetThreatMgr().GetCurrentVictim();
    }

    // Heroic: a floor spot 16 yd from him (rule 133; reachable), at least 12 yd out, on a random first bearing.
    std::optional<Position> PickPile()
    {
        FloorFilter filter = MeshlokFloorFilter(kMeshlokSpot.z);
        filter.reachable = true;
        Vec2 const center = DungeonKit::PlaneOf(me);
        float const start = frand(0.f, DungeonKit::kTwoPi);
        for (uint32 i = 0; i < Tune::kPileBearings; ++i)
        {
            float const bearing = start + DungeonKit::kTwoPi * float(i) / float(Tune::kPileBearings);
            std::optional<Position> spot = FloorAtBearing(me, filter, center, bearing, Tune::kPileFromBossYd);
            if (spot && !EatenAtOnce(DungeonKit::Distance(PlaneAt(*spot), center)))
                return spot;
        }
        return std::nullopt;
    }

    // The seed on one carrier: the debuff, the carried circle (it lands where they stand) and, for a non-tank
    // carrier with no pile, the bots' RunOut from him.
    void CarrySeed(Player* carrier, bool tankSeed, bool pile)
    {
        me->CastSpell(carrier, SPELL_SEED, true);
        DungeonKit::ImpactSpec impact;
        impact.pct = 0.f;           // a job, not a hit (S:770)
        impact.weakened = false;
        impact.tag = TAG_SEED_MARK;
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const carrierGuid = carrier->GetGUID();
        MechanicRef mark = DungeonKit::FollowThenLand(me, carrier, Tune::kSeedMarkYd, Ms(Tune::kSeedCarryMs), impact,
            [map, bossGuid, carrierGuid, tankSeed](Creature* /*owner*/, Position const& spot,
                BossMechanics::ResolveResult const&)
            {
                Creature* boss = map ? map->GetCreature(bossGuid) : nullptr;
                if (boss_meshlok_rework* ai = AIOf(boss))
                    ai->SeedLanded(spot, carrierGuid, tankSeed);
            });
        Track(mark.Handle(), Tune::kSeedCarryMs);
        if (tankSeed || pile)
            return;
        MechanicRef run = Mechanic::RunOut(me, carrier, Tune::kCarryRunOutYd, Ms(Tune::kSeedCarryMs));
        if (!run.IsValid())
            return;
        run.From(BossMechanics::MeasuredFrom::Owner).NoTelegraph().Within(Bounds()).Tag(TAG_SOW);
        Track(run.Handle(), Tune::kSeedCarryMs);
    }

    // The seed has dropped: on the floor (rule 133), shown for 3 s, a pod 3 s later. The tank's seed adds the hidden
    // tank-only zone on it (heroic: covering the pile).
    void SeedLanded(Position const& spot, ObjectGuid carrierGuid, bool tankSeed)
    {
        if (!_engaged)
            return;
        if (Player* carrier = ObjectAccessor::GetPlayer(*me, carrierGuid))
            carrier->RemoveAurasDueToSpell(SPELL_SEED, me->GetGUID());

        FloorFilter const filter = MeshlokFloorFilter(kMeshlokSpot.z);
        Vec2 const wanted = PlaneAt(spot);
        Position at = spot;
        char const* floor = "floor";
        if (std::optional<Position> cell = FloorAt(me, filter, wanted))
            at = *cell;
        else if (std::optional<Position> slid = SlideToFloor(me, filter, DungeonKit::PlaneOf(me), wanted))
        {
            at = *slid;
            floor = "slid";
        }
        else
            floor = "kept";     // no floor cell on the line: the carrier's own spot

        MechanicRef shown = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kSeedMarkYd,
            Ms(Tune::kSproutDelayMs));
        if (shown.IsValid())
        {
            shown.Decoy().Tag(TAG_SPROUT);
            Track(shown.Handle(), Tune::kSproutDelayMs);
        }

        float zoneYd = 0.f;
        if (tankSeed)
        {
            float spread = 0.f;
            if (_pileAt)
                spread = DungeonKit::Distance(PlaneAt(at), PlaneAt(*_pileAt))
                    + Tune::kPileRadiusYd;
            zoneYd = TankZoneRadius(spread);
            BossMechanics::Eligibility tankOnly;
            tankOnly.roles = BossMechanics::Role::Tank;
            MechanicRef zone = Mechanic::Circle(me, BossMechanics::Anchor(at), zoneYd, Ms(Tune::kSproutDelayMs));
            if (zone.IsValid())
            {
                zone.Eligible(tankOnly).NoTelegraph().Within(Bounds()).Tag(TAG_TANK_SEED);
                Track(zone.Handle(), Tune::kSproutDelayMs);
            }
        }

        Sprout s;
        s.at = at;
        s.dueMs = _clockMs + Tune::kSproutDelayMs;
        s.tankSeed = tankSeed;
        _sprouts.push_back(s);
        Log("seed-drop", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) {} yd_from_him={:.1f} tank={} zone={:.0f}",
            at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), floor, me->GetExactDist2d(&at),
            tankSeed ? 1 : 0, zoneYd));
    }

    void UpdateSprouts()
    {
        if (_sprouts.empty())
            return;
        std::vector<Sprout> due;
        std::erase_if(_sprouts, [this, &due](Sprout const& s)
        {
            if (s.dueMs > _clockMs)
                return false;
            due.push_back(s);
            return true;
        });
        for (Sprout const& s : due)
            SproutPod(s);
    }

    void SproutPod(Sprout const& s)
    {
        if (_pods.size() >= Tune::kPodSafetyCap)
        {
            Log("sprout-refused", Acore::StringFormat("safety cap {} live pods", Tune::kPodSafetyCap));
            return;
        }
        TempSummon* pod = me->SummonCreature(NPC_BOG_POD, s.at, TEMPSUMMON_CORPSE_TIMED_DESPAWN,
            Tune::kPodCorpseMs);
        if (!pod)
        {
            Log("sprout-failed", "the summon was refused");
            return;
        }
        uint32 const health = Tune::kPodHealth(_heroic);
        if (pod->GetMaxHealth() != health)
        {
            pod->SetMaxHealth(health);      // until WP-H's heroic template carries it (normal: the template's)
            pod->SetFullHealth();
        }
        _podSet.Add(pod);
        _podOrder.Add(pod->GetGUID());
        Mechanic::TrackUnit(me, pod);

        float const yd = me->GetExactDist2d(pod);
        Pod p;
        p.guid = pod->GetGUID();
        p.sproutMs = _clockMs;
        p.pulseAt = FirstPulse(_clockMs);
        p.eatNow = EatenAtOnce(yd);
        _pods.push_back(p);
        ++_sprouted;
        if (p.eatNow)
            ++_short;
        Log("sprout", Acore::StringFormat("yd_from_him={:.1f} eat_now={} tank_seed={} live={} health={}", yd,
            p.eatNow ? 1 : 0, s.tankSeed ? 1 : 0, _pods.size(), health));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pods: ripening, the pulse, the dead
    // ----------------------------------------------------------------------------------------------------------------

    void UpdatePods()
    {
        if (_pods.empty())
            return;
        std::vector<Player*> players;
        bool playersRead = false;
        float const pct = Tune::kPulsePct(_heroic);
        for (auto it = _pods.begin(); it != _pods.end();)
        {
            Creature* pod = ObjectAccessor::GetCreature(*me, it->guid);
            if (!pod || !pod->IsAlive())
            {
                if (pod)
                {
                    ++_podsKilled;
                    Log("pod-killed", Acore::StringFormat("ripe={} age={}s live={}", it->ripe ? 1 : 0,
                        (_clockMs - it->sproutMs) / 1000, _pods.size() - 1));
                }
                _podOrder.Remove(it->guid);
                it = _pods.erase(it);
                continue;
            }
            if (!it->ripe && PodRipe(it->sproutMs, _clockMs))
            {
                it->ripe = true;
                pod->CastSpell(pod, SPELL_RIPE, true);
                Log("ripe", Acore::StringFormat("tag={} age={}s (a pod standing when ripe: a group failure)",
                    uint32(TAG_HARVEST), (_clockMs - it->sproutMs) / 1000));
            }
            if (_clockMs >= it->pulseAt)
            {
                it->pulseAt = NextBeat(it->pulseAt, _clockMs, Tune::kPulseEveryMs);
                if (!playersRead)
                {
                    players = FightPlayers();
                    playersRead = true;
                }
                for (Player* p : players)
                {
                    int32 const amount = int32(DungeonKit::RefFlatOn(me, p, pct));
                    if (amount > 0)
                        pod->CastCustomSpell(p, SPELL_POD_PULSE, &amount, nullptr, nullptr, true, nullptr, nullptr,
                            me->GetGUID());
                }
            }
            ++it;
        }
    }

    void ConfigurePodOrder()
    {
        DungeonKit::KillOrderSpec spec;
        spec.rule.top = 5;
        spec.rule.floor = 1;                    // every pod above him (his priority is 0)
        spec.who = BossMechanics::Who::Dps;
        spec.aoeOk = _heroic;                   // the heroic pile: cleave is the plan (S:820-822)
        spec.score = DungeonKit::KillOrderScore::Custom;
        spec.custom = [](Unit* owner, Creature* unit) -> float
        {
            boss_meshlok_rework* ai = AIOf(owner);
            return ai && unit ? ai->PodScore(unit->GetGUID()) : 0.f;
        };
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _podOrder.Configure(spec);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Harvest (the kit's Feast)
    // ----------------------------------------------------------------------------------------------------------------

    // A ripe pod, or one that sprouted in his reach: the nearest (PickFood; a pod at his feet ranks first on a tie).
    bool StartMeal()
    {
        std::vector<DungeonKit::FoodView> views;
        std::vector<std::size_t> index;
        for (std::size_t i = 0; i < _pods.size(); ++i)
        {
            Pod const& p = _pods[i];
            if (!WantsPod(p.ripe, p.eatNow))
                continue;
            Creature* pod = ObjectAccessor::GetCreature(*me, p.guid);
            if (!pod || !pod->IsAlive())
                continue;
            DungeonKit::FoodView view;
            view.guid = p.guid.GetRawValue();
            view.at = DungeonKit::PlaneOf(pod);
            view.z = pod->GetPositionZ();
            view.rank = p.eatNow ? 0 : 1;
            views.push_back(view);
            index.push_back(i);
        }
        std::optional<std::size_t> const pick = DungeonKit::PickFood(views, DungeonKit::PlaneOf(me));
        if (!pick)
            return false;
        Pod const chosen = _pods[index[*pick]];
        Creature* food = ObjectAccessor::GetCreature(*me, chosen.guid);
        if (!food)
            return false;
        StandStill();
        _mealRetried = false;
        if (!_feast.Begin(me, food, FeastSpec()))
        {
            Resume();
            return false;
        }
        Talk(chosen.ripe ? EMOTE_HARVEST : EMOTE_DEVOUR);
        Log("harvest", Acore::StringFormat("tag={} ripe={} at_his_feet={} yd={:.1f} stacks={}", uint32(TAG_HARVEST),
            chosen.ripe ? 1 : 0, chosen.eatNow ? 1 : 0, me->GetDistance2d(food), _feast.Stacks()));
        return true;
    }

    DungeonKit::FeastSpec FeastSpec() const
    {
        DungeonKit::FeastSpec spec;
        spec.tuning.mealMs = Tune::kHarvestCastMs;
        spec.tuning.healPct = Tune::kHarvestHealPct(_heroic);
        spec.tuning.stackCap = Tune::kFattenedCap(_heroic);
        spec.tuning.reachYd = Tune::kMealReachYd;
        spec.tuning.approachMs = Tune::kMealApproachMs;
        spec.how = DungeonKit::FeastHow::BossWalks;
        spec.stackSpell = _heroic ? SPELL_FATTENED_HEROIC : SPELL_FATTENED;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        spec.onArrive = [](Creature* boss, Creature* /*food*/)
        {
            if (boss_meshlok_rework* ai = AIOf(boss))
                ai->OnMealArrive();
        };
        spec.onMeal = [](Creature* boss, Creature* food)
        {
            if (boss_meshlok_rework* ai = AIOf(boss))
                ai->OnMeal(food);
        };
        spec.onFail = [](Creature* boss, ObjectGuid food)
        {
            if (boss_meshlok_rework* ai = AIOf(boss))
                ai->OnMealFail(food);
        };
        return spec;
    }

    // The 2 s Harvest bar (the meal's own clock lands the heal and the stack; a refused bar only loses the look).
    void OnMealArrive()
    {
        if (_bars.Start(me, me, kHarvestBar) != DungeonKit::BarStart::Started)
            Log("harvest-bar-refused", "the meal lands on its own clock");
    }

    void OnMeal(Creature* food)
    {
        ObjectGuid const guid = food ? food->GetGUID() : ObjectGuid::Empty;
        std::erase_if(_pods, [guid](Pod const& p) { return p.guid == guid; });
        _podOrder.Remove(guid);
        _podSet.Remove(guid);
        if (food)
            food->DespawnOrUnsummon();
        ++_meals;
        uint32 const stacks = _feast.Stacks();
        me->SetObjectScale(me->GetNativeObjectScale() * FattenedScale(stacks, _heroic));
        if (_heroic && stacks >= Tune::kFattenedCap.heroic && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("fattened-ceiling", Acore::StringFormat("stacks={} (RB-121 ceiling; no more stacks)", stacks));
        }
        Resume();
        Log("meal", Acore::StringFormat("count={} stacks={} damage=+{}% heal={:.0f}% hp={:.1f} scale={:.2f} live={}",
            _meals, stacks, FattenedTotalPct(stacks, _heroic), Tune::kHarvestHealPct(_heroic), me->GetHealthPct(),
            me->GetObjectScale(), _pods.size()));
    }

    // The walk timed out (the pod still stands): he is placed beside it and eats once; the pod went: back to his
    // target (the next tick picks again).
    void OnMealFail(ObjectGuid foodGuid)
    {
        Creature* food = ObjectAccessor::GetCreature(*me, foodGuid);
        if (food && food->IsAlive() && !_mealRetried)
        {
            _mealRetried = true;
            Position const at = food->GetPosition();
            me->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), me->GetAngle(&at));
            Log("meal-timeout", "placed beside the pod");
            StandStill();
            if (_feast.Begin(me, food, FeastSpec()))
                return;
        }
        Log("meal-lost", Acore::StringFormat("gone={}", food && food->IsAlive() ? 0 : 1));
        Resume();
    }

    void StandStill()
    {
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->SetTarget();
        me->GetMotionMaster()->Clear();
        me->StopMoving();
    }

    void Resume()
    {
        if (!me->IsAlive())
            return;
        me->SetReactState(REACT_AGGRESSIVE);
        me->resetAttackTimer();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // War Stomp, Strike
    // ----------------------------------------------------------------------------------------------------------------

    bool StartStomp()
    {
        if (_bars.Start(me, me, kStompBar) != DungeonKit::BarStart::Started)
        {
            _stompDue = _clockMs + DungeonKit::BarLatch::RetryMs(kStompBar);
            return false;
        }
        _stompDue = NextBeat(_stompDue, _clockMs, Tune::kStompEveryMs);
        Mechanic::NoteNextCastIn(me, SPELL_WAR_STOMP, Ms(_stompDue - _clockMs));
        float const pct = Tune::kStompPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kStompYd, Ms(Tune::kStompCastMs));
        if (!ref.IsValid())
        {
            Log("stomp-refused", "the registry refused the circle");
            return true;
        }
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_WAR_STOMP_HIT).Weakened()
            .Within(Bounds()).Tag(TAG_WAR_STOMP);
        ref.OnResolve(OnMeshlok([](boss_meshlok_rework& ai, BossMechanics::ResolveResult const& result)
        {
            ai.StompLands(result);
        }));
        Track(ref.Handle(), Tune::kStompCastMs);
        ++_stomps;
        Log("stomp", Acore::StringFormat("pct={:.0f} yd={:.0f}", pct, Tune::kStompYd));
        return true;
    }

    void StompLands(BossMechanics::ResolveResult const& result)
    {
        if (me->IsAlive())
            me->CastSpell(me, SPELL_WAR_STOMP_LOOK, true);
        Log("stomp-lands", Acore::StringFormat("hit={}", result.hits.size()));
    }

    void Strike()
    {
        _strikeDue = _clockMs + urand(Tune::kStrikeMinMs, Tune::kStrikeMaxMs);
        Unit* victim = me->GetVictim();
        if (victim && me->IsWithinMeleeRange(victim))
            DoCastVictim(SPELL_STOCK_STRIKE);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed() || r.end == DungeonKit::BarEnd::Died)
            return;
        // Neither bar carries the hit: the Stomp's circle and the meal land on their own clocks.
        Log(r.tag == TAG_BAR_WAR_STOMP ? "stomp-bar-lost" : "harvest-bar-lost",
            Acore::StringFormat("end={}", uint32(r.end)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // RB-1: every pod, seed, shape, bar, stack and clock of a pull, in one place (reset, engage, evade, death).
    void Cleanup()
    {
        _engaged = false;
        _feast.Stop();
        _feast.ResetStacks();
        if (me->IsInWorld())
        {
            for (Tracked const& t : _live)
                Mechanic::Cancel(me, t.handle);
            _podOrder.Clear(me);
            _podSet.DespawnAll(me);
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_SEED, me->GetGUID());
        }
        _live.clear();
        _podSet.Clear();
        _pods.clear();
        _sprouts.clear();
        _pileAt.reset();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        me->RemoveAurasDueToSpell(SPELL_FATTENED);
        me->RemoveAurasDueToSpell(SPELL_FATTENED_HEROIC);
        me->SetObjectScale(me->GetNativeObjectScale());
        if (me->IsAlive() && me->HasReactState(REACT_PASSIVE))
            me->SetReactState(REACT_AGGRESSIVE);
        _clockMs = 0;
        _sowDue = 0;
        _stompDue = 0;
        _strikeDue = 0;
        _sows = 0;
        _seeds = 0;
        _sprouted = 0;
        _short = 0;
        _podsKilled = 0;
        _meals = 0;
        _stomps = 0;
        _mealRetried = false;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };    // rule 86: War Stomp and Harvest
    DungeonKit::Feast _feast;                           // P4: Harvest
    DungeonKit::KillOrderBook _podOrder;                // P3: the pods above him
    MaraudonShared::SummonSet _podSet;                  // every pod of the pull (rule 116: the one field)
    std::vector<Pod> _pods;
    std::vector<Sprout> _sprouts;                       // seeds on the ground, sprouting
    std::vector<Tracked> _live;                         // the shapes ended at cleanup
    std::optional<Position> _pileAt;                    // heroic: the live Bumper Crop's stack spot
    uint64 _clockMs = 0;                                // ms since the pull: every timer of the fight
    uint64 _sowDue = 0;
    uint64 _stompDue = 0;
    uint64 _strikeDue = 0;
    uint32 _sows = 0;
    uint32 _seeds = 0;
    uint32 _sprouted = 0;
    uint32 _short = 0;                                  // pods that sprouted in his reach (eaten at once)
    uint32 _podsKilled = 0;
    uint32 _meals = 0;
    uint32 _stomps = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _mealRetried = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The Bog Pod (302054): rooted, no attacks. The boss drives its pulse, its ripening and its end (MeshlokLogic.h).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_mara_bog_pod_rework : public ScriptedAI
{
    explicit npc_mara_bog_pod_rework(Creature* creature) : ScriptedAI(creature)
    {
        me->SetCombatMovement(false);
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: every boss add, every tick (it never swings)
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara meshlok <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_meshlok_rework* FindMeshlokAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Meshlok::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_meshlok_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Meshlok is not running boss_meshlok_rework (check ScriptName, and "
                "`.dbtest mara rare present`).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_meshlok_rework::TestMechanic mechanic, char const* what)
    {
        boss_meshlok_rework* ai = FindMeshlokAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Meshlok: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        // No slot: the state line reads TO_BE_DECIDED; `.dbtest mara status` prints the roll and the kill flag.
        return MaraudonTest::ShowBossInfo(handler, Meshlok::kEntry, kBossCount);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_meshlok_rework* ai = FindMeshlokAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Meshlok: {}", ai->TestState());
        return true;
    }

    bool HandleSow(ChatHandler* handler)
    {
        return Fire(handler, boss_meshlok_rework::TestMechanic::Sow,
            "Sow (normal: the selected player carries the seed; heroic: the Bumper Crop on everyone)");
    }

    bool HandleStomp(ChatHandler* handler)
    {
        return Fire(handler, boss_meshlok_rework::TestMechanic::Stomp, "War Stomp (the bar and the 8 yd circle)");
    }

    bool HandleRipe(ChatHandler* handler)
    {
        return Fire(handler, boss_meshlok_rework::TestMechanic::Ripe, "Ripe (every live pod ripens now)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "sow",   HandleSow,   SEC_GAMEMASTER, Console::No },
            { "stomp", HandleStomp, SEC_GAMEMASTER, Console::No },
            { "ripe",  HandleRipe,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_meshlok_rework()
{
    RegisterDungeonReworkCreatureAI(boss_meshlok_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_mara_bog_pod_rework, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}
