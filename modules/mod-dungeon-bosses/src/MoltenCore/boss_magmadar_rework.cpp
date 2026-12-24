/*
 * mod-dungeon-bosses, Molten Core D2: Magmadar (11982, boss_magmadar_rework). Build spec:
 * docs/dungeons/molten-core-magmadar-rework.md; HANDOFF 3.6, 3.7, 3.12, section 10 (#26 A, #27 A). Numbers and rules
 * in MagmadarLogic.h; data in apps/dbc-tools source/npcs/molten_core/magmadar.py; texts and his passive in
 * rev_magmadar_molten_core.sql. McRaidBossAI does the health per player, the pull, evade and kill lines, the reset,
 * the carried brands and the embers. He never moves: the tanks turn him.
 *
 * One 20 s loop from the pull:
 *   N1  Lava Bomb, 2 s: 1 per 5 players (heroic 1 per 4) marked for 4 s, never the tank holding him; then a 4 yd pool
 *       each, 25% a second.
 *   N2  The pools stay until something sets them off.
 *   N6  Panic, 7 s of every second loop: a 3 s howl, then everyone, his tank too, runs straight away from him for 3 s
 *       (21 yd; heroic 4 s, 28 yd). A Magic dispel or any damage ends it.
 *   N3  Frenzy, 12 s: attacks 150% faster for 8 s; an enrage removal ends it.
 *   N4  Lava Breath, 18 s: 2 s, 54 degrees, 35 yd, 60%. Every pool it touches is gone, 4% to the whole raid each.
 *   N5  Scorched on the tank it hit: +50% Fire taken for 25 s. The other tank takes the next one.
 *   N7  Magma Spit: 20% on a melee hit taken, 1% a second a stack, 3 stacks at most.
 *   H1  A pool that goes sets off every pool within 8 yd 0.2 s later, and so on.
 *   H2  A runner who enters a pool sets it off, chain included, and takes its burn.
 *
 * Bots: the marks go to named places in the lane he faces (BombSpots), the holding tank stands at that lane's head,
 * the off tank at the next one's from 14 s (NextLane: the fullest) and taunts as the breath lands; six seconds before
 * a run ClearBehind (section 10 #27 A) finds everyone ground with no pool behind it.
 *
 * Every firing logs one line "mc magmadar <mechanic> ..."; the end logs the counters.
 * `.dbtest mc magmadar info|state|bomb|howl|flight|frenzy|breath|lane [deg]|pool|burst`.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The Frenzy's emote row and the values of Magma Spit are stock
 * data.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "BrandsLogic.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlight.h"
#include "DungeonKitFlightLogic.h"
#include "MagmadarLogic.h"
#include "MechanicClearBehind.h"
#include "MechanicDescriptor.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreRework.h"
#include "MoltenCoreShared.h"
#include "MoltenCoreTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <limits>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;

namespace
{
    using namespace McMagmadar;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;

    constexpr uint8 kSchoolFire = 2;
    constexpr uint32 kNever = std::numeric_limits<uint32>::max();
    constexpr uint32 kFaceEveryMs = 250;
    constexpr uint32 kBurstLookMs = 2000;
    constexpr uint32 kSwapWithinMs = 5000;
    constexpr uint32 kCalmedSlackMs = 500;          // the Frenzy's own end is not an early one
    // A named cast with InterruptFlags 0 that a school lockout does not refuse.
    constexpr TriggerCastFlags kBarFlags = TRIGGERED_IGNORE_GCD;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    struct LitPool
    {
        uint32 id = 0;
        uint32 atMs = 0;
    };

    // Everything one fight owns, reset as one value at the pull and at the end.
    struct FightState
    {
        LoopClock clock;
        int lane = Tune::kLaneFirstDeg;
        int nextLane = Tune::kLaneSecondDeg;
        ObjectGuid holder;                          // the tank the lane is held by
        ObjectGuid offTank;                         // the tank sent to the next lane

        std::vector<std::pair<ObjectGuid, Position>> landed;    // marks that ended, dropped at the next update
        std::vector<std::pair<ObjectGuid, uint32>> fused;       // a runner and the pool it entered
        std::vector<LitPool> lit;
        uint32 waveBursts = 0;                      // of the chain that burns now
        uint32 frenzyEndsAt = 0;
        uint32 testFlightAt = kNever;
        uint32 testLandAt = kNever;
        uint32 faceMs = 0;

        std::vector<MechanicHandle> marks;
        MechanicHandle hint;
        MechanicHandle cone;
        BreathBlow breath;
        MechanicHandle tankSpot;

        uint32 bombs = 0;
        uint32 pools = 0;
        uint32 peakPools = 0;
        uint32 bursts = 0;
        uint32 longestChain = 0;
        uint32 breaths = 0;
        uint32 breathHits = 0;
        uint32 howls = 0;
        uint32 runs = 0;
        uint32 immune = 0;
        uint32 broken = 0;
        uint32 crossed = 0;
        uint32 poolHits = 0;
        uint32 frenzies = 0;
        uint32 calmed = 0;
        uint32 swaps = 0;
    };

    struct boss_magmadar_rework : public MoltenCoreKit::McRaidBossAI
    {
        explicit boss_magmadar_rework(Creature* creature) : McRaidBossAI(creature, kSlot)
        {
            me->SetCombatMovement(false);
            _arena.Configure(ArenaFor(kSlot), LeashOptions(kBossKeys[kSlot]));
        }

        // ---- `.dbtest mc magmadar <mechanic>`: now, beside the loop ----

        void TestBomb() { Marks(); }
        void TestHowl()
        {
            HowlHint();
            Howl();
            _f.testFlightAt = FightMs() + Tune::kHowlCastMs;
        }
        void TestFlight() { Flight(); }
        void TestFrenzy() { Frenzy(); }
        void TestBreath()
        {
            Breath();
            _f.testLandAt = FightMs() + Tune::kBreathCastMs;
        }
        void TestLane(int lane)
        {
            _f.lane = std::clamp(lane, Tune::kLaneMinDeg, Tune::kLaneMaxDeg);
            SendTanks(false, Tune::kNextLaneAtMs);
        }
        uint32 TestPool(Position const& at) { return DropPool(at); }
        bool TestBurst(Position const& at)
        {
            std::vector<PoolSpot> const all = _pools.All();
            Vec2 const from{ at.GetPositionX(), at.GetPositionY() };
            auto const it = std::min_element(all.begin(), all.end(), [&from](PoolSpot const& a, PoolSpot const& b)
            {
                return DungeonKit::Distance(a.at, from) < DungeonKit::Distance(b.at, from);
            });
            if (it == all.end())
                return false;

            Light({ it->id }, "test");
            return true;
        }

        std::string FightLine() const
        {
            uint32 const now = FightMs();
            return Acore::StringFormat("magmadar: loop {} next {} in {}s lane {} next {} facing {:.0f} pools {} lit {} "
                "runners {} | {}", _f.clock.Loop(), BeatName(_f.clock.Next()),
                _f.clock.NextAtMs() > now ? (_f.clock.NextAtMs() - now) / 1000 : 0, _f.lane, _f.nextLane,
                me->GetOrientation() * 180.f / DungeonKit::kPi, _pools.Count(), _f.lit.size(), _flights.Count(),
                Counters());
        }

    protected:
        void OnPull(Unit* /*who*/) override
        {
            _f = FightState{};
            ++_serial;
            Mechanic::BeginEncounter(me, { .bossStateId = kSlot });
            _arena.Engage(me);
            if (!me->HasAura(SPELL_MAGMA_SPIT))
                me->AddAura(SPELL_MAGMA_SPIT, me);

            uint32 const serial = _serial;
            MoltenCoreKit::PoolSpec pool;
            pool.radius = Tune::kPoolYd;
            pool.pct = Tune::kPoolPct;
            pool.tickMs = Tune::kPoolTickMs;
            pool.lifeMs = 0;
            pool.school = kSchoolFire;
            pool.burnSpell = SPELL_POOL_BURN;
            pool.tag = TAG_POOL;
            pool.onHit = [this, serial](Unit* hit)
            {
                if (serial == _serial && hit && hit->IsPlayer())
                    ++_f.poolHits;
            };
            _pools.Configure(std::move(pool));

            Describe();
            Mechanic::HoldTankFacing(me);
            SendTanks(false, Tune::kNextLaneAtMs);
            Log("plan", Acore::StringFormat("bombs={} flight={:.0f}yd lane={}", Targets(BombPer(Heroic())),
                FlightYd(Heroic()), _f.lane));
        }

        void UpdateFight(uint32 diff) override
        {
            if (!_arena.Update(me, diff))
                return;

            uint32 const now = FightMs();
            DropLanded();
            _pools.Update(me, diff);
            _flights.Update(me, diff);
            BurnFused();

            for (Beat const beat : _f.clock.Due(now))
                Fire(beat);
            if (now >= _f.testFlightAt)
            {
                _f.testFlightAt = kNever;
                Flight();
            }
            if (now >= _f.testLandAt)
            {
                _f.testLandAt = kNever;
                _f.breath.Due(now);
            }
            if (_f.breath.Lands(now))
                Land();

            RunBursts(now);
            FaceTank(diff);
            if (!me->HasUnitState(UNIT_STATE_CASTING))
                DoMeleeAttackIfReady();
        }

        void OnBeat() override
        {
            uint32 const now = FightMs();
            KeepHolder(now);
            if (_f.frenzyEndsAt && !me->HasAura(SPELL_FRENZY))
            {
                if (now + kCalmedSlackMs < _f.frenzyEndsAt)
                {
                    ++_f.calmed;
                    Log("frenzy", Acore::StringFormat("calmed left={}ms", _f.frenzyEndsAt - now));
                }
                _f.frenzyEndsAt = 0;
            }
        }

        void OnFightEnd(DungeonKit::Raid::FightEnd why) override
        {
            LogSummary(me, kBossKeys[kSlot], Counters());
            for (MechanicHandle const h : _f.marks)
                Mechanic::Cancel(me, h);
            for (MechanicHandle const h : { _f.hint, _f.cone, _f.tankSpot })
                if (h)
                    Mechanic::Cancel(me, h);
            Mechanic::ReleaseTankFacing(me);
            _flights.Clear(me);
            _pools.Clear(me);
            _arena.Reset();
            if (why != DungeonKit::Raid::FightEnd::Kill)
            {
                me->RemoveAurasDueToSpell(SPELL_FRENZY);
                me->InterruptNonMeleeSpells(false);
            }
            _f = FightState{};
            ++_serial;
        }

        void OnKill(Unit* /*killer*/) override
        {
            AddLoot(BossListRef(kSlot, Heroic()));
        }

        std::string PullDetail() const override
        {
            return Acore::StringFormat("bombs={}", Targets(BombPer(Heroic())));
        }

        std::string KillDetail() const override
        {
            return Acore::StringFormat("loops={} pools_left={} bursts={}", _f.clock.Loop(), _pools.Count(),
                _f.bursts);
        }

        void FightAuras(std::vector<uint32>& spells) const override
        {
            spells.insert(spells.end(), { uint32(SPELL_BOMB_MARK), uint32(SPELL_PANIC), uint32(SPELL_PANIC_HEROIC),
                uint32(SPELL_SCORCHED), uint32(SPELL_MAGMA_SPIT_BURN) });
        }

        std::vector<uint32> MarkAuras() const override { return { SPELL_BOMB_MARK }; }

        bool BrandBusy(uint32 /*brand*/) const override
        {
            return MoltenCoreKit::InWindows(MoltenCoreKit::kBusyMagmadar, FightMs());
        }

        bool OutOfPlay(Player const* player) const override
        {
            return McRaidBossAI::OutOfPlay(player) || (player && _flights.Flying(player->GetGUID()));
        }

        // His summons are looks.
        bool ZoneSummon(Creature* /*summon*/) const override { return false; }

    private:
        void Fire(Beat beat)
        {
            switch (beat)
            {
                case Beat::Marks: Marks(); break;
                case Beat::HowlHint: HowlHint(); break;
                case Beat::Howl: Howl(); break;
                case Beat::Flight: Flight(); break;
                case Beat::Frenzy: Frenzy(); break;
                case Beat::NextLane: PickNextLane(); break;
                case Beat::Breath: Breath(); break;
                case Beat::Land: _f.breath.Due(FightMs()); break;
            }
        }

        bool Bar(uint32 spell, char const* what)
        {
            SpellCastResult const result = me->CastSpell(me, spell, kBarFlags);
            if (result == SPELL_CAST_OK)
                return true;

            // The mechanic goes on by the clock: its emote and its shape are there.
            Log(what, Acore::StringFormat("no bar result={}", uint32(result)));
            return false;
        }

        // Koro's standard: the resolve copies ignore caster modifiers, so the percent grows here.
        float Grown(float pct) const
        {
            return me->HasAura(MoltenCoreKit::SPELL_BRAND_INSPIRE) ? pct * (1.f + Tune::kInspiredPct / 100.f) : pct;
        }

        std::vector<Player*> Raid() const { return MoltenCoreKit::LivingPlayers(me, Tune::kRaidYd); }

        Position OnGround(Vec2 at) const
        {
            float const z = me->GetMapHeight(at.x, at.y, me->GetPositionZ() + 5.f);
            return Position(at.x, at.y, z > INVALID_HEIGHT ? z : me->GetPositionZ(), 0.f);
        }

        // ---- N1, N2: Lava Bomb and its pools ----

        void Marks()
        {
            std::vector<Player*> const picks = RandomPlayers(me, kSlot, Targets(BombPer(Heroic())), true);
            std::vector<Vec2> spots = BombSpots(DungeonKit::PlaneOf(me), _f.lane, picks.size(), _pools.All());
            uint32 const serial = _serial;
            _f.marks.clear();
            for (Player* p : picks)
            {
                BossMechanics::DropSpotRule rule;
                rule.Within(FloorBounds(kSlot));
                Vec2 const from = DungeonKit::PlaneOf(p);
                auto const near = std::min_element(spots.begin(), spots.end(), [&from](Vec2 const& a, Vec2 const& b)
                {
                    return DungeonKit::Distance(a, from) < DungeonKit::Distance(b, from);
                });
                if (near != spots.end())
                {
                    rule.Prefer(OnGround(*near), Tune::kBombSpotYd);
                    spots.erase(near);
                }

                DungeonKit::ImpactSpec impact;          // telegraph only: the pool is the hit
                impact.pct = 0.f;
                impact.weakened = false;
                impact.tag = TAG_BOMB;
                ObjectGuid const carrier = p->GetGUID();
                MechanicHandle const h = DungeonKit::FollowThenLand(me, p, Tune::kPoolYd, Ms(Tune::kMarkMs), impact,
                    [this, serial, carrier](Creature* /*owner*/, Position const& spot,
                        BossMechanics::ResolveResult const&)
                    {
                        if (serial == _serial)
                            _f.landed.emplace_back(carrier, spot);
                    }).DropSpot(rule).Color(BossMechanics::Color::Green).Handle();
                if (!h)
                    continue;

                _f.marks.push_back(h);
                me->AddAura(SPELL_BOMB_MARK, p);
                ++_f.bombs;
            }
            Talk(EMOTE_BOMB);
            LogCycle("bomb", Acore::StringFormat("marked={} lane={} pools={}", _f.marks.size(), _f.lane,
                _pools.Count()));
        }

        uint32 DropPool(Position const& at)
        {
            uint32 const id = _pools.Drop(me, at);
            if (!id)
                return 0;

            ++_f.pools;
            _f.peakPools = std::max(_f.peakPools, uint32(_pools.Count()));
            return id;
        }

        // A carrier who died in the 4 s leaves none.
        void DropLanded()
        {
            if (_f.landed.empty())
                return;

            std::vector<std::pair<ObjectGuid, Position>> const landed = std::exchange(_f.landed, {});
            uint32 n = 0;
            for (auto const& [guid, at] : landed)
                if (MoltenCoreKit::CountsAsPlayer(ObjectAccessor::GetPlayer(*me, guid)) && DropPool(at))
                    ++n;
            Log("pools", Acore::StringFormat("formed={} standing={}", n, _pools.Count()));
        }

        // ---- the bursts (N4, H1, H2) ----

        void Light(std::vector<uint32> const& ids, char const* why, uint32 inMs = 0)
        {
            uint32 const at = FightMs() + inMs;
            uint32 n = 0;
            for (uint32 const id : ids)
            {
                if (std::any_of(_f.lit.begin(), _f.lit.end(), [id](LitPool const& l) { return l.id == id; }))
                    continue;

                _f.lit.push_back({ id, at });
                ++n;
            }
            if (n && why)
                Log("lit", Acore::StringFormat("why={} pools={} standing={}", why, n, _pools.Count()));
        }

        // Every pool due goes: one hit on the whole raid for all of them, and on heroic their neighbors are next.
        void RunBursts(uint32 now)
        {
            std::vector<uint32> due;
            for (LitPool const& l : _f.lit)
                if (now >= l.atMs)
                    due.push_back(l.id);
            if (due.empty())
                return;

            std::erase_if(_f.lit, [now](LitPool const& l) { return now >= l.atMs; });
            std::vector<PoolSpot> const all = _pools.All();
            std::vector<uint32> next;
            uint32 n = 0;
            for (PoolSpot const& p : all)
            {
                if (std::find(due.begin(), due.end(), p.id) == due.end())
                    continue;

                if (Heroic())
                    for (uint32 const id : MoltenCoreKit::PoolsReached(all, p, Tune::kChainYd, due))
                        if (std::find(next.begin(), next.end(), id) == next.end())
                            next.push_back(id);
                if (n < Tune::kBurstLooksAWave)
                    if (Creature* look = me->SummonCreature(MoltenCoreKit::NPC_KIT_STALKER, OnGround(p.at),
                        TEMPSUMMON_TIMED_DESPAWN, kBurstLookMs))
                        look->CastSpell(look, SPELL_BURST_LOOK, true);
                _pools.Remove(me, p.id);
                ++n;
            }
            if (n)
            {
                GuidSet raid;
                for (Player* p : Raid())
                    raid.insert(p->GetGUID());
                DungeonKit::RegistryHitSpec hit;
                hit.pct = Grown(Tune::kBurstPct) * float(n);
                hit.tankPct = hit.pct;
                hit.school = kSchoolFire;
                hit.spellId = SPELL_BURST_HIT;
                hit.weakened = false;
                hit.tag = TAG_BURST;
                DungeonKit::RegistryHit(me, raid, hit);
                _f.bursts += n;
                _f.waveBursts += n;
            }
            Light(next, nullptr, Tune::kLinkMs);
            if (_f.lit.empty() && _f.waveBursts)
            {
                _f.longestChain = std::max(_f.longestChain, _f.waveBursts);
                LogCycle("burst", Acore::StringFormat("pools={} raid_pct={:.0f} left={}", _f.waveBursts,
                    Tune::kBurstPct * float(_f.waveBursts), _pools.Count()));
                _f.waveBursts = 0;
            }
        }

        // ---- N6: the howl and the run ----

        void HowlHint()
        {
            // Nothing is drawn and nobody is hit: the bots alone read it (section 10 #27 A).
            _f.hint = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kPanicReachYd, Ms(Tune::kHowlHintMs))
                .NoTelegraph().ClearBehind(BossMechanics::ClearBehind::Run(FlightYd(Heroic()),
                    Ms(PanicMs(Heroic())))).Within(FloorBounds(kSlot)).Tag(TAG_HOWL).Handle();
        }

        void Howl()
        {
            Bar(SPELL_HOWL_BAR, "howl");
            Talk(EMOTE_HOWL);
            LogCycle("howl", Acore::StringFormat("pools={}", _pools.Count()));
        }

        void Flight()
        {
            uint32 const serial = _serial;
            DungeonKit::FlightSpec spec;
            spec.fearSpell = PanicSpell(Heroic());
            spec.yards = FlightYd(Heroic());
            spec.speed = Tune::kRunSpeed;
            spec.dungeon = kLogDungeon;
            spec.boss = kBossKeys[kSlot];
            spec.onLeg = [this, serial](Player* runner, Vec2 from, Vec2 to)
            {
                if (serial == _serial && runner)
                    Leg(runner, from, to);
            };
            spec.onEnd = [this, serial](ObjectGuid /*runner*/, DungeonKit::FlightEnd why)
            {
                if (serial == _serial && why == DungeonKit::FlightEnd::Broken)
                    ++_f.broken;
            };
            uint32 ran = 0;
            uint32 immune = 0;
            for (Player* p : MoltenCoreKit::LivingPlayers(me, Tune::kPanicReachYd))
                ++(_flights.Start(me, p, spec) ? ran : immune);
            ++_f.howls;
            _f.runs += ran;
            _f.immune += immune;
            LogCycle("flight", Acore::StringFormat("ran={} immune={} yards={:.0f}", ran, immune, spec.yards));
        }

        // Normal: a pool they cross burns them by its own tick. Heroic: it goes off (H2).
        void Leg(Player* runner, Vec2 from, Vec2 to)
        {
            for (PoolSpot const& p : _pools.All())
            {
                if (!DungeonKit::LegEnters(from, to, p.at, p.radius))
                    continue;

                ++_f.crossed;
                if (Heroic())
                    _f.fused.emplace_back(runner->GetGUID(), p.id);
            }
        }

        void BurnFused()
        {
            if (_f.fused.empty())
                return;

            std::vector<std::pair<ObjectGuid, uint32>> const fused = std::exchange(_f.fused, {});
            GuidSet runners;
            std::vector<uint32> ids;
            for (auto const& [guid, id] : fused)
            {
                runners.insert(guid);
                ids.push_back(id);
                if (Player* p = ObjectAccessor::GetPlayer(*me, guid))
                    p->CastSpell(p, SPELL_FUSE_LOOK, true);
            }
            DungeonKit::RegistryHitSpec burn;
            burn.pct = Grown(Tune::kPoolPct);
            burn.tankPct = burn.pct;
            burn.school = kSchoolFire;
            burn.spellId = SPELL_POOL_BURN;
            burn.weakened = false;
            burn.tag = TAG_FUSE;
            DungeonKit::RegistryHit(me, runners, burn);
            Light(ids, "fuse");
        }

        // ---- N3 ----

        void Frenzy()
        {
            me->CastSpell(me, SPELL_FRENZY, true);
            _f.frenzyEndsAt = FightMs() + Tune::kFrenzyMs;
            ++_f.frenzies;
            Talk(EMOTE_FRENZY);
            LogCycle("frenzy", Acore::StringFormat("n={}", _f.frenzies));
        }

        // ---- N4, N5 ----

        void Breath()
        {
            if (Unit* victim = me->GetVictim())
                me->SetFacingToObject(victim);
            Bar(SPELL_BREATH_BAR, "breath");
            Talk(EMOTE_BREATH);
            uint32 const serial = _serial;
            // His victim is left to Land(): a frontal never hits it.
            _f.cone = Mechanic::Cone(me, me, Tune::kBreathAngleDeg, Tune::kBreathYd, Ms(Tune::kBreathCastMs),
                BossMechanics::TankExempt::Yes).Damage(Grown(Tune::kBreathPct)).School(kSchoolFire)
                .Spell(SPELL_BREATH_HIT).Within(FloorBounds(kSlot)).Color(BossMechanics::Color::Orange).Tag(TAG_BREATH)
                .OnHit([this, serial](Unit* hit)
                {
                    if (serial == _serial && hit && hit->IsPlayer())
                        ++_f.breathHits;
                }).OnResolve([this, serial](BossMechanics::ResolveResult const& /*result*/)
                {
                    if (serial != _serial)
                        return;

                    BreathBlow::Aim aim;
                    aim.victim = me->GetVictim() ? me->GetVictim()->GetGUID().GetRawValue() : 0;
                    aim.at = DungeonKit::PlaneOf(me);
                    aim.facing = me->GetOrientation();
                    _f.breath.Resolved(aim);
                }).Handle();
            _f.breath.Cast(bool(_f.cone));
            LogCycle("breath", Acore::StringFormat("lane={} facing={:.0f} tank={}", _f.lane,
                me->GetOrientation() * 180.f / DungeonKit::kPi,
                me->GetVictim() ? me->GetVictim()->GetName() : std::string("-")));
        }

        void Land()
        {
            std::optional<BreathBlow::Aim> aim = _f.breath.Take();
            if (!aim)
            {
                // The cone never told: it may not burn anyone after this.
                if (_f.cone)
                    Mechanic::Cancel(me, _f.cone);
                Log("landed", "no resolve");
                aim = BreathBlow::Aim{ me->GetVictim() ? me->GetVictim()->GetGUID().GetRawValue() : 0,
                    DungeonKit::PlaneOf(me), me->GetOrientation() };
            }
            _f.cone = {};
            ++_f.breaths;
            Vec2 const at = aim->at;
            float const facing = aim->facing;
            // The pools first: the tank takes their burst before Scorched is on it.
            Light(PoolsInCone(_pools.All(), at, facing), "breath");
            RunBursts(FightMs());

            // Whom the cone left out, whoever holds him by now.
            Player* tank = aim->victim ? ObjectAccessor::GetPlayer(*me, ObjectGuid(aim->victim)) : nullptr;
            bool const hit = tank && tank->IsAlive() && ConeTouches(at, facing, DungeonKit::PlaneOf(tank),
                tank->GetCombatReach());
            if (hit)
            {
                DungeonKit::RegistryHitSpec spec;
                spec.pct = Grown(Tune::kBreathPct);
                spec.tankPct = spec.pct;
                spec.school = kSchoolFire;
                spec.spellId = SPELL_BREATH_HIT;
                spec.weakened = false;
                spec.rider = SPELL_SCORCHED;
                spec.tag = TAG_BREATH_TANK;
                DungeonKit::RegistryHit(me, { tank->GetGUID() }, spec);
            }

            Player* off = ObjectAccessor::GetPlayer(*me, _f.offTank);
            bool const swap = tank && off && off->IsAlive() && off != tank
                && Mechanic::TauntSwapNow(me, nullptr, Ms(kSwapWithinMs));
            if (swap)
                ++_f.swaps;
            _f.holder = swap ? off->GetGUID() : ObjectGuid::Empty;
            _f.offTank.Clear();
            _f.lane = _f.nextLane;
            // The clock stands in the new loop already.
            SendTanks(false, TankSpotMs());
            Log("landed", Acore::StringFormat("tank={} hit={} swap_to={} lane={} standing={}",
                tank ? tank->GetName() : std::string("-"), hit ? 1 : 0, swap ? off->GetName() : std::string("-"),
                _f.lane, _pools.Count()));
        }

        // ---- the tanks' places (bots) ----

        // In a howl loop the holder is let go early, to look for clear ground of its own.
        uint32 TankSpotMs() const
        {
            return HowlLoop(_f.clock.Loop()) ? Tune::kHowlAtMs + Tune::kHowlCastMs - Tune::kHowlHintMs
                : Tune::kNextLaneAtMs;
        }

        Player* OffTank() const
        {
            Player* best = nullptr;
            for (Player* p : Raid())
            {
                if (p == me->GetVictim() || !p->HasTankSpec())
                    continue;

                bool const worse = best && (p->HasAura(SPELL_SCORCHED) > best->HasAura(SPELL_SCORCHED)
                    || (p->HasAura(SPELL_SCORCHED) == best->HasAura(SPELL_SCORCHED)
                        && me->GetExactDist2d(p) >= me->GetExactDist2d(best)));
                if (!worse)
                    best = p;
            }
            return best;
        }

        Player* Holder() const
        {
            if (Player* named = ObjectAccessor::GetPlayer(*me, _f.holder))
                if (named->IsAlive())
                    return named;

            Player* victim = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            return victim && victim->HasTankSpec() ? victim : nullptr;
        }

        void SendTanks(bool offToo, uint32 ms)
        {
            if (_f.tankSpot)
                Mechanic::Cancel(me, _f.tankSpot);
            _f.tankSpot = {};
            Vec2 const at = DungeonKit::PlaneOf(me);
            std::unordered_map<ObjectGuid, Position> spots;
            if (Player* holder = Holder())
                spots[holder->GetGUID()] = OnGround(LaneHead(at, _f.lane));
            if (Player* off = offToo ? ObjectAccessor::GetPlayer(*me, _f.offTank) : nullptr)
                spots[off->GetGUID()] = OnGround(LaneHead(at, _f.nextLane));
            if (spots.empty())
                return;

            _f.tankSpot = Mechanic::Spot(me, spots, Ms(ms), Tune::kTankSpotYd).HoldTankFacing().NoTelegraph()
                .Within(FloorBounds(kSlot)).Tag(TAG_TANK_SPOT).Handle();
        }

        // Once the swap has had its time, whoever has him holds the lane.
        void KeepHolder(uint32 now)
        {
            uint32 const loopAt = _f.clock.Loop() * Tune::kLoopMs;
            if (now < loopAt + kSwapWithinMs || now + kSwapWithinMs / 2 > loopAt + TankSpotMs())
                return;

            Player* victim = me->GetVictim() ? me->GetVictim()->ToPlayer() : nullptr;
            if (!victim || !victim->HasTankSpec() || victim->GetGUID() == _f.holder)
                return;

            _f.holder = victim->GetGUID();
            SendTanks(false, loopAt + TankSpotMs() - now);
        }

        void PickNextLane()
        {
            _f.nextLane = NextLane(_f.lane, _pools.All(), DungeonKit::PlaneOf(me), Heroic());
            Player* off = OffTank();
            _f.offTank = off ? off->GetGUID() : ObjectGuid::Empty;
            // Whoever has him now takes this breath.
            _f.holder.Clear();
            SendTanks(true, Tune::kLoopMs - Tune::kNextLaneAtMs);
            Log("next-lane", Acore::StringFormat("lane={} next={} off_tank={}", _f.lane, _f.nextLane,
                off ? off->GetName() : std::string("-")));
        }

        // He does not chase, so nothing else turns him.
        void FaceTank(uint32 diff)
        {
            _f.faceMs += diff;
            if (_f.faceMs < kFaceEveryMs)
                return;

            _f.faceMs = 0;
            Unit* victim = me->GetVictim();
            if (victim && !me->HasInArc(DungeonKit::kPi / 36.f, victim))
                me->SetFacingToObject(victim);
        }

        void Describe()
        {
            BossMechanics::Descriptor d;
            d.tauntSwaps.emplace_back(me->GetEntry(), uint32(SPELL_SCORCHED), uint8(1));
            // Loss of control: a healer who is free again frees the others first.
            d.dispels.emplace_back(uint32(PanicSpell(Heroic())), uint8(3), true);
            Mechanic::Describe(me, std::move(d));
        }

        std::string Counters() const
        {
            return Acore::StringFormat("bombs={} pools={} pools_peak={} pool_hits={} bursts={} chain_max={} breaths={} "
                "breath_hits={} swaps={} howls={} runs={} immune={} broken={} crossed={} frenzies={} calmed={}",
                _f.bombs, _f.pools, _f.peakPools, _f.poolHits, _f.bursts, _f.longestChain, _f.breaths, _f.breathHits,
                _f.swaps, _f.howls, _f.runs, _f.immune, _f.broken, _f.crossed, _f.frenzies, _f.calmed);
        }

        FightState _f;
        uint32 _serial = 0;
        DungeonKit::ArenaGuard _arena;
        MoltenCoreKit::LavaPools _pools;
        DungeonKit::StraightFlights _flights;
    };

    // ---- `.dbtest mc magmadar` ----

    boss_magmadar_rework* FindAI(ChatHandler* handler)
    {
        Creature* boss = McTest::FindBoss(handler, NPC_MAGMADAR);
        if (!boss)
            return nullptr;

        boss_magmadar_rework* ai = boss->IsAIEnabled ? dynamic_cast<boss_magmadar_rework*>(boss->AI()) : nullptr;
        if (!ai || !ai->InFight())
        {
            handler->SendErrorMessage("Magmadar is not in a fight (or runs another script).");
            return nullptr;
        }
        return ai;
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_magmadar_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        handler->SendSysMessage(ai->StateLine());
        handler->SendSysMessage(ai->FightLine());
        return true;
    }

    template <void (boss_magmadar_rework::*Mech)()>
    bool HandleFire(ChatHandler* handler)
    {
        boss_magmadar_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        (ai->*Mech)();
        return true;
    }

    // Degrees: 180 south, 90 west.
    bool HandleLane(ChatHandler* handler, uint32 degrees)
    {
        boss_magmadar_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        ai->TestLane(int(std::min<uint32>(degrees, 360)));
        handler->SendSysMessage(ai->FightLine());
        return true;
    }

    // A pool where the GM stands; `burst` sets off the one nearest to the GM.
    bool HandlePool(ChatHandler* handler)
    {
        boss_magmadar_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        handler->PSendSysMessage("pool {}", ai->TestPool(handler->GetPlayer()->GetPosition()));
        return true;
    }

    bool HandleBurst(ChatHandler* handler)
    {
        boss_magmadar_rework* ai = FindAI(handler);
        if (!ai)
            return false;

        if (ai->TestBurst(handler->GetPlayer()->GetPosition()))
            return true;

        handler->SendErrorMessage("No pool stands.");
        return false;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "", McTest::BossRun<kSlot>, SEC_GAMEMASTER, Console::No },
            { "info", McTest::BossInfo<kSlot>, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "bomb", HandleFire<&boss_magmadar_rework::TestBomb>, SEC_GAMEMASTER, Console::No },
            { "howl", HandleFire<&boss_magmadar_rework::TestHowl>, SEC_GAMEMASTER, Console::No },
            { "flight", HandleFire<&boss_magmadar_rework::TestFlight>, SEC_GAMEMASTER, Console::No },
            { "frenzy", HandleFire<&boss_magmadar_rework::TestFrenzy>, SEC_GAMEMASTER, Console::No },
            { "breath", HandleFire<&boss_magmadar_rework::TestBreath>, SEC_GAMEMASTER, Console::No },
            { "lane", HandleLane, SEC_GAMEMASTER, Console::No },
            { "pool", HandlePool, SEC_GAMEMASTER, Console::No },
            { "burst", HandleBurst, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_magmadar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_magmadar_rework, kInstanceScriptName);
    McTest::RegisterBoss(kBossKeys[kSlot], TestCommands());
}
