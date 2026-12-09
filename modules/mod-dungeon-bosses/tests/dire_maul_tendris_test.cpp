// Host tests for TendrisLogic.h (Dire Maul D5, Tendris Warpwood 11489): the spell slice, creatures, texts and the
// West drill tags (510-516); the tuning against the Build spec (docs/dungeons/dire-maul-2-west.md TW1-TW7) and the
// handoff's digest; the hall (the ramp's notch cut out, the planters kept clear); the bed sizes and their technical
// ceilings; the bed centers and Sapling spots (fallbacks valid, random picks valid); the growth scale; the Trample's
// reach; the Vines cadence; the pull spot; the heroic seed spots; the rule 18 numbers; the file pins (NoAssist in
// all three UpdateAIs, the slot, the arena guard, rule 47, the registrations, no cooldown API).
#include "../src/DireMaul/TendrisLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulTendris;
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

    // A deterministic [0, 1) walk (a linear congruential generator).
    struct Walk
    {
        std::uint32_t state = 12345u;

        float operator()()
        {
            state = state * 1103515245u + 12345u;
            return float((state >> 8) & 0xFFFFu) / 65536.f;
        }
    };

    void TestIds()
    {
        CHECK(kSpellsTendris.first == 217600 && kSpellsTendris.last == 217659);
        CHECK(SPELL_TRAMPLE_CAST == 217600);
        CHECK(SPELL_SEED_BURST == 217600 + kSpellsUsed - 1);
        CHECK(SPELL_SEED_BURST <= kSpellsTendris.last);
        CHECK(NPC_SAPLING == 301655 && NPC_PROTECTOR == 301656 && NPC_SEED == 301657);
        CHECK(DireMaulRework::NPC_TENDRIS == 11489);
        CHECK(YELL_AGGRO == 0 && EMOTE_BED == 1 && EMOTE_GROWS == 2 && YELL_VINES == 3 && YELL_DEATH == 4);
        CHECK(kTagBedPark == 510 && kTagTrample == 511 && kTagEntangle == 512 && kTagProtTrample == 513);
        CHECK(kTagSeed == 514 && kTagVines == 515 && kTagBedMarker == 516);
        CHECK(DireMaulRework::BOSS_TENDRIS == 4);
    }

    void TestTuning()
    {
        using namespace Tune;
        CHECK(kBossHealth(false) == 180000 && kBossHealth(true) == 300000);
        CHECK(kSaplingHealth(false) == 3000 && kSaplingHealth(true) == 5000);
        CHECK(kProtectorHealth(false) == 25000 && kProtectorHealth(true) == 45000);
        CHECK(kBedFirstMs == 0 && kBedEveryMs == 20000);     // normal; heroic beds follow the Trample (R19 B)
        CHECK(kBedMarkerMs == 2000 && kBedSaplings == 3 && Near(kBedRadiusYd, 6.f) && Near(kBedGrowthYd, 1.5f));
        CHECK(Near(kBedRingMinYd, 15.f) && Near(kBedRingMaxYd, 25.f));
        CHECK(kGrowMs(false) == 15000 && kGrowMs(true) == 12000);
        CHECK(kTrampleFirstMs == 8000 && kTrampleEveryMs == 12000 && kTrampleCastMs == 3000);
        CHECK(Near(kTrampleRadiusYd, 12.f) && Near(kTramplePct(false), 60.f) && Near(kTramplePct(true), 90.f));
        CHECK(kVinesCastMs == 2000 && Near(kVinesRadiusYd, 15.f) && kVinesRootMs == 3000);
        CHECK(Near(kVinesPct(false), 30.f) && Near(kVinesPct(true), 50.f) && kVinesEveryTramples == 2);
        CHECK(kEntangleFirstMs == 10000 && kEntangleEveryMs == 15000 && kEntangleWarnMs == 2000);
        CHECK(kEntangleTargets == 2 && Near(kEntangleRadiusYd, 4.f));
        CHECK(Near(kEntanglePct(false), 50.f) && Near(kEntanglePct(true), 70.f));
        CHECK(Near(kSeedThrowYd, 15.f) && kSeedDwellMs == 2000 && kSeedLifeMs == 10000 && Near(kSeedBurstPct, 15.f));
        CHECK(kProtTrampleEveryMs == 10000 && kProtTrampleCastMs == 2000 && Near(kProtTrampleRadiusYd, 8.f));
        CHECK(Near(kProtTramplePct(false), 40.f) && Near(kProtTramplePct(true), 60.f));
        CHECK(kHeroicDamageTakenPct == 90 && kRetryMs == 1000);
        // Every warning at or over the 1.5 s floor.
        CHECK(kBedMarkerMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kTrampleCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kVinesCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kEntangleWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kProtTrampleCastMs >= DireMaulRework::kWarningFloorMs);
        // A seed lands outside his Trample; the Park sits inside the bed.
        CHECK(kSeedMinFromBossYd > kTrampleRadiusYd);
        CHECK(kParkRadiusYd <= kBedRadiusYd);
        // A Protector's Trample is smaller than his.
        CHECK(kProtTrampleRadiusYd < kTrampleRadiusYd);
    }

    void TestRoom()
    {
        CHECK(InRoom(PlaneOf(kSpawn)));
        CHECK(InRoomBand(PlaneOf(kSpawn), kSpawn.z));
        CHECK(!InRoomBand(PlaneOf(kSpawn), kSpawn.z + 19.f));     // the z -4 level above the ramp
        CHECK(!InRoom({ 14.f, 430.f }));                           // the ramp's notch
        CHECK(!InRoom({ 14.f, 447.f }));
        CHECK(InRoom({ 14.f, 452.f }));                            // just past the notch's lip
        CHECK(InRoom({ -30.f, 430.f }));                           // the south-west wing beside the notch
        CHECK(InRoom({ 55.f, 425.f }));                            // the south-east wing
        CHECK(InRoom({ -40.f, 496.f }));                           // the door corner (north-west)
        CHECK(!InRoom({ 70.f, 470.f }) && !InRoom({ -43.f, 470.f }) && !InRoom({ 10.f, 499.f }));
        CHECK(NearPlanter({ 50.8f, 443.6f }) && NearPlanter({ -25.4f, 443.4f }));
        CHECK(!OnFloor({ 50.8f, 443.6f }, 0.f));
        CHECK(TendrisArena().Contains(PlaneOf(kSpawn), kSpawn.z));
        CHECK(!TendrisArena().Contains({ 14.f, 430.f }, kSpawn.z));
    }

    void TestBedSizes()
    {
        BedSize const normal = BedSizeOf(false, 9);
        CHECK(normal.saplings == 3 && Near(normal.radius, 6.f) && !normal.ceilingHit);
        BedSize const first = BedSizeOf(true, 0);
        CHECK(first.saplings == 3 && Near(first.radius, 6.f) && !first.ceilingHit);
        BedSize const fourth = BedSizeOf(true, 3);
        CHECK(fourth.saplings == 6 && Near(fourth.radius, 6.f) && !fourth.ceilingHit);
        // R23 A: the heroic bed stays 6 yd (no log), so a landing anywhere in the 6 yd tank spot covers it; the Sapling
        // count grows to its ceiling (24) at the 22nd bed.
        CHECK(Tune::kBedRadiusCapYd + Tune::kParkRadiusYd <= Tune::kTrampleRadiusYd);
        CHECK(Near(BedSizeOf(true, 4).radius, 6.f) && Near(BedSizeOf(true, 10).radius, 6.f));
        CHECK(BedSizeOf(true, 10).saplings == 13 && !BedSizeOf(true, 20).ceilingHit);
        CHECK(BedSizeOf(true, 21).saplings == Tune::kBedSaplingsCeiling && BedSizeOf(true, 21).ceilingHit);
        CHECK(BedSizeOf(true, 25).saplings == Tune::kBedSaplingsCeiling);
        CHECK(BedSizeOf(true, 1000000).saplings == Tune::kBedSaplingsCeiling);
        CHECK(Near(BedSizeOf(true, 1000000).radius, Tune::kBedRadiusCapYd));
    }

    void TestBeds()
    {
        for (Vec2 const& f : kBedFallbacks)
            CHECK(OnFloor(f, Tune::kBedRadiusYd));
        // From the spawn and from a spread of boss spots on floor, every pick is on floor with its clearance.
        Walk walk;
        std::vector<Vec2> bosses{ PlaneOf(kSpawn) };
        for (float x = -40.f; x <= 68.f; x += 9.f)
            for (float y = 417.f; y <= 497.f; y += 8.f)
                if (OnFloor({ x, y }, 1.f))
                    bosses.push_back({ x, y });
        std::size_t whole = 0;
        std::size_t picks = 0;
        for (Vec2 const& boss : bosses)
            for (std::uint32_t index : { 0u, 4u, 12u, 21u })
            {
                BedSize const size = BedSizeOf(true, index);
                BedCenter const c = PickBedCenter(walk, boss, size.radius);
                ++picks;
                switch (c.pick)
                {
                    case BedPick::Whole:
                        ++whole;
                        CHECK(OnFloor(c.at, size.radius));
                        CHECK(Distance(c.at, boss) >= Tune::kBedRingMinYd - 0.01f);
                        CHECK(Distance(c.at, boss) <= Tune::kBedRingMaxYd + 0.01f);
                        break;
                    case BedPick::Narrowed:
                        CHECK(OnFloor(c.at, Tune::kBedRadiusYd));
                        CHECK(Distance(c.at, boss) <= Tune::kBedRingMaxYd + 0.01f);
                        break;
                    case BedPick::Widened:
                        CHECK(OnFloor(c.at, Tune::kBedRadiusYd));
                        break;
                    case BedPick::Fallback:
                        CHECK(OnFloor(c.at, Tune::kBedRadiusYd));
                        break;
                }
                // The Saplings stand on floor.
                for (Vec2 const& s : SaplingSpots(walk, c.at, size.radius, size.saplings))
                    CHECK(OnFloor(s, Tune::kSaplingEdgeYd) || (s.x == c.at.x && s.y == c.at.y));
                CHECK(SaplingSpots(walk, c.at, size.radius, size.saplings).size() == size.saplings);
            }
        CHECK(picks > 50 && whole * 2 > picks);     // the normal case is a whole bed on the ring
        // A normal bed from the spawn: three spaced Saplings within 6 yd of the center.
        BedCenter const c = PickBedCenter(walk, PlaneOf(kSpawn), Tune::kBedRadiusYd);
        CHECK(c.pick == BedPick::Whole);
        std::vector<Vec2> const spots = SaplingSpots(walk, c.at, Tune::kBedRadiusYd, 3);
        CHECK(spots.size() == 3);
        for (std::size_t i = 0; i < spots.size(); ++i)
        {
            CHECK(Distance(spots[i], c.at) <= Tune::kBedRadiusYd + 0.01f);
            for (std::size_t j = i + 1; j < spots.size(); ++j)
                CHECK(Distance(spots[i], spots[j]) >= Tune::kSaplingSpacingYd);
        }
        // The names exist (the log prints them).
        CHECK(std::string(BedPickName(BedPick::Fallback)) == "fallback");
    }

    void TestGrowth()
    {
        CHECK(Near(SaplingScale(0, 15000), 0.4f));
        CHECK(Near(SaplingScale(999, 15000), 0.4f));            // whole steps only
        CHECK(Near(SaplingScale(7500, 15000), 0.68f));          // 7 s of 15: 0.4 + 0.6 * 7 / 15
        CHECK(Near(SaplingScale(15000, 15000), 1.f));
        CHECK(Near(SaplingScale(12000, 12000), 1.f));
        CHECK(Near(SaplingScale(500, 0), 1.f));
        CHECK(SaplingScale(14999, 15000) < 1.f);
    }

    void TestTrample()
    {
        Vec2 const boss{ 10.f, 470.f };
        CHECK(InTrample(boss, { 22.f, 470.f }));
        CHECK(!InTrample(boss, { 22.1f, 470.f }));
        CHECK(!VinesBefore(0) && !VinesBefore(1) && VinesBefore(2) && !VinesBefore(3) && VinesBefore(4));
        CHECK(VinesStartFor(20000) == 16000 && VinesStartFor(3000) == 0);
        // The Vines window (start to the Trample's due) holds the 2 s bar.
        CHECK(20000 - VinesStartFor(20000) >= Tune::kVinesCastMs);
        // NextDue: on time keeps the cadence; late never starves.
        CHECK(NextDue(8000, 12000, 8000) == 20000);
        CHECK(NextDue(8000, 12000, 30000) == 36000);
    }

    // R19 B (user 2026-12-08, CLEAR1): a heroic bed is laid as each Trample lands, so the tank has a whole Trample
    // cycle to park him on it, and the next Trample lands before that bed hardens; normal keeps its 20 s timer.
    void TestBedPhase()
    {
        using namespace Tune;
        CHECK(BedFollowsTrample(true) && !BedFollowsTrample(false));
        CHECK(NextBedDue(false, 0, 0) == 20000 && NextBedDue(false, 20000, 26000) == 40000);
        CHECK(NextBedDue(true, 0, 0) == kNoBedDue && NextBedDue(true, 11000, 11000) == kNoBedDue);
        // The pull's bed hardens after the first Trample lands.
        CHECK(kBedFirstMs + kBedMarkerMs + kGrowMs(true) > kTrampleFirstMs + kTrampleCastMs);
        for (std::uint64_t k = 0; k < 20; ++k)
        {
            std::uint64_t const landAt = kTrampleFirstMs + kTrampleCastMs + k * kTrampleEveryMs;
            std::uint64_t const nextBar = landAt + kTrampleEveryMs - kTrampleCastMs;
            std::uint64_t const nextLand = landAt + kTrampleEveryMs;
            // The tank's Park window: from the bed to the next bar, 9 s (7 s when a landed Vines starts it early).
            CHECK(nextBar - landAt == 9000);
            CHECK(nextBar - landAt - (kVinesLeadMs - kVinesCastMs) >= 7000);
            // The bed's Saplings break out and stand inside the next Trample's window, then harden 2 s after it.
            CHECK(landAt + kBedMarkerMs < nextBar);
            CHECK(landAt + kBedMarkerMs + kGrowMs(true) == nextLand + 2000);
        }
    }

    void TestPull()
    {
        Vec2 const boss = PlaneOf(kSpawn);
        Vec2 const spot = PullSpot(boss, { boss.x + 20.f, boss.y });
        CHECK(Near(Distance(spot, boss), Tune::kPullStandYd, 0.05f));
        CHECK(spot.x > boss.x);
        CHECK(OnFloor(spot, 1.f));
        // On top of him: his own spot.
        Vec2 const same = PullSpot(boss, boss);
        CHECK(same.x == boss.x && same.y == boss.y);
        // Against a wall: never off the floor.
        Vec2 const corner{ -41.f, 497.f };
        Vec2 const out = PullSpot(corner, { -50.f, 505.f });
        CHECK(InRoom(out));
        // From anywhere on floor the pull lands on floor (or on him).
        for (float x = -40.f; x <= 68.f; x += 6.f)
            for (float y = 417.f; y <= 497.f; y += 6.f)
                if (OnFloor({ x, y }, 1.f))
                    for (float a = 0.f; a < 6.28f; a += 0.7f)
                    {
                        Vec2 const p = PullSpot({ x, y }, DungeonKit::Advance({ x, y }, a, 10.f));
                        CHECK(OnFloor(p, 1.f) || (p.x == x && p.y == y));
                    }
    }

    void TestSeeds()
    {
        Walk walk;
        std::size_t picks = 0;
        std::size_t straight = 0;
        std::size_t none = 0;
        for (float x = -38.f; x <= 66.f; x += 8.f)
            for (float y = 419.f; y <= 495.f; y += 8.f)
            {
                Vec2 const boss{ x, y };
                if (!OnFloor(boss, 1.f))
                    continue;
                for (float a = 0.f; a < 6.28f; a += 1.1f)
                {
                    Vec2 const sapling = DungeonKit::Advance(boss, a, 8.f);
                    if (!OnFloor(sapling, 1.f))
                        continue;
                    SeedSpot const s = PickSeedSpot(walk, boss, sapling);
                    ++picks;
                    if (s.pick == SeedPick::None)
                    {
                        ++none;
                        continue;
                    }
                    if (s.pick == SeedPick::Straight)
                        ++straight;
                    CHECK(SeedSpotValid(boss, s.at));
                    CHECK(Distance(s.at, boss) >= Tune::kSeedMinFromBossYd);
                }
            }
        CHECK(picks > 100);
        CHECK(none == 0);
        CHECK(straight > 0);
        // A straight throw: 15 yd out from him through the Sapling.
        Vec2 const boss = PlaneOf(kSpawn);
        Vec2 const sapling{ boss.x, boss.y - 5.f };
        SeedSpot const s = PickSeedSpot(walk, boss, sapling);
        CHECK(s.pick == SeedPick::Straight || s.pick == SeedPick::Nearer || s.pick == SeedPick::Turned);
        CHECK(std::string(SeedPickName(SeedPick::None)) == "none");
    }

    void TestRule18()
    {
        // A Sapling by hand (about 700 add DPS from three bot DPS): 4.3 s, inside its 15 s (heroic 12 s) growth.
        CHECK(SecondsToKill(Tune::kSaplingHealth(false), 700.f) < Tune::kGrowMs(false) / 1000.f);
        // R1 B: a whole normal bed by hand at 700 DPS takes 12.9 s, inside its 15 s growth with about 15% to spare;
        // a human group at 1,500 per DPS clears it in 2 s.
        float const bedBots = SecondsToKill(Tune::kSaplingHealth(false) * Tune::kBedSaplings, 700.f);
        CHECK(bedBots * 1.15f <= Tune::kGrowMs(false) / 1000.f);
        CHECK(SecondsToKill(Tune::kSaplingHealth(false) * Tune::kBedSaplings, 4500.f) < 4.f);
        CHECK(Tune::kSaplingHealth(true) > Tune::kSaplingHealth(false));
        // A Protector at 700 add DPS: about 36 s normal, 64 s heroic.
        CHECK(SecondsToKill(Tune::kProtectorHealth(false), 700.f) > 30.f);
        CHECK(SecondsToKill(Tune::kProtectorHealth(true), 700.f) > 60.f);
        // A heroic Sapling takes 90% less: 50,000 effective by hand. One falls to a full human group in about 11 s,
        // but a heroic bed (3 or more) does not inside its 12 s growth: only his Trample clears a bed (No Other Tool).
        std::uint32_t const effective = Tune::kSaplingHealth(true) * 100 / (100 - Tune::kHeroicDamageTakenPct);
        CHECK(effective == 50000);
        CHECK(SecondsToKill(effective * BedSizeOf(true, 0).saplings, 4500.f) > Tune::kGrowMs(true) / 1000.f);
        CHECK(SecondsToKill(effective, 700.f) > Tune::kGrowMs(true) / 1000.f);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_tendris_warpwood_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_TENDRIS)"));
        CHECK(Contains(boss, "TendrisArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                   // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_tendris_warpwood_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"tendris\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_tendris_warpwood_rework"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_warpwood_sapling"));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_warpwood_protector"));
        // NoAssist first in all three UpdateAIs (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 3);
        // F39: the tank's Park is canceled when a Trample starts; F40: the seeds never take the tank.
        CHECK(Contains(boss, "ref.Park(me).NoTelegraph().Eligible(tankOnly)"));
        CHECK(Contains(boss, "spec.who.roles = BossMechanics::Role::Healer | BossMechanics::Role::Damage;"));
        // R19 B: heroic beds wait on a Trample landing, which lays the next one and parks the tank on it.
        CHECK(Contains(boss, "_bedDue = NextBedDue(_heroic, _bedDue, _clockMs);"));
        std::size_t const land = boss.find("void LandTrample()");
        std::size_t const vines = boss.find("void StartVines(");
        CHECK(land != std::string::npos && vines != std::string::npos);
        std::string const landBody = boss.substr(land, vines - land);
        CHECK(Contains(landBody, "if (BedFollowsTrample(_heroic))"));
        CHECK(Contains(landBody, "UpdateBed();"));
        CHECK(Contains(landBody, "if (!_park && NewestBedLives())"));
        // The upstream cooldown APIs are not used.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown", "ProhibitSpellSchool",
                 "GetSpellCooldownMap" })
            CHECK(!Contains(boss, api));
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_tendris_warpwood_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestRoom();
    TestBedSizes();
    TestBeds();
    TestGrowth();
    TestTrample();
    TestBedPhase();
    TestPull();
    TestSeeds();
    TestRule18();
    TestFilePins();
    return Report("dire_maul_tendris_test");
}
