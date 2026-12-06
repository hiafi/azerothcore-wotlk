// Host tests for ArlokkHardModeLogic.h (Zul'Gurub D5H, Bethekk): the ids against ZulGurubRework.h and D5's header,
// hard mode at least heroic, the endless pack's clock (never below the heroic's pack, ruling 106's 9 a cycle at 20),
// the Marks' count and pick, the Gaze (the spec's 133 s and 33 s), the Feast's Mark, the Shroud's bots' spot (rule
// 19), the phase 2 beats (rule 30) and the rule 20 / 26 numbers.
#include "../src/ZulGurub/ArlokkHardModeLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <set>

using namespace ZulGurubRework;
using namespace ZgArlokkHardMode;

namespace
{
    // A deterministic rand(n) for the picks.
    struct Seq
    {
        std::uint32_t state = 12345;
        std::uint32_t operator()(std::uint32_t n)
        {
            state = state * 1103515245u + 12345u;
            return n ? (state >> 8) % n : 0;
        }
    };

    void Ids()
    {
        CHECK(kBossSlot == DATA_ARLOKK);
        CHECK(kKillSlot == HardModeKillSlot(DATA_ARLOKK));
        CHECK(IsHardModeKillSlot(kKillSlot));
        CHECK(HardModeBoss(kKillSlot) == DATA_ARLOKK);
        CHECK(std::strcmp(kKey, kHardModeKeys[kKillSlot - kHardModeSlotBase]) == 0);
        CHECK(kSpellSlice.first == 215870u && kSpellSlice.last == 215899u);
        CHECK(SPELL_BETHEKK_LOOK == kSpellSlice.first);
        CHECK(SPELL_GAZE_MIRROR == kSpellSlice.first + kSpellCount - 1);
        CHECK(kSpellSlice.first + kSpellCount - 1 <= kSpellSlice.last);
        // The slice sits right after D5's.
        CHECK(kSpellSlice.first == ZgArlokk::kSpellSlice.last + 1);
        // The creature: the top of Arlokk's range, D5H's 301452-301456.
        CHECK(NPC_SHROUD == 301452u);
        CHECK(NPC_SHROUD >= ZgArlokk::kHardModeCreatureFirst && NPC_SHROUD <= ZgArlokk::kCreatureRange.last);
        CHECK(NPC_SHROUD + kCreatureCount - 1 <= ZgArlokk::kCreatureRange.last);
        // Texts after D5's 13; tags in Arlokk's block, above D5's.
        CHECK(TEXT_BETHEKK_RISES == 14 && TEXT_GAZE_NARROWS == 15 && TEXT_FEAST == 16 && TEXT_MARKS_PASS == 17);
        CHECK(kFirstText == ZgArlokk::kLastText + 1);
        for (std::uint32_t tag : { TAG_SHROUD, TAG_SHROUD_BAIT, TAG_SHROUD_COVER })
        {
            CHECK(tag > ZgArlokk::TAG_BURST && tag <= ZgArlokk::kLastTag);
            CHECK(tag != ZgArlokk::TAG_HUNT && tag != ZgArlokk::TAG_SCREEN);
        }
        CHECK(TAG_SHROUD == 290 + 16 - 1);
        CHECK(kMarkSpells[0] == SPELL_MARK_RED && kMarkSpells[1] == SPELL_MARK_BLUE);
        CHECK(kMarkSpells[2] == SPELL_MARK_GREEN);
    }

    void AtLeastHeroic()
    {
        CHECK(Tune::kHealthPerPlayer >= ZgArlokk::Tune::kHeroicHealthPerPlayer);
        CHECK(Tune::kBurstPct >= ZgArlokk::Tune::kBurstPct);
        // 6.0 million at 20 and Bethekk's 3.6 million (HANDOFF section 3.6: 9.60M together).
        CHECK(std::uint64_t(Tune::kHealthPerPlayer) * 20 == 6000000u);
        CHECK(std::uint64_t(Tune::kBethekkHealthPerPlayer) * 20 == 3600000u);
        CHECK(Tune::kEnrageMs == 8u * 60u * 1000u);
        // The endless pack never brings fewer in a cycle than the heroic's pack of that cycle, at every size.
        for (std::uint32_t clamped = 10; clamped <= 40; ++clamped)
            for (std::uint32_t cycle = 0; cycle < 16; ++cycle)
            {
                CHECK(EndlessPerCycle(clamped, cycle) >= ZgArlokk::PackCount(clamped, true, cycle));
                // Never slower than 1 per 10 every 10 s.
                CHECK(EndlessIntervalMs(clamped, cycle) <= Tune::kEndlessEveryMs / PerK(clamped, Tune::kEndlessPerK));
                CHECK(EndlessIntervalMs(clamped, cycle) > 0);
            }
    }

