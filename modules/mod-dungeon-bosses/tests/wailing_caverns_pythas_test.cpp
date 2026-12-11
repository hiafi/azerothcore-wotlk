// Host tests for PythasLogic.h (Wailing Caverns D4, Lord Pythas 3670): the slice, the helpers and the tags; the numbers
// against the Build spec, rule 81 and the rulings (s7 #21 A the floor-validated picks, #28 A the clap's dispel); the
// swing clock; the storm's counts, gaps and aimed circles (uniform); the floor grid, its clearance and uniform picks;
// the rod's rings and their widening; the overload kept 3 s from the Eye; the bar order; the leap's flight; the portal
// spot rule and NM's spots; the heroic enrage (storm 25 near 110 s); the echo for D9H; and the source wiring (D1's
// dream wiring and its three pitfalls, NoAssist, the swing clock, the shapes per world).
#include "../src/WailingCaverns/PythasLogic.h"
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

using namespace WailingCavernsPythas;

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

    std::size_t Count(std::string const& text, std::string const& needle)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(needle); at != std::string::npos; at = text.find(needle, at + 1))
            ++n;
        return n;
    }

    // A deterministic rand(n) for the template picks.
    struct Dice
    {
        std::mt19937 rng{ 4670u };
        std::uint32_t operator()(std::uint32_t n) { return n ? std::uint32_t(rng() % n) : 0u; }
    };

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 219620 && kSpellSlice.last == 219669);
        CHECK(SPELL_GATHERING_STORM == 219620 && SPELL_EYE_HIT == 219639);
        CHECK(SPELL_GATHERING_STORM + kSpellCount - 1 == SPELL_EYE_HIT);
        for (std::uint32_t id = SPELL_GATHERING_STORM; id <= SPELL_EYE_HIT; ++id)
            CHECK(kSpellSlice.Contains(id));
        CHECK(WailingCavernsRework::kSpellsPythas.first == kSpellSlice.first);
        for (std::uint32_t npc : { std::uint32_t(NPC_ROD_ANCHOR), std::uint32_t(NPC_STORM_CLOUD),
            std::uint32_t(NPC_STORM_DISC) })
        {
            CHECK(kCreatureSlice.Contains(npc));
            CHECK(WailingCavernsRework::kCreaturesReservation.Contains(npc));
            CHECK(!WailingCavernsRework::kCreaturesShared.Contains(npc));
        }
        CHECK(kCreatureSlice.first == 301775 && kCreatureSlice.last == 301779);
        for (std::uint32_t go : { std::uint32_t(GO_LIGHTNING_ROD), std::uint32_t(GO_PLANTED_ROD) })
        {
            CHECK(kGameObjectSlice.Contains(go));
            CHECK(WailingCavernsRework::kGameObjectsReservation.Contains(go));
            CHECK(!WailingCavernsRework::kGameObjectsShared.Contains(go));
        }
        CHECK(GO_LIGHTNING_ROD != GO_PLANTED_ROD);
        // the kit's spells never collide with his
        CHECK(!kSpellSlice.Contains(WailingCavernsRework::kSpellsKit.first));
        // the tags: drill row 5's block 680-689, one name each
        std::set<std::uint32_t> tags;
        std::set<std::string> names;
        for (DrillTag const& d : kDrillTags)
        {
            CHECK(d.tag >= 680 && d.tag <= 689 && d.name != nullptr);
            tags.insert(d.tag);
            names.insert(d.name);
        }
        CHECK(tags.size() == kDrillTags.size() && names.size() == kDrillTags.size());
        // the texts: group 0 the stock aggro yell, 1-6 the rev's
        CHECK(SAY_AGGRO == 0 && EMOTE_SLUMBER == 1 && SAY_SLUMBER == 2 && EMOTE_ROD == 3 && EMOTE_LEAP == 4
            && EMOTE_EYE == 5 && SAY_DEATH == 6);
        CHECK(kDisplayLightningDisc == 90832 && kEmoteStateWhirlwind == 382);
        CHECK(Near(DiscScale(5.f), 5.f / 4.8f) && Near(DiscScale(15.f), 3.125f));
        CHECK(WailingCavernsRework::NPC_PYTHAS == 3670 && WailingCavernsRework::BOSS_PYTHAS == 3);
    }

    // The Build spec's numbers (S:1013-1034) and rule 81.
    void TestTune()
    {
        CHECK(Tune::kSwingsPerStorm == 3);
        CHECK(Tune::kNormalCircles == 6 && Tune::kAimedPerStorm == 2 && Tune::kCircleEveryMs == 500);
        CHECK(Near(Tune::kCircleRadiusYd, 5.f) && Tune::kCircleWarnMs == 2000 && Near(Tune::kStormDiscYd, 20.f));
        CHECK(Near(Tune::kCirclePct.normal, 20.f) && Near(Tune::kCirclePct.heroic, 50.f));
        CHECK(Tune::kChargedLifeMs == 5000 && Near(Tune::kChargedPct, 20.f) && Tune::kHastePctPerStorm == 5);
        CHECK(Tune::kClapWindupMs == 2000 && Near(Tune::kClapRadiusYd, 10.f) && Tune::kClapSlowMs == 6000);
        CHECK(Near(Tune::kClapPct.normal, 30.f) && Near(Tune::kClapPct.heroic, 60.f));
        CHECK(Tune::kClapFirstMs == 10000 && Tune::kClapEveryMs.normal == 20000 && Tune::kClapEveryMs.heroic == 30000);
        CHECK(Tune::kRodUseMs == 1000 && Tune::kRodStorms == 3);
        CHECK(Near(Tune::kRodMinYd, 20.f) && Near(Tune::kRodMaxYd, 25.f));
        CHECK(Near(Tune::kRodWideMinYd, 15.f) && Near(Tune::kRodWideMaxYd, 30.f));
        CHECK(Near(Tune::kOverloadRadiusYd, 15.f) && Tune::kOverloadWarnMs == 3000 && Near(Tune::kOverloadPct, 60.f));
        CHECK(Tune::kOverloadEyeGapMs == 3000);
        CHECK(Tune::kEyeFirstMs == 25000 && Tune::kEyeEveryMs == 30000 && Tune::kEyeCastMs == 2500);
        CHECK(Near(Tune::kEyeInnerYd, 6.f) && Near(Tune::kEyeOuterYd, 25.f) && Near(Tune::kEyePct, 60.f));
        // rule 81: normal warnings at least 1.5 s; the ladder (20% at 1 s, 30% at 1.5 s, 40% at 2 s)
        CHECK(Tune::kCircleWarnMs >= WailingCavernsRework::kWarningFloorMs);
        CHECK(Tune::kClapWindupMs >= WailingCavernsRework::kWarningFloorMs);
        CHECK(Tune::kCirclePct.normal <= 40.f && Tune::kClapPct.normal <= 40.f);
        // "Two circles and a clap together are 70%; no single failure kills"
        CHECK(Near(2.f * Tune::kCirclePct.normal + Tune::kClapPct.normal, 70.f));
        // heroic: "a circle is 50%, the overload or the eye 60%. Two together kill; one never does"
        CHECK(Tune::kCirclePct.heroic + Tune::kOverloadPct >= 100.f && Tune::kEyePct < 100.f);
        // the slumber bar starts so the portal opens on the plan's 15 s
        WailingCavernsRework::DreamPlan const& plan =
            WailingCavernsRework::kDreamPlans[WailingCavernsRework::LORD_PYTHAS];
        CHECK(plan.places.normal == 1 && plan.places.heroic == 1);
        CHECK(plan.firstMs.normal == 15000 && plan.everyMs == 30000 && plan.dreamLimitMs.normal == 12000);
        CHECK(plan.firstMs.normal > Tune::kSlumberCastMs);
    }

    void TestSwingClock()
    {
        SwingClock c;
        CHECK(c.OnSwing() == 1);
        CHECK(c.OnSwing() == 2);
        CHECK(c.OnSwing() == 0);       // the third: the storm
        CHECK(c.swings == 0);
        std::uint32_t storms = 0;
        for (std::uint32_t i = 0; i < 30; ++i)
            if (c.OnSwing() == 0)
                ++storms;
        CHECK(storms == 10);
        // "about every 6 sec on his 2 sec swing"
        CHECK(Tune::kSwingsPerStorm * 2000u == 6000u);
    }

    void TestStorm()
    {
        CHECK(StormCircles(false, 1) == 6 && StormCircles(false, 40) == 6);
        CHECK(StormCircles(true, 1) == 6 && StormCircles(true, 2) == 7 && StormCircles(true, 25) == 30);
        CHECK(StormCircles(true, 0) == 6);
        CHECK(DreamExtraCircles(false, 6) == 0 && DreamExtraCircles(true, 7) == 7);
        CHECK(CircleEveryMs(6) == 500 && CircleEveryMs(5) == 500);
        CHECK(CircleEveryMs(7) == 428);
        CHECK(CircleEveryMs(30) == 100);
        CHECK(CircleEveryMs(1000) == Tune::kCircleEveryFloorMs);
        CHECK(CircleEveryMs(0) == 500);
        // the whole storm fits its 3 s window (the last circle appears by 3 s)
        for (std::uint32_t n = 1; n <= 30; ++n)
        {
            std::uint32_t const count = StormCircles(true, n);
            CHECK((count - 1) * CircleEveryMs(count) <= Tune::kStormWindowMs);
        }
        // the aimed circles: exactly 2 of 6, distinct; uniform over the 15 pairs (RB-103)
        Dice dice;
        std::map<std::uint32_t, std::uint32_t> pairs;
        std::uint32_t const trials = 15000;
        for (std::uint32_t t = 0; t < trials; ++t)
        {
            std::vector<bool> const aimed = AimedCircles(6, 2, dice);
            CHECK(aimed.size() == 6);
            std::uint32_t mask = 0;
            std::uint32_t n = 0;
            for (std::uint32_t i = 0; i < 6; ++i)
                if (aimed[i])
                {
                    mask |= 1u << i;
                    ++n;
                }
            CHECK(n == 2);
            ++pairs[mask];
        }
        CHECK(pairs.size() == 15);
        for (auto const& [mask, count] : pairs)
            CHECK(count > trials / 15 * 8 / 10 && count < trials / 15 * 12 / 10);
        // fewer circles than aimed: all aimed
        std::vector<bool> const one = AimedCircles(1, 2, dice);
        CHECK(one.size() == 1 && one[0]);
        // the heroic swing: 1 / (1 + 5% x storms)
        CHECK(Near(AttackTimeFactor(0), 1.f) && Near(AttackTimeFactor(20), 0.5f));
    }

    // A synthetic room: a 30 x 20 rectangle with a 4 x 4 hole (no floor) in it.
    FloorGrid Room()
    {
        std::vector<Vec2> const poly{ { 0.f, 0.f }, { 30.f, 0.f }, { 30.f, 20.f }, { 0.f, 20.f } };
        return BuildFloorGrid(std::span<Vec2 const>(poly), [](Vec2 c) -> std::optional<float>
        {
            if (c.x > 13.f && c.x < 17.f && c.y > 8.f && c.y < 12.f)
                return std::nullopt;
            return -79.5f;
        });
    }

    void TestFloorGrid()
    {
        FloorGrid const g = Room();
        CHECK(g.w == 30 && g.h == 20 && g.Size() == 600);
        CHECK(g.FloorCount() == 600 - 16);
        std::optional<std::size_t> const corner = g.IndexOf({ 0.5f, 0.5f });
        CHECK(corner && g.Has(*corner) && Near(g.clear[*corner], 1.f));
        std::optional<std::size_t> const hole = g.IndexOf({ 15.f, 10.f });
        CHECK(hole && !g.Has(*hole) && Near(g.clear[*hole], 0.f));
        CHECK(!g.IndexOf({ -1.f, 5.f }) && !g.IndexOf({ 31.f, 5.f }));
        // next to the hole: clearance 1; the chamfer never overstates the true distance by more than 8%
        std::optional<std::size_t> const by = g.IndexOf({ 12.5f, 10.5f });
        CHECK(by && Near(g.clear[*by], 1.f));
        for (std::size_t i = 0; i < g.Size(); ++i)
        {
            if (!g.Has(i))
                continue;
            Vec2 const c = g.Center(i);
            float exact = std::min({ c.x + 0.5f, 30.5f - c.x, c.y + 0.5f, 20.5f - c.y });
            for (std::size_t j = 0; j < g.Size(); ++j)
                if (!g.Has(j))
                    exact = std::min(exact, DungeonKit::Distance(c, g.Center(j)));
            CHECK(g.clear[i] >= exact * 0.99f - 0.01f && g.clear[i] <= exact * 1.09f + 0.01f);
        }
        // a ring keeps its band, the floor, the z band and the clearance
        Vec2 const center{ 15.f, 10.f };
        std::vector<std::size_t> const ring = CellsInRing(g, center, 5.f, 8.f, -79.5f, 8.f, 0.f);
        CHECK(!ring.empty());
        for (std::size_t i : ring)
        {
            float const d = DungeonKit::Distance(g.Center(i), center);
            CHECK(d >= 5.f && d <= 8.f && g.Has(i));
        }
        CHECK(CellsInRing(g, center, 5.f, 8.f, -60.f, 8.f, 0.f).empty());        // another level
        std::vector<std::size_t> const clear3 = CellsInRing(g, center, 0.f, 40.f, -79.5f, 8.f, 3.f);
        for (std::size_t i : clear3)
            CHECK(g.clear[i] >= 3.f);
        CHECK(clear3.size() < CellsInRing(g, center, 0.f, 40.f, -79.5f, 8.f, 0.f).size());
        CHECK(CellsInRing(g, center, 0.f, 40.f, -79.5f, 8.f, 30.f).empty());       // no cell that clear
        // uniform over the kept cells (RB-103): each of a 10-cell set within 20% of its share
        Dice dice;
        std::vector<std::size_t> const ten(ring.begin(), ring.begin() + std::min<std::size_t>(10, ring.size()));
        std::map<std::size_t, std::uint32_t> hits;
        for (std::uint32_t t = 0; t < 20000; ++t)
            ++hits[*PickCell(ten, dice)];
        CHECK(hits.size() == ten.size());
        for (auto const& [cell, n] : hits)
            CHECK(n > 20000u / ten.size() * 8 / 10 && n < 20000u / ten.size() * 12 / 10);
        CHECK(!PickCell(std::vector<std::size_t>{}, dice));
        Vec2 const j = Jitter({ 3.5f, 4.5f }, 0.f, 0.999f);
        CHECK(j.x >= 3.f && j.x <= 4.f && j.y >= 4.f && j.y <= 5.f);
    }

    void TestRodRings()
    {
        std::vector<RodRing> const n = RodRings(false);
        std::vector<RodRing> const h = RodRings(true);
        CHECK(n.size() == 3 && h.size() == 4);
        CHECK(Near(n[0].minYd, 20.f) && Near(n[0].maxYd, 25.f) && Near(n[0].clearYd, 4.f));
        CHECK(Near(n[1].minYd, 15.f) && Near(n[1].maxYd, 30.f));
        CHECK(Near(h[0].clearYd, 15.f) && Near(h[0].minYd, 20.f) && Near(h[1].clearYd, 4.f));
        CHECK(Near(n.back().clearYd, 0.f));
        // NM's default cloud and rod spot: 25 yd at bearing 160 from his spawn (inside the 130-190 floor bearings)
        Vec2 const spawn = WailingCavernsRework::kPythasSpawn.XY();
        float const d = DungeonKit::Distance(spawn, Tune::kRodDefault);
        CHECK(d >= 23.f && d <= 25.5f);
        float const b = BearingFromSpawnDeg(Tune::kRodDefault);
        CHECK(b >= 130.f && b <= 190.f);
        // the plan's portal: 15 yd at bearing 170
        WailingCavernsRework::DreamPlan const& plan =
            WailingCavernsRework::kDreamPlans[WailingCavernsRework::LORD_PYTHAS];
        float const pd = DungeonKit::Distance(spawn, plan.portal.XY());
        CHECK(pd >= 14.f && pd <= 16.f && PlanSpotFits(pd));
        float const pb = BearingFromSpawnDeg(plan.portal.XY());
        CHECK(pb >= 160.f && pb <= 185.f);
        // the default spots stand in his room
        auto const room = WailingCavernsRework::PythasArena();
        CHECK(room.Contains(Tune::kRodDefault, -77.f));
        CHECK(room.Contains(plan.portal.XY(), plan.portal.z));
        CHECK(room.Contains(spawn, WailingCavernsRework::kPythasSpawn.z));
    }

    void TestOverloadAndEye()
    {
        // 3 s or more apart: unchanged
        CHECK(OverloadLandAt(10000, std::nullopt) == 10000);
        CHECK(OverloadLandAt(10000, 13000) == 10000 && OverloadLandAt(10000, 7000) == 10000);
        // closer: 3 s after the Eye
        CHECK(OverloadLandAt(10000, 11000) == 14000);
        CHECK(OverloadLandAt(10000, 8500) == 11500);
        CHECK(OverloadLandAt(10000, 10000) == 13000);
        CHECK(EyeStartAt(20000, std::nullopt) == 20000);
        CHECK(EyeStartAt(20000, 30000) == 20000);               // lands 22.5, 7.5 s apart
        CHECK(EyeStartAt(20000, 23000) == 23500);               // would land 22.5: moved to land 26 s
        CHECK(EyeStartAt(20000, 21000) == 21500);
        // over a sweep, the two landings are never within 3 s
        for (std::uint32_t want = 0; want < 40000; want += 250)
            for (std::uint32_t eye = 0; eye < 40000; eye += 750)
            {
                std::uint32_t const o = OverloadLandAt(want, eye);
                std::uint32_t const gap = o > eye ? o - eye : eye - o;
                CHECK(gap >= Tune::kOverloadEyeGapMs);
                CHECK(o >= want);
                std::uint32_t const e = EyeStartAt(want, eye) + Tune::kEyeCastMs;
                std::uint32_t const g2 = e > eye ? e - eye : eye - e;
                CHECK(g2 >= Tune::kOverloadEyeGapMs);
            }
    }

    void TestBars()
    {
        CHECK(NextBar(false, true, true, true) == Bar::Slumber);
        CHECK(NextBar(false, false, true, true) == Bar::Clap);
        CHECK(NextBar(true, false, true, true) == Bar::Leap);
        CHECK(NextBar(true, false, false, true) == Bar::Eye);
        CHECK(NextBar(false, false, false, true) == Bar::None);     // the Eye is heroic only
        CHECK(NextBar(false, false, false, false) == Bar::None);
        CHECK(std::string(BarName(Bar::Leap)) == "leap" && std::string(BarName(Bar::None)) == "none");
        CHECK(LeapFlightMs(0.f) == Tune::kLeapFlightPadMs);
        CHECK(LeapFlightMs(30.f) == 1000 + Tune::kLeapFlightPadMs);
        CHECK(LeapFlightMs(500.f) == Tune::kLeapFlightCapMs);
        // the normal timeline: claps at 10, 30, 50 s; slumber bars at 12.5, 42.5 s: never at the same time
        for (std::uint32_t clap = 10000; clap < 120000; clap += 20000)
            for (std::uint32_t slumber = 12500; slumber < 120000; slumber += 30000)
            {
                bool const overlap = clap < slumber + Tune::kSlumberCastMs && slumber < clap + Tune::kClapWindupMs;
                CHECK(!overlap);
            }
    }

    void TestPortalRing()
    {
        Vec2 const him{ 36.8f, -241.1f };
        Vec2 const plan{ 22.0f, -238.5f };
        std::vector<Vec2> const ring = PortalRing(him, plan);
        CHECK(ring.size() == Tune::kPortalBearings);
        for (Vec2 const& p : ring)
            CHECK(Near(DungeonKit::Distance(him, p), 15.f, 0.02f));
        for (std::size_t i = 1; i < ring.size(); ++i)
            CHECK(DungeonKit::Distance(ring[i - 1], plan) <= DungeonKit::Distance(ring[i], plan) + 0.001f);
        CHECK(PlanSpotFits(15.f) && !PlanSpotFits(9.f) && !PlanSpotFits(21.f));
    }

    // Rule 18 / the spec's enrage check: "storm N has 5 + N circles ... By 110 sec that is about storm 25".
    void TestEnrage()
    {
        // His swing timer runs through a bar; a swing that comes ready during one waits for its end: about half of
        // each bar is lost (per 30 s the leap and clap 3.5 s, the Eye 2.5 s, the slumber 2.5 s: about 3.5 s).
        EnrageSim const sim = SimulateHeroicStorms(2000, 110000, 3500);
        std::printf("heroic enrage: %u storms by 110 s, the last %u circles, %u ms between the last two\n",
            sim.storms, sim.lastCircles, sim.lastGapMs);
        CHECK(sim.storms >= 20 && sim.storms <= 32);
        CHECK(sim.lastCircles == 5 + sim.storms);
        CHECK(sim.lastGapMs < 4000);
        EnrageSim const at180 = SimulateHeroicStorms(2000, 180000, 3500);
        CHECK(at180.storms > sim.storms);
        // normal: no haste, a storm every 6 s
        CHECK(Tune::kSwingsPerStorm * 2000u * 18u == 108000u);
    }

    void TestEcho()
    {
        CHECK(kStormEcho.count == 6 && kStormEcho.everyMs == 500 && Near(kStormEcho.radiusYd, 5.f));
        CHECK(kStormEcho.warnMs == 2000 && Near(kStormEcho.pct, 50.f) && kStormEcho.weakened);
        CHECK(kStormEcho.spellId == SPELL_THUNDERSTORM && kStormEcho.tag == TAG_STORM);
    }

    // D1's wiring (the Lord wiring notes) and its three pitfalls; NoAssist; the swing clock; the worlds of the shapes.
    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lord_pythas_rework.cpp");
        CHECK(!text.empty());
        CHECK(Has(text, "WailingCavernsRework::NoAssist(me);"));
        CHECK(text.find("WailingCavernsRework::NoAssist(me);") < text.find("bool const fighting = UpdateVictim();"));
        CHECK(Has(text, "LordDreamFight(me, LORD_PYTHAS)"));
        CHECK(Has(text, "_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onWake") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.portal.onClosed") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(text.find("spec.dream.onEnter") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(text, "if (_dream.HoldsEvade(me, why))"));
        CHECK(text.find("if (_dream.HoldsEvade(me, why))") < text.find("BossAI::EnterEvadeMode(why);"));
        CHECK(text.find("_dream.Reset(me);") < text.find("_Reset();"));
        CHECK(text.find("_dream.OwnerDied(me);") < text.find("BossAI::JustDied(killer);"));
        // pitfall 1: every bundle end path guarded by Armed()
        CHECK(Count(text, "if (_dream.Armed())") == 3);
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.Reset(me);"));
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.Evaded(me);"));
        CHECK(Has(text, "if (_dream.Armed())\n            _dream.OwnerDied(me);"));
        // pitfall 2: the _ending flag set before each bundle call, honored by both callbacks
        CHECK(Count(text, "_ending = true;") == 3);
        CHECK(text.find("_ending = true;") < text.find("_dream.Reset(me);"));
        CHECK(Count(text, "if (!_engaged || _ending)") == 2);
        // pitfall 3: the rod's completions queued in onDone and handled after the jobs' Update
        CHECK(Has(text, "_rodDone.push_back("));
        CHECK(text.find("_rodJobs.Update(me, diff);") < text.find("FlushRodDone();\n        UpdateStorms();"));
        CHECK(Has(text, "_dream.OnSummonDied(me, summon);") && Has(text, "_dream.Describe(d);"));
        CHECK(Has(text, "if (!fighting && !_dream.Holding(me))"));
        CHECK(Has(text, "_dream.OpenPortal(me, at)"));
        CHECK(Has(text, "DreamJob(std::move(spec))"));
        CHECK(Has(text, "_dream.World().Wake(me, planter, DungeonKit::DreamWake::Job);"));
        // the swing clock: landed or thrown, both count; the bars hold it
        CHECK(Has(text, "me->isAttackReady(BASE_ATTACK)") && Has(text, "me->resetAttackTimer(BASE_ATTACK);"));
        CHECK(Has(text, "ThrowBolt(victim);") && Has(text, "me->AttackerStateUpdate(victim);"));
        CHECK(!Has(text, "DoMeleeAttackIfReady"));
        // rule 78: the storm both worlds, its dream extras dream only; the clap, the leap, the Eye, the overload awake
        CHECK(Has(text, "dream ? DungeonKit::DreamSide::Dream : DungeonKit::DreamSide::Both"));
        CHECK(Count(text, "ApplyDreamSide(ref, DungeonKit::DreamSide::Awake);") == 4);
        // the clap's dispel reward and no kick
        CHECK(Has(text, "d.dispels.emplace_back(uint32(SPELL_THUNDERCLAP_SLOW), 1);"));
        CHECK(Has(text, "spell, uint8(0)"));
        CHECK(Has(text, "WailingCavernsTest::RegisterBoss(\"pythas\""));
        CHECK(Has(text, "void AddSC_boss_lord_pythas_rework()"));
        CHECK(Has(text, "OnBossPull(me, kKey);"));
        // never Healing Touch (ruling 35), never a WRONG look (s3.10)
        CHECK(!Has(text, "HEALING_TOUCH") && !Has(text, "15199") && !Has(text, "12437"));
        // R-1-S M1 / R-1-N M1: a bar that ended with neither hook is cleared every tick before the bar gate
        std::size_t const tick = text.find("void UpdateAI(uint32 diff) override");
        std::size_t const lost = text.find("CheckBar();", tick);
        CHECK(lost != std::string::npos);
        CHECK(lost < text.find("if (me->HasUnitState(UNIT_STATE_CASTING) || _bar.bar != Bar::None || _leap.flying "
            "|| _leap.waiting)", tick));
        CHECK(Has(text, "if (_bar.bar == Bar::None || me->FindCurrentSpellBySpellId(_bar.spell))"));
        CHECK(Has(text, "\"bar-lost\""));
    }
}

