// Host tests for IronayaLogic.h (Uldaman D3, Ironaya 7228: SP IR0-IR6, rulings 15, 16, 36; s7 #11 A, #13 B, #14 A,
// #26 (e) and (f) A; s3.6, s3.8; rules 24, 39, 45; RB-17, RB-36): her spells and tags, the spec's numbers, the beats,
// the runes beside the pillars (and their floor share), carriers and the spare rule, the Brand's end, Wrath of Light's
// chain and its color double, the Conduit's spot and the hard mode's human call.
#include "../src/Uldaman/IronayaLogic.h"
#include "check.h"
#include <cmath>
#include <set>

using namespace UldamanIronaya;
using MakersLights::Color;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        std::set<std::uint32_t> const own{ SPELL_HAMMER_BAR, SPELL_JUDGMENT, SPELL_JUDGMENT_BEAM, SPELL_SHIELD,
            SPELL_SANCTIFIED, SPELL_JUDGED, SPELL_JUDGMENT_HIT, SPELL_STONE_PULSE, SPELL_WRATH_OF_THE_MAKERS,
            SPELL_EXPOSED, SPELL_MAKERS_BRAND, SPELL_MAKERS_BRAND_TICK, SPELL_WRATH_OF_LIGHT, SPELL_WRATH_OF_LIGHT_HIT,
            SPELL_ARCING_SMASH_HEROIC, SPELL_CONDUIT_RISE };
        std::set<std::uint32_t> const lights{ MakersLights::SPELL_INFUSION_HOLY, MakersLights::SPELL_INFUSION_ARCANE,
            MakersLights::SPELL_HAMMER_SHARE_HOLY, MakersLights::SPELL_HAMMER_SHARE_ARCANE,
            MakersLights::SPELL_HAMMER_OTHER_HOLY, MakersLights::SPELL_HAMMER_OTHER_ARCANE,
            MakersLights::SPELL_HAMMER_FALL_LOOK, MakersLights::SPELL_HAMMER_BURST_LOOK };
        CHECK(own.size() == 16);
        for (std::uint32_t id : own)
        {
            CHECK(kSpellsIronaya.Contains(id));
            CHECK(!lights.count(id));
        }
        CHECK(SPELL_ARCING_SMASH_STOCK == 8374);
        CHECK(DISPLAY_CONDUIT == 90877);    // V's _visuals.py
        CHECK(UldamanRework::NPC_KEEPERS_CONDUIT == 301220 && UldamanRework::NPC_RUNE_STALKER == 301221);
        CHECK(YELL_DEATH == 7 && SAY_RELEASE == 0 && EMOTE_CONDUIT == 5 && YELL_CONDUIT_KILLED == 6);
    }

    // STAGE-G1 Bars (owner G1): 40 Soak, 41 Zone, 42 Stack, 43 Zone reported, 44 Spread, 45 Zone; block 40-59.
    void TestTags()
    {
        CHECK(TAG_HAMMER_SOAK == 40 && TAG_HAMMER_OTHER == 41 && TAG_RUNE == 42 && TAG_STONE == 43
            && TAG_WRATH_OF_LIGHT == 44 && TAG_CONDUIT == 45);
        for (std::uint32_t t : kDrillTags)
            CHECK(t >= kTagBlockFirst && t <= kTagBlockLast);
    }

    // SP Build spec numbers (heroic per SP Heroic and ruling 36), health from UldamanRework.h (S0).
    void TestNumbers()
    {
        using namespace Tune;
        CHECK(kHammerFirstMs(false) == 10000 && kHammerEveryMs(false) == 20000 && kHammerEveryMs(true) == 15000);
        CHECK(kHammerCastMs == 3000 && Near(kHammerRadiusYd, 8.f));
        CHECK(Near(kHammerSoakPct(false), 75.f) && Near(kHammerSoakPct(true), 100.f));
        CHECK(Near(kHammerOtherColorPct(false), 40.f) && Near(kHammerOtherColorPct(true), 45.f));
        CHECK(Near(kHammerUnsoakedPct(false), 25.f) && Near(kHammerUnsoakedPct(true), 40.f));
        CHECK(kJudgmentFirstMs(false) == 30000 && kJudgmentEveryMs(false) == 45000 && kJudgmentEveryMs(true) == 40000);
        CHECK(kJudgmentChannelMs == 12000 && kJudgmentFallMs == 3000);
        CHECK(Near(kRuneRadiusYd(false), 5.f) && Near(kRuneRadiusYd(true), 4.f));
        CHECK(Near(kJudgedPct(false), 35.f) && Near(kJudgedPct(true), 45.f));
        CHECK(Near(kStonePulsePct(false), 8.f) && Near(kStonePulsePct(true), 12.f) && kStonePulseMs == 2000);
        CHECK(kStoneMs == 2000 && kExposedMs == 6000 && Near(kExposedTakenPct, 25.f));
        CHECK(Near(kWrathOfTheMakersPct(false), 40.f) && Near(kWrathOfTheMakersPct(true), 60.f));
        CHECK(kBrandFirstMs == 6000 && kBrandEveryMs == 15000 && kBrandMs == 12000 && kBrandTickMs == 2000);
        CHECK(Near(kBrandTickPct(false), 5.f) && Near(kBrandTickPct(true), 8.f));
        CHECK(kWrathFirstMs == 12000 && kWrathEveryMs == 12000 && kWrathCastMs == 2000 && kWrathMaxJumps == 4);
        CHECK(Near(kWrathHopYd, 8.f) && Near(kWrathPct, 30.f) && Near(kWrathOtherColorPct, 60.f));
        CHECK(kWrathOffHammerMs == 6000);
        CHECK(Near(kConduitDistanceYd, 12.f) && Near(kSmashHeroicTankPct, 10.f));
        CHECK(kConduitScale >= 2.f && kConduitScale <= 3.f);
        CHECK(kSmashFirstMinMs == 7000 && kSmashFirstMaxMs == 9000 && kSmashMinMs == 6000 && kSmashMaxMs == 10000);
        // s3.6: the absorbs and the Conduit by the build's factors (S0's header; RB-16: never restated here).
        CHECK(UldamanRework::Health::kShieldOfTheMakers.normal == 10500);
        CHECK(UldamanRework::Health::kShieldOfTheMakers.heroic == 37333);
        CHECK(UldamanRework::Health::kKeepersConduit == 16000);
        // The warning floor (SYS 4): every bar and the fall.
        CHECK(kHammerCastMs >= kWarningFloorMs && kJudgmentFallMs >= kWarningFloorMs
            && kWrathCastMs >= kWarningFloorMs);
        CHECK(kStonePulseMs >= kWarningFloorMs);
    }

    void TestBeats()
    {
        CHECK(NextDue(10000, 20000, 10000) == 30000);
        CHECK(NextDue(10000, 20000, 25000) == 35000);       // RB-17: a late beat never comes back at once
        CHECK(HammersAt(false, 0) == 1 && HammersAt(false, 5) == 1);
        CHECK(HammersAt(true, 0) == 1 && HammersAt(true, 1) == 2 && HammersAt(true, 7) == 2);
        CHECK(HammerColor(Color::Holy, 0) == Color::Holy && HammerColor(Color::Holy, 1) == Color::Arcane
            && HammerColor(Color::Holy, 2) == Color::Holy);
        // Paused in Judgment, and never so close before one that it would land inside it.
        CHECK(HammerMayStart(10000, 10000, 30000, false));
        CHECK(!HammerMayStart(10000, 10000, 30000, true));
        CHECK(!HammerMayStart(27000, 26000, 30000, false));
        CHECK(HammerMayStart(26000, 26000, 30000, false));
        CHECK(!HammerMayStart(9000, 10000, 30000, false));
        // Wrath of Light: 6 s off a hammer's start, done 1 s before the next hammer, not in Judgment.
        CHECK(!WrathMayStart(12000, 12000, true, 10000, 25000, false));
        CHECK(WrathMayStart(16000, 12000, true, 10000, 25000, false));
        CHECK(!WrathMayStart(23000, 12000, true, 10000, 25000, false));
        CHECK(WrathMayStart(22000, 12000, true, 10000, 25000, false));
        CHECK(!WrathMayStart(16000, 12000, true, 10000, 25000, true));
        CHECK(WrathMayStart(12000, 12000, false, 0, 25000, false));
        CHECK(!WrathMayStart(11999, 12000, false, 0, 25000, false));
        // The heroic window exists every cycle (RB-17): 15 s hammers leave [start + 6, start + 12].
        std::uint32_t const every = Tune::kHammerEveryMs(true);
        CHECK(Tune::kWrathOffHammerMs + Tune::kWrathCastMs + Tune::kWrathHammerGapMs < every);
        CHECK(Tune::kHammerJudgmentLeadMs > Tune::kHammerCastMs);
    }

    // The fraction of a rune's disc on floor: not inside a pillar's 5 by 5 block, inside the chamber (sampled).
    float FloorShare(Rune const& r, float radius)
    {
        int n = 0;
        int floor = 0;
        for (int i = -100; i <= 100; ++i)
            for (int j = -100; j <= 100; ++j)
            {
                Vec2 const p{ r.center.x + radius * float(i) / 100.f, r.center.y + radius * float(j) / 100.f };
                if (DungeonKit::Distance(p, r.center) > radius)
                    continue;
                ++n;
                if (!InPillar(p, 0.f) && InChamber(p, 0.f))
                    ++floor;
            }
        return n ? float(floor) / float(n) : 0.f;
    }

    void TestRunes()
    {
        for (bool heroic : { false, true })
            for (bool holyFirst : { false, true })
            {
                std::array<Rune, 4> const runes = RunesFor(heroic, holyFirst);
                float const radius = Tune::kRuneRadiusYd(heroic);
                std::size_t holy = 0;
                for (std::size_t i = 0; i < 4; ++i)
                {
                    holy += runes[i].color == Color::Holy;
                    CHECK(Near(DungeonKit::Distance(runes[i].center, PillarAt(i)), Tune::kRuneOffsetYd(heroic)));
                    CHECK(InChamber(runes[i].center, radius));
                    // s3.8: every disc at least 85% floor (D3's measure: the pillar blocks of NAVMESH 3b).
                    CHECK(FloorShare(runes[i], radius) >= Tune::kRuneMinFloorShare);
                    // No two runes overlap (normal: the east pair 2 and 3 touch, 9.99 yd apart for two 5 yd runes;
                    // they are two colors, so a player on the seam is spared only by their own).
                    for (std::size_t k = i + 1; k < 4; ++k)
                        CHECK(DungeonKit::Distance(runes[i].center, runes[k].center) > 2.f * radius - 0.05f);
                }
                CHECK(holy == 2);
                // s7 #26 (e): the diagonals (0, 3) and (1, 2) share a color.
                CHECK(runes[0].color == runes[3].color && runes[1].color == runes[2].color);
                CHECK(runes[0].color != runes[1].color);
                CHECK((runes[0].color == Color::Holy) == holyFirst);
            }
        // The G1 drill's squared spots (+-6.6, +-5.0 from the middle) are within 0.6 yd of the real ones.
        std::array<Rune, 4> const runes = RunesFor(false, true);
        Vec2 const m = UldamanRework::kIronayaChamberMiddle.XY();
        for (Rune const& r : runes)
        {
            CHECK(std::fabs(std::fabs(r.center.x - m.x) - 6.6f) < 0.6f);
            CHECK(std::fabs(std::fabs(r.center.y - m.y) - 5.0f) < 0.6f);
        }
    }

    // RB-36: carriers go to the nearer rune of their color, and a carrier on its rune is spared; nobody else is.
    void TestSpareAndCarriers()
    {
        std::array<Rune, 4> const runes = RunesFor(false, true);    // Holy 0 and 3, Arcane 1 and 2
        float const radius = Tune::kRuneRadiusYd(false);
        float const z = kChamberFloorZ;
        CHECK(Spared(runes, radius, Color::Holy, runes[0].center, z));
        CHECK(Spared(runes, radius, Color::Holy, runes[3].center, z));
        CHECK(!Spared(runes, radius, Color::Holy, runes[1].center, z));
        CHECK(Spared(runes, radius, Color::Arcane, runes[2].center, z));
        CHECK(!Spared(runes, radius, Color::None, runes[0].center, z));
        CHECK(!Spared(runes, radius, Color::Holy, runes[0].center, z + 25.f));     // rule 39: another floor
        Vec2 const edge{ runes[0].center.x + radius - 0.05f, runes[0].center.y };
        Vec2 const out{ runes[0].center.x + radius + 0.05f, runes[0].center.y };
        CHECK(Spared(runes, radius, Color::Holy, edge, z));
        CHECK(!Spared(runes, radius, Color::Holy, out, z));

        std::vector<RunePlayer> players{ { UldamanRework::kIronayaSpawn.XY(), Color::Holy },
            { UldamanRework::kIronayaSpawn.XY(), Color::Arcane }, { runes[3].center, Color::Holy },
            { runes[1].center, Color::Arcane }, { UldamanRework::kIronayaSpawn.XY(), Color::None } };
        std::vector<int> const to = AssignRunes(players, runes);
        CHECK(to.size() == 5);
        CHECK(to[2] == 3 && to[3] == 1 && to[4] == -1);
        for (std::size_t p = 0; p < 4; ++p)
        {
            CHECK(to[p] >= 0 && runes[std::size_t(to[p])].color == players[p].color);
            // A carrier at its rune is spared by the fall's rule (pick set = hit set).
            CHECK(Spared(runes, radius, players[p].color, runes[std::size_t(to[p])].center, z));
            // ...and its rune is the nearer of its color.
            for (Rune const& r : runes)
                if (r.color == players[p].color)
                    CHECK(DungeonKit::Distance(players[p].pos, runes[std::size_t(to[p])].center)
                        <= DungeonKit::Distance(players[p].pos, r.center) + 0.001f);
        }
    }

    void TestBrand()
    {
        CHECK(BrandState(true, 5000, 12000) == BrandEnd::Running);
        CHECK(BrandState(false, 5000, 12000) == BrandEnd::Dispelled);
        CHECK(BrandState(false, 12000, 12000) == BrandEnd::Expired);
        CHECK(BrandState(false, 11700, 12000) == BrandEnd::Expired);   // inside the margin
        CHECK(BrandState(false, 11000, 12000) == BrandEnd::Dispelled);

        // R-1-S1B M2: on normal a Brand cast at 21 s runs out at 33 s, the instant the 30 s Judgment falls. The
        // carriers are assigned by the color at the fall, so the branded player goes to the rune that spares them.
        std::uint32_t const fallAt = Tune::kJudgmentFirstMs(false) + Tune::kJudgmentFallMs;
        std::uint32_t const brandAt = 21000;
        CHECK(fallAt == brandAt + Tune::kBrandMs);
        CHECK(BrandDueBy(brandAt + Tune::kBrandMs, fallAt));
        CHECK(ColorAtFall(Color::Holy, true, brandAt + Tune::kBrandMs, fallAt) == Color::Arcane);
        CHECK(ColorAtFall(Color::Arcane, true, fallAt + Tune::kBrandExpiryMarginMs, fallAt) == Color::Holy);
        CHECK(ColorAtFall(Color::Holy, true, fallAt + Tune::kBrandExpiryMarginMs + 1, fallAt) == Color::Holy);
        CHECK(ColorAtFall(Color::Holy, false, 0, fallAt) == Color::Holy);
        CHECK(ColorAtFall(Color::None, true, fallAt, fallAt) == Color::None);
        std::array<Rune, 4> const runes = RunesFor(false, true);
        float const radius = Tune::kRuneRadiusYd(false);
        Color const now = Color::Holy;
        Color const atFall = ColorAtFall(now, true, brandAt + Tune::kBrandMs, fallAt);
        std::vector<int> const to = AssignRunes({ { UldamanRework::kIronayaSpawn.XY(), atFall } }, runes);
        CHECK(to.size() == 1 && to[0] >= 0);
        if (to.size() == 1 && to[0] >= 0)
        {
            Vec2 const rune = runes[std::size_t(to[0])].center;
            CHECK(Spared(runes, radius, MakersLights::Other(now), rune, kChamberFloorZ));    // after the flip
            CHECK(!Spared(runes, radius, now, rune, kChamberFloorZ));   // the old pick: turned to stone
        }
    }

    void TestWrathChain()
    {
        // Five in a row 5 yd apart: the bolt jumps along the row, four jumps at most.
        std::vector<ChainPlayer> row;
        for (int i = 0; i < 6; ++i)
            row.push_back({ { float(i) * 5.f, 0.f }, -47.6f, i % 2 ? Color::Arcane : Color::Holy });
        std::vector<std::size_t> c = WrathChain(row, 0);
        CHECK(c.size() == 5);
        CHECK(c[0] == 0 && c[1] == 1 && c[4] == 4);
        // 9 yd apart: no jump. Another floor: no jump.
        std::vector<ChainPlayer> far{ { { 0.f, 0.f }, -47.6f, Color::Holy }, { { 9.f, 0.f }, -47.6f, Color::Holy },
            { { 3.f, 0.f }, -20.f, Color::Holy } };
        c = WrathChain(far, 0);
        CHECK(c.size() == 1);
        CHECK(WrathChain(far, 7).empty());
        // The nearest within 8 yd first.
        std::vector<ChainPlayer> pick{ { { 0.f, 0.f }, 0.f, Color::Holy }, { { 7.f, 0.f }, 0.f, Color::Holy },
            { { 0.f, 3.f }, 0.f, Color::Arcane } };
        c = WrathChain(pick, 0);
        CHECK(c.size() == 3 && c[1] == 2);
        // Ruling 36: 60% to the other color, 30% to the bolt's color.
        CHECK(Near(WrathPct(Color::Holy, Color::Arcane), 60.f) && Near(WrathPct(Color::Holy, Color::Holy), 30.f));
        CHECK(Near(WrathPct(Color::None, Color::Arcane), 30.f) && Near(WrathPct(Color::Arcane, Color::None), 30.f));
    }

    void TestConduit()
    {
        for (bool heroic : { false, true })
        {
            std::array<Rune, 4> const runes = RunesFor(heroic, true);
            float const radius = Tune::kRuneRadiusYd(heroic);
            std::vector<Vec2> const from{ UldamanRework::kIronayaSpawn.XY(), UldamanRework::kIronayaChamberMiddle.XY(),
                { -240.f, 312.f }, { -228.f, 318.f }, { -234.8f, 326.f } };
            for (Vec2 const& boss : from)
            {
                std::optional<Vec2> const spot = ConduitSpot(boss, runes, radius);
                CHECK(spot.has_value());
                if (!spot)
                    continue;
                CHECK(Near(DungeonKit::Distance(*spot, boss), Tune::kConduitDistanceYd));
                CHECK(InChamber(*spot, 2.f));
                CHECK(!InPillar(*spot, Tune::kConduitPillarClearYd));
                for (Rune const& r : runes)
                    CHECK(DungeonKit::Distance(*spot, r.center) > radius + Tune::kConduitRuneClearYd);
            }
        }
        // Dragged out to the Seal's mouth, the ring may leave the chamber: the caller's fallback is the middle.
        std::optional<Vec2> const mouth = ConduitSpot({ -234.6f, 280.f }, RunesFor(true, true), 4.f);
        CHECK(!mouth || InChamber(*mouth, 2.f));
        // Rule 45, s7 #14 A: heroic, the shield holding, a human call; never otherwise.
        CHECK(ConduitKillCounts(true, true, true));
        CHECK(!ConduitKillCounts(false, true, true));
        CHECK(!ConduitKillCounts(true, false, true));
        CHECK(!ConduitKillCounts(true, true, false));
        CHECK(kSkullIcon == 7);
        // R-1-S1B M1 (SP "kill the Conduit, then break the shield"): a counted kill commits only at the break.
        CHECK(ConduitCommits(true, true));
        CHECK(!ConduitCommits(true, false));    // Wrath of the Makers at the channel's end: wasted
        CHECK(!ConduitCommits(false, true));
        // R-1-S1B m1: a tab-target or one splash hit is no call; 10% human damage, 3 s targeted or the skull is.
        std::uint32_t const hp = UldamanRework::Health::kKeepersConduit;
        CHECK(!HumanCallCounts(0, hp, 0, false));
        CHECK(!HumanCallCounts(900, hp, 500, false));                  // one splash hit, a glance at it
        CHECK(!HumanCallCounts(hp / 10 - 1, hp, Tune::kHumanCallTargetMs - Tune::kHumanCallPollMs, false));
        CHECK(HumanCallCounts(hp / 10, hp, 0, false));
        CHECK(HumanCallCounts(0, hp, Tune::kHumanCallTargetMs, false));
        CHECK(HumanCallCounts(0, hp, 0, true));
        CHECK(!HumanCallCounts(5000, 0, 0, false));
        CHECK(Near(Tune::kHumanCallDamagePct, 10.f) && Tune::kHumanCallTargetMs == 3000);
    }
}

int main()
{
    TestIds();
    TestTags();
    TestNumbers();
    TestBeats();
    TestRunes();
    TestSpareAndCarriers();
    TestBrand();
    TestWrathChain();
    TestConduit();
    return Report("uldaman_ironaya_test");
}
