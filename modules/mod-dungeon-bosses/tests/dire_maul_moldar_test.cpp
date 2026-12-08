// Host tests for MoldarLogic.h (Dire Maul D10, Guard Mol'dar 14326): the spell slice, game objects, texts and G1-N's
// drill tags; the tuning against the Build spec (docs/dungeons/dire-maul-3-north.md GM1-GM8) and the handoff's digest;
// the pit (the floor star, the leash box); the pillar ring of section 7 #20 A; the Charge's pillar judge (the BM-D3
// FirstOnLane rule) and the bait's shadow; where a charge stops; the knockback's landing; the Charge cadence and the
// heroic chain; the Door's split and ledger (cracks, pillars, the break); the knockdowns; the break heal and the
// price; Da Court's lane and Stomp geometry; the rule 18 numbers; the file pins (NoAssist, the slot, rule 47, the
// moves, no cooldown API, wings apart).
#include "../src/DireMaul/MoldarLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <span>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulMoldar;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::array<bool, Tune::kPillarCount> AllStanding()
    {
        std::array<bool, Tune::kPillarCount> s{};
        s.fill(true);
        return s;
    }

    void TestIds()
    {
        CHECK(kSpellsMoldar.first == 217960 && kSpellsMoldar.last == 218019);
        CHECK(SPELL_CHARGE_MARK == 217960 && SPELL_CHARGE_HIT == 217961);
        CHECK(SPELL_BASH_LOCK == 217967 && SPELL_BASH_LOCK_HEROIC == 217968);
        CHECK(SPELL_DOOR_OVERHEAL == 217975);
        CHECK(SPELL_COURT_LANE_HIT == 217977 && SPELL_COURT_STOMP_HIT == 217978 && SPELL_COURT_DOOR_LOOK == 217979);
        CHECK(SPELL_COURT_DOOR_LOOK == kSpellsMoldar.first + kSpellsUsed - 1);
        CHECK(SPELL_STOCK_STRIKE == 15580);
        CHECK(GO_PILLAR == 301510 && GO_RUBBLE == 301511);
        CHECK(DireMaulRework::BOSS_MOLDAR == 9 && DireMaulRework::NPC_MOLDAR == 14326);
        CHECK(EMOTE_FRENZY == 0 && YELL_AGGRO == 1 && EMOTE_CRACK == 6 && YELL_YIELD == 8 && YELL_DEATH == 9);
        // G1-N's North block (STAGE-G1-N-REPORT.md): 550-554 the drill rows, 555 live only, Da Court 622, 624, 625.
        CHECK(kTagDoor == 550 && kTagCharge == 551 && kTagChargeChain == 552 && kTagBait == 553);
        CHECK(kTagShieldBash == 554 && kTagHoldFacing == 555);
        CHECK(kTagCourtLane == 622 && kTagCourtStomp == 624 && kTagCourtGather == 625);
    }

    void TestTuning()
    {
        using namespace Tune;
        CHECK(kBossHealth(false) == 100000 && kBossHealth(true) == 150000);
        CHECK(kDoorHealth(false) == 90000 && kDoorHealth(true) == 150000);
        CHECK(Near(kDoorArcDeg, 180.f) && Near(kDoorRadiusYd, 30.f) && Near(kDoorCutPct, 90.f));     // s7 #31 g
        CHECK(kChargeFirstMs == 10000 && kChargeEveryMs == 15000 && kChargeSoonerPerStackMs == 3000);
        CHECK(kChargeMarkMs == 2000 && kChainGapMs == 1500 && Near(kLaneWidthYd, 6.f));
        CHECK(Near(kChargePct(false), 50.f) && Near(kChargePct(true), 80.f));
        CHECK(Near(kKnockbackYd, 8.f) && kHoldDoorMs == 3000);                                         // s7 #31 d
        CHECK(kPillarCount == 6 && kPillarStunMs == 4000 && Near(kPillarDoorPct, 15.f));
        CHECK(kBashFirstMs == 6000 && kBashEveryMs == 12000 && kBashCastMs == 2000);
        CHECK(Near(kBashArcDeg, 180.f) && Near(kBashRadiusYd, 8.f));
        CHECK(Near(kBashPct(false), 50.f) && Near(kBashPct(true), 70.f));
        CHECK(kBashLockMs(false) == 4000 && kBashLockMs(true) == 6000);
        CHECK(kRises(false) == 2 && kRises(true) == 3 && kKneeMs == 3000 && Near(kRisePct, 30.f));
        CHECK(Near(kMoxiePct(false), 20.f) && Near(kMoxiePct(true), 25.f));
        CHECK(Near(kBreakHealPerRisePct, 30.f));
        CHECK(Near(kFrenzyHastePct(false), 50.f) && Near(kFrenzyHastePct(true), 75.f));
        CHECK(Near(kFrenzyDamagePct(false), 30.f) && Near(kFrenzyDamagePct(true), 40.f));
        CHECK(kStrikeEveryMinMs == 5000 && kStrikeEveryMaxMs == 8000);
        // Rule 53: every failure on normal hits for 50% or more.
        CHECK(kChargePct(false) >= 50.f && kBashPct(false) >= 50.f);
    }

    void TestPit()
    {
        std::vector<Vec2> const floor = FloorPolygon();
        CHECK(floor.size() == kFreeRunYd.size());
        CHECK(OnFloor({ kSpawn.x, kSpawn.y }));
        Arena const leash = MoldarLeashArena();
        Arena const bounds = MoldarFloorArena();
        CHECK(leash.Contains({ kSpawn.x, kSpawn.y }, kFloorZ));
        CHECK(bounds.Contains({ kSpawn.x, kSpawn.y }, kFloorZ));
        // Every floor point is inside the leash box (the bots' bounds never lead out of his leash).
        for (Vec2 const& p : floor)
            CHECK(leash.Contains(p, kFloorZ));
        CHECK(!leash.Contains({ kSpawn.x, kSpawn.y }, kRoomZMax + 1.f));
    }

    void TestPillars()
    {
        std::array<Vec2, Tune::kPillarCount> const spots = PillarSpots();
        // Section 3.5 D10: (422.0, 6.8), (404.7, 16.8), (387.4, 6.8), (387.4, -13.2), (404.7, -23.2), (422.0, -13.2).
        Vec2 const expected[] = { { 422.0f, 6.8f }, { 404.7f, 16.8f }, { 387.4f, 6.8f }, { 387.4f, -13.2f },
            { 404.7f, -23.2f }, { 422.0f, -13.2f } };
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            CHECK(Near(spots[i].x, expected[i].x, 0.1f) && Near(spots[i].y, expected[i].y, 0.1f));
            CHECK(OnFloor(spots[i]));
            float const d = Distance(spots[i], { kSpawn.x, kSpawn.y });
            CHECK(d >= 14.9f && d <= 25.5f);                            // s7 #20 A: about 15 to 25 yd from him
            for (std::size_t j = i + 1; j < spots.size(); ++j)
                CHECK(Distance(spots[i], spots[j]) - 2.f * Tune::kPillarRadiusYd >= 4.3f);
        }
    }

    void TestLaneJudge()
    {
        std::array<Vec2, Tune::kPillarCount> const spots = PillarSpots();
        std::array<bool, Tune::kPillarCount> standing = AllStanding();
        std::span<Vec2 const> const ps(spots.data(), spots.size());
        float const half = Tune::kLaneWidthYd * 0.5f;
        float const r = Tune::kPillarRadiusYd;
        Vec2 const from{ kRingCenter.x, kRingCenter.y };
        // A lane straight through pillar 0 to a spot past it hits pillar 0.
        Vec2 const past = DungeonKit::Advance(from, DungeonKit::BearingTo(from, spots[0]), 30.f);
        std::optional<std::uint32_t> hit = FirstPillarOnLane(from, past, ps,
            std::span<bool const>(standing.data(), standing.size()), r, half);
        CHECK(hit && *hit == 0);
        // Short of the pillar: no hit.
        Vec2 const near = DungeonKit::Advance(from, DungeonKit::BearingTo(from, spots[0]), 10.f);
        CHECK(!FirstPillarOnLane(from, near, ps, std::span<bool const>(standing.data(), standing.size()), r, half));
        // A crumbled pillar no longer stops him.
        standing[0] = false;
        CHECK(!FirstPillarOnLane(from, past, ps, std::span<bool const>(standing.data(), standing.size()), r, half));
        standing[0] = true;
        // Between two pillars (bearing 0 from the ring center, pillars at 30 and 330): the 6 yd lane clears both.
        Vec2 const between = DungeonKit::Advance(from, 0.f, 30.f);
        CHECK(!FirstPillarOnLane(from, between, ps, std::span<bool const>(standing.data(), standing.size()), r, half));
        // The bait: a spot in a pillar's shadow from him is always a hit for the lane judge (BM-D3).
        Vec2 const him{ kSpawn.x, kSpawn.y };
        int shadows = 0;
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            float const o = DungeonKit::BearingTo(him, spots[i]);
            for (float extra = 3.f; extra <= 12.f; extra += 3.f)
            {
                Vec2 const p = DungeonKit::Advance(spots[i], o, r + extra);
                if (!InPillarShadow(him, spots[i], r, p))
                    continue;
                ++shadows;
                std::optional<std::uint32_t> h = FirstPillarOnLane(him, p, ps,
                    std::span<bool const>(standing.data(), standing.size()), r, half);
                CHECK(h.has_value());
            }
        }
        CHECK(shadows >= 12);
        // Where he stops: short of the pillar's footprint by kPillarStopYd.
        Vec2 const stop = ChargeStop(from, past, spots[0], r);
        CHECK(Near(Distance(stop, spots[0]), r + Tune::kPillarStopYd, 0.05f));
        CHECK(Near(Distance(ChargeStop(from, past, std::nullopt, r), past), 0.f));
        // Who the lane hits: within half the width of the segment to where he stops.
        Vec2 const onLane = DungeonKit::Advance(from, DungeonKit::BearingTo(from, past), 5.f);
        CHECK(InLane(from, past, Tune::kLaneWidthYd, onLane));
        CHECK(!InLane(from, stop, Tune::kLaneWidthYd, past));
        // F-1e (Minor 2): a rectangle, not a capsule: behind him (melee on his back) and past the stop are not hit.
        float const o = DungeonKit::BearingTo(from, past);
        CHECK(!InLane(from, past, Tune::kLaneWidthYd, DungeonKit::Advance(from, o + 3.14159265f, 2.f)));
        CHECK(!InLane(from, stop, Tune::kLaneWidthYd, DungeonKit::Advance(stop, o, 1.f)));
        CHECK(InLane(from, past, Tune::kLaneWidthYd, DungeonKit::Advance(onLane, o + 1.5707963f, 2.9f)));
        CHECK(!InLane(from, past, Tune::kLaneWidthYd, DungeonKit::Advance(onLane, o + 1.5707963f, 3.1f)));
        CHECK(!InLane(from, from, Tune::kLaneWidthYd, from));
        CHECK(InLane(from, stop, Tune::kLaneWidthYd, stop));    // RF-1: the mark on the end point is hit
        // F-1e (Minor 1): the Door cuts only within its 30 yd half circle.
        CHECK(DoorCovers(true, 29.9f) && DoorCovers(true, 30.f) && !DoorCovers(true, 35.f) && !DoorCovers(false, 5.f));
    }

    void TestKnockback()
    {
        std::array<Vec2, Tune::kPillarCount> const spots = PillarSpots();
        std::array<bool, Tune::kPillarCount> const standing = AllStanding();
        std::vector<Vec2> const floor = FloorPolygon();
        Vec2 const him{ kSpawn.x, kSpawn.y };
        int planned = 0;
        int full = 0;
        for (int b = 0; b < 12; ++b)
        {
            float const o = float(b) * kPi / 6.f;
            Vec2 const to = DungeonKit::Advance(him, o, 12.f);
            for (float off : { -2.f, 0.f, 2.f })
            {
                Vec2 const p = DungeonKit::Advance(DungeonKit::Advance(him, o, 6.f), o + kPi / 2.f, off);
                std::optional<Knockback> kb = PlanKnockback(him, to, p, spots, standing, floor, Tune::kPillarRadiusYd);
                if (!kb)
                    continue;
                ++planned;
                full += Near(kb->distance, Tune::kKnockbackYd) ? 1 : 0;
                CHECK(OnFloor(kb->landing));
                CHECK(kb->distance >= Tune::kKnockbackMinYd - 0.01f && kb->distance <= Tune::kKnockbackYd + 0.01f);
                CHECK(Near(Distance(p, kb->landing), kb->distance, 0.05f));
                CHECK(Near(Distance(kb->source, p), 1.f, 0.05f));
                // Out of the lane, sideways (on the player's side when off the line).
                CHECK(DungeonKit::SegmentDistance(him, to, kb->landing) > DungeonKit::SegmentDistance(him, to, p));
                for (Vec2 const& s : spots)
                    CHECK(Distance(kb->landing, s) > Tune::kPillarRadiusYd + 0.5f);
            }
        }
        CHECK(planned >= 20);
        CHECK(full >= 10);
    }

    void TestCadence()
    {
        CHECK(ChargePeriodMs(0) == 15000 && ChargePeriodMs(1) == 12000 && ChargePeriodMs(2) == 9000);
        CHECK(ChargePeriodMs(3) == 6000 && ChargePeriodMs(10) == Tune::kChargePeriodFloorMs);
        CHECK(ChainLength(false, 0) == 1 && ChainLength(false, 2) == 1);
        CHECK(ChainLength(true, 0) == 1 && ChainLength(true, 1) == 2 && ChainLength(true, 3) == 4);
        // Rule 11: the next due time never starves another beat.
        CHECK(NextDue(10000, 15000, 10000) == 25000);
        CHECK(NextDue(10000, 15000, 40000) == 47500);
    }

    void TestDoor()
    {
        // GM1: from the front he takes 10%, the Door 90%; from behind all to him; stunned nothing is cut.
        DoorSplit s = SplitHit(1000, true, false, false, true);
        CHECK(s.toBoss == 100 && s.toDoor == 900);
        s = SplitHit(1000, true, false, false, false);
        CHECK(s.toBoss == 1000 && s.toDoor == 0);
        s = SplitHit(1000, true, false, true, true);
        CHECK(s.toBoss == 1000 && s.toDoor == 0);
        // GM5: on his knee every side hits the Door; he takes none.
        s = SplitHit(1000, true, true, false, false);
        CHECK(s.toBoss == 0 && s.toDoor == 1000);
        // GM6: a broken Door cuts nothing (and a knee after the break takes nothing to the Door).
        s = SplitHit(1000, false, false, false, true);
        CHECK(s.toBoss == 1000 && s.toDoor == 0);
        s = SplitHit(1000, false, true, false, true);
        CHECK(s.toBoss == 0 && s.toDoor == 0);

        DoorLedger door;
        door.Begin(Tune::kDoorHealth(false));
        CHECK(door.PillarLoss() == 13500);
        DoorLedger heroic;
        heroic.Begin(Tune::kDoorHealth(true));
        CHECK(heroic.PillarLoss() == 22500);
        // Five pillars are 75%; the cracks at two thirds and one third.
        std::uint32_t cracks = 0;
        for (int i = 0; i < 5; ++i)
        {
            DoorLedger::Step const step = door.Pillar();
            cracks += step.cracks;
            CHECK(!step.broke);
        }
        CHECK(door.Left() == 22500 && cracks == 2 && door.Cracked() == 2);
        DoorLedger::Step const last = door.Take(30000);
        CHECK(last.taken == 22500 && last.broke && !door.Whole());
        CHECK(door.Take(500).taken == 0);
        // A single huge step crosses both cracks at once.
        DoorLedger big;
        big.Begin(90000);
        DoorLedger::Step const two = big.Take(70000);
        CHECK(two.cracks == 2 && !two.broke);
        // Front facing (a half circle).
        Vec2 const him{ 0.f, 0.f };
        CHECK(FromFront(him, 0.f, { 5.f, 1.f }) && !FromFront(him, 0.f, { -5.f, 1.f }));
    }

    void TestKnockdowns()
    {
        CHECK(OnKnockdown(false, 2) == Knockdown::Knee);
        CHECK(OnKnockdown(false, 0) == Knockdown::Die);
        CHECK(OnKnockdown(true, 0) == Knockdown::Yield);
        CHECK(OnKnockdown(true, 2) == Knockdown::Yield);
        // GM6: the heal is the rises he gives up (hub ruling 67), over full health if need be.
        CHECK(BreakHeal(100000, 2) == 60000 && BreakHeal(100000, 0) == 0 && BreakHeal(150000, 3) == 135000);
        CHECK(OverfullAmount(80000, 60000, 100000) == 40000 && OverfullAmount(10000, 60000, 100000) == 0);
        CHECK(RiseHealth(100000, 0) == 30000 && RiseHealth(100000, 30000) == 60000);
        // Tuning starting points: 160,000 in all on normal, 285,000 on heroic.
        CHECK(KillTotal(100000, 2) == 160000 && KillTotal(150000, 3) == 285000);
        // The price: a favor run fights the same total whenever the Door breaks (a break after k rises heals the
        // rises left; then one more knockdown).
        for (std::uint32_t k = 0; k <= 2; ++k)
        {
            std::uint64_t const favor = 100000 + std::uint64_t(RiseHealth(100000, 0)) * k + BreakHeal(100000, 2 - k);
            CHECK(favor == KillTotal(100000, 2));
        }
    }

    void TestCourt()
    {
        using namespace Court;
        Vec2 const center{ 0.f, 0.f };
        // HM8: from the middle through a player 10 yd east to the far side (1 yd inside the 35 yd circle).
        Lane l = LaneThrough(center, { 10.f, 0.f }, center, kCircleRadiusYd);
        CHECK(Near(l.length, kCircleRadiusYd - kLaneEdgeInsetYd) && Near(l.facing, 0.f));
        // From the edge through a near player: across the circle (34 + 35 = 69 yd, under the 75 yd cap).
        l = LaneThrough({ -34.f, 0.f }, { -30.f, 0.f }, center, kCircleRadiusYd);
        CHECK(Near(l.length, 68.f, 0.05f) && l.length <= kLaneMaxYd);
        // A player on him: the lane still points somewhere and is at least kLaneMinYd.
        l = LaneThrough({ 5.f, 0.f }, { 5.f, 0.f }, center, kCircleRadiusYd);
        CHECK(l.length >= kLaneMinYd);
        CHECK(kLaneWarnMs >= DireMaulRework::kWarningFloorMs && kDoorBeatMs >= DireMaulRework::kWarningFloorMs);
        // HM10: the safe cone is covered by no shape; everything else inside the circle by exactly one.
        float const facing = 0.f;
        float const outer = kCircleRadiusYd + kDoorOuterMarginYd;
        Vec2 const behind = DungeonKit::Advance(center, kPi, 5.f);
        CHECK(InSafeCone(center, facing, behind) && StompShapesAt(center, facing, behind, outer) == 0);
        int covered = 0;
        int total = 0;
        for (float d = 1.f; d <= kCircleRadiusYd; d += 2.f)
            for (int a = 0; a < 72; ++a)
            {
                Vec2 const p = DungeonKit::Advance(center, float(a) * kPi / 36.f, d);
                std::uint32_t const n = StompShapesAt(center, facing, p, outer);
                CHECK(n <= 1);
                if (!InSafeCone(center, facing, p))
                {
                    ++total;
                    covered += n == 1 ? 1 : 0;
                }
            }
        CHECK(covered >= total - 10);   // the cone's two edge rays inside 10 yd (float rounding) aside
        CHECK(Near(DoorFacing(0.5f), kPi) && DoorFacing(0.999f) < kTwoPi);
        // The farthest player, ties to the lower key.
        Candidate const players[] = { { 7, { 3.f, 0.f } }, { 5, { 0.f, 20.f } }, { 2, { -20.f, 0.f } } };
        std::optional<std::size_t> far = Farthest(center, players);
        CHECK(far && *far == 2);
        CHECK(!Farthest(center, std::span<Candidate const>()));
        CHECK(ChargeMs(42.f) == 1001 && ChargeMs(0.f) == 0);
    }

    void TestRule18()
    {
        // Section 3.6 / spec tuning: group 2,900 at about 0.85 uptime is about 65 s on normal; 4,625 heroic about 72 s.
        float const normal = float(KillTotal(Tune::kBossHealth(false), Tune::kRises(false))) / (2900.f * 0.85f);
        float const heroic = float(KillTotal(Tune::kBossHealth(true), Tune::kRises(true))) / (4625.f * 0.85f);
        CHECK(normal > 60.f && normal < 70.f);
        CHECK(heroic > 68.f && heroic < 76.f);
        // A favor run needs five pillars of the Charges such a fight has. At the spec's group DPS his first knee comes
        // at 100,000 / 2,465 = about 41 s and the second at about 53 s (a stack each); a Charge's period is read at
        // its start. That is exactly five in 65 s (10, 25, 40, 55, 64): the spec's "five or six" holds only at its
        // low end, and a faster group must hold damage (rule 18 gap, reported).
        auto stacksAt = [](std::uint64_t t) -> std::uint32_t { return t < 41000 ? 0 : (t < 53000 ? 1 : 2); };
        std::uint32_t charges = 0;
        for (std::uint64_t t = Tune::kChargeFirstMs; t <= 65000; t += ChargePeriodMs(stacksAt(t)))
            ++charges;
        CHECK(charges == 5);
        // At bot throughput (about half) the fight runs about 130 s: ten Charges or more.
        auto botStacksAt = [](std::uint64_t t) -> std::uint32_t { return t < 82000 ? 0 : (t < 106000 ? 1 : 2); };
        std::uint32_t botCharges = 0;
        for (std::uint64_t t = Tune::kChargeFirstMs; t <= 130000; t += ChargePeriodMs(botStacksAt(t)))
            ++botCharges;
        CHECK(botCharges >= 9);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_guard_moldar_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_MOLDAR)"));
        CHECK(Contains(boss, "MoldarLeashArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                       // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_guard_moldar_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(kKey"));
        CHECK(Contains(boss, "char constexpr kKey[] = \"moldar\";"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_guard_moldar_rework"));
        CHECK(Contains(boss, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_MOLDAR_LANE, MoldarLaneMove)"));
        CHECK(Contains(boss, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_MOLDAR_DOOR, MoldarDoorMove)"));
        CHECK(Contains(boss, "Yield(me, BOSS_MOLDAR, spec)"));
        CHECK(Contains(boss, ".Geometric()"));                          // s7 #21 A
        // NoAssist first in the UpdateAI (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 1);
        // The upstream SpellHistory sync: no cooldown API.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
            "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown", "ProhibitSpellSchool",
            "GetSpellCooldownMap" })
            CHECK(!Contains(boss, api));
        // Wings apart (rule 57): no other boss's slot, no hard mode flag, no favor read.
        std::string const header = ReadSource("MoldarLogic.h");
        for (std::string const* text : { &boss, &header })
        {
            for (char const* other : { "BOSS_KREEG", "BOSS_FENGUS", "BOSS_SLIPKIK", "BOSS_KROMCRUSH", "BOSS_GORDOK",
                "BOSS_ALZZIN", "BOSS_IMMOLTHAR", "BOSS_PRINCE", "IsHardModePull", "FavorMask", "DATA_FAVOR",
                "SECTION_EAST", "SECTION_WEST" })
                CHECK(!Contains(*text, other));
        }
        // He no longer writes the instance's North data himself (stock SmartAI row 6).
        CHECK(!Contains(boss, "SetData(4"));
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestPit();
    TestPillars();
    TestLaneJudge();
    TestKnockback();
    TestCadence();
    TestDoor();
    TestKnockdowns();
    TestCourt();
    TestRule18();
    TestFilePins();
    return Report("dire_maul_moldar_test");
}
