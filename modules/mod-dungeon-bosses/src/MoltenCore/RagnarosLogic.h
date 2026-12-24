/*
 * mod-dungeon-bosses, Molten Core: Ragnaros's pure rules and numbers (D10;
 * docs/dungeons/molten-core-ragnaros-rework.md; HANDOFF 3.6, 3.7, section 7 #16 to #29). No engine header:
 * tests/mcore_ragnaros_test.cpp includes it as it is. The data twin is apps/dbc-tools
 * source/npcs/molten_core/ragnaros.py (lib/test_mcore_ragnaros.py pins the ids and the shared numbers).
 *
 *   BeatClock         the fixed beats of the fight's clock (Smash, Trap, Wrath, Hand, Splitting Blow, Flames, Seeds)
 *   bands             which part of the floor burns, and for how long it is announced
 *   WrathSlot         when a Wrath comes that two burning bands hold up (ruling R1); WrathDropped: and when not at all
 *   FirstTrapOnFlight a thrown meteor's trap; LineUpSpot: where a marked player throws one onto a trap (#29 A);
 *                     MayAim, AimSpot, AimAgain: at which one, and named again as it moves (ruling R3);
 *                     AimUsable: is that place fit for its carrier
 *   Sons              where they rise, how fast they run, who is killed first, which raid group takes which (#30 A)
 *   TrapToClear       the trap the off tank sets off next
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_RAGNAROS_LOGIC_H

#include "DungeonKitMath.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>
#include <vector>

namespace McRagnaros
{
    using namespace MoltenCoreRework;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    constexpr std::uint32_t kSlot = SLOT_RAGNAROS;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids (HANDOFF 3.3: spells 225680-225799, creatures 302355-302374, gameobjects 301670-301679, tags 1755-1766)
    // ----------------------------------------------------------------------------------------------------------------

    enum Spell : std::uint32_t
    {
        SPELL_SMASH_BAR             = 225680,   // N1: his 3 s cast bar
        SPELL_SMASH_MARK            = 225681,   // N1: on the player he marks
        SPELL_SMASH_HIT             = 225682,   // N1: the hammer (resolve copy)
        SPELL_SMASH_LOOK            = 225683,   // N1: the impact
        SPELL_WAVE_HIT              = 225684,   // N1: a Lava Wave (resolve copy)
        SPELL_WAVE_LOOK             = 225685,   // N1: the embers a wave rolls with
        SPELL_HAMMER_IN_FLOOR       = 225686,   // N1: on him, damage taken up while Sulfuras is in the floor
        SPELL_HAMMER_GLOW           = 225687,   // N1: the glow where it stands
        SPELL_TRAP_LOOK             = 225688,   // N2: an armed trap
        SPELL_TRAP_BURST            = 225689,   // N2: a trap goes off
        SPELL_TRAP_HIT              = 225690,   // N2: the whole raid (resolve copy)
        SPELL_WRATH_MARK            = 225691,   // N3: on a marked player
        SPELL_WRATH_HIT             = 225692,   // N3 (resolve copy)
        SPELL_WRATH_LOOK            = 225693,   // N3: where a circle lands
        SPELL_HAND_HIT              = 225694,   // N3 (resolve copy)
        SPELL_HAND_LOOK             = 225695,   // N3: his blow
        SPELL_LAVA_LANDING          = 225696,   // N3: thrown into the lava (resolve copy)
        SPELL_BURNING_WOUND         = 225697,   // N4: the stacking burn on his tank
        SPELL_SPLIT_BAR             = 225698,   // N5: his 4 s cast bar
        SPELL_SPLIT_HIT             = 225699,   // N5 (resolve copy)
        SPELL_SONS_RISE             = 225700,   // N5: a Son rises
        SPELL_SUPERNOVA_HIT         = 225701,   // N5: a Son reached the hammer (resolve copy)
        SPELL_SUPERNOVA_LOOK        = 225702,   // N5
        SPELL_FLAMES_HIT            = 225703,   // N6 (resolve copy)
        SPELL_FLAMES_NEAR           = 225704,   // N6: the look of each band as it burns
        SPELL_FLAMES_MIDDLE         = 225705,
        SPELL_FLAMES_FAR            = 225706,
        SPELL_MAGMA_BLAST           = 225707,   // stock, as a percent (resolve copy)
        SPELL_SEED_MARK             = 225708,   // H7: on every player while the seeds grow
        SPELL_SEED_HIT              = 225709,   // H7 (resolve copy)
        SPELL_SEED_LOOK             = 225710,   // H7: a seed on the floor
        SPELL_SEED_BURST            = 225711,   // H7: it bursts
        SPELL_ELEMENTAL_RISE        = 225712,   // H7: a Molten Elemental is left behind
        SPELL_METEOR_FALL           = 225713,   // H8: the fall
        SPELL_METEOR_TRAIL          = 225714,   // H8: worn by a rolling meteor
        SPELL_METEOR_HIT            = 225715,   // H8 (resolve copy)
        SPELL_METEOR_TOUCH          = 225716,   // H8: the touch's burst
        SPELL_METEOR_MARK           = 225717,   // H8: on the player it rolls after
    };
    constexpr std::uint32_t kSpellLast = 225717;

    // Stock spells he keeps.
    constexpr std::uint32_t SPELL_STOCK_SUBMERGED = 21859;          // Majordomo's scene puts it on him
    constexpr std::uint32_t SPELL_STOCK_FADE = 21107;               // ... and this
    constexpr std::uint32_t SPELL_STOCK_SUBMERGE_VISUAL = 20567;

    enum Npc : std::uint32_t
    {
        NPC_SON_OF_FLAME            = 12143,    // stock, bound to kAddScript
        NPC_LIVING_METEOR           = 302355,
        NPC_MOLTEN_ELEMENTAL        = 302356,
    };
    constexpr std::uint32_t GO_BURIED_SULFURAS = 301670;

    inline constexpr char kAddScript[] = "npc_mcore_ragnaros_add";              // driven by him: Sons, meteors
    inline constexpr char kElementalScript[] = "npc_mcore_molten_elemental";

    enum Tag : std::uint32_t
    {
        TAG_SMASH                   = 1755,
        TAG_WAVE                    = 1756,
        TAG_TRAP                    = 1757,
        TAG_TRAP_CLEAR              = 1758,
        TAG_WRATH                   = 1759,
        TAG_HAND                    = 1760,
        TAG_SPLIT                   = 1761,
        TAG_FLAMES                  = 1762,
        TAG_SEEDS                   = 1763,
        TAG_METEOR                  = 1764,
        TAG_BLAST                   = 1765,
        TAG_LANDING                 = 1766,
    };

    // creature_text 11502: 1 and 3 are Majordomo's scene's, 0 and 2 unused, 11 on are new. D10H starts at 16.
    enum Text : std::uint8_t
    {
        SAY_FIGHT_BEGINS            = 4,
        SAY_SPLIT_FIRST             = 5,
        SAY_SPLIT_SECOND            = 6,
        SAY_HAND                    = 7,
        SAY_WRATH                   = 8,
        SAY_KILL                    = 9,
        SAY_MAGMA_BLAST             = 10,
        EMOTE_SMASH                 = 11,
        EMOTE_SPLIT                 = 12,
        EMOTE_FLAMES                = 13,
        EMOTE_SEEDS                 = 14,
        EMOTE_METEORS               = 15,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        // The intro's tail, stock: his last line, then the fight.
        constexpr std::uint32_t kIntroSayMs = 5000;
        constexpr std::uint32_t kIntroFightMs = 2500;
        constexpr float kDeathFacing = 4.f;
        constexpr float kRaidYd = 100.f;
        constexpr float kFloorZYd = 14.f;                   // his floor climbs from -232 to about -222
        constexpr std::uint32_t kKillYellPct = 25;
        constexpr float kInspiredPct = 25.f;                // Koro's standard (brands.py)

        // N1 Sulfuras Smash
        constexpr std::uint32_t kSmashFirstMs = 10000;
        constexpr std::uint32_t kSmashEveryMs = 30000;
        constexpr std::uint32_t kSmashFollowMs = 1200;      // the circle goes with the marked player this long ...
        constexpr std::uint32_t kSmashLockMs = 1800;        // ... then it stays where they stood
        constexpr float kSmashYd = 10.f;
        constexpr NH<float> kSmashPct{ 60.f, 70.f };        // section 7 #20 A
        constexpr float kWaveFromYd = 10.f;                 // each wave starts at the circle's edge
        constexpr float kWaveTravelYd = 40.f;
        constexpr float kWaveWidthYd = 8.f;
        constexpr float kWaveBandYd = 4.f;
        constexpr float kWaveSpeed = 12.f;
        constexpr float kWavePct = 50.f;
        constexpr float kWaveThrowYd = 10.f;
        constexpr std::uint32_t kHammerMs = 8000;
        constexpr std::uint32_t kHammerTakenPct = 20;

        // N2 Magma Trap
        constexpr std::uint32_t kTrapFirstMs = 17000;
        constexpr std::uint32_t kTrapEveryMs = 25000;
        constexpr std::uint32_t kDrySpare = 4;              // more players looked at when one floats over open lava
        constexpr std::uint32_t kTrapWarnMs = 2000;
        constexpr float kTrapYd = 3.f;
        constexpr float kTrapPct = 25.f;
        constexpr float kTrapLaunchSpeedZ = 15.f;
        constexpr float kTrapLaunchYd = 2.f;
        constexpr std::uint32_t kTrapPollMs = 200;
        constexpr std::uint32_t kTrapClearEveryMs = 12000;  // one at a time, the healers' breath between two
        constexpr std::uint32_t kTrapClearMs = 10000;       // how long one stays offered to the off tank
        constexpr float kTrapClearHealthPct = 90.f;
        constexpr std::uint32_t kTrapKeepPerMeteor = 2;     // heroic: what a throw needs

        // N3 Wrath and Hand
        constexpr std::uint32_t kWrathFirstMs = 5000;
        constexpr std::uint32_t kWrathEveryMs = 25000;
        constexpr std::uint32_t kWrathSlideMs = 2000;       // when it shares its second with a Smash
        constexpr std::uint32_t kWrathMs = 2000;
        constexpr std::uint32_t kWrathPer = 5;
        constexpr float kWrathYd = 6.f;
        constexpr float kWrathPct = 40.f;
        constexpr std::uint32_t kWrathYellPct = 50;
        constexpr std::uint32_t kHandFirstMs = 22000;
        constexpr std::uint32_t kHandEveryMs = 25000;
        constexpr std::uint32_t kHandHintMs = 5000;         // the bots' look behind them
        constexpr std::uint32_t kHandWarnMs = 1000;
        constexpr float kHandYd = 25.f;                     // section 7 #17 A
        constexpr float kHandPct = 30.f;
        constexpr float kThrowYd = 20.f;
        constexpr float kThrowSpeedZ = 9.f;
        constexpr std::uint32_t kThrowSlackMs = 200;
        constexpr float kLavaPct = 15.f;                    // once, on landing in lava

        // N4 Burning Wound
        constexpr std::uint32_t kWoundHundredths = 200;     // of the reference row, a stack a tick
        constexpr std::uint32_t kWoundTickMs = 2000;
        constexpr std::uint32_t kWoundMs = 20000;
        constexpr std::uint32_t kWoundCeiling = 50;
        constexpr std::uint32_t kWoundSwap = 4;

        // N5 Splitting Blow
        constexpr std::uint32_t kSplitFirstMs = 90000;
        constexpr std::uint32_t kSplitEveryMs = 125000;
        constexpr std::uint32_t kSplits = 2;
        constexpr std::uint32_t kSplitRaiseMs = 4000;
        constexpr float kSplitYd = 10.f;
        constexpr float kSplitPct = 80.f;
        constexpr std::uint32_t kSubmergedMs = 35000;
        constexpr std::uint32_t kSonsPer = 5;               // two for every five players
        constexpr std::uint32_t kSonsEach = 2;
        constexpr NH<std::uint32_t> kSonHealth{ 75000, 95000 };
        constexpr float kSonRiseMinYd = 45.f;               // from the hammer
        constexpr float kSonRunSpeed = 4.f;
        constexpr float kSonWalkSpeed = 1.5f;
        constexpr float kSonWalkBelowPct = 50.f;
        constexpr float kSonReachYd = 3.f;
        constexpr std::uint32_t kSonAimMs = 1000;
        constexpr std::int8_t kSonPrio = 40;                // bots: the nearest Son's, one less each after it
        constexpr std::int8_t kSonGroupPrio = 50;           // bots: their own group's Son
        constexpr NH<float> kSupernovaPct{ 35.f, 50.f };

        // N6 Engulfing Flames
        constexpr std::uint32_t kFlamesFirstMs = 24000;     // stage 2 on; every half minute's 0:24
        constexpr std::uint32_t kFlamesEveryMs = 30000;
        constexpr std::uint32_t kFlamesWarnMs = 3000;
        constexpr std::uint32_t kFlamesWarnFarMs = 7000;    // near and middle together: the melee cross both (R2)
        constexpr float kFlamesPct = 60.f;
        constexpr std::uint32_t kWallAfterMs = 120000;      // into stage 3
        constexpr std::uint32_t kWallEveryMs = 6000;

        // Magma Blast
        constexpr std::uint32_t kBlastEveryMs = 4000;
        constexpr float kBlastPct = 60.f;
        constexpr std::uint32_t kBlastAfterNearMs = 3000;

        // H7 Molten Seeds
        constexpr std::uint32_t kSeedsEveryMs = 45000;
        constexpr std::uint32_t kSeedsStackMs = 3000;       // the emote and the pile before they fall
        constexpr float kSeedsStackYd = 5.f;
        constexpr float kSeedsCrowdYd = 15.f;
        constexpr std::uint32_t kSeedsMs = 8000;
        constexpr float kSeedYd = 12.f;
        constexpr float kSeedPct = 60.f;
        constexpr float kSeedApartYd = 2.f;                 // nearer seeds share a ring and a look
        constexpr std::uint32_t kElementalPer = 5;
        constexpr std::uint32_t kElementalHealth = 40000;   // section 7 #25 A

        // H8 Living Meteors, H9 Thrown
        constexpr std::uint32_t kMeteorPer = 10;
        constexpr std::uint32_t kMeteorFallMs = 3000;
        constexpr float kMeteorSpeed = 3.8f;                // a player runs 7
        constexpr float kMeteorReachYd = 3.f;
        constexpr float kMeteorYd = 8.f;
        constexpr float kMeteorPct = 80.f;
        constexpr float kMeteorFleeYd = 12.f;
        constexpr std::uint32_t kMeteorRestMs = 2000;       // after a touch, before it rolls on
        constexpr float kMeteorFromYd = 12.f;               // it goes after a player this far off, if there is one
        constexpr float kLineUpAsideYd = 4.5f;              // the carrier stands beside the meteor, off its line
        constexpr float kAimSpotYd = 1.5f;
        constexpr std::uint32_t kAimAgainMs = 250;          // its place is named again this often (ruling R3) ...
        constexpr std::uint32_t kAimLastMs = 700;           // ... until this long before the circles land
        // The chased bot leads its meteor in front of a trap for the next Wrath (section 7 #29 A).
        constexpr float kLeadInsideYd[] = { 13.f, 10.f, 16.f };     // the meteor's place, on his side of the trap
        constexpr float kLeadGapYd = 8.f;                   // the bot waits this far past that place and runs from it
        constexpr float kLeadStartYd = 12.f;                // a meteor nearer than this is only run from
        constexpr std::uint32_t kLeadLongestMs = 12000;     // before the Wrath lands
        constexpr std::uint32_t kLeadEarlyMs = 500;         // the meteor may be there this long before
        constexpr float kLeadRaidYd = kMeteorYd + 1.f;      // nobody else this near to where the bot waits
        constexpr float kLeadTrapClearYd = kTrapYd + 1.f;   // its way passes every trap this wide
        constexpr float kLeadMovedYd = 2.f;                 // the place is named again when it moved this far
        constexpr float kLeadSpotYd = 2.f;
        constexpr float kLeadWalkShare = 0.75f;             // of the time left, the most the bot may walk
        constexpr float kBotSpeed = 7.f;

        // Bots: the melee's places at the ledge's mouth (ruling R2; RagnarosFloor.h MeleePlace). Renewed with half
        // the time left, so that none ever falls due.
        constexpr std::uint32_t kMeleeSpotMs = 5000;
        constexpr std::uint32_t kMeleeSpotRenewMs = 2500;
        constexpr std::uint32_t kMeleeLookMs = 250;
        constexpr float kMeleeSpotYd = 3.f;
        constexpr float kMeleeTrapClearYd = kTrapYd + 1.5f;
        // The ranged bots' and the healers' (RagnarosFloor.h StripPlace): narrower, for they stand out of each other's
        // Wrath circle, as far apart as the free places allow.
        constexpr float kStripSpotYd = 1.5f;
        constexpr float kStripApartYd[] = { 8.f, 6.5f, 5.f, 3.5f };

        // A Wrath that waited is dropped when its circles would land within this of the next one's call.
        constexpr std::uint32_t kWrathDropMs = 10000;
        // Bots: a throw is aimed at a meteor only from a place this near to its carrier and this far from anybody else.
        constexpr float kAimWalkYd = 8.f;
        constexpr float kAimAloneYd = 7.f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beats
    // ----------------------------------------------------------------------------------------------------------------

    enum class Beat : std::uint8_t
    {
        Split,
        Smash,
        Flames,
        Trap,
        HandHint,
        HandWarn,
        Hand,
        Wrath,
        SeedsStack,
        Seeds,
        Count
    };
    constexpr std::size_t kBeats = static_cast<std::size_t>(Beat::Count);

    constexpr char const* BeatName(Beat beat)
    {
        switch (beat)
        {
            case Beat::Split: return "split";
            case Beat::Smash: return "smash";
            case Beat::Flames: return "flames";
            case Beat::Trap: return "trap";
            case Beat::HandHint: return "hand-hint";
            case Beat::HandWarn: return "hand-warn";
            case Beat::Hand: return "hand";
            case Beat::Wrath: return "wrath";
            case Beat::SeedsStack: return "seeds-stack";
            case Beat::Seeds: return "seeds";
            case Beat::Count: break;
        }
        return "?";
    }

    constexpr std::uint32_t kNever = std::numeric_limits<std::uint32_t>::max();

    // The n-th (0 on) `beat` on the fight's clock. A Smash keeps the second it would share with a Wrath (2:10, 4:40,
    // 7:10): the Wrath slides.
    constexpr std::uint32_t BeatAt(Beat beat, std::uint32_t n)
    {
        switch (beat)
        {
            case Beat::Split:
                return n < Tune::kSplits ? Tune::kSplitFirstMs + n * Tune::kSplitEveryMs : kNever;
            case Beat::Smash:
                return Tune::kSmashFirstMs + n * Tune::kSmashEveryMs;
            case Beat::Flames:
                return Tune::kFlamesFirstMs + n * Tune::kFlamesEveryMs;
            case Beat::Trap:
                return Tune::kTrapFirstMs + n * Tune::kTrapEveryMs;
            case Beat::HandHint:
                return Tune::kHandFirstMs - Tune::kHandHintMs + n * Tune::kHandEveryMs;
            case Beat::HandWarn:
                return Tune::kHandFirstMs - Tune::kHandWarnMs + n * Tune::kHandEveryMs;
            case Beat::Hand:
                return Tune::kHandFirstMs + n * Tune::kHandEveryMs;
            case Beat::Wrath:
            {
                std::uint32_t const at = Tune::kWrathFirstMs + n * Tune::kWrathEveryMs;
                bool const shared = at % Tune::kSmashEveryMs == Tune::kSmashFirstMs % Tune::kSmashEveryMs;
                return shared ? at + Tune::kWrathSlideMs : at;
            }
            case Beat::SeedsStack:
                return (n + 1) * Tune::kSeedsEveryMs - Tune::kSeedsStackMs;
            case Beat::Seeds:
                return (n + 1) * Tune::kSeedsEveryMs;
            case Beat::Count:
                break;
        }
        return kNever;
    }

    // Every beat once, in the order above within one update. The clock never waits: a beat he cannot use (he is under
    // the lava) is dropped by the caller.
    class BeatClock
    {
    public:
        std::vector<Beat> Due(std::uint32_t nowMs)
        {
            std::vector<Beat> due;
            for (std::size_t i = 0; i < kBeats; ++i)
            {
                Beat const beat = static_cast<Beat>(i);
                bool fired = false;
                while (BeatAt(beat, _n[i]) <= nowMs)
                {
                    ++_n[i];
                    fired = true;
                }
                if (fired)
                    due.push_back(beat);
            }
            return due;
        }

        std::uint32_t NextAt(Beat beat) const
        {
            return BeatAt(beat, _n[static_cast<std::size_t>(beat)]);
        }

    private:
        std::array<std::uint32_t, kBeats> _n{};
    };

    // The n-th intermission's yell.
    constexpr Text SplitYell(std::uint32_t n)
    {
        return n == 0 ? SAY_SPLIT_FIRST : SAY_SPLIT_SECOND;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // N1: the waves
    // ----------------------------------------------------------------------------------------------------------------

    // Straight away from him, and one to each side.
    inline std::array<float, 3> WaveFacings(Vec2 boss, Vec2 impact)
    {
        float const out = DungeonKit::BearingTo(boss, impact);
        return { out, out + DungeonKit::kPi / 2.f, out - DungeonKit::kPi / 2.f };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // N6: the bands
    // ----------------------------------------------------------------------------------------------------------------

    struct Band
    {
        float inner;
        float outer;
    };
    // Section 7 #18 A.
    inline constexpr std::array<Band, 3> kBands{ { { 0.f, 30.f }, { 30.f, 48.f }, { 48.f, 60.f } } };
    constexpr std::uint32_t kBandNear = 1;
    constexpr std::uint32_t kBandMiddle = 2;
    constexpr std::uint32_t kBandFar = 4;
    constexpr std::uint32_t kBandAll = kBandNear | kBandMiddle | kBandFar;

    constexpr std::uint32_t SpellOfBand(std::size_t band)
    {
        return SPELL_FLAMES_NEAR + static_cast<std::uint32_t>(band);
    }

    // One band in stage 2, two in stage 3 and on heroic. Stage 1: none.
    constexpr std::uint32_t BandsAtOnce(std::uint32_t stage, bool heroic)
    {
        return stage < 2 ? 0u : (stage >= 3 || heroic ? 2u : 1u);
    }

    constexpr std::uint32_t BandsIn(std::uint32_t mask)
    {
        return (mask & kBandNear ? 1u : 0u) + (mask & kBandMiddle ? 1u : 0u) + (mask & kBandFar ? 1u : 0u);
    }

    // The bands that burn: one of the three choices, never `last` again. `roll` is any random number. `longFits`: near
    // and middle together, the pair with the long warning, may be one of them (LongFireFits).
    constexpr std::uint32_t PickBands(std::uint32_t atOnce, std::uint32_t last, std::uint32_t roll,
        bool longFits = true)
    {
        if (atOnce == 0)
            return 0;
        if (atOnce >= 3)
            return kBandAll;

        std::uint32_t options[3] = {};
        std::uint32_t n = 0;
        for (std::uint32_t const one : { kBandNear, kBandMiddle, kBandFar })
        {
            std::uint32_t const mask = atOnce == 1 ? one : kBandAll & ~one;
            if (mask != last && (longFits || mask != (kBandNear | kBandMiddle)))
                options[n++] = mask;
        }
        return options[roll % n];
    }

    // What the bots read and what hits: bands that touch are one shape, so nobody is hit twice and the solver, which
    // looks for a way out of each shape by itself, looks past all of them (ragnaros_bots_bm_test.cpp).
    inline std::vector<Band> FlameShapes(std::uint32_t mask)
    {
        std::vector<Band> out;
        for (std::size_t i = 0; i < kBands.size(); ++i)
        {
            if (!(mask & (1u << i)))
                continue;
            if (!out.empty() && out.back().outer == kBands[i].inner)
                out.back().outer = kBands[i].outer;
            else
                out.push_back(kBands[i]);
        }
        return out;
    }

    // Only the far band left: the melee stand two bands away from it.
    constexpr std::uint32_t FlamesWarnMs(std::uint32_t mask)
    {
        return mask == (kBandNear | kBandMiddle) ? Tune::kFlamesWarnFarMs : Tune::kFlamesWarnMs;
    }

    // Do the Flames of this beat come? Not as a stage has just begun, and from the wall on (`wallAt`: its next fire,
    // kNever before stage 3) it alone burns: none that would still be marked then.
    constexpr bool FlamesCome(std::uint32_t nowMs, std::uint32_t stageAt, std::uint32_t wallAt)
    {
        return nowMs >= stageAt + Tune::kFlamesWarnMs
            && (wallAt == kNever || nowMs + Tune::kFlamesWarnFarMs <= wallAt);
    }
    static_assert(Tune::kWallEveryMs < Tune::kFlamesWarnFarMs);

    // The long warning would lie over the call to the pile and the fall of the seeds: that raid gets another pair.
    // `seeds`: they grow in this stage.
    constexpr bool LongFireFits(std::uint32_t flamesAt, bool seeds)
    {
        for (std::uint32_t n = 0; seeds && BeatAt(Beat::SeedsStack, n) < flamesAt + Tune::kFlamesWarnFarMs; ++n)
            if (BeatAt(Beat::SeedsStack, n) + Tune::kSeedsStackMs > flamesAt)
                return false;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // N3: a Wrath waits for two burning bands (ruling R1)
    // ----------------------------------------------------------------------------------------------------------------

    // The circles, the flight and the feet back on the floor.
    constexpr std::uint32_t kWrathTakesMs = Tune::kWrathMs + 900 + Tune::kThrowSlackMs;

    // A Wrath due at `dueMs` while the bands of `mask` burn at `burnsAt` (kNever: none does). One band: as ever.
    constexpr std::uint32_t WrathAfterFire(std::uint32_t dueMs, std::uint32_t burnsAt, std::uint32_t mask)
    {
        return burnsAt != kNever && burnsAt > dueMs && BandsIn(mask) >= 2 ? burnsAt : dueMs;
    }

    // The same on the fight's clock: a Wrath that waited comes at the first moment from the fire on at which it is over
    // before anything else is, and after what has begun: a Smash (mark to impact), the Hand (its warning to its throws'
    // end), a Trap, the seeds (`seeds`: they grow in this stage), the next Flames, a Splitting Blow and the next Wrath.
    // A Smash's waves are left out, as on the clock itself (2:10).
    inline std::uint32_t WrathSlot(std::uint32_t dueMs, std::uint32_t burnsAt, std::uint32_t mask, bool seeds)
    {
        std::uint32_t const fire = WrathAfterFire(dueMs, burnsAt, mask);
        if (fire == dueMs)
            return dueMs;

        struct Taken
        {
            Beat beat;
            std::uint32_t before;           // of the beat
            std::uint32_t after;
        };
        constexpr Taken kTaken[] = { { Beat::Smash, 0, Tune::kSmashFollowMs + Tune::kSmashLockMs },
            { Beat::Hand, Tune::kHandWarnMs, 900 + Tune::kThrowSlackMs }, { Beat::Trap, 0, Tune::kTrapWarnMs },
            { Beat::Flames, 0, Tune::kFlamesWarnFarMs }, { Beat::Split, 0, Tune::kSplitRaiseMs },
            { Beat::Wrath, 0, kWrathTakesMs }, { Beat::Seeds, Tune::kSeedsStackMs, Tune::kSeedsMs } };
        std::uint32_t at = fire;
        for (bool moved = true; moved; )
        {
            moved = false;
            for (Taken const& t : kTaken)
            {
                if (t.beat == Beat::Seeds && !seeds)
                    continue;
                for (std::uint32_t n = 0; BeatAt(t.beat, n) != kNever
                    && BeatAt(t.beat, n) - t.before < at + kWrathTakesMs; ++n)
                {
                    std::uint32_t const beat = BeatAt(t.beat, n);
                    // The fire it waits for and the Wrath itself.
                    if ((t.beat == Beat::Flames || t.beat == Beat::Wrath) && beat <= dueMs)
                        continue;
                    if (beat + t.after > at)
                    {
                        at = beat + t.after;
                        moved = true;
                    }
                }
            }
        }
        return at;
    }

    // Is a Wrath due at `dueMs` that waited until `slotMs` left out, with the next one due at `nextMs`? The clock has
    // none for the time between; the next one comes as ever.
    constexpr bool WrathDropped(std::uint32_t dueMs, std::uint32_t slotMs, std::uint32_t nextMs)
    {
        return slotMs > dueMs && nextMs != kNever && slotMs + Tune::kWrathMs + Tune::kWrathDropMs > nextMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // H8, H9: traps on a flight
    // ----------------------------------------------------------------------------------------------------------------

    struct TrapSpot
    {
        std::uint32_t id = 0;
        Vec2 at;
    };

    // The first trap a body thrown `yards` straight away from `source` passes within `reach` of.
    inline std::optional<TrapSpot> FirstTrapOnFlight(Vec2 from, Vec2 source, float yards,
        std::vector<TrapSpot> const& traps, float reach)
    {
        Vec2 const to = DungeonKit::Advance(from, DungeonKit::BearingTo(source, from), yards);
        std::optional<TrapSpot> best;
        float bestAlong = 0.f;
        for (TrapSpot const& t : traps)
        {
            float along = 0.f;
            if (DungeonKit::SegmentDistance(from, to, t.at, &along) > reach)
                continue;
            if (!best || along < bestAlong)
            {
                best = t;
                bestAlong = along;
            }
        }
        return best;
    }

    // Where the marked player stands to throw a meteor at `meteor` onto a trap: beside it, on the side nearer to
    // `carrier`, so their own flight passes the trap. Nothing when no trap lies on its flight.
    inline std::optional<Vec2> LineUpSpot(Vec2 boss, Vec2 meteor, Vec2 carrier, std::vector<TrapSpot> const& traps)
    {
        if (!FirstTrapOnFlight(meteor, boss, Tune::kThrowYd, traps, Tune::kTrapYd))
            return std::nullopt;

        float const out = DungeonKit::BearingTo(boss, meteor);
        std::optional<Vec2> best;
        for (float const side : { 0.5f, -0.5f })
        {
            Vec2 const spot = DungeonKit::Advance(meteor, out + side * DungeonKit::kPi, Tune::kLineUpAsideYd);
            if (!best || DungeonKit::Distance(carrier, spot) < DungeonKit::Distance(carrier, *best))
                best = spot;
        }
        return best;
    }

    // Ruling R3. A meteor this near to its prey is about to reach it or to turn: no throw is aimed at it.
    inline bool MayAim(Vec2 meteor, std::optional<Vec2> prey)
    {
        return !prey || DungeonKit::Distance(meteor, *prey) >= Tune::kMeteorFromYd;
    }

    // Where the marked player at `carrier` lines up for the meteor's place in `inMs`: it rolls straight at its prey.
    inline std::optional<Vec2> AimSpot(Vec2 boss, Vec2 meteor, std::optional<Vec2> prey, Vec2 carrier,
        std::uint32_t inMs, std::vector<TrapSpot> const& traps)
    {
        if (prey)
            meteor = DungeonKit::Advance(meteor, DungeonKit::BearingTo(meteor, *prey),
                std::min(DungeonKit::Distance(meteor, *prey), Tune::kMeteorSpeed * float(inMs) / 1000.f));
        return LineUpSpot(boss, meteor, carrier, traps);
    }

    // Is the place fit for the bot at `carrier`: dry (`dry`), off every one of `traps`, near him and away from
    // `others`, everybody else alive? Never for one whom a meteor hunts (`hunted`): he has to run. Else his is a plain
    // Wrath.
    inline bool AimUsable(Vec2 spot, Vec2 carrier, bool hunted, bool dry, std::vector<Vec2> const& others,
        std::vector<TrapSpot> const& traps)
    {
        return dry && !hunted && DungeonKit::Distance(spot, carrier) <= Tune::kAimWalkYd
            && std::none_of(others.begin(), others.end(), [spot](Vec2 o)
                { return DungeonKit::Distance(o, spot) < Tune::kAimAloneYd; })
            && std::none_of(traps.begin(), traps.end(), [spot](TrapSpot const& t)
                { return DungeonKit::Distance(t.at, spot) < Tune::kMeleeTrapClearYd; });
    }

    // Is the place named again, `sinceMs` after the last time?
    constexpr bool AimAgain(std::uint32_t nowMs, std::uint32_t landsAt, std::uint32_t sinceMs)
    {
        return sinceMs >= Tune::kAimAgainMs && nowMs + Tune::kAimLastMs <= landsAt;
    }

    struct MeteorPrey
    {
        float yards = 0.f;          // from the meteor
        bool free = true;           // not the one it just reached and not another meteor's
    };

    // Whom a rested meteor goes after: someone free who has room to run, else anyone free, else anyone. `roll` is any
    // random number.
    inline std::optional<std::size_t> MeteorPreyOf(std::vector<MeteorPrey> const& all, std::uint32_t roll)
    {
        for (int step = 0; step < 3; ++step)
        {
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < all.size(); ++i)
                if ((step == 2 || all[i].free) && (step > 0 || all[i].yards >= Tune::kMeteorFromYd))
                    pool.push_back(i);
            if (!pool.empty())
                return pool[roll % pool.size()];
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // H8, H9: the chased bot leads its meteor (section 7 #29 A). The meteor walks straight at whoever it hunts, so the
    // bot waits on the far side of the place where the meteor should be when the next Wrath lands: on his side of a
    // trap, so that the throw straight away from him carries it over the trap. As the meteor gets there the bot runs
    // again, as it always does.
    // ----------------------------------------------------------------------------------------------------------------

    struct LeadView
    {
        Vec2 boss;
        Vec2 meteor;
        Vec2 prey;
        std::uint32_t landsInMs = kNever;   // the next Wrath's throws
        std::vector<TrapSpot> traps;        // kept clear of, every one
        std::vector<Vec2> others;           // the living players but the prey
        std::uint32_t barred = 0;           // the trap that is no goal (0: none)
    };

    struct LeadPlan
    {
        std::uint32_t trap = 0;
        float inside = 0.f;                 // the meteor's place, seen from the trap
        Vec2 rest;                          // ... and on the floor
        Vec2 wait;                          // where the bot draws it from
    };

    // The lead over one trap, or nothing: the trap is too near to him, too early or too late for this Wrath, through a
    // trap or past the meteor, or among the raid.
    inline std::optional<LeadPlan> LeadOver(LeadView const& v, TrapSpot const& trap, float inside)
    {
        float const out = DungeonKit::Distance(v.boss, trap.at);
        if (out <= inside)
            return std::nullopt;

        LeadPlan plan;
        plan.trap = trap.id;
        plan.inside = inside;
        plan.rest = DungeonKit::Advance(v.boss, DungeonKit::BearingTo(v.boss, trap.at), out - inside);
        float const way = DungeonKit::Distance(v.meteor, plan.rest);
        float const bearing = way > 0.5f ? DungeonKit::BearingTo(v.meteor, plan.rest)
            : DungeonKit::BearingTo(v.meteor, v.prey);
        plan.wait = DungeonKit::Advance(plan.rest, bearing, Tune::kLeadGapYd);

        float const rolls = Tune::kMeteorSpeed * float(v.landsInMs) / 1000.f;
        if (way + Tune::kMeteorSpeed * float(Tune::kLeadEarlyMs) / 1000.f < rolls)
            return std::nullopt;
        // Where it will be as they land: the throw must carry it over this trap.
        Vec2 const then = DungeonKit::Advance(v.meteor, bearing, std::min(way, rolls));
        if (!FirstTrapOnFlight(then, v.boss, Tune::kThrowYd, { trap }, Tune::kTrapYd))
            return std::nullopt;
        // The bot is there well before, or the meteor follows it off the line.
        if (DungeonKit::Distance(v.prey, plan.wait) / Tune::kBotSpeed * 1000.f
            > float(v.landsInMs) * Tune::kLeadWalkShare)
            return std::nullopt;
        if (DungeonKit::SegmentDistance(v.prey, plan.wait, v.meteor) < Tune::kLeadGapYd)
            return std::nullopt;
        for (TrapSpot const& t : v.traps)
            if (DungeonKit::SegmentDistance(v.prey, plan.wait, t.at) < Tune::kLeadTrapClearYd)
                return std::nullopt;
        for (Vec2 const& p : v.others)
            if (DungeonKit::Distance(p, plan.wait) < Tune::kLeadRaidYd)
                return std::nullopt;
        return plan;
    }

    // One meteor's lead. `clear(from, to)`: dry floor all the way. The bot is sent on Go, runs again on Stop.
    class MeteorLead
    {
    public:
        enum class Step : std::uint8_t
        {
            None,           // it runs, as ever
            Keep,           // on its way or waiting
            Go,             // to Plan().wait
            Stop
        };

        bool Active() const { return _plan.has_value(); }
        LeadPlan const& Plan() const { return *_plan; }
        void Reset() { _plan.reset(); }

        // `view` empty: nobody may be led now (a person is hunted, or the floor is about to burn).
        template <typename Clear>
        Step Update(std::optional<LeadView> const& view, Clear const& clear)
        {
            std::optional<LeadPlan> const next = view ? Next(*view, clear) : std::nullopt;
            if (!next)
                return std::exchange(_plan, std::nullopt) ? Step::Stop : Step::None;

            bool const go = !_plan || !Same(*_plan, *next)
                || DungeonKit::Distance(_plan->wait, next->wait) > Tune::kLeadMovedYd;
            if (go)
                _plan = next;
            return go ? Step::Go : Step::Keep;
        }

    private:
        static bool Same(LeadPlan const& a, LeadPlan const& b) { return a.trap == b.trap && a.inside == b.inside; }

        template <typename Clear>
        std::optional<LeadPlan> Next(LeadView const& v, Clear const& clear) const
        {
            float const gap = DungeonKit::Distance(v.meteor, v.prey);
            if (v.landsInMs > Tune::kLeadLongestMs || gap <= (_plan ? Tune::kLeadGapYd : Tune::kLeadStartYd))
                return std::nullopt;

            // The place it is led to stays the one; else the one whose waiting place is the nearest to the bot.
            std::vector<LeadPlan> plans;
            for (TrapSpot const& t : v.traps)
                for (float const inside : Tune::kLeadInsideYd)
                    if (std::optional<LeadPlan> const plan = t.id == v.barred ? std::nullopt : LeadOver(v, t, inside))
                        plans.push_back(*plan);
            std::sort(plans.begin(), plans.end(), [this, &v](LeadPlan const& a, LeadPlan const& b)
            {
                bool const hadA = _plan && Same(*_plan, a);
                bool const hadB = _plan && Same(*_plan, b);
                if (hadA != hadB)
                    return hadA;
                return DungeonKit::Distance(v.prey, a.wait) < DungeonKit::Distance(v.prey, b.wait);
            });
            for (LeadPlan const& plan : plans)
                if (clear(v.prey, plan.wait))
                    return plan;
            return std::nullopt;
        }

        std::optional<LeadPlan> _plan;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // N2: clearing
    // ----------------------------------------------------------------------------------------------------------------

    struct ClearView
    {
        bool offTankReady = false;          // there is one, near full health, on the ground
        bool raidBusy = false;              // a Smash, a band, a Splitting Blow or a Wrath now or in a moment
        std::uint32_t sinceLastMs = kNever; // since a trap last went off
        std::uint32_t meteors = 0;
    };

    // The trap to set off next: the nearest to the off tank, one at a time; heroic keeps what the meteors need.
    inline std::optional<TrapSpot> TrapToClear(ClearView const& view, Vec2 offTank, std::vector<TrapSpot> const& traps)
    {
        if (!view.offTankReady || view.raidBusy || view.sinceLastMs < Tune::kTrapClearEveryMs
            || traps.size() <= std::size_t(view.meteors) * Tune::kTrapKeepPerMeteor)
            return std::nullopt;

        return *std::min_element(traps.begin(), traps.end(), [offTank](TrapSpot const& a, TrapSpot const& b)
        {
            return DungeonKit::Distance(offTank, a.at) < DungeonKit::Distance(offTank, b.at);
        });
    }

    // ----------------------------------------------------------------------------------------------------------------
    // N5: the hammer and the Sons
    // ----------------------------------------------------------------------------------------------------------------

    // Section 7 #16 A; heights from the navmesh.
    inline constexpr std::array<Point3, 3> kSplitSpots{ { { 834.f, -855.f, -229.3f, 0.f },
        { 791.f, -823.f, -226.9f, 0.f }, { 848.f, -778.f, -226.5f, 0.f } } };

    // Any of the three but the last one used (-1: none yet).
    constexpr std::size_t PickSplitSpot(int last, std::uint32_t roll)
    {
        std::size_t const n = kSplitSpots.size();
        if (last < 0 || std::size_t(last) >= n)
            return roll % n;
        return (std::size_t(last) + 1 + roll % (n - 1)) % n;
    }

    // Dry floor 51 to 59 yd from him, at least 4 yd clear of lava (navmesh).
    inline constexpr std::array<Point3, 16> kSonRise{ {
        { 888.f, -826.f, -228.2f, 0.f }, { 886.f, -812.f, -227.8f, 0.f }, { 880.f, -798.f, -227.3f, 0.f },
        { 872.f, -786.f, -226.9f, 0.f }, { 861.f, -778.f, -225.7f, 0.f }, { 846.f, -774.f, -225.8f, 0.f },
        { 830.f, -774.f, -225.3f, 0.f }, { 815.f, -778.f, -227.0f, 0.f }, { 800.f, -796.f, -225.3f, 0.f },
        { 784.f, -812.f, -224.9f, 0.f }, { 780.f, -825.f, -225.4f, 0.f }, { 798.f, -866.f, -224.2f, 0.f },
        { 798.f, -876.f, -224.1f, 0.f }, { 808.f, -879.f, -225.4f, 0.f }, { 820.f, -884.f, -227.2f, 0.f },
        { 836.f, -888.f, -224.7f, 0.f } } };

    // Where `count` Sons rise for a hammer at `hammer`: spread over the points far enough from it, a second round 3 yd
    // beside the first.
    inline std::vector<Point3> SonSpots(Vec2 hammer, std::uint32_t count)
    {
        std::vector<Point3> far;
        for (Point3 const& p : kSonRise)
            if (DungeonKit::Distance({ p.x, p.y }, hammer) >= Tune::kSonRiseMinYd)
                far.push_back(p);
        std::vector<Point3> out;
        if (far.empty())
            return out;

        for (std::uint32_t i = 0; i < count; ++i)
        {
            std::uint32_t const round = i / std::uint32_t(far.size());
            std::uint32_t const inRound = std::min<std::uint32_t>(count - round * std::uint32_t(far.size()),
                std::uint32_t(far.size()));
            Point3 p = far[(i % far.size()) * far.size() / inRound];
            if (round)
            {
                Vec2 const beside = DungeonKit::Advance({ p.x, p.y }, DungeonKit::BearingTo({ p.x, p.y }, hammer)
                    + (round % 2 ? 0.5f : -0.5f) * DungeonKit::kPi, 3.f);
                p.x = beside.x;
                p.y = beside.y;
            }
            out.push_back(p);
        }
        return out;
    }

    constexpr std::uint32_t SonCount(std::uint32_t fives)
    {
        return fives * Tune::kSonsEach;
    }

    // yd/s. `slowPct` 0 to 100: slows are the raid's reward.
    constexpr float SonSpeed(float healthPct, float slowPct)
    {
        float const base = healthPct > Tune::kSonWalkBelowPct ? Tune::kSonRunSpeed : Tune::kSonWalkSpeed;
        return base * (1.f - std::clamp(slowPct, 0.f, 100.f) / 100.f);
    }

    // The engine sets a Son's speed from its template again whenever any slow lands or fades: it is put right at once,
    // not only when the strongest slow changed.
    inline bool SonSpeedOff(float has, float wants)
    {
        return std::fabs(has - wants) > 0.05f;
    }

    struct SonView
    {
        std::uint64_t guid = 0;
        float healthPct = 100.f;
        float yards = 0.f;                  // to the hammer
    };

    // The melee take the nearest to the hammer; the ranged the nearest that still runs, so it walks before the melee
    // get to it, else the nearest.
    inline std::vector<std::uint64_t> SonOrder(std::vector<SonView> sons, bool ranged)
    {
        std::sort(sons.begin(), sons.end(), [ranged](SonView const& a, SonView const& b)
        {
            bool const runsA = a.healthPct > Tune::kSonWalkBelowPct;
            bool const runsB = b.healthPct > Tune::kSonWalkBelowPct;
            if (ranged && runsA != runsB)
                return runsA;
            return a.yards != b.yards ? a.yards < b.yards : a.guid < b.guid;
        });
        std::vector<std::uint64_t> out;
        for (SonView const& s : sons)
            out.push_back(s.guid);
        return out;
    }

    // What a bot may spend on a Son: its feet are all it has (BossMechanics::ControlKind's Slow and Stun bits).
    constexpr std::uint8_t kSonControls = (1u << 0) | (1u << 2);

    // The Sons nearest to the hammer, as many as one bot looks at (BossMechanics::Control::kMaxUnits): an entry for
    // each of 16 would go round that cap, and every bot would weigh every other for each.
    constexpr std::size_t kSonsControlled = 6;
    inline std::vector<std::uint64_t> SonsToControl(std::vector<SonView> sons)
    {
        std::vector<std::uint64_t> out = SonOrder(std::move(sons), false);
        out.resize(std::min(out.size(), kSonsControlled));
        return out;
    }

    struct GroupSon
    {
        std::uint8_t group = 0;             // the raid's subgroup
        std::uint64_t son = 0;
    };

    // One group per Son (section 7 #30 A). `groups`: the raid groups with a living ranged bot, in any order, repeats
    // allowed; `before`: the last answer. A group keeps its Son while that one lives and runs; a free group takes the
    // running Son the fewest groups have, the nearest to the hammer first. So fewer groups than Sons take the nearest
    // ones and the next as each begins to walk, more groups than Sons double up, and a dead group's Son is free again.
    // Empty when no Son runs: SonOrder alone decides then.
    inline std::vector<GroupSon> SonsByGroup(std::vector<SonView> const& sons, std::vector<std::uint8_t> groups,
        std::vector<GroupSon> const& before)
    {
        std::vector<std::uint64_t> running;
        for (std::uint64_t const guid : SonOrder(sons, true))
            if (std::any_of(sons.begin(), sons.end(), [guid](SonView const& s)
                { return s.guid == guid && s.healthPct > Tune::kSonWalkBelowPct; }))
                running.push_back(guid);
        std::vector<GroupSon> out;
        if (running.empty())
            return out;

        std::sort(groups.begin(), groups.end());
        groups.erase(std::unique(groups.begin(), groups.end()), groups.end());
        std::vector<std::uint8_t> free;
        for (std::uint8_t const group : groups)
        {
            auto const had = std::find_if(before.begin(), before.end(), [group](GroupSon const& g)
                { return g.group == group; });
            if (had != before.end() && std::find(running.begin(), running.end(), had->son) != running.end())
                out.push_back(*had);
            else
                free.push_back(group);
        }
        auto const taken = [&out](std::uint64_t son)
        {
            return std::count_if(out.begin(), out.end(), [son](GroupSon const& g) { return g.son == son; });
        };
        for (std::uint8_t const group : free)
            out.push_back({ group, *std::min_element(running.begin(), running.end(),
                [&taken](std::uint64_t a, std::uint64_t b) { return taken(a) < taken(b); }) });
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // H7
    // ----------------------------------------------------------------------------------------------------------------

    inline std::uint32_t SeedsOn(Vec2 player, std::vector<Vec2> const& seeds)
    {
        return std::uint32_t(std::count_if(seeds.begin(), seeds.end(), [player](Vec2 const& s)
        {
            return DungeonKit::Distance(player, s) <= Tune::kSeedYd;
        }));
    }

    // One ring and one look for seeds this close together.
    inline std::vector<Vec2> SeedRings(std::vector<Vec2> const& seeds)
    {
        std::vector<Vec2> out;
        for (Vec2 const& s : seeds)
            if (std::none_of(out.begin(), out.end(), [&s](Vec2 const& o)
                { return DungeonKit::Distance(s, o) < Tune::kSeedApartYd; }))
                out.push_back(s);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The registry's load (cap 256 a map)
    // ----------------------------------------------------------------------------------------------------------------

    // The most mechanics of his own at once, worst case in stage 3: the trap set and the offered trap, the Smash and
    // its waves, Wrath's circles, the Hand's two, the bands, the seed set, a Flee and a fall circle a meteor, one hit
    // of each kind. The brands add 19.
    constexpr std::uint32_t PeakMechanics(std::uint32_t fives, std::uint32_t tens, bool heroic)
    {
        std::uint32_t const base = 2 + 4 + fives + 2 + 3 + 8;
        return heroic ? base + 3 + 2 * 2 * tens : base;
    }
}

#endif
