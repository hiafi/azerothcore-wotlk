// Host tests for ArchaedasHardModeLogic.h (Uldaman D9H, The Makers' Lights: SP HM1-HM4, rulings 32, 33, 37; handoff
// sections 3.5 row D9H and 3.7; rules 24, 29, 39): its spells, texts and tags (the drill's row 11), the spec's
// numbers, the counts against heroic, the marchers' colors and the own-color stop, two-color Shatterpoints, the
// hammers' colors and their stop, the Wall of Stone's sides, cover and segments (against the kit's colored-wall
// planner), and its knockback.
#include "../src/Uldaman/ArchaedasHardModeLogic.h"
#include "DungeonKitFrontLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

using namespace UldamanMakers;
using MakersLights::Color;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        std::set<std::uint32_t> const own(kOwnSpells.begin(), kOwnSpells.end());
        CHECK(own.size() == kOwnSpells.size());
        for (std::uint32_t const id : own)
        {
            CHECK(kSpellsHardMode.Contains(id));
            CHECK(!UldamanRework::kSpellsArchaedas.Contains(id));
            CHECK(!UldamanRework::kSpellsIronaya.Contains(id));
        }
        CHECK(kSpellsHardMode.first == 215120 && kSpellsHardMode.last == 215159);
        CHECK(SPELL_MARCHER_GLOW_HOLY == 215120 && SPELL_WALL_HIT == 215124);
        CHECK(GlowOf(Color::Holy) == SPELL_MARCHER_GLOW_HOLY && GlowOf(Color::Arcane) == SPELL_MARCHER_GLOW_ARCANE);
        CHECK(RingOf(Color::Holy) == SPELL_MAKERS_RING_HOLY && RingOf(Color::Arcane) == SPELL_MAKERS_RING_ARCANE);
        CHECK(GlowOf(Color::None) == 0 && RingOf(Color::None) == 0);

        // texts 7-10 (D9 keeps 0-6 and 11)
        CHECK(EMOTE_RESHUFFLE == 7 && EMOTE_HAMMER_HOLY == 8 && EMOTE_HAMMER_ARCANE == 9 && YELL_WALL == 10);

        // tags: the drill's row 11 (STAGE-G2: 120 lane, 121 hammer, 122 wrong color, 123 wall), in the block, apart
        // from D9's 110-119 and Ironaya's 40-41
        CHECK(TAG_HM_LANE == 120 && TAG_HM_HAMMER == 121 && TAG_HM_WRONG_COLOR == 122 && TAG_HM_WALL == 123);
        std::set<std::uint32_t> const tags(kDrillTags.begin(), kDrillTags.end());
        CHECK(tags.size() == kDrillTags.size());
        for (std::uint32_t const t : tags)
        {
            CHECK(t >= kTagBlockFirst && t <= kTagBlockLast);
            CHECK(t > UldamanArchaedas::kTagBlockLast);
        }
        // the hammer's spec tags win over the owner's default (Archaedas has none)
        MakersLights::HammerTags const hammer = MakersLights::HammerTagsOf(UldamanRework::NPC_ARCHAEDAS,
            TAG_HM_HAMMER, TAG_HM_WRONG_COLOR);
        CHECK(hammer.soak == 121 && hammer.zone == 122);
        CHECK(MakersLights::TagsFor(UldamanRework::NPC_ARCHAEDAS).soak == 0);
    }

    void TestNumbers()
    {
        using namespace Tune;
        // HM1
        CHECK(kReshuffleEveryMs == 40000);
        // HM3 (SP: every 20 s, first at 15 s, 8 yd, 3 s, 100% split, 45% + Weakened, 40% unsoaked; stops at 25%)
        CHECK(kHammerFirstMs == 15000 && kHammerEveryMs == 20000 && kHammerCastMs == 3000);
        CHECK(Near(kHammerRadiusYd, 8.f) && Near(kHammerSoakPct, 100.f) && Near(kHammerOtherColorPct, 45.f));
        CHECK(Near(kHammerUnsoakedPct, 40.f) && Near(kHammerStopPct, 25.f));
        // HM4 (SP: at 25%, every 8 s, drawn 3 s ahead, 80% and a knockback)
        CHECK(Near(kWallPct, 25.f) && kWallEveryMs == 8000 && kWallWarnMs == 3000 && Near(kWallHitPct, 80.f));
        CHECK(Near(kWallSegmentYd, 4.f) && kWallSegmentYd >= 4.f * DungeonKit::Fronts::kMinSegmentYd);
        // warnings and cadences (SYS 4, RB-29)
        CHECK(kHammerCastMs >= UldamanRework::kWarningFloorMs && kWallWarnMs >= UldamanRework::kWarningFloorMs);
        CHECK(kWallEveryMs >= kWallWarnMs + 500 && kHammerEveryMs >= kHammerCastMs + 500);
        // one wall rolls at a time: wall k is over (warn + travel) before wall k + 1 launches (8 s + its warn)
        CHECK(WallOverMs() == 10000);
        CHECK(WallOverMs() <= kWallEveryMs + kWallWarnMs);
        // "about 45 s, five or six walls": 45 s at 8 s is five or six
        CHECK(45000 / kWallEveryMs >= 5 && 45000 / kWallEveryMs <= 6);
        // the colors hold through the finale; the marchers keep waking (14 a wake from 20%: decision 2 A)
        CHECK(!kReshuffleInWall && !kHoldWakesInWall);
    }

    // Rulings 33 and 37, user decision 2 A: every player faces at least heroic's count of dangerous lanes each wake
    // (twice heroic's marchers, half of each color, a player's own color safe), the heroic cadence and values or more.
    void TestAtLeastHeroic()
    {
        using UldamanArchaedas::MarchersPerWake;
        using UldamanArchaedas::Mode;
        namespace AT = UldamanArchaedas::Tune;
        for (std::uint32_t steps = 0; steps <= 4; ++steps)
            for (bool const g : { false, true })
            {
                std::uint32_t const hard = MarchersPerWake(Mode::HardMode, steps, g);
                std::uint32_t const heroic = MarchersPerWake(Mode::Heroic, steps, g);
                CHECK(CountsAtLeastHeroic(steps, g));
                CHECK(hard == 2 * heroic);
                // the colors of one wake (MarcherColorFor from either first color): each player's other color, the
                // lanes that can hit them, is heroic's count or more
                for (Color const first : { Color::Holy, Color::Arcane })
                    for (Color const player : { Color::Holy, Color::Arcane })
                    {
                        std::uint32_t dangerous = 0;
                        for (std::uint32_t k = 0; k < hard; ++k)
                            dangerous += MarcherColorFor(k, first) != player;
                        CHECK(dangerous >= heroic);
                        CHECK(dangerous >= DangerousLanesPerPlayer(hard));
                    }
            }
        // the old count (heroic + 2: 5 to 9) left a player 2 to 4 dangerous lanes against heroic's 3 to 7 (R-2-S3 Q1)
        CHECK(DangerousLanesPerPlayer(5) < 3 && DangerousLanesPerPlayer(9) < 7);
        // 6 from the pull, then 8, 10, 12, 14 (heroic 3, 4, 5, 6, 7 of each color)
        CHECK(MarchersPerWake(Mode::HardMode, 0, false) == 6 && MarchersPerWake(Mode::HardMode, 1, true) == 8);
        CHECK(MarchersPerWake(Mode::HardMode, 4, true) == 14 && 14 < AT::kMarcherCeiling);
        // the heroic numbers carry into the hard mode (HeroicNumbers), the wake cadence is heroic's 9 s
        CHECK(UldamanArchaedas::HeroicNumbers(Mode::HardMode));
        CHECK(AT::kWakeEveryMs(UldamanArchaedas::HeroicNumbers(Mode::HardMode)) == AT::kWakeEveryMs(true));
        CHECK(UldamanArchaedas::ModeFor(true, true) == Mode::HardMode);
        CHECK(UldamanArchaedas::ModeFor(false, true) == Mode::Normal);      // never off heroic
        // the hard mode adds a 25% mark to D9's (the walls) and keeps every heroic mark
        CHECK(UldamanArchaedas::MarksFor(Mode::HardMode).size() == UldamanArchaedas::MarksFor(Mode::Heroic).size());
        // health: 1,066,667 above heroic's 550,000 (s3.6)
        CHECK(UldamanRework::Health::kMakersLights > UldamanRework::Health::kArchaedas(true));
    }

    void TestColors()
    {
        // a wake alternates from its first color: every wake of two or more has both, five split 3 / 2
        for (Color const first : { Color::Holy, Color::Arcane })
            for (std::uint32_t n = 2; n <= 12; ++n)
            {
                std::uint32_t holy = 0;
                std::uint32_t arcane = 0;
                for (std::uint32_t k = 0; k < n; ++k)
                    ++(MarcherColorFor(k, first) == Color::Holy ? holy : arcane);
                CHECK(holy >= 1 && arcane >= 1);
                CHECK((holy > arcane ? holy - arcane : arcane - holy) <= 1);
                CHECK(MarcherColorFor(0, first) == first);
            }
        CHECK(MarcherColorFor(0, Color::None) != Color::None);

        // own color stops; the other color and an uncolored player do not
        CHECK(OwnColorStops(Color::Holy, Color::Holy) && OwnColorStops(Color::Arcane, Color::Arcane));
        CHECK(!OwnColorStops(Color::Holy, Color::Arcane) && !OwnColorStops(Color::Arcane, Color::Holy));
        CHECK(!OwnColorStops(Color::Holy, Color::None) && !OwnColorStops(Color::None, Color::None));

        // Shatterpoints only between two colors
        CHECK(ShatterColorsAllowed(Color::Holy, Color::Arcane) && ShatterColorsAllowed(Color::Arcane, Color::Holy));
        CHECK(!ShatterColorsAllowed(Color::Holy, Color::Holy) && !ShatterColorsAllowed(Color::Arcane, Color::Arcane));
        CHECK(!ShatterColorsAllowed(Color::None, Color::Holy) && !ShatterColorsAllowed(Color::Arcane, Color::None));

        // the lane is safe for its own color's aura (rule 43: one read)
        CHECK(LaneSafeAura(Color::Holy) == MakersLights::SPELL_INFUSION_HOLY);
        CHECK(LaneSafeAura(Color::Arcane) == MakersLights::SPELL_INFUSION_ARCANE);

        // hammers alternate; they stop at 25% and in the wall
        CHECK(HammerColorFor(0, Color::Arcane) == Color::Arcane && HammerColorFor(1, Color::Arcane) == Color::Holy);
        CHECK(HammersRun(100.f, false) && HammersRun(25.1f, false));
        CHECK(!HammersRun(25.f, false) && !HammersRun(10.f, false) && !HammersRun(80.f, true));

        // the kit's front index maps one to one
        CHECK(WallColorOf(0) == Color::Holy && WallColorOf(1) == Color::Arcane);
        CHECK(WallIndexOf(Color::Holy) == 0 && WallIndexOf(Color::Arcane) == 1);

        // R-2-S3 m-2: each front hits whoever does not wear the other color: a colored player is on its own front
        // only (the other color's segments hit, its own pass), a colorless one (a battle rez) on both: the whole wall
        CHECK(WallFrontSkipAura(0) == MakersLights::SPELL_INFUSION_ARCANE);
        CHECK(WallFrontSkipAura(1) == MakersLights::SPELL_INFUSION_HOLY);
        CHECK(WallFrontHits(0, Color::Holy) && !WallFrontHits(1, Color::Holy));
        CHECK(WallFrontHits(1, Color::Arcane) && !WallFrontHits(0, Color::Arcane));
        CHECK(WallFrontHits(0, Color::None) && WallFrontHits(1, Color::None));
        // the same rule as the lanes: a colorless player is hit by every lane too
        CHECK(!OwnColorStops(Color::Holy, Color::None));
    }

    // The walls: alternate sides on one axis, the start line beyond the arena (the doorway mouths), the band covers
    // every floor point once, each color can reach a segment of its own within a segment and a half of any spot.
    void TestWalls()
    {
        DungeonKit::Vec2 const c = UldamanArchaedas::Center();
        float const r = UldamanRework::kArchaedasChamberRadius;
        for (float axis : { 0.f, 1.f, 2.5f, 4.f, 6.f })
        {
            WallStart const a = WallStartFor(0, axis);
            WallStart const b = WallStartFor(1, axis);
            WallStart const a2 = WallStartFor(2, axis);
            CHECK(Near(a.facing, std::fmod(axis, DungeonKit::kTwoPi), 1e-3f));
            CHECK(Near(std::fabs(a.facing - b.facing), DungeonKit::kPi, 1e-3f));
            CHECK(Near(a.facing, a2.facing, 1e-3f) && Near(a.start.x, a2.start.x, 1e-3f));
            // the start lines face each other across the middle, each on the arena's edge
            CHECK(Near(DungeonKit::Distance(a.start, c), r, 0.01f) && Near(DungeonKit::Distance(b.start, c), r, 0.01f));
            CHECK(Near(DungeonKit::Distance(a.start, b.start), 2.f * r, 0.02f));
            // every point of the arena lies in the swept rectangle (|s| within the travel, |t| within half the width)
            for (float x = -r; x <= r; x += 2.5f)
                for (float y = -r; y <= r; y += 2.5f)
                {
                    if (x * x + y * y > r * r)
                        continue;
                    DungeonKit::Vec2 const p{ c.x + x, c.y + y };
                    float const dx = p.x - a.start.x;
                    float const dy = p.y - a.start.y;
                    float const s = dx * std::cos(a.facing) + dy * std::sin(a.facing);
                    float const t = -dx * std::sin(a.facing) + dy * std::cos(a.facing);
                    CHECK(s >= -0.01f && s <= Tune::kWallTravelYd + 0.01f);
                    CHECK(std::fabs(t) <= Tune::kWallWidthYd * 0.5f + 0.01f);
                }
        }

        // the segments (the kit's planner with D9H's numbers): two colors in turn, each color reachable within a
        // segment and a half (the widest end piece) of any spot across the floor
        for (std::uint8_t first : { std::uint8_t(0), std::uint8_t(1) })
            for (float phase : { 0.f, 0.1f, 0.33f, 0.5f, 0.77f, 0.99f })
            {
                std::vector<DungeonKit::Fronts::ColorSegment> const segs = DungeonKit::Fronts::PlanColorSegments(
                    Tune::kWallWidthYd, Tune::kWallSegmentYd, first, phase);
                CHECK(segs.size() >= 2);
                for (std::size_t i = 1; i < segs.size(); ++i)
                    CHECK(segs[i].color != segs[i - 1].color && Near(segs[i].from, segs[i - 1].to, 1e-3f));
                for (std::uint8_t color : { std::uint8_t(0), std::uint8_t(1) })
                    for (float t = -30.f; t <= 30.f; t += 0.5f)
                    {
                        float best = 1e9f;
                        for (DungeonKit::Fronts::ColorSegment const& seg : segs)
                            if (seg.color == color)
                            {
                                float const d = t < seg.from ? seg.from - t : t > seg.to ? t - seg.to : 0.f;
                                best = std::min(best, d);
                            }
                        CHECK(best <= Tune::kWallSegmentYd * 1.5f + 0.01f);
                    }
            }
        // carriers: the cap covers the wall at the spacing
        CHECK(float(Tune::kWallCarrierMax) * Tune::kWallCarrierSpacingYd >= Tune::kWallWidthYd);
    }

    // The wall's knockback: forward, never off the floor's safe disc; across when the far side has no room.
    void TestKnock()
    {
        DungeonKit::Vec2 const c = UldamanArchaedas::Center();
        float const safe = UldamanArchaedas::Tune::kFloorSafeRadiusYd;
        for (float facing : { 0.f, 1.2f, 3.1f, 4.7f })
            for (float x = -28.f; x <= 28.f; x += 4.f)
                for (float y = -28.f; y <= 28.f; y += 4.f)
                {
                    if (x * x + y * y > 27.f * 27.f)
                        continue;
                    DungeonKit::Vec2 const p{ c.x + x, c.y + y };
                    UldamanArchaedas::Knock const k = KnockAlongWall(facing, p);
                    CHECK(k.distance <= Tune::kWallKnockYd + 0.01f);
                    DungeonKit::Vec2 const land = DungeonKit::Advance(p, k.bearing, k.distance);
                    CHECK(DungeonKit::Distance(land, c) <= safe + 0.05f);
                }
        // the middle: a full throw forward
        UldamanArchaedas::Knock const mid = KnockAlongWall(0.5f, c);
        CHECK(Near(mid.bearing, 0.5f, 1e-3f) && Near(mid.distance, Tune::kWallKnockYd));
        // at the far edge along the facing: thrown back across
        DungeonKit::Vec2 const edge = DungeonKit::Advance(c, 0.f, safe - 0.5f);
        UldamanArchaedas::Knock const back = KnockAlongWall(0.f, edge);
        CHECK(Near(back.bearing, DungeonKit::kPi, 1e-3f) && back.distance > 2.f);
    }
}

int main()
{
    TestIds();
    TestNumbers();
    TestAtLeastHeroic();
    TestColors();
    TestWalls();
    TestKnock();
    return Report("uldaman_hard_mode_test");
}
