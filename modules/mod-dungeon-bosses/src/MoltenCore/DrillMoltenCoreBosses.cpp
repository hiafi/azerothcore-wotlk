/*
 * mod-dungeon-bosses, Molten Core: the drivers of the drills for the boss work packages (WP G1; HANDOFF section 4.4
 * rows 3 to 10). Drill only, as DrillMoltenCore.cpp: registered in the sim alone, and their creature rows
 * (302259 to 302264) are in a scratch world schema (the build's G1-RUN-PLAN).
 *
 * The bosses' own AIs are bound to map 409, so each driver runs the one mechanic of its row on the sim's boss
 * stand-in: the numbers, tags and pickers are the boss's *Logic.h, the moving parts the shared kit's (PortalPairs,
 * LivingBombs, FixatedRunner, LiveChain, FollowThenLand). What a boss file registers for the bots stands in its
 * anonymous namespace and is written again here, each marked "as boss_<name>_rework.cpp <function>": change both.
 *
 *   shazzrah   row 3: NameEnds, SendBots, the hold and the coming out; the landing, the curse bursts and the orb
 *   geddon     row 4: Plan (hold, catch, keep clear) over two lines and the lava, then over four
 *   ragnaros   rows 5 to 7: Wrath with the look behind and a burning band; the Sons; two meteors and the aimed throw
 *   golemagg   row 8: the held dogs, the hunts and the chains: 2 s of warning as in his fight, and without it
 *   majordomo  row 9: the shields' filter, two parks, the coals and their carriers
 *   gehennas   row 10: the fire that is a Zone below 5 stacks and a Soak from there on, and the Fist that lands in a
 *              Drought and is a Zone for all
 *
 * Every hit is 1% of the reference row: counts, not wounds. The verdicts are the drills' own group tags and the
 * "mc drill <row> ..." lines. Each driver turns its floor plan and changes its picks from one iteration to the next
 * (Mc::TurnOf, Mc::Rolls), and holds a control (MoltenCoreDrill.h).
 * Mirrored stock code (AGENTS.md credit rule): none.
 */

