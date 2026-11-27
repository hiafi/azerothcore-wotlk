// Host tests for MakersLightsLogic.h (Uldaman D3, the Makers' Lights: SP IR1, IR2, HM1, HM3; s7 #8 A, #26 (f) A,
// #27 A; rules 22, 43; RB-36): the colors, their spells in D3's slice, the 2 / 3 split with the tank and the healer
// apart, a late joiner's color, the hammer's outcome table and soak count, the discs, the marker switch, the tags.
#include "../src/Uldaman/MakersLightsLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <set>

using namespace MakersLights;

namespace
{
    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::size_t CountOf(std::vector<Color> const& v, Color c)
    {
        return std::size_t(std::count(v.begin(), v.end(), c));
    }

    std::vector<Member> Group(std::size_t n, std::size_t tank, std::size_t healer)
    {
        std::vector<Member> m(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            m[i].id = 1000 + i;
            m[i].tank = i == tank;
            m[i].healer = i == healer;
        }
        return m;
    }

    void TestColors()
    {
        CHECK(Other(Color::Holy) == Color::Arcane && Other(Color::Arcane) == Color::Holy);
        CHECK(Other(Color::None) == Color::None);
        CHECK(std::string(ColorName(Color::Holy)) == "holy" && std::string(ColorName(Color::Arcane)) == "arcane");
        CHECK(AuraOf(Color::Holy) == SPELL_INFUSION_HOLY && AuraOf(Color::Arcane) == SPELL_INFUSION_ARCANE);
        CHECK(AuraOf(Color::None) == 0);
    }

    void TestSpells()
    {
        std::set<std::uint32_t> const ids{ SPELL_INFUSION_HOLY, SPELL_INFUSION_ARCANE, SPELL_HAMMER_SHARE_HOLY,
            SPELL_HAMMER_SHARE_ARCANE, SPELL_HAMMER_OTHER_HOLY, SPELL_HAMMER_OTHER_ARCANE, SPELL_HAMMER_FALL_LOOK,
            SPELL_HAMMER_BURST_LOOK };
        CHECK(ids.size() == 8);
        for (std::uint32_t id : ids)
            CHECK(UldamanRework::kSpellsIronaya.Contains(id));
        CHECK(SPELL_INFUSION_HOLY == 214820 && SPELL_INFUSION_ARCANE == 214821);     // pinned by S0's contract
        CHECK(ShareSpellOf(Color::Holy) == SPELL_HAMMER_SHARE_HOLY);
        CHECK(ShareSpellOf(Color::Arcane) == SPELL_HAMMER_SHARE_ARCANE);
        CHECK(OtherColorSpellOf(Color::Holy) == SPELL_HAMMER_OTHER_HOLY);
        CHECK(OtherColorSpellOf(Color::Arcane) == SPELL_HAMMER_OTHER_ARCANE);
        CHECK(kInfusionAuraMs > kInfusionReassertMs);
    }

    // IR1: five players, 2 and 3, tank and healer apart, everyone colored, reproducible, both sides take the three.
    void TestSplitOfFive()
    {
        bool holyBig = false;
        bool arcaneBig = false;
        bool tankHoly = false;
        bool tankArcane = false;
        for (std::uint32_t seed = 1; seed <= 3000; ++seed)
        {
            std::size_t const tank = seed % 5;
            std::size_t const healer = (seed / 5 + 1 + tank) % 5;
            std::vector<Member> const m = Group(5, tank, healer == tank ? (tank + 1) % 5 : healer);
            std::vector<Color> const c = AssignColors(m, seed);
            CHECK(c.size() == 5);
            CHECK(CountOf(c, Color::None) == 0);
            std::size_t const holy = CountOf(c, Color::Holy);
            CHECK(holy == 2 || holy == 3);
            holyBig = holyBig || holy == 3;
            arcaneBig = arcaneBig || holy == 2;
            std::size_t t = 5;
            std::size_t h = 5;
            for (std::size_t i = 0; i < 5; ++i)
            {
                if (m[i].tank)
                    t = i;
                if (m[i].healer)
                    h = i;
            }
            CHECK(t < 5 && h < 5 && c[t] != c[h]);
            tankHoly = tankHoly || c[t] == Color::Holy;
            tankArcane = tankArcane || c[t] == Color::Arcane;
            CHECK(AssignColors(m, seed) == c);     // reproducible
        }
        CHECK(holyBig && arcaneBig);
        CHECK(tankHoly && tankArcane);
    }

    // Other sizes: as even as it goes; tank and healer apart from two players up; nobody flagged works.
    void TestSplitOtherSizes()
    {
        CHECK(AssignColors({}, 7).empty());
        for (std::size_t n = 1; n <= 12; ++n)
            for (std::uint32_t seed = 1; seed <= 200; ++seed)
            {
                std::vector<Color> const c = AssignColors(Group(n, 0, n > 1 ? n - 1 : n), seed);
                std::size_t const holy = CountOf(c, Color::Holy);
                std::size_t const arcane = CountOf(c, Color::Arcane);
                CHECK(holy + arcane == n);
                CHECK(holy == n / 2 || holy == (n + 1) / 2);
                if (n > 1)
                    CHECK(c[0] != c[n - 1]);
                std::vector<Color> const plain = AssignColors(Group(n, n, n), seed);
                CHECK(CountOf(plain, Color::None) == 0);
            }
        // One member flagged both: counts as the tank; a second healer is not forced apart.
        std::vector<Member> both = Group(5, 0, 5);
        both[0].healer = true;
        CHECK(CountOf(AssignColors(both, 3), Color::None) == 0);
    }

