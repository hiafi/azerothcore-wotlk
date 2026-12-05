/*
 * mod-dungeon-bosses, Gnomeregan D6: Mekgineer Thermaplugg's pure, host-testable part (no engine headers): his spell
 * ids (inside kSpellsThermaplugg, 214490-214539), text groups, the bomb types and faces, the plate ranks, every number
 * of the Build spec (SP 1667-1736, rulings 37-42; handoff sections 3.5 row D6, 3.6, 3.8, 7 #30 A, #31 B, #36-#38, #40
 * A) per mode (normal, heroic, and the Whole Workshop's raised values of SP 1799), the beat clock, the picks, the blast
 * geometry, The Big One's split, the packages' health thresholds and the drill tags. Tested by
 * tests/gnomer_thermaplugg_test.cpp. Health is GnomereganRework.h Health: never restated here. ThermapluggFight.h
 * shares the namespace.
 */

#ifndef MOD_DUNGEON_BOSSES_GNOMER_THERMAPLUGG_LOGIC_H
#define MOD_DUNGEON_BOSSES_GNOMER_THERMAPLUGG_LOGIC_H

#include "GnomereganRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace GnomerThermaplugg
{
    // Every spell of this WP sits in this slice (GnomereganRework.h; ids.yaml reservation `gnomeregan`).
    inline constexpr GnomereganRework::IdSlice kSpellSlice = GnomereganRework::kSpellsThermaplugg;

    // The DT file (source/npcs/gnomeregan/thermaplugg.py) declares the same ids; lib/test_gnomeregan_thermaplugg.py
    // pins the two together. 214512-214539 are spare.
    enum ThermapluggSpells : std::uint32_t
    {
        SPELL_MT_FACE_BEAM          = 214490,   // MT1 the beam between him and a face (the face stalker casts it)
        SPELL_MT_BOMB_MARK          = 214491,   // MT3 the mark on a bomb's target (the bomb is its caster)
        SPELL_MT_BOMB_BLAST         = 214492,   // MT3 the Walking Bomb's blast (resolve copy, Fire)
        SPELL_MT_BLAST_LOOK         = 214493,   // a bomb's explosion (on itself)
        SPELL_MT_BLAST_FLASH        = 214494,   // the ground flash (the Sticky Bomb's blast, The Big One's)
        SPELL_MT_LOCKED_OUT         = 214495,   // MT4 the plate lockout, 30 s (heroic sets 20 s)
        SPELL_MT_MINE_LOB           = 214496,   // MT5 the lob (him at a player; a face at a Sticky Bomb's carrier)
        SPELL_MT_MINE_BLAST         = 214497,   // MT5 the mine's blast (resolve copy, Fire)
        SPELL_MT_MINE_LOOK          = 214498,   // MT5 the mine body's explosion
        SPELL_MT_KNOCK_AWAY         = 214499,   // MT7 the stock 10101 copy: weapon hit and knockback
        SPELL_MT_DETONATOR          = 214500,   // MT14 Remote Detonator, the 3 s bar (Fire, kickable)
        SPELL_MT_INCENDIARY_BLAST   = 214501,   // MT9 (resolve copy, Fire)
        SPELL_MT_FIRE_PATCH         = 214502,   // MT9 the patch's tick (resolve copy, Fire)
        SPELL_MT_FIRE_PATCH_LOOK    = 214503,   // MT9 the lasting patch on its stalker
        SPELL_MT_FIRE_PATCH_CAST    = 214504,   // MT9 the patch's one-shot burst
        SPELL_MT_FROST_BLAST        = 214505,   // MT10 (resolve copy, Frost)
        SPELL_MT_FROST_ROOT         = 214506,   // MT10 the 3 s root rider (Magic: a reward)
        SPELL_MT_RADIO_BLAST        = 214507,   // MT11 (resolve copy, Nature)
        SPELL_MT_RADIO_POISON       = 214508,   // MT11 the stacking Poison rider (a reward)
        SPELL_MT_STICKY_BOMB        = 214509,   // MT12 the bomb on its carrier, 5 s
        SPELL_MT_STICKY_BLAST       = 214510,   // MT12 (resolve copy, Fire)
        SPELL_MT_BIG_ONE_BLAST      = 214511,   // MT13 (resolve copy, Fire)
    };

    // creature_text 7800 (handoff rule 35: the stock groups 0-3 stay, re-cut by the rev to SP's table). Groups 9 to 11
    // are the hard mode packages' (D6Ha 9, D6Hb 10 and 11), said through ThermapluggFight::Say.
    enum ThermapluggTexts : std::uint8_t
    {
        SAY_MT_AGGRO        = 0,    // "Usurpers! Gnomeregan is mine!" (5807)
        SAY_MT_OVERRIDE     = 1,    // "My machines are the future! ..." (5808): MT6
        SAY_MT_MINES        = 2,    // "Explosions! MORE explosions! ..." (5809): MT5
        SAY_MT_KILL         = 3,    // "And STAY dead!" (5810): a player's death
        EMOTE_MT_FACE       = 4,    // "%s opens a bomb chute!": MT1
        EMOTE_MT_OVERRIDE   = 5,    // "%s overrides the bomb chutes!": MT6
        EMOTE_MT_STICKY     = 6,    // "A Sticky Bomb latches onto $n!": MT12
        EMOTE_MT_BIG_ONE    = 7,    // "The Big One rolls out. Share the blast!": MT13
        EMOTE_MT_DETONATOR  = 8,    // "%s reaches for his detonator!": MT14
    };
    inline constexpr std::uint8_t kFirstPackageTextGroup = 9;

    // The registry tags of his mechanics: G1's `gnomeregan-shapes` block for rows 8 and 9 (STAGE-G1-REPORT "Bars",
    // BM MechanicDrill.h kGnBarTags; LESSONS A.3 #4), so a live ledger reads as the drill's. 78 and 79 are not drilled.
    enum ThermapluggTags : std::uint32_t
    {
        TAG_MT_BIG_ONE      = 70,   // MT13 the Stack on The Big One (drill Stack/70, gated)
        TAG_MT_PLATE        = 71,   // MT4 the plates, ranked DwellSoaks (drill Soak/71, group)
        TAG_MT_BOMB_RING    = 72,   // MT3 the 8 yd outline on a walking bomb (telegraph only; drill Zone/72, reported)
        TAG_MT_BOMB_BLAST   = 73,   // MT3, MT8 to MT11, MT13, MT14 the blasts (RegistryHit; drill Zone/73, reported)
        TAG_MT_BOMB_RUN     = 74,   // MT3 the marked player's keep-away (RunOut, bots only; drill RunOut/74, gated)
        TAG_MT_MINE         = 75,   // MT5 the mine's trigger ring and its blast (drill Zone/75, gated)
        TAG_MT_MINE_RING    = 76,   // MT5 the 6 yd blast ring (telegraph only; drill Zone/76, reported)
        TAG_MT_DETONATOR    = 77,   // MT14 the drill's "not kicked" bar (Soak/77); live the cast has no zone
        TAG_MT_STICKY       = 78,   // MT12 the Sticky Bomb's RunOut (not drilled)
        TAG_MT_FIRE_PATCH   = 79,   // MT9 the fire patch (not drilled)
    };
    inline constexpr std::uint32_t kFirstPackageTag = 80;    // the packages' own tags (D6Hb's drill row 10: 80-85)

    struct DrillTag
    {
        char const* name;
        std::uint32_t tag;
    };

    // LESSONS A.3 #4: the tag table diffed against BM's gnomeregan-shapes drill (rows 8 and 9) at WP close.
    inline constexpr std::array<DrillTag, 10> kDrillTags{ {
        { "big-one", TAG_MT_BIG_ONE }, { "plate", TAG_MT_PLATE }, { "bomb-ring", TAG_MT_BOMB_RING },
        { "bomb-blast", TAG_MT_BOMB_BLAST }, { "bomb-run", TAG_MT_BOMB_RUN }, { "mine", TAG_MT_MINE },
        { "mine-ring", TAG_MT_MINE_RING }, { "detonator", TAG_MT_DETONATOR }, { "sticky", TAG_MT_STICKY },
        { "fire-patch", TAG_MT_FIRE_PATCH },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Modes, faces, bombs
    // ----------------------------------------------------------------------------------------------------------------
    enum class Mode : std::uint8_t
    {
        Normal = 0,
        Heroic = 1,
        HardMode = 2,   // the Whole Workshop: heroic with the packages built (SP 1799's column)
    };
    inline constexpr std::array<char const*, 3> kModeNames{ { "normal", "heroic", "hardmode" } };

    constexpr Mode ModeFor(bool heroic, bool hardMode)
    {
        return !heroic ? Mode::Normal : hardMode ? Mode::HardMode : Mode::Heroic;
    }

    constexpr std::size_t ModeIndex(Mode mode)
    {
        return static_cast<std::size_t>(mode);
    }

    // Ruling 64: face 01 Walking, 02 Incendiary, 03 Frost, 04 Radioactive, 05 Sticky, 06 The Big One (heroic); every
    // face builds Walking Bombs on normal. The face index is the face's number - 1.
    enum class BombType : std::uint8_t
    {
        Walking = 0,
        Incendiary = 1,
        Frost = 2,
        Radioactive = 3,
        Sticky = 4,
        BigOne = 5,
    };
    std::size_t constexpr kBombTypeCount = 6;

    inline constexpr std::array<char const*, kBombTypeCount> kBombTypeNames{ {
        "walking", "incendiary", "frost", "radioactive", "sticky", "big-one" } };

    constexpr BombType FaceBomb(Mode mode, std::uint32_t face)
    {
        return mode == Mode::Normal || face >= GnomereganRework::kFaceCount ? BombType::Walking
            : static_cast<BombType>(face);
    }

    // Face 06's index: The Big One's face on heroic and the hard mode (normal's face 06 builds Walking Bombs).
    inline constexpr std::uint32_t kBigOneFace = static_cast<std::uint32_t>(BombType::BigOne);

    // The creature of a bomb type (0: the Sticky Bomb is an aura, not a unit). Never the gear's 301100 (s7 #40 A).
    constexpr std::uint32_t BombEntry(BombType type)
    {
        switch (type)
        {
            case BombType::Walking:     return GnomereganRework::NPC_WALKING_BOMB;
            case BombType::Incendiary:  return GnomereganRework::NPC_INCENDIARY_BOMB;
            case BombType::Frost:       return GnomereganRework::NPC_FROST_BOMB;
            case BombType::Radioactive: return GnomereganRework::NPC_RADIOACTIVE_BOMB;
            case BombType::BigOne:      return GnomereganRework::NPC_THE_BIG_ONE;
            default:                    return 0;
        }
    }

    // Rule 32: every bomb rule keys by entry, never by name or display.
    constexpr std::optional<BombType> BombTypeOfEntry(std::uint32_t entry)
    {
        if (entry == 0)
            return std::nullopt;
        for (std::size_t i = 0; i < kBombTypeCount; ++i)
            if (BombEntry(static_cast<BombType>(i)) == entry)
                return static_cast<BombType>(i);
        return std::nullopt;
    }

    // The four walking bombs mark a player, walk at them and can be killed (MT3, MT8 to MT11). The hard mode's
    // Duplication (MT16) is theirs only: never The Big One or the Sticky Bomb.
    constexpr bool WalksAtPlayer(BombType type)
    {
        return type == BombType::Walking || type == BombType::Incendiary || type == BombType::Frost
            || type == BombType::Radioactive;
    }

    inline constexpr std::array<std::uint32_t, 4> kWalkingBombEntries{ {
        GnomereganRework::NPC_WALKING_BOMB, GnomereganRework::NPC_INCENDIARY_BOMB, GnomereganRework::NPC_FROST_BOMB,
        GnomereganRework::NPC_RADIOACTIVE_BOMB } };

    // SP 1704: the plates after an Override, The Big One first and the plain Walking Bomb last. KT-G: each plate keeps
    // its face's priority as its DwellSoaks rank at all times (lower is served first).
    constexpr std::int32_t FacePriorityRank(BombType type)
    {
        switch (type)
        {
            case BombType::BigOne:      return 0;
            case BombType::Sticky:      return 1;
            case BombType::Incendiary:  return 2;
            case BombType::Frost:       return 3;
            case BombType::Radioactive: return 4;
            default:                    return 5;
        }
    }

    // Normal plates are all alike: rank 0 for every one keeps the set unranked (DwellSoaks' old path).
    constexpr std::int32_t PlateRank(Mode mode, std::uint32_t face)
    {
        return mode == Mode::Normal ? 0 : FacePriorityRank(FaceBomb(mode, face));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent and timer a named constant; percents of the difficulty's reference row; the
    // arrays are by mode: normal, heroic, the Whole Workshop)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using GnomereganRework::kWarningFloorMs;

        // MT1, MT6 the faces
        inline constexpr std::uint32_t kFaceFirstMs = 10000;
        inline constexpr std::array<std::uint32_t, 3> kFaceEveryMs{ { 20000, 15000, 12000 } };
        inline constexpr std::array<std::uint32_t, 3> kOverrideEveryMs{ { 45000, 45000, 35000 } };
        // The first Override (GN2 E3, user 2026-12-04): heroic waits until 60 s, so the lockouts of the 10, 25 and
        // 40 s faces have run out before every face opens; normal and the hard mode open it at their period.
        inline constexpr std::array<std::uint32_t, 3> kOverrideFirstMs{ { 45000, 60000, 35000 } };
        inline constexpr std::uint32_t kOverrideFacesNormal = 3;        // heroic and up: every closed face (0)

        // MT2 the chutes
        // GN2 face cadence (user 2026-12-04), per mode { normal, heroic, hard mode }: on normal and heroic an opened
        // face builds its first bomb 2 s after it opens, then one every 10 s (was 8 s) until shut; heroic's Big One
        // face every 15 s (was 16 s), its first still E1's 6 s. Normal never builds a Big One or a Sticky Bomb. The
        // hard mode keeps 2 s / 8 s; its Big One goes 16 s -> 15 s, as heroic's (at least as hard, ruling 53).
        inline constexpr std::array<std::uint32_t, 3> kBombEveryMs{ { 10000, 10000, 8000 } };
        inline constexpr std::array<std::uint32_t, 3> kBigOneEveryMs{ { 15000, 15000, 15000 } };
        inline constexpr std::array<std::uint32_t, 3> kStickyEveryMs{ { 10000, 10000, 8000 } };
        inline constexpr std::array<std::uint32_t, 3> kBombFirstAfterOpenMs{ { 2000, 2000, 2000 } };
        // The Big One's face builds its first one this long after it opens (GN2 E1, user 2026-12-04): a prompt plate
        // (every trip takes 2.3 s or more) shuts the face before The Big One leaves it. Heroic only; normal's face 06
        // builds Walking Bombs (kBombFirstAfterOpenMs, 2 s), and the hard mode keeps the 2 s (at least heroic's
        // pressure).
        inline constexpr std::array<std::uint32_t, 3> kBigOneFirstAfterOpenMs{ { 2000, 6000, 2000 } };
        inline constexpr std::uint32_t kBombCapNormal = 8;              // heroic and up: no cap (rule 23)

        // MT3 the Walking Bomb (s7 #31 B: 4.6 yd/s, so the 37 yd walk from the alcove mouth stays 8 s)
        inline constexpr float kBombSpeedYdPerSec = 4.6f;
        inline constexpr float kBombReachYd = 3.f;
        inline constexpr float kBombBlastYd = 8.f;
        inline constexpr float kBlastZBandYd = 6.f;
        inline constexpr std::array<float, 3> kBombBlastPct{ { 40.f, 60.f, 70.f } };
        inline constexpr std::uint32_t kBombWalkMs = 8000;              // SP: "about 8 sec from the wall"
        inline constexpr std::uint32_t kBombFuseMs = 60000;             // (switch, unruled) a kited bomb blows then
        inline constexpr std::uint32_t kBombRingWarnMs = 120000;        // the outline never resolves (canceled first)
        inline constexpr bool kDrawBombRings = true;
        // The bots' keep-away (TAG_MT_BOMB_RUN) starts only once the bomb is this close to its target (GN2 C, user
        // 2026-12-04): about 2.5 s of walk at 4.6 yd/s, so only the bombs closing in make carriers, not every walk.
        inline constexpr float kBombKeepAwayFromYd = 12.f;
        inline constexpr std::uint32_t kBombDespawnMs = 1500;           // the body after its blast look
        inline constexpr std::uint32_t kStopOnControlMs = 1000;         // a stun or a toss halts it (a reward)

        // MT4 the plates (ruling 39, s7 #30 A: 25 yd out on each face's bearing)
        inline constexpr float kPlateTouchYd = 3.f;                     // (guess) the BM Soak disc
        // The Locked Out aura's own duration (the spell's, dbc-tools LOCKED_OUT_MS): normal and the hard mode.
        inline constexpr std::uint32_t kLockedOutMs = 30000;
        // Per mode (GN2 C3, user 2026-12-04): heroic 20 s, so players are free again before the next Override (r12:
        // all five were still Locked Out at the 105 s Override, and face 6 opened with nobody to shut it). Normal and
        // the hard mode keep the spell's 30 s (the hard mode at least as hard as heroic, ruling 53).
        inline constexpr std::array<std::uint32_t, 3> kLockedOutModeMs{ { 30000, 20000, 30000 } };

        // MT5 the mines (ruling 41: a 3 yd inner ring sets one off, a 6 yd outer ring is its blast)
        inline constexpr std::array<std::uint32_t, 3> kMineEveryMs{ { 15000, 15000, 12000 } };
        inline constexpr std::uint32_t kMineFirstMs = 8000;             // (guess) SP MT5
        inline constexpr std::uint32_t kMineCountNormal = 3;            // heroic and up: every player (0)
        inline constexpr std::uint32_t kMineArmMs = 3000;
        inline constexpr std::uint32_t kMineGraceMs = 500;
        inline constexpr float kMineTriggerYd = 3.f;
        inline constexpr float kMineBlastYd = 6.f;
        inline constexpr std::array<std::uint32_t, 3> kMineLifeMs{ { 45000, 60000, 75000 } };
        inline constexpr std::array<float, 3> kMinePct{ { 40.f, 60.f, 70.f } };
        // GN2 A (user 2026-12-04, every mode): a mine lands at least this far from every plate's center, the trigger
        // ring plus the plate's touch disc plus 1 yd, so a mine never covers a plate (a face it could reopen).
        inline constexpr float kMinePlateClearYd = kMineTriggerYd + kPlateTouchYd + 1.f;

        // MT7 Knock Away (stock cadence 13-14 s; SP: every 15 s)
        inline constexpr std::uint32_t kKnockFirstMs = 3000;
        inline constexpr std::uint32_t kKnockEveryMs = 15000;
        inline constexpr std::uint32_t kKnockRetryMs = 1000;            // his target out of reach: try again

        // MT9 the fire patch
        inline constexpr float kFirePatchYd = 8.f;
        inline constexpr std::uint32_t kFirePatchMs = 20000;
        inline constexpr std::uint32_t kFirePatchTickMs = 1000;
        inline constexpr float kFirePatchPct = 15.f;

        // MT11 the Radioactive Poison: 4% a second a stack for 12 s (guess; the DT spell carries it in hundredths)
        inline constexpr std::uint32_t kRadioPoisonHundredths = 400;
        inline constexpr std::uint32_t kRadioPoisonMs = 12000;

        // MT12 the Sticky Bomb
        inline constexpr std::uint32_t kStickyFuseMs = 5000;
        inline constexpr float kStickyYd = 8.f;
        inline constexpr std::array<float, 3> kStickyPct{ { 60.f, 60.f, 70.f } };   // normal never builds one

        // MT13 The Big One (s7 #38 h: 3 yd/s; ruling 40)
        inline constexpr float kBigOneSpeedYdPerSec = 3.f;
        inline constexpr float kBigOneYd = 8.f;
        inline constexpr float kBigOnePct = 100.f;
        inline constexpr float kBigOneArriveYd = 1.5f;                  // the log's "arrived" (BigOneBlows)
        // The bots drop their plate jobs (the plates' Soaks become human-only) this long before a Big One lands, so
        // they stack (GN2 D, user 2026-12-04). Humans may still touch a plate.
        inline constexpr std::uint32_t kBigOnePlatePauseMs = 5000;
        // HEROIC-13 D1 (user 2026-12-05): while The Big One's face is open or a Big One walks, a mine lands at least
        // this far from the room's center (the Big One's Stack point): its 8 yd disc plus a mine's 3 yd trigger ring,
        // so no mine is set off by the group stacking on it.
        inline constexpr float kMineBigOneClearYd = kBigOneYd + kMineTriggerYd;
        // R14 N-5: mines pushed onto that ring in one wave keep at least this far apart along it (their 3 yd trigger
        // rings never overlap, so one step sets off one mine).
        inline constexpr float kMineRingSpreadYd = 2.f * kMineTriggerYd;

        // MT14 Remote Detonator (heroic)
        inline constexpr std::uint32_t kDetonatorCastMs = 3000;
        inline constexpr std::uint32_t kDetonatorFirstMs = 20000;       // (guess) SP MT14
        inline constexpr std::array<std::uint32_t, 3> kDetonatorEveryMs{ { 0, 25000, 20000 } };
        inline constexpr std::uint32_t kDetonatorRetryMs = 1000;        // a refused cast (a locked school) retries
        inline constexpr std::uint8_t kDetonatorKickPriority = 3;

        // The bots' boss data: the walking bombs before him for the ranged
        inline constexpr std::int8_t kBombTargetPriority = 2;
        inline constexpr std::uint8_t kFrostRootDispelPriority = 2;
        inline constexpr std::uint8_t kRadioPoisonDispelPriority = 1;

        // His kill line, at most this often (the stock cooldown)
        inline constexpr std::uint32_t kKillLineCooldownMs = 5000;

        // Every warning the players read is at least the 1.5 s floor (SYS 4).
        static_assert(kMineArmMs >= kWarningFloorMs, "a mine arms in no less than 1.5 s");
        static_assert(kBombWalkMs >= kWarningFloorMs, "a bomb walks in no less than 1.5 s");
        static_assert(kStickyFuseMs >= kWarningFloorMs, "the Sticky Bomb's fuse is no less than 1.5 s");
        static_assert(kDetonatorCastMs >= kWarningFloorMs, "the Remote Detonator's bar is no less than 1.5 s");
        static_assert(kKnockEveryMs >= kKnockFirstMs, "Knock Away");
        static_assert(kMineBlastYd > kMineTriggerYd, "ruling 41: the blast ring is larger than the trigger ring");
        static_assert(kBombKeepAwayFromYd > kBombBlastYd, "the keep-away starts before the bomb is in blast reach");
        static_assert(kBigOneFirstAfterOpenMs[1] >= 6000, "GN2 E1: heroic's Big One waits 6 s after its face opens");
        static_assert(kOverrideFirstMs[0] == kOverrideEveryMs[0], "normal's first Override is unchanged");
        static_assert(kBigOneFirstAfterOpenMs[2] <= kBigOneFirstAfterOpenMs[1]
            && kOverrideFirstMs[2] <= kOverrideFirstMs[1], "the hard mode is at least as hard as heroic");
        static_assert(kBombEveryMs[2] <= kBombEveryMs[1] && kBigOneEveryMs[2] <= kBigOneEveryMs[1]
            && kStickyEveryMs[2] <= kStickyEveryMs[1] && kBombFirstAfterOpenMs[2] <= kBombFirstAfterOpenMs[1],
            "the hard mode's chutes are at least as fast as heroic's");
        static_assert(kBombFirstAfterOpenMs[1] >= kWarningFloorMs, "an opened face's first bomb: the warning floor");
        static_assert(kLockedOutModeMs[0] == kLockedOutMs && kLockedOutModeMs[2] == kLockedOutMs,
            "normal and the hard mode keep the Locked Out spell's own duration");
        static_assert(kLockedOutModeMs[2] >= kLockedOutModeMs[1], "the hard mode locks out at least as long as heroic");
        // HEROIC-13 D1: a mine pushed out to the disc's edge is still clear of every plate (25 yd out).
        static_assert(GnomereganRework::kPlateRadiusYd - kMineBigOneClearYd > kMinePlateClearYd + 1.f,
            "the Big One's mine clearance and the plates' never overlap");
    }

    // One mode's numbers (SP 1632-1644, and 1799's hard mode column; ruling 53).
    struct ModeValues
    {
        std::uint32_t faceEveryMs;
        std::uint32_t overrideEveryMs;
        std::uint32_t overrideFirstMs;      // the first Override's time in the pull
        std::uint32_t overrideFaces;        // 0: every closed face
        std::uint32_t bombCap;              // 0: no cap
        std::uint32_t bombHealth;
        float blastPct;
        bool blowWhenKilled;                // MT8
        bool typedFaces;                    // MT9 to MT13
        std::uint32_t mineEveryMs;
        std::uint32_t mineCount;            // 0: every player
        std::uint32_t mineLifeMs;
        float minePct;
        std::uint32_t detonatorEveryMs;     // 0: none
        float stickyPct;
        std::uint32_t lockedOutMs;          // MT4 the plate lockout (GN2 C3: heroic 20 s)
    };

    constexpr ModeValues ValuesFor(Mode mode)
    {
        std::size_t const i = ModeIndex(mode);
        bool const normal = mode == Mode::Normal;
        return ModeValues{
            Tune::kFaceEveryMs[i],
            Tune::kOverrideEveryMs[i],
            Tune::kOverrideFirstMs[i],
            normal ? Tune::kOverrideFacesNormal : 0,
            normal ? Tune::kBombCapNormal : 0,
            mode == Mode::HardMode ? GnomereganRework::Health::kWalkingBombHardMode
                : GnomereganRework::Health::kWalkingBomb(!normal),
            Tune::kBombBlastPct[i],
            !normal,
            !normal,
            Tune::kMineEveryMs[i],
            normal ? Tune::kMineCountNormal : 0,
            Tune::kMineLifeMs[i],
            Tune::kMinePct[i],
            Tune::kDetonatorEveryMs[i],
            Tune::kStickyPct[i],
            Tune::kLockedOutModeMs[i],
        };
    }

    // How often a face's chute builds (MT2; GN2 face cadence): normal and heroic every 10 s, The Big One every 15 s
    // (heroic and the hard mode); the hard mode's other chutes every 8 s.
    constexpr std::uint32_t ChuteEveryMs(Mode mode, BombType type)
    {
        std::size_t const i = ModeIndex(mode);
        return type == BombType::BigOne ? Tune::kBigOneEveryMs[i]
            : type == BombType::Sticky ? Tune::kStickyEveryMs[i] : Tune::kBombEveryMs[i];
    }

    // MT2: how long after its face opens a chute builds its first bomb (GN2 E1: The Big One waits 6 s on heroic;
    // every other chute, and every hard mode chute, 2 s).
    constexpr std::uint32_t FirstBuildAfterOpenMs(Mode mode, BombType type)
    {
        return type == BombType::BigOne ? Tune::kBigOneFirstAfterOpenMs[ModeIndex(mode)]
            : Tune::kBombFirstAfterOpenMs[ModeIndex(mode)];
    }

    // The blast of a walking bomb type: the spell, its school (SharedDefines SpellSchools) and its rider.
    struct BlastKind
    {
        std::uint32_t spellId;
        std::uint8_t school;
        std::uint32_t rider;
    };

    constexpr BlastKind BlastOf(BombType type)
    {
        switch (type)
        {
            case BombType::Incendiary:  return { SPELL_MT_INCENDIARY_BLAST, 2, 0 };
            case BombType::Frost:       return { SPELL_MT_FROST_BLAST, 4, SPELL_MT_FROST_ROOT };
            case BombType::Radioactive: return { SPELL_MT_RADIO_BLAST, 3, SPELL_MT_RADIO_POISON };
            case BombType::BigOne:      return { SPELL_MT_BIG_ONE_BLAST, 2, 0 };
            case BombType::Sticky:      return { SPELL_MT_STICKY_BLAST, 2, 0 };
            default:                    return { SPELL_MT_BOMB_BLAST, 2, 0 };
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Clocks and picks
    // ----------------------------------------------------------------------------------------------------------------

    // RB-17: the next due time of a beat that fired at `now` (it was due at `due`): one period on, never closer than
    // half a period to now (a late beat never fires twice in a row and never starves another).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    using FaceMask = std::array<bool, GnomereganRework::kFaceCount>;

    constexpr std::uint32_t OpenCount(FaceMask const& open)
    {
        std::uint32_t n = 0;
        for (bool const o : open)
            n += o ? 1 : 0;
        return n;
    }

    // `count` distinct closed faces at random (0: every closed face, in face order); fewer when fewer are closed.
    // `rand(n)` returns [0, n).
    template <class Rand>
    std::vector<std::uint32_t> PickClosedFaces(FaceMask const& open, std::uint32_t count, Rand&& rand)
    {
        std::vector<std::uint32_t> closed;
        for (std::uint32_t i = 0; i < GnomereganRework::kFaceCount; ++i)
            if (!open[i])
                closed.push_back(i);
        if (count == 0 || count >= closed.size())
            return closed;
        std::vector<std::uint32_t> picked;
        while (picked.size() < count)
        {
            std::size_t const at = static_cast<std::size_t>(rand(static_cast<std::uint32_t>(closed.size())))
                % closed.size();
            picked.push_back(closed[at]);
            closed.erase(closed.begin() + static_cast<std::ptrdiff_t>(at));
        }
        return picked;
    }

    // HEROIC-13 B1 (user 2026-12-05): may the face timer (MT1) open this face? On heroic never The Big One's: there it
    // comes only from the Overrides (at most one per 45 s, no chain off a face the bots shut first). Normal's face 06
    // builds Walking Bombs (no Big One) and the hard mode keeps the old rule (at least as hard as heroic, ruling 53).
    // The Overrides and a package's or a GM's OpenFace never ask this.
    constexpr bool FaceTimerMayOpen(Mode mode, std::uint32_t face)
    {
        return mode != Mode::Heroic || FaceBomb(mode, face) != BombType::BigOne;
    }

    // The faces the timer must not pick: the open ones and those FaceTimerMayOpen refuses (PickClosedFaces' input).
    constexpr FaceMask FaceTimerBlocked(Mode mode, FaceMask const& open)
    {
        FaceMask blocked{};
        for (std::uint32_t i = 0; i < GnomereganRework::kFaceCount; ++i)
            blocked[i] = open[i] || !FaceTimerMayOpen(mode, i);
        return blocked;
    }

    // HEROIC-15 A (user 2026-12-05): a new walking bomb, a Duplication copy without a target or a Sticky picks a
    // player no live walking bomb has marked; only when every player is marked does it pick among all of them. Two
    // bombs stack on one player only when there is nobody else. Also a paused bomb's re-pick and a chase re-pick that
    // lands on a marked player. `marked` must not be empty; returns an index into it; `rand(n)` is [0, n).
    template <class Rand>
    std::size_t PickUnmarkedIndex(std::vector<bool> const& marked, Rand&& rand)
    {
        std::vector<std::size_t> pool;
        for (std::size_t i = 0; i < marked.size(); ++i)
            if (!marked[i])
                pool.push_back(i);
        if (pool.empty())
            return static_cast<std::size_t>(rand(static_cast<std::uint32_t>(marked.size()))) % marked.size();
        return pool[static_cast<std::size_t>(rand(static_cast<std::uint32_t>(pool.size()))) % pool.size()];
    }

    // MT2: a due chute builds unless the normal cap of living bombs is reached (the due bomb is skipped, not queued).
    constexpr bool ChuteMayBuild(std::uint32_t cap, std::uint32_t aliveBombs)
    {
        return cap == 0 || aliveBombs < cap;
    }

    // MT5: how many players get a mine (normal 3, heroic and up every player).
    constexpr std::uint32_t MineTargets(std::uint32_t count, std::uint32_t players)
    {
        return count == 0 ? players : std::min(count, players);
    }

    // The blasts' reach: 2D within `radius` and within `zBand` above or below.
    inline bool InBlast(DungeonKit::Vec2 center, float centerZ, DungeonKit::Vec2 p, float pZ, float radius,
        float zBand)
    {
        return DungeonKit::Distance(center, p) <= radius && std::fabs(pZ - centerZ) <= zBand;
    }

    // MT13 (ruling 40, s7 #38 h): The Big One's 100% is split evenly among the players within 8 yd of it; with nobody
    // there the whole fight takes the full blast (designer question 1). The percent each player in `inside` takes, or
    // with `inside` 0 the percent every player of the fight takes.
    constexpr float BigOneSharePct(std::uint32_t inside, float totalPct)
    {
        return inside == 0 ? totalPct : totalPct / static_cast<float>(inside);
    }

    // MT13 (F-1d, STAGE-R-1-C Minor-2): the bots' Stack on The Big One resolves when its walk to the center should end
    // (the straight walk's time, never under the warning floor), and the bomb blows then, wherever it is: on time it is
    // at the center; a point move that ends short holds it there until then; a slower walk blows on the way, under the
    // Stack that follows it. The Stack, the drill's row (the Stack lands at the arrival) and the blast agree, and no
    // walk outlives its Stack.
    constexpr std::uint32_t BigOneStackMs(std::uint32_t walkMs)
    {
        return walkMs < Tune::kWarningFloorMs ? Tune::kWarningFloorMs : walkMs;
    }

    constexpr bool BigOneBlows(std::uint64_t ageMs, std::uint32_t stackMs)
    {
        return ageMs >= stackMs;
    }

    // GN2 D: the plates are human-only while a Big One is within its last kBigOnePlatePauseMs (it has not blown yet).
    constexpr bool BigOnePausesPlates(std::uint64_t ageMs, std::uint32_t stackMs)
    {
        return ageMs < stackMs && ageMs + Tune::kBigOnePlatePauseMs >= stackMs;
    }

    // GN2 D, RF7 N2: may the bots take this plate now? Not in a Big One's last 5 s, except The Big One's own face when
    // it opened during that pause (it can still stop the next one: E1's 6 s).
    constexpr bool PlateForBots(bool pause, bool bigOneFace, bool openedDuringPause)
    {
        return !pause || (bigOneFace && openedDuringPause);
    }

    // GN2 C: a walking bomb's keep-away on its target starts once the bomb is within kBombKeepAwayFromYd of it, and
    // stays until the bomb blows or changes target (no flicker when the target runs). RF7 I2: normal keeps the old
    // keep-away over the whole walk.
    constexpr bool BombKeepAwayDue(Mode mode, bool alreadyOn, float bombToTargetYd)
    {
        return mode == Mode::Normal || alreadyOn || bombToTargetYd <= Tune::kBombKeepAwayFromYd;
    }

    // GN2 A, RF7 I2: the bots keep out of a mine's 6 yd ring only over a Detonator's bar where the mode has one; normal
    // (no Detonator) keeps the old ring for the mine's whole life.
    constexpr bool MineRingsHotOnDetonate(Mode mode)
    {
        return ValuesFor(mode).detonatorEveryMs != 0;
    }

    // Milliseconds a walker needs over `distanceYd` at `speedYdPerSec`.
    constexpr std::uint32_t WalkMs(float distanceYd, float speedYdPerSec)
    {
        return speedYdPerSec <= 0.f ? 0 : static_cast<std::uint32_t>(distanceYd / speedYdPerSec * 1000.f + 0.5f);
    }

    // A plate takes a touch while its face is open and the toucher is not Locked Out (MT4).
    constexpr bool PlateTakes(bool faceOpen, bool lockedOut)
    {
        return faceOpen && !lockedOut;
    }

    // GN2 A: is a mine at `p` clear of every plate (at least kMinePlateClearYd from each plate's center)?
    inline bool MineClearOfPlates(DungeonKit::Vec2 p)
    {
        for (GnomereganRework::Point3 const& plate : GnomereganRework::kPlateSpots)
            if (DungeonKit::Distance(p, plate.XY()) < Tune::kMinePlateClearYd)
                return false;
        return true;
    }

    // GN2 A (user 2026-12-04, every mode): where a mine laid at a player's feet `at` lands. Clear of every plate: `at`
    // itself. Otherwise the first point on the line from `at` to the room's center that clears every plate (the
    // center is 25 yd from each, so one always does). A point within 7 yd of a plate is within 32 yd of the center,
    // inside the 38.5 yd bowl, so the whole line, and the spot, stays on the room's floor.
    inline DungeonKit::Vec2 MineSpotClearOfPlates(DungeonKit::Vec2 at)
    {
        if (MineClearOfPlates(at))
            return at;
        DungeonKit::Vec2 const center = GnomereganRework::kRoomCenter.XY();
        float const length = DungeonKit::Distance(at, center);
        if (length < 0.001f)
            return center;
        DungeonKit::Vec2 const dir{ (center.x - at.x) / length, (center.y - at.y) / length };
        auto pointAt = [&](float s) { return DungeonKit::Vec2{ at.x + dir.x * s, at.y + dir.y * s }; };
        // Each plate covers one stretch of the line; the answer is its start or a stretch's far end. 0.01 yd past
        // the end keeps float rounding off the 7 yd line.
        float const clear = Tune::kMinePlateClearYd + 0.01f;
        std::vector<float> candidates{ 0.f };
        for (GnomereganRework::Point3 const& plate : GnomereganRework::kPlateSpots)
        {
            float const wx = at.x - plate.x;
            float const wy = at.y - plate.y;
            float const b = wx * dir.x + wy * dir.y;
            float const disc = b * b - (wx * wx + wy * wy - clear * clear);
            if (disc <= 0.f)
                continue;
            float const s2 = -b + std::sqrt(disc);
            if (s2 > 0.f && s2 < length)
                candidates.push_back(s2);
        }
        std::sort(candidates.begin(), candidates.end());
        for (float const s : candidates)
            if (MineClearOfPlates(pointAt(s)))
                return pointAt(s);
        return center;
    }

    // HEROIC-13 D1 (user 2026-12-05, R14 S-2 ruling A): must this mode's mines keep out of The Big One's disc? In a
    // mode that builds The Big One (heroic and the hard mode), on every wave: a mine lives 60 s (75 s) and an Override
    // comes within that, so a mine laid while face 06 is shut still sits in the next stack. Normal: never.
    constexpr bool MinesClearBigOneDisc(Mode mode)
    {
        return FaceBomb(mode, kBigOneFace) == BombType::BigOne;
    }

    // Is a mine at `p` clear of The Big One's disc (at least kMineBigOneClearYd from the room's center, where The Big
    // One walks and the group stacks on it)?
    inline bool MineClearOfBigOneDisc(DungeonKit::Vec2 p)
    {
        return DungeonKit::Distance(p, GnomereganRework::kRoomCenter.XY()) >= Tune::kMineBigOneClearYd;
    }

    // Where a mine laid at a player's feet `at` lands: clear of every plate (MineSpotClearOfPlates), and with
    // `clearBigOneDisc` also out of The Big One's disc: a spot inside it moves straight out from the center, on the
    // bearing from the center to the spot (to `at` when the spot is the center; due +x when `at` is too), to
    // kMineBigOneClearYd. That ring is 14 yd inside every plate (25 yd out), so the moved spot stays clear of the
    // plates and on the room's floor.
    inline DungeonKit::Vec2 MineSpot(DungeonKit::Vec2 at, bool clearBigOneDisc)
    {
        DungeonKit::Vec2 const spot = MineSpotClearOfPlates(at);
        if (!clearBigOneDisc || MineClearOfBigOneDisc(spot))
            return spot;
        DungeonKit::Vec2 const center = GnomereganRework::kRoomCenter.XY();
        DungeonKit::Vec2 from = spot;
        if (DungeonKit::Distance(from, center) < 0.001f)
            from = at;
        float const length = DungeonKit::Distance(from, center);
        DungeonKit::Vec2 const dir = length < 0.001f ? DungeonKit::Vec2{ 1.f, 0.f }
            : DungeonKit::Vec2{ (from.x - center.x) / length, (from.y - center.y) / length };
        // 0.01 yd past the ring keeps float rounding off the 11 yd line.
        float const out = Tune::kMineBigOneClearYd + 0.01f;
        return DungeonKit::Vec2{ center.x + dir.x * out, center.y + dir.y * out };
    }

    // R14 N-5: one wave's mine at `at` (MineSpot), and when the disc rule pushed it onto the ring, walked along the
    // ring (alternately either way, kMineRingSpreadYd of arc per step, up to 12 steps a side) until it is at least
    // kMineRingSpreadYd from every mine `laid` earlier in the wave. The ring stays clear of the plates and the disc.
    // No free spot: the pushed spot as is.
    inline DungeonKit::Vec2 MineWaveSpot(DungeonKit::Vec2 at, bool clearBigOneDisc,
        std::vector<DungeonKit::Vec2> const& laid)
    {
        DungeonKit::Vec2 const spot = MineSpot(at, clearBigOneDisc);
        if (!clearBigOneDisc || MineClearOfBigOneDisc(MineSpotClearOfPlates(at)))
            return spot;    // not pushed: at the feet (or nudged off a plate), as before
        auto spaced = [&laid](DungeonKit::Vec2 p)
        {
            for (DungeonKit::Vec2 const& q : laid)
                if (DungeonKit::Distance(p, q) < Tune::kMineRingSpreadYd)
                    return false;
            return true;
        };
        if (spaced(spot))
            return spot;
        DungeonKit::Vec2 const center = GnomereganRework::kRoomCenter.XY();
        float const r = DungeonKit::Distance(spot, center);
        float const a0 = std::atan2(spot.y - center.y, spot.x - center.x);
        float const step = Tune::kMineRingSpreadYd / r;
        for (int k = 1; k <= 12; ++k)
            for (int const sign : { 1, -1 })
            {
                float const a = a0 + float(sign * k) * step;
                DungeonKit::Vec2 const p{ center.x + r * std::cos(a), center.y + r * std::sin(a) };
                if (spaced(p))
                    return p;
            }
        return spot;
    }

    // GN2 E6 (user 2026-12-04): the face timer holds (its countdown stops) while every living fight player is Locked
    // Out, so it never opens a face nobody may shut; it resumes where it stopped once one of them is free. Normal and
    // heroic; the hard mode never holds (at least as hard as heroic, ruling 53). The Overrides never hold.
    constexpr bool FaceTimerHolds(Mode mode, std::uint32_t players, std::uint32_t lockedOut)
    {
        return mode != Mode::HardMode && players > 0 && lockedOut >= players;
    }

    // The hard mode packages' damage factors (ThermapluggFight.h DamageFactor): the product, never below 0.
    inline float CombinedFactor(std::vector<float> const& factors)
    {
        float f = 1.f;
        for (float const x : factors)
            f *= std::max(0.f, x);
        return f;
    }

    // The packages' health thresholds (MT15: 90 / 75 / 60 / 45 / 30): each fires once per pull, highest first, when
    // his health falls to or under it.
    class ThresholdLatch
    {
    public:
        void Arm(std::vector<float> thresholds)
        {
            _left = std::move(thresholds);
            std::sort(_left.begin(), _left.end(), [](float a, float b) { return a > b; });
        }

        // The thresholds crossed now, highest first; each only once.
        std::vector<float> Crossed(float healthPct)
        {
            std::vector<float> out;
            while (!_left.empty() && healthPct <= _left.front())
            {
                out.push_back(_left.front());
                _left.erase(_left.begin());
            }
            return out;
        }

        std::size_t Left() const { return _left.size(); }
        void Clear() { _left.clear(); }

    private:
        std::vector<float> _left;
    };
}

#endif
