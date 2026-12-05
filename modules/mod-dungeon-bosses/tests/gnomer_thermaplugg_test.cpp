// Host tests for ThermapluggLogic.h (D6, Mekgineer Thermaplugg): the slice and the spell ids, the faces' types (ruling
// 64) and the plate ranks (SP 1704), the bomb entries (never the gear's 301100, s7 #40 A), every mode's numbers (the
// Build spec, and the hard mode at or above heroic on every value, ruling 53), the room (plates 25 yd out in line with
// each face, s7 #30 A; the bomb starts at the alcove mouths and the 8 s walk at 4.6 yd/s, s7 #31 B), the beat clock
// (RB-17), the picks, the blast reach, The Big One's split, the packages' thresholds and factors, the drill tags, and
// the boss file's registrations (the adds' scripts, the hard mode registry).
#include "ThermapluggLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace GnomereganRework;
using namespace GnomerThermaplugg;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Gnomeregan";
    }

    float BearingDeg(Vec2 from, Vec2 to)
    {
        return DungeonKit::BearingTo(from, to) * 180.f / 3.14159265f;
    }

    float AngleGap(float a, float b)
    {
        float d = std::fabs(a - b);
        while (d > 360.f)
            d -= 360.f;
        return std::min(d, 360.f - d);
    }

    void TestSlice()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        for (std::uint32_t const id : { SPELL_MT_FACE_BEAM, SPELL_MT_BOMB_MARK, SPELL_MT_BOMB_BLAST,
                SPELL_MT_BLAST_LOOK, SPELL_MT_BLAST_FLASH, SPELL_MT_LOCKED_OUT, SPELL_MT_MINE_LOB,
                SPELL_MT_MINE_BLAST, SPELL_MT_MINE_LOOK, SPELL_MT_KNOCK_AWAY, SPELL_MT_DETONATOR,
                SPELL_MT_INCENDIARY_BLAST, SPELL_MT_FIRE_PATCH,
                SPELL_MT_FIRE_PATCH_LOOK, SPELL_MT_FIRE_PATCH_CAST, SPELL_MT_FROST_BLAST, SPELL_MT_FROST_ROOT,
                SPELL_MT_RADIO_BLAST, SPELL_MT_RADIO_POISON, SPELL_MT_STICKY_BOMB, SPELL_MT_STICKY_BLAST,
                SPELL_MT_BIG_ONE_BLAST })
            CHECK(kSpellSlice.Contains(id));
        CHECK(SPELL_MT_BIG_ONE_BLAST == kSpellSlice.first + 21);
    }

    void TestFacesAndBombs()
    {
        // Ruling 64: 01 Walking, 02 Incendiary, 03 Frost, 04 Radioactive, 05 Sticky, 06 The Big One (heroic and up).
        BombType const expected[] = { BombType::Walking, BombType::Incendiary, BombType::Frost, BombType::Radioactive,
            BombType::Sticky, BombType::BigOne };
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            CHECK(FaceBomb(Mode::Normal, face) == BombType::Walking);
            CHECK(FaceBomb(Mode::Heroic, face) == expected[face]);
            CHECK(FaceBomb(Mode::HardMode, face) == expected[face]);
        }
        CHECK(FaceBomb(Mode::Heroic, 6) == BombType::Walking);
        CHECK(kFaceEntries[0] == GO_GNOME_FACE_01 && kFaceEntries[5] == GO_GNOME_FACE_06);

        // Entries: the build's own ids, never the gear's Launched Walking Bomb (rule 32, s7 #40 A).
        CHECK(BombEntry(BombType::Walking) == 301120);
        CHECK(BombEntry(BombType::Incendiary) == 301121);
        CHECK(BombEntry(BombType::Frost) == 301122);
        CHECK(BombEntry(BombType::Radioactive) == 301123);
        CHECK(BombEntry(BombType::BigOne) == 301124);
        CHECK(BombEntry(BombType::Sticky) == 0);
        CHECK(!BombTypeOfEntry(NPC_GEAR_LAUNCHED_BOMB));
        CHECK(!BombTypeOfEntry(NPC_WALKING_BOMB_STOCK));
        CHECK(!BombTypeOfEntry(0));
        for (std::size_t i = 0; i < kBombTypeCount; ++i)
        {
            BombType const type = static_cast<BombType>(i);
            if (BombEntry(type))
                CHECK(BombTypeOfEntry(BombEntry(type)) == type);
            CHECK(kCreaturesReservation.Contains(BombEntry(type)) || type == BombType::Sticky);
        }
        for (std::uint32_t const entry : kWalkingBombEntries)
        {
            CHECK(BombTypeOfEntry(entry).has_value());
            CHECK(WalksAtPlayer(*BombTypeOfEntry(entry)));
        }
        CHECK(!WalksAtPlayer(BombType::Sticky));
        CHECK(!WalksAtPlayer(BombType::BigOne));

        // SP 1704: The Big One, Sticky, Incendiary, Frost, Radioactive, Walking last; normal plates unranked.
        std::int32_t const ranks[] = { 5, 2, 3, 4, 1, 0 };
        std::set<std::int32_t> seen;
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            CHECK(PlateRank(Mode::Normal, face) == 0);
            CHECK(PlateRank(Mode::Heroic, face) == ranks[face]);
            CHECK(PlateRank(Mode::HardMode, face) == ranks[face]);
            seen.insert(PlateRank(Mode::Heroic, face));
        }
        CHECK(seen.size() == kFaceCount);

        // The blasts' spells, schools and riders (the kick and dispel table: the Frost root and the Poison).
        CHECK(BlastOf(BombType::Walking).spellId == SPELL_MT_BOMB_BLAST && BlastOf(BombType::Walking).rider == 0);
        CHECK(BlastOf(BombType::Frost).rider == SPELL_MT_FROST_ROOT && BlastOf(BombType::Frost).school == 4);
        CHECK(BlastOf(BombType::Radioactive).rider == SPELL_MT_RADIO_POISON
            && BlastOf(BombType::Radioactive).school == 3);
        CHECK(BlastOf(BombType::Incendiary).spellId == SPELL_MT_INCENDIARY_BLAST);
        // GN2 face cadence (user 2026-12-04): normal and heroic every 10 s, heroic's Big One every 15 s; the hard
        // mode keeps 8 s and its Big One goes 16 s -> 15 s (at least as hard as heroic, ruling 53)
        CHECK(ChuteEveryMs(Mode::Normal, BombType::Walking) == 10000);
        CHECK(ChuteEveryMs(Mode::Heroic, BombType::Walking) == 10000 && ChuteEveryMs(Mode::Heroic, BombType::Sticky)
            == 10000 && ChuteEveryMs(Mode::Heroic, BombType::Incendiary) == 10000);
        CHECK(ChuteEveryMs(Mode::Heroic, BombType::BigOne) == 15000);
        CHECK(ChuteEveryMs(Mode::HardMode, BombType::BigOne) == 15000
            && ChuteEveryMs(Mode::HardMode, BombType::Walking) == 8000
            && ChuteEveryMs(Mode::HardMode, BombType::Sticky) == 8000);
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            CHECK(ChuteEveryMs(Mode::HardMode, FaceBomb(Mode::HardMode, face))
                <= ChuteEveryMs(Mode::Heroic, FaceBomb(Mode::Heroic, face)));
            CHECK(ChuteEveryMs(Mode::Normal, FaceBomb(Mode::Normal, face)) == 10000);
        }
    }

    void TestModeValues()
    {
        ModeValues const n = ValuesFor(Mode::Normal);
        ModeValues const h = ValuesFor(Mode::Heroic);
        ModeValues const m = ValuesFor(Mode::HardMode);
        CHECK(ModeFor(false, false) == Mode::Normal && ModeFor(false, true) == Mode::Normal);
        CHECK(ModeFor(true, false) == Mode::Heroic && ModeFor(true, true) == Mode::HardMode);

        // SP 1632-1644 (normal and heroic)
        CHECK(n.faceEveryMs == 20000 && h.faceEveryMs == 15000);
        CHECK(n.overrideEveryMs == 45000 && h.overrideEveryMs == 45000);
        // GN2 E3: heroic's first Override at 60 s (the 10/25/40 s lockouts have run out); normal's stays at 45 s
        CHECK(n.overrideFirstMs == 45000 && n.overrideFirstMs == n.overrideEveryMs);
        CHECK(h.overrideFirstMs == 60000);
        CHECK(n.overrideFaces == 3 && h.overrideFaces == 0);
        CHECK(n.bombCap == 8 && h.bombCap == 0);
        CHECK(n.bombHealth == 400 && h.bombHealth == 6250);
        CHECK(n.blastPct == 40.f && h.blastPct == 60.f);
        CHECK(!n.blowWhenKilled && h.blowWhenKilled);
        CHECK(!n.typedFaces && h.typedFaces);
        CHECK(n.mineEveryMs == 15000 && h.mineEveryMs == 15000);
        CHECK(n.mineCount == 3 && h.mineCount == 0);
        CHECK(n.mineLifeMs == 45000 && h.mineLifeMs == 60000);
        CHECK(n.minePct == 40.f && h.minePct == 60.f);
        CHECK(n.detonatorEveryMs == 0 && h.detonatorEveryMs == 25000);
        CHECK(h.stickyPct == 60.f);

        // SP 1799 and ruling 53: the hard mode at or above heroic on every value (the lockout held equal)
        CHECK(m.faceEveryMs == 12000 && m.faceEveryMs <= h.faceEveryMs);
        CHECK(m.overrideEveryMs == 35000 && m.overrideEveryMs <= h.overrideEveryMs);
        CHECK(m.overrideFirstMs == 35000 && m.overrideFirstMs <= h.overrideFirstMs);
        CHECK(m.overrideFaces == 0 && m.bombCap == 0);
        CHECK(m.bombHealth == 8750 && m.bombHealth >= h.bombHealth);
        CHECK(m.blastPct == 70.f && m.blastPct >= h.blastPct);
        CHECK(m.minePct == 70.f && m.mineEveryMs == 12000 && m.mineLifeMs == 75000);
        CHECK(m.mineEveryMs <= h.mineEveryMs && m.mineLifeMs >= h.mineLifeMs && m.mineCount == h.mineCount);
        CHECK(m.detonatorEveryMs == 20000 && m.detonatorEveryMs <= h.detonatorEveryMs);
        CHECK(m.stickyPct >= h.stickyPct && m.blowWhenKilled && m.typedFaces);
        // GN2 C3 (user 2026-12-04): heroic's lockout 20 s; normal and the hard mode the spell's 30 s.
        CHECK(Tune::kLockedOutMs == 30000);
        CHECK(n.lockedOutMs == 30000 && h.lockedOutMs == 20000 && m.lockedOutMs == 30000);
        CHECK(n.lockedOutMs == Tune::kLockedOutMs && m.lockedOutMs == Tune::kLockedOutMs);
        CHECK(m.lockedOutMs >= h.lockedOutMs);

        // The bomb health is the header's table (never restated)
        CHECK(n.bombHealth == Health::kWalkingBomb.normal && h.bombHealth == Health::kWalkingBomb.heroic);
        CHECK(m.bombHealth == Health::kWalkingBombHardMode);

        // The warning floor (SYS 4) and the mine rings (ruling 41)
        CHECK(Tune::kMineArmMs >= kWarningFloorMs && Tune::kStickyFuseMs >= kWarningFloorMs);
        CHECK(Tune::kDetonatorCastMs >= kWarningFloorMs);
        CHECK(Tune::kMineTriggerYd == 3.f && Tune::kMineBlastYd == 6.f && Tune::kMineGraceMs == 500);
        CHECK(Tune::kBombBlastYd == 8.f && Tune::kBombReachYd == 3.f && Tune::kStickyYd == 8.f);
        CHECK(Tune::kFirePatchMs == 20000 && Tune::kFirePatchPct == 15.f && Tune::kFirePatchYd == 8.f);
        CHECK(Tune::kBigOnePct == 100.f && Tune::kBigOneSpeedYdPerSec == 3.f);
        CHECK(Tune::kKnockFirstMs == 3000 && Tune::kKnockEveryMs == 15000);
        CHECK(Tune::kFaceFirstMs == 10000 && Tune::kMineFirstMs == 8000 && Tune::kDetonatorFirstMs == 20000);
    }

    // GN2 E1 (first bomb after a face opens), C (the keep-away starts within 12 yd), D (plates human-only in a Big
    // One's last 5 s).
    void TestHeroicPass2()
    {
        // E1: heroic's Big One waits 6 s after its face opens; every other chute, every normal face and every hard
        // mode face 2 s (GN2 face cadence keeps the 2 s).
        CHECK(Tune::kBombFirstAfterOpenMs[0] == 2000 && Tune::kBombFirstAfterOpenMs[1] == 2000
            && Tune::kBombFirstAfterOpenMs[2] == 2000);
        CHECK(FirstBuildAfterOpenMs(Mode::HardMode, BombType::Walking) == 2000);
        CHECK(FirstBuildAfterOpenMs(Mode::HardMode, BombType::BigOne) == 2000);
        CHECK(FirstBuildAfterOpenMs(Mode::Heroic, BombType::BigOne) == 6000);
        CHECK(FirstBuildAfterOpenMs(Mode::Heroic, FaceBomb(Mode::Heroic, 5)) == 6000);
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            CHECK(FirstBuildAfterOpenMs(Mode::Normal, FaceBomb(Mode::Normal, face)) == 2000);
            if (face != 5)
                CHECK(FirstBuildAfterOpenMs(Mode::Heroic, FaceBomb(Mode::Heroic, face)) == 2000);
            CHECK(FirstBuildAfterOpenMs(Mode::HardMode, FaceBomb(Mode::HardMode, face))
                <= FirstBuildAfterOpenMs(Mode::Heroic, FaceBomb(Mode::Heroic, face)));
        }
        // The slowest plate trip of the GN2 run (2.3 s) beats the heroic Big One's first build; it never beat 2 s.
        CHECK(2300 < FirstBuildAfterOpenMs(Mode::Heroic, BombType::BigOne));

        // E3 on the beat clock: heroic's faces at 10, 25, 40 and 55 s all come before the first Override, and the
        // 10 s face's lockout (30 s then, 20 s since GN2 C3) has run out by then.
        ModeValues const h = ValuesFor(Mode::Heroic);
        CHECK(Tune::kFaceFirstMs + 3 * h.faceEveryMs < h.overrideFirstMs);
        CHECK(Tune::kFaceFirstMs + Tune::kLockedOutMs < h.overrideFirstMs);
        CHECK(Tune::kFaceFirstMs + h.lockedOutMs < h.overrideFirstMs);
        CHECK(NextDue(h.overrideFirstMs, h.overrideEveryMs, h.overrideFirstMs) == 105000);    // then every 45 s

        // C: the keep-away starts at 12 yd (about 2.5 s of walk) and never drops once on; heroic and up only.
        for (Mode const m : { Mode::Heroic, Mode::HardMode })
        {
            CHECK(!BombKeepAwayDue(m, false, 37.f) && !BombKeepAwayDue(m, false, 12.1f));
            CHECK(BombKeepAwayDue(m, false, 12.f) && BombKeepAwayDue(m, false, 3.f));
            CHECK(BombKeepAwayDue(m, true, 30.f));
        }
        // RF7 I2: normal unchanged: the keep-away from the bomb's spawn (37 yd) for the whole walk.
        CHECK(BombKeepAwayDue(Mode::Normal, false, 37.f) && BombKeepAwayDue(Mode::Normal, false, 100.f));
        // A walk from the alcove mouth: heroic registers it only over the last 12 yd, normal at the first step.
        std::uint32_t heroicFrom = 0;
        std::uint32_t normalFrom = 0;
        for (std::uint32_t step = 0; step <= 34; ++step)
        {
            float const yd = 37.f - float(step);
            if (!heroicFrom && BombKeepAwayDue(Mode::Heroic, false, yd))
                heroicFrom = step;
            if (!normalFrom && BombKeepAwayDue(Mode::Normal, false, yd))
                normalFrom = step + 1;
        }
        CHECK(heroicFrom == 25 && normalFrom == 1);

        // A, RF7 I2: the 6 yd ring is detonator-only where a Detonator exists; normal keeps it always.
        CHECK(!MineRingsHotOnDetonate(Mode::Normal));
        CHECK(MineRingsHotOnDetonate(Mode::Heroic) && MineRingsHotOnDetonate(Mode::HardMode));
        std::uint32_t const lead = WalkMs(Tune::kBombKeepAwayFromYd - Tune::kBombReachYd, Tune::kBombSpeedYdPerSec);
        CHECK(lead >= kWarningFloorMs && lead <= 2500);

        // D: the plates pause over the Big One's last 5 s, never before and never after it blew.
        std::uint32_t const stack = 12300;
        CHECK(!BigOnePausesPlates(0, stack) && !BigOnePausesPlates(7299, stack));
        CHECK(BigOnePausesPlates(7300, stack) && BigOnePausesPlates(12299, stack));
        CHECK(!BigOnePausesPlates(12300, stack) && !BigOnePausesPlates(20000, stack));
        CHECK(BigOnePausesPlates(0, 4000));                             // a short walk: the whole walk
        CHECK(Tune::kBigOnePlatePauseMs == 5000);

        // D on a Big One's clock: which plates the bots may take, tick by tick (100 ms), for a 12.3 s walk. Face 2 open
        // all along; face 6 reopened at 9 s, inside the pause (RF7 N2: it stays the bots').
        std::uint32_t botsOffFace2 = 0;
        std::uint32_t botsOffFace6 = 0;
        std::uint64_t pauseFrom = 0;
        bool paused = false;
        for (std::uint64_t age = 0; age <= 14000; age += 100)
        {
            bool const pause = BigOnePausesPlates(age, stack);
            if (pause && !paused)
                pauseFrom = age;
            paused = pause;
            botsOffFace2 += PlateForBots(pause, false, false) ? 0 : 1;
            std::uint64_t const face6Opened = 9000;
            if (age >= face6Opened)
                botsOffFace6 += PlateForBots(pause, true, face6Opened >= pauseFrom) ? 0 : 1;
        }
        CHECK(pauseFrom == 7300);
        CHECK(botsOffFace2 == 50);                                      // 7.3 s to 12.2 s: 5 s of ticks
        CHECK(botsOffFace6 == 0);
        // The Big One's face open before the pause is paused like any other plate.
        CHECK(!PlateForBots(true, true, false) && PlateForBots(false, true, false));
    }

    // GN2 A (user 2026-12-04, every mode): no mine within 7 yd of any plate; a mine at a player on a plate lands on the
    // line to the center, on the room's floor.
    void TestMinesClearOfPlates()
    {
        CHECK(Tune::kMinePlateClearYd == 7.f);
        CHECK(Tune::kMinePlateClearYd >= Tune::kMineTriggerYd + Tune::kPlateTouchYd);
        Vec2 const center = kRoomCenter.XY();
        Arena const room = ArenaFor(BOSS_THERMAPLUGG);
        // the center is already clear: untouched
        CHECK(MineClearOfPlates(center));
        CHECK(DungeonKit::Distance(MineSpotClearOfPlates(center), center) < 0.001f);
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            Point3 const& plate = kPlateSpots[face];
            // the GN2 r10 waves: 0.9 to 5.6 yd from the plate's center, every bearing (the center side and past it)
            for (float const off : { 0.f, 0.9f, 1.7f, 2.2f, 5.6f, 6.9f })
                for (std::uint32_t step = 0; step < 16; ++step)
                {
                    float const a = float(step) * 3.14159265f / 8.f;
                    Vec2 const at{ plate.x + off * std::cos(a), plate.y + off * std::sin(a) };
                    Vec2 const spot = MineSpotClearOfPlates(at);
                    CHECK(MineClearOfPlates(spot));
                    for (Point3 const& other : kPlateSpots)
                        CHECK(DungeonKit::Distance(spot, other.XY()) >= 7.f);
                    CHECK(room.Contains(spot, plate.z));
                    // moved toward the center, by no more than it needs (7 yd from the plate, plus the offset)
                    CHECK(DungeonKit::Distance(spot, center) < DungeonKit::Distance(at, center));
                    CHECK(DungeonKit::Distance(at, spot) <= 7.f + off + 0.05f);
                    // on the line from `at` to the center
                    float const cross = (spot.x - at.x) * (center.y - at.y) - (spot.y - at.y) * (center.x - at.x);
                    CHECK(std::fabs(cross) / std::max(0.001f, DungeonKit::Distance(at, center)) < 0.01f);
                }
            // DIAG's mine 19: 0.9 yd from the plate on the center side ends 7 yd from it, about 18 yd out
            Vec2 const inward{ plate.x + (center.x - plate.x) * 0.9f / kPlateRadiusYd,
                plate.y + (center.y - plate.y) * 0.9f / kPlateRadiusYd };
            Vec2 const spot = MineSpotClearOfPlates(inward);
            CHECK(std::fabs(DungeonKit::Distance(spot, plate.XY()) - 7.f) < 0.05f);
            CHECK(std::fabs(DungeonKit::Distance(spot, center) - (DungeonKit::Distance(center, plate.XY()) - 7.f))
                < 0.1f);
            // well off the Big One's 8 yd stack disc, blast ring and all
            CHECK(DungeonKit::Distance(spot, center) > Tune::kBigOneYd + Tune::kMineBlastYd);
        }
        // the whole floor on a 1 yd grid: every spot on the arena lands clear of every plate and on the arena
        std::uint32_t moved = 0;
        std::uint32_t total = 0;
        for (float x = center.x - 40.f; x <= center.x + 40.f; x += 1.f)
            for (float y = center.y - 40.f; y <= center.y + 40.f; y += 1.f)
            {
                Vec2 const at{ x, y };
                if (!room.Contains(at, kRoomCenter.z))
                    continue;
                ++total;
                Vec2 const spot = MineSpotClearOfPlates(at);
                CHECK(MineClearOfPlates(spot) && room.Contains(spot, kRoomCenter.z));
                if (DungeonKit::Distance(at, spot) > 0.01f)
                    ++moved;
                else
                    CHECK(MineClearOfPlates(at));
            }
        CHECK(total > 3000 && moved > 0 && moved < total / 4);
    }

    // HEROIC-13 B1 (user 2026-12-05): heroic's face timer never opens face 06 (The Big One comes only from the
    // Overrides); normal (face 06 builds Walking Bombs) and the hard mode keep the old pick.
    void TestFaceTimerPick()
    {
        CHECK(kBigOneFace == 5 && FaceBomb(Mode::Heroic, kBigOneFace) == BombType::BigOne);
        CHECK(FaceBomb(Mode::Normal, kBigOneFace) == BombType::Walking);
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            CHECK(FaceTimerMayOpen(Mode::Normal, face));
            CHECK(FaceTimerMayOpen(Mode::HardMode, face));
            CHECK(FaceTimerMayOpen(Mode::Heroic, face) == (face != kBigOneFace));
        }
        auto first = [](std::uint32_t) { return 0u; };
        auto last = [](std::uint32_t n) { return n - 1; };
        FaceMask const none{};
        // every face shut: heroic's pick never lands on 06, whatever the roll; the others may
        for (std::uint32_t roll = 0; roll < 12; ++roll)
        {
            auto fixed = [roll](std::uint32_t n) { return roll % n; };
            std::vector<std::uint32_t> const h = PickClosedFaces(FaceTimerBlocked(Mode::Heroic, none), 1, fixed);
            CHECK(h.size() == 1 && h.front() != kBigOneFace);
            std::vector<std::uint32_t> const n = PickClosedFaces(FaceTimerBlocked(Mode::Normal, none), 1, fixed);
            CHECK(n.size() == 1 && n.front() == roll % kFaceCount);
            std::vector<std::uint32_t> const hm = PickClosedFaces(FaceTimerBlocked(Mode::HardMode, none), 1, fixed);
            CHECK(hm.size() == 1 && hm.front() == roll % kFaceCount);
        }
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::Normal, none), 1, last).front() == kBigOneFace);
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::HardMode, none), 1, last).front() == kBigOneFace);
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::Heroic, none), 1, last).front() == 4);
        // r13's 164.3 s and 194.3 s beats: only face 06 shut. Heroic opens nothing (the beat is skipped, the next one
        // period on); the hard mode still opens it.
        FaceMask onlySix{};
        onlySix.fill(true);
        onlySix[kBigOneFace] = false;
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::Heroic, onlySix), 1, first).empty());
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::HardMode, onlySix), 1, first)
            == std::vector<std::uint32_t>{ kBigOneFace });
        // r13's 116.8 s beat (faces 5 and 6 shut): heroic always picks 5
        FaceMask fiveSix = onlySix;
        fiveSix[4] = false;
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::Heroic, fiveSix), 1, first) == std::vector<std::uint32_t>{ 4 });
        CHECK(PickClosedFaces(FaceTimerBlocked(Mode::Heroic, fiveSix), 1, last) == std::vector<std::uint32_t>{ 4 });
        // the blocked mask keeps the open faces blocked in every mode
        FaceMask const blocked = FaceTimerBlocked(Mode::Normal, fiveSix);
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
            CHECK(blocked[face] == fiveSix[face]);
        // the Override still opens face 06 on heroic (it never asks FaceTimerMayOpen)
        std::vector<std::uint32_t> const all = PickClosedFaces(none, ValuesFor(Mode::Heroic).overrideFaces, first);
        CHECK(all.size() == kFaceCount && all.back() == kBigOneFace);
        // the boss file's timer reads the blocked mask
        std::string const boss = ReadFile(SourceDir() / "boss_thermaplugg_rework.cpp");
        CHECK(boss.find("PickClosedFaces(FaceTimerBlocked(_mode, OpenFaces()), 1, RandBelow)") != std::string::npos);
    }

    // HEROIC-13 D1 (user 2026-12-05, R14 S-2 ruling A): on heroic and the hard mode, every wave, no mine within 11 yd
    // of the room's center (The Big One's Stack point), and still none within 7 yd of a plate; normal unchanged.
    void TestMinesClearOfBigOneDisc()
    {
        CHECK(Tune::kMineBigOneClearYd == 11.f);
        CHECK(Tune::kMineBigOneClearYd == Tune::kBigOneYd + Tune::kMineTriggerYd);
        // the mode alone decides: face 06 shut and no Big One walking still clears the disc on heroic and hard mode
        CHECK(!MinesClearBigOneDisc(Mode::Normal));         // normal builds no Big One
        CHECK(MinesClearBigOneDisc(Mode::Heroic) && MinesClearBigOneDisc(Mode::HardMode));
        // r13's mine 26 (laid 83.0 s, face 06 shut since 66.5 s, no Big One walking, 4.6 yd out): now pushed to 11 yd
        {
            Vec2 const c = kRoomCenter.XY();
            Vec2 const mine26{ c.x + 4.6f, c.y };
            Vec2 const spot = MineSpot(mine26, MinesClearBigOneDisc(Mode::Heroic));
            CHECK(MineClearOfBigOneDisc(spot) && DungeonKit::Distance(spot, c) < 11.05f);
            CHECK(DungeonKit::Distance(MineSpot(mine26, MinesClearBigOneDisc(Mode::Normal)), mine26) < 0.001f);
        }
        Vec2 const center = kRoomCenter.XY();
        Arena const room = ArenaFor(BOSS_THERMAPLUGG);
        // off: exactly the plate rule
        for (Vec2 const at : { center, Vec2{ center.x + 1.8f, center.y }, kPlateSpots[2].XY() })
            CHECK(DungeonKit::Distance(MineSpot(at, false), MineSpotClearOfPlates(at)) < 0.001f);
        // r13's mines 80 (1.8 yd), 26 (4.6 yd), 42 (6.2 yd) and 49 (10.4 yd): straight out to 11 yd, same bearing
        for (float const off : { 0.f, 1.8f, 4.6f, 6.2f, 10.4f, 10.99f })
            for (std::uint32_t step = 0; step < 24; ++step)
            {
                float const a = float(step) * 3.14159265f / 12.f;
                Vec2 const at{ center.x + off * std::cos(a), center.y + off * std::sin(a) };
                Vec2 const spot = MineSpot(at, true);
                CHECK(MineClearOfBigOneDisc(spot) && MineClearOfPlates(spot) && room.Contains(spot, kRoomCenter.z));
                CHECK(DungeonKit::Distance(spot, center) < Tune::kMineBigOneClearYd + 0.05f);
                if (off > 0.f)
                {
                    float const cross = (spot.x - center.x) * (at.y - center.y)
                        - (spot.y - center.y) * (at.x - center.x);
                    float const dot = (spot.x - center.x) * (at.x - center.x)
                        + (spot.y - center.y) * (at.y - center.y);
                    CHECK(std::fabs(cross) / off < 0.01f && dot > 0.f);
                }
            }
        // already clear: untouched
        Vec2 const outside{ center.x + 11.5f, center.y };
        CHECK(DungeonKit::Distance(MineSpot(outside, true), outside) < 0.001f);
        // the whole floor on a 1 yd grid: every spot lands clear of the disc and every plate, on the arena; a spot
        // already clear of both stays put
        std::uint32_t moved = 0;
        std::uint32_t total = 0;
        for (float x = center.x - 40.f; x <= center.x + 40.f; x += 1.f)
            for (float y = center.y - 40.f; y <= center.y + 40.f; y += 1.f)
            {
                Vec2 const at{ x, y };
                if (!room.Contains(at, kRoomCenter.z))
                    continue;
                ++total;
                Vec2 const spot = MineSpot(at, true);
                CHECK(MineClearOfBigOneDisc(spot) && MineClearOfPlates(spot) && room.Contains(spot, kRoomCenter.z));
                if (DungeonKit::Distance(at, spot) > 0.01f)
                    ++moved;
                else
                    CHECK(MineClearOfBigOneDisc(at) && MineClearOfPlates(at));
            }
        CHECK(total > 3000 && moved > 0 && moved < total / 2);
        // R14 N-5: a stacked group (five players within 1 yd at the center, or on one bearing) gets five mines on the
        // ring, each at least 6 yd from the others; a lone pushed mine is not moved along the ring
        CHECK(Tune::kMineRingSpreadYd == 6.f);
        for (float const bearing : { 0.f, 1.3f, 2.9f, 4.4f })
        {
            std::vector<Vec2> laid;
            for (std::uint32_t i = 0; i < 5; ++i)
            {
                float const d = 0.2f * float(i);
                Vec2 const at{ center.x + d * std::cos(bearing + 0.1f * float(i)),
                    center.y + d * std::sin(bearing + 0.1f * float(i)) };
                Vec2 const spot = MineWaveSpot(at, true, laid);
                CHECK(MineClearOfBigOneDisc(spot) && MineClearOfPlates(spot) && room.Contains(spot, kRoomCenter.z));
                CHECK(std::fabs(DungeonKit::Distance(spot, center) - (Tune::kMineBigOneClearYd + 0.01f)) < 0.05f);
                for (Vec2 const& q : laid)
                    CHECK(DungeonKit::Distance(spot, q) >= Tune::kMineRingSpreadYd - 0.01f);
                laid.push_back(spot);
            }
        }
        {
            Vec2 const at{ center.x + 2.f, center.y };
            CHECK(DungeonKit::Distance(MineWaveSpot(at, true, {}), MineSpot(at, true)) < 0.001f);
            // a mine not pushed by the disc stays at the feet even next to another one
            Vec2 const out1{ center.x + 15.f, center.y };
            Vec2 const out2{ center.x + 15.5f, center.y };
            CHECK(DungeonKit::Distance(MineWaveSpot(out2, true, { out1 }), out2) < 0.001f);
            // off (normal): the plate rule only, no spread
            CHECK(DungeonKit::Distance(MineWaveSpot(at, false, { at }), at) < 0.001f);
        }
        // the boss file lays its waves through MineWaveSpot with the mode's rule
        std::string const boss = ReadFile(SourceDir() / "boss_thermaplugg_rework.cpp");
        CHECK(boss.find("MineWaveSpot(feet, clearDisc, waveSpots)") != std::string::npos);
        CHECK(boss.find("bool const clearDisc = MinesClearBigOneDisc(_mode);") != std::string::npos);
    }

    // GN2 E6 (user 2026-12-04): the face timer holds while every living player is Locked Out (normal and heroic), then
    // resumes with the time it had left; the hard mode never holds.
    void TestFaceTimerHold()
    {
        CHECK(!FaceTimerHolds(Mode::Heroic, 5, 4) && FaceTimerHolds(Mode::Heroic, 5, 5));
        CHECK(FaceTimerHolds(Mode::Normal, 5, 5) && !FaceTimerHolds(Mode::Normal, 5, 0));
        CHECK(FaceTimerHolds(Mode::Heroic, 3, 3));                  // two dead: the three living are all out
        CHECK(!FaceTimerHolds(Mode::Heroic, 0, 0));                 // nobody in the room: no hold (he evades)
        CHECK(!FaceTimerHolds(Mode::HardMode, 5, 5) && !FaceTimerHolds(Mode::HardMode, 1, 1));

        // The GN2 r10 heroic pull on the boss's loop (100 ms ticks): the five touch plates at 58.4, 64.5, 65.0, 66.3
        // and 68.5 s and stay Locked Out 30 s (heroic's lockout then). Without the hold the timer opened faces at 70
        // and 85 s with carriers=0; with it, the 70 s face waits for the first player out (88.4 s) plus the 1.5 s it
        // had left. GN2 C3 then cut heroic's lockout to 20 s (replayed below).
        ModeValues const h = ValuesFor(Mode::Heroic);
        std::array<std::uint64_t, 5> const touched{ { 58400, 64500, 65000, 66300, 68500 } };
        auto simulate = [&](Mode mode, std::vector<std::uint64_t>& opened, std::uint32_t lockedOutMs)
        {
            std::uint64_t clock = 0;
            std::uint64_t faceDue = Tune::kFaceFirstMs;
            std::uint64_t held = 0;
            std::uint32_t const diff = 100;
            while (clock < 120000)
            {
                clock += diff;
                std::uint32_t locked = 0;
                for (std::uint64_t const t : touched)
                    locked += clock >= t && clock < t + lockedOutMs ? 1 : 0;
                if (FaceTimerHolds(mode, 5, locked))
                {
                    faceDue += diff;
                    held += diff;
                    CHECK(clock < faceDue);     // the hold never lets a face open
                }
                if (clock >= faceDue)
                {
                    opened.push_back(clock);
                    faceDue = NextDue(faceDue, ValuesFor(mode).faceEveryMs, clock);
                }
            }
            return held;
        };
        std::vector<std::uint64_t> heroic;
        CHECK(simulate(Mode::Heroic, heroic, Tune::kLockedOutMs) == 19900);     // everyone out from 68.5 s to 88.4 s
        CHECK(heroic.size() >= 6);
        CHECK(heroic[0] == 10000 && heroic[1] == 25000 && heroic[2] == 40000 && heroic[3] == 55000);
        CHECK(heroic[4] == 89900);                                  // 1.5 s left at 68.5 s: 88.4 + 1.5 s
        for (std::uint64_t const t : heroic)
            CHECK(t < 68500 || t >= 88400);
        CHECK(heroic[5] == heroic[4] + h.faceEveryMs);
        // GN2 C3: the same touches with heroic's 20 s: everyone out only from 68.5 s to 78.4 s, so the 70 s face
        // opens at 79.9 s (78.4 + the 1.5 s it had left).
        std::vector<std::uint64_t> heroic20;
        CHECK(simulate(Mode::Heroic, heroic20, h.lockedOutMs) == 9900);
        CHECK(heroic20.size() >= 6 && heroic20[4] == 79900 && heroic20[5] == 79900 + h.faceEveryMs);
        for (std::uint64_t const t : heroic20)
            CHECK(t < 68500 || t >= 78400);
        // the hard mode keeps its timer: a face every 12 s straight through the window
        std::vector<std::uint64_t> hard;
        CHECK(simulate(Mode::HardMode, hard, ValuesFor(Mode::HardMode).lockedOutMs) == 0);
        CHECK(hard.size() >= 2 && hard[0] == 10000 && hard[1] == 22000);
        bool hardOpenedInWindow = false;
        for (std::uint64_t const t : hard)
            hardOpenedInWindow = hardOpenedInWindow || (t >= 68500 && t < 88400);
        CHECK(hardOpenedInWindow);

        // GN2 C3, the r12 heroic pull (HEROIC-12 diag): the last plate touches before the second Override (105 s)
        // were at 80.0, 80.8, 86.6, 91.9 and 103.7 s, one per player. At 30 s all five were still Locked Out at
        // 105 s and face 6 opened with nobody to shut it; at heroic's 20 s the first two are free by then.
        std::array<std::uint64_t, 5> const r12{ { 80000, 80800, 86600, 91900, 103700 } };
        auto freeAt = [&r12](std::uint64_t clock, std::uint32_t lockedOutMs)
        {
            std::uint32_t free = 0;
            for (std::uint64_t const t : r12)
                free += clock >= t + lockedOutMs ? 1 : 0;
            return free;
        };
        std::uint64_t const override2 = NextDue(h.overrideFirstMs, h.overrideEveryMs, h.overrideFirstMs);
        CHECK(override2 == 105000);
        CHECK(freeAt(override2, Tune::kLockedOutMs) == 0);
        CHECK(freeAt(override2, h.lockedOutMs) == 2);
        // ...and every one of them is free again within one Override period after his touch (20 s < 45 s).
        CHECK(h.lockedOutMs < h.overrideEveryMs);
    }

    void TestRoom()
    {
        Vec2 const center = kRoomCenter.XY();
        Arena const room = ArenaFor(BOSS_THERMAPLUGG);
        CHECK(room.Contains(kThermapluggSpawn.XY(), kThermapluggSpawn.z));
        CHECK(room.Contains(kConsoleSpot.XY(), kConsoleSpot.z));
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            Vec2 const plate = kPlateSpots[face].XY();
            Vec2 const start = kBombStarts[face].XY();
            Vec2 const faceSpot = kFaceSpots[face].XY();
            // s7 #30 A: 25 yd from the center, in line with the face
            CHECK(std::fabs(DungeonKit::Distance(center, plate) - kPlateRadiusYd) < 0.2f);
            CHECK(AngleGap(BearingDeg(center, plate), BearingDeg(center, faceSpot)) < 1.5f);
            CHECK(AngleGap(BearingDeg(center, faceSpot), kFaceBearingDeg[face]) < 1.5f);
            // s7 #31: the bomb start at the alcove mouth, 37 yd out, in line with the face; the walk stays 8 s (B)
            CHECK(std::fabs(DungeonKit::Distance(center, start) - kBombStartRadiusYd) < 0.3f);
            CHECK(AngleGap(BearingDeg(center, start), BearingDeg(center, faceSpot)) < 1.5f);
            std::uint32_t const walk = WalkMs(DungeonKit::Distance(start, center) - Tune::kBombReachYd,
                Tune::kBombSpeedYdPerSec);
            CHECK(walk >= 7000 && walk <= 8500);
            // every plate and start on his arena, the plates 12 yd inside the bowl wall
            CHECK(room.Contains(plate, kPlateSpots[face].z));
            CHECK(room.Contains(start, kBombStarts[face].z));
        }
        // neighbors 21.6 to 21.8 yd apart (39.2 across the 06-01 gap)
        for (std::uint32_t face = 0; face + 1 < kFaceCount; ++face)
        {
            float const d = DungeonKit::Distance(kPlateSpots[face].XY(), kPlateSpots[face + 1].XY());
            CHECK(d > 21.f && d < 22.5f);
        }
        float const gap = DungeonKit::Distance(kPlateSpots[5].XY(), kPlateSpots[0].XY());
        CHECK(gap > 38.5f && gap < 40.f);
        // The Big One's walk from face 06's mouth at 3 yd/s
        std::uint32_t const bigOne = WalkMs(DungeonKit::Distance(kBombStarts[5].XY(), center),
            Tune::kBigOneSpeedYdPerSec);
        CHECK(bigOne > 11000 && bigOne < 13500);
        // STAGE-R-1-C Minor-2: the Stack resolves at the walk's end and the bomb blows then, never later (the old
        // Stack ran 3 s past the walk and a walk that stopped short blew at 30 s, after the Stack was gone).
        CHECK(BigOneStackMs(bigOne) == bigOne);
        CHECK(BigOneStackMs(400) == GnomereganRework::kWarningFloorMs);
        CHECK(!BigOneBlows(bigOne - 1, BigOneStackMs(bigOne)));
        CHECK(BigOneBlows(bigOne, BigOneStackMs(bigOne)));
        CHECK(BigOneBlows(30000, BigOneStackMs(bigOne)));
        for (std::uint32_t face = 0; face < kFaceCount; ++face)
        {
            std::uint32_t const walk = WalkMs(DungeonKit::Distance(kBombStarts[face].XY(), center),
                Tune::kBigOneSpeedYdPerSec);
            CHECK(BigOneStackMs(walk) == walk);     // every face's walk is over the floor: the Stack is the walk
        }
    }

    void TestClockAndPicks()
    {
        // RB-17: one period on; a late beat never fires again within half a period
        CHECK(NextDue(10000, 20000, 10000) == 30000);
        CHECK(NextDue(10000, 20000, 35000) == 45000);
        CHECK(NextDue(0, 8000, 100) == 8000);

        FaceMask open{ { true, false, true, false, false, true } };
        CHECK(OpenCount(open) == 3);
        auto first = [](std::uint32_t) { return 0u; };
        auto last = [](std::uint32_t n) { return n - 1; };
        std::vector<std::uint32_t> one = PickClosedFaces(open, 1, first);
        CHECK(one.size() == 1 && one[0] == 1);
        one = PickClosedFaces(open, 1, last);
        CHECK(one.size() == 1 && one[0] == 4);
        std::vector<std::uint32_t> const all = PickClosedFaces(open, 0, first);
        CHECK((all == std::vector<std::uint32_t>{ 1, 3, 4 }));
        std::vector<std::uint32_t> const three = PickClosedFaces(open, 3, first);
        CHECK(three.size() == 3);
        std::vector<std::uint32_t> two = PickClosedFaces(open, 2, last);
        CHECK(two.size() == 2 && two[0] == 4 && two[1] == 3);
        FaceMask full{ { true, true, true, true, true, true } };
        CHECK(PickClosedFaces(full, 1, first).empty());
        CHECK(PickClosedFaces(full, 0, first).empty());
        // a bad rand never reads past the list
        auto wild = [](std::uint32_t) { return 99u; };
        CHECK(PickClosedFaces(open, 1, wild).size() == 1);

        CHECK(ChuteMayBuild(8, 7) && !ChuteMayBuild(8, 8) && ChuteMayBuild(0, 500));
        CHECK(MineTargets(3, 5) == 3 && MineTargets(3, 2) == 2 && MineTargets(0, 5) == 5 && MineTargets(0, 0) == 0);
        CHECK(PlateTakes(true, false) && !PlateTakes(false, false) && !PlateTakes(true, true));
    }

    void TestBlasts()
    {
        Vec2 const c{ -531.f, 670.f };
        CHECK(InBlast(c, -325.f, { -531.f, 678.f }, -325.f, 8.f, 6.f));
        CHECK(!InBlast(c, -325.f, { -531.f, 678.5f }, -325.f, 8.f, 6.f));
        CHECK(!InBlast(c, -325.f, { -531.f, 671.f }, -318.f, 8.f, 6.f));

        // The Big One: split evenly among those inside, the whole blast on everyone when nobody is
        CHECK(BigOneSharePct(1, 100.f) == 100.f);
        CHECK(BigOneSharePct(4, 100.f) == 25.f);
        CHECK(BigOneSharePct(5, 100.f) == 20.f);
        CHECK(BigOneSharePct(0, 100.f) == 100.f);

        CHECK(WalkMs(37.f, 4.6f) == 8043);
        CHECK(WalkMs(10.f, 0.f) == 0);

        CHECK(CombinedFactor({}) == 1.f);
        CHECK(std::fabs(CombinedFactor({ 1.03f, 1.1f }) - 1.133f) < 0.001f);
        CHECK(CombinedFactor({ -1.f, 2.f }) == 0.f);
    }

    void TestThresholds()
    {
        ThresholdLatch latch;
        latch.Arm({ 30.f, 90.f, 60.f, 75.f, 45.f });
        CHECK(latch.Left() == 5);
        CHECK(latch.Crossed(95.f).empty());
        std::vector<float> got = latch.Crossed(90.f);
        CHECK(got.size() == 1 && got[0] == 90.f);
        CHECK(latch.Crossed(89.f).empty());
        got = latch.Crossed(44.f);      // a big hit crosses three at once, highest first
        CHECK(got.size() == 3 && got[0] == 75.f && got[1] == 60.f && got[2] == 45.f);
        CHECK(latch.Crossed(80.f).empty());     // a heal never re-fires one
        got = latch.Crossed(0.f);
        CHECK(got.size() == 1 && got[0] == 30.f);
        CHECK(latch.Left() == 0);
        latch.Arm({ 50.f });
        latch.Clear();
        CHECK(latch.Crossed(0.f).empty());
    }

    void TestTags()
    {
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& t : kDrillTags)
        {
            tags.insert(t.tag);
            names.insert(t.name);
            CHECK(t.tag >= 70 && t.tag < kFirstPackageTag);
        }
        // G1's block (STAGE-G1-REPORT "Bars"): 70 Stack, 71 Soak, 72-73 Zone, 74 RunOut, 75-76 Zone, 77 Soak
        CHECK(TAG_MT_BIG_ONE == 70 && TAG_MT_PLATE == 71 && TAG_MT_BOMB_RING == 72 && TAG_MT_BOMB_BLAST == 73);
        CHECK(TAG_MT_BOMB_RUN == 74 && TAG_MT_MINE == 75 && TAG_MT_MINE_RING == 76 && TAG_MT_DETONATOR == 77);
        CHECK(kFirstPackageTag == 80);
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        CHECK(kFirstPackageTextGroup == 9 && EMOTE_MT_DETONATOR == 8 && SAY_MT_KILL == 3);
    }

    void TestBossFile()
    {
        std::string const boss = ReadFile(SourceDir() / "boss_thermaplugg_rework.cpp");
        std::string const fight = ReadFile(SourceDir() / "ThermapluggFight.h");
        CHECK(!boss.empty() && !fight.empty());
        for (char const* name : { "boss_thermaplugg_rework", "npc_gnomer_walking_bomb",
                "npc_gnomer_thermaplugg_stalker" })
            CHECK(boss.find(std::string("RegisterDungeonReworkCreatureAI(") + name + ",") != std::string::npos);
        // the hard mode registry is defined here, once
        for (char const* fn : { "void RegisterThermapluggHardMode(", "CreateThermapluggHardModes(ThermapluggFight&",
                "ThermapluggFight* FindThermapluggFight(Map* map)" })
            CHECK(boss.find(fn) != std::string::npos);
        // the verdict before OnEngage, OnEnd first in the cleanup (ThermapluggFight.h's hook order)
        std::size_t const verdict = boss.find("instance->SetData(DATA_HARD_MODE_VERDICT");
        std::size_t const engage = boss.find("package->OnEngage(*this)");
        CHECK(verdict != std::string::npos && engage != std::string::npos && verdict < engage);
        std::size_t const cleanup = boss.find("void Cleanup(bool won)");
        std::size_t const onEnd = boss.find("package->OnEnd(*this, won)");
        std::size_t const despawn = boss.find("summons.DespawnAll()", cleanup);
        CHECK(cleanup != std::string::npos && onEnd > cleanup && despawn > onEnd);
        // GN2: the mines' blast ring is detonator-only, the bar heats and cools it, the first Override is its own
        // value, the Big One's first build is per type, and the plates pause
        CHECK(boss.find("spec.blastHotOnDetonate = MineRingsHotOnDetonate(_mode)") != std::string::npos);
        CHECK(boss.find("_mines.HeatBlastRings(me") != std::string::npos);
        CHECK(boss.find("_mines.CoolBlastRings(me)") != std::string::npos);
        CHECK(boss.find("_overrideDueMs = v.overrideFirstMs") != std::string::npos);
        CHECK(boss.find("FirstBuildAfterOpenMs(_mode, FaceBomb(_mode, face))") != std::string::npos);
        // rule 32: no victimless MoveChase on a bomb; no gear bomb entry
        CHECK(boss.find("->MoveChase(") == std::string::npos);
        CHECK(boss.find("301100") == std::string::npos);
        // every hook the header promises
        for (char const* hook : { "OnEngage", "OnUpdate", "HealthThresholds", "OnHealthPct", "OnFaceOpened",
                "OnFaceShut", "OnPlateTouched", "OnBombSpawned", "OnBombGone", "OnPlayersHit", "DamageFactor",
                "OnEnd", "DescribeExtra", "AdoptBomb", "OpenFace", "PlateAnchor" })
        {
            CHECK(fight.find(hook) != std::string::npos);
            CHECK(boss.find(hook) != std::string::npos);
        }
    }

    void TestBombTargetSpread()
    {
        // HEROIC-15 A: an unmarked player is always picked while one remains; all marked falls back to everyone.
        std::uint32_t calls = 0;
        auto first = [&calls](std::uint32_t) { ++calls; return 0u; };
        auto last = [](std::uint32_t n) { return n - 1; };
        CHECK(PickUnmarkedIndex({ true, false, true, false, true }, first) == 1);
        CHECK(PickUnmarkedIndex({ true, false, true, false, true }, last) == 3);
        CHECK(PickUnmarkedIndex({ false, true }, last) == 0);
        CHECK(PickUnmarkedIndex({ true, true, true }, last) == 2);
        CHECK(PickUnmarkedIndex({ true, true, true }, first) == 0);
        CHECK(PickUnmarkedIndex({ false }, first) == 0);
        CHECK(calls == 3);
        for (std::uint32_t r = 0; r < 5; ++r)
        {
            auto fixed = [r](std::uint32_t) { return r; };
            CHECK(PickUnmarkedIndex({ true, true, false, true, true }, fixed) == 2);
        }
    }
}

int main()
{
    TestSlice();
    TestFacesAndBombs();
    TestModeValues();
    TestHeroicPass2();
    TestMinesClearOfPlates();
    TestFaceTimerHold();
    TestFaceTimerPick();
    TestBombTargetSpread();
    TestMinesClearOfBigOneDisc();
    TestRoom();
    TestClockAndPicks();
    TestBlasts();
    TestThresholds();
    TestTags();
    TestBossFile();
    return Report("gnomer_thermaplugg_test");
}