#include "BossMechanics.h"
#include "Creature.h"
#include "DrillMoltenCore.h"
#include "DungeonKit.h"
#include "DungeonKitChain.h"
#include "DungeonKitFields.h"
#include "DungeonKitRingLogic.h"
#include "GeddonLogic.h"
#include "GehennasLogic.h"
#include "GolemaggLogic.h"
#include "MajordomoLogic.h"
#include "MechanicBotGuard.h"
#include "MechanicBotView.h"
#include "MechanicProviders.h"
#include "MoltenCoreDrill.h"
#include "MoltenCoreKit.h"
#include "MoltenCoreShared.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "PortalPairs.h"
#include "RagnarosLogic.h"
#include "ScriptMgr.h"
#include "ShazzrahLogic.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
    using namespace MoltenCoreDrill;
    using BossMechanics::Anchor;
    using BossMechanics::Eligibility;
    using BossMechanics::MechanicHandle;
    using BossMechanics::MechanicRef;
    using BossMechanics::ResolveResult;
    using DungeonKit::PlaneOf;
    using DungeonKit::Vec2;

    // mod-boss-mechanics' two harmless stacking auras (10 stacks, 2 min): a boss's curse, a guard's shield.
    constexpr uint32 SPELL_BAITED = 205008;
    constexpr uint32 SPELL_MARKED = 205009;
    constexpr uint32 SPELL_SELF_ROOT = 42716;       // stock: the hold inside a portal pair
    constexpr uint32 kMarkerDisplay = 11686;        // stock: the invisible stalker
    constexpr float kPct = 1.f;                     // of every hit: a count

    uint32 TankCount(std::vector<Player*> const& players)
    {
        return uint32(std::count_if(players.begin(), players.end(), [](Player* p) { return p->HasTankSpec(); }));
    }

    void SetStacks(Creature* boss, Player* player, uint32 spell, uint32 stacks)
    {
        player->RemoveAurasDueToSpell(spell);
        if (!stacks)
            return;
        if (Aura* aura = boss->AddAura(spell, player))
            aura->SetStackAmount(uint8(stacks));
    }

    uint32 StacksOn(Unit const* unit, uint32 spell)
    {
        Aura const* aura = unit->GetAura(spell);
        return aura ? aura->GetStackAmount() : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The base of the six
    // ----------------------------------------------------------------------------------------------------------------

    // It puts the stand-in on open floor, then runs what is due on its clock.
    class BossDrillAI : public DriverAI
    {
    public:
        BossDrillAI(Creature* c, char const* row, uint32 run, float roomYd, uint32 seconds) : DriverAI(c),
            _rolls(run), _row(row), _run(run), _roomYd(roomYd), _endMs((seconds - 3) * 1000) { }

    protected:
        using Beat = std::function<void(Creature* boss)>;

        virtual void Plan(Creature* boss) = 0;
        virtual void Update(Creature* /*boss*/, uint32 /*diff*/) { }
        // The counters of the `end` line, and every shape and unit of the drill gone.
        virtual std::string Finish(Creature* boss) = 0;

        void Begin(Creature* boss) final
        {
            BossMechanics::NavOracleStats stats;
            BossMechanics::NavOracle nav(boss->GetVictim() ? boss->GetVictim() : boss, &stats);
            float const z = boss->GetPositionZ();
            Mc::RoomGround const room = Mc::FindRoomGround(Flat(boss), _roomYd, [&nav, z](BossMechanics::Flee::Vec2 p)
            {
                BossMechanics::Geo::Vec3 spot{ p.x, p.y, z };
                return nav.Walkable(spot) && std::hypot(spot.x - p.x, spot.y - p.y) <= Mc::kKiteSnapYd;
            });
            _center = { room.center.x, room.center.y };
            Position const at = On(boss, _center);
            boss->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), boss->GetOrientation());
            _turn = Mc::TurnOf(_run);
            Log(Acore::StringFormat("begin run={} raid={} tanks={} center=({:.1f},{:.1f},{:.1f}) room={:.0f} gaps={} "
                "of {} turn={:.2f}{}", _run, Raid(boss).size(), TankCount(Raid(boss)), at.GetPositionX(),
                at.GetPositionY(), at.GetPositionZ(), _roomYd, room.gaps, room.cells, _turn,
                stats.probeNoMesh ? " NO NAVMESH: this run does not count"
                : !Mc::RoomCounts(room) ? " THE FLOOR IS CUT: this run does not count" : ""));
            Plan(boss);
            At(_endMs, [this](Creature* b)
            {
                std::string const counters = Finish(b);
                Mechanic::Describe(b, BossMechanics::Descriptor());
                Log(Acore::StringFormat("end run={} raid={} {}", _run, Raid(b).size(), counters));
                Over();
            });
        }

        void Tick(Creature* boss, uint32 diff) final
        {
            while (!_beats.empty() && _beats.begin()->first <= Clock())
            {
                auto const due = _beats.extract(_beats.begin());
                due.mapped()(boss);
            }
            if (Clock() < _endMs)
                Update(boss, diff);
        }

        void At(uint32 ms, Beat beat) { _beats.emplace(ms, std::move(beat)); }
        void Log(std::string const& detail) const { Say(_row, detail); }
        uint32 Run() const { return _run; }

        static Position On(WorldObject const* on, Vec2 p) { return Ground(on, p.x, p.y); }
        // A place of the drill's plan, `yd` from the middle, turned with it.
        Vec2 Spot(float bearing, float yd) const { return DungeonKit::Advance(_center, _turn + bearing, yd); }
        BossMechanics::SpotBounds Bounds(Creature* boss) const
        {
            return BossMechanics::SpotBounds().Circle(On(boss, _center), _roomYd);
        }

        // Everyone but his tank, or but all tanks.
        static std::vector<Player*> Others(Creature* boss, bool noTanks)
        {
            std::vector<Player*> out = Raid(boss);
            std::erase_if(out, [boss, noTanks](Player* p)
            {
                return p == boss->GetVictim() || (noTanks && p->HasTankSpec());
            });
            return out;
        }

        static Player* OffTank(Creature* boss)
        {
            for (Player* p : Raid(boss))
                if (p->HasTankSpec() && p != boss->GetVictim())
                    return p;
            return nullptr;
        }

        static void Drop(Creature* boss, MechanicHandle& handle)
        {
            if (handle)
                Mechanic::Cancel(boss, handle);
            handle = {};
        }

        static void DropAll(Creature* boss, std::vector<MechanicHandle>& handles)
        {
            for (MechanicHandle& handle : handles)
                Drop(boss, handle);
            handles.clear();
        }

        // The control's verdict of this iteration.
        void Judge(Creature* boss, Mc::Tally const& real, Mc::Tally const& control, uint32 tag, char const* what) const
        {
            bool const blind = Mc::Blind(real, control);
            if (blind)
                PostGroupFailure(boss, tag);
            Log(Acore::StringFormat("judge {} real={}/{} control={}/{}{}", what, real.failed, real.events,
                control.failed, control.events, blind ? " BLIND: this run measures nothing here" : ""));
        }

        // A stand-in enemy in the raid's fight.
        Creature* Body(Creature* boss, Vec2 at, CreatureAI* (*ai)(Creature*), uint32 lifeMs, bool fair = true) const
        {
            Creature* const body = boss->SummonCreature(NPC_DRILL_BODY, On(boss, at), TEMPSUMMON_TIMED_DESPAWN, lifeMs);
            if (!body)
                return nullptr;
            BossMechanics::Registry::GetOrCreate(boss->GetMap()).TrackUnit(boss->GetGUID(), body->GetGUID(),
                body->GetEntry(), true);
            body->SetLevel(boss->GetLevel());
            body->AIM_Initialize(ai(body));
            if (fair)
                for (Player* p : Raid(boss))
                    body->GetThreatMgr().AddThreat(p, 1.f, nullptr, true, true);
            return body;
        }

        Mc::Rolls _rolls;
        Vec2 _center;
        float _turn = 0.f;

    private:
        std::multimap<uint32, Beat> _beats;
        char const* _row;
        uint32 _run;
        float _roomYd;
        uint32 _endMs;
    };

    // A unit the drill moves: it does nothing by itself and takes damage as any other.
    struct DrillRunnerBody : public ScriptedAI
    {
        explicit DrillRunnerBody(Creature* c) : ScriptedAI(c)
        {
            me->SetReactState(REACT_PASSIVE);
            me->SetCombatMovement(false);
        }

        static CreatureAI* Make(Creature* c) { return new DrillRunnerBody(c); }

        void AttackStart(Unit* /*who*/) override { }
        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 /*diff*/) override { }
    };

    // An enemy a tank holds: it follows its victim, swings at nobody and never dies.
    struct DrillHeldBody : public ScriptedAI
    {
        // Who hit it with what: the hit as it lands.
        using Hurt = std::function<void(Unit* attacker, uint32 damage, DamageEffectType type, SpellSchoolMask school)>;

        explicit DrillHeldBody(Creature* c) : ScriptedAI(c) { }

        static CreatureAI* Make(Creature* c) { return new DrillHeldBody(c); }
        static DrillHeldBody* Of(Creature* c)
        {
            return c && c->IsAIEnabled ? dynamic_cast<DrillHeldBody*>(c->AI()) : nullptr;
        }

        void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask school) override
        {
            if (hurt && attacker)
                hurt(attacker, damage, type, school);
            damage = 0;
        }

        void MoveInLineOfSight(Unit* /*who*/) override { }
        void EnterEvadeMode(EvadeReason /*why*/) override { }
        void UpdateAI(uint32 /*diff*/) override { UpdateVictim(); }

        Hurt hurt;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 3: Shazzrah
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_drill_shazzrah : public BossDrillAI
    {
        using Tune = McShazzrah::Tune;

        explicit npc_mcore_drill_shazzrah(Creature* c)
            : BossDrillAI(c, "shazzrah", s_run++, Mc::kShazRoomYd, Mc::kShazSeconds) { }

        void Plan(Creature* boss) override
        {
            Kit::PortalSpec spec;
            spec.entry = NPC_MARKER;
            spec.exitYd = Tune::kExitYd;
            spec.parkSpell = SPELL_SELF_ROOT;
            spec.onEnter = [](Player* /*p*/, uint32 /*from*/, uint32 /*to*/)
            {
                return Kit::PortalVerdict{ Kit::kHeldInTransit, false };
            };
            spec.onExit = [this](std::vector<ObjectGuid> const& players, uint32 to) { ComesOut(players, to); };
            _portals.Configure(std::move(spec));
            for (Vec2 const& corner : McShazzrah::kCorners)
            {
                Vec2 const at = Spot(DungeonKit::BearingTo(McShazzrah::kSquareCenter, corner),
                    DungeonKit::Distance(McShazzrah::kSquareCenter, corner));
                uint32 const end = _portals.Open(boss, On(boss, at));
                // Nothing of the marker's own script: it stands there and is walked to.
                if (Creature* body = _portals.Body(boss, end))
                    body->AIM_Initialize(new NullCreatureAI(body));
            }
            _deal = _rolls.Below(uint32(McShazzrah::kDeals.size()));
            Deal(boss);

            for (uint32 n = 0; n < Mc::kShazCasts; ++n)
            {
                uint32 const at = Mc::kShazFirstMs + n * Tune::kLoopMs;
                bool const late = Mc::ShazLate(n);
                At(at, [this, late](Creature* b) { Cast(b, late); });
                if (late)
                    At(at + Tune::kSwingAtMs, [this](Creature* b) { NameEnds(b, Tune::kCastMs - Tune::kSwingAtMs); });
                At(at + Tune::kSwingAtMs + Tune::kBotAfterSwingMs, [this](Creature* /*b*/) { _letIn = true; });
                At(at + Tune::kCastMs, [this, n, late](Creature* b) { CastEnds(b, n, late); });
                At(at + Tune::kLandAtMs, [this](Creature* b) { Land(b); });
                At(at + Tune::kOrbAtMs, [this](Creature* b) { Orb(b); });
                At(at + Tune::kDealAgainMs, [this](Creature* b) { Deal(b); });
                At(at + Tune::kOrbAgainMs, [this](Creature* b) { Orb(b); });
            }
        }

        void Update(Creature* boss, uint32 diff) override
        {
            // As boss_shazzrah_rework.cpp SendBots.
            if (_letIn)
                for (auto const& [guid, end] : _runs)
                {
                    Player* const bot = ObjectAccessor::GetPlayer(*boss, guid);
                    if (!bot || _portals.Inside(guid))
                        continue;
                    Position const at = _portals.At(end);
                    if (bot->GetExactDist2d(&at) <= Tune::kBotEnterYd)
                        _portals.Enter(boss, bot, end);
                }
            _portals.Update(boss, diff);
        }

        std::string Finish(Creature* boss) override
        {
            DropAll(boss, _soaks);
            _portals.Clear(boss);
            for (Player* p : Raid(boss))
                p->RemoveAurasDueToSpell(SPELL_BAITED);
            Judge(boss, _named, _late, Mc::TAG_SHAZ_BLIND, "left-outside");
            return Acore::StringFormat("casts={} left_casts={} left_players={} tankless={} late_casts={} late_left={} "
                "late_players={} bursts={}", _named.events, _named.failed, _leftPlayers, _tankless, _late.events,
                _late.failed, _latePlayers, _bursts);
        }

    private:
        static inline uint32 s_run = 0;

        void Deal(Creature* boss)
        {
            _deal = McShazzrah::NextDeal(_deal, _rolls.Below(2));
            _pairs = McShazzrah::kDeals[_deal];
            for (std::array<uint32, 2> const& pair : _pairs)
                _portals.Link(boss, pair[0], pair[1], kMarkerDisplay);
        }

        void Cast(Creature* boss, bool late)
        {
            _way = _rolls.Below(2);
            _letIn = false;
            _runs.clear();
            std::vector<Player*> const raid = Raid(boss);
            for (Player* p : raid)
                p->RemoveAurasDueToSpell(SPELL_BAITED);
            for (Player* p : _rolls.Take(raid, raid.size() / Tune::kCursePer))
                SetStacks(boss, p, SPELL_BAITED, 1);
            if (!late)
                NameEnds(boss, Tune::kCastMs);
        }

        // As boss_shazzrah_rework.cpp NameEnds.
        void NameEnds(Creature* boss, uint32 leftMs)
        {
            std::array<uint32, 2> const ends = _pairs[_way];
            std::vector<Player*> const bots = Raid(boss);
            std::vector<McShazzrah::Runner> runners;
            for (Player* p : bots)
            {
                McShazzrah::Runner r;
                r.duty = p->HasTankSpec() || p == boss->GetVictim() ? McShazzrah::Duty::Tank
                    : p->HasHealSpec() ? McShazzrah::Duty::Healer : McShazzrah::Duty::Damage;
                r.cursed = p->HasAura(SPELL_BAITED);
                for (std::size_t i = 0; i < ends.size(); ++i)
                {
                    Position const at = _portals.At(ends[i]);
                    r.yd[i] = p->GetExactDist2d(&at);
                }
                runners.push_back(r);
            }
            std::vector<uint8> const taken = McShazzrah::AssignEnds(runners, true);
            std::array<GuidSet, 2> who;
            for (std::size_t i = 0; i < bots.size(); ++i)
            {
                who[taken[i]].insert(bots[i]->GetGUID());
                _runs.emplace_back(bots[i]->GetGUID(), ends[taken[i]]);
            }
            for (std::size_t i = 0; i < ends.size(); ++i)
            {
                if (who[i].empty())
                    continue;
                Eligibility named;
                named.carriers = who[i];
                MechanicRef ref = Mechanic::Soak(boss, Anchor(_portals.At(ends[i])), Tune::kBotEnterYd,
                    uint8(std::min<std::size_t>(who[i].size(), 40)), Ms(leftMs));
                ref.Eligible(named).MissedSoak(BossMechanics::MissedSoakMode::Never).MustMeet().NoTelegraph()
                    .Within(Bounds(boss)).Tag(McShazzrah::TAG_WAY_OUT);
                _soaks.push_back(ref.Handle());
            }
        }

        void CastEnds(Creature* boss, uint32 cast, bool late)
        {
            _letIn = false;
            std::vector<std::string> names;
            float farthest = 0.f;
            for (Player* p : Raid(boss))
                if (!_portals.Inside(p->GetGUID()))
                {
                    float yd = 0.f;
                    for (auto const& [guid, end] : _runs)
                        if (guid == p->GetGUID())
                        {
                            Position const at = _portals.At(end);
                            yd = p->GetExactDist2d(&at);
                        }
                    farthest = std::max(farthest, yd);
                    names.push_back(p->GetName());
                }
            std::array<uint32, 2> tanks{};
            for (Player* p : Raid(boss))
                if (p->HasTankSpec())
                    for (std::size_t i = 0; i < 2; ++i)
                        for (auto const& [guid, end] : _runs)
                            tanks[i] += guid == p->GetGUID() && end == _pairs[_way][i] && _portals.Inside(guid);
            bool const tankless = !tanks[0] || !tanks[1];
            (late ? _late : _named).Count(!names.empty());
            (late ? _latePlayers : _leftPlayers) += uint32(names.size());
            if (!late && !names.empty())
                PostGroupFailure(boss, Mc::TAG_SHAZ_LEFT);
            if (!late && tankless)
            {
                ++_tankless;
                PostGroupFailure(boss, Mc::TAG_SHAZ_TANKS);
            }
            std::string who;
            for (std::string const& name : names)
                who += (who.empty() ? "" : ",") + name;
            Log(Acore::StringFormat("cast={} named={} left={} farthest={:.1f} tanks={}/{} who={}", cast,
                late ? "at-the-swing" : "at-the-start", names.size(), farthest, tanks[0], tanks[1],
                who.empty() ? "-" : who));
            DropAll(boss, _soaks);
            _runs.clear();
            _portals.Release(boss);
        }

        // As boss_shazzrah_rework.cpp ComesOut: the cursed are spared.
        void ComesOut(std::vector<ObjectGuid> const& players, uint32 to)
        {
            Creature* const boss = Owner();
            if (!boss || std::none_of(players.begin(), players.end(), [boss](ObjectGuid const& guid)
            {
                Player const* p = ObjectAccessor::GetPlayer(*boss, guid);
                return p && p->HasAura(SPELL_BAITED);
            }))
                return;
            ++_bursts;
            Eligibility others;
            others.excludeAuras = { SPELL_BAITED };
            Mechanic::Circle(boss, Anchor(_portals.At(to)), Tune::kCurseBurstRadius, Ms(Tune::kCurseBurstWarnMs))
                .Damage(kPct).TankDamage(kPct).Eligible(others).Within(Bounds(boss)).Tag(McShazzrah::TAG_CURSE_BURST);
        }

        void Land(Creature* boss)
        {
            Position const gate = _portals.At(_pairs[_way][_rolls.Below(2)]);
            Vec2 const at = DungeonKit::Advance({ gate.GetPositionX(), gate.GetPositionY() },
                DungeonKit::BearingTo({ gate.GetPositionX(), gate.GetPositionY() }, _center), Tune::kExitYd);
            Eligibility others;
            others.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;
            Mechanic::Circle(boss, Anchor(On(boss, at)), Tune::kLandRadius, Ms(Tune::kLandWarnMs)).Damage(kPct)
                .Eligible(others).Within(Bounds(boss)).Tag(McShazzrah::TAG_LANDING);
            Deal(boss);
        }

        void Orb(Creature* boss)
        {
            uint32 const out = McShazzrah::PartnerOf(_pairs, _rolls.Below(uint32(McShazzrah::kGates)));
            Mechanic::Circle(boss, Anchor(_portals.At(out)), Tune::kOrbRadius, Ms(Tune::kOrbMs)).Damage(kPct)
                .TankDamage(kPct).Within(Bounds(boss)).Tag(McShazzrah::TAG_ORB);
        }

        Creature* Owner() const
        {
            TempSummon* const summon = me->ToTempSummon();
            return summon ? summon->GetSummonerCreatureBase() : nullptr;
        }

        Kit::PortalPairs _portals;
        McShazzrah::Pairs _pairs{};
        std::vector<std::pair<ObjectGuid, uint32>> _runs;       // who takes which end
        std::vector<MechanicHandle> _soaks;
        Mc::Tally _named;
        Mc::Tally _late;
        uint32 _deal = 0;
        uint32 _way = 0;
        uint32 _leftPlayers = 0;
        uint32 _latePlayers = 0;
        uint32 _tankless = 0;
        uint32 _bursts = 0;
        bool _letIn = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 4: Geddon
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_drill_geddon : public BossDrillAI
    {
        using Tune = McGeddon::Tune;

        explicit npc_mcore_drill_geddon(Creature* c)
            : BossDrillAI(c, "geddon", s_run++, Mc::kGedRoomYd, Mc::kGedSeconds) { }

        void Plan(Creature* boss) override
        {
            std::vector<Vec2> wall;
            for (uint32 i = 0; i < 24; ++i)
                wall.push_back(DungeonKit::Advance(_center, DungeonKit::kTwoPi * float(i) / 24.f, Mc::kGedRoomYd));
            _floor = DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::move(wall),
                boss->GetPositionZ() - 15.f, boss->GetPositionZ() + 15.f));

            for (std::size_t phase = 0; phase < std::size(Mc::kGedPhases); ++phase)
            {
                Mc::GedPhase const& p = Mc::kGedPhases[phase];
                At(p.fromMs, [this, phase](Creature* /*b*/)
                {
                    _phase = phase;
                    _scorched.clear();
                    Log(Acore::StringFormat("phase={} bombs={} lava={} planned={}", phase, Now().bombs,
                        Now().lava ? 1 : 0, Now().planned ? 1 : 0));
                    if (Now().lava)
                        for (uint32 at = Clock() + 12000; at + Tune::kWaveWarnMs + Tune::kWaveFloodMs <= Now().toMs;
                            at += Tune::kLoopMs)
                            At(at, [this](Creature* on) { Wave(on); });
                });
                for (uint32 i = 0; i < p.bombs; ++i)
                    At(p.fromMs + i * p.staggerMs, [this, i](Creature* b) { First(b, i); });
                At(p.toMs, [this](Creature* b) { Clear(b); });
            }
        }

        void Update(Creature* boss, uint32 diff) override
        {
            _bombs.Update(boss, diff);
            for (Blast const& blast : std::exchange(_blasts, {}))
                Burst(boss, blast);
            for (ObjectGuid const guid : std::exchange(_lost, {}))
                for (Line& line : _lines)
                    if (line.carrier == guid)
                    {
                        ++_dropped;
                        DropAll(boss, line.marks);
                        line.carrier.Clear();
                    }
            std::erase_if(_lines, [](Line const& l) { return l.carrier.IsEmpty(); });

            // The control's bombs: no shape at all, judged here.
            for (Line& line : _lines)
                if (!Now().planned && line.dueMs && Clock() >= line.dueMs)
                {
                    Player* const carrier = ObjectAccessor::GetPlayer(*boss, line.carrier);
                    line.dueMs = 0;
                    if (!carrier)
                        continue;
                    Blast blast;
                    blast.line = line.id;
                    blast.at = carrier->GetPosition();
                    for (Player* p : Raid(boss))
                        blast.hits += p != carrier && p->GetExactDist2d(carrier) <= Tune::kBombYd;
                    _blasts.push_back(blast);
                }

            // As boss_baron_geddon_rework.cpp UpdateLines: whoever was to catch it cannot.
            if (Now().planned)
                for (Line& line : _lines)
                {
                    if (line.dueMs < Clock() + Tune::kReplanUntilMs || Clock() < line.plannedMs + Tune::kReplanMs)
                        continue;
                    Player* const catcher = line.catcher ? ObjectAccessor::GetPlayer(*boss, line.catcher) : nullptr;
                    if (line.catcher && (!catcher || !catcher->IsAlive() || catcher == boss->GetVictim()
                        || _bombs.Carries(line.catcher)))
                        PlanLine(boss, line, false);
                }
        }

        std::string Finish(Creature* boss) override
        {
            Clear(boss);
            Mc::Tally planned = _blastsOf[0];
            planned.events += _blastsOf[1].events;
            planned.failed += _blastsOf[1].failed;
            Judge(boss, planned, _blastsOf[2], Mc::TAG_GED_BLIND, "bomb-hits");
            return Acore::StringFormat("two={}/{} four={}/{} untold={}/{} wrong_jump={}/{} strays={} no_pad={} "
                "no_catcher={} lost={} lava_ticks={}", _blastsOf[0].failed, _blastsOf[0].events, _blastsOf[1].failed,
                _blastsOf[1].events, _blastsOf[2].failed, _blastsOf[2].events, _wrong, _sent, _strays, _noPad,
                _noCatcher, _dropped, *_lavaTicks);
        }

    private:
        static inline uint32 s_run = 0;

        struct Line
        {
            uint32 id = 0;
            ObjectGuid carrier;
            ObjectGuid catcher;
            uint32 dueMs = 0;
            uint32 plannedMs = 0;
            Vec2 hold;
            std::optional<Vec2> pad;
            std::optional<Vec2> before;
            std::vector<MechanicHandle> marks;
        };

        struct Blast
        {
            uint32 line = 0;
            Position at;
            uint32 hits = 0;
        };

        Mc::GedPhase const& Now() const { return Mc::kGedPhases[_phase]; }

        void Clear(Creature* boss)
        {
            for (Line& line : _lines)
                DropAll(boss, line.marks);
            _bombs.Clear(boss);
            _lines.clear();
            _blasts.clear();
            _lost.clear();
        }

        bool Carries(ObjectGuid guid) const
        {
            return std::any_of(_lines.begin(), _lines.end(), [guid](Line const& l) { return l.carrier == guid; });
        }

        bool Catches(ObjectGuid guid, uint32 notId) const
        {
            return std::any_of(_lines.begin(), _lines.end(), [guid, notId](Line const& l)
            {
                return l.id != notId && l.catcher == guid;
            });
        }

        uint32 ScorchedMs(ObjectGuid guid) const
        {
            auto const it = _scorched.find(guid);
            return it != _scorched.end() && it->second > Clock() ? it->second - Clock() : 0;
        }

        void First(Creature* boss, uint32 id)
        {
            std::vector<Player*> pool = Others(boss, true);
            std::erase_if(pool, [this](Player* p) { return Carries(p->GetGUID()) || Catches(p->GetGUID(), ~0u); });
            pool = _rolls.Take(std::move(pool), 1);
            if (pool.empty())
                return;
            Line line;
            line.id = id;
            _lines.push_back(line);
            Give(boss, _lines.back(), pool.front(), true);
        }

        void Give(Creature* boss, Line& line, Player* to, bool moves)
        {
            line.carrier = to->GetGUID();
            line.dueMs = Clock() + Tune::kFuseMs;
            line.pad.reset();
            if (!Now().planned)
                return;
            Kit::BombSpec bomb;
            bomb.fuseMs = Tune::kFuseMs;
            bomb.radius = Tune::kBombYd;
            bomb.pct = kPct;
            bomb.carrierPct = 0.f;              // its own hit is nobody's mistake
            bomb.tag = McGeddon::TAG_BOMB;
            bomb.onBlast = [this, id = line.id](Player* carrier, Position const& at, ResolveResult const& r)
            {
                Blast blast;
                blast.line = id;
                blast.at = at;
                blast.hits = uint32(std::count_if(r.hits.begin(), r.hits.end(), [carrier](ObjectGuid const& guid)
                {
                    return guid.IsPlayer() && (!carrier || guid != carrier->GetGUID());
                }));
                _blasts.push_back(blast);
            };
            bomb.onLost = [this](ObjectGuid carrier) { _lost.push_back(carrier); };
            if (_bombs.Arm(boss, to, std::move(bomb)))
                PlanLine(boss, line, moves);
            else
                _lost.push_back(line.carrier);
        }

        void Burst(Creature* boss, Blast const& blast)
        {
            auto const it = std::find_if(_lines.begin(), _lines.end(), [&blast](Line const& l)
            {
                return l.id == blast.line;
            });
            if (it == _lines.end())
                return;
            Line& line = *it;
            bool const bad = blast.hits > 0;
            _blastsOf[_phase].Count(bad);
            if (bad && Now().planned)
                PostGroupFailure(boss, Now().bombs > 2 ? Mc::TAG_GED_BLAST_FOUR : Mc::TAG_GED_BLAST_TWO);
            ObjectGuid const was = line.carrier;
            ObjectGuid const named = line.catcher;
            _scorched[was] = Clock() + Tune::kScorchedMs;
            DropAll(boss, line.marks);
            line.catcher.Clear();
            line.before = Vec2{ blast.at.GetPositionX(), blast.at.GetPositionY() };

            // As the boss: the nearest within 40 yd who may take it, else a random one.
            std::vector<Player*> const raid = Raid(boss);
            std::vector<McGeddon::JumpCandidate> all;
            for (Player* p : raid)
            {
                McGeddon::JumpCandidate c;
                c.yd = p->GetExactDist2d(&blast.at);
                c.scorched = ScorchedMs(p->GetGUID()) > 0;
                c.carries = Carries(p->GetGUID());
                c.hisTank = p == boss->GetVictim();
                all.push_back(c);
            }
            std::optional<std::size_t> next = McGeddon::PickNearest(all);
            if (!next)
            {
                ++_strays;
                next = McGeddon::PickStray(all, [this](uint32 n) { return _rolls.Below(n); });
            }
            Player* const to = next ? raid[*next] : nullptr;
            bool const caught = to && named && to->GetGUID() == named;
            if (Now().planned && named)
            {
                ++_sent;
                if (!caught)
                {
                    ++_wrong;
                    PostGroupFailure(boss, Mc::TAG_GED_WRONG_JUMP);
                }
            }
            if (bad || (Now().planned && !caught))
            {
                Player const* sent = named ? ObjectAccessor::GetPlayer(*boss, named) : nullptr;
                Log(Acore::StringFormat("blast phase={} line={} hits={} caught={} sent={} away={:.1f} went={} "
                    "from_him={:.1f}", _phase, line.id, blast.hits, caught ? 1 : 0, sent ? sent->GetName() : "-",
                    sent ? sent->GetExactDist2d(&blast.at) : 0.f, to ? to->GetName() : "-",
                    DungeonKit::Distance(_center, *line.before)));
            }
            if (!to || Clock() + Tune::kFuseMs > Now().toMs)
            {
                _lines.erase(it);
                return;
            }
            Give(boss, line, to, !caught);
        }

        // As boss_baron_geddon_rework.cpp Plan.
        void PlanLine(Creature* boss, Line& line, bool moves)
        {
            DropAll(boss, line.marks);
            line.catcher.Clear();
            line.pad.reset();
            line.plannedMs = Clock();
            Player* const carrier = ObjectAccessor::GetPlayer(*boss, line.carrier);
            if (!carrier || line.dueMs <= Clock() + 500)
                return;
            uint32 const fuse = line.dueMs - Clock();
            McGeddon::Floor floor;
            floor.boss = _center;
            floor.lava = _lava;
            for (Line const& other : _lines)
                if (other.id != line.id)
                {
                    floor.carriers.push_back(other.hold);
                    if (other.pad)
                        floor.catches.push_back(*other.pad);
                }
            line.hold = PlaneOf(carrier);
            if (moves)
                if (std::optional<McGeddon::Pad> const pad = McGeddon::CarryPad(_floor, floor, line.hold,
                    Tune::kBotSpeed * float(fuse > 1000 ? fuse - 1000 : 0) / 1000.f))
                    line.hold = pad->at;

            BossMechanics::SpotBounds const bounds = MoltenCoreRework::BoundsOf(_floor);
            std::unordered_map<ObjectGuid, Position> spot;
            spot.emplace(line.carrier, On(boss, line.hold));
            MechanicRef hold = Mechanic::Spot(boss, spot, Ms(fuse), Tune::kHoldRadius);
            hold.NoTelegraph().Within(bounds).Tag(McGeddon::TAG_CARRY_SPOT);
            line.marks.push_back(hold.Handle());

            std::vector<Player*> const raid = Raid(boss);
            std::optional<McGeddon::Pad> const pad = McGeddon::CatchPad(_floor, floor, line.hold, line.before);
            _noPad += !pad;
            if (pad)
            {
                line.pad = pad->at;
                std::vector<McGeddon::CatchCandidate> all;
                for (Player* p : raid)
                {
                    McGeddon::CatchCandidate c;
                    c.duty = p->HasHealSpec() ? McGeddon::Duty::Healer : p->HasTankSpec() ? McGeddon::Duty::OffTank
                        : p->HasMeleeSpec() ? McGeddon::Duty::Melee : McGeddon::Duty::Ranged;
                    c.scorchedMs = ScorchedMs(p->GetGUID());
                    c.busy = Carries(p->GetGUID()) || Catches(p->GetGUID(), line.id);
                    c.hisTank = p == boss->GetVictim();
                    c.yd = DungeonKit::Distance(PlaneOf(p), pad->at);
                    all.push_back(c);
                }
                if (std::optional<std::size_t> const who = McGeddon::PickCatcher(all, fuse))
                {
                    line.catcher = raid[*who]->GetGUID();
                    Eligibility named;
                    named.carriers = { line.catcher };
                    named.playersOnly = true;
                    MechanicRef ref = Mechanic::Soak(boss, Anchor(On(boss, pad->at)), Tune::kCatchRadius, 1, Ms(fuse));
                    ref.Eligible(named).MissedSoak(BossMechanics::MissedSoakMode::Never).MustMeet().NoTelegraph()
                        .Within(bounds).Tag(McGeddon::TAG_CATCH);
                    line.marks.push_back(ref.Handle());
                }
                else
                    ++_noCatcher;
            }

            Eligibility rest;
            rest.playersOnly = true;
            for (Player* p : raid)
                if (p != carrier && p != boss->GetVictim() && p->GetGUID() != line.catcher && !Carries(p->GetGUID())
                    && !Catches(p->GetGUID(), line.id))
                    rest.carriers.insert(p->GetGUID());
            if (rest.carriers.empty())
                return;
            float const wait = line.pad ? DungeonKit::Distance(line.hold, *line.pad) : Tune::kCatchYd;
            float const clear = std::max(_lines.size() > 2 ? Tune::kKeepClearTightYd : Tune::kKeepClearYd,
                wait + Tune::kCatchRadius);
            MechanicRef ref = Mechanic::Circle(boss, Anchor(On(boss, line.hold)), clear, Ms(fuse));
            ref.Eligible(rest).NoTelegraph().Within(bounds).Tag(McGeddon::TAG_KEEP_CLEAR);
            line.marks.push_back(ref.Handle());
        }

        // As boss_baron_geddon_rework.cpp Wave, its thirds turned with the plan.
        void Wave(Creature* boss)
        {
            _sector = McGeddon::NextSector(_sector, _rolls.Below(6));
            McGeddon::Sector const sector{ _center, McGeddon::kSectorBearing[_sector] + _turn };
            _lava = sector;
            Position apex = On(boss, _center);
            apex.SetOrientation(Position::NormalizeOrientation(sector.bearing));
            Mechanic::Zone(boss, BossMechanics::Shapes::Cone(Anchor(apex), Tune::kWaveArcDeg,
                McGeddon::WaveLength(_floor, sector.apex)), Ms(Tune::kWaveWarnMs)).Persistent(Ms(Tune::kWaveFloodMs),
                Ms(Tune::kWaveTickMs)).Damage(kPct).TankDamage(kPct).ZTolerance(Tune::kWaveZYd)
                .Within(MoltenCoreRework::BoundsOf(_floor)).Tag(McGeddon::TAG_LAVA)
                .OnHit([ticks = _lavaTicks](Unit* hit) { *ticks += hit && hit->IsPlayer(); });
            At(Clock() + Tune::kWaveWarnMs + Tune::kWaveFloodMs, [this](Creature* /*b*/) { _lava.reset(); });
            for (Line& line : _lines)
            {
                McGeddon::WaveMove const move = McGeddon::AfterWarning(sector, Clock(), line.dueMs, line.hold,
                    line.pad);
                if (move == McGeddon::WaveMove::None)
                    continue;
                if (line.before && McGeddon::InSector(sector, *line.before, 1.f))
                    line.before.reset();
                PlanLine(boss, line, move == McGeddon::WaveMove::Both);
            }
        }

        DungeonKit::Arena _floor;
        Kit::LivingBombs _bombs;
        std::vector<Line> _lines;
        std::vector<Blast> _blasts;
        std::vector<ObjectGuid> _lost;
        std::unordered_map<ObjectGuid, uint32> _scorched;       // until when
        std::optional<McGeddon::Sector> _lava;
        std::array<Mc::Tally, std::size(Mc::kGedPhases)> _blastsOf{};
        std::shared_ptr<uint32> _lavaTicks = std::make_shared<uint32>(0);
        std::size_t _phase = 0;
        uint32 _sector = McGeddon::kNoSector;
        uint32 _sent = 0;
        uint32 _wrong = 0;
        uint32 _strays = 0;
        uint32 _noPad = 0;
        uint32 _noCatcher = 0;
        uint32 _dropped = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Rows 5 to 7: Ragnaros
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_drill_ragnaros : public BossDrillAI
    {
        explicit npc_mcore_drill_ragnaros(Creature* c)
            : BossDrillAI(c, "ragnaros", s_run++, Mc::kRagRoomYd, Mc::kRagSeconds) { }

        void Plan(Creature* boss) override
        {
            LayTraps(boss, Mc::kRagTraps);
            for (uint32 n = 0; n < Mc::kRagWraths; ++n)
                At(Mc::kRagWrathFirstMs + n * Mc::kRagWrathEveryMs, [this, n](Creature* b) { BandAndWrath(b, n); });
            At(Mc::kRagWrathFirstMs + Mc::kRagWraths * Mc::kRagWrathEveryMs - 1000, [this](Creature* b)
            {
                Drop(b, _trapSet);
                _traps.clear();
            });
            for (std::size_t w = 0; w < std::size(Mc::kRagWaves); ++w)
            {
                At(Mc::kRagWaves[w].atMs, [this, w](Creature* b) { Rise(b, w); });
                At(Mc::kRagWaves[w].atMs + Mc::kRagWaves[w].lastsMs, [this, w](Creature* b) { WaveOver(b, w); });
            }
            At(Mc::kRagMeteorsMs, [this](Creature* b)
            {
                LayTraps(b, McRagnaros::Tune::kTrapKeepPerMeteor * 6);
                _meteorsUp = true;
            });
            for (uint32 at = Mc::kRagAimedFirstMs; at + 3000 < Mc::kRagMeteorsEndMs; at += Mc::kRagWrathEveryMs)
                At(at, [this](Creature* b) { AimedWrath(b); });
            At(Mc::kRagMeteorsEndMs, [this](Creature* b) { MeteorsOver(b); });
        }

        void Update(Creature* boss, uint32 diff) override
        {
            for (Landing const& l : std::exchange(_landings, {}))
                Landed(boss, l);
            UpdateSons(boss, diff);
            if (_meteorsUp)
                UpdateMeteors(boss, diff);
        }

        std::string Finish(Creature* boss) override
        {
            MeteorsOver(boss);
            Judge(boss, _prepared, _unprepared, Mc::TAG_RAG_BLIND, "throws");
            Judge(boss, Sons(Mc::kRagShippedPlan), Sons(Mc::SonPlan::Untold), Mc::TAG_RAG_BLIND, "sons");
            if (!_aimed.events)
            {
                PostGroupFailure(boss, Mc::TAG_RAG_BLIND);
                Log("judge aimed BLIND: no throw was lined up in this run");
            }
            Mc::Tally const& groups = Sons(Mc::SonPlan::Groups);
            Mc::Tally const& old = Sons(Mc::SonPlan::OldOrder);
            Mc::Tally const& untold = Sons(Mc::SonPlan::Untold);
            return Acore::StringFormat("throws_bad={}/{} unprepared_bad={}/{} groups_arrived={}/{} old_arrived={}/{} "
                "untold_arrived={}/{} aimed_missed={}/{} broken_unaimed={} touches={}", _prepared.failed,
                _prepared.events, _unprepared.failed, _unprepared.events, groups.failed, groups.events, old.failed,
                old.events, untold.failed, untold.events, _aimed.failed, _aimed.events, _brokenUnaimed, _touches);
        }

    private:
        static inline uint32 s_run = 0;
        static constexpr uint32 kSonPoint = 1;

        struct Landing
        {
            ObjectGuid carrier;
            Position at;
            uint32 others = 0;          // hit by the carrier's circle
            uint32 wrath = 0;
            bool aimed = false;
        };

        struct Meteor
        {
            ObjectGuid body;
            std::unique_ptr<Kit::FixatedRunner> run = std::make_unique<Kit::FixatedRunner>();
            uint32 restUntil = 0;
            uint32 doomedAt = 0;        // on its way to a trap
            uint32 trap = 0;
            ObjectGuid last;
        };

        struct Son
        {
            ObjectGuid guid;
            float speed = 0.f;
            uint32 aimMs = 0;
        };

        // Traps on the ground the throws land on and before it, 6 yd apart.
        void LayTraps(Creature* boss, uint32 count)
        {
            Drop(boss, _trapSet);
            _traps.clear();
            _trapSet = Mechanic::ZoneSet(boss, BossMechanics::ZoneSets::Spec()).Damage(kPct).TankDamage(kPct)
                .Tag(McRagnaros::TAG_TRAP).Handle();
            for (uint32 tries = 0; _traps.size() < count && tries < count * 20; ++tries)
            {
                Vec2 const at = Spot(_rolls.Between(0.f, DungeonKit::kTwoPi), _rolls.Between(12.f, Mc::kRagRoomYd));
                if (std::any_of(_traps.begin(), _traps.end(), [at](McRagnaros::TrapSpot const& t)
                    { return DungeonKit::Distance(t.at, at) < 6.f; }))
                    continue;
                uint32 const id = Mechanic::ZoneSetAdd(boss, _trapSet, On(boss, at), McRagnaros::Tune::kTrapYd,
                    Ms(McRagnaros::Tune::kTrapWarnMs));
                if (!id)
                    break;
                _traps.push_back({ id, at });
            }
        }

        // ---- row 5 ----

        void BandAndWrath(Creature* boss, uint32 n)
        {
            using namespace McRagnaros;
            bool const near = Mc::RagNearBurns(n);
            bool const told = !Mc::RagUnprepared(n);
            Band const real = kBands[near ? 0 : 1];
            Band const band{ std::max(0.f, real.inner - Mc::kRagBandShiftYd), real.outer - Mc::kRagBandShiftYd };
            _burning = band;
            MechanicRef flames = near
                ? Mechanic::Circle(boss, Anchor(On(boss, _center)), band.outer, Ms(Tune::kFlamesWarnMs))
                : Mechanic::Donut(boss, Anchor(On(boss, _center)), band.inner, band.outer, Ms(Tune::kFlamesWarnMs));
            flames.Damage(kPct).TankDamage(kPct).ZTolerance(Tune::kFloorZYd).Tag(TAG_FLAMES);

            std::vector<Player*> const picks = _rolls.Take(Others(boss, true),
                std::max<std::size_t>(1, Raid(boss).size() / Tune::kWrathPer));
            for (Player* p : picks)
                Mark(boss, p, n, told ? Look::Behind : Look::None, {});
        }

        enum class Look { None, Behind, Aim };

        // As boss_ragnaros_rework.cpp Wrath.
        void Mark(Creature* boss, Player* p, uint32 wrath, Look look, Position const& aim)
        {
            using namespace McRagnaros;
            DungeonKit::ImpactSpec impact;
            impact.pct = kPct;
            impact.tankPct = kPct;
            impact.weakened = false;
            impact.tag = TAG_WRATH;
            MechanicRef ref = DungeonKit::FollowThenLand(boss, p, Tune::kWrathYd, Ms(Tune::kWrathMs), impact,
                [this, carrier = p->GetGUID(), wrath, look](Creature* /*owner*/, Position const& at,
                    ResolveResult const& r)
                {
                    _landings.push_back({ carrier, at, uint32(r.hits.size()), wrath, look == Look::Aim });
                });
            ref.ZTolerance(Tune::kFloorZYd);
            if (look == Look::Aim)
                ref.DropSpot(BossMechanics::DropSpotRule().Prefer(aim, 1.5f).Within(Bounds(boss)));
            else if (look == Look::Behind)
                ref.ClearBehind(BossMechanics::ClearBehind::Throw(Tune::kThrowYd));
        }

        void Landed(Creature* boss, Landing const& l)
        {
            using namespace McRagnaros;
            namespace CB = BossMechanics::ClearBehind;
            Player* const carrier = ObjectAccessor::GetPlayer(*boss, l.carrier);
            if (_meteorsUp)
                ThrowMeteors(boss, l);
            if (!carrier || !carrier->IsAlive())
                return;
            Position const him = On(boss, _center);
            CB::Probe const end = Mechanic::FlightEnd(carrier, him, CB::Throw(Tune::kThrowYd));
            if (!_meteorsUp)
            {
                Vec2 const to{ end.end.x, end.end.y };
                float const out = DungeonKit::Distance(to, _center);
                bool const trap = std::any_of(_traps.begin(), _traps.end(), [to](TrapSpot const& t)
                {
                    return DungeonKit::Distance(t.at, to) <= Tune::kTrapYd;
                });
                bool const burns = out >= _burning.inner && out <= _burning.outer;
                bool const lava = end.ground != CB::Ground::Floor;
                bool const bad = trap || burns || lava;
                bool const told = !Mc::RagUnprepared(l.wrath);
                (told ? _prepared : _unprepared).Count(bad);
                if (told && bad)
                    PostGroupFailure(boss, Mc::TAG_RAG_THROWN_BAD);
                Log(Acore::StringFormat("throw wrath={} told={} who={} from={:.1f} to={:.1f} band={:.0f}-{:.0f} "
                    "trap={} burns={} off_floor={} others_hit={}", l.wrath, told ? 1 : 0, carrier->GetName(),
                    DungeonKit::Distance(PlaneOf(carrier), _center), out, _burning.inner, _burning.outer, trap ? 1 : 0,
                    burns ? 1 : 0, lava ? 1 : 0, l.others));
            }
            carrier->KnockbackFrom(_center.x, _center.y, DungeonKit::PushSpeedXY(Tune::kThrowYd, Tune::kThrowSpeedZ),
                Tune::kThrowSpeedZ);
        }

        // ---- row 6 ----

        void Rise(Creature* boss, std::size_t wave)
        {
            using namespace McRagnaros;
            _plan = Mc::SonPlanOf(Run(), wave);
            _groupSons.clear();
            _waveAt = _lastEnd = Clock();
            _killed = _arrived = 0;
            _hammer = On(boss, _center);
            uint32 const want = SonCount(std::max<uint32>(1, uint32(Raid(boss).size()) / Tune::kSonsPer));
            // Any place on the ring from which the hammer is a short walk: the way is what they are measured on.
            BossMechanics::NavOracle nav(boss->GetVictim() ? boss->GetVictim() : boss);
            std::vector<Vec2> places;
            for (uint32 i = 0; i < 48; ++i)
            {
                Vec2 const at = Spot(DungeonKit::kTwoPi * float(i) / 48.f, Mc::kRagSonRingYd);
                Position const on = On(boss, at);
                std::vector<BossMechanics::Geo::Vec3> path;
                if (!nav.Find({ on.GetPositionX(), on.GetPositionY(), on.GetPositionZ() },
                    { _hammer.GetPositionX(), _hammer.GetPositionY(), _hammer.GetPositionZ() }, path))
                    continue;
                float way = 0.f;
                for (std::size_t k = 1; k < path.size(); ++k)
                    way += std::hypot(path[k].x - path[k - 1].x, path[k].y - path[k - 1].y);
                if (way <= Mc::kRagSonRingYd * 1.1f)
                    places.push_back(at);
            }
            std::size_t const free = places.size();
            for (Vec2 const& at : _rolls.Take(places, want))
                if (Creature* const son = Body(boss, at, &DrillRunnerBody::Make, Mc::kRagWaves[wave].lastsMs + 500))
                {
                    son->SetMaxHealth(Tune::kSonHealth.normal);
                    son->SetHealth(Tune::kSonHealth.normal);
                    _sons.push_back({ son->GetGUID() });
                }
            DescribeSons(boss);
            Log(Acore::StringFormat("sons wave={} plan={} risen={} of {} places={} groups={}{}", wave,
                Mc::SonPlanName(_plan), _sons.size(), want, free, _groupSons.size(),
                free < want ? " TOO FEW PLACES: this wave does not count" : ""));
        }

        Mc::Tally& Sons(Mc::SonPlan plan) { return _sonTally[std::size_t(plan)]; }

        // As boss_ragnaros_rework.cpp RangedBots (the whole raid is bots here) and DescribeGroups.
        void DescribeGroups(Creature* boss, BossMechanics::Descriptor& d,
            std::vector<McRagnaros::SonView> const& sons)
        {
            BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
            std::vector<Player*> ranged = Raid(boss);
            std::erase_if(ranged, [&roles, boss](Player* p)
            {
                return roles.Get(boss, p) != BossMechanics::Role::Damage || BossMechanics::IsMeleeDamageDealer(p);
            });
            std::vector<uint8> groups;
            for (Player const* p : ranged)
                groups.push_back(p->GetSubGroup());
            _groupSons = McRagnaros::SonsByGroup(sons, std::move(groups), _groupSons);
            for (Player const* p : ranged)
                for (McRagnaros::GroupSon const& g : _groupSons)
                    if (g.group == p->GetSubGroup())
                        d.targets.push_back(BossMechanics::TargetEntry::ForUnit(g.son, McRagnaros::Tune::kSonGroupPrio,
                            BossMechanics::Who::Ranged).AoeOk().OnlyFor(p->GetGUID().GetRawValue()));
        }

        // As boss_ragnaros_rework.cpp Describe, once a second; he himself is under the lava.
        void DescribeSons(Creature* boss)
        {
            using namespace McRagnaros;
            using BossMechanics::IgnoreEntry;
            using BossMechanics::TargetEntry;
            using BossMechanics::Who;
            BossMechanics::Descriptor d;
            if (_plan == Mc::SonPlan::Untold)
            {
                for (Son const& s : _sons)
                    d.ignores.push_back(IgnoreEntry::ForUnit(s.guid.GetRawValue()).For(Who::Any));
                Mechanic::Describe(boss, std::move(d));
                return;
            }
            std::vector<SonView> sons;
            for (Son const& s : _sons)
                if (Creature* const son = ObjectAccessor::GetCreature(*boss, s.guid); son && son->IsAlive())
                    sons.push_back({ s.guid.GetRawValue(), son->GetHealthPct(), son->GetExactDist2d(&_hammer) });
            for (bool const ranged : { false, true })
            {
                int8 prio = Tune::kSonPrio;
                for (uint64 const guid : SonOrder(sons, ranged))
                    d.targets.push_back(TargetEntry::ForUnit(guid, prio--, ranged ? Who::Ranged : Who::Melee).AoeOk());
            }
            if (_plan == Mc::SonPlan::Groups)
                DescribeGroups(boss, d, sons);
            if (!sons.empty())
                d.ignores.push_back(IgnoreEntry::ForUnit(boss->GetGUID().GetRawValue()).For(Who::Dps));
            Mechanic::Describe(boss, std::move(d));
        }

        static float SonSpeedNow(Creature const* son)
        {
            return McRagnaros::SonSpeed(son->GetHealthPct(),
                -float(son->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED)));
        }

        // As boss_ragnaros_rework.cpp KeepSonSpeed: every update, for a slow makes the engine set its own speed again.
        static void KeepSonSpeed(Creature* boss, Son& s)
        {
            Creature* const son = s.speed > 0.f ? ObjectAccessor::GetCreature(*boss, s.guid) : nullptr;
            if (!son || !son->IsAlive() || son->HasUnitState(UNIT_STATE_NOT_MOVE | UNIT_STATE_LOST_CONTROL))
                return;
            float const wants = SonSpeedNow(son);
            if (wants <= 0.f || !McRagnaros::SonSpeedOff(son->GetSpeed(MOVE_RUN), wants))
                return;
            s.speed = wants;
            son->SetSpeed(MOVE_RUN, wants / 7.f);
        }

        // As boss_ragnaros_rework.cpp UpdateSons.
        void UpdateSons(Creature* boss, uint32 diff)
        {
            using namespace McRagnaros;
            if (_sons.empty())
                return;
            for (Son& s : _sons)
                KeepSonSpeed(boss, s);
            _sonMs += diff;
            _describeMs += diff;
            if (_sonMs < kTickMs)
                return;
            uint32 const elapsed = std::exchange(_sonMs, 0);
            std::erase_if(_sons, [&](Son& s)
            {
                Creature* const son = ObjectAccessor::GetCreature(*boss, s.guid);
                if (!son || !son->IsAlive())
                {
                    Ended(boss, false, 0.f);
                    return true;
                }
                if (son->HasUnitState(UNIT_STATE_NOT_MOVE | UNIT_STATE_LOST_CONTROL))
                {
                    s.speed = 0.f;
                    return false;
                }
                if (son->GetExactDist2d(&_hammer) <= Tune::kSonReachYd)
                {
                    Ended(boss, true, son->GetHealthPct());
                    son->DespawnOrUnsummon();
                    return true;
                }
                float const speed = SonSpeedNow(son);
                s.aimMs += elapsed;
                if (speed == s.speed && s.aimMs < Tune::kSonAimMs)
                    return false;
                s.aimMs = 0;
                s.speed = speed;
                if (speed <= 0.f)
                {
                    son->StopMoving();
                    return false;
                }
                son->SetSpeed(MOVE_RUN, speed / 7.f);
                son->GetMotionMaster()->MovePoint(kSonPoint, _hammer);
                return false;
            });
            if (_describeMs >= 1000)
            {
                _describeMs = 0;
                DescribeSons(boss);
            }
        }

        void Ended(Creature* boss, bool arrived, float healthPct)
        {
            Sons(_plan).Count(arrived);
            ++(arrived ? _arrived : _killed);
            _lastEnd = Clock();
            if (_plan == Mc::kRagShippedPlan && arrived)
                PostGroupFailure(boss, Mc::TAG_RAG_SON_ARRIVED);
            Log(Acore::StringFormat("son plan={} {} at={:.1f} health={:.0f}", Mc::SonPlanName(_plan),
                arrived ? "arrived" : "killed", (Clock() - _waveAt) / 1000.f, healthPct));
        }

        void WaveOver(Creature* boss, std::size_t wave)
        {
            std::string left;
            for (Son const& s : _sons)
                if (Creature* const son = ObjectAccessor::GetCreature(*boss, s.guid))
                {
                    left += Acore::StringFormat(" {:.0f}%@{:.0f}yd", son->GetHealthPct(),
                        son->GetExactDist2d(&_hammer));
                    son->DespawnOrUnsummon();
                }
            // The comparison of the two ways: how many arrived, and when the last one was gone.
            Log(Acore::StringFormat("sons over wave={} plan={} killed={} arrived={} last={:.1f} left={}{}", wave,
                Mc::SonPlanName(_plan), _killed, _arrived, (_lastEnd - _waveAt) / 1000.f, _sons.size(), left));
            _sons.clear();
            _groupSons.clear();
            Mechanic::Describe(boss, BossMechanics::Descriptor());
        }

        // ---- row 7 ----

        Creature* BodyOf(Creature* boss, Meteor const& m) const
        {
            return m.body ? ObjectAccessor::GetCreature(*boss, m.body) : nullptr;
        }

        // As boss_ragnaros_rework.cpp UpdateMeteors and Send.
        void UpdateMeteors(Creature* boss, uint32 diff)
        {
            using namespace McRagnaros;
            std::size_t const want = std::max<std::size_t>(1, Raid(boss).size() / Tune::kMeteorPer);
            while (_meteors.size() < want)
                _meteors.emplace_back();
            for (Meteor& m : _meteors)
            {
                Creature* body = BodyOf(boss, m);
                if (!body)
                {
                    if (Clock() < m.restUntil)
                        continue;
                    // As PickDry: whoever has no dry floor near is passed over.
                    std::optional<Position> at;
                    for (Player* p : _rolls.Take(Others(boss, true), 1 + Tune::kDrySpare))
                        if (at = Mechanic::DryFloorNear(boss, p->GetPosition()); at)
                            break;
                    body = !at ? nullptr : boss->SummonCreature(NPC_DRILL_BODY, *at, TEMPSUMMON_TIMED_DESPAWN,
                        Mc::kRagMeteorsEndMs - Mc::kRagMeteorsMs + 1000);
                    if (!body)
                    {
                        m.restUntil = Clock() + Tune::kMeteorRestMs;
                        continue;
                    }
                    body->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE);
                    body->AIM_Initialize(DrillRunnerBody::Make(body));
                    m.body = body->GetGUID();
                    m.doomedAt = 0;
                    m.restUntil = Clock() + Tune::kMeteorRestMs;
                }
                if (m.doomedAt)
                {
                    if (Clock() < m.doomedAt)
                        continue;
                    m.run->Stop(boss);
                    body->DespawnOrUnsummon();
                    m.body.Clear();
                    m.doomedAt = 0;
                    m.restUntil = Clock() + Tune::kMeteorFallMs;
                    if (Mechanic::ZoneSetRemove(boss, _trapSet, m.trap))
                        std::erase_if(_traps, [&m](TrapSpot const& t) { return t.id == m.trap; });
                    continue;
                }
                if (m.run->Active())
                    m.run->Update(boss, diff);
                else if (Clock() >= m.restUntil)
                    Send(boss, m, body);
            }
            for (ObjectGuid const guid : std::exchange(_touched, {}))
                for (Meteor& m : _meteors)
                    if (Creature* const body = m.body == guid ? BodyOf(boss, m) : nullptr)
                    {
                        ++_touches;
                        m.last = m.run->Target();
                        m.restUntil = Clock() + Tune::kMeteorRestMs;
                        body->StopMoving();
                        GuidSet near;
                        for (Player* p : Raid(boss))
                            if (p->GetExactDist2d(body) <= Tune::kMeteorYd)
                                near.insert(p->GetGUID());
                        DungeonKit::RegistryHitSpec hit;
                        hit.pct = kPct;
                        hit.tankPct = kPct;
                        hit.weakened = false;
                        hit.tag = TAG_METEOR;
                        DungeonKit::RegistryHit(boss, near, hit);
                        Log(Acore::StringFormat("meteor-touch hit={}", near.size()));
                    }
        }

        void Send(Creature* boss, Meteor& m, Creature* body)
        {
            using namespace McRagnaros;
            std::vector<Player*> pool = Others(boss, true);
            std::erase_if(pool, [this, &m](Player* p)
            {
                return p->GetGUID() == m.last || std::any_of(_meteors.begin(), _meteors.end(), [p](Meteor const& o)
                {
                    return o.run->Active() && o.run->Target() == p->GetGUID();
                });
            });
            pool = _rolls.Take(std::move(pool), 1);
            if (pool.empty())
                return;
            Kit::RunnerSpec spec;
            spec.chase.speed = Tune::kMeteorSpeed;
            spec.chase.honorSlows = false;
            spec.chase.reach = Tune::kMeteorReachYd;
            spec.chase.pauseOnControl = 0ms;
            spec.chase.endOnArrive = true;
            spec.chase.fixate = false;
            spec.fleeYd = Tune::kMeteorFleeYd;
            spec.tag = TAG_METEOR;
            spec.onArrive = [this](Creature* chaser, Unit* /*target*/)
            {
                if (chaser)
                    _touched.push_back(chaser->GetGUID());
            };
            m.run->Start(boss, body, pool.front(), std::move(spec));
        }

        // As boss_ragnaros_rework.cpp LineUp and Wrath.
        void AimedWrath(Creature* boss)
        {
            using namespace McRagnaros;
            std::vector<Player*> const picks = _rolls.Take(Others(boss, true),
                std::max<std::size_t>(1, Raid(boss).size() / Tune::kWrathPer));
            std::optional<std::pair<Player*, Position>> best;
            float bestYd = 0.f;
            ObjectGuid at;
            for (Meteor const& m : _meteors)
            {
                Creature* const body = BodyOf(boss, m);
                if (!body || m.doomedAt)
                    continue;
                Vec2 where = PlaneOf(body);
                if (Player* const prey = m.run->Active() ? ObjectAccessor::GetPlayer(*boss, m.run->Target()) : nullptr)
                    where = DungeonKit::Advance(where, DungeonKit::BearingTo(where, PlaneOf(prey)),
                        std::min(DungeonKit::Distance(where, PlaneOf(prey)),
                            Tune::kMeteorSpeed * float(Tune::kWrathMs) / 1000.f));
                for (Player* p : picks)
                {
                    std::optional<Vec2> const spot = LineUpSpot(_center, where, PlaneOf(p), _traps);
                    if (!spot)
                        break;
                    float const yd = DungeonKit::Distance(*spot, PlaneOf(p));
                    if (yd > float(Tune::kWrathMs) / 1000.f * 7.f || (best && yd >= bestYd))
                        continue;
                    best.emplace(p, On(boss, *spot));
                    bestYd = yd;
                    at = m.body;
                }
            }
            _aimedAt = at;
            for (Player* p : picks)
                Mark(boss, p, ~0u, best && best->first == p ? Look::Aim : Look::Behind,
                    best ? best->second : Position());
            Log(Acore::StringFormat("aim marked={} lined_up={} away={:.1f} traps={}", picks.size(),
                best ? best->first->GetName() : "-", bestYd, _traps.size()));
        }

        // As boss_ragnaros_rework.cpp ThrowBodies.
        void ThrowMeteors(Creature* boss, Landing const& l)
        {
            using namespace McRagnaros;
            bool good = false;
            bool covered = false;
            for (Meteor& m : _meteors)
            {
                Creature* const body = BodyOf(boss, m);
                if (!body || m.doomedAt || body->GetExactDist2d(&l.at) > Tune::kWrathYd)
                    continue;
                Vec2 const from = PlaneOf(body);
                std::optional<TrapSpot> const trap = FirstTrapOnFlight(from, _center, Tune::kThrowYd, _traps,
                    Tune::kTrapYd);
                body->KnockbackFrom(_center.x, _center.y, DungeonKit::PushSpeedXY(Tune::kThrowYd, Tune::kThrowSpeedZ),
                    Tune::kThrowSpeedZ);
                if (trap)
                {
                    m.trap = trap->id;
                    m.doomedAt = Clock() + uint32(float(DungeonKit::PushFlightMs(Tune::kThrowSpeedZ))
                        * std::min(1.f, DungeonKit::Distance(from, trap->at) / Tune::kThrowYd));
                }
                bool const mine = l.aimed && m.body == _aimedAt;
                covered = covered || mine;
                good = good || (mine && trap);
                _brokenUnaimed += trap && !mine;
            }
            if (!l.aimed)
                return;
            _aimed.Count(!good);
            if (!good)
                PostGroupFailure(boss, Mc::TAG_RAG_AIM_MISSED);
            Log(Acore::StringFormat("aim landed covered={} broken={}", covered ? 1 : 0, good ? 1 : 0));
        }

        void MeteorsOver(Creature* boss)
        {
            _meteorsUp = false;
            _touched.clear();
            for (Meteor& m : _meteors)
            {
                m.run->Stop(boss);
                if (Creature* const body = BodyOf(boss, m))
                    body->DespawnOrUnsummon();
            }
            _meteors.clear();
            Drop(boss, _trapSet);
            _traps.clear();
        }

        std::vector<McRagnaros::TrapSpot> _traps;
        std::vector<Landing> _landings;
        std::vector<Son> _sons;
        std::vector<Meteor> _meteors;
        std::vector<ObjectGuid> _touched;
        MechanicHandle _trapSet;
        McRagnaros::Band _burning{ 0.f, 0.f };
        Position _hammer;
        ObjectGuid _aimedAt;
        Mc::Tally _prepared;
        Mc::Tally _unprepared;
        std::array<Mc::Tally, 3> _sonTally;         // by SonPlan
        Mc::Tally _aimed;
        std::vector<McRagnaros::GroupSon> _groupSons;
        Mc::SonPlan _plan = Mc::SonPlan::Untold;
        uint32 _waveAt = 0;
        uint32 _lastEnd = 0;
        uint32 _killed = 0;
        uint32 _arrived = 0;
        uint32 _sonMs = 0;
        uint32 _describeMs = 0;
        uint32 _brokenUnaimed = 0;
        uint32 _touches = 0;
        bool _meteorsUp = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 8: Golemagg
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_drill_golemagg : public BossDrillAI
    {
        using Tune = McGolemagg::Tune;

        explicit npc_mcore_drill_golemagg(Creature* c)
            : BossDrillAI(c, "golemagg", s_run++, Mc::kGolRoomYd, Mc::kGolSeconds) { }

        void Plan(Creature* boss) override
        {
            Player* const tank = OffTank(boss);
            // Beside their spot, on the side the plan turns to: their tank has to find it.
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                if (Creature* const dog = Body(boss, Spot(i ? 0.6f : 0.f, 12.f), &DrillHeldBody::Make,
                    Mc::kGolSeconds * 1000, false))
                {
                    _dogs[i] = dog->GetGUID();
                    if (tank)
                        dog->GetThreatMgr().AddThreat(tank, 100000.f, nullptr, true, true);
                    dog->AI()->AttackStart(tank ? tank : boss->GetVictim());
                    StartChain(boss, i, dog);
                }
            if (!tank)
                Log("no off tank: this run does not count");
            Describe(boss);
            Hold(boss);
            for (uint32 at = Tune::kHoldRenewMs; at < Mc::kGolSeconds * 1000; at += Tune::kHoldRenewMs)
                At(at, [this](Creature* b) { Hold(b); });
            for (uint32 n = 0; n < Mc::kGolHunts; ++n)
            {
                uint32 const at = Mc::kGolFirstMs + n * Mc::kGolEveryMs;
                At(at, [this, n](Creature* b) { Hunt(b, n); });
                At(at + Tune::kSicMs + 500, [this, n](Creature* b) { HuntOver(b, n); });
                // As StartQuake: 2 s of warning round him, between two hunts.
                At(at + Tune::kSicMs + 4000, [](Creature* b)
                {
                    Mechanic::Circle(b, Anchor(b), Tune::kQuakeRadius, Ms(Tune::kQuakeWarnMs)).Damage(kPct)
                        .Tag(McGolemagg::TAG_QUAKE).TankExempt();
                });
            }
        }

        void Update(Creature* boss, uint32 diff) override
        {
            _sic.Update(boss, diff);
            if (_hunting && _sic.Active() && Clock() >= _huntAt + Tune::kSicGraceMs && !_bitten)
            {
                Creature* const dog = ObjectAccessor::GetCreature(*boss, _sic.Body());
                Player* const prey = ObjectAccessor::GetPlayer(*boss, _sic.Target());
                if (dog && prey && dog->GetExactDist2d(prey) <= Tune::kSicReachYd)
                {
                    _bitten = true;
                    _bittenAt = Clock() - _huntAt;
                }
            }
            for (std::size_t i = 0; i < _dogs.size(); ++i)
                UpdateChain(boss, i, diff);
        }

        std::string Finish(Creature* boss) override
        {
            _sic.Stop(boss);
            for (Chain& chain : _chains)
            {
                chain.line.Stop(boss);
                chain.look.Drop(boss);
            }
            DropAll(boss, _holds);
            for (ObjectGuid const guid : _dogs)
                if (Creature* const dog = ObjectAccessor::GetCreature(*boss, guid))
                    dog->DespawnOrUnsummon();
            Judge(boss, _bites, _still, Mc::TAG_GOL_BLIND, "bites");
            return Acore::StringFormat("warned_crossed={}/{} unwarned_crossed={}/{} players_warned={} "
                "players_unwarned={} first_poll_warned={} first_poll_unwarned={} bites={}/{} still={}/{} adrift={} "
                "lit={}", _crossed[0].failed, _crossed[0].events, _crossed[1].failed, _crossed[1].events, _players[0],
                _players[1], _atOnce[0], _atOnce[1], _bites.failed, _bites.events, _still.failed, _still.events,
                _adrift, _lit);
        }

    private:
        static inline uint32 s_run = 0;

        struct Chain
        {
            DungeonKit::LiveChain line;
            Kit::ChainLook look;
            bool taut = false;
            bool burns = false;
            uint32 litAt = 0;
        };

        // As boss_golemagg_rework.cpp Describe while he is Molten.
        void Describe(Creature* boss)
        {
            using BossMechanics::IgnoreEntry;
            using BossMechanics::TargetEntry;
            using BossMechanics::Who;
            BossMechanics::Descriptor d;
            d.targets.emplace_back(NPC_DRILL_BODY, int8(2), Who::AssistTank);
            if (_sic.Active())
                d.ignores.push_back(IgnoreEntry::ForUnit(_sic.Body().GetRawValue()).For(Who::AssistTank));
            for (ObjectGuid const guid : _dogs)
                d.ignores.push_back(IgnoreEntry::ForUnit(guid.GetRawValue()).For(Who::Dps));
            Mechanic::Describe(boss, std::move(d));
        }

        // As boss_golemagg_rework.cpp HoldSpot and RenewHold, the spot turned with the plan.
        Vec2 HoldAt() const
        {
            Vec2 const spot = McGolemagg::HoldSpot({ 0.f, 0.f });
            return Spot(DungeonKit::BearingTo({ 0.f, 0.f }, spot), DungeonKit::Distance({ 0.f, 0.f }, spot));
        }

        void Hold(Creature* boss)
        {
            DropAll(boss, _holds);
            Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            for (ObjectGuid const guid : _dogs)
                if (Creature* const dog = ObjectAccessor::GetCreature(*boss, guid))
                    _holds.push_back(Mechanic::Circle(boss, Anchor(On(boss, HoldAt())), Tune::kHoldRadius,
                        Ms(Tune::kHoldMs)).Park(dog).NoTelegraph().Eligible(tanks).Within(Bounds(boss))
                        .Tag(McGolemagg::TAG_DOG_HOLD).Handle());
        }

        void Hunt(Creature* boss, uint32 n)
        {
            Mc::GolHunt const kind = Mc::HuntOf(n);
            Creature* const dog = ObjectAccessor::GetCreature(*boss, _dogs[n / 2 % 2]);
            std::vector<Player*> const prey = _rolls.Take(Others(boss, true), 1);
            if (!dog || prey.empty())
            {
                Log(Acore::StringFormat("hunt={} no dog or no prey: it does not count", n));
                return;
            }
            Vec2 const spot = HoldAt();
            float off = 0.f;
            for (ObjectGuid const guid : _dogs)
                if (Creature* const c = ObjectAccessor::GetCreature(*boss, guid))
                    off = std::max(off, DungeonKit::Distance(PlaneOf(c), spot));
            if (off > Mc::kGolAdriftYd)
            {
                ++_adrift;
                PostGroupFailure(boss, Mc::TAG_GOL_ADRIFT);
            }
            if (_unwarned != (kind == Mc::GolHunt::Unwarned))
            {
                _unwarned = !_unwarned;
                for (Chain& chain : _chains)
                {
                    chain.line.SetLit(boss, false);     // a chain still taut is lit again this hunt's way
                    chain.taut = false;
                    chain.burns = false;
                }
            }
            _hit.clear();
            _bitten = false;
            _hunting = true;
            _huntAt = Clock();
            _litThis = 0;
            _firstPoll = 0;
            Kit::RunnerSpec spec;
            spec.chase.speed = Tune::kSicSpeed;
            spec.chase.reach = Tune::kSicReachYd;
            spec.chase.life = Ms(Tune::kSicMs);
            spec.chase.endOnArrive = false;
            spec.fleeYd = kind == Mc::GolHunt::Still ? 0.f : Tune::kSicFleeYd;
            spec.tag = McGolemagg::TAG_SIC;
            if (!_sic.Start(boss, dog, prey.front(), std::move(spec)))
            {
                _hunting = false;
                Log(Acore::StringFormat("hunt={} refused: it does not count", n));
                return;
            }
            Log(Acore::StringFormat("hunt={} kind={} prey={} gap={:.1f} dogs_off={:.1f}", n, kind == Mc::GolHunt::Warned
                ? "warned" : kind == Mc::GolHunt::Unwarned ? "unwarned" : "still", prey.front()->GetName(),
                dog->GetExactDist2d(prey.front()), off));
            Describe(boss);
        }

        void HuntOver(Creature* boss, uint32 n)
        {
            if (!std::exchange(_hunting, false))
                return;
            _sic.Stop(boss);
            Mc::GolHunt const kind = Mc::HuntOf(n);
            (kind == Mc::GolHunt::Still ? _still : _bites).Count(_bitten);
            if (_bitten && kind != Mc::GolHunt::Still)
                PostGroupFailure(boss, Mc::TAG_GOL_BITTEN);
            // A hunt whose chain never burned says nothing about it.
            if (_litThis && kind != Mc::GolHunt::Still)
            {
                std::size_t const as = kind == Mc::GolHunt::Unwarned ? 1 : 0;
                _crossed[as].Count(!_hit.empty());
                _players[as] += uint32(_hit.size());
                _atOnce[as] += _firstPoll;
                if (!as && !_hit.empty())
                    PostGroupFailure(boss, Mc::TAG_GOL_CROSSED);
            }
            Log(Acore::StringFormat("hunt={} over bitten={} at={:.1f} lit={} crossed={} first_poll={}", n,
                _bitten ? 1 : 0, _bitten ? _bittenAt / 1000.f : 0.f, _litThis, _hit.size(), _firstPoll));
            Describe(boss);
        }

        // As boss_golemagg_rework.cpp StartChain: one chain a dog for the whole fight, cold until it is pulled taut.
        void StartChain(Creature* boss, std::size_t i, Creature* dog)
        {
            DungeonKit::ChainSpec spec;
            spec.width = Tune::kChainWidth;
            spec.pct = kPct;
            spec.tankPct = kPct;
            spec.weakened = false;
            spec.tag = McGolemagg::TAG_CHAIN;
            spec.cold = true;
            spec.onCross = [this, i](Unit* hit)
            {
                if (!hit || !hit->IsPlayer() || !_hunting)
                    return;
                _hit.insert(hit->GetGUID());
                // The first poll after it burns: whoever it found where it came to lie.
                _firstPoll += Clock() <= _chains[i].litAt + 2 * DungeonKit::LiveChain::kPollMs;
            };
            Chain& chain = _chains[i];
            if (chain.line.Start(boss, dog, boss, std::move(spec)) && !chain.look.Show(boss, dog, boss, false))
                Log("no look on the chain: the world has no kit stalker, the bots do not need it");
        }

        // As boss_golemagg_rework.cpp UpdateChain, with his 2 s of warning or, for the comparison, with none.
        void UpdateChain(Creature* boss, std::size_t i, uint32 diff)
        {
            Chain& chain = _chains[i];
            Creature* const dog = ObjectAccessor::GetCreature(*boss, _dogs[i]);
            if (!dog)
                return;
            bool const taut = McGolemagg::ChainTaut(chain.taut, boss->GetExactDist2d(dog));
            uint32 const warn = _unwarned ? 0 : Tune::kChainWarnMs;
            if (taut && !chain.taut)
                chain.litAt = Clock() + warn;
            chain.taut = taut;
            chain.line.SetLit(boss, taut, Ms(warn));        // only a change counts
            chain.line.Update(boss, diff);
            chain.look.Burn(boss, chain.line.Lit() || chain.line.Warning());    // fire from the warning on
            // Counted as it burns: a warning that was called off is no chain.
            if (chain.line.Lit() && !chain.burns)
            {
                ++_lit;
                ++_litThis;
            }
            chain.burns = chain.line.Lit();
        }

        std::array<ObjectGuid, 2> _dogs;
        std::array<Chain, 2> _chains;
        Kit::FixatedRunner _sic;
        std::vector<MechanicHandle> _holds;
        GuidSet _hit;
        std::array<Mc::Tally, 2> _crossed{};        // warned, unwarned
        std::array<uint32, 2> _players{};
        std::array<uint32, 2> _atOnce{};
        Mc::Tally _bites;
        Mc::Tally _still;
        uint32 _huntAt = 0;
        uint32 _bittenAt = 0;
        uint32 _litThis = 0;
        uint32 _firstPoll = 0;
        uint32 _adrift = 0;
        uint32 _lit = 0;
        bool _hunting = false;
        bool _bitten = false;
        bool _unwarned = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 9: Majordomo
    // ----------------------------------------------------------------------------------------------------------------

    struct npc_mcore_drill_majordomo : public BossDrillAI
    {
        using Tune = McMajordomo::Tune;

        explicit npc_mcore_drill_majordomo(Creature* c)
            : BossDrillAI(c, "majordomo", s_run++, Mc::kMajRoomYd, Mc::kMajSeconds) { }

        void Plan(Creature* boss) override
        {
            using namespace McMajordomo;
            Player* const offTank = OffTank(boss);
            if (!offTank)
                Log("no off tank: this run does not count");
            _white = _rolls.Below(2) ? WING_NORTH : WING_SOUTH;
            for (std::size_t i = 0; i < kGuards; ++i)
            {
                Creature* const guard = Body(boss, Here(kSpots[i]), &DrillHeldBody::Make,
                    Mc::kMajSeconds * 1000, false);
                if (!guard)
                    continue;
                _guards[i] = guard->GetGUID();
                Unit* const tank = WingAt(i) == WING_SOUTH && offTank ? offTank : boss->GetVictim();
                if (KindAt(i) != KIND_ELITE)
                    guard->SetCombatMovement(false);
                if (tank)
                {
                    guard->GetThreatMgr().AddThreat(tank, 100000.f, nullptr, true, true);
                    guard->AI()->AttackStart(tank);
                }
                if (DrillHeldBody* const ai = DrillHeldBody::Of(guard))
                    ai->hurt = [ledger = _ledger, i](Unit* who, uint32 damage, DamageEffectType type,
                        SpellSchoolMask school) { ledger->Note(i, who, damage, type, school); };
            }
            _coals = Mechanic::ZoneSet(boss, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kCoalTickMs))).Damage(kPct)
                .TankDamage(kPct).Tag(TAG_COALS).Handle();
            Mechanic::ZoneSetAdd(boss, _coals, On(boss, Here(kCoals)), Tune::kCoalsYd, Ms(0));
            Parks(boss);
            for (uint32 at = Tune::kParkRenewMs; at < Mc::kMajSeconds * 1000; at += Tune::kParkRenewMs)
                At(at, [this](Creature* b) { Parks(b); });
            for (uint32 n = 0; n < Mc::kMajTrades; ++n)
            {
                uint32 const at = Mc::kMajFirstTradeMs + n * Tune::kTradeEveryMs;
                At(at, [this, n](Creature* b) { Trade(b, n); });
                At(at + Mc::kMajGraceMs, [this](Creature* /*b*/) { _ledger->open = true; });
                At(at + Mc::kMajThrowMs, [this, n](Creature* b) { OntoTheCoals(b, n); });
                At(at + Tune::kTradeEveryMs - 250, [this, n](Creature* b) { TradeOver(b, n); });
            }
        }

        void Update(Creature* boss, uint32 /*diff*/) override
        {
            for (Carrier& c : _carriers)
            {
                Player* const p = ObjectAccessor::GetPlayer(*boss, c.who);
                if (!p || !p->IsAlive())
                {
                    c.over = true;
                    Drop(boss, c.run);
                    continue;
                }
                if (!c.dueMs)
                {
                    // Until the client answers the throw, the server has them where they stood before.
                    McMajordomo::CoalStep const step = McMajordomo::CoalPickup(c.seen,
                        DungeonKit::Distance(PlaneOf(p), Here(McMajordomo::kCoals)) <= Tune::kCoalsYd,
                        Clock() - c.thrownMs);
                    if (step == McMajordomo::CoalStep::Wait)
                        continue;
                    if (step == McMajordomo::CoalStep::Lost)
                    {
                        c.over = true;
                        ++_neverLanded;
                        Drop(boss, c.run);
                        Log(Acore::StringFormat("coal told={} who={} never-landed", c.told ? 1 : 0, p->GetName()));
                        continue;
                    }
                    c.dueMs = Clock() + Tune::kCarryMs;
                }
                bool const there = GuardWithin(boss, p) < McMajordomo::kGuards;
                bool const late = Clock() >= c.dueMs;
                if (!there && !late)
                    continue;
                c.over = true;
                Drop(boss, c.run);
                (c.told ? _carried : _untoldCarried).Count(!there);
                if (c.told && !there)
                    PostGroupFailure(boss, Mc::TAG_MAJ_CARRIED_LATE);
                Log(Acore::StringFormat("coal told={} who={} {} after={:.1f} on_coals={:.1f}", c.told ? 1 : 0,
                    p->GetName(), there ? "delivered" : "burned-out",
                    (Clock() + Tune::kCarryMs - c.dueMs) / 1000.f,
                    (c.dueMs - Tune::kCarryMs - c.thrownMs) / 1000.f));
            }
            std::erase_if(_carriers, [](Carrier const& c) { return c.over; });
        }

        std::string Finish(Creature* boss) override
        {
            _ledger->open = false;
            for (Carrier& c : _carriers)
                Drop(boss, c.run);
            _carriers.clear();
            for (MechanicHandle& park : _parks)
                Drop(boss, park);
            Drop(boss, _coals);
            for (ObjectGuid const guid : _guards)
                if (Creature* const guard = ObjectAccessor::GetCreature(*boss, guid))
                    guard->DespawnOrUnsummon();
            Judge(boss, _trades, _untoldTrades, Mc::TAG_MAJ_BLIND, "wrong-shield");
            return Acore::StringFormat("trades_wrong={}/{} untold_wrong={}/{} coals_late={}/{} untold_late={}/{} "
                "never_landed={} adrift={}", _trades.failed, _trades.events, _untoldTrades.failed, _untoldTrades.events,
                _carried.failed, _carried.events, _untoldCarried.failed, _untoldCarried.events, _neverLanded,
                _adrift);
        }

    private:
        static inline uint32 s_run = 0;
        static_assert(Mc::kMajCoalMostMs == Tune::kCoalArriveMs + Tune::kCarryMs);

        // What the raid dealt to the guards since the last trade's grace: it outlives this driver with the bodies.
        struct Ledger
        {
            std::array<uint8, McMajordomo::kGuards> wears{};
            uint64 all = 0;
            uint64 wrong = 0;           // by a weapon user into white, by a caster into purple
            uint64 returned = 0;        // as the fight returns it: by the hit's school, a DoT's ticks with it
            std::map<std::string, uint64> by;
            bool open = false;

            void Note(std::size_t i, Unit* who, uint32 damage, DamageEffectType type, SpellSchoolMask school)
            {
                Player* const p = who->ToPlayer();
                if (!open || !p || !damage)
                    return;
                bool const physical = school & SPELL_SCHOOL_MASK_NORMAL;
                returned += uint64(damage) * McMajordomo::ReturnPct(wears[i], physical, false) / 100;
                // A DoT put on before the trade is no choice of its target.
                if (type == DOT || p->HasTankSpec() || p->HasHealSpec())
                    return;
                all += damage;
                bool const weapon = p->HasMeleeSpec() || p->getClass() == CLASS_HUNTER;
                if (!(wears[i] & (weapon ? McMajordomo::WEARS_WHITE : McMajordomo::WEARS_PURPLE)))
                    return;
                wrong += damage;
                by[p->GetName()] += damage;
            }

            void Reset()
            {
                all = wrong = returned = 0;
                by.clear();
                open = false;
            }
        };

        struct Carrier
        {
            ObjectGuid who;
            MechanicHandle run;
            uint32 thrownMs = 0;
            uint32 dueMs = 0;           // 0: no coal yet
            bool seen = false;          // on the coals, since the throw
            bool told = true;
            bool over = false;
        };

        // A place of his room: the middle between the two parks is this room's middle.
        Vec2 Here(McMajordomo::Spot s) const
        {
            using McMajordomo::kParks;
            Vec2 const middle{ (kParks[0].x + kParks[1].x) / 2.f, (kParks[0].y + kParks[1].y) / 2.f };
            Vec2 const at{ s.x, s.y };
            return Spot(DungeonKit::BearingTo(middle, at), DungeonKit::Distance(middle, at));
        }

        std::size_t GuardWithin(Creature* boss, Player* p) const
        {
            for (std::size_t i = 0; i < _guards.size(); ++i)
                if (Creature const* guard = ObjectAccessor::GetCreature(*boss, _guards[i]))
                    if (guard->GetExactDist2d(p) <= Tune::kDeliverYd)
                        return i;
            return McMajordomo::kGuards;
        }

        // As boss_majordomo_rework.cpp RenewParks.
        void Parks(Creature* boss)
        {
            using namespace McMajordomo;
            Eligibility tanks;
            tanks.roles = BossMechanics::Role::Tank;
            for (uint8 w = 0; w < WING_COUNT; ++w)
            {
                Drop(boss, _parks[w]);
                if (Creature const* elite = ObjectAccessor::GetCreature(*boss, _guards[IndexOf(Wing(w), KIND_ELITE)]))
                    _parks[w] = Mechanic::Circle(boss, Anchor(On(boss, Here(kParks[w]))), Tune::kParkYd,
                        Ms(Tune::kParkRenewMs)).Park(elite).ParkClear().NoTelegraph().Eligible(tanks)
                        .Within(Bounds(boss)).Tag(w == WING_NORTH ? TAG_PARK_NORTH : TAG_PARK_SOUTH).Handle();
            }
        }

        void Trade(Creature* boss, uint32 n)
        {
            using namespace McMajordomo;
            _white = _white == WING_NORTH ? WING_SOUTH : WING_NORTH;
            std::array<GuardView, kGuards> view{};
            for (std::size_t i = 0; i < kGuards; ++i)
                if (Creature const* guard = ObjectAccessor::GetCreature(*boss, _guards[i]))
                    view[i] = { true, false, false, { guard->GetPositionX(), guard->GetPositionY() } };
            _ledger->Reset();
            _ledger->wears = ShieldsOf(view, _white);
            for (std::size_t i = 0; i < kGuards; ++i)
                if (Creature* const guard = ObjectAccessor::GetCreature(*boss, _guards[i]))
                {
                    guard->SetFullHealth();
                    for (auto const& [spell, wears] : { std::pair{ SPELL_BAITED, WEARS_WHITE },
                        std::pair{ SPELL_MARKED, WEARS_PURPLE } })
                    {
                        guard->RemoveAurasDueToSpell(spell);
                        if (_ledger->wears[i] & wears)
                            guard->AddAura(spell, guard);
                    }
                }
            Describe(boss, Mc::MajUntold(n));
        }

        // As boss_majordomo_rework.cpp Describe. Untold: the kill order alone.
        void Describe(Creature* boss, bool untold)
        {
            using namespace McMajordomo;
            using BossMechanics::Condition;
            using BossMechanics::IgnoreEntry;
            using BossMechanics::TargetEntry;
            using BossMechanics::Who;
            BossMechanics::Descriptor d;
            for (std::size_t i = 0; i < kGuards; ++i)
            {
                uint64 const guid = _guards[i].GetRawValue();
                int8 const rank = kKinds[KindAt(i)].killRank;
                d.targets.push_back(TargetEntry::ForUnit(guid, KindAt(i) == KIND_ELITE ? int8(4) : int8(2),
                    WingAt(i) == WING_NORTH ? Who::MainTank : Who::AssistTank));
                if (untold)
                {
                    d.targets.push_back(TargetEntry::ForUnit(guid, rank, Who::Dps));
                    continue;
                }
                d.targets.push_back(TargetEntry::ForUnit(guid, rank, Who::Weapon, Condition::LacksAura(SPELL_BAITED)));
                d.targets.push_back(TargetEntry::ForUnit(guid, rank, Who::Spell, Condition::LacksAura(SPELL_MARKED)));
                d.ignores.push_back(IgnoreEntry::ForUnit(guid, Condition::HasAura(SPELL_BAITED)).For(Who::Weapon)
                    .KicksOk());
                d.ignores.push_back(IgnoreEntry::ForUnit(guid, Condition::HasAura(SPELL_MARKED)).For(Who::Spell)
                    .KicksOk());
            }
            // He himself fights nobody in the real one.
            d.ignores.push_back(IgnoreEntry::ForUnit(boss->GetGUID().GetRawValue()).For(Who::Any));
            Mechanic::Describe(boss, std::move(d));
        }

        void TradeOver(Creature* boss, uint32 n)
        {
            using namespace McMajordomo;
            bool const untold = Mc::MajUntold(n);
            _ledger->open = false;
            bool const wrong = Mc::TooMuchWrong(_ledger->wrong, _ledger->all);
            if (_ledger->all)
                (untold ? _untoldTrades : _trades).Count(wrong);
            if (!untold && (wrong || !_ledger->all))
                PostGroupFailure(boss, Mc::TAG_MAJ_RETURNED);
            float off[WING_COUNT] = {};
            for (uint8 w = 0; w < WING_COUNT; ++w)
                if (Creature const* elite = ObjectAccessor::GetCreature(*boss, _guards[IndexOf(Wing(w), KIND_ELITE)]))
                    off[w] = DungeonKit::Distance(PlaneOf(elite), Here(kParks[w]));
            bool const adrift = off[0] > Mc::kMajAdriftYd || off[1] > Mc::kMajAdriftYd;
            if (adrift)
            {
                ++_adrift;
                PostGroupFailure(boss, Mc::TAG_MAJ_ADRIFT);
            }
            std::string who;
            for (auto const& [name, damage] : _ledger->by)
                if (damage * 100 >= _ledger->all)
                    who += Acore::StringFormat(" {}:{:.1f}%", name,
                        float(double(damage) * 100. / double(_ledger->all)));
            float const all = float(std::max<uint64>(_ledger->all, 1));
            Log(Acore::StringFormat("trade={} told={} damage={} wrong={:.1f}% returned={:.1f}% parks_off={:.1f}/{:.1f}"
                "{}{}", n, untold ? 0 : 1, _ledger->all, float(_ledger->wrong) * 100.f / all,
                float(_ledger->returned) * 100.f / all, off[0], off[1], who.empty() ? "" : " who:", who));
        }

        void OntoTheCoals(Creature* boss, uint32 n)
        {
            using namespace McMajordomo;
            std::vector<Player*> const thrown = _rolls.Take(Others(boss, true),
                std::max<std::size_t>(1, Raid(boss).size() / Tune::kThrowPer));
            std::vector<std::size_t> taken;
            for (std::size_t i = 0; i < thrown.size(); ++i)
            {
                Position const at = On(boss, Here(LandingSpot(uint32(i), uint32(thrown.size()))));
                thrown[i]->NearTeleportTo(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(),
                    thrown[i]->GetOrientation());
                Carrier c;
                c.who = thrown[i]->GetGUID();
                c.thrownMs = Clock();
                c.told = !Mc::MajUntold(n);
                std::vector<CoalTarget> guards;
                for (std::size_t g = 0; g < kGuards; ++g)
                    if (_guards[g])
                        guards.push_back({ g, kKinds[KindAt(g)].killRank, false, false,
                            std::find(taken.begin(), taken.end(), g) != taken.end() });
                std::optional<std::size_t> const call = c.told ? CallGuard(guards) : std::nullopt;
                Creature const* guard = call ? ObjectAccessor::GetCreature(*boss, _guards[*call]) : nullptr;
                if (guard)
                {
                    taken.push_back(*call);
                    // As SendBots: beside it, on the coals' side.
                    Vec2 const spot = DungeonKit::Advance(PlaneOf(guard),
                        DungeonKit::BearingTo(PlaneOf(guard), Here(kCoals)), Tune::kCarrySpotYd);
                    std::unordered_map<ObjectGuid, Position> spots{ { c.who, On(boss, spot) } };
                    c.run = Mechanic::Spot(boss, spots, Ms(Tune::kCarryMs), 2.f).NoTelegraph().Tag(TAG_CARRY).Handle();
                }
                _carriers.push_back(c);
            }
        }

        std::array<ObjectGuid, McMajordomo::kGuards> _guards;
        std::array<MechanicHandle, McMajordomo::WING_COUNT> _parks;
        MechanicHandle _coals;
        std::shared_ptr<Ledger> _ledger = std::make_shared<Ledger>();
        std::vector<Carrier> _carriers;
        Mc::Tally _trades;
        Mc::Tally _untoldTrades;
        Mc::Tally _carried;
        Mc::Tally _untoldCarried;
        uint32 _neverLanded = 0;
        uint32 _adrift = 0;
        McMajordomo::Wing _white = McMajordomo::WING_NORTH;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Row 10: Gehennas
    // ----------------------------------------------------------------------------------------------------------------

    // The drill's fires stand where his own clock puts them. Whoever moves a clock in GehennasLogic.h is told here.
    constexpr bool NoRainBurnsAsADroughtBegins()
    {
        using namespace McGehennas;
        for (uint32 at = Tune::kRainEveryMs; at < 10 * Tune::kLoopMs; at += Tune::kRainEveryMs)
        {
            if (PhaseAt(at, true) == Phase::Drought)
                continue;       // no Rain then: the Firestorm
            uint32 const land = at + Tune::kRainWarnMs;
            for (uint32 tick = 0; tick < RainTicks(); ++tick)
                if (PhaseAt(land + tick * Tune::kRainTickMs, true) == Phase::Drought)
                    return false;
        }
        return true;
    }

    static_assert(NoRainBurnsAsADroughtBegins(), "a Drought shuts a burning Rain now: row 10 has no such fire");
    static_assert(McGehennas::PhaseAt(Mc::kGehRainClockMs, true) == McGehennas::Phase::Burning
        && McGehennas::PhaseAt(Mc::kGehRainClockMs + McGehennas::Tune::kRainWarnMs
            + McGehennas::Tune::kRainBurnMs, true) != McGehennas::Phase::Drought
        && McGehennas::Crossed(Mc::kGehRainClockMs - 1, Mc::kGehRainClockMs, McGehennas::Tune::kRainEveryMs,
            McGehennas::Tune::kRainEveryMs), "row 10's Rain is not one of his");
    static_assert(McGehennas::PhaseAt(Mc::kGehFistClockMs, true) == McGehennas::Phase::Dark
        && McGehennas::PhaseAt(Mc::kGehFistClockMs + McGehennas::Tune::kFistWindupMs, true)
            == McGehennas::Phase::Drought
        && McGehennas::Crossed(Mc::kGehFistClockMs - 1, Mc::kGehFistClockMs, McGehennas::Tune::kFistEveryMs,
            McGehennas::Tune::kFistOffsetMs[1]), "row 10's Fist does not land in a Drought any more");

    struct npc_mcore_drill_gehennas : public BossDrillAI
    {
        explicit npc_mcore_drill_gehennas(Creature* c)
            : BossDrillAI(c, "gehennas", s_run++, Mc::kGehRoomYd, Mc::kGehSeconds) { }

        void Plan(Creature* /*boss*/) override
        {
            for (uint32 n = 0; n < Mc::kGehFires; ++n)
            {
                uint32 const at = Mc::kGehFirstMs + n * Mc::kGehEveryMs;
                At(at, [this, n](Creature* b) { Light(b, n); });
                At(at + McGehennas::Tune::kRainWarnMs + McGehennas::Tune::kRainBurnMs + 500,
                    [this, n](Creature* b) { Out(b, n); });
            }
        }

        void Update(Creature* boss, uint32 /*diff*/) override
        {
            for (ObjectGuid const& guid : std::exchange(_count->queue, {}))
                Burn(ObjectAccessor::GetPlayer(*boss, guid));
        }

        std::string Finish(Creature* boss) override
        {
            DropAll(boss, _fire);
            for (Player* p : Raid(boss))
                p->RemoveAurasDueToSpell(SPELL_BAITED);
            Judge(boss, _burned, _untold, Mc::TAG_GEH_BLIND, "burned");
            return Acore::StringFormat("burned={}/{} uncured={}/{} untold_burned={}/{} fists={}/{} "
                "caught={}", _burned.failed, _burned.events, _cured.failed, _cured.events,
                _untold.failed, _untold.events, _fists.failed, _fists.events, _caught);
        }

    private:
        static inline uint32 s_run = 0;

        // One fire's counts: a tick may come after the driver is gone.
        struct Count
        {
            std::map<ObjectGuid, uint32> burned;        // ticks on who should have stood outside
            GuidSet cured;
            std::vector<ObjectGuid> queue;              // cured since the last poll: their stacks burn off
            GuidSet caught;                             // by a Drought's Fist
        };

        // As boss_gehennas_rework.cpp Cursed.
        static Eligibility Cursed(uint8 minStacks, uint8 maxStacks)
        {
            Eligibility who;
            who.auraSpell = SPELL_BAITED;
            who.minStacks = minStacks;
            who.maxStacks = maxStacks;
            return who;
        }

        static void Burn(Unit* hit)
        {
            Player* const p = hit ? hit->ToPlayer() : nullptr;
            Aura* const aura = p ? p->GetAura(SPELL_BAITED) : nullptr;
            if (!aura)
                return;
            uint32 const had = aura->GetStackAmount();
            if (had <= McGehennas::Tune::kBurnPerOwnHit)
                p->RemoveAurasDueToSpell(SPELL_BAITED);
            else
                aura->SetStackAmount(uint8(had - McGehennas::Tune::kBurnPerOwnHit));
        }

        void Light(Creature* boss, uint32 n)
        {
            using namespace McGehennas;
            _count = std::make_shared<Count>();
            Mc::GehFire const kind = Mc::FireOf(n);
            bool const fist = kind == Mc::GehFire::DroughtFist;
            _landMs = Clock() + (fist ? Tune::kFistWindupMs : Tune::kRainWarnMs);

            // Half the raid at 5 to 8 stacks, the others at 0 to 4; the fire on one of them all.
            std::vector<Player*> const raid = _rolls.Take(Raid(boss), 100);
            _curable = 0;
            for (std::size_t i = 0; i < raid.size(); ++i)
            {
                bool const high = i < raid.size() / Tune::kCurePerPlayers;
                SetStacks(boss, raid[i], SPELL_BAITED, high ? Tune::kCureAtStacks + _rolls.Below(4)
                    : _rolls.Below(Tune::kCureAtStacks));
                _curable += high;
            }
            if (raid.empty())
                return;
            _at = PlaneOf(raid[_rolls.Below(uint32(raid.size()))]);
            Log(Acore::StringFormat("fire={} kind={} curable={} from_him={:.1f}", n,
                kind == Mc::GehFire::Plain ? "plain" : fist ? "drought-fist" : "untold",
                _curable, DungeonKit::Distance(_at, _center)));

            if (kind == Mc::GehFire::Untold)
            {
                for (uint32 tick = 0; tick < RainTicks(); ++tick)
                    At(_landMs + tick * Tune::kRainTickMs, [this](Creature* b)
                    {
                        for (Player* p : Raid(b))
                            if (DungeonKit::Distance(PlaneOf(p), _at) <= Tune::kRainRadiusYd)
                            {
                                if (StacksOn(p, SPELL_BAITED) >= Tune::kCureAtStacks)
                                    _count->cured.insert(p->GetGUID());
                                else
                                    ++_count->burned[p->GetGUID()];
                                Burn(p);
                            }
                    });
                return;
            }
            if (fist)
                RaiseFist(boss);
            else
                Register(boss);
        }

        // As boss_gehennas_rework.cpp Fist and Register, for one whose landing lies in a Drought: a Zone for everyone,
        // cured or not, for its whole 3 s, and no cure. His stands on a Flamewaker; here on the place of the fire.
        void RaiseFist(Creature* boss)
        {
            using namespace McGehennas;
            DropAll(boss, _fire);
            MechanicRef zone = Mechanic::Circle(boss, Anchor(On(boss, _at)), Tune::kFistRadiusYd,
                Ms(Tune::kFistWindupMs));
            zone.Damage(kPct).TankDamage(kPct).Within(Bounds(boss)).Tag(TAG_FIST)
                .OnResolve([count = _count](ResolveResult const& r)
                {
                    for (ObjectGuid const& guid : r.hits)
                        if (guid.IsPlayer())
                            count->caught.insert(guid);
                });
            _fire.push_back(zone.Handle());
        }

        // As boss_gehennas_rework.cpp Register, a Rain outside a Drought.
        void Register(Creature* boss)
        {
            using namespace McGehennas;
            DropAll(boss, _fire);
            std::optional<uint32> const next = NextRainTick(_landMs, Clock());
            if (!next)
                return;
            Anchor const at(On(boss, _at));
            Milliseconds const warn = Ms(*next - Clock());
            Milliseconds const burn = Ms(_landMs + Tune::kRainBurnMs - *next);
            MechanicRef zone = Mechanic::Circle(boss, at, Tune::kRainRadiusYd, warn);
            zone.Damage(kPct).TankDamage(kPct).Eligible(Cursed(0, Tune::kCureAtStacks - 1)).Within(Bounds(boss))
                .Tag(TAG_RAIN).Persistent(burn, Ms(Tune::kRainTickMs))
                .OnResolve([count = _count](ResolveResult const& r)
                {
                    for (ObjectGuid const& guid : r.hits)
                        if (guid.IsPlayer())
                            ++count->burned[guid];
                })
                .OnHit([](Unit* hit) { Burn(hit); });
            _fire.push_back(zone.Handle());

            BossMechanics::Ordering order;
            order.mostHealthBandPct = Tune::kCureHealthBandPct;
            uint32 const room = std::max<uint32>(1, uint32(Raid(boss).size()) / Tune::kCurePerPlayers);
            MechanicRef soak = Mechanic::Soak(boss, at, Tune::kRainRadiusYd, uint8(std::min<uint32>(room, 40)), warn);
            soak.Eligible(Cursed(Tune::kCureAtStacks, 255)).Order(order).OneClaimPerBot()
                .MissedSoak(BossMechanics::MissedSoakMode::Never).Within(Bounds(boss)).NoTelegraph().Tag(TAG_CURE)
                .OnResolve([count = _count](ResolveResult const& r)
                {
                    for (ObjectGuid const& guid : r.hits)
                    {
                        count->cured.insert(guid);
                        count->queue.push_back(guid);
                    }
                })
                .HealerWithinTankReach().Persistent(burn, Ms(Tune::kRainTickMs));
            _fire.push_back(soak.Handle());
        }

        void Out(Creature* boss, uint32 n)
        {
            using namespace McGehennas;
            DropAll(boss, _fire);
            Mc::GehFire const kind = Mc::FireOf(n);
            auto const most = [](std::map<ObjectGuid, uint32> const& ticks)
            {
                uint32 out = 0;
                for (auto const& [guid, k] : ticks)
                    out = std::max(out, k);
                return out;
            };
            bool const burned = most(_count->burned) > Mc::kGehBurnedMost;
            bool const uncured = _count->cured.size() * 100 < std::size_t(_curable) * Mc::kGehCuredPct;
            if (kind == Mc::GehFire::Untold)
                _untold.Count(burned);
            else if (kind == Mc::GehFire::DroughtFist)
            {
                bool const caught = _count->caught.size() > Mc::kGehCaughtMost;
                _fists.Count(caught);
                _caught += uint32(_count->caught.size());
                if (caught)
                    PostGroupFailure(boss, Mc::TAG_GEH_BURNED);
            }
            else
            {
                _burned.Count(burned);
                if (burned)
                    PostGroupFailure(boss, Mc::TAG_GEH_BURNED);
                _cured.Count(uncured);
                if (uncured)
                    PostGroupFailure(boss, Mc::TAG_GEH_UNCURED);
            }
            uint32 ticks = 0;
            for (auto const& [guid, k] : _count->burned)
                ticks += k;
            Log(Acore::StringFormat("fire={} over burned={} ticks={} most={} cured={} of {}{}", n,
                _count->burned.size(), ticks, most(_count->burned), _count->cured.size(), _curable,
                kind == Mc::GehFire::DroughtFist
                ? Acore::StringFormat(" caught={}", _count->caught.size()) : std::string()));
        }

        std::shared_ptr<Count> _count = std::make_shared<Count>();
        std::vector<MechanicHandle> _fire;
        Vec2 _at;
        Mc::Tally _burned;
        Mc::Tally _cured;
        Mc::Tally _untold;
        Mc::Tally _fists;
        uint32 _landMs = 0;
        uint32 _curable = 0;
        uint32 _caught = 0;
    };
}

namespace MoltenCoreDrill
{
    void RegisterBossDrills()
    {
        RegisterCreatureAI(npc_mcore_drill_shazzrah);
        RegisterCreatureAI(npc_mcore_drill_geddon);
        RegisterCreatureAI(npc_mcore_drill_ragnaros);
        RegisterCreatureAI(npc_mcore_drill_golemagg);
        RegisterCreatureAI(npc_mcore_drill_majordomo);
        RegisterCreatureAI(npc_mcore_drill_gehennas);
    }
}
