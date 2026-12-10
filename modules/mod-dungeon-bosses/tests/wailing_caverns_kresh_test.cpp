// Host tests for KreshLogic.h (Wailing Caverns D2, Kresh 3653): the spell slice, tags (drill row 3's block) and texts;
// the tuning against the Build spec (docs/dungeons/wailing-caverns-rework.md S:713-733) and the handoff's digest and
// section 10 rulings; the teaching-tier floors; the chain's legs (heroic Ricochet, Unbroken, the technical ceiling);
// the flip rule (every leg 30 yd or more); the slide cadence; the lanes in his corridor (wall, edge, pad, the channel's
// long runs and the cave's short ones); the picks (farthest, deep water, the bots' baiter); the spin's push; the rule
// 18 cycle numbers; the file pins (NoAssist, the slot, the arena guard, rule 47, the stun by SetControlled, never a
// stun spell, the relative-angle collision, the test shell).
#include "../src/WailingCaverns/KreshLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace WcKresh;
using DungeonKit::Distance;
using DungeonKit::Vec2;
namespace R = WailingCavernsRework;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns" / file);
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

    float Deg(float d)
    {
        return d * DungeonKit::kPi / 180.f;
    }

    void TestIds()
    {
        // the slice is D2's, every spell inside it, 14 used
        CHECK(kSpellSlice.first == 219520 && kSpellSlice.last == 219559);
        CHECK(R::kSpellsKresh.first == kSpellSlice.first && R::kSpellsKresh.last == kSpellSlice.last);
        std::set<std::uint32_t> spells{ SPELL_KR_ANCIENT_SHELL, SPELL_KR_ANCIENT_SHELL_H, SPELL_KR_SLIDE_CAST,
            SPELL_KR_RICOCHET_CAST, SPELL_KR_SLIDE_HIT, SPELL_KR_SLIDE_LOOK, SPELL_KR_FLIPPED, SPELL_KR_CAVERN_QUAKE,
            SPELL_KR_QUAKE_LOOK, SPELL_KR_SPIN_CAST, SPELL_KR_SPIN_HIT, SPELL_KR_CRUSHING_BITE,
            SPELL_KR_CHURNING_WATER, SPELL_KR_UNBROKEN };
        CHECK(spells.size() == kSpellsUsed);
        for (std::uint32_t id : spells)
            CHECK(kSpellSlice.Contains(id));
        CHECK(*spells.begin() == 219520 && *spells.rbegin() == 219533);
        // no shared spell of S0 or KT-WC, no other boss's slice
        for (std::uint32_t id : spells)
        {
            CHECK(!R::kSpellsShared.Contains(id) && !R::kSpellsKit.Contains(id));
            CHECK(!R::kSpellsAnacondra.Contains(id) && !R::kSpellsCobrahn.Contains(id));
        }

        // drill row 3's tag block (660-669), distinct
        std::set<std::uint32_t> tags{ TAG_KR_SLIDE, TAG_KR_RICOCHET, TAG_KR_CHURN, TAG_KR_SPIN, TAG_KR_BAIT_LINE };
        CHECK(tags.size() == 5);
        for (std::uint32_t tag : tags)
            CHECK(tag >= kTagFirst && tag <= kTagLast);
        CHECK(kTagFirst == 660 && kTagLast == 669);

        // texts: four new emotes, 0-based
        CHECK(EMOTE_KR_SLIDE == 0 && EMOTE_KR_FLIP == 1 && EMOTE_KR_SHORT == 2 && EMOTE_KR_SPIN == 3);
        CHECK(kTextCount == 4);

        // the slot, the entry, the script name and the file
        CHECK(R::BOSS_KRESH == 2 && R::NPC_KRESH == 3653);
        CHECK(std::string(R::kBossScriptNames[R::BOSS_KRESH]) == "boss_kresh_rework");
        CHECK(std::string(R::kBossKeys[R::BOSS_KRESH]) == "kresh");
        CHECK(R::SectionOf(R::BOSS_KRESH) == R::SECTION_NORTH);
    }

    void TestTuning()
    {
        // KR1 the shell: -50% / -75%; on his back +100% (double)
        CHECK(Near(Tune::kShellTakenPct.normal, -50.f) && Near(Tune::kShellTakenPct.heroic, -75.f));
        CHECK(Near(Tune::kFlippedTakenPct, 100.f));
        // KR2 the slide: first 10 s, every 20 s, 2.5 s wind-up, later legs 1.5 s, 6 yd, 40% / 60%, flip at 30 yd
        CHECK(Tune::kSlideFirstMs == 10000 && Tune::kSlideEveryMs == 20000);
        CHECK(Tune::kSlideWindupMs == 2500 && Tune::kLegWarnMs == 1500);
        CHECK(Near(Tune::kLaneWidthYd, 6.f));
        CHECK(Near(Tune::kLanePct.normal, 40.f) && Near(Tune::kLanePct.heroic, 60.f));
        CHECK(Near(Tune::kFlipRunYd, 30.f));
        // the ray reaches the channel's longest lane (108 yd, NAVMESH)
        CHECK(Tune::kRayYd >= 108.f);
        // KR3 quake 5% / 8%
        CHECK(Near(Tune::kQuakePct.normal, 5.f) && Near(Tune::kQuakePct.heroic, 8.f));
        // KR4 / KR5: 8 s on his back, the spin's 2 s circle of 8 yd in its last 2 s, 30% / 60%
        CHECK(Tune::kFlipMs == 8000 && Tune::kSpinWarnMs == 2000 && Tune::kSpinAtMs == 6000);
        CHECK(Near(Tune::kSpinRadiusYd, 8.f));
        CHECK(Near(Tune::kSpinPct.normal, 30.f) && Near(Tune::kSpinPct.heroic, 60.f));
        CHECK(Tune::kSpinPushYd > 0.f && Tune::kSpinPushYd <= 6.f);   // "a short knockback"
        // KR6 the bite: about 20% of the tank row (a guess, s7 #29 A), slower than his stock 2 s swing
        CHECK(Near(Tune::kBitePct.normal, 20.f) && Near(Tune::kBitePct.heroic, 20.f));
        CHECK(Tune::kBiteEveryMs > 2000);
        // KR7 heroic: churn 5 s at 20% a second, technical ceiling above any clean kill's legs (4 to 5 slides)
        CHECK(Tune::kChurnMs == 5000 && Tune::kChurnTickMs == 1000 && Near(Tune::kChurnPct, 20.f));
        CHECK(Tune::kLegCeiling >= 10);
        // the heroic value order against normal (S:663-665)
        CHECK(-Tune::kShellTakenPct.heroic > -Tune::kShellTakenPct.normal);
        CHECK(Tune::kLanePct.heroic > Tune::kLanePct.normal);
        CHECK(Tune::kQuakePct.heroic > Tune::kQuakePct.normal);
        CHECK(Tune::kSpinPct.heroic > Tune::kSpinPct.normal);
        // rule 81: the ladder (40% needs 2 s, 30% needs 1.5 s) and the 1.5 s floor
        CHECK(Tune::kSlideWindupMs >= 2000 && Tune::kSpinWarnMs >= 1500);
        CHECK(Tune::kSlideWindupMs >= R::kWarningFloorMs && Tune::kSpinWarnMs >= R::kWarningFloorMs);
        // a leg every 3 s on heroic (S:674): warning plus a 52 yd run
        CHECK(Tune::kLegWarnMs + SlideMs(52.f) <= 3100);
        // the deep-water rule (rule 5 as substituted)
        CHECK(Near(Tune::kDeepWaterYd, 1.5f) && !TooDeep(1.5f) && TooDeep(1.6f) && !TooDeep(0.f));
        // the baiter's stand stays inside the healer's 36.5 yd from the tank on him
        CHECK(Tune::kBaitMaxRangeYd + Tune::kBaitLeadYd <= 36.5f);
        CHECK(Tune::kBaitMaxRangeYd >= 20.f);
    }

    void TestLegs()
    {
        // normal: always one leg, whatever the slide count or Unbroken
        for (std::uint32_t n = 0; n < 10; ++n)
            for (std::uint32_t u = 0; u < 5; ++u)
            {
                LegCount const c = LegsFor(false, n, u);
                CHECK(c.legs == 1 && !c.ceilingHit);
            }
        // heroic: slide N has N legs, plus one per Unbroken stack
        CHECK(LegsFor(true, 1, 0).legs == 1);
        CHECK(LegsFor(true, 2, 0).legs == 2);
        CHECK(LegsFor(true, 5, 0).legs == 5);
        CHECK(LegsFor(true, 3, 2).legs == 5);
        CHECK(LegsFor(true, 0, 0).legs == 1);      // a `.dbtest` slide before the count
        // no design cap: the technical ceiling only, flagged
        CHECK(LegsFor(true, Tune::kLegCeiling, 0).legs == Tune::kLegCeiling && !LegsFor(true, Tune::kLegCeiling, 0)
            .ceilingHit);
        LegCount const over = LegsFor(true, Tune::kLegCeiling, 1);
        CHECK(over.legs == Tune::kLegCeiling && over.ceilingHit);
        // the leg count rises every slide (the enrage, S:651)
        for (std::uint32_t n = 1; n < Tune::kLegCeiling; ++n)
            CHECK(LegsFor(true, n + 1, 0).legs == LegsFor(true, n, 0).legs + 1);
    }

    void TestFlip()
    {
        CHECK(!FlipEarned({}));
        CHECK(FlipEarned({ 30.f }));
        CHECK(FlipEarned({ 88.f }));
        CHECK(!FlipEarned({ 29.9f }));
        CHECK(!FlipEarned({ 0.f }));
        // ruling 25: every leg 30 yd or more; one short leg and the whole chain is wasted
        CHECK(FlipEarned({ 40.f, 31.f, 30.f }));
        CHECK(!FlipEarned({ 40.f, 12.f, 60.f }));
        CHECK(!FlipEarned({ 40.f, 60.f, 29.f }));
    }

    void TestCadence()
    {
        // every 20 s from a slide's start when the chain ended early (normal, no flip: ~4 s)
        CHECK(NextSlideDue(10000, 14000) == 30000);
        // a flip: the spin ends ~13 s after the start, the next still 20 s after it
        CHECK(NextSlideDue(10000, 10000 + 2500 + 3000 + 8000) == 30000);
        // a long heroic chain pushes it: 6 s after the chain's end
        CHECK(NextSlideDue(10000, 10000 + 25000) == 10000 + 25000 + Tune::kAfterChainMs);
        // never earlier than the 20 s
        for (std::uint64_t end = 10000; end < 60000; end += 500)
            CHECK(NextSlideDue(10000, end) >= 30000 && NextSlideDue(10000, end) >= end + Tune::kAfterChainMs);
        // the normal flip cycle fits the spec's 20 s (S:647): wind-up, a 108 yd run, 8 s on his back, the gap
        CHECK(Tune::kSlideWindupMs + SlideMs(108.f) + Tune::kFlipMs + Tune::kAfterChainMs <= 20000);
    }

    void TestLanes()
    {
        DungeonKit::Arena const corridor = R::KreshArena();
        float const z = -106.f;
        Vec2 const spawn = R::kKreshSpawn.XY();

        // a lane from his spawn: the wall first (a short collision), the lane ends there, he stops 1 yd short
        Lane const shortLane = LaneFrom(corridor, spawn, Deg(330.f), 18.f, z);
        CHECK(Near(shortLane.length, 18.f) && Near(shortLane.run, 17.f) && !shortLane.atEdge);
        CHECK(Near(Distance(shortLane.from, shortLane.to), 18.f, 0.05f));
        CHECK(Near(Distance(spawn, SlideEnd(shortLane)), 17.f, 0.05f));
        CHECK(!FlipEarned({ shortLane.run }));

        // NAVMESH: the spawn's best lane is 40 yd at bearing 330: a flip
        Lane const best = LaneFrom(corridor, spawn, Deg(330.f), 40.f, z);
        CHECK(best.run >= Tune::kFlipRunYd || best.atEdge);

        // down the channel from (-7.0, 207.7): 108 yd is reachable inside the corridor (south along the path)
        Vec2 const channel{ -7.0f, 207.7f };
        CHECK(corridor.Contains(channel, z));
        float const south = DungeonKit::BearingTo(channel, Vec2{ -16.9f, 143.1f });
        Lane const longLane = LaneFrom(corridor, channel, south, 60.f, z);
        CHECK(Near(longLane.length, 60.f) && !longLane.atEdge && FlipEarned({ longLane.run }));

        // the corridor's edge stops a lane the wall would not (a ray out of the water band's region): flagged
        Lane const edge = LaneFrom(corridor, spawn, Deg(90.f), Tune::kRayYd, z);
        CHECK(edge.atEdge && edge.length < Tune::kRayYd);
        CHECK(corridor.Contains(edge.to, z) || edge.length == 0.f);
        // ... and the end it gives stays on the corridor (sampled every half yard)
        for (float t = 0.f; t <= edge.length; t += 0.5f)
            CHECK(corridor.Contains(DungeonKit::Advance(spawn, edge.bearing, t), z));

        // the ray is capped at kRayYd; a lane never runs past it
        Lane const capped = LaneFrom(corridor, channel, south, 500.f, z);
        CHECK(capped.length <= Tune::kRayYd + 0.01f);

        // against the wall already: no run (an impact on the spot)
        Lane const flat = LaneFrom(corridor, spawn, Deg(330.f), 1.5f, z);
        CHECK(flat.run == 0.f && Near(flat.length, 1.5f));
        Lane const none = LaneFrom(corridor, spawn, Deg(330.f), 0.f, z);
        CHECK(none.length == 0.f && none.run == 0.f);

        // off the corridor (a floor above, Anacondra's): nothing
        CHECK(ArenaRun(corridor, spawn, 0.f, 20.f, -88.f) == 0.f);
        Lane const off = LaneFrom(corridor, spawn, 0.f, 30.f, -88.f);
        CHECK(off.length == 0.f && off.run == 0.f);

        // the travel time at 35 yd/s
        CHECK(SlideMs(35.f) == 1000 && SlideMs(0.f) == 0 && SlideMs(-3.f) == 0);
    }

    void TestPicks()
    {
        // the farthest player, the tank and the healer included
        std::vector<Candidate> c(4);
        c[0] = { 10, 3.f, 0.f, false, true, false, true };     // the tank on him
        c[1] = { 11, 25.f, 0.f, true, false, true, false };    // the healer
        c[2] = { 12, 31.f, 0.f, true, false, false, false };   // a ranged bot
        c[3] = { 13, 8.f, 0.f, false, false, false, true };    // a melee human
        CHECK(PickFarthest(c) == std::optional<std::size_t>(2));
        // in water over 1.5 yd deep: never aimed at
        c[2].waterDepth = 2.0f;
        CHECK(PickFarthest(c) == std::optional<std::size_t>(1));
        c[2].waterDepth = 1.4f;
        CHECK(PickFarthest(c) == std::optional<std::size_t>(2));
        // ties to the lowest guid
        std::vector<Candidate> tie{ { 21, 20.f, 0.f, false, false, false, false },
            { 20, 20.f, 0.f, false, false, false, false } };
        CHECK(PickFarthest(tie) == std::optional<std::size_t>(1));
        // only the tank: the tank (a mechanic includes the tank)
        std::vector<Candidate> solo{ { 5, 2.f, 0.f, false, true, false, true } };
        CHECK(PickFarthest(solo) == std::optional<std::size_t>(0));
        // nobody (all deep): none (rule 15 retries)
        std::vector<Candidate> deep{ { 5, 2.f, 3.f, false, true, false, true } };
        CHECK(!PickFarthest(deep));
        CHECK(!PickFarthest({}));

        // CLEAR1-DIAG-KRESH: the farthest player the lane reaches (lane + 1 yd >= distance); a farther one behind a
        // bank (run 4's Nadelania, 25.6 yd, a 5.9 yd lane) loses to a nearer one the lane reaches
        std::vector<Candidate> r(3);
        r[0] = { 30, 3.f, 0.f, true, true, false, true, 3.f };         // the tank on him
        r[1] = { 31, 19.5f, 0.f, true, false, true, false, 69.f };     // the healer down a long lane
        r[2] = { 32, 25.6f, 0.f, true, false, false, false, 5.9f };    // behind the bank notch
        CHECK(PickFarthest(r) == std::optional<std::size_t>(1));
        CHECK(Reaches(r[1]) && !Reaches(r[2]));
        // the slack: a lane 1 yd short still reaches; 1.1 yd short does not
        r[2].reach = 24.6f;
        CHECK(PickFarthest(r) == std::optional<std::size_t>(2));
        r[2].reach = 24.5f;
        CHECK(PickFarthest(r) == std::optional<std::size_t>(1));
        // reached but too deep: still never aimed at; the farthest reached one wins
        r[1].waterDepth = 2.f;
        CHECK(PickFarthest(r) == std::optional<std::size_t>(0));
        // nobody reached: the plain farthest (a lane is always drawn, rule 15)
        r[0].reach = 0.f;
        r[1] = { 31, 19.5f, 0.f, true, false, true, false, 2.f };
        CHECK(PickFarthest(r) == std::optional<std::size_t>(2));

        // the bots' baiter: a ranged damage dealer bot, lowest guid; sticky
        std::vector<Candidate> b{
            { 40, 2.f, 0.f, true, true, false, false },     // bot tank: never
            { 41, 10.f, 0.f, true, false, true, false },    // bot healer
            { 43, 12.f, 0.f, true, false, false, false },   // ranged bot
            { 42, 15.f, 0.f, true, false, false, false },   // ranged bot, lower guid
            { 44, 5.f, 0.f, true, false, false, true },     // melee bot
            { 30, 20.f, 0.f, false, false, false, false },  // a ranged human: never (bots only)
        };
        CHECK(PickBaiter(b, 0) == std::optional<std::size_t>(3));
        CHECK(PickBaiter(b, 43) == std::optional<std::size_t>(2));    // sticky within the tier
        CHECK(PickBaiter(b, 41) == std::optional<std::size_t>(3));    // a healer carrier loses it to a ranged bot
        // no ranged bot: the healer bot; no healer: a melee bot; only the tank: none
        std::vector<Candidate> noRanged{ b[0], b[1], b[4], b[5] };
        CHECK(PickBaiter(noRanged, 0) == std::optional<std::size_t>(1));
        std::vector<Candidate> meleeOnly{ b[0], b[4], b[5] };
        CHECK(PickBaiter(meleeOnly, 0) == std::optional<std::size_t>(1));
        std::vector<Candidate> tankOnly{ b[0], b[5] };
        CHECK(!PickBaiter(tankOnly, 0));
        // a ranged bot in deep water is skipped
        std::vector<Candidate> wet{ b[2], b[3] };
        wet[1].waterDepth = 2.f;
        CHECK(PickBaiter(wet, 0) == std::optional<std::size_t>(0));
    }

    void TestPush()
    {
        Vec2 const boss{ 0.f, 0.f };
        Vec2 const p{ 3.f, 0.f };
        Vec2 const t = PushTarget(boss, p, 1.f);
        CHECK(Near(t.x, 3.f + Tune::kSpinPushYd) && Near(t.y, 0.f));
        CHECK(Distance(boss, t) > Distance(boss, p));
        // on his spot: along the fallback bearing
        Vec2 const f = PushTarget(boss, boss, DungeonKit::kPi / 2.f);
        CHECK(Near(f.x, 0.f) && Near(f.y, Tune::kSpinPushYd));
        // a push from inside the spin's circle lands outside it
        for (float r = 0.5f; r <= Tune::kSpinRadiusYd; r += 0.5f)
            CHECK(Distance(boss, PushTarget(boss, Vec2{ r, 0.f }, 0.f)) > r + Tune::kSpinPushYd - 0.01f);
    }

    void TestNumbers()
    {
        // S:647: per 20 s cycle with a flip 12 x 0.5 + 8 x 2 = 22; without 20 x 0.5 = 10
        CHECK(Near(FullDamageSeconds(false, 12.f, 8.f), 22.f));
        CHECK(Near(FullDamageSeconds(false, 20.f, 0.f), 10.f));
        // S:696: heroic 0.8 = (17 x 0.25 + 8 x 2) / 25
        CHECK(Near(FullDamageSeconds(true, 17.f, 8.f) / 25.f, 0.81f, 0.01f));
        // section 3.6: normal built 35,000 (x2.0 of 17,500), heroic 350,000
        CHECK(R::Health::kKresh.normal == 35000 && R::Health::kKresh.heroic == 350000);
        // normal at the spec's group DPS (222): about 159 s with flips, 315 s without
        float const withFlips = 35000.f / (222.f * 0.9f * FullDamageSeconds(false, 12.f, 8.f) / 20.f);
        float const noFlips = 35000.f / (222.f * 0.9f * FullDamageSeconds(false, 20.f, 0.f) / 20.f);
        CHECK(withFlips > 150.f && withFlips < 170.f);
        CHECK(noFlips > 2.f * withFlips);
        // heroic at 4,625 group DPS x 0.85: about 111 s (the spec's 110)
        float const heroic = 350000.f / (4625.f * 0.85f * FullDamageSeconds(true, 17.f, 8.f) / 25.f);
        CHECK(heroic > 100.f && heroic < 125.f);
    }

    void TestSourcePins()
    {
        std::string const cpp = ReadSource("boss_kresh_rework.cpp");
        CHECK(!cpp.empty());
        // rule 29, the slot, the arena guard, rule 47
        CHECK(Contains(cpp, "WailingCavernsRework::NoAssist(me);"));
        CHECK(Contains(cpp, "BossAI(creature, BOSS_KRESH)"));
        CHECK(Contains(cpp, "_arena(KreshArena(), LeashOptions(kKey))"));
        CHECK(Contains(cpp, "_arena.Update(me, diff)"));
        CHECK(Contains(cpp, "me->SetFullHealth();"));
        CHECK(Contains(cpp, "OnBossPull(me, kKey);"));
        // #26 B amended + #28 A: the stun is the script's state, never a stun aura his set would strip or block
        CHECK(Contains(cpp, "me->SetControlled(true, UNIT_STATE_STUNNED);"));
        CHECK(Contains(cpp, "me->SetControlled(false, UNIT_STATE_STUNNED);"));
        CHECK(!Contains(cpp, "AddAura(SPELL_KR_FLIPPED"));
        // BM-W1: the relative-angle collision form, never the five-argument overload
        CHECK(Contains(cpp, "GetFirstCollisionPosition(Tune::kRayYd, bearing - me->GetOrientation())"));
        CHECK(!Contains(cpp, "GetFirstCollisionPosition(me->GetPositionX()"));
        // CLEAR1-DIAG-KRESH: the aim pick measures each lane's reach, and both lane logs carry dist= and reach=
        CHECK(Contains(cpp, "PickFarthest(Candidates(players, true))"));
        CHECK(Contains(cpp, "c.reach = AimLane(player).length;"));
        CHECK(Contains(cpp, "\"slide\", Acore::StringFormat(\"n={} legs={} aim={} tank={} dist={:.1f} reach={}"));
        CHECK(Contains(cpp, "\"ricochet\", Acore::StringFormat(\"leg={}/{} aim={} tank={} dist={:.1f} reach={}"));
        // #10 A: LongestRay on a carried line (a Bait carries no drop rule)
        CHECK(Contains(cpp, "LongestRay(") && Contains(cpp, "NoTelegraph()") && Contains(cpp, "KeepFarthest("));
        // the faction is never changed (s10 #14 B)
        CHECK(!Contains(cpp, "SetFaction("));
        // the stock melee is replaced by the bite
        CHECK(!Contains(cpp, "DoMeleeAttackIfReady"));
        // rule 11 / RB-19: no registration inside a resolve callback (the spin's hits are queued)
        CHECK(Contains(cpp, "_pushes"));
        // the test shell
        CHECK(Contains(cpp, "WailingCavernsTest::RegisterBoss(\"kresh\""));
        CHECK(Contains(cpp, "RegisterDungeonReworkCreatureAI(boss_kresh_rework"));
        CHECK(Contains(cpp, "void AddSC_boss_kresh_rework()"));
        // every tag the fight registers is posted live (rule 29)
        for (char const* tag : { "TAG_KR_SLIDE", "TAG_KR_RICOCHET", "TAG_KR_CHURN", "TAG_KR_SPIN",
            "TAG_KR_BAIT_LINE" })
            CHECK(Contains(cpp, tag));
        // rule 76: nothing of section 2 or the dream
        for (char const* foreign : { "BOSS_PYTHAS", "BOSS_SKUM", "BOSS_SERPENTIS", "BOSS_VERDAN", "DATA_FRAGMENT",
            "DATA_AWAKENING", "FangLordDream", "Dream" })
            CHECK(!Contains(cpp, foreign));
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestLegs();
    TestFlip();
    TestCadence();
    TestLanes();
    TestPicks();
    TestPush();
    TestNumbers();
    TestSourcePins();
    return Report("wailing_caverns_kresh_test");
}