    void EndlessPack()
    {
        // Ruling 106 at 20: 2 every 10 s = one every 5 s = 9 a cycle against the heroic's 7.
        CHECK(EndlessIntervalMs(20, 0) == 5000);
        CHECK(EndlessPerCycle(20, 0) == 9);
        CHECK(ZgArlokk::PackCount(20, true, 0) == 7);
        CHECK(EndlessPerCycle(20, 2) == 9);
        // From cycle 3 the heroic would bring 10: the gap shortens to keep up.
        CHECK(EndlessPerCycle(20, 3) == 10);
        CHECK(EndlessIntervalMs(20, 3) == 4500);
        // At 10: one every 10 s (4 whole a cycle, the heroic's 3 to 4 at the start); at 40: 4 every 10 s.
        CHECK(EndlessIntervalMs(10, 0) == 10000);
        CHECK(EndlessPerCycle(10, 0) == 4);
        CHECK(EndlessIntervalMs(40, 0) == 2500);
        CHECK(EndlessPerCycle(40, 0) == 18);
        // Rule 26: the cap is D5's 30 alive.
        CHECK(Tune::kAliveCap == 30);
        // Rule 20: at 20 the bots (14 damage dealers) kill about 18.4 prowlers a cycle with all their add damage on
        // them (D5's 8,000 after GAP-1; 9.8 at the spec's 15,000), against 9 a cycle: about half their add damage.
        float const bots = BotProwlersPerCycle(14);
        CHECK(bots > 18.3f && bots < 18.5f);
        CHECK(float(EndlessPerCycle(20, 0)) < bots);
        // The spec's 45% a cycle at 20 from the 5% hits (9 deaths).
        CHECK(std::lround(Tune::kPackDeathPct * float(EndlessPerCycle(20, 0))) == 45);
    }

    void Marks()
    {
        CHECK(MarkCount(20) == 3);
        CHECK(MarkCount(10) == 1);
        CHECK(MarkCount(30) == 4);
        CHECK(MarkCount(40) == 6);
        CHECK(Tune::kMarkAuraMs == Tune::kMarkPassMs + 1000);
        // New players first: of 6 candidates (2 marked now, 1 tank-spec), 3 Marks are the 3 unmarked non-tanks.
        std::vector<MarkCandidate> c = { { false, true }, { false, false }, { true, false }, { false, false },
            { false, true }, { false, false } };
        Seq rand;
        for (int round = 0; round < 20; ++round)
        {
            std::vector<std::size_t> const pick = PickMarks(c, 3, rand);
            CHECK(pick.size() == 3);
            std::set<std::size_t> const got(pick.begin(), pick.end());
            CHECK(got == (std::set<std::size_t>{ 1, 3, 5 }));
        }
        // Too few new players: the marked-now non-tanks next, then the tank-spec player, never more than asked.
        std::vector<std::size_t> const four = PickMarks(c, 4, rand);
        CHECK(four.size() == 4);
        std::set<std::size_t> const got4(four.begin(), four.end());
        CHECK(got4.count(1) && got4.count(3) && got4.count(5));
        CHECK(!got4.count(2));
        std::vector<std::size_t> const all = PickMarks(c, 10, rand);
        CHECK(all.size() == c.size());
        CHECK(all.back() == 2);     // the tank-spec player last
        CHECK(PickMarks({}, 3, rand).empty());
    }

    void Gaze()
    {
        // SPEC "The math": three Marks hidden the whole time fill it in 133 s; three in the open in 33 s.
        CHECK(BeatsToFill(0, 3) == 134);
        CHECK(BeatsToFill(3, 0) == 34);
        CHECK(BeatsToFill(1, 0) == 100);
        CHECK(BeatsToFill(0, 0) == 0);
        GazeTrack g;
        std::uint32_t warned = 0;
        std::uint32_t beats = 0;
        GazeStep step;
        while (!step.full && beats < 1000)
        {
            step = g.Beat(0, 3);
            warned += step.warned ? 1 : 0;
            ++beats;
        }
        CHECK(beats == 134);
        CHECK(warned == 1);
        CHECK(g.Value() == 100);
        // It never falls and stops at 100.
        g.Beat(3, 0);
        CHECK(g.Value() == 100 && g.Full());
        // The Feast resets it and arms the emote again.
        g.Reset();
        CHECK(g.Value() == 0 && !g.Full());
        std::uint32_t warned2 = 0;
        for (int i = 0; i < 34; ++i)
            warned2 += g.Beat(3, 0).warned ? 1 : 0;
        CHECK(warned2 == 1 && g.Full());
        // A quarter at a time: one hidden Mark for 3 beats is still 0, the 4th makes 1.
        g.Reset();
        g.Beat(0, 1);
        g.Beat(0, 1);
        g.Beat(0, 1);
        CHECK(g.Value() == 0 && g.Quarters() == 3);
        g.Beat(0, 1);
        CHECK(g.Value() == 1);
        // Set (the GM command): 80 counts the emote as given.
        g.Set(80);
        CHECK(g.Value() == 80);
        CHECK(!g.Beat(1, 0).warned);
        g.Set(500);
        CHECK(g.Value() == 100 && g.Full());
    }

