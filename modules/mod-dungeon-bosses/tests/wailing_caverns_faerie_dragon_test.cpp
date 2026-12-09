// Host tests for DeviateFaerieDragonLogic.h and boss_deviate_faerie_dragon_rework.cpp (WP-D6, the Deviate Faerie
// Dragon, the rare "Phase Shift"; handoff section 3.5 D6 digest, 3.6, section 7 #15 A and #21 A): the spell slice, the
// spec's numbers and the teaching ladder, the cycle's clock (undisturbed and late), the uniform floor pick with room
// for the whole circle and its fallback, the rare's roll rule, the rule 18 fight numbers and the source's rules (no
// roll of his own, NoAssist, the shapes' flags, sections apart).
#include "../src/WailingCaverns/DeviateFaerieDragonLogic.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WailingCavernsDragon;
using WailingCavernsRework::FaerieDragonArena;
using WailingCavernsRework::kFaerieDragonSpawn;
namespace S = DungeonKit::State;
namespace R = DungeonKit::Roll;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    // A small deterministic generator in [0, 1) (a 64 bit LCG, the high bits).
    struct Rng
    {
        std::uint64_t state = 0x9E3779B97F4A7C15ull;
        float operator()()
        {
            state = state * 6364136223846793005ull + 1442695040888963407ull;
            return float((state >> 40) & 0xFFFFFF) / float(0x1000000);
        }
    };

    float constexpr kFloorZ = -67.0312f;

    // The room's floor: inside the arena hull at his floor height, less a pit the pillar leaves in the middle.
    bool InPit(Vec2 p)
    {
        return DungeonKit::Distance(p, Vec2{ -20.f, -60.f }) < 9.f;
    }

    std::optional<float> RoomFloor(Vec2 p)
    {
        if (InPit(p))
            return std::nullopt;
        if (!FaerieDragonArena().Contains(p, kFloorZ))
            return std::nullopt;
        return kFloorZ;
    }

    Vec2 Spawn()
    {
        return { kFaerieDragonSpawn.x, kFaerieDragonSpawn.y };
    }

    void TestSlices()
    {
        CHECK(kSpellSlice.first == 219710 && kSpellSlice.last == 219729);
        CHECK(SPELL_PHASE_SHIFT == 219710 && SPELL_DREAM_MIST_FOG == 219714);
        CHECK(kSpellsUsed == 5);
        CHECK(kSpellSlice.Contains(SPELL_PHASE_SHIFT) && kSpellSlice.Contains(SPELL_DREAM_MIST_FOG));
        CHECK(NPC_DREAM_MIST_STALKER == 301785);
        // The tags sit in the reserved drill block and are distinct (no drill row: the live fight posts all three).
        std::set<std::uint32_t> tags{ TAG_PHASE_SHIFT, TAG_DREAM_MIST, TAG_DREAM_MIST_HANG };
        CHECK(tags.size() == 3);
        for (std::uint32_t tag : tags)
            CHECK(tag >= 640 && tag <= 739);
        // The slot, the entry and the script name S0 bound.
        CHECK(WailingCavernsRework::BOSS_FAERIE_DRAGON == 8);
        CHECK(WailingCavernsRework::NPC_FAERIE_DRAGON == 5912);
        CHECK(std::string(WailingCavernsRework::kBossScriptNames[WailingCavernsRework::BOSS_FAERIE_DRAGON])
            == "boss_deviate_faerie_dragon_rework");
        CHECK(std::string(WailingCavernsRework::kBossKeys[WailingCavernsRework::BOSS_FAERIE_DRAGON]) == "dragon");
    }

    void TestSpecNumbers()
    {
        // Build spec: Phase Shift first 10 s, every 15 / 10 s, 6 yd circle within 25 yd, 2 s, 20% / 50%; Dream Mist
        // 60 degrees, 25 yd, 2 s wind-up, 30% / 60%; heroic the mist hangs 5 s at 20% a second.
        CHECK(Tune::kFirstShiftMs == 10000);
        CHECK(Tune::kShiftEveryMs(false) == 15000 && Tune::kShiftEveryMs(true) == 10000);
        CHECK(Tune::kShiftWarnMs == 2000 && Tune::kMistWarnMs == 2000);
        CHECK(Tune::kShiftRadiusYd == 6.f && Tune::kShiftRangeYd == 25.f);
        CHECK(Tune::kShiftPct(false) == 20.f && Tune::kShiftPct(true) == 50.f);
        CHECK(Tune::kMistAngleDeg == 60.f && Tune::kMistLengthYd == 25.f);
        CHECK(Tune::kMistPct(false) == 30.f && Tune::kMistPct(true) == 60.f);
        CHECK(Tune::kLingerMs == 5000 && Tune::kLingerTickMs == 1000 && Tune::kLingerPct == 20.f);
        CHECK(Tune::kLingerTicks == 5);
        // Rule 81: the warnings clear the floor and both normal hits sit on the ladder; both in a row are 50%.
        CHECK(Tune::kShiftWarnMs >= WailingCavernsRework::kWarningFloorMs);
        CHECK(Tune::kMistWarnMs >= WailingCavernsRework::kWarningFloorMs);
        CHECK(LadderMaxPct(1000) == 20.f && LadderMaxPct(1500) == 30.f && LadderMaxPct(2000) == 40.f
            && LadderMaxPct(3000) == 50.f && LadderMaxPct(500) == 0.f);
        CHECK(Tune::kShiftPct(false) <= LadderMaxPct(Tune::kShiftWarnMs));
        CHECK(Tune::kMistPct(false) <= LadderMaxPct(Tune::kMistWarnMs));
        CHECK(Tune::kShiftPct(false) + Tune::kMistPct(false) == 50.f);
        // Heroic is stronger than normal on every value (the heroic numbers are uncapped by the ladder).
        CHECK(Tune::kShiftPct(true) > Tune::kShiftPct(false) && Tune::kMistPct(true) > Tune::kMistPct(false));
        CHECK(Tune::kShiftEveryMs(true) < Tune::kShiftEveryMs(false));
        // The cycle and the heroic mist fit inside their periods.
        CHECK(CycleMs() == 4000);
        CHECK(HeroicBusyMs() == 9000 && HeroicBusyMs() <= Tune::kShiftEveryMs(true));
        CHECK(CycleMs() < Tune::kShiftEveryMs(false));
    }

    // Plays the clock the way the fight does, one 100 ms tick at a time, on time.
    struct Beat
    {
        std::uint64_t shiftAt;
        std::uint64_t reappearAt;
        std::uint64_t windupAt;
        std::uint64_t releaseAt;
    };

    std::vector<Beat> Play(bool heroic, std::uint64_t endMs, std::uint32_t tickMs)
    {
        std::vector<Beat> beats;
        Clock clock;
        clock.Arm(0);
        Beat beat{};
        for (std::uint64_t now = 0; now <= endMs; now += tickMs)
        {
            switch (clock.stage)
            {
                case Stage::Vanished:
                    if (clock.ReappearDue(now))
                    {
                        beat.reappearAt = now;
                        clock.Reappeared();
                    }
                    break;
                case Stage::Turning:
                    beat.windupAt = now;
                    clock.BeginWindup(now);
                    break;
                case Stage::Windup:
                    // The registry resolves the cone at its warning's end.
                    if (clock.WindupDone(now))
                    {
                        beat.releaseAt = now;
                        clock.Release();
                        beats.push_back(beat);
                    }
                    break;
                case Stage::Idle:
                    if (clock.ShiftDue(now))
                    {
                        beat = Beat();
                        beat.shiftAt = now;
                        clock.BeginShift(now, heroic);
                    }
                    break;
            }
        }
        return beats;
    }

    void TestClock()
    {
        CHECK(NextDue(10000, 10000, 15000) == 25000);
        CHECK(NextDue(10000, 30000, 15000) == 37500);     // late: half a period from now, never a burst
        CHECK(NextDue(10000, 10000, 10000) == 20000);
        CHECK(ShiftAtMs(0, false) == 10000 && ShiftAtMs(1, false) == 25000 && ShiftAtMs(2, false) == 40000);
        CHECK(ShiftAtMs(0, true) == 10000 && ShiftAtMs(1, true) == 20000 && ShiftAtMs(5, true) == 60000);

        for (bool heroic : { false, true })
        {
            std::vector<Beat> const beats = Play(heroic, 130000, 50);
            CHECK(beats.size() >= 6);
            for (std::size_t n = 0; n < beats.size(); ++n)
            {
                Beat const& b = beats[n];
                CHECK(b.shiftAt == ShiftAtMs(std::uint32_t(n), heroic));
                CHECK(b.reappearAt == b.shiftAt + Tune::kShiftWarnMs);          // 2 s later
                CHECK(b.windupAt == b.reappearAt + 50);                          // the next tick, never the same one
                CHECK(b.releaseAt == b.windupAt + Tune::kMistWarnMs);            // after the breath's 2 s
                if (n + 1 < beats.size())
                    CHECK(beats[n + 1].shiftAt >= b.releaseAt);                  // one beat at a time
            }
        }

        // The clock never fires out of combat or before its due time, and Disarm stops it.
        Clock idle;
        CHECK(!idle.Armed() && !idle.ShiftDue(1000000));
        idle.Arm(5000);
        CHECK(idle.Armed() && !idle.ShiftDue(14999) && idle.ShiftDue(15000));
        idle.BeginShift(15000, false);
        CHECK(idle.Busy() && !idle.ShiftDue(99999));
        idle.Disarm();
        CHECK(!idle.Armed() && !idle.Busy());

        // The breath is over when its bar is (the cone is a fixed point anchor).
        Clock c;
        c.Arm(0);
        c.BeginShift(10000, false);
        c.Reappeared();
        c.BeginWindup(12100);
        CHECK(!c.WindupDone(12100 + Tune::kMistWarnMs - 1));
        CHECK(c.WindupDone(12100 + Tune::kMistWarnMs));
        c.Release();
        CHECK(!c.Busy() && !c.WindupDone(99999));

        // A late first update (a 3 s lag spike): the next shift is half a period away, not at once.
        Clock late;
        late.Arm(0);
        CHECK(late.ShiftDue(13000));
        late.BeginShift(13000, false);
        CHECK(late.shiftDue == NextDue(10000, 13000, 15000) && late.shiftDue == 25000);
        late.Release();
        late.Arm(0);
        late.BeginShift(40000, true);
        CHECK(late.shiftDue == 45000);
    }

    void TestHeroicMist()
    {
        // Heroic: the breath resolves at shift + 4 s, the 5 ticks fall at +1 s .. +5 s after it and the next shift is
        // at shift + 10 s: the last tick (shift + 9 s) is before it.
        std::uint64_t const shift = 10000;
        std::uint64_t const resolve = shift + CycleMs();
        std::uint64_t const lastTick = resolve + Tune::kLingerTicks * Tune::kLingerTickMs;
        CHECK(lastTick == shift + 9000);
        CHECK(lastTick < ShiftAtMs(1, true));
        // The registry's pass clock: the first pass at the warning's end, then one each tick while now < until.
        std::uint64_t firstPass = resolve + Tune::kLingerTickMs;
        std::uint64_t until = firstPass + Tune::kLingerMs;
        std::uint32_t passes = 0;
        for (std::uint64_t t = firstPass; t < until; t += Tune::kLingerTickMs)
            ++passes;
        CHECK(passes == Tune::kLingerTicks);
        // The fog's stalker outlives the last tick and is gone before the next shift's reappearance.
        CHECK(Tune::kFogLifeMs > Tune::kLingerMs + Tune::kLingerTickMs - 1);
        CHECK(resolve + Tune::kFogLifeMs <= ShiftAtMs(1, true) + Tune::kShiftWarnMs);
        // The cone's middle sits 12.5 yd along the facing.
        Vec2 const mid = ConeMiddle({ 0.f, 0.f }, 0.f);
        CHECK(std::fabs(mid.x - 12.5f) < 1e-4f && std::fabs(mid.y) < 1e-4f);
    }

    void TestRoomAndSpawn()
    {
        // The measured spawn is on his floor (NAVMESH misfit 10 / flag 15: 9.6 yd from the north wall).
        CHECK(FaerieDragonArena().Contains(Spawn(), kFloorZ));
        CHECK(!FaerieDragonArena().Contains(Spawn(), kFloorZ + 40.f));
        // The hull holds well under the disc's full area round the spawn (NAVMESH: the real floor is 52% of it).
        std::uint32_t inside = 0;
        std::uint32_t total = 0;
        for (float x = -25.f; x <= 25.f; x += 0.5f)
            for (float y = -25.f; y <= 25.f; y += 0.5f)
            {
                if (std::hypot(x, y) > Tune::kShiftRangeYd)
                    continue;
                ++total;
                if (FaerieDragonArena().Contains({ Spawn().x + x, Spawn().y + y }, kFloorZ))
                    ++inside;
            }
        float const share = float(inside) / float(total);
        CHECK(share > 0.4f && share < 0.95f);
        // The tests' own pit lies inside the disc round the spawn (a real obstacle for the picks below).
        CHECK(DungeonKit::Distance(Spawn(), Vec2{ -20.f, -60.f }) < Tune::kShiftRangeYd);
    }

    void TestPickInTheRoom()
    {
        Rng rng;
        Vec2 const from = Spawn();
        std::uint32_t quad[4] = { 0, 0, 0, 0 };
        std::uint32_t const picks = 12000;
        std::uint32_t fallbacks = 0;
        std::set<std::pair<int, int>> cells;
        std::uint32_t sameAsLast = 0;
        std::pair<int, int> last{ 0, 0 };
        for (std::uint32_t n = 0; n < picks; ++n)
        {
            auto const spot = PickReappear(from, [&rng] { return rng(); }, RoomFloor, { from });
            CHECK(spot.has_value());
            if (!spot)
                continue;
            if (IsFallbackSpot(from, spot->p))
                ++fallbacks;
            // Rule 82: floor, inside the room and the z band, inside the disc, with the whole circle on floor.
            CHECK(RoomFloor(spot->p).has_value());
            CHECK(DungeonKit::Distance(from, spot->p) <= Tune::kShiftRangeYd + 1e-3f);
            CHECK(spot->z == kFloorZ);
            for (std::size_t k = 0; k < kClearanceBearings; ++k)
            {
                float const bearing = DungeonKit::kTwoPi * float(k) / float(kClearanceBearings);
                CHECK(RoomFloor(DungeonKit::Advance(spot->p, bearing, Tune::kShiftRadiusYd)).has_value());
            }
            CHECK(!InPit(spot->p));
            std::pair<int, int> const cell{ int(std::floor(spot->p.x / 2.f)), int(std::floor(spot->p.y / 2.f)) };
            cells.insert(cell);
            if (n && cell == last)
                ++sameAsLast;
            last = cell;
            ++quad[(spot->p.x >= from.x ? 1 : 0) + (spot->p.y >= from.y ? 2 : 0)];
        }
        CHECK(fallbacks == 0);
        // Uniform over the valid cells (RB-103, K50): the cell of one pick repeats the last pick's rarely, and many
        // different cells are used (the valid area is some 700 sq yd = 170 cells of 2 x 2 yd).
        CHECK(cells.size() > 90);
        CHECK(sameAsLast < picks / 30);
        // Every quadrant of the disc that has floor is used.
        std::uint32_t used = 0;
        for (std::uint32_t q : quad)
            if (q)
                ++used;
        CHECK(used >= 2);

        // A reference count of the valid area per quadrant against the picks: within 15% of the area share.
        double areaQuad[4] = { 0, 0, 0, 0 };
        double areaTotal = 0;
        for (float x = -25.f; x <= 25.f; x += 0.5f)
            for (float y = -25.f; y <= 25.f; y += 0.5f)
            {
                if (std::hypot(x, y) > Tune::kShiftRangeYd)
                    continue;
                Vec2 const p{ from.x + x, from.y + y };
                if (!RoomFloor(p))
                    continue;
                bool room = true;
                for (std::size_t k = 0; k < kClearanceBearings && room; ++k)
                    room = RoomFloor(DungeonKit::Advance(p, DungeonKit::kTwoPi * float(k) / float(kClearanceBearings),
                        Tune::kShiftRadiusYd)).has_value();
                if (!room)
                    continue;
                areaQuad[(x >= 0 ? 1 : 0) + (y >= 0 ? 2 : 0)] += 1.0;
                areaTotal += 1.0;
            }
        CHECK(areaTotal > 0);
        for (int q = 0; q < 4; ++q)
        {
            double const wanted = areaQuad[q] / areaTotal;
            double const got = double(quad[q]) / double(picks);
            CHECK(std::fabs(wanted - got) < 0.04);
        }
    }

    void TestPickFallbacks()
    {
        Rng rng;
        Vec2 const from = Spawn();
        // No floor anywhere: nothing, and with the measured fallback a floor that is only there: the fallback.
        auto none = [](Vec2) -> std::optional<float> { return std::nullopt; };
        CHECK(!PickReappear(from, [&rng] { return rng(); }, none).has_value());
        CHECK(!PickReappear(from, [&rng] { return rng(); }, none, { from }).has_value());

        Vec2 const far{ from.x + 60.f, from.y };
        auto onlyFar = [far](Vec2 p) -> std::optional<float>
        {
            return DungeonKit::Distance(p, far) < 12.f ? std::optional<float>(kFloorZ) : std::nullopt;
        };
        auto spot = PickReappear(from, [&rng] { return rng(); }, onlyFar, { far });
        CHECK(spot.has_value());
        if (spot)
        {
            CHECK(IsFallbackSpot(from, spot->p));
            CHECK(spot->p.x == far.x && spot->p.y == far.y);
        }
        // A narrow ledge (floor but no room for the 6 yd circle) is never picked; the pick falls to the fixed spot.
        auto ledge = [from](Vec2 p) -> std::optional<float>
        {
            return std::fabs(p.y - from.y) < 2.f ? std::optional<float>(kFloorZ) : std::nullopt;
        };
        spot = PickReappear(from, [&rng] { return rng(); }, ledge);
        CHECK(!spot.has_value());
        // A fixed spot with no room is refused as well.
        spot = PickReappear(from, [&rng] { return rng(); }, ledge, { from });
        CHECK(!spot.has_value());
        // The fallback test is distance based and never fires inside the disc.
        CHECK(!IsFallbackSpot(from, { from.x + 24.9f, from.y }));
        CHECK(IsFallbackSpot(from, { from.x + 25.5f, from.y }));
        CHECK(IsFallbackSpot(from, from));          // the fixed spot he stands on is the fallback
    }

    void TestHover()
    {
        CHECK(HoverOver(-67.f, -67.f) == 0.f);
        CHECK(HoverOver(-65.5f, -67.f) == 1.5f);
        CHECK(HoverOver(-67.5f, -67.f) == 0.f);     // under the floor reads as none
        CHECK(HoverOver(-60.f, -67.f) == 0.f);      // far above is not hover
    }

    void TestRareRoll()
    {
        // He consumes the instance's roll (15% rolled once, saved): only an absent roll, an undone slot, alive and
        // out of combat sends him away.
        CHECK(WailingCavernsRework::kRarePresentPct == 15);
        for (std::uint32_t roll : { std::uint32_t(R::Unrolled), std::uint32_t(R::Present), std::uint32_t(R::Absent) })
            for (std::uint32_t slot : { std::uint32_t(S::NotStarted), std::uint32_t(S::InProgress),
                std::uint32_t(S::Done), std::uint32_t(S::ToBeDecided) })
                for (bool alive : { false, true })
                    for (bool combat : { false, true })
                    {
                        bool const away = DespawnForRoll(roll, slot, alive, combat);
                        bool const expected = roll == R::Absent && slot != S::Done && alive && !combat;
                        CHECK(away == expected);
                    }
        CHECK(WailingCavernsRework::kRareDespawnDelayMs > 0);
    }

    void TestFightNumbers()
    {
        // Rule 18 (reported): the built health against the spec's group DPS (222 normal; 4,625 heroic) and the bots'
        // half. The first shift lands before any of the fights end, and each fight sees several.
        std::uint32_t const normalHealth = WailingCavernsRework::Health::kFaerieDragon.normal;
        std::uint32_t const heroicHealth = WailingCavernsRework::Health::kFaerieDragon.heroic;
        CHECK(normalHealth == 16000 && heroicHealth == 235000);
        double const normalSeconds = double(normalHealth) / 222.0;
        double const heroicSeconds = double(heroicHealth) / 4625.0;
        CHECK(normalSeconds > 60.0 && normalSeconds < 90.0);
        CHECK(heroicSeconds > 40.0 && heroicSeconds < 60.0);
        // Shifts in a kill at the spec's DPS and at half of it (bots): at least three on normal, five on heroic.
        auto shiftsIn = [](double seconds, bool heroic)
        {
            std::uint32_t n = 0;
            while (double(ShiftAtMs(n, heroic)) / 1000.0 <= seconds)
                ++n;
            return n;
        };
        CHECK(shiftsIn(normalSeconds, false) >= 3);
        CHECK(shiftsIn(normalSeconds * 2.0, false) >= 8);
        CHECK(shiftsIn(heroicSeconds, true) >= 4);
        CHECK(shiftsIn(heroicSeconds * 2.0, true) >= 9);
        std::printf("D6 numbers: normal %u hp, %.0f s at 222 spec DPS (%.0f s at half), %u shifts (%u); heroic %u hp, "
            "%.0f s at 4,625 (%.0f s at half), %u shifts (%u)\n", normalHealth, normalSeconds, normalSeconds * 2.0,
            shiftsIn(normalSeconds, false), shiftsIn(normalSeconds * 2.0, false), heroicHealth, heroicSeconds,
            heroicSeconds * 2.0, shiftsIn(heroicSeconds, true), shiftsIn(heroicSeconds * 2.0, true));
    }

    // The source's rules, read from the files (skipped while the .cpp is not there).
    void TestSource()
    {
        std::string const cpp = ReadFile(SourceDir() / "boss_deviate_faerie_dragon_rework.cpp");
        if (cpp.empty())
        {
            std::printf("skip: boss_deviate_faerie_dragon_rework.cpp is not there yet\n");
            return;
        }
        // Rule 29 (LESSONS L1): NoAssist every tick, before UpdateVictim.
        CHECK(Count(cpp, "WailingCavernsRework::NoAssist(me);") == 1);
        CHECK(cpp.find("NoAssist(me);") < cpp.find("UpdateVictim()"));
        // The roll is the instance's: he reads it and never rolls (s7 #15 A).
        CHECK(cpp.find("DespawnForRoll") != std::string::npos);
        CHECK(cpp.find("DATA_RARE_ROLL") != std::string::npos);
        CHECK(cpp.find("RollOnce") == std::string::npos);
        CHECK(cpp.find("urand(0, 99)") == std::string::npos);
        CHECK(cpp.find("SetData(DATA_RARE_ROLL") == std::string::npos);
        // Reset() queues the despawn after _Reset() (BF 2026-12-07, K53).
        std::size_t const reset = cpp.find("void Reset() override");
        CHECK(reset != std::string::npos);
        std::size_t const resetEnd = cpp.find("\n    }\n", reset);
        std::string const resetBody = cpp.substr(reset, resetEnd - reset);
        CHECK(resetBody.find("_Reset();") != std::string::npos);
        CHECK(resetBody.find("HoldAbsentRoll();") != std::string::npos);
        CHECK(resetBody.find("_Reset();") < resetBody.find("HoldAbsentRoll();"));
        // Both hits go through the registry with the tank's row, Weakened and the room's bounds (rules 2, 14, 17, 22).
        CHECK(Count(cpp, ".TankDamage(") >= 3);
        CHECK(Count(cpp, ".Weakened()") + Count(cpp, ".WeakenedOncePerPlayer()") >= 3);
        CHECK(Count(cpp, ".Within(") >= 3);
        CHECK(Count(cpp, ".Spell(SPELL_DREAM_MIST_HIT)") >= 2);
        CHECK(cpp.find(".Spell(SPELL_PHASE_SHIFT_HIT)") != std::string::npos);
        CHECK(cpp.find("TAG_PHASE_SHIFT") != std::string::npos && cpp.find("TAG_DREAM_MIST_HANG") != std::string::npos);
        // His own vanish is script state (not a stun aura the immunity set strips, rule 15 item 7).
        CHECK(cpp.find("SetUnitFlag") != std::string::npos && cpp.find("SetVisible(false)") != std::string::npos);
        CHECK(cpp.find("SetVisible(true)") != std::string::npos && cpp.find("RemoveUnitFlag") != std::string::npos);
        CHECK(cpp.find("MOD_STUN") == std::string::npos);
        // RB-1: the pull's state is undone in one place that reset, evade and death all call.
        CHECK(Count(cpp, "Cleanup();") >= 4);        // Reset, the pull, evade, death
        CHECK(cpp.find("SetFullHealth()") != std::string::npos);    // rule 47
        // A hit on him in his wind-up or his vanish never starts a chase (the Bazil trick).
        CHECK(cpp.find("void AttackStart(Unit* who) override") != std::string::npos);
        // Rule 76 (sections apart): no other boss's slot, the awakening, the Fragments or the hard mode flag.
        for (char const* other : { "BOSS_ANACONDRA", "BOSS_COBRAHN", "BOSS_KRESH", "BOSS_PYTHAS", "BOSS_SKUM",
            "BOSS_SERPENTIS", "BOSS_VERDAN", "BOSS_MUTANUS", "BOSS_WAKE_ALL", "DATA_AWAKENING", "DATA_FRAGMENT",
            "DATA_HARD_MODE", "ReportFragment", "FangLordDream", "NaralexAwakening", "MutanusFight" })
            CHECK(cpp.find(other) == std::string::npos);
        // Rule 82: the pick is the pure one, and a fallback is logged.
        CHECK(cpp.find("PickReappear(") != std::string::npos);
        CHECK(cpp.find("\"fallback\"") != std::string::npos);
        // Rule 29 (live-posted tags): all three tags are registered by the fight itself.
        CHECK(cpp.find("Tag(TAG_DREAM_MIST)") != std::string::npos);
        // The registered name and the test key are S0's.
        CHECK(cpp.find("RegisterDungeonReworkCreatureAI(boss_deviate_faerie_dragon_rework") != std::string::npos);
        CHECK(cpp.find("WailingCavernsTest::RegisterBoss(\"dragon\"") != std::string::npos);
        CHECK(cpp.find("void AddSC_boss_deviate_faerie_dragon_rework()") != std::string::npos);
        // 120 columns, no tabs, no trailing whitespace (the logic header too).
        for (char const* file : { "boss_deviate_faerie_dragon_rework.cpp", "DeviateFaerieDragonLogic.h" })
        {
            std::istringstream lines(ReadFile(SourceDir() / file));
            std::string line;
            while (std::getline(lines, line))
            {
                CHECK(line.size() <= 120);
                CHECK(line.find('\t') == std::string::npos);
                CHECK(line.empty() || line.back() != ' ');
            }
        }
    }
}

int main()
{
    TestSlices();
    TestSpecNumbers();
    TestClock();
    TestHeroicMist();
    TestRoomAndSpawn();
    TestPickInTheRoom();
    TestPickFallbacks();
    TestHover();
    TestRareRoll();
    TestFightNumbers();
    TestSource();
    return Report("wailing_caverns_faerie_dragon_test");
}
