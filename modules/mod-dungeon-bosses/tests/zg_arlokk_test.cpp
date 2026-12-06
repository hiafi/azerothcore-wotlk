// Host tests for ArlokkLogic.h (Zul'Gurub D5, High Priestess Arlokk): the ids against ZulGurubRework.h, the counts at
// 10 / 20 / 30 / 40 (Marks, the pack and its growth cap, clones, the screen), the Ravage split, where she hides (25 yd
// from every Mark, on the plaza, off the pillars), the search points' cover of every hiding spot (section 7 #8 A), the
// lanes and her landing (rule 19), the gongs' cooldown, rule 30's beat table and rule 26's break-even.
#include "../src/ZulGurub/ArlokkLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgArlokk;

namespace
{
    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    // A deterministic stand-in for urand(0, n - 1).
    struct Lcg
    {
        std::uint32_t s = 12345u;
        std::uint32_t operator()(std::uint32_t n)
        {
            s = s * 1103515245u + 12345u;
            return n ? (s >> 8) % n : 0u;
        }
    };

    // Distance from (x, y) to the plaza's outline.
    float OutlineDistance(float x, float y)
    {
        float best = 1e9f;
        for (std::size_t i = 0; i < kPlazaVertexCount; ++i)
        {
            Spot const& a = kPlaza[i];
            Spot const& b = kPlaza[(i + 1) % kPlazaVertexCount];
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            float const len2 = dx * dx + dy * dy;
            float t = len2 > 0.f ? ((x - a.x) * dx + (y - a.y) * dy) / len2 : 0.f;
            t = std::max(0.f, std::min(1.f, t));
            best = std::min(best, Dist2d(x, y, a.x + t * dx, a.y + t * dy));
        }
        return best;
    }

    // Every spot of a grid over the plaza's floor (the Marks' possible spots).
    std::vector<Spot> FloorGrid(float step)
    {
        std::vector<Spot> out;
        for (float x = -11570.f; x <= -11490.f; x += step)
            for (float y = -1657.f; y <= -1599.f; y += step)
                if (InPlaza(x, y))
                    out.push_back({ x, y });
        return out;
    }

    bool AnyFloor(float, float)
    {
        return true;
    }

    // Two beats' windows [a, a + la] and [b, b + lb] meet.
    bool Meets(std::uint32_t a, std::uint32_t la, std::uint32_t b, std::uint32_t lb)
    {
        return !(a + la < b || b + lb < a);
    }
}