    void Feast()
    {
        Seq rand;
        // One in the open first.
        std::vector<MarkView> m = { { true, true }, { true, false }, { true, true } };
        for (int i = 0; i < 20; ++i)
        {
            std::optional<std::size_t> const p = PickFeast(m, rand);
            CHECK(p && *p == 1);
        }
        // All hidden: one of them; dead ones never.
        m = { { true, true }, { false, false }, { true, true } };
        for (int i = 0; i < 20; ++i)
        {
            std::optional<std::size_t> const p = PickFeast(m, rand);
            CHECK(p && (*p == 0 || *p == 2));
        }
        m = { { false, false }, { false, true } };
        CHECK(!PickFeast(m, rand));
        CHECK(!PickFeast({}, rand));
        // Fed: 10 stacks at most (rule 26), 25% each.
        CHECK(Tune::kFedCap == 10);
        CHECK(std::lround(Tune::kFedPct) == 25);
    }

    void Shroud()
    {
        // From her tank spot near the plaza's middle the bots' spot is 15 yd away, on the floor, off the pillars and
        // 2 yd inside the outline (rule 19), nearest the carrier.
        Spot const boss{ -11530.f, -1628.f };
        Spot const carrier{ -11530.f, -1610.f };
        std::optional<Spot> const s = ShroudSpot(boss, carrier, {});
        CHECK(s.has_value());
        if (s)
        {
            CHECK(std::fabs(ZgArlokk::Dist2d(s->x, s->y, boss.x, boss.y) - Tune::kShroudFromBossYd) < 0.01f);
            CHECK(ZgArlokk::InPlaza(s->x, s->y));
            CHECK(ZgArlokk::PlazaEdgeDistance(s->x, s->y) >= Tune::kShroudEdgeYd);
            CHECK(!ZgArlokk::NearPillar(s->x, s->y));
            CHECK(ZgArlokk::Dist2d(s->x, s->y, carrier.x, carrier.y) < 5.f);
            // A second one keeps 10 yd off the first (the cover moves).
            std::optional<Spot> const t = ShroudSpot(boss, carrier, { *s });
            CHECK(t.has_value());
            if (t)
                CHECK(ZgArlokk::Dist2d(t->x, t->y, s->x, s->y) >= Tune::kShroudSpacingYd);
        }
        // Every spot it offers anywhere on the plaza's grid is on the floor (rule 19).
        std::uint32_t offered = 0;
        for (float x = -11555.f; x <= -11505.f; x += 5.f)
            for (float y = -1655.f; y <= -1602.f; y += 5.f)
            {
                if (!ZgArlokk::InPlaza(x, y))
                    continue;
                std::optional<Spot> const p = ShroudSpot(Spot{ x, y }, Spot{ x + 3.f, y }, {});
                if (!p)
                    continue;
                ++offered;
                CHECK(ZgArlokk::InPlaza(p->x, p->y) && ZgArlokk::PlazaEdgeDistance(p->x, p->y) >= Tune::kShroudEdgeYd
                    && !ZgArlokk::NearPillar(p->x, p->y));
            }
        CHECK(offered > 50);
        // A boss in the spur's tip still finds one (the spur is 15 wide, the body 15 yd north of its tip).
        CHECK(ShroudSpot(Spot{ -11562.f, -1628.f }, Spot{ -11560.f, -1628.f }, {}).has_value());
    }

    void Beats()
    {
        // Rule 30 (the report's table): baits at 0, 15, 30, 45 s; clouds at 2-22, 17-37, 32-52 s; cover from 2 s on
        // with one or two standing; Marks pass at 0, 30, 60 s; Rend every 5 s.
        CHECK(ShroudBaitAt(0) == 0 && ShroudBaitAt(1) == 15000 && ShroudBaitAt(2) == 30000);
        CHECK(!CoverAt(0) && !CoverAt(1999));
        for (std::uint32_t ms = 2000; ms < 240000; ms += 250)
        {
            CHECK(CoverAt(ms));
            std::uint32_t const n = CloudsAt(ms);
            CHECK(n >= 1 && n <= 2);
        }
        CHECK(CloudsAt(18000) == 2 && CloudsAt(23000) == 1);
        // A pass (every 30 s) always finds a cloud standing for the new Marks to reach.
        for (std::uint32_t pass = Tune::kMarkPassMs; pass < 240000; pass += Tune::kMarkPassMs)
            CHECK(CoverAt(pass));
        // Rend: 3 stacks in 10 s (0, 5, 10), each refreshing 10 s; the other tank's turn (10 s more) outlasts them.
        CHECK(Tune::kRendEveryMs * (Tune::kRendSwapStacks - 1) <= Tune::kRendMs);
        CHECK(Tune::kRendEveryMs * Tune::kRendSwapStacks >= Tune::kRendMs);
        CHECK(Tune::kRendCap >= Tune::kRendSwapStacks);
        // The Feast's leap is shorter than a beat (one Feast at a time).
        CHECK(Tune::kFeastLeapMs < 1000);
    }
}

int main()
{
    Ids();
    AtLeastHeroic();
    EndlessPack();
    Marks();
    Gaze();
    Feast();
    Shroud();
    Beats();
    return Report("zg_arlokk_hard_mode_test");
}
