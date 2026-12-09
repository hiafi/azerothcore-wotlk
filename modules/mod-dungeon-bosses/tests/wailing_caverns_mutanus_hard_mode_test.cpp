// Host tests for MutanusHardModeLogic.h (Wailing Caverns D9H, Wake Him All at Once, Mutanus the Devourer's heroic hard
// mode): the slice and the tags (drill row 10's block 730-739); the echoes against the spec (S:1685-1691) and the
// lords' exports; the stagger (no two echoes land inside the same 2 s, every join order and time); Swallowed Whole's
// clock (the 3 s pull, 45 steps from 30 to 8 yd, the pull-out, no burst after a long tick), the heal to 40% and the
// re-armed threshold; the stand-down after a wipe (HANDOFF s10 U8 B: never a bot, the next pull plain, the Fragments
// spent and saved); the picks
// (uniform, distinct, inside their rings); the chamber (the burn covers it, the serpent's ring has floor); the spec's
// length; and the package's source wiring (D9's hooks, rule 77 / 78, the Decoy ring and the undrawn burn, the loot bit
// left to the instance, the stand-down in D9's Disciple AI, sections apart).
#include "../src/WailingCaverns/MutanusHardModeLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WailingCavernsWakeAll;
using DungeonKit::Vec2;
namespace R = WailingCavernsRework;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns";
    }

    bool Has(std::string const& text, char const* needle)
    {
        return text.find(needle) != std::string::npos;
    }

    // The body of a member function (from its signature to the next "\n        }\n" at the package's member indent).
    std::string Body(std::string const& text, char const* signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n        }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    std::size_t Count(std::string const& text, char const* needle)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1))
            ++n;
        return n;
    }

    // A member of a creature AI struct at file scope (its closing brace at 4 spaces: D9's Disciple).
    std::string AiBody(std::string const& text, char const* signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219890 && kSpellSlice.last == 219949);
        CHECK(kCreatureSlice.first == 301825 && kCreatureSlice.last == 301834);
        CHECK(kGameObjectSlice.first == 301557 && kGameObjectSlice.last == 301559);
        std::vector<std::uint32_t> const spells = { SPELL_SWALLOW_PULL, SPELL_HOLD_THE_WAY, SPELL_DEVOURED_FLOOR,
            SPELL_PULLED_OUT, SPELL_GORGED, SPELL_ECHO_GHOST, SPELL_SWALLOWED_TIMER };
        CHECK(spells.size() == kSpellCount);
        CHECK(std::set<std::uint32_t>(spells.begin(), spells.end()).size() == spells.size());
        for (std::uint32_t s : spells)
            CHECK(kSpellSlice.Contains(s));
        for (std::uint32_t c : { std::uint32_t(NPC_NIGHTMARE_SHADE), std::uint32_t(NPC_NIGHTMARE_SERPENT),
            std::uint32_t(NPC_DEVOURED_DREAM) })
            CHECK(kCreatureSlice.Contains(c));
        // the slice is S0's and touches no other WP's
        CHECK(R::kSpellsWakeAll.first == 219890 && R::kSpellsWakeAll.last == 219949);
        CHECK(!R::kSpellsMutanus.Contains(SPELL_SWALLOW_PULL) && !R::kSpellsSpare.Contains(SPELL_SWALLOWED_TIMER));
    }

    void TestTags()
    {
        std::set<std::uint32_t> seen;
        for (DrillTag const& t : kDrillTags)
        {
            CHECK(t.tag >= 730 && t.tag <= 739);
            CHECK(t.tag < 736 || t.tag > 738);     // D6's live tags (no drill row)
            seen.insert(t.tag);
        }
        CHECK(seen.size() == kDrillTags.size());
        // each echo posts its own row-10 tag (not its lord's)
        CHECK(InfoOf(Echo::Garden).tag == 732 && InfoOf(Echo::Storm).tag == 733);
        CHECK(InfoOf(Echo::KillCommand).tag == 734 && InfoOf(Echo::Serpent).tag == 735);
        CHECK(TAG_SAFE_RING == 730 && TAG_DEVOURED == 731 && TAG_CRACK_DRILL == 739);
        // rule 29: the Decoy ring and the drill's Thundercrack never post; the burn and the echoes do
        for (DrillTag const& t : kDrillTags)
            CHECK(t.posted == (t.tag != TAG_SAFE_RING && t.tag != TAG_CRACK_DRILL));
        // D9's block stays D9's
        for (auto const& t : WailingCavernsMutanus::kDrillTags)
            CHECK(!seen.count(t.tag));
    }

    void TestEchoes()
    {
        // S:1685-1691
        CHECK(InfoOf(Echo::Garden).thresholdPct == 80.f && InfoOf(Echo::Storm).thresholdPct == 60.f);
        CHECK(InfoOf(Echo::KillCommand).thresholdPct == 40.f && InfoOf(Echo::Serpent).thresholdPct == 20.f);
        for (EchoInfo const& e : kEchoes)
        {
            CHECK(e.warnMs == 2000);
            CHECK(e.warnMs >= R::kWarningFloorMs);
            CHECK(e.everyMs == (e.echo == Echo::Serpent ? 10000u : 20000u));
            CHECK(e.pct == (e.echo == Echo::Serpent ? 60.f : 50.f));
            CHECK(Tune::kCycleMs % e.everyMs == 0);
            CHECK(&InfoOf(e.echo) == &e);
        }
        CHECK(InfoOf(Echo::Storm).spanMs == 2500);
        CHECK(InfoOf(Echo::Garden).spanMs == 0 && InfoOf(Echo::KillCommand).spanMs == 0);
        // the lords' exports (their hit spells are their own slices' resolve copies)
        CHECK(kGardenEcho.count == 3 && Near(kGardenEcho.radiusYd, 5.f) && R::kSpellsAnacondra.Contains(
            kGardenEcho.spellId));
        CHECK(kStormEcho.count == 6 && kStormEcho.everyMs == 500 && R::kSpellsPythas.Contains(kStormEcho.spellId));
        CHECK(R::kSpellsCobrahn.Contains(kSerpentEcho.spellId) && Near(kSerpentEcho.widthYd, 8.f));
        for (std::uint32_t s : kKillCommandEcho.spellIds)
            CHECK(R::kSpellsSerpentis.Contains(s));
        // the Kill Command shapes in turn: cone, circle, lane, cone ...
        using WailingCavernsSerpentis::PetShape;
        CHECK(KillCommandShape(0) == PetShape::Cone && KillCommandShape(1) == PetShape::Circle);
        CHECK(KillCommandShape(2) == PetShape::Lane && KillCommandShape(3) == PetShape::Cone);
        // the storm alternates aimed and floor circles, three of each
        std::uint32_t aimed = 0;
        for (std::uint32_t i = 0; i < kStormEcho.count; ++i)
            aimed += StormCircleAimed(i) ? 1 : 0;
        CHECK(aimed == 3 && StormCircleAimed(0) && !StormCircleAimed(1));
        // the thresholds D9 watches, highest first; only the swallow re-arms (S:1696)
        std::vector<float> const th = Thresholds();
        CHECK(th.size() == 4 && th[0] == 80.f && th[3] == 20.f);
        CHECK(std::is_sorted(th.rbegin(), th.rend()));
        CHECK(RearmsAbove(20.f) && !RearmsAbove(80.f) && !RearmsAbove(60.f) && !RearmsAbove(40.f));
    }

    void TestSafeCircle()
    {
        CHECK(Near(SafeRadiusAt(0), 30.f) && Near(SafeRadiusAt(45000), 8.f) && Near(SafeRadiusAt(90000), 8.f));
        CHECK(Near(SafeRadiusAt(22500), 19.f));
        float last = 1e9f;
        for (std::uint64_t ms = 0; ms <= 45000; ms += 250)
        {
            float const r = SafeRadiusAt(ms);
            CHECK(r <= last + 1e-4f);
            CHECK(r >= Tune::kSafeEndYd - 1e-4f && r <= Tune::kSafeStartYd + 1e-4f);
            last = r;
        }
        CHECK(kSafeSteps == 45);
        // the bots' bounds stay inside the ring and never vanish
        CHECK(Tune::kSafeEndYd - Tune::kBoundsInsetYd >= 7.f);
        CHECK(HealToPct(12.f) == 40.f && HealToPct(0.5f) == 40.f && HealToPct(55.f) == 55.f);
        CHECK(Tune::kGorgedPct == 25 && Tune::kPullOutPct == 50.f && Tune::kBurnPct == 30.f);
    }

    void TestSwallowClock()
    {
        SwallowClock c;
        CHECK(c.phase == SwallowPhase::Idle && !c.StepDue(0) && !c.EntryDue(0) && !c.OutDue(1000000));
        std::uint64_t const t0 = 200000;
        c.Begin(t0);
        CHECK(c.phase == SwallowPhase::Pulling && c.entryAt == t0 + 3000);
        // the pull draws the starting ring at 0, 1 and 2 s
        std::uint32_t pullSteps = 0;
        std::uint64_t t = t0;
        for (; t < t0 + 3000; t += 50)
        {
            CHECK(!c.EntryDue(t));
            if (c.StepDue(t))
            {
                ++pullSteps;
                CHECK(Near(c.RadiusNow(t), 30.f));
            }
        }
        CHECK(pullSteps == 3);
        CHECK(c.EntryDue(t));
        c.Enter(t);
        CHECK(c.phase == SwallowPhase::Swallowed && c.outAt == t + 45000);
        std::uint64_t const entry = t;
        std::vector<float> radii;
        for (; !c.OutDue(t); t += 50)
            if (c.StepDue(t))
                radii.push_back(c.RadiusNow(t));
        CHECK(radii.size() == kSafeSteps);
        CHECK(t >= entry + 45000 && t < entry + 45100);
        CHECK(!radii.empty() && Near(radii.front(), 30.f) && radii.back() > 8.f && radii.back() < 9.f);
        for (std::size_t i = 1; i < radii.size(); ++i)
            CHECK(radii[i] < radii[i - 1]);
        CHECK(!c.StepDue(t + 5000));        // no step past the hold
        c.End();
        CHECK(c.phase == SwallowPhase::Idle && c.step == 0);

        // a long stall never bursts the steps
        SwallowClock d;
        d.Begin(0);
        d.Enter(3000);
        CHECK(d.StepDue(3000));
        CHECK(d.StepDue(9000));
        CHECK(!d.StepDue(9500));
        CHECK(d.nextStepAt == 10000);
    }

    void TestSeparated()
    {
        CHECK(Separated({ 0, 0 }, { 2000, 0 }, 2000));
        CHECK(!Separated({ 0, 0 }, { 1999, 0 }, 2000));
        CHECK(!Separated({ 0, 0 }, { 19000, 0 }, 2000));     // wraps: 1 s before
        CHECK(Separated({ 0, 0 }, { 18000, 0 }, 2000));
        CHECK(!Separated({ 0, 2500 }, { 4000, 0 }, 2000));   // the storm's span counts
        CHECK(Separated({ 0, 2500 }, { 4500, 0 }, 2000));
        CHECK(!Separated({ 5000, 0 }, { 3000, 2500 }, 2000));
        CHECK(Separated({ 7500, 0 }, { 3000, 2500 }, 2000));
        CHECK(Mod(-1, 20000) == 19999 && Mod(40001, 20000) == 1);
        std::vector<Window> const w = WindowsOf(Echo::Serpent, 23000);
        CHECK(w.size() == 2 && w[0].start == 3000 && w[1].start == 13000);
        CHECK(WindowsOf(Echo::Storm, 5000).size() == 1 && WindowsOf(Echo::Storm, 5000)[0].span == 2500);
    }

    // The stagger, over random join times in threshold order (a slow or a fast group, a GM's out-of-order fire): every
    // landing of one echo keeps 2 s from every landing of another, for 300 s.
    void TestStagger()
    {
        std::mt19937 rng(4311);
        std::uniform_int_distribution<std::uint32_t> gapDist(0, 60000);
        std::uint32_t worstGap = 1000000;
        std::uint32_t forced = 0;
        std::uint32_t tight = 0;
        for (int run = 0; run < 400; ++run)
        {
            std::map<Echo, std::uint64_t> first;
            std::vector<Window> taken;
            std::uint64_t t = 1000 + gapDist(rng);
            // the thresholds' order (a heal never un-crosses one), and every fifth run a shuffled order
            std::vector<EchoInfo> order(kEchoes.begin(), kEchoes.end());
            if (run % 5 == 4)
                std::shuffle(order.begin(), order.end(), rng);
            for (std::size_t k = 0; k < order.size(); ++k)
            {
                EchoInfo const& e = order[k];
                std::vector<Echo> rest;
                for (std::size_t m = k + 1; m < order.size(); ++m)
                    rest.push_back(order[m].echo);
                Planned const p = PlanFirstLanding(e.echo, t + e.warnMs, taken, rest);
                CHECK(p.landingMs >= t + e.warnMs && p.landingMs < t + e.warnMs + Tune::kCycleMs);
                forced += p.forced ? 1 : 0;
                tight += p.tight ? 1 : 0;
                first[e.echo] = p.landingMs;
                for (Window const& w : WindowsOf(e.echo, p.landingMs))
                    taken.push_back(w);
                t += (run % 4 == 0) ? 0 : gapDist(rng);     // a quarter of the runs: all four joins at once
            }
            // every landing interval of every echo for 300 s past the last join
            struct Land
            {
                Echo echo;
                std::uint64_t start;
                std::uint64_t end;
            };
            std::vector<Land> lands;
            for (EchoInfo const& e : kEchoes)
                for (std::uint64_t at = first[e.echo]; at < t + 300000; at += e.everyMs)
                    lands.push_back({ e.echo, at, at + e.spanMs });
            for (std::size_t i = 0; i < lands.size(); ++i)
                for (std::size_t j = i + 1; j < lands.size(); ++j)
                {
                    if (lands[i].echo == lands[j].echo)
                        continue;
                    Land const& a = lands[i].start <= lands[j].start ? lands[i] : lands[j];
                    Land const& b = lands[i].start <= lands[j].start ? lands[j] : lands[i];
                    std::uint32_t const gap = b.start >= a.end ? std::uint32_t(b.start - a.end) : 0;
                    if (b.start < a.end + 20000)
                        worstGap = std::min(worstGap, gap);
                    CHECK(b.start >= a.end + Tune::kStaggerGapMs);
                }
        }
        CHECK(forced == 0);
        CHECK(worstGap >= (tight ? Tune::kStaggerGapMs : Tune::kPlanGapMs));
        std::printf("stagger: worst gap between two echoes' landings %u ms over 400 runs (tight plans %u)\n",
            worstGap, tight);
    }

    void TestPicks()
    {
        std::mt19937 rng(77);
        auto below = [&rng](std::size_t m) { return std::uniform_int_distribution<std::size_t>(0, m - 1)(rng); };
        // distinct, and uniform: each of 5 players is picked about 3/5 of the time
        std::vector<int> hits(5, 0);
        int const runs = 20000;
        for (int i = 0; i < runs; ++i)
        {
            std::vector<std::size_t> const p = PickDistinct(5, 3, below);
            CHECK(p.size() == 3);
            CHECK(std::set<std::size_t>(p.begin(), p.end()).size() == 3);
            for (std::size_t k : p)
                ++hits[k];
        }
        for (int h : hits)
            CHECK(std::fabs(double(h) / runs - 0.6) < 0.02);
        CHECK(PickDistinct(2, 3, below).size() == 2);
        CHECK(PickDistinct(0, 3, below).empty());
        // the annulus candidate stays in its ring; the disc covers its area evenly (half the points inside r / sqrt 2)
        std::uniform_real_distribution<float> u(0.f, 1.f);
        Vec2 const c{ 115.f, 240.f };
        int inner = 0;
        for (int i = 0; i < 20000; ++i)
        {
            Vec2 const a = AnnulusCandidate(c, Tune::kSerpentMinYd, Tune::kSerpentMaxYd, u(rng), u(rng));
            float const d = DungeonKit::Distance(c, a);
            CHECK(d >= Tune::kSerpentMinYd - 1e-3f && d <= Tune::kSerpentMaxYd + 1e-3f);
            Vec2 const b = DiscCandidate(c, 20.f, u(rng), u(rng));
            float const db = DungeonKit::Distance(c, b);
            CHECK(db <= 20.f + 1e-3f);
            inner += db <= 20.f / std::sqrt(2.f) ? 1 : 0;
        }
        CHECK(std::fabs(double(inner) / 20000.0 - 0.5) < 0.02);
    }

    // Naralex's chamber (NM, s7 #18 A): the burn reaches every corner from the bed; the serpent's ring has floor; the
    // starting ring is mostly floor.
    void TestChamber()
    {
        R::Arena const room = R::NaralexChamberArena();
        Vec2 const bed = R::kNaralexBed.XY();
        float const z = R::kMutanusStop.z;
        CHECK(room.Contains(bed, z));
        std::vector<Vec2> const hull = { { 83.8f, 271.8f }, { 74.2f, 241.2f }, { 76.2f, 218.2f }, { 86.2f, 205.8f },
            { 110.8f, 195.2f }, { 127.8f, 196.8f }, { 147.8f, 208.8f }, { 158.8f, 228.2f }, { 156.8f, 257.8f },
            { 146.2f, 272.8f }, { 127.8f, 283.2f }, { 98.8f, 281.8f } };
        float far = 0.f;
        for (Vec2 v : hull)
            far = std::max(far, DungeonKit::Distance(bed, v));
        CHECK(far < Tune::kBurnOuterYd);
        std::printf("chamber: farthest hull vertex from the bed %.1f yd (burn outer %.0f)\n", far, Tune::kBurnOuterYd);
        // the floor band holds the bed with the burn's z tolerance
        CHECK(z - Tune::kBurnZToleranceYd <= -103.8f + 0.5f || z + Tune::kBurnZToleranceYd >= -85.7f - 0.5f);
        int serpentFloor = 0;
        int ringFloor = 0;
        int const n = 360;
        for (int i = 0; i < n; ++i)
        {
            float const a = float(i) * 2.f * 3.14159265f / float(n);
            Vec2 const s{ bed.x + std::cos(a) * 24.f, bed.y + std::sin(a) * 24.f };
            serpentFloor += room.Contains(s, z) ? 1 : 0;
            Vec2 const r{ bed.x + std::cos(a) * 29.f, bed.y + std::sin(a) * 29.f };
            ringFloor += room.Contains(r, z) ? 1 : 0;
        }
        CHECK(serpentFloor > n / 2);
        CHECK(ringFloor > n / 2);
        std::printf("chamber: serpent ring 24 yd on floor %d/%d bearings; safe ring 29 yd %d/%d\n", serpentFloor, n,
            ringFloor, n);
    }

    // The spec's length (S:1682) and the rule 18 window: the last 20% inside the 45 s hold.
    void TestLength()
    {
        float const effective = Tune::kSpecGroupDps * Tune::kSpecUptime;
        float const lastFifth = float(Tune::kHealth) * Tune::kSwallowPct / 100.f;
        CHECK(Near(effective, 4440.f, 0.5f));
        CHECK(Near(lastFifth / effective, 36.f, 0.1f));
        CHECK(lastFifth / effective * 1000.f < float(Tune::kHoldMs));
        float const before = float(Tune::kHealth) * (1.f - Tune::kSwallowPct / 100.f) / effective;
        CHECK(Near(before, 144.1f, 0.2f));
        // a failed swallow heals 20% of 800,000 back (40% - 20%): another 36 s at the spec's rate
        CHECK(Near(float(Tune::kHealth) * (Tune::kHealToPct - Tune::kSwallowPct) / 100.f / effective, 36.f, 0.1f));
    }

    void TestPackageSource()
    {
        std::string const text = ReadFile(SourceDir() / "mutanus_hard_mode.cpp");
        CHECK(!text.empty());
        // registration (MutanusFight.h) and the GM key (kBossKeys "wakeall")
        CHECK(Has(text, "WailingCavernsMutanus::RegisterMutanusHardMode("));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"wakeall\", TestCommands());"));
        CHECK(Has(text, "void AddSC_mutanus_hard_mode()"));
        CHECK(std::string(R::kBossKeys[R::BOSS_WAKE_ALL]) == "wakeall");
        // the factory: heroic only; never reads HardMode() (D9 sets it after the factory returns)
        std::string const factory = text.substr(text.find("void AddSC_mutanus_hard_mode()"));
        CHECK(Has(factory, "!fight.Heroic()") && !Has(factory, "HardMode()"));
        // the hooks
        for (char const* hook : { "void OnEngage(MutanusFight& fight) override",
            "std::vector<float> HealthThresholds() const override", "bool RearmAbove(float pct) const override",
            "void OnHealthPct(MutanusFight& fight, float pct) override",
            "void OnUpdate(MutanusFight& fight, uint32 diff) override",
            "void OnEnd(MutanusFight& fight, bool won) override", "std::string Describe() const override" })
            CHECK(Has(text, hook));
        // one INFO line on arming, at the pull
        std::string const engage = Body(text, "void OnEngage(MutanusFight& fight) override");
        CHECK(Has(engage, "Log(fight, \"armed\""));
        // the loot bit and slot 9 are the instance's (RB-23/24, rule 1): never here, never in a JustDied
        CHECK(!Has(text, "SetHardModeLoot(") && !Has(text, "void JustDied") && !Has(text, "SetBossState("));
        CHECK(!Has(text, "SetData(DATA_HARD_MODE,") && !Has(text, "SetData(DATA_HARD_MODE_ARM"));
        // the swallow: D9's hooks (s7 #9 A), every player in with no limit (rule 77), the clean end
        std::string const begin = Body(text, "void BeginSwallow(MutanusFight& fight, char const* why)");
        CHECK(Has(begin, "fight.SetSwallowed(true, \"wake-all\");"));
        CHECK(Has(begin, "SAY_DISCIPLE_SWALLOWED") && Has(begin, "SPELL_SWALLOW_PULL"));
        CHECK(Has(text, "fight.Dream().Enter(boss, p, Ms(0))"));
        CHECK(Has(text, "fight.Dream().Wake(boss, p, DungeonKit::DreamWake::Script)"));
        std::string const out = Body(text, "void PullOut(MutanusFight& fight)");
        CHECK(Has(out, "SAY_DISCIPLE_OUT_OF_TIME") && Has(out, "SPELL_PULLED_OUT"));
        CHECK(out.find("CastCustomSpell") < out.find("fight.Dream().WakeAll(boss, DungeonKit::DreamWake::Script);"));
        CHECK(out.find("fight.Dream().WakeAll(") < out.find("fight.SetSwallowed(false, \"out-of-time\");"));
        CHECK(Has(out, "HealToPct(") && Has(out, "SPELL_GORGED"));
        // the ring is drawn (a blue Decoy), the burn is not (BM donuts stop at 0.75, VR flag 16), dream only, with
        // the bots' strict bounds inside the ring (drill row 10)
        std::string const step = Body(text, "void Step(MutanusFight& fight)");
        CHECK(Has(step, "ring.Decoy().Color(BossMechanics::Color::Blue)"));
        CHECK(Has(step, "Mechanic::Donut(boss, BossMechanics::Anchor(bed), r, Tune::kBurnOuterYd"));
        CHECK(Has(step, ".NoTelegraph()") && Has(step, ".Within(_safeBounds).Tag(TAG_DEVOURED)"));
        CHECK(Has(step, "ApplyDreamSide(burn, DungeonKit::DreamSide::Dream);"));
        CHECK(Has(step, ".Strict();") && Has(step, "r - Tune::kBoundsInsetYd"));
        // rule 78: the echoes awake-only before the swallow, both worlds from it
        CHECK(Has(text, "return Swallowing() ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake;"));
        CHECK(Has(text, "if (Swallowing() || !DungeonKit::IsDreaming(p))"));
        CHECK(Has(text, "ApplyDreamSide(ref, EchoSide());"));
        // the echoes use their lords' exports
        for (char const* e : { "kGardenEcho.spellId", "kStormEcho.spellId", "kKillCommandEcho.spellIds[slot]",
            "kSerpentEcho.spellId", "WailingCavernsCobrahn::StrikeLane(" })
            CHECK(Has(text, e));
        // the end undoes everything (RB-1)
        std::string const end = Body(text, "void OnEnd(MutanusFight& fight, bool won) override");
        CHECK(Has(end, "EndSwallowLooks(fight);") && Has(end, "Mechanic::Cancel(") && Has(end, "DespawnOrUnsummon"));
        CHECK(Has(end, "SPELL_SWALLOWED_TIMER"));
        std::string const looks = Body(text, "void EndSwallowLooks(MutanusFight& fight)");
        CHECK(Has(looks, "SetObjectScale(_baseScale)") && Has(looks, "SetPhaseMask(kPhaseAwake, true)"));
        CHECK(Has(looks, "SPELL_HOLD_THE_WAY"));
        // only DreamWorld phases a player (rule 77): no SetPhaseMask on a player, no Dreaming aura cast here
        CHECK(!Has(text, "SPELL_DREAMING") && !Has(text, "p->SetPhaseMask"));
        // the commands only queue (the map thread acts)
        CHECK(Has(text, "it->second->Queue(r);") && Has(text, "requests.swap(_requests);"));
        // never a WRONG look (s3.10)
        CHECK(!Has(text, "12437") && !Has(text, "15199") && !Has(text, "10713"));
    }

    // The stand-down (HANDOFF s10 U8 B): after a wipe with the flag armed, never a bot or in combat, never while he
    // fights or once he is dead; afterwards the next pull is plain (the plain wake offered, the stand-down gone) and
    // the Fragments stay spent: "Wake him all at once." is not offered again.
    void TestStandDown()
    {
        using R::AWAKE_WAITING;
        std::uint32_t const notStarted = R::State::NotStarted;
        std::uint32_t const fighting = R::State::InProgress;
        std::uint32_t const done = R::State::Done;
        CHECK(StandDownOffered(true, 1, AWAKE_WAITING, notStarted, false, false));
        CHECK(!StandDownOffered(true, 1, AWAKE_WAITING, notStarted, true, false));      // a bot: never
        CHECK(!StandDownOffered(true, 1, AWAKE_WAITING, notStarted, false, true));      // in combat
        CHECK(!StandDownOffered(false, 1, AWAKE_WAITING, notStarted, false, false));    // normal: no hard mode
        CHECK(!StandDownOffered(true, 0, AWAKE_WAITING, notStarted, false, false));     // nothing armed
        CHECK(!StandDownOffered(true, 1, AWAKE_WAITING, fighting, false, false));
        CHECK(!StandDownOffered(true, 1, AWAKE_WAITING, done, false, false));
        for (std::uint32_t state : { std::uint32_t(R::AWAKE_IDLE), std::uint32_t(R::AWAKE_FLYING),
            std::uint32_t(R::AWAKE_RITUAL), std::uint32_t(R::AWAKE_FIGHT), std::uint32_t(R::AWAKE_DONE) })
            CHECK(!StandDownOffered(true, 1, state, notStarted, false, false));
        // armed after a wipe: no plain wake; stood down: the plain wake back, the stand-down gone, option 1 again
        CHECK(!R::PlainWakeOffered(AWAKE_WAITING, 1) && R::PlainWakeOffered(AWAKE_WAITING, 0));
        CHECK(!StandDownOffered(true, 0, AWAKE_WAITING, notStarted, false, false));
        bool const offered = R::HardModeOffered(true, R::kLordCount, R::kLordCount, AWAKE_WAITING, notStarted);
        CHECK(offered && WakeAllOffered(offered, false) && !WakeAllOffered(offered, true));     // spent: never again
        // the next pull's verdict follows the flag (D9 asks for the package only with it armed): plain, no loot bit
        CHECK(!R::HardModeArmed(true, 0, R::kVerdictPlain) && !R::HardModeLootLit(false, notStarted));
        // the GM disarm the stand-down uses is allowed exactly where it is offered
        CHECK(R::GmHardModeAllowed(true, notStarted, 0) && !R::GmHardModeAllowed(true, fighting, 0)
            && !R::GmHardModeAllowed(true, done, 0));
        // the actions: D9's two (INFO_DEF + 1, + 2) and this one, distinct
        CHECK(kActionWakeAllOffset == 2 && kActionStandDownOffset == 3);
        CHECK(Has(kStandDownBox, "The Fragments are spent") && !Has(kStandDownBox, "you can wake him all at once"));

        // R-1-MU M1: the engine runs the AI's sGossipHello after the script hooks, so the option lives in D9's
        // Disciple AI (no AllCreatureScript hook overwritten by his menu).
        std::string const scene = ReadFile(SourceDir() / "npc_naralex_awakening_rework.cpp");
        CHECK(Has(scene, "uint32 constexpr kActionWake = GOSSIP_ACTION_INFO_DEF + 1;"));
        CHECK(Has(scene, "uint32 constexpr kActionWakeAll = GOSSIP_ACTION_INFO_DEF + 2;"));
        CHECK(Has(scene, "uint32 constexpr kActionStandDown = GOSSIP_ACTION_INFO_DEF + "
            "WailingCavernsWakeAll::kActionStandDownOffset;"));
        std::string const hello = AiBody(scene, "void sGossipHello(Player* player) override");
        CHECK(!hello.empty() && hello.find("if (StandDownOfferedNow(me, player))") < hello.find("kActionStandDown"));
        CHECK(hello.find("kActionStandDown") < hello.find("SendGossipMenuFor(player"));
        CHECK(Has(hello, "WailingCavernsWakeAll::kStandDownBox"));
        std::string const select = AiBody(scene, "void sGossipSelect(Player* player, uint32 /*menuId*/, uint32 "
            "gossipListId) override");
        CHECK(select.find("else if (action == kActionStandDown)") < select.find("StandDownOfferedNow(me, player)"));
        CHECK(select.find("StandDownOfferedNow(me, player)") < select.find("StandDownHardMode(me, player, "
            "\"gossip\")"));
        CHECK(Has(scene, "IsBotPlayer(player), player->IsInCombat());"));
        CHECK(Has(scene, "instance->SetData(DATA_HARD_MODE_STAND_DOWN, 1);"));

        std::string const text = ReadFile(SourceDir() / "mutanus_hard_mode.cpp");
        CHECK(!Has(text, "AllCreatureScript") && !Has(text, "CanCreatureGossipHello"));
        CHECK(Has(text, "WailingCavernsMutanus::StandDownHardMode(disciple, gm, \"gm\")"));
        CHECK(Has(text, "{ \"standdown\", HandleStandDown, SEC_GAMEMASTER, Console::No },"));

        // M2: the instance's spent bit (set at the stand-down, saved, cleared by the GM's reset and fragments)
        std::string const inst = ReadFile(SourceDir() / "instance_wailing_caverns_rework.cpp");
        std::string const standDown = inst.substr(inst.find("case DATA_HARD_MODE_STAND_DOWN:"),
            inst.find("case DATA_RARE_ROLL:") - inst.find("case DATA_HARD_MODE_STAND_DOWN:"));
        CHECK(Has(standDown, "_hardModeSpent = true;") && Has(standDown, "how=stand-down"));
        CHECK(Has(inst, "WakeAllOffered(HardModeOffered(") && Count(inst, "if (!WakeAllOfferedNow())") == 1);
        CHECK(Has(inst, "return WakeAllOfferedNow() ? 1 : 0;"));
        CHECK(Has(inst, "AppendSpent(FormatWcSave(save), _hardModeSpent)"));
        CHECK(Has(inst, "_hardModeSpent = WailingCavernsWakeAll::ReadSpent(in, Heroic());"));
        CHECK(Count(inst, "_hardModeSpent = false;") == 3);     // the member, DATA_GM_FRAGMENTS and GmReset
    }

    // M2's saved bit: after the WcSave's fields, read back on heroic only; an older save (no field) is not spent; the
    // WcSave itself still parses with the field on.
    void TestSpentSave()
    {
        R::WcSave save;
        save.states[R::BOSS_MUTANUS] = R::State::NotStarted;
        save.hardMode = 0;
        std::string const plain = R::FormatWcSave(save);
        CHECK(!ReadSpent(plain, true));                                    // an older save: not spent
        std::string const spent = AppendSpent(plain, true);
        CHECK(ReadSpent(spent, true) && !ReadSpent(spent, false));         // heroic only
        CHECK(!ReadSpent(AppendSpent(plain, false), true));
        R::WcSave back;
        CHECK(R::ParseWcSave(spent, back, true));                          // ParseWcSave ignores the extra field
        CHECK(R::FormatWcSave(back) == plain);
        CHECK(kSpentField == R::kBossCount + R::kSaveExtraCount);
        CHECK(!ReadSpent("garbage", true) && !ReadSpent("", true));
    }

    // Rule 76: the package reads no lord's state (their Logic constants only) and no other slot.
    void TestSectionsApart()
    {
        std::string const text = ReadFile(SourceDir() / "mutanus_hard_mode.cpp");
        for (char const* other : { "BOSS_ANACONDRA", "BOSS_COBRAHN", "BOSS_KRESH", "BOSS_PYTHAS", "BOSS_SKUM",
            "BOSS_SERPENTIS", "BOSS_VERDAN", "BOSS_FAERIE_DRAGON", "kLordSlot", "GetBossState(",
            "DATA_FRAGMENT_HEALTH_BASE" })
            CHECK(!Has(text, other));
        // no write to the instance (the stand-down's is D9's Disciple AI's, MutanusFight.h StandDownHardMode)
        CHECK(!Has(text, "SetData("));
        std::string const logic = ReadFile(SourceDir() / "MutanusHardModeLogic.h");
        CHECK(!Has(logic, "GetData(") && !Has(logic, "InstanceScript"));
    }

    // D9's side of the contract this package relies on (MutanusFight.h, boss_mutanus_the_devourer_rework.cpp).
    void TestD9Contract()
    {
        std::string const d9 = ReadFile(SourceDir() / "boss_mutanus_the_devourer_rework.cpp");
        CHECK(Has(d9, "_hm = CreateMutanusHardMode(*this);"));
        CHECK(d9.find("_hm = CreateMutanusHardMode(*this);") < d9.find("_hardMode = _hm != nullptr;"));
        CHECK(Has(d9, "me->SetPhaseMask(kPhaseBoth, true);     // s7 #9 A"));
        CHECK(Has(d9, "return hm->RearmAbove(pct);"));
        CHECK(Has(d9, "_hm->OnUpdate(*this, diff);"));
        std::string const fight = ReadFile(SourceDir() / "MutanusFight.h");
        CHECK(Has(fight, "virtual void SetSwallowed(bool on, char const* why) = 0;"));
        CHECK(Has(fight, "virtual bool RearmAbove(float /*pct*/) const { return false; }"));
    }
}

int main()
{
    TestSlice();
    TestTags();
    TestEchoes();
    TestSafeCircle();
    TestSwallowClock();
    TestSeparated();
    TestStagger();
    TestPicks();
    TestChamber();
    TestLength();
    TestPackageSource();
    TestStandDown();
    TestSpentSave();
    TestSectionsApart();
    TestD9Contract();
    return Report("wailing_caverns_mutanus_hard_mode_test");
}