namespace
{
    // CLEAR6 bug 3 (tr-20261211-015615-1): his own leash is the room grown 5 yd; the room stays the bots' bounds.
    void TestBossLeash()
    {
        using WailingCavernsRework::PythasArena;
        using WailingCavernsRework::PythasBossLeashArena;
        DungeonKit::Arena const room = PythasArena();
        DungeonKit::Arena const leash = PythasBossLeashArena();
        float const z = -69.2f;
        CHECK(Near(WailingCavernsRework::kPythasBossLeashOutsetYd, 5.f));
        // the evade's spot (arena grip leash at=(-7.6, -254.6)) and the tank's dodge spots
        for (Vec2 const p : { Vec2{ -7.6f, -254.6f }, Vec2{ -8.9f, -254.2f }, Vec2{ -13.1f, -250.0f } })
            CHECK(leash.Contains(p, z));
        CHECK(!room.Contains({ -7.6f, -256.0f }, z) && leash.Contains({ -7.6f, -256.0f }, z));
        // every vertex and edge midpoint of the room: 4.5 yd outward is in the leash, 6 yd outward is not (the
        // south edge, where no other edge is near); the z band holds
        std::vector<Vec2> const& poly = room.regions.front().polygon;
        for (std::size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++)
        {
            Vec2 const mid{ (poly[i].x + poly[j].x) / 2.f, (poly[i].y + poly[j].y) / 2.f };
            float const len = std::hypot(poly[i].x - poly[j].x, poly[i].y - poly[j].y);
            Vec2 const n{ -(poly[i].y - poly[j].y) / len, (poly[i].x - poly[j].x) / len };
            float const side = room.Contains({ mid.x + n.x * 0.5f, mid.y + n.y * 0.5f }, z) ? -1.f : 1.f;
            CHECK(leash.Contains(poly[i], z) && leash.Contains(mid, z));
            CHECK(leash.Contains({ mid.x + side * n.x * 4.5f, mid.y + side * n.y * 4.5f }, z));
        }
        Vec2 const southMid{ 7.7f, -256.2f };
        CHECK(leash.Contains({ southMid.x, southMid.y - 4.5f }, z));
        CHECK(!leash.Contains({ southMid.x, southMid.y - 6.f }, z));
        CHECK(!leash.Contains({ -7.6f, -254.6f }, -90.f));
        std::string const text = ReadFile(SourceDir() / "boss_lord_pythas_rework.cpp");
        CHECK(Has(text, "_arena(PythasArena(), PythasLeashOptions())"));
        CHECK(Has(text, "leash.bossLeashArena = PythasBossLeashArena();"));
    }
}

