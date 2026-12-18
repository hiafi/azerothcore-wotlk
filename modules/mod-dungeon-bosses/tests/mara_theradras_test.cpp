// Host tests for TheradrasLogic.h and boss_princess_theradras_rework.cpp (D9, Princess Theradras; WP-S0's stub checks
// kept): the spell slice, the tag block (G1's numbers 1360-1369) and the creature slice, the entry and the key, the
// health against the HealthModifier, the bond ring (section 10 #24 B) on the dry platform (NAVMESH 5.9), the Tune and
// Numbers pins against the build spec (the Empowered table), the hard mode at least the heroic (rule 136), the pure
// rules (cracking, the last bond, the named bond, the carriers' goals, the columns, marks, Grief and its clock, the
// Gaze's hold, the throw cut), the rule 20 bond timelines on the Boulder clock, and the source rules (NoAssist before
// UpdateVictim in the boss, the bond and the devil; the arena guard; the registrations; the hard mode hooks; the kit's
// BarLatch, FollowThenLand, PreferUnit, Roamers and floor filter; the cleanup).
#include "../src/Maraudon/TheradrasLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Theradras;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    std::string HeaderText()
    {
        return ReadFile(SourceDir() / "TheradrasLogic.h");
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // The text of one member function: from `head` to the next line that starts a sibling at the same indent.
    std::string Body(std::string const& text, std::string const& head)
    {
        std::size_t const start = text.find(head);
        if (start == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", start);
        return text.substr(start, end == std::string::npos ? std::string::npos : end - start);
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222830 && kSpellSlice.last == 222909);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1360 && kTagBlock.last == 1379);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302092 && kCreatureSlice.last == 302099);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_THERADRAS && kSlot == 7);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12201);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior48) * double(R::HealthModifier::kTheradras) - 1e-6);
        CHECK(built >= double(R::Health::kTheradras.normal));
        CHECK(built <= double(R::Health::kTheradras.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kTheradras.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kTheradras.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestIds()
    {
        CHECK(SPELL_BOULDER_MARK == 222830);
        CHECK(SPELL_STUMP_HIT == 222855);
        CHECK(kSpellsUsed == 26);
        CHECK(NPC_BOND_STONE == 302092 && NPC_BOND_DUST == 302093 && NPC_BOND_SIGHT == 302094);
        CHECK(NPC_DUST_DEVIL == 302095);
        CHECK(kCreatureSlice.Contains(NPC_DUST_DEVIL));
        CHECK(BondEntry(Bond::Stone) == NPC_BOND_STONE && BondEntry(Bond::Dust) == NPC_BOND_DUST
            && BondEntry(Bond::Sight) == NPC_BOND_SIGHT);
        CHECK(GO_REMAINS == 301600);
        // G1-TAGS-READY.txt row 9 (FINAL): the same number for the same mechanic.
        CHECK(TAG_BOULDER == 1360 && TAG_BOULDER_JUDGE == 1361 && TAG_BOND_FOOT == 1362 && TAG_DUST_FIELD == 1363);
        CHECK(TAG_GAZE == 1364 && TAG_DUST_DEVIL == 1365 && TAG_CRUST == 1366 && TAG_CRUST_BURST == 1367);
        CHECK(TAG_STUMP_GAZE == 1368 && TAG_GRIEF == 1369);
        CHECK(kTagBlock.Contains(TAG_BAR_DUST) && kTagBlock.Contains(TAG_BAR_GAZE)
            && kTagBlock.Contains(TAG_BAR_SPARE));
        // Text groups 0-6 are D9's, 10-19 D9H's.
        CHECK(EMOTE_CRUST < kTextGroupHardModeFirst && kTextGroupHardModeLast == 19);
        // The visual picks (VR; _visuals.py TH_*).
        CHECK(kVisualBoulder == 94186 && kVisualMark == 94185 && kVisualField == 94187 && kVisualGaze == 94190);
        CHECK(kVisualDevil == 94188 && kVisualCrust == 94189 && kVisualStoneskin == 90956);
        CHECK(kVisualChains == 90704 && kVisualGrief == 90554 && kVisualBreak == 9731);
        CHECK(kVisualPillarDisplay == 90420 && kVisualStumpDisplay == 90421 && kVisualRemainsDisplay == 3171);
        CHECK(kVisualGaze != 247 && kVisualBoulder != 1506 && kVisualField != 6259);     // never the donors
    }

    void TestBondRing()
    {
        // Section 10 #24 B: 20 yd from the Remains at bearings 0, 120, 240.
        for (Bond b : kBondOrder)
        {
            float const rad = kBondBearingDeg[Index(b)] * DungeonKit::kPi / 180.f;
            Vec2 const want = DungeonKit::Advance(R::kRemains.XY(), rad, kBondRingYd);
            Vec2 const spot = BondSpot(b);
            CHECK(Near(spot.x, want.x) && Near(spot.y, want.y));
            CHECK(Near(DungeonKit::Distance(spot, R::kRemains.XY()), 20.f));
            // On the dry platform (NAVMESH 5.9: 18.8 yd from the dry edge) and inside her room.
            CHECK(PlatformArena().Contains(spot, R::kRemains.z));
            CHECK(R::TheradrasArena().Contains(spot, R::kRemains.z));
            std::uint32_t const step = std::uint32_t(std::lround(kBondBearingDeg[Index(b)] / 15.f)) % kPlatformSteps;
            CHECK(kDryEdgeYd[step] - kBondRingYd >= 18.f);
        }
        // Her stock spawn and the Remains stand on the platform.
        CHECK(PlatformArena().Contains(R::kTheradrasSpawn.XY(), R::kTheradrasSpawn.z));
        CHECK(PlatformArena().Contains(R::kRemains.XY(), R::kRemains.z));
        // The platform polygon: 24 points inside her room; about 6,500 sq yd (the spec: 5,939 or more).
        std::vector<Vec2> const poly = PlatformPolygon();
        CHECK(poly.size() == kPlatformSteps);
        double area = 0.0;
        for (std::size_t i = 0; i < poly.size(); ++i)
        {
            Vec2 const a = poly[i];
            Vec2 const b = poly[(i + 1) % poly.size()];
            area += double(a.x) * double(b.y) - double(b.x) * double(a.y);
            CHECK(R::TheradrasArena().Contains(a, R::kRemains.z));
        }
        area = std::fabs(area) / 2.0;
        CHECK(area >= 5939.0 && area <= 7000.0);
        // Three Boulder circles and the bond ring fit (S:1692-1694).
        CHECK(3.0 * DungeonKit::kPi * Tune::kBoulderYd * Tune::kBoulderYd < 400.0);
    }

    void TestTune()
    {
        CHECK(Tune::kBoulderFirstMs == 8000 && Tune::kBoulderEveryMs == 12000);
        CHECK(Tune::kBoulderCarryMs == 4000 && Tune::kBoulderFallMs == 1500 && Tune::kBoulderYd == 6.f);
        CHECK(Tune::kBoulderMarkAuraMs >= Tune::kBoulderCarryMs + Tune::kBoulderFallMs);
        CHECK(Tune::kBoulderStunMs == 2000);
        CHECK(Tune::kBondPreferYd + 0.5f <= Tune::kBoulderYd + Tune::kBondHitPadYd);  // a preferred drop cracks it
        CHECK(Tune::kDustFirstMs == 15000 && Tune::kDustEveryMs == 30000 && Tune::kDustCastMs == 2000);
        CHECK(Tune::kDustStormMs == 8000 && Tune::kDustTickMs == 1000 && Tune::kDustKnockEveryMs == 2000);
        CHECK(Tune::kDustKnockYd == 10.f);
        CHECK(Tune::kGazeFirstMs == 16000 && Tune::kGazeEveryMs == 20000 && Tune::kGazeRangeYd == 40.f);
        CHECK(Tune::kGazeFearMs == 2000 && Tune::kGazeClearMs == 3000 && Tune::kGazeMaxDelayMs == 3000);
        CHECK(Tune::kCrustEveryMs == 20000 && Tune::kCrustMs == 15000 && Tune::kCrustSplashYd == 10.f);
        CHECK(Tune::kCrustBurstWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kDevilYd == 5.f && Tune::kDevilSpeed == 3.f && Tune::kDevilKnockYd == 10.f);
        CHECK(Tune::kDevilWarnMs >= Tune::kWarnFloorMs && Tune::kStumpGlowMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kUpkeepMs <= 1000);      // rule 25
    }

    void TestNumbers()
    {
        Numbers const n = NumbersFor(false);
        CHECK(n.boulderPct == 40.f && n.shakePct == 3.f && n.cracksToBreak == 2 && n.lastBondHolds && n.cracking);
        CHECK(n.stoneskinPct[0] == 30.f && n.dustOuterPct[0] == 2.f && n.dustInnerPct[0] == 6.f);
        CHECK(n.dustInnerYd[0] == 20.f && n.gazeCastMs[0] == 2000 && n.gazePct[0] == 30.f);
        CHECK(n.griefPct == 20.f && n.griefClockMs == 0 && n.griefCeiling == 2 && !n.unbound);
        Numbers const h = NumbersFor(true);
        CHECK(h.boulderPct == 80.f && h.shakePct == 6.f && h.cracksToBreak == 3 && !h.lastBondHolds);
        CHECK(h.stoneskinPct[0] == 40.f && h.stoneskinPct[1] == 55.f && h.stoneskinPct[2] == 70.f);
        CHECK(h.dustOuterPct[0] == 4.f && h.dustOuterPct[1] == 6.f && h.dustOuterPct[2] == 8.f);
        CHECK(h.dustInnerYd[0] == 20.f && h.dustInnerYd[1] == 30.f && h.dustInnerYd[2] == 40.f);
        CHECK(h.dustInnerPct[2] == 12.f);
        CHECK(h.gazeCastMs[0] == 2000 && h.gazeCastMs[1] == 1500 && h.gazeCastMs[2] == 1000);
        CHECK(h.gazePct[0] == 60.f && h.gazePct[1] == 80.f && h.gazePct[2] == 90.f);
        CHECK(h.griefPct == 25.f && h.griefClockMs == 10000 && h.griefCeiling == 40 && h.unbound);
        CHECK(h.crustSelfPct == 80.f && h.crustSplashPct == 30.f && h.devilPct == 20.f && h.stumpGazePct == 60.f);
        CHECK(h.devilCeiling == 12);
        // Rule 136 and heroic at least normal.
        CHECK(NumbersAtLeast(h, h));
        CHECK(NumbersAtLeast(h, n));
        CHECK(!NumbersAtLeast(n, h));
        // D9H's "the sons hold the chains": pins and no cracking keep it at least the heroic.
        Numbers hm = h;
        hm.cracking = false;
        hm.pinColumn = { { 0, 2, 2 } };
        CHECK(NumbersAtLeast(hm, h));
        Bonds fresh{};
        CHECK(Column(fresh, hm, Bond::Stone) == 0 && Column(fresh, hm, Bond::Dust) == 2);
        CHECK(GazeFor(fresh, hm).castMs == 1000 && DustFor(fresh, hm).innerYd == 40.f);
        CHECK(!Crackable(fresh, hm, Bond::Stone));
        Numbers slower = h;
        slower.griefClockMs = 20000;
        CHECK(!NumbersAtLeast(slower, h));
        Numbers longer = h;
        longer.gazeCastMs[2] = 1500;
        CHECK(!NumbersAtLeast(longer, h));
    }

    Bonds Broken(std::initializer_list<Bond> which, std::uint64_t at = 1000)
    {
        Bonds b{};
        for (Bond x : which)
        {
            b[Index(x)].broken = true;
            b[Index(x)].brokenAtMs = at;
            at += 1000;
        }
        return b;
    }

    void TestCracking()
    {
        Numbers const n = NumbersFor(false);
        Numbers const h = NumbersFor(true);
        Bonds b{};
        CHECK(Crackable(b, n, Bond::Stone) && Crackable(b, n, Bond::Sight));
        CHECK(CracksLeft(b, n, Bond::Stone) == 2 && CracksLeft(b, h, Bond::Stone) == 3);
        // Normal: the last standing bond holds.
        Bonds two = Broken({ Bond::Stone, Bond::Dust });
        CHECK(BrokenCount(two) == 2);
        CHECK(!Crackable(two, n, Bond::Sight));
        CHECK(Crackable(two, h, Bond::Sight));
        CHECK(!Crackable(two, n, Bond::Stone) && !Crackable(two, h, Bond::Stone));
        // The named bond: Stone first; a bond a human cracked goes first.
        CHECK(NamedBond(b, n) == Bond::Stone);
        Bonds dustCracked{};
        dustCracked[Index(Bond::Dust)].cracks = 1;
        CHECK(NamedBond(dustCracked, n) == Bond::Dust);
        CHECK(!NamedBond(two, n).has_value());
        CHECK(NamedBond(two, h) == Bond::Sight);
        // The carriers' goals.
        auto goals = AssignCarriers(b, n, 4);
        CHECK(goals.size() == 4);
        CHECK(goals[0] == Bond::Stone && goals[1] == Bond::Stone && goals[2] == Bond::Dust && goals[3] == Bond::Dust);
        goals = AssignCarriers(b, n, 5);
        CHECK(!goals[4].has_value());          // the last bond holds: the fifth drops clear
        goals = AssignCarriers(b, h, 4);
        CHECK(goals[0] == Bond::Stone && goals[2] == Bond::Stone && goals[3] == Bond::Dust);
        goals = AssignCarriers(dustCracked, n, 2);
        CHECK(goals[0] == Bond::Dust && goals[1] == Bond::Stone);
        // Marks: one plus the broken bonds, at most four, at most the players.
        CHECK(MarksPerBoulder(b, 5) == 1 && MarksPerBoulder(two, 5) == 3);
        CHECK(MarksPerBoulder(Broken({ Bond::Stone, Bond::Dust, Bond::Sight }), 5) == 4);
        CHECK(MarksPerBoulder(two, 2) == 2 && MarksPerBoulder(b, 0) == 0);
    }

    void TestColumns()
    {
        Numbers const h = NumbersFor(true);
        Bonds b{};
        CHECK(StoneskinPct(b, h) == 40.f);
        Bonds one = Broken({ Bond::Dust });
        CHECK(StoneskinPct(one, h) == 55.f && GazeFor(one, h).castMs == 1500 && GazeFor(one, h).pct == 80.f);
        Bonds two = Broken({ Bond::Dust, Bond::Sight });
        CHECK(StoneskinPct(two, h) == 70.f);
        Bonds stoneSight = Broken({ Bond::Stone, Bond::Sight });
        CHECK(DustFor(stoneSight, h).outerPct == 8.f && DustFor(stoneSight, h).innerYd == 40.f);
        // The warning never under the floor (rule 7): the 1 s cast warns 1.5 s ahead.
        Bonds stoneDust = Broken({ Bond::Stone, Bond::Dust });
        GazeNumbers const g = GazeFor(stoneDust, h);
        CHECK(g.castMs == 1000 && g.warnMs == 1500 && g.pct == 90.f);
        CHECK(GazeFor(b, NumbersFor(false)).warnMs == 2000);
        CHECK(GazeBarSpell(2000) == SPELL_GAZE_2000 && GazeBarSpell(1500) == SPELL_GAZE_1500
            && GazeBarSpell(1000) == SPELL_GAZE_1000);
        CHECK(StoneskinPct(b, NumbersFor(false)) == 30.f);
    }

    void TestGrief()
    {
        Numbers const n = NumbersFor(false);
        Numbers const h = NumbersFor(true);
        CHECK(GriefAt(Bonds{}, h, 999999) == 0);
        Bonds two = Broken({ Bond::Stone, Bond::Dust });
        CHECK(GriefAt(two, n, 999999) == 2 && GriefAt(two, h, 999999) == 2);   // the clock waits for all three
        Bonds three{};
        three[0] = { 3, true, 30000 };
        three[1] = { 3, true, 40000 };
        three[2] = { 3, true, 50000 };
        CHECK(GriefAt(three, h, 50000) == 3);
        CHECK(GriefAt(three, h, 59999) == 3);
        CHECK(GriefAt(three, h, 60000) == 4);
        CHECK(GriefAt(three, h, 75000) == 5);
        CHECK(GriefAt(three, h, 50000 + 1000000) == 40);      // RB-121 ceiling
        CHECK(GriefAt(three, n, 999999) == 3);                 // no clock on normal (never three there anyway)
    }

    void TestGazeHold()
    {
        CHECK(GazeDelayMs(10000, {}) == 0);
        CHECK(GazeDelayMs(10000, { 9000 }) == 0);           // landed before the Gaze ends
        CHECK(GazeDelayMs(10000, { 10000 }) == 0);          // with it: nobody feared under it
        CHECK(GazeDelayMs(10000, { 11000 }) == 1000);       // ends with the landing instead
        CHECK(GazeDelayMs(10000, { 13000 }) == 3000);
        CHECK(GazeDelayMs(10000, { 13500 }) == 0);          // more than 3 s after: fine
        CHECK(GazeDelayMs(10000, { 11000, 13500 }) == 3000);  // chained: capped at the 3 s hold
        CHECK(GazeDelayMs(10000, { 11000 }, 3000, 500) == 500);
        CHECK(NextBeat(8000, 8100, 12000) == 20000);
        CHECK(NextBeat(8000, 30000, 12000) == 36000);
    }

    void TestThrow()
    {
        Vec2 const center{ 0.f, 0.f };
        Vec2 const at{ 5.f, 0.f };
        // The floor ends at x = 12: a 10 yd throw from x = 5 is cut to 7.
        auto floor = [](Vec2 p) { return p.x <= 12.f; };
        CHECK(ThrowYd(center, at, 10.f, floor) == 7.f);
        CHECK(ThrowYd(center, at, 10.f, [](Vec2) { return true; }) == 10.f);
        CHECK(ThrowYd(center, at, 10.f, [](Vec2) { return false; }) == 0.f);
    }

    // Rule 20 (rule 111): the bonds on the Boulder clock when every carrier reaches its goal (beats at 8 s + 12 s k, a
    // landing 5.5 s after its beat).
    std::vector<std::uint64_t> BreakTimes(bool heroic)
    {
        Numbers const n = NumbersFor(heroic);
        Bonds b{};
        std::vector<std::uint64_t> out;
        for (std::uint64_t beat = Tune::kBoulderFirstMs; beat < 200000; beat += Tune::kBoulderEveryMs)
        {
            std::uint64_t const land = beat + Tune::kBoulderCarryMs + Tune::kBoulderFallMs;
            auto const goals = AssignCarriers(b, n, MarksPerBoulder(b, 5));
            for (auto const& g : goals)
            {
                if (!g || !Crackable(b, n, *g))
                    continue;
                BondState& s = b[Index(*g)];
                if (++s.cracks >= n.cracksToBreak)
                {
                    s.broken = true;
                    s.brokenAtMs = land;
                    out.push_back(land);
                }
            }
        }
        return out;
    }

    void TestTimelines()
    {
        std::vector<std::uint64_t> const normal = BreakTimes(false);
        CHECK(normal.size() == 2);                      // the last bond holds
        CHECK(normal.size() == 2 && normal[0] == 25500 && normal[1] == 37500);
        std::vector<std::uint64_t> const heroic = BreakTimes(true);
        CHECK(heroic.size() == 3);
        CHECK(heroic.size() == 3 && heroic[0] == 37500 && heroic[1] == 61500 && heroic[2] == 73500);
        // The spec's budget (S:1735-1738): Stone by 32-38 s, the third by about 68-74 s.
        CHECK(heroic.size() == 3 && heroic[2] <= 75000);
    }

    // Stone Crust's burst order (R-1-B M1, RF-1 MA1). One map tick (Map::Update) runs the players first
    // (Unit::_UpdateSpells: an aura whose duration reaches 0 is removed), then the boss AI (UpdateNonPlayerObjects),
    // then BM's Registry::Tick (OnMapUpdate). The aura lands in the AI step of the crust's tick and is first
    // decremented on the next tick. The splash registers at the warn time (resolveAt = that GameTime + 2 s) and reads
    // the crust aura at its resolve. UpdateCrust treats a crust aura gone before the burst as "crust-gone" and cancels
    // the splash. Model both burst rules over many tick lengths and phases, with the aura's natural expiry: the old
    // rule (the boss clock bursts and removes the aura at burstAt) lets the crusted player into the splash; the new one
    // (the self hit and removal in the splash's OnResolve, the clock only a fallback) never does and bursts once, but
    // only while the aura outlasts the burst (a kCrustMs aura expires first and nothing lands).
    struct CrustRun
    {
        bool crustedInSplash = false;
        std::uint32_t selfHits = 0;
        bool splashResolved = false;
        bool expired = false;       // the crust-gone path ran (the aura ran out first)
    };

    CrustRun SimulateCrust(bool newRule, std::uint64_t diff, std::uint64_t phase, bool splashRefused = false,
        std::uint64_t auraMs = Tune::kCrustAuraMs)
    {
        CrustRun run;
        std::uint64_t const start = 1000 + phase;   // the crust lands on this boss clock reading
        std::uint64_t const warnAt = start + Tune::kCrustMs - Tune::kCrustBurstWarnMs;
        std::uint64_t const burstAt = start + Tune::kCrustMs;
        bool aura = true, crust = true, splashPending = false;
        std::uint64_t resolveAt = 0, warn = warnAt, auraElapsed = 0;
        for (std::uint64_t now = start; now <= burstAt + 5000 && crust; now += diff)
        {
            // The players first: the aura ticks down from the tick after the cast and is removed at 0.
            if (now > start && aura)
            {
                auraElapsed += diff;
                if (auraElapsed >= auraMs)
                    aura = false;
            }
            // Then the AI: the crust-gone path (ClearCrust cancels the splash).
            if (!aura)
            {
                run.expired = true;
                splashPending = false;
                crust = false;
                break;
            }
            if (warn && now >= warn)
            {
                warn = 0;
                if (!splashRefused)
                {
                    splashPending = true;
                    resolveAt = now + Tune::kCrustBurstWarnMs;
                }
            }
            bool const clock = newRule ? CrustBurstsOnClock(splashPending, now, burstAt) : now >= burstAt;
            if (clock)
            {
                if (newRule)
                    splashPending = false;  // canceled before the self hit
                ++run.selfHits;
                aura = false;
                crust = false;
            }
            // Then the registry (a splash left pending under the old rule still resolves on its own clock).
            if (splashPending && now >= resolveAt)
            {
                splashPending = false;
                run.splashResolved = true;
                run.crustedInSplash = !aura;
                if (newRule && crust)
                {
                    ++run.selfHits;     // OnResolve, after the filter
                    aura = false;
                    crust = false;
                }
            }
        }
        // The old rule leaves the splash pending past the loop's end when the crust ended first.
        if (!newRule && splashPending)
        {
            run.splashResolved = true;
            run.crustedInSplash = !aura;
        }
        return run;
    }

    void TestCrustOrder()
    {
        CHECK(!CrustBurstsOnClock(false, 100, 0));
        CHECK(!CrustBurstsOnClock(false, 99, 100) && CrustBurstsOnClock(false, 100, 100));
        CHECK(!CrustBurstsOnClock(true, 100, 100));
        CHECK(!CrustBurstsOnClock(true, 100 + Tune::kCrustBurstGraceMs - 1, 100));
        CHECK(CrustBurstsOnClock(true, 100 + Tune::kCrustBurstGraceMs, 100));
        CHECK(Tune::kCrustBurstGraceMs > 0 && Tune::kCrustBurstGraceMs < Tune::kCrustBurstWarnMs);

        bool oldLeaks = false;
        for (std::uint64_t diff : { 1u, 17u, 33u, 50u, 100u, 150u, 200u, 333u, 400u })
            for (std::uint64_t phase = 0; phase < diff; phase += std::max<std::uint64_t>(1, diff / 7))
            {
                CrustRun const fixed = SimulateCrust(true, diff, phase);
                CHECK(fixed.splashResolved);
                CHECK(!fixed.crustedInSplash);
                CHECK(fixed.selfHits == 1);
                CrustRun const old = SimulateCrust(false, diff, phase);
                if (old.crustedInSplash)
                    oldLeaks = true;
                CHECK(!fixed.expired);
                CrustRun const refused = SimulateCrust(true, diff, phase, true);
                CHECK(!refused.splashResolved && refused.selfHits == 1 && !refused.expired);
                // RF-1 MA1: a crust aura as long as the burst clock runs out in the player update first; the
                // crust-gone path cancels the splash and nothing lands (the bug the 17 s aura fixes).
                CrustRun const shortAura = SimulateCrust(true, diff, phase, false, Tune::kCrustMs);
                CHECK(shortAura.expired && shortAura.selfHits == 0 && !shortAura.splashResolved);
            }
        CHECK(oldLeaks);    // the model reproduces the bug under the old rule
        CHECK(Tune::kCrustAuraMs > Tune::kCrustMs + Tune::kCrustBurstGraceMs);

        // The source: the splash's OnResolve bursts; the clock bursts only through CrustBurstsOnClock and cancels a
        // pending splash first; the self hit removes the aura after the hit.
        std::string const text = ReadFile(SourceDir() / "boss_princess_theradras_rework.cpp");
        std::string const update = Body(text, "    void UpdateCrust()");
        CHECK(Has(update, "ai.CrustBurst(\"splash\");"));
        CHECK(Has(update, "if (CrustBurstsOnClock(bool(_crustBurst), _fightMs, _crustBurstAt))"));
        CHECK(update.find("Mechanic::Cancel(me, _crustBurst);") < update.find("CrustBurst(\"clock\");"));
        CHECK(!Has(update, "RemoveAurasDueToSpell(SPELL_STONE_CRUST)"));
        std::string const burst = Body(text, "    void CrustBurst(char const* why)");
        CHECK(burst.find("DungeonKit::RegistryHit(me, targets, spec);") <
            burst.find("target->RemoveAurasDueToSpell(SPELL_STONE_CRUST);"));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_princess_theradras_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_princess_theradras_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_princess_theradras_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_THERADRAS), _arena(ArenaFor(SLOT_THERADRAS), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_THERADRAS;"));
        CHECK(Has(text, "OnBossPull(me, kKey, _hardMode);"));
        // The hard mode: the instance's pull decision, the package's factory, the registry kept here.
        CHECK(Has(text, "public BossAI, public TheradrasRework::TheradrasFight"));
        CHECK(Has(text, "_hardMode = instance && instance->GetData(DATA_HARD_MODE_PULL) != 0;"));
        CHECK(Has(text, "_package = TheradrasRework::CreateMotherOfTheCentaur(*this);"));
        CHECK(Has(text, "void RegisterMotherOfTheCentaur(MotherOfTheCentaurFactory factory)"));
        CHECK(Has(text, "TheradrasFight* FindTheradrasFight(Map* map)"));
        // Zaetar's Spirit is the instance's summon (the stock SmartAI's row is inert): never summoned here.
        CHECK(!Has(text, "NPC_ZAETARS_SPIRIT"));
        CHECK(!Has(text, "ITEM_AMULET_OF_UNION"));      // the amulet is the instance's to take
        std::string const fight = ReadFile(SourceDir() / "TheradrasFight.h");
        CHECK(Has(fight, "class MotherOfTheCentaurPackage"));
        CHECK(Has(fight, "std::unique_ptr<MotherOfTheCentaurPackage> CreateMotherOfTheCentaur("));
        CHECK(Has(fight, "TheradrasFight* FindTheradrasFight(Map* map);"));
        CHECK(Has(text, "void AddSC_boss_princess_theradras_rework()"));

        // D9: the bond and the devil (NoAssist every tick, registered), BossAI's summon list kept off them.
        for (char const* add : { "struct npc_mara_theradras_bond_rework",
                                 "struct npc_mara_theradras_dust_devil_rework" })
        {
            std::size_t const at = text.find(add);
            CHECK(at != std::string::npos);
            CHECK(text.find("MaraudonRework::NoAssist(me);", text.find("void UpdateAI(", at)) != std::string::npos);
        }
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_mara_theradras_bond_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_mara_theradras_dust_devil_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(HeaderText(), "kBondScriptName[] = \"npc_mara_theradras_bond_rework\";"));
        CHECK(Has(HeaderText(), "kDevilScriptName[] = \"npc_mara_theradras_dust_devil_rework\";"));
        CHECK(Has(text, "void JustSummoned(Creature* summon) override"));
        // The bonds' upkeep runs before UpdateVictim (out of combat too).
        std::size_t const house = text.find("Housekeeping(diff);", update);
        CHECK(house != std::string::npos && house < victim);
        // The kit: BarLatch, FollowThenLand with the bots' drop spot (the bond, the crusted ally), Roamers, the floor.
        CHECK(Has(text, "DungeonKit::BarLatch _bars{ kLogDungeon, kKey };"));
        CHECK(Has(text, "DungeonKit::FollowThenLand(me, carrier, Tune::kBoulderYd, Ms(Tune::kBoulderCarryMs)"));
        CHECK(Has(text, "rule.Prefer("));
        CHECK(Has(text, "rule.PreferUnit(crusted->GetGUID(), Tune::kCrustPreferYd);"));
        CHECK(Has(text, "mark.DropSpot(rule).Eligible(NotCrusted()).Within(Bounds());"));
        CHECK(Has(text, "e.excludeAuras = { SPELL_STONE_CRUST };"));
        CHECK(Has(text, "DungeonKit::Roamers _devils;"));
        CHECK(Has(text, "ThrowYd(from, DungeonKit::PlaneOf(player), wantYd"));
        CHECK(Has(text, "GazeDelayMs("));
        CHECK(!Has(text, "IsInWater"));
        // The Boulder's landing: the stun rider stands in for Weakened; the Gaze: the fear rider, no Weakened.
        std::string const locked = Body(text, "void BoulderLocked(");
        CHECK(Has(locked, ".Rider(SPELL_BOULDER_STUN)") && !Has(locked, "Weakened()"));
        std::string const gaze = Body(text, "void HerGaze()");
        CHECK(Has(gaze, ".Rider(SPELL_GAZE_FEAR)") && !Has(gaze, "Weakened()"));
        // Stoneskin is reasserted (rule 25) with the column's percent.
        CHECK(Has(Body(text, "void Upkeep()"), "StoneskinPct(_bonds, _numbers)"));
        // Cleanup: the package's OnEnd first, then the shapes, the devils, the auras and the bonds.
        std::string const cleanup = Body(text, "void Cleanup(bool won = false)");
        std::size_t const onEnd = cleanup.find("_package->OnEnd(*this, won);");
        CHECK(onEnd != std::string::npos);
        CHECK(onEnd < cleanup.find("_devils.DespawnAll(me);"));
        CHECK(Has(cleanup, "RestoreBonds(won);") && Has(cleanup, "_bars.Reset();"));
        // The numbers are set before the package's OnEngage (TheradrasFight.h's contract).
        std::size_t const numbers = text.find("_numbers = NumbersFor(_heroic);");
        CHECK(numbers != std::string::npos && numbers < text.find("_package->OnEngage(*this);"));
        // The fight calls D9 offers D9H.
        for (char const* call : { "virtual std::vector<Player*> FightPlayers() = 0;",
            "virtual Theradras::Numbers& Numbers() = 0;",
            "virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;",
            "virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;",
            "virtual Theradras::Bonds const& BondStates() const = 0;", "virtual uint32 BrokenCount() const = 0;",
            "virtual uint32 GriefStacks() const = 0;", "virtual Creature* BondUnit(Theradras::Bond bond) = 0;",
            "virtual void ShatterAll(char const* why) = 0;", "virtual void RefreshDescriptors() = 0;",
            "virtual BossMechanics::SpotBounds Bounds() const = 0;" })
            CHECK(Has(fight, call));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIds();
    TestBondRing();
    TestTune();
    TestNumbers();
    TestCracking();
    TestColumns();
    TestGrief();
    TestGazeHold();
    TestThrow();
    TestTimelines();
    TestCrustOrder();
    TestSource();
    return Report("mara_theradras_test");
}
