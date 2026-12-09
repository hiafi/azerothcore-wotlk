// Host tests for HydrospawnLogic.h (Dire Maul D2, Hydrospawn 13280): the spell slice, helper entries, texts and G1-E's
// drill tags; the tuning against the Build spec (docs/dungeons/dire-maul-1-east.md HS1-HS8) and the handoff's digest;
// the flood's beat (normal and Wave After Wave, the technical ceiling, the casts at about 20, 50, 84 and 122 s); the
// seats (first come, one seat each, the extras not lifted); the cavern's floor raster against NAVMESH's numbers; the
// spout sets (8 to 15 yd from the group, 8 yd apart, on ground; the rim fallback; heroic sets 6 to 10 yd from the last
// one); the geyser's center (never on a spout, ground only); the Hydroling's surfacing and spout; Riptide's guard; the
// file pins (NoAssist, the slot, the arena guard, rule 47).
#include "../src/DireMaul/HydrospawnLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace DireMaulHydrospawn;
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

    std::size_t First(std::size_t)
    {
        return 0;
    }

    // A deterministic spread of starts (a linear congruential walk), so a test sees varied picks.
    struct Walk
    {
        std::uint32_t state = 12345u;

        std::size_t operator()(std::size_t n)
        {
            state = state * 1103515245u + 12345u;
            return n ? std::size_t((state >> 8) % n) : 0;
        }
    };

    void TestIds()
    {
        CHECK(kSpellSlice.first == 217310 && kSpellSlice.last == 217369);
        CHECK(SPELL_FLASH_FLOOD == kSpellSlice.first);
        CHECK(SPELL_WATER_BOLT - SPELL_FLASH_FLOOD + 1 == kSpellCount);
        for (std::uint32_t id : { std::uint32_t(SPELL_FLASH_FLOOD), std::uint32_t(SPELL_FLASH_FLOOD_WAVES),
                 std::uint32_t(SPELL_FLOOD_WAVE), std::uint32_t(SPELL_FLOOD_WAVE_LOOK), std::uint32_t(SPELL_WATERSPOUT),
                 std::uint32_t(SPELL_SPOUT_ERUPT), std::uint32_t(SPELL_SPOUT_LIFT),
                 std::uint32_t(SPELL_RIDING_THE_SPOUT), std::uint32_t(SPELL_GEYSER_HIT),
                 std::uint32_t(SPELL_GEYSER_LOOK), std::uint32_t(SPELL_DRINK_THE_SPOUT), std::uint32_t(SPELL_RIPTIDE),
                 std::uint32_t(SPELL_RIPTIDE_HIT), std::uint32_t(SPELL_SUBMERSION), std::uint32_t(SPELL_WATER_BOLT) })
            CHECK(kSpellSlice.Contains(id));
        // D2's creature range 301635-301639 (handoff section 3.3); the stock entries stay in place.
        CHECK(NPC_WATERSPOUT == 301635 && NPC_WATER_STALKER == 301636);
        CHECK(DireMaulRework::NPC_HYDROSPAWN == 13280 && DireMaulRework::NPC_HYDROLING == 14350);
        // The slot and its section (S0's contract).
        CHECK(DireMaulRework::BOSS_HYDROSPAWN == 1);
        CHECK(DireMaulRework::SectionOf(DireMaulRework::BOSS_HYDROSPAWN) == DireMaulRework::SECTION_EAST);
        // Texts: three new lines, 0-based as the spec prints them.
        CHECK(EMOTE_FLASH_FLOOD == 0 && EMOTE_ANOTHER_WAVE == 1 && EMOTE_HYDROLING == 2);
        // G1-E's row 2 block (BM MechanicDrill.h kDmeTagSpout 486 .. kDmeTagAirborne 492, STAGE-G1-E-REPORT.md).
        CHECK(TAG_SPOUT == 486 && TAG_FLOOD == 487 && TAG_GEYSER == 488 && TAG_RIPTIDE == 489);
        CHECK(TAG_SPOUT_WAVE == 490 && TAG_FLOOD_WAVE == 491 && TAG_AIRBORNE == 492);
        for (std::uint32_t tag : kDrillTags)
            CHECK(tag >= 486 && tag <= 492);
        CHECK(kKillHydrolingInFlood > kKillHydroling);
    }

    void TestTuning()
    {
        // HS1
        CHECK(Tune::kFloodFirstMs == 20000 && Tune::kFloodEveryNormalMs == 30000);
        CHECK(Tune::kFloodAfterLastWaveHeroicMs == 25000);
        CHECK(Tune::kFirstWaveMs == 5000 && Tune::kWaveStepMs == 4000 && Tune::kEruptLeadMs == 500);
        CHECK(Near(Tune::kFloodPctNormal, 75.f) && Near(Tune::kSweepYd, 15.f) && Near(Tune::kFloodRangeYd, 60.f));
        CHECK(Tune::kFloodRangeYd > Tune::kLeashRadiusYd);     // "nobody can outrange the flood"
        // HS2
        CHECK(Tune::kSpoutCount(false) == 3 && Tune::kSpoutCount(true) == 5);
        CHECK(Tune::kSpoutSeats(false) == 2 && Tune::kSpoutSeats(true) == 1);
        CHECK(Tune::kSpoutCount(false) * Tune::kSpoutSeats(false) == 6);    // 6 seats for 5; a drunk spout leaves 4
        CHECK(Near(Tune::kSpoutRadiusYd, 4.f) && Near(Tune::kSpoutRingMinYd, 8.f) && Near(Tune::kSpoutRingMaxYd, 15.f));
        CHECK(Near(Tune::kSpoutApartYd, 2.f * Tune::kSpoutRadiusYd));       // the circles never overlap
        CHECK(Near(Tune::kNextSpoutMinYd, 6.f) && Near(Tune::kNextSpoutMaxYd, 10.f));
        CHECK(Near(Tune::kLiftPct, 10.f));
        // Launch math: about 10 yd up, about 2 s in the air, under the 13.48 yd fall damage line.
        CHECK(Near(LaunchPeakYd(Tune::kLiftSpeedZ), 9.96f, 0.05f));
        std::uint32_t const flight = DungeonKit::PushFlightMs(Tune::kLiftSpeedZ);
        CHECK(flight >= 2000 && flight <= 2100);
        CHECK(Near(LaunchPeakYd(LaunchSpeedZ(Tune::kGeyserLaunchYd)), 12.f, 0.01f));
        CHECK(Tune::kGeyserLaunchYd < 13.48f);
        // HS3
        CHECK(Tune::kGeyserFirstMs == 8000 && Tune::kGeyserEveryMs == 12000 && Tune::kGeyserCount == 2);
        CHECK(Near(Tune::kGeyserRadiusYd, 5.f) && Tune::kGeyserWarnMs == 2000);
        CHECK(Near(Tune::kGeyserPct(false), 50.f) && Near(Tune::kGeyserPct(true), 70.f));
        // HS4
        CHECK(Tune::kHydrolingsPerWave == 1);
        CHECK(Near(Tune::kSurfaceMinYd, 15.f) && Near(Tune::kSurfaceMaxYd, 25.f));
        // HS5
        CHECK(Tune::kRiptideFirstMs == 12000 && Tune::kRiptideEveryMs == 15000 && Tune::kRiptideCastMs == 2000);
        CHECK(Near(Tune::kRiptideRadiusYd, 10.f) && Near(Tune::kRiptideKnockYd, 15.f));
        CHECK(Near(Tune::kRiptidePct(false), 50.f) && Near(Tune::kRiptidePct(true), 70.f));
        // HS6
        CHECK(Tune::kSubmersionLeadMs == 8000 && Tune::kSubmersionMs == 10000);
        CHECK(Tune::kSubmersionSlowPct(false) == 30 && Tune::kSubmersionSlowPct(true) == 70);
        // HS7
        CHECK(Tune::kBoltEveryMs == 3000 && Near(Tune::kBoltPct(false), 10.f) && Near(Tune::kBoltPct(true), 15.f));
        // The leash (digest) and the heroic channel's length against the ceiling.
        CHECK(Near(Tune::kLeashCenter.x, 4.6f) && Near(Tune::kLeashCenter.y, -438.4f));
        CHECK(Near(Tune::kLeashRadiusYd, 40.f));
        CHECK(CastLengthMs(Tune::kWaveCeiling) <= Tune::kChannelMs);
        CHECK(InLeashBand(-59.95f) && InLeashBand(-56.8f) && !InLeashBand(-37.9f));     // his bed in, Zevrim's out
    }

    void TestBeats()
    {
        // Normal: one wave at 5 s, the spouts erupt at 4.5 s, the next cast 30 s after this one started.
        CHECK(WaveCount(false, 0) == 1 && WaveCount(false, 7) == 1);
        CHECK(WaveLandMs(0) == 5000 && EruptMs(0) == 4500 && SetRiseMs(0) == 0);
        CHECK(CastLengthMs(1) == 5000);
        CHECK(NextFloodMs(false, 20000, 1) == 50000);
        // Heroic, the spec's three-wave beat: 0 set 1, 4.5 erupt, 5 wave 1 and set 2, 8.5 erupt, 9 wave 2 and set 3,
        // 12.5 erupt, 13 wave 3.
        CHECK(WaveCount(true, 0) == 1 && WaveCount(true, 1) == 2 && WaveCount(true, 2) == 3);
        CHECK(SetRiseMs(1) == 5000 && EruptMs(1) == 8500 && WaveLandMs(1) == 9000);
        CHECK(SetRiseMs(2) == 9000 && EruptMs(2) == 12500 && WaveLandMs(2) == 13000);
        CHECK(CastLengthMs(3) == 13000);
        // A later set is up for 3.5 s (the spec's "H later sets: 3.5 s"), above the warning floor.
        CHECK(EruptMs(1) - SetRiseMs(1) == 3500 && EruptMs(1) - SetRiseMs(1) >= DireMaulRework::kWarningFloorMs);
        // Casts start at about 20, 50, 84 and 122 s.
        std::uint32_t at = Tune::kFloodFirstMs;
        std::vector<std::uint32_t> starts;
        for (std::uint32_t cast = 0; cast < 4; ++cast)
        {
            starts.push_back(at);
            at = NextFloodMs(true, at, WaveCount(true, cast));
        }
        CHECK(starts.size() == 4 && starts[0] == 20000 && starts[1] == 50000 && starts[2] == 84000
            && starts[3] == 122000);
        // No design cap: the count grows until the technical ceiling, which is logged.
        CHECK(WaveCount(true, 20) == Tune::kWaveCeiling);
        CHECK(!WaveCeilingReached(true, Tune::kWaveCeiling - 1) && WaveCeilingReached(true, Tune::kWaveCeiling));
        CHECK(!WaveCeilingReached(false, 50));
        // Rule 11: no starvation.
        CHECK(NextDue(3000, 3000, 3000) == 6000);
        CHECK(NextDue(3000, 3000, 20000) == 21500);
        // Riptide never during a flood and never with its bar running into one.
        CHECK(RiptideMayStart(12000, 20000, false));
        CHECK(!RiptideMayStart(17500, 20000, false));
        CHECK(!RiptideMayStart(30000, 50000, true));
        CHECK(RiptideMayStart(17000, 20000, false));     // the bar ends at 19 s, 1 s before the flood
        // The first Submersion at 12 s, 8 s before the first flood.
        CHECK(Tune::kFloodFirstMs - Tune::kSubmersionLeadMs == 12000);
    }

    void TestSeats()
    {
        // Normal: two seats; the first two on it claim in the order they arrive.
        SpoutSeats s;
        s.seats = 2;
        std::vector<std::uint64_t> on{ 11 };
        CHECK(s.Update(on) && s.claimers.size() == 1 && s.claimers[0] == 11);
        on = { 11, 12, 13 };
        CHECK(s.Update(on) && s.claimers.size() == 2 && s.Holds(11) && s.Holds(12) && !s.Holds(13));
        CHECK(s.Full());
        CHECK(!s.Update(on));     // nothing changed
        // A claimer steps off: the seat goes to the next one still on it.
        on = { 12, 13 };
        CHECK(s.Update(on) && s.Holds(12) && s.Holds(13) && !s.Holds(11));
        CHECK(s.claimers[0] == 12);   // arrival order kept
        // Heroic: one seat each; a player who holds another spout's seat never claims a second.
        SpoutSeats h;
        h.seats = 1;
        std::vector<std::uint64_t> elsewhere{ 21 };
        on = { 21, 22 };
        CHECK(h.Update(on, elsewhere) && h.claimers.size() == 1 && h.claimers[0] == 22);
        on = { 21 };
        CHECK(h.Update(on, elsewhere) && h.claimers.empty());
    }

    // STAGE-CLEAR1 Failure 1: the run 5 churn (two bots crossing two heroic spouts every poll) flipped a seat taken
    // and open about 20 times in 3 s, and each flip re-registered the Soak under a new id (BM dropped the claims).
    // Now the look (Blue / White) flips with every taken / open change, bots and humans alike, while the Soak stays
    // the one registration from the set's rise.
    void TestSoakStable()
    {
        struct Replay
        {
            int seatChanges = 0;
            int lookFlips = 0;
            int registrations = 1;      // the set's rise; nothing in the replay registers again
            bool white = false;
        };
        auto replay = [](std::uint8_t seats, std::vector<std::vector<std::uint64_t>> const& polls)
        {
            SpoutSeats s;
            s.seats = seats;
            SpoutLook look;
            Replay r;
            for (auto const& on : polls)
            {
                if (!s.Update(on))
                    continue;
                ++r.seatChanges;
                r.lookFlips += look.Update(s) ? 1 : 0;
            }
            r.white = look.white;
            return r;
        };
        // Heroic, bots swapping on and off one spout for 3 s: the look flips on every poll, the Soak never moves.
        std::vector<std::vector<std::uint64_t>> churn;
        for (int i = 0; i < 12; ++i)
        {
            std::vector<std::uint64_t> on;
            if (i % 2 == 0)
                on.push_back(std::uint64_t(1 + i % 4));
            churn.push_back(on);
        }
        Replay const heroic = replay(1, churn);
        CHECK(heroic.seatChanges == 12);
        CHECK(heroic.lookFlips == 12);
        CHECK(heroic.registrations == 1);
        CHECK(!heroic.white);           // the last poll left it empty: Blue
        // Normal, two bots and a passer-by: White at two claimers, Blue when one steps off, White again, Blue.
        Replay const normal = replay(2, { { 1 }, { 1, 2 }, { 1, 2, 3 }, { 2 }, { 2, 3 }, {} });
        CHECK(normal.lookFlips == 4 && normal.registrations == 1 && !normal.white);
        // A spout a bot holds reads White to a human (the mixed-group regression): heroic, one bot on it.
        Replay const botHeld = replay(1, { { 7 } });
        CHECK(botHeld.white && botHeld.lookFlips == 1 && botHeld.registrations == 1);
        // A seat change that keeps it full (a claimer swapped) does not redraw.
        SpoutSeats s;
        s.seats = 2;
        SpoutLook look;
        std::vector<std::uint64_t> on{ 1, 2 };
        CHECK(s.Update(on) && look.Update(s) && look.white);
        on = { 2, 3 };
        CHECK(s.Update(on) && !look.Update(s) && look.white);
    }

    void TestFloor()
    {
        // NAVMESH: 2,158 sq yd of spout centers and 3,019 sq yd of ground inside the leash; the 1 yd resample counts
        // 2,191 and 2,916 cells (the whole circle inside the leash cuts the spout count further).
        std::size_t spout = 0;
        std::size_t ground = 0;
        for (std::size_t i = 0; i < kGridCells; ++i)
            for (std::size_t j = 0; j < kGridCells; ++j)
            {
                Vec2 const c = CellCenter(i, j);
                if (!InLeash(c))
                    continue;
                spout += GridBit(kSpoutGrid, i, j) ? 1 : 0;
                ground += GridBit(kGroundGrid, i, j) ? 1 : 0;
                CHECK(!GridBit(kSpoutGrid, i, j) || GridBit(kGroundGrid, i, j));    // spout cells are ground
            }
        CHECK(spout == 2191);
        CHECK(ground == 2916);
        CHECK(SpoutCenters().size() > 1500 && SpoutCenters().size() < spout);
        // He stands in the pool: no ground under him; NAVMESH's group points.
        CHECK(!Ground(Tune::kLeashCenter) && !SpoutGround(Tune::kLeashCenter));
        CHECK(!Ground({ 5.f, -423.f }));            // the pool's west rim point (in water)
        CHECK(Ground({ 20.f, -438.f }) && !SpoutGround({ 20.f, -438.f }));     // 2.0 yd clearance
        CHECK(SpoutGround({ 5.f, -453.f }));        // 8.1 yd clearance
        CHECK(SpoutGround({ 30.f, -438.f }));       // 4.7 yd clearance
        CHECK(!Ground({ 13.f, -445.5f }));          // the statue's base
        CHECK(!GridCell({ -40.f, -440.f }).has_value());
        // The arena: his leash circle with the floor band.
        DireMaulRework::Arena const arena = HydrospawnArena();
        CHECK(arena.Contains(Tune::kLeashCenter, -59.95f));
        CHECK(!arena.Contains(Tune::kLeashCenter, -37.9f));
        CHECK(!arena.Contains({ 50.f, -438.4f }, -58.5f));
        CHECK(arena.Contains({ 5.f, -453.f }, -58.5f));
    }

    void CheckSet(SpoutPlan const& plan, std::uint32_t count)
    {
        CHECK(plan.spots.size() == count);
        for (std::size_t a = 0; a < plan.spots.size(); ++a)
        {
            CHECK(SpoutGround(plan.spots[a]));
            CHECK(InLeash(plan.spots[a], Tune::kSpoutRadiusYd));
            for (std::size_t b = a + 1; b < plan.spots.size(); ++b)
                CHECK(Distance(plan.spots[a], plan.spots[b]) >= Tune::kSpoutApartYd);
        }
    }

    void TestSpoutSets()
    {
        Walk walk;
        RandomIndexFn rnd = [&walk](std::size_t n) { return walk(n); };
        // A group 15 yd east of him (NAVMESH: 282 sq yd of ring): every spout 8 to 15 yd from the group.
        Vec2 const east{ 4.6f, -453.4f };
        for (int run = 0; run < 20; ++run)
        {
            SpoutPlan const normal = PlaceFirstSet(east, Tune::kSpoutCount(false), {}, rnd);
            CheckSet(normal, 3);
            CHECK(normal.widened == 0);
            for (Vec2 const& s : normal.spots)
                CHECK(Distance(s, east) >= Tune::kSpoutRingMinYd && Distance(s, east) <= Tune::kSpoutRingMaxYd);
            SpoutPlan const heroic = PlaceFirstSet(east, Tune::kSpoutCount(true), {}, rnd);
            CheckSet(heroic, 5);
        }
        // On the pool's west rim (NAVMESH: 0 sq yd in the ring): the fallback, any ground in the leash, logged.
        Vec2 const rim{ 4.6f, -423.4f };
        SpoutPlan const wide = PlaceFirstSet(rim, 3, {}, rnd);
        CheckSet(wide, 3);
        CHECK(wide.widened == 3);
        // A keepout (a live geyser) is avoided while anything else fits.
        Keepout const geyser{ { 4.6f, -463.4f }, Tune::kGeyserRadiusYd };
        for (int run = 0; run < 10; ++run)
        {
            SpoutPlan const avoid = PlaceFirstSet(east, 3, std::span<Keepout const>(&geyser, 1), rnd);
            CheckSet(avoid, 3);
            for (Vec2 const& s : avoid.spots)
                CHECK(Distance(s, geyser.center) >= geyser.radius + Tune::kSpoutRadiusYd || avoid.widened > 0);
        }
        // Heroic later sets: spout k 6 to 10 yd from spout k of the last set, all 8 yd apart.
        SpoutPlan set = PlaceFirstSet(east, 5, {}, rnd);
        for (int wave = 1; wave < 6; ++wave)
        {
            SpoutPlan const next = PlaceNextSet(set.spots, 5, {}, rnd);
            CheckSet(next, 5);
            std::size_t near = 0;
            for (std::size_t k = 0; k < next.spots.size() && k < set.spots.size(); ++k)
                if (float const d = Distance(next.spots[k], set.spots[k]);
                    d >= Tune::kNextSpoutMinYd && d <= Tune::kNextSpoutMaxYd)
                    ++near;
            CHECK(near + next.widened >= 5);
            CHECK(near >= 3);       // in open ground nearly every rider has a spout a short run away
            set = next;
        }
        // Deterministic under a fixed pick (the host's First): the same set twice.
        RandomIndexFn first = First;
        SpoutPlan const a = PlaceFirstSet(east, 3, {}, first);
        SpoutPlan const b = PlaceFirstSet(east, 3, {}, first);
        CHECK(a.spots.size() == b.spots.size());
        for (std::size_t k = 0; k < a.spots.size() && k < b.spots.size(); ++k)
            CHECK(Near(a.spots[k].x, b.spots[k].x) && Near(a.spots[k].y, b.spots[k].y));
    }

    // R-1-E MAJOR-2: the pick is uniform over the cells that pass, so no spout cell or set repeats often enough to
    // wait on ("Waiting on a spout spot is impossible"), and heroic riders keep a spout a short run away.
    void TestSpoutSpread()
    {
        Walk walk;
        RandomIndexFn rnd = [&walk](std::size_t n) { return walk(n); };
        Vec2 const east{ 4.6f, -453.4f };
        auto key = [](Vec2 v) { return std::make_pair(int(std::lround(v.x * 2.f)), int(std::lround(v.y * 2.f))); };
        int constexpr kRuns = 400;
        std::map<std::pair<int, int>, int> firstCell;
        std::map<std::vector<std::pair<int, int>>, int> wholeSet;
        for (int run = 0; run < kRuns; ++run)
        {
            SpoutPlan const plan = PlaceFirstSet(east, Tune::kSpoutCount(false), {}, rnd);
            CHECK(!plan.spots.empty());
            if (plan.spots.empty())
                continue;
            ++firstCell[key(plan.spots[0])];
            std::vector<std::pair<int, int>> cells;
            for (Vec2 const& s : plan.spots)
                cells.push_back(key(s));
            ++wholeSet[cells];
        }
        int topCell = 0;
        for (auto const& [cell, n] : firstCell)
            topCell = std::max(topCell, n);
        int repeats = 0;
        for (auto const& [cells, n] : wholeSet)
            repeats += n - 1;
        CHECK(topCell * 100 <= kRuns * 5);          // was 59% of casts on one cell
        CHECK(repeats * 100 <= kRuns * 2);          // was 25% of sets repeated
        CHECK(firstCell.size() >= 100);
        // Heroic chains: spout k of the next set within 10 yd of spout k of the last one nearly always.
        int far = 0;
        int total = 0;
        for (int chain = 0; chain < 40; ++chain)
        {
            SpoutPlan set = PlaceFirstSet(east, Tune::kSpoutCount(true), {}, rnd);
            for (int wave = 1; wave < 6; ++wave)
            {
                SpoutPlan const next = PlaceNextSet(set.spots, Tune::kSpoutCount(true), {}, rnd);
                for (std::size_t k = 0; k < next.spots.size() && k < set.spots.size(); ++k, ++total)
                    if (Distance(next.spots[k], set.spots[k]) > Tune::kNextSpoutMaxYd + 0.01f)
                        ++far;
                set = next;
            }
        }
        CHECK(total > 0);
        CHECK(far * 100 <= total * 2);              // was about 6% by the fifth cast
    }

    void TestGeyser()
    {
        std::vector<Vec2> const spouts{ { 5.f, -455.f } };
        // A player on a spout is never picked.
        CHECK(!GeyserCenter({ 6.f, -455.f }, spouts).has_value());
        // A player beside one: the circle moves off the spout, the player still inside it.
        std::optional<Vec2> const beside = GeyserCenter({ 5.f, -461.f }, spouts);
        CHECK(beside.has_value());
        if (beside)
        {
            CHECK(Distance(*beside, spouts[0]) >= Tune::kGeyserRadiusYd + Tune::kSpoutRadiusYd - 0.05f);
            CHECK(Distance(*beside, { 5.f, -461.f }) <= Tune::kGeyserRadiusYd + 0.01f);
        }
        // Far from every spout: under the player.
        std::optional<Vec2> const free = GeyserCenter({ 30.f, -438.f }, spouts);
        CHECK(free.has_value() && Near(free->x, 30.f) && Near(free->y, -438.f));
        // A player in the pool (section 7 #23 A: ground only) is not picked.
        CHECK(!GeyserCenter(Tune::kLeashCenter, {}).has_value());
    }

    void TestHydroling()
    {
        // The surfacing distance: never under 15 or over 25 yd, and short enough to arrive before the erupt.
        CHECK(Near(SurfaceMaxYd(EruptMs(0)), 24.f));                     // 6 yd/s x (4.5 - 0.5) s
        CHECK(Near(SurfaceMaxYd(EruptMs(1) - SetRiseMs(1)), 18.f));      // 6 yd/s x (3.5 - 0.5) s
        CHECK(Near(SurfaceMaxYd(0), Tune::kSurfaceMinYd));
        CHECK(Near(SurfaceMaxYd(60000), Tune::kSurfaceMaxYd));
        CHECK(Tune::kSurfaceMinYd / Tune::kHydrolingRunYdPerSec * 1000.f
            <= float(EruptMs(1) - SetRiseMs(1) - Tune::kHydrolingArriveMarginMs));
        Walk walk;
        RandomIndexFn rnd = [&walk](std::size_t n) { return walk(n); };
        Vec2 const spout{ 5.f, -455.f };
        for (int run = 0; run < 20; ++run)
        {
            Vec2 const at = HydrolingSurface(spout, Tune::kSurfaceMinYd, SurfaceMaxYd(EruptMs(0)), spout, rnd);
            CHECK(Ground(at) && InLeash(at));
            CHECK(Distance(at, spout) >= Tune::kSurfaceMinYd && Distance(at, spout) <= SurfaceMaxYd(EruptMs(0)));
        }
        // The spout it goes for: the least taken, then the nearest.
        std::vector<Vec2> const spouts{ { 0.f, 0.f }, { 10.f, 0.f }, { 20.f, 0.f } };
        std::vector<std::uint32_t> taken{ 1, 0, 0 };
        CHECK(SpoutForHydroling({ 0.f, 0.f }, spouts, taken) == std::size_t(1));
        taken = { 0, 0, 0 };
        CHECK(SpoutForHydroling({ 19.f, 0.f }, spouts, taken) == std::size_t(2));
        CHECK(!SpoutForHydroling({ 0.f, 0.f }, {}, {}).has_value());
        // The group's center.
        std::vector<Vec2> const group{ { 0.f, 0.f }, { 10.f, 0.f } };
        CHECK(GroupCenter(group).has_value() && Near(GroupCenter(group)->x, 5.f));
        CHECK(!GroupCenter({}).has_value());
    }

    // Rule 18 numbers (the report's table reads them): the Hydroling's window against the spec's DPS and the bots'.
    void TestWindows()
    {
        float const window = float(EruptMs(0) - Tune::kHydrolingArriveMarginMs) / 1000.f;   // at most 4 s
        // The shortest run: it surfaces at least 15 yd out and drinks within 2 yd (about 2.2 s at 6 yd/s).
        float const shortest = (Tune::kSurfaceMinYd - Tune::kDrinkReachYd) / Tune::kHydrolingRunYdPerSec;
        CHECK(shortest > 2.1f && shortest < window);
        float const specDps = 2300.f;                 // the spec's add DPS from three damage dealers
        float const botAddDps = 700.f;                // LESSONS 5: about 700 add DPS per three bot DPS at 60
        // R1 B: the bots kill it inside even the shortest run with about 15% to spare (heroic the tighter).
        for (bool heroic : { false, true })
        {
            float const hp = float(Tune::kHydrolingHealth(heroic));
            CHECK(hp / botAddDps * 1.15f <= shortest);
            CHECK(hp / specDps < shortest);
        }
        CHECK(Tune::kHydrolingHealth(true) > Tune::kHydrolingHealth(false));
    }

    // R-1-E MINOR-4: a geyser's launch (above the band, the cavern floor under) never dodges the wave; a player whose
    // ground is off the band (a ledge above, the floor below) is not on his floor.
    void TestWaveReach()
    {
        float const floor = -60.f;
        CHECK(WaveReaches(floor, floor));
        CHECK(WaveReaches(floor + 10.f, floor));            // 12 yd geyser arc: above the band, floor under
        CHECK(WaveReaches(-45.f, floor));
        CHECK(!WaveReaches(-45.f, -46.f));                  // a ledge above the band
        CHECK(!WaveReaches(-70.f, -71.f));                  // the floor below
        CHECK(!WaveReaches(-45.f, -200000.f));              // no ground found (INVALID_HEIGHT)
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_hydrospawn_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "DireMaulRework::NoAssist(me);"));
        CHECK(Contains(boss, "BossAI(creature, BOSS_HYDROSPAWN)"));
        CHECK(Contains(boss, "HydrospawnArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                       // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_hydrospawn_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"hydrospawn\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_hydroling_rework"));
        CHECK(!Contains(boss, "JustDied(Unit* killer) override\n    {\n        SetHardModeLoot"));
        // R-1-E MINOR-5: the erupt runs its own claim pass first; MINOR-4: the wave judges the ground under a player.
        CHECK(Contains(boss,
            "void EruptSet(uint32 wave)\n    {\n        if (!_set.empty())\n            ClaimPass(true);"));
        CHECK(Contains(boss, "if (WaveReaches(z, ground))"));
        // STAGE-CLEAR1 Failure 1: the Soak registers once, at the set's rise, and draws nothing; a taken / open flip
        // redraws the boss's own look and never registers again.
        CHECK(!Contains(boss, "spout.full = full;\n                if (!atErupt"));
        std::size_t registers = 0;
        for (std::size_t at = boss.find("RegisterSoak("); at != std::string::npos;
            at = boss.find("RegisterSoak(", at + 1))
            ++registers;
        CHECK(registers == 2);          // the definition and RaiseSet's call
        CHECK(Contains(boss, "_set.push_back(spout);\n            RegisterSoak(_set.size() - 1, eruptIn);"));
        CHECK(Contains(boss, ".NoTelegraph()"));
        CHECK(Contains(boss, "if (spout.look.Update(spout.seats))\n            {\n                if (!atErupt)\n"
            "                    DrawSpoutLook(spout);"));
        CHECK(Contains(boss, "spout.look.white ? BossMechanics::Color::White : BossMechanics::Color::Blue"));
        // The S0 list names this file.
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_hydrospawn_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestBeats();
    TestSeats();
    TestSoakStable();
    TestFloor();
    TestSpoutSets();
    TestSpoutSpread();
    TestGeyser();
    TestHydroling();
    TestWindows();
    TestWaveReach();
    TestFilePins();
    return Report("dire_maul_hydrospawn_test");
}