namespace
{
    // R-C11 A (CLEAR6): the portal's bot Soak is MustMeet, and no awake storm circle lands over a live portal.
    void TestPortalMustMeetAndStorms()
    {
        CHECK(Tune::kPortalMustMeet);
        CHECK(Near(Tune::kStormPortalClearYd, Tune::kCircleRadiusYd + Tune::kPortalSoakYd + 1.f));
        Vec2 const portal{ 22.f, 10.f };
        CHECK(ClearOfPortal({ 0.f, 0.f }, std::nullopt));
        CHECK(ClearOfPortal({ 22.f + Tune::kStormPortalClearYd, 10.f }, portal));
        CHECK(!ClearOfPortal({ 22.f + Tune::kStormPortalClearYd - 0.1f, 10.f }, portal));
        CHECK(!ClearOfPortal(portal, portal));

        FloorGrid const g = Room();
        std::vector<std::size_t> const all = CellsInRing(g, { 15.f, 10.f }, 0.f, 20.f, -79.5f, 8.f, 0.f);
        std::vector<std::size_t> none = all;
        DropCellsNearPortal(g, none, std::nullopt);
        CHECK(none.size() == all.size());
        std::vector<std::size_t> kept = all;
        DropCellsNearPortal(g, kept, portal);
        CHECK(!kept.empty() && kept.size() < all.size());
        // every jittered spot of every kept cell keeps the circle and the Soak off the portal
        for (std::size_t i : kept)
            for (float u : { 0.f, 0.999f })
                for (float v : { 0.f, 0.999f })
                    CHECK(ClearOfPortal(Jitter(g.Center(i), u, v), portal));

        std::string const text = ReadFile(SourceDir() / "boss_lord_pythas_rework.cpp");
        CHECK(Has(text, "spec.portal.mustMeet = Tune::kPortalMustMeet;"));
        CHECK(text.find("spec.portal.mustMeet") < text.find("_dream.Arm(me, std::move(spec));"));
        CHECK(Has(text, "std::optional<Vec2> const portal = dream ? std::nullopt : LivePortal();"));
        CHECK(Has(text, "return !ClearOfPortal(V(p->GetPosition()), portal);"));
        CHECK(Has(text, "me->GetPositionZ(), portal);"));
        CHECK(Has(text, "DropCellsNearPortal(_grid, cells, avoid);"));
        CHECK(Has(text, "_portalAt = V(at);"));
    }
}

int main()
{
    TestBossLeash();
    TestPortalMustMeetAndStorms();
    TestSlice();
    TestTune();
    TestSwingClock();
    TestStorm();
    TestFloorGrid();
    TestRodRings();
    TestOverloadAndEye();
    TestBars();
    TestPortalRing();
    TestEnrage();
    TestEcho();
    TestSource();
    return Report("wailing_caverns_pythas_test");
}