int main()
{
    // ---- ids ----
    CHECK(kSlot == DATA_ARLOKK);
    CHECK(kEntry == 14515u);
    CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
    CHECK(kWave == kSlotWave[kSlot]);
    CHECK(kSpellSlice.first == 215800u && kSpellSlice.last == 215869u);
    CHECK(kCreatureRange.first == 301445u && kCreatureRange.last == 301456u);
    CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
    CHECK(SPELL_MARK == kSpellSlice.first);
    CHECK(SPELL_BURST_LOOK == kSpellSlice.first + kSpellCount - 1);
    CHECK(kSpellSlice.Contains(SPELL_BURST_LOOK));
    // D5H keeps its own slice; D5's never reaches it.
    CHECK(kSpellSlice.first + kSpellCount - 1 < kSpellsArlokkHardMode.first);
    CHECK(NPC_PROWLER == 301445u && NPC_CLONE == 301446u && NPC_BURST == 301447u);
    CHECK(kCreatureRange.first + kCreatureCount <= kHardModeCreatureFirst);
    CHECK(kCreatureRange.Contains(kHardModeCreatureFirst));
    CHECK(kGongFloorEntry == 301425u && kGongStockEntry == 180526u);
    CHECK(kGongFloorGuid == kGongFloorEntry * 10u);
    CHECK(kStockShadowWordPain == 24212u);

    // ---- texts: stock 0-2 untouched, ours after them ----
    CHECK(TEXT_PULL == 3 && TEXT_MARK == 4 && TEXT_DEATH == kLastText);
    CHECK(kLastText == 13);

    // ---- tags: the Arlokk block, distinct, tag = 290 + AR - 1 ----
    {
        std::set<std::uint32_t> const tags = { TAG_HUNT, TAG_RAVAGE, TAG_SCATTER, TAG_POUNCE, TAG_SCREEN,
            TAG_SHADOW_POUNCE, TAG_LEAP, TAG_BURST };
        CHECK(tags.size() == 8);
        for (std::uint32_t t : tags)
            CHECK(t >= kFirstTag && t <= kLastTag);
        CHECK(TAG_HUNT == kFirstTag + 2 - 1 && TAG_SCREEN == kFirstTag + 6 - 1);
        CHECK(TAG_SHADOW_POUNCE == kFirstTag + 10 - 1 && TAG_BURST == kFirstTag + 12 - 1);
        CHECK(kFirstTag == 290 && kLastTag == 309);
    }

    // ---- tuning (Build spec) ----
    CHECK(Tune::kHealthPerPlayer == 225000u && Tune::kHeroicHealthPerPlayer == 255000u);
    CHECK(Tune::kCycleMs == 45000u && Tune::kHuntAtMs == 30000u && Tune::kHuntMs == 15000u);
    CHECK(Tune::kMarkAuraMs == Tune::kCycleMs + 1000u);         // rule 31: N + 1 s
    CHECK(Tune::kProwlerHealth == 8000u);
    CHECK(Near(ScatterPct(false), 60.f) && Near(ScatterPct(true), 100.f));
    CHECK(Near(PouncePct(false), 70.f) && Near(PouncePct(true), 100.f));
    CHECK(Near(AmbushPct(false), 50.f) && Near(AmbushPct(true), 100.f));
    CHECK(Near(Tune::kStrikeMarkPct, 30.f) && Near(Tune::kBitePct, 10.f));
    CHECK(Near(Tune::kLeapPct, 70.f) && Near(Tune::kBurstPct, 40.f) && Near(Tune::kShadowPouncePct, 100.f));
    CHECK(Tune::kEnrageMs == 390000u && Near(Tune::kEnragePct, 300.f));
    CHECK(Tune::kGongCooldownMs == 120000u && Tune::kGongRevealMs == 5000u && Tune::kGongBotDwellMs == 3000u);
    CHECK(Near(Tune::kFindYd, 8.f) && Near(Tune::kProwlerSeenYd, 3.f) && Near(Tune::kHideMinFromMarkYd, 25.f));

    // ---- counts at 10 / 20 / 30 / 40 (rule 11; HANDOFF section 3.6) ----
    {
        std::uint32_t const sizes[4] = { 10, 20, 30, 40 };
        std::uint32_t const marks[4] = { 1, 1, 2, 2 };
        std::uint32_t const pack[4] = { 3, 5, 8, 10 };
        std::uint32_t const heroicPack[4] = { 3, 7, 10, 13 };
        std::uint32_t const clones[4] = { 1, 2, 3, 4 };
        std::uint32_t const screen[4] = { 3, 5, 4, 5 };
        for (int i = 0; i < 4; ++i)
        {
            CHECK(MarkCount(sizes[i]) == marks[i]);
            CHECK(PackCount(sizes[i], false, 0) == pack[i]);
            CHECK(PackCount(sizes[i], true, 0) == heroicPack[i]);
            CHECK(PackCount(sizes[i], false, 3) == pack[i] + 3);
            CHECK(CloneCount(sizes[i]) == clones[i]);
            CHECK(ScreenSlots(sizes[i], marks[i]) == screen[i]);
        }
        // R-PRI-B M2: the sweep stops at her find on normal; on heroic only once the clones are found or at the lock.
        CHECK(!SweepDone(false, false, 0, false) && SweepDone(false, true, 0, false));
        CHECK(SweepDone(false, true, 2, false));
        CHECK(!SweepDone(true, true, 2, false) && !SweepDone(true, false, 0, false) && SweepDone(true, true, 0, false));
        CHECK(SweepDone(true, false, 4, true) && SweepDone(false, false, 0, true));
        // 45 prowlers in six cycles at 20 (0.36 million after GAP-1; the spec's 0.68); heroic 57 (0.46 million).
        std::uint32_t normal = 0;
        std::uint32_t heroic = 0;
        for (std::uint32_t c = 0; c < 6; ++c)
        {
            normal += PackCount(20, false, c);
            heroic += PackCount(20, true, c);
        }
        CHECK(normal == 45u && normal * Tune::kProwlerHealth == 360000u);
        CHECK(heroic == 57u && heroic * Tune::kProwlerHealth == 456000u);
        // Rule 26: the growth is capped; at 40 heroic the cap is not reached by the enrage's cycle (8).
        CHECK(PackCount(20, false, 1000) == Tune::kPackCap);
        CHECK(PackCount(40, true, CycleAt(Tune::kEnrageMs)) < Tune::kPackCap);
        CHECK(PackCount(40, true, 0xFFFFFFFFu) == Tune::kPackCap);
        CHECK(ScreenSlots(80, 1) == Tune::kScreenMax);
    }

    // ---- the pack's times: one at a time through the troll window ----
    for (std::uint32_t n : { 1u, 3u, 5u, 13u, 30u })
    {
        std::uint32_t last = 0;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            std::uint32_t const t = PackSpawnMs(i, n);
            CHECK(t >= Tune::kPackFirstMs && t <= Tune::kPackLastMs && t < Tune::kHuntAtMs);
            if (i)
                CHECK(t > last);
            last = t;
        }
        if (n > 1)
            CHECK(PackSpawnMs(n - 1, n) == Tune::kPackLastMs);
    }

    // ---- the Ravage split ----
    CHECK(Near(RavageTotalPct(20, 1), 300.f));
    CHECK(Near(RavageSharePct(20, 1, 20), 15.f));
    CHECK(Near(RavageSharePct(20, 1, 1), 300.f));
    CHECK(Near(RavageSharePct(20, 1, 6), 50.f));
    CHECK(Near(RavageSharePct(20, 1, 0), 0.f));
    CHECK(Near(RavageTotalPct(40, 2), 300.f));          // question 1: two Marks share the raid's total
    CHECK(Near(RavageTotalPct(30, 2), 225.f));
    CHECK(Near(RavageTotalPct(10, 1), 150.f));

    // ---- the plaza ----
    CHECK(InPlaza(kArlokkHome.x, kArlokkHome.y));
    CHECK(InPlaza(kGongOfBethekk.x + 1.f, kGongOfBethekk.y));
    CHECK(InPlaza(kGongFloor.x, kGongFloor.y));
    CHECK(InPlaza(kArlokkSummon.x, kArlokkSummon.y));
    // The altar of Bethekk (moved in game 2026-12-06) stands in the nook's corner by the door, 1 yd past the
    // outline: the outline frames the fight, and the altar is used out of combat.
    CHECK(!InPlaza(-11492.87f, -1600.28f));
    CHECK(InPlaza(-11495.f, -1601.f));
    CHECK(InPlaza(kArlokkHome.x, kArlokkHome.y, kFloorZ));
    CHECK(!InPlaza(-11516.2f, -1648.1f, 49.5f));         // the gallery gong is above the floor's band
    CHECK(!InPlaza(-11600.f, -1628.f));
    for (Spot const& s : kEntryEast)
        CHECK(InPlaza(s.x, s.y) && s.y < -1625.f);
    for (Spot const& s : kEntryWest)
        CHECK(InPlaza(s.x, s.y) && s.y > -1625.f);
    CHECK(Near(kGongFloor.x, -11516.2f) && Near(kGongFloor.y, -1648.1f));

    // ---- where she hides ----
    std::vector<Spot> const& candidates = HideCandidates();
    CHECK(candidates.size() > 500);
    for (Spot const& c : candidates)
    {
        CHECK(InHideRegion(c.x, c.y));
        CHECK(InPlaza(c.x, c.y));
        CHECK(!NearPillar(c.x, c.y));
        CHECK(OutlineDistance(c.x, c.y) >= 2.9f);        // rule 19: clear of the walls
    }
    {
        // One Mark anywhere on the floor: a spot 25 yd from it always exists (NM 5: at least 1,630 sq yd).
        Lcg rng;
        std::uint32_t worstFit = 100000;
        std::vector<Spot> const floor = FloorGrid(2.f);
        for (Spot const& m : floor)
        {
            std::optional<Spot> const s = PickHideSpot({ m }, {}, {}, rng, AnyFloor);
            CHECK(s.has_value());
            if (s)
                CHECK(Dist2d(s->x, s->y, m.x, m.y) >= Tune::kHideMinFromMarkYd);
            std::uint32_t fit = 0;
            for (Spot const& c : candidates)
                if (Dist2d(c.x, c.y, m.x, m.y) >= Tune::kHideMinFromMarkYd)
                    ++fit;
            worstFit = std::min(worstFit, fit);
        }
        CHECK(worstFit >= 100);                           // never a handful of spots: a real hunt
        // Two Marks (30 and 40 players) on a coarser grid, she and four clones: every pick 25 yd from both Marks and
        // 12 yd apart when the plaza allows it.
        std::vector<Spot> const coarse = FloorGrid(8.f);
        std::uint32_t full = 0;
        std::uint32_t pairs = 0;
        for (std::size_t a = 0; a < coarse.size(); ++a)
            for (std::size_t b = a + 1; b < coarse.size(); b += 3)
            {
                ++pairs;
                std::vector<Spot> const marks = { coarse[a], coarse[b] };
                std::vector<Spot> taken;
                for (int k = 0; k < 5; ++k)
                {
                    std::optional<Spot> const s = PickHideSpot(marks, taken, {}, rng, AnyFloor);
                    CHECK(s.has_value());
                    if (!s)
                        break;
                    taken.push_back(*s);
                }
                bool ok = taken.size() == 5;
                for (std::size_t i = 0; ok && i < taken.size(); ++i)
                {
                    for (Spot const& m : marks)
                        ok = ok && Dist2d(taken[i].x, taken[i].y, m.x, m.y) >= Tune::kHideMinFromMarkYd;
                    for (std::size_t j = 0; j < i; ++j)
                        ok = ok && Dist2d(taken[i].x, taken[i].y, taken[j].x, taken[j].y) >= Tune::kHideSpacingYd;
                }
                if (ok)
                    ++full;
            }
        CHECK(pairs > 100);
        CHECK(full * 10 >= pairs * 8);                    // at least 80% of the two-Mark layouts fit everything
        // A player standing on the preferred spots pushes her off them; a floor check that refuses is respected.
        std::vector<Spot> const players = { { -11520.f, -1630.f }, { -11530.f, -1645.f } };
        for (int k = 0; k < 50; ++k)
        {
            std::optional<Spot> const s = PickHideSpot({ { -11560.f, -1628.f } }, {}, players, rng, AnyFloor);
            CHECK(s && Dist2d(s->x, s->y, players[0].x, players[0].y) >= Tune::kHideMinFromPlayerYd
                && Dist2d(s->x, s->y, players[1].x, players[1].y) >= Tune::kHideMinFromPlayerYd);
        }
        auto westOnly = [](float, float y) { return y > -1615.f; };
        for (int k = 0; k < 50; ++k)
        {
            std::optional<Spot> const s = PickHideSpot({ { -11560.f, -1628.f } }, {}, {}, rng, westOnly);
            CHECK(s && s->y > -1615.f);
        }
        auto none = [](float, float) { return false; };
        CHECK(!PickHideSpot({ { -11560.f, -1628.f } }, {}, {}, rng, none).has_value());
    }

    // ---- the search points (section 7 #8 A): every hiding spot within 6 yd of one, none in a pillar ----
    {
        std::vector<Spot> const points = SearchPoints();
        CHECK(points.size() >= 40 && points.size() <= 60);
        for (Spot const& p : points)
        {
            CHECK(InPlaza(p.x, p.y));
            CHECK(PillarDistance(p.x, p.y) >= Tune::kPillarClearYd - 0.01f);
        }
        float worst = 0.f;
        for (Spot const& c : candidates)
        {
            float best = 1e9f;
            for (Spot const& p : points)
                best = std::min(best, Dist2d(c.x, c.y, p.x, p.y));
            worst = std::max(worst, best);
        }
        CHECK(worst <= Tune::kSearchCoverYd);
        CHECK(Tune::kSearchCoverYd <= Tune::kFindYd - 2.f);  // BM-Z2's sweptYd 2
    }

    // ---- lanes ----
    {
        Lane const lane = PounceLane({ 0.f, 0.f }, { 20.f, 0.f });
        CHECK(Near(lane.length, 30.f) && Near(lane.width, Tune::kPounceWidthYd));
        CHECK(InLane(lane, 10.f, 3.9f) && InLane(lane, 29.9f, 0.f) && InLane(lane, 0.f, 0.f));
        CHECK(!InLane(lane, 10.f, 4.2f) && !InLane(lane, 30.5f, 0.f) && !InLane(lane, -1.f, 0.f));
        Lane const shadow = ShadowPounceLane({ 0.f, 0.f }, { 0.f, 10.f });
        CHECK(Near(shadow.length, 95.f) && Near(shadow.width, 6.f));
        CHECK(InLane(shadow, 2.9f, 90.f) && !InLane(shadow, 3.1f, 50.f));
        Lane const none{ { 1.f, 1.f }, { 1.f, 1.f }, 10.f, 8.f };
        CHECK(!InLane(none, 1.f, 1.f));
        Spot const p = LanePoint(lane, 25.f);
        CHECK(Near(p.x, 25.f) && Near(p.y, 0.f));
        CHECK(InCircle({ 0.f, 0.f }, 10.f, 6.f, 8.f) && !InCircle({ 0.f, 0.f }, 10.f, 7.f, 8.f));
        // Her landing after a Pounce (rule 19): on the plaza, 2 yd in, off the pillars, along the lane.
        Lcg rng;
        std::vector<Spot> const floor = FloorGrid(6.f);
        for (std::size_t k = 0; k < 400; ++k)
        {
            Spot const her = candidates[rng(std::uint32_t(candidates.size()))];
            Spot const mark = floor[rng(std::uint32_t(floor.size()))];
            if (Dist2d(her.x, her.y, mark.x, mark.y) < 1.f)
                continue;
            Lane const l = PounceLane(her, mark);
            Spot const land = PounceLanding(l);
            bool const atMark = Near(land.x, mark.x) && Near(land.y, mark.y);
            CHECK(InPlaza(land.x, land.y));
            CHECK(atMark || OutlineDistance(land.x, land.y) >= Tune::kLandInsetYd - 0.01f);
            CHECK(atMark || !NearPillar(land.x, land.y));
            CHECK(atMark || InLane(l, land.x, land.y));
        }
    }

    // ---- the gongs ----
    CHECK(GongReady(std::nullopt, 0));
    CHECK(!GongReady(std::optional<std::uint32_t>(1000), 120999));
    CHECK(GongReady(std::optional<std::uint32_t>(1000), 121000));

    // ---- rule 30: the beats of one cycle (ms into it) ----
    {
        std::vector<std::uint32_t> const pain = PainTimes();
        CHECK(pain.size() == 5 && pain.front() == 3000 && pain.back() == 27000);
        for (std::uint32_t t : pain)
            CHECK(PhaseAt(t) == Phase::Troll);
        CHECK(PhaseAt(Tune::kGougeAtMs) == Phase::Troll);
        CHECK(PhaseAt(Tune::kHuntAtMs) == Phase::Hunt && PhaseAt(Tune::kCycleMs - 1) == Phase::Hunt);
        CHECK(LeapTimes(false).empty());
        std::vector<std::uint32_t> const leaps = LeapTimes(true);
        CHECK(leaps.size() == 2);
        for (std::uint32_t t : leaps)
        {
            // A leap's window (warning to landing) meets neither the Gouge (and its 2 s stun) nor the vanish.
            CHECK(!Meets(t, Tune::kLeapWarnMs, Tune::kGougeAtMs, Tune::kGougeStunMs));
            CHECK(t + Tune::kLeapWarnMs < Tune::kHuntAtMs);
            CHECK(Tune::kLeapFlightMs < Tune::kLeapWarnMs);
        }
        CHECK(!Meets(leaps[0], Tune::kLeapWarnMs, leaps[1], Tune::kLeapWarnMs));
        // The pack keeps to the troll window; the lock comes 2 s before the strike, inside the hunt.
        CHECK(Tune::kPackLastMs < Tune::kHuntAtMs);
        CHECK(Tune::kCycleMs - Tune::kLockBeforeStrikeMs > Tune::kHuntAtMs);
        // The hard enrage (6:30) falls on cycle 8's vanish: she is hidden for its first 15 s.
        CHECK(CycleAt(Tune::kEnrageMs) == 8 && MsInCycle(Tune::kEnrageMs) == Tune::kHuntAtMs);
        CHECK(CycleAt(0) == 0 && MsInCycle(44999) == 44999 && CycleAt(45000) == 1);
    }

    // ---- rule 26 / rule 20: the pack against the bots' rate (about 700 DPS on adds per 3 damage dealers) ----
    {
        CHECK(Near(BotAddDps(14), 3266.67f, 0.01f));
        // 14 bot damage dealers at 20 kill about 12.25 prowlers (8,000, GAP-1) in a 30 s troll window: normal keeps
        // up through cycle 7 (12) and first falls behind in the enrage's cycle 8 (13); heroic through cycle 5 (12),
        // the spec's six-cycle kill, behind from cycle 6. The spec's 15,000 fell behind at cycle 2 (H the pull).
        CHECK(PackBreakEvenCycle(20, false, 14) == 8);
        CHECK(PackBreakEvenCycle(20, false, 14) == CycleAt(Tune::kEnrageMs));
        CHECK(PackBreakEvenCycle(20, true, 14) == 6);
        CHECK(PackBreakEvenCycle(10, false, 7) == 4);
        CHECK(PackBreakEvenCycle(40, false, 30) > CycleAt(Tune::kEnrageMs));
    }

    return Report("zg_arlokk_test");
}