    void TestJoiner()
    {
        CHECK(ColorForJoiner(2, 3, false) == Color::Holy);
        CHECK(ColorForJoiner(3, 2, true) == Color::Arcane);
        CHECK(ColorForJoiner(2, 2, true) == Color::Holy);
        CHECK(ColorForJoiner(2, 2, false) == Color::Arcane);
    }

    // IR2 numbers (SP Build spec): normal 75 split, 40 other color, 25 unsoaked; heroic 100, 45, 40.
    void TestHammerOutcome()
    {
        CHECK(Near(SoakSharePct(75.f, 2), 37.5f) && Near(SoakSharePct(75.f, 3), 25.f) && SoakSharePct(75.f, 0) == 0.f);
        HammerOutcome o = HammerOutcomeFor(0, 75.f, 25.f);
        CHECK(o.unsoaked && Near(o.pctEach, 25.f));
        o = HammerOutcomeFor(3, 75.f, 25.f);
        CHECK(!o.unsoaked && Near(o.pctEach, 25.f));
        o = HammerOutcomeFor(1, 75.f, 25.f);
        CHECK(!o.unsoaked && Near(o.pctEach, 75.f));     // alone: the shared ceiling (SP)
        o = HammerOutcomeFor(1, 100.f, 40.f);
        CHECK(!o.unsoaked && Near(o.pctEach, 100.f));    // heroic alone: the stacked failure (SP)
        o = HammerOutcomeFor(0, 100.f, 40.f);
        CHECK(o.unsoaked && Near(o.pctEach, 40.f));
        // SP's failing path check: three soakers at 25% (75 in all) beat 25% on five (125).
        CHECK(3 * HammerOutcomeFor(3, 75.f, 25.f).pctEach < 5 * HammerOutcomeFor(0, 75.f, 25.f).pctEach);
        CHECK(SoakCountFor(0) == 1 && SoakCountFor(2) == 2 && SoakCountFor(3) == 3 && SoakCountFor(400) == 40);
        CHECK(kHammerSharedBarMs < 1000 && kHammerResolveGraceMs >= 500 && kHammerFallLeadMs < 3000);
    }

    void TestLooks()
    {
        CHECK(DISPLAY_HOLY_DISC == 90870 && DISPLAY_ARCANE_DISC == 90871);   // V's _visuals.py
        CHECK(DiscDisplayOf(Color::Holy) == DISPLAY_HOLY_DISC && DiscDisplayOf(Color::Arcane) == DISPLAY_ARCANE_DISC);
        CHECK(Near(DiscScale(8.f), 8.f / 4.8f) && Near(DiscScale(4.8f), 1.f));
        CHECK(MarkerOf(Color::Holy) == kHolyMarker && MarkerOf(Color::Arcane) == Marker::Purple);
        CHECK(kHolyMarker == Marker::Yellow || kHolyMarker == Marker::White);    // s7 #27 A: the one switch
    }

    void TestTags()
    {
        HammerTags const ironaya = TagsFor(UldamanRework::NPC_IRONAYA);
        CHECK(ironaya.soak == 40 && ironaya.zone == 41);     // STAGE-G1 Bars: Soak/40, Zone/41
        HammerTags const archaedas = TagsFor(UldamanRework::NPC_ARCHAEDAS);
        CHECK(archaedas.soak == 0 && archaedas.zone == 0);   // D9H names its pair
        // R-1-S1B queue: HammerSpec::soakTag / zoneTag win over the owner's default, each on its own.
        HammerTags t = HammerTagsOf(UldamanRework::NPC_ARCHAEDAS, 120u, 121u);
        CHECK(t.soak == 120 && t.zone == 121);
        t = HammerTagsOf(UldamanRework::NPC_IRONAYA, std::nullopt, std::nullopt);
        CHECK(t.soak == 40 && t.zone == 41);
        t = HammerTagsOf(UldamanRework::NPC_IRONAYA, 122u, std::nullopt);
        CHECK(t.soak == 122 && t.zone == 41);
    }

    // R-1-S1B m2 (ruling 33): a hammer due while the owner casts (Archaedas's Tremor) falls with no bar when the spec
    // says so, or when there is no bar spell; Ironaya (a bar, no fall-over) is still refused and retries.
    void TestBar()
    {
        CHECK(HammerBarFor(true, false, false, false) == HammerBar::Own);
        CHECK(HammerBarFor(true, false, true, false) == HammerBar::Refuse);
        CHECK(HammerBarFor(true, false, true, true) == HammerBar::None);
        CHECK(HammerBarFor(false, false, true, false) == HammerBar::None);
        CHECK(HammerBarFor(false, false, false, false) == HammerBar::None);
        CHECK(HammerBarFor(true, true, true, false) == HammerBar::None);    // the pair rides the first's bar
        CHECK(HammerBarFor(true, true, false, false) == HammerBar::None);
    }
}

int main()
{
    TestColors();
    TestSpells();
    TestSplitOfFive();
    TestSplitOtherSizes();
    TestJoiner();
    TestHammerOutcome();
    TestLooks();
    TestTags();
    TestBar();
    return Report("uldaman_makers_lights_test");
}
