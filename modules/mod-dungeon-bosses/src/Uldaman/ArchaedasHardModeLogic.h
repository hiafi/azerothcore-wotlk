/*
 * mod-dungeon-bosses, Uldaman D9H: The Makers' Lights (Archaedas's heroic hard mode), the pure, host-testable part (no
 * engine headers; tests/uldaman_hard_mode_test.cpp). Its spell ids (UldamanRework::kSpellsHardMode, 215120-215159),
 * its text groups (2748 lines 7-10), its registry tags (the drill's block 120-139, STAGE-G2 row 11), the tuning
 * (`namespace Tune`, rule 24) and the rules a host test pins: the marchers' colors (HM2: a wake alternates them from
 * a random first color, so every wake has both), the own-color stop, two-color Shatterpoints, the hammers' colors and
 * their stop at 25% (HM3), the Wall of Stone's sides and its knockback (HM4), and the counts against heroic (rulings
 * 33 and 37: the hard mode matches or exceeds heroic on every value).
 *
 * Build spec: SP 2525-2574 (the hard mode), 2602-2686 (HM1-HM4), rulings 32, 33, 37; handoff sections 3.5 row D9H and
 * 3.7. The engine half is archaedas_hard_mode.cpp (it plugs into D9's ArchaedasFight.h and calls D3's Makers' Lights
 * helpers with Archaedas as the owner). The marchers per wake are D9's (ArchaedasLogic.h MarchersPerWake,
 * Mode::HardMode: twice heroic's, 6 from the pull, two more at every 20% of his health, no cap: each color's half is
 * heroic's count, user decision 2 A). Health is UldamanRework.h Health::kMakersLights (D9 sets it at the armed pull).
 *
 * No stock code is mirrored (a new mechanic of the spec).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_HARD_MODE_LOGIC_H

#include "ArchaedasLogic.h"
#include "DungeonKitMath.h"
#include "MakersLightsLogic.h"
#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace UldamanMakers
{
    using DungeonKit::Vec2;
    using MakersLights::AuraOf;
    using MakersLights::Color;
    using MakersLights::Other;
    using UldamanRework::kSpellsHardMode;
    using UldamanRework::kWarningFloorMs;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/uldaman/archaedas_hard_mode.py; lib/test_uldaman_hard_mode.py pins each id).
    // The Infusion auras and the hammer's hits are D3's (MakersLightsLogic.h, the same for every owner).
    // ----------------------------------------------------------------------------------------------------------------
    enum MakersSpells : std::uint32_t
    {
        SPELL_MARCHER_GLOW_HOLY     = 215120,   // HM2 a Holy marcher's body glow (SV 90803), AddAura on the statue
        SPELL_MARCHER_GLOW_ARCANE   = 215121,   // HM2 an Arcane marcher's (SV 90804)
        SPELL_MAKERS_RING_HOLY      = 215122,   // HM2 / HM4 the Holy ring (SV 90614): a marcher, a wall segment
        SPELL_MAKERS_RING_ARCANE    = 215123,   // HM2 / HM4 the Arcane ring (SV 90657)
        SPELL_WALL_HIT              = 215124,   // HM4 the Wall of Stone's hit (resolve copy, Physical)
        // 215125-215159: spare
    };
    inline std::array<std::uint32_t, 5> constexpr kOwnSpells{ { SPELL_MARCHER_GLOW_HOLY, SPELL_MARCHER_GLOW_ARCANE,
        SPELL_MAKERS_RING_HOLY, SPELL_MAKERS_RING_ARCANE, SPELL_WALL_HIT } };
    static_assert(kSpellsHardMode.Contains(SPELL_MARCHER_GLOW_HOLY) && kSpellsHardMode.Contains(SPELL_WALL_HIT),
        "D9H's slice");

    constexpr std::uint32_t GlowOf(Color c)
    {
        if (c == Color::None)
            return 0;
        return c == Color::Holy ? SPELL_MARCHER_GLOW_HOLY : SPELL_MARCHER_GLOW_ARCANE;
    }

    constexpr std::uint32_t RingOf(Color c)
    {
        if (c == Color::None)
            return 0;
        return c == Color::Holy ? SPELL_MAKERS_RING_HOLY : SPELL_MAKERS_RING_ARCANE;
    }

    // creature_text 2748 (rule 33; ArchaedasLogic.h leaves 7-10 to the hard mode; rev_archaedas_hard_mode_uldaman.sql)
    enum MakersTexts : std::uint8_t
    {
        EMOTE_RESHUFFLE             = 7,    // HM1 the reshuffle (the Infusion frame says it)
        EMOTE_HAMMER_HOLY           = 8,    // HM3 a Holy hammer (the hammer says it)
        EMOTE_HAMMER_ARCANE         = 9,    // HM3 an Arcane hammer
        YELL_WALL                   = 10,   // HM4 at 25%
    };
    static_assert(EMOTE_RESHUFFLE == UldamanArchaedas::kFirstHardModeText
        && YELL_WALL == UldamanArchaedas::kLastHardModeText, "D9 leaves lines 7-10 to the hard mode");

    // ----------------------------------------------------------------------------------------------------------------
    // Registry tags: the hard mode's block 120-139 (STAGE-G2 "Tag blocks" row 11, MechanicDrill.h kUlTagHm*; diffed at
    // WP close, LESSONS A.3 #4). The hammer's pair goes through HammerSpec::soakTag / zoneTag.
    // ----------------------------------------------------------------------------------------------------------------
    enum MakersTags : std::uint32_t
    {
        TAG_HM_LANE                 = 120,  // Zone/120: a colored marcher's lane (HM2; replaces D9's 110)
        TAG_HM_HAMMER               = 121,  // Soak/121: a hammer of a color (HM3)
        TAG_HM_WRONG_COLOR          = 122,  // Zone/122: the other color inside a hammer (HM3)
        TAG_HM_WALL                 = 123,  // Zone/123: the Wall of Stone, each color's front (HM4)
    };
    inline std::array<std::uint32_t, 4> constexpr kDrillTags{ { TAG_HM_LANE, TAG_HM_HAMMER, TAG_HM_WRONG_COLOR,
        TAG_HM_WALL } };
    std::uint32_t constexpr kTagBlockFirst = 120;
    std::uint32_t constexpr kTagBlockLast = 139;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constant, timers named, the 1.5 s warning floor asserted; percents are of the
    // reference row, H = level 60, the tank row on the tank; s3.6)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // HM1 Infusion returns: assigned at the pull (2 / 3, the tank and the healer apart: D3's AssignColors),
        // reshuffled every 40 s with line 7. The colors hold through the Wall of Stone (a reshuffle there would flip a
        // player's safe segment while a wall is drawn: every wall is live 3 s before it rolls, and one is always live).
        std::uint32_t constexpr kReshuffleEveryMs = 40000;
        bool constexpr kReshuffleInWall = false;

        // HM3 Hammers of the Makers: every 20 s from 15 s, a random player's spot (the tank included), the colors in
        // turn from a random first; 8 yd, a 3 s warning; its color splits 100%, the other color inside 45% plus
        // Weakened, nobody of its color inside: 40% to everyone. On top of Tremor (ruling 33): no bar of his own (the
        // hammer falls on the helper's clock, so it never waits for or delays his Tremor); stops at 25%.
        std::uint32_t constexpr kHammerFirstMs = 15000;
        std::uint32_t constexpr kHammerEveryMs = 20000;
        std::uint32_t constexpr kHammerRetryMs = 1000;              // rule 15: a refused hammer tries again
        std::uint32_t constexpr kHammerCastMs = 3000;
        static_assert(kHammerCastMs >= kWarningFloorMs, "SYS 4");
        float constexpr kHammerRadiusYd = 8.f;
        float constexpr kHammerSoakPct = 100.f;
        float constexpr kHammerOtherColorPct = 45.f;
        float constexpr kHammerUnsoakedPct = 40.f;
        float constexpr kHammerStopPct = 25.f;

        // HM4 the Wall of Stone at 25% (yell 10): every 8 s a wall sweeps the chamber from one side, then from the
        // other (one axis, picked at 25%), made of 4 yd Holy and Arcane segments (KT-U's two-colored walls): each color
        // walks through a segment of its own color; the other color's segments hit 80% and knock forward. The
        // segments stand on the start line 3 s before it rolls. The start line is 35 yd behind the middle (the arena's
        // edge, the doorway mouths included), the wall 70 yd across, over after 70 yd: 7 s at 10 yd/s.
        float constexpr kWallPct = 25.f;
        std::uint32_t constexpr kWallEveryMs = 8000;
        std::uint32_t constexpr kWallWarnMs = 3000;
        static_assert(kWallWarnMs >= kWarningFloorMs, "SYS 4");
        float constexpr kWallStartYd = UldamanRework::kArchaedasChamberRadius;
        float constexpr kWallWidthYd = 2.f * kWallStartYd;
        float constexpr kWallTravelYd = 2.f * kWallStartYd;
        float constexpr kWallSpeed = 10.f;                          // yd/s
        float constexpr kWallBandYd = 4.f;
        float constexpr kWallSegmentYd = 4.f;                       // SP "a few yards each"
        float constexpr kWallHitPct = 80.f;                         // H; the hit's only penalty is the knockback
        float constexpr kWallCarrierSpacingYd = 3.f;                // an earthen every 3 yd along the wall
        std::uint32_t constexpr kWallCarrierMax = 24;               // per wall (70 yd / 3 yd)
        float constexpr kWallKnockYd = 8.f;                         // forward, cut to the floor (D9's lane rule)
        // The marchers keep waking in the finale (14 a wake from 20%: decision 2 A); true holds AR1's wakes from 25%
        // (ArchaedasFight::HoldWakes) if the designer wants the ring to be only the wall.
        bool constexpr kHoldWakesInWall = false;
    }

    // RB-29: a cadence is at least its warning plus half a second; a wall is over before the next one rolls.
    constexpr std::uint32_t WallOverMs()
    {
        return Tune::kWallWarnMs + static_cast<std::uint32_t>(Tune::kWallTravelYd / Tune::kWallSpeed * 1000.f + 0.5f);
    }
    static_assert(Tune::kWallEveryMs >= Tune::kWallWarnMs + 500, "RB-29");
    static_assert(Tune::kHammerEveryMs >= Tune::kHammerCastMs + 500, "RB-29");
    static_assert(WallOverMs() <= Tune::kWallEveryMs + Tune::kWallWarnMs, "one wall rolls at a time");

    // ----------------------------------------------------------------------------------------------------------------
    // HM2 colored marchers
    // ----------------------------------------------------------------------------------------------------------------

    // The k-th statue of a wake (0-based): the colors in turn from the wake's first (a coin each wake), so a wake of
    // two or more has both colors and five split 3 / 2: the group always has statues of its own color to walk through.
    constexpr Color MarcherColorFor(std::uint32_t indexInWake, Color first)
    {
        Color const f = first == Color::None ? Color::Holy : first;
        return indexInWake % 2 == 0 ? f : Other(f);
    }

    // The first player of the marcher's color to reach it stops it (it turns back to stone where it stands).
    constexpr bool OwnColorStops(Color marcher, Color player)
    {
        return marcher != Color::None && marcher == player;
    }

    // Shatterpoints fire only between two different colors (SP HM2).
    constexpr bool ShatterColorsAllowed(Color a, Color b)
    {
        return a != Color::None && b != Color::None && a != b;
    }

    // A lane of `marcher`'s color hits whoever does not wear that color (Eligibility{auraSpell, maxStacks 0}: the
    // other color and a player with none yet): the Makers' rule 43 read, the aura.
    constexpr std::uint32_t LaneSafeAura(Color marcher)
    {
        return AuraOf(marcher);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM3 the hammers
    // ----------------------------------------------------------------------------------------------------------------

    // The n-th hammer of the pull (0-based): the colors in turn from the pull's first.
    constexpr Color HammerColorFor(std::uint32_t n, Color first)
    {
        return MarcherColorFor(n, first);
    }

    // Hammers fall above 25% only (the finale's walls replace them).
    constexpr bool HammersRun(float healthPct, bool wallStarted)
    {
        return !wallStarted && healthPct > Tune::kHammerStopPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM4 the Wall of Stone
    // ----------------------------------------------------------------------------------------------------------------

    // The kit's color index of a front (KT-U ColorWallSpec: 0 and 1) as a Makers' color, and back.
    constexpr Color WallColorOf(std::uint8_t index)
    {
        return index == 0 ? Color::Holy : Color::Arcane;
    }

    constexpr std::uint8_t WallIndexOf(Color c)
    {
        return c == Color::Arcane ? 1 : 0;
    }

    // Front `index` is for the players of its color (its gaps are their segments): it hits everyone who does not wear
    // the OTHER color (Eligibility{that aura, maxStacks 0}), so a player with no color yet (a battle rez before the
    // Infusion's next beat) is on both fronts and the whole wall hits them, as every lane does (R-2-S3 m-2; it was
    // minStacks 1 of its own color: a colorless player was on neither front and the wall passed through them).
    constexpr std::uint32_t WallFrontSkipAura(std::uint8_t index)
    {
        return AuraOf(Other(WallColorOf(index)));
    }

    // Whether front `index` hits a player wearing `player` (Color::None: no color).
    constexpr bool WallFrontHits(std::uint8_t index, Color player)
    {
        return player != Other(WallColorOf(index));
    }

    struct WallStart
    {
        Vec2 start;             // the middle of the start line
        float facing = 0.f;     // radians, the way it rolls
    };

    // The k-th wall of the finale (0-based) on the axis `axis` (radians, picked at 25%): even walls roll along the
    // axis, odd ones back (from the other side); the start line is kWallStartYd behind `center`.
    inline WallStart WallStartFor(std::uint32_t k, float axis, Vec2 center = UldamanArchaedas::Center())
    {
        float facing = k % 2 == 0 ? axis : axis + DungeonKit::kPi;
        facing = std::fmod(facing, DungeonKit::kTwoPi);
        if (facing < 0.f)
            facing += DungeonKit::kTwoPi;
        return { DungeonKit::Advance(center, facing, -Tune::kWallStartYd), facing };
    }

    // The wall's knockback: forward along its facing (the wall throws the player ahead of it), cut to the floor's safe
    // disc (D9's kFloorSafeRadiusYd: inside the statue ring); a throw cut under D9's kKnockMinYd goes back across the
    // band instead, and with no room either way it is a hop.
    inline UldamanArchaedas::Knock KnockAlongWall(float facing, Vec2 p, float wantYd = Tune::kWallKnockYd,
        Vec2 center = UldamanArchaedas::Center(),
        float floorRadius = UldamanArchaedas::Tune::kFloorSafeRadiusYd)
    {
        using UldamanArchaedas::RoomAlong;
        float const need = std::min(wantYd, UldamanArchaedas::Tune::kKnockMinYd);
        float const room = RoomAlong(center, floorRadius, p, facing);
        if (room >= need)
            return { facing, std::min(wantYd, room) };
        float back = facing + DungeonKit::kPi;
        if (back >= DungeonKit::kTwoPi)
            back -= DungeonKit::kTwoPi;
        float const roomBack = RoomAlong(center, floorRadius, p, back);
        if (roomBack >= need)
            return { back, std::min(wantYd, roomBack) };
        return { facing, 0.f };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rulings 33 and 37 (shared rule, section 2): the hard mode matches or exceeds heroic on every value.
    // ----------------------------------------------------------------------------------------------------------------

    // The lanes of a wake of `marchers` that can hit one player (decision 2 A): the colors alternate from a random
    // first (MarcherColorFor) and a player's own color is safe, so only the other color's lanes count; a player of the
    // larger half faces the smaller half, floor(n / 2). Heroic's lanes are all dangerous.
    constexpr std::uint32_t DangerousLanesPerPlayer(std::uint32_t marchers)
    {
        return marchers / 2;
    }

    // Decision 2 A (user 2026-11-27, ruling 37): each player faces at least heroic's count of dangerous lanes every
    // wake. The hard mode wakes twice heroic's (ArchaedasLogic.h kHardModeColors): 6, 8, 10, 12, 14, so every
    // player's other color is exactly heroic's 3, 4, 5, 6, 7.
    constexpr bool CountsAtLeastHeroic(std::uint32_t steps, bool guardiansAwake)
    {
        using UldamanArchaedas::MarchersPerWake;
        using UldamanArchaedas::Mode;
        return DangerousLanesPerPlayer(MarchersPerWake(Mode::HardMode, steps, guardiansAwake))
            >= MarchersPerWake(Mode::Heroic, steps, guardiansAwake);
    }
}

#endif
