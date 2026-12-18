/*
 * mod-dungeon-bosses, Maraudon D5: Celebras the Cursed (12225), pure half (no engine headers;
 * tests/mara_celebras_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2), filled by D5. Build spec
 * docs/dungeons/maraudon-rework.md (Celebras the Cursed, S:870-1068, Build spec S:1025), handoff section 3.5 D5 digest,
 * 3.6, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsCelebras (222550-222619), declared in apps/dbc-tools
 *             source/npcs/maraudon/celebras_the_cursed.py (the same offsets; lib/test_mara_celebras.py checks both)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsCelebras (1280-1299): the numbers G1-TAGS-READY
 *             gives (BM MechanicDrill.h kMaraTagCe*), the same number for the same mechanic
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the cycle clock, the treant rise (bearings, count, cap), the spirit's arithmetic (normal: a fresh 6,000
 *             each time; heroic: one 46,000 pool, user ruling D5 Q7 B), the burn, Cursed Vigor, the channel pulses,
 *             the Shade's bearing
 *
 *   Creatures kCreaturesCelebras 302060-302069: the Spirit of Celebras 302060 (friendly, faction 35), the Shade of the
 *             Curse 302061 (heroic only, level 60). The treants are the stock Corrupt Force of Nature 13743 (the
 *             three stock guards 55107-55109 are the first wave).
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot) (60 yd round the island's centroid);
 * every random pick goes through the floor filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_CELEBRAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_CELEBRAS_LOGIC_H

#include "DungeonKitMath.h"
#include "MaraudonRework.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace Celebras
{
    using MaraudonRework::NH;

    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsCelebras;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsCelebras;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesCelebras;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_CELEBRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_CELEBRAS;
    inline constexpr char kKey[] = "celebras";              // the log key and `.dbtest mara celebras`

    // The units of the fight.
    enum CelebrasCreatures : std::uint32_t
    {
        NPC_SPIRIT_OF_CELEBRAS  = kCreatureSlice.first + 0,     // 302060 friendly, healable, never attackable
        NPC_SHADE_OF_THE_CURSE  = kCreatureSlice.first + 1,     // 302061 heroic only (level 60, script-sized)
    };
    // The treants are MaraudonRework::NPC_CORRUPT_FORCE (13743, the stock entry).
    static_assert(NPC_SHADE_OF_THE_CURSE <= kCreatureSlice.last, "Celebras's creatures overflow kCreaturesCelebras");

    // The three stock guards (creature guids 55107-55109): the first wave's treants (S:895-897).
    inline constexpr std::array<std::uint32_t, 3> kGuardSpawnIds{ { 55107, 55108, 55109 } };

    // SPELL_<NAME> = kSpellSlice.first + n, each inside kSpellSlice.last.
    enum CelebrasSpells : std::uint32_t
    {
        SPELL_WRATH_BAR         = kSpellSlice.first + 0,    // Wrath: 2 s kickable bar on the tank (V WRATH 94174)
        SPELL_WRATH_HIT         = kSpellSlice.first + 1,    // the bar's landed hit (resolve copy, Nature)
        SPELL_TWISTED           = kSpellSlice.first + 2,    // Twisted Tranquility: his 6 s kickable channel
        SPELL_TWISTED_HIT       = kSpellSlice.first + 3,    // a channel pulse on everyone (resolve copy, Nature)
        SPELL_TWISTED_SLOW      = kSpellSlice.first + 4,    // the pulse's 50% slow rider
        SPELL_SHADE_TWISTED     = kSpellSlice.first + 5,    // heroic: the Shade's own channel at the spirit
        SPELL_ROOTS_BAR         = kSpellSlice.first + 6,    // Entangling Roots: the 1.5 s bar (must land, not kicked)
        SPELL_ROOTS             = kSpellSlice.first + 7,    // the 6 s root (Magic): 2% (heroic 5%) per 2 s
        SPELL_CURSE_HIT         = kSpellSlice.first + 8,    // Curse of Theradras: the 5 s pulse (resolve copy, Shadow)
        SPELL_TORN_HIT          = kSpellSlice.first + 9,    // a torn spirit / the keeper lost (resolve copy, Shadow)
        SPELL_LUCID             = kSpellSlice.first + 10,   // Lucid: 5 s, 30% more damage taken (V CALM 94012)
        SPELL_BURN              = kSpellSlice.first + 11,   // Burn the Curse: the look as 8% comes off (SV 5101)
        SPELL_VIGOR             = kSpellSlice.first + 12,   // Cursed Vigor, normal: 10% more damage a stack, cap 5
        SPELL_VIGOR_H           = kSpellSlice.first + 13,   // heroic, the keeper lost: no design cap (counter 255)
        SPELL_TRANQUILITY       = kSpellSlice.first + 14,   // the spirit's 10 s channel (SV 11144)
        SPELL_TRANQUILITY_HEAL  = kSpellSlice.first + 15,   // its 3% heal a second within 8 yd
        SPELL_SPIRIT_LOOK       = kSpellSlice.first + 16,   // the spirit's green glow (SV 5101)
        SPELL_SHADE_LOOK        = kSpellSlice.first + 17,   // the Shade's Shadowform tint (SV 3619)
        SPELL_STEP_OUT          = kSpellSlice.first + 18,   // Step Out: the Shade leaves his body (SV 3619)
        SPELL_RISE              = kSpellSlice.first + 19,   // a treant rises from the lake (V RISE 94117)
    };
    inline constexpr std::uint32_t kSpellsUsed = 20;
    static_assert(SPELL_RISE <= kSpellSlice.last, "Celebras's spells overflow kSpellsCelebras");
    static_assert(SPELL_RISE == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");

    // TAG_<NAME> = kTagBlock.first + n, G1's numbers (G1-TAGS-READY, row 5). "live": the fight posts it; "drill": only
    // G1's drill does; "reserved": live-only in G1's table, no shape of its own here (rule 29).
    enum CelebrasTags : std::uint32_t
    {
        TAG_KEEPER          = kTagBlock.first + 0,      // 1280 live: the spirit's 8 yd heal circle (healer-only Stack)
        TAG_TWISTED         = kTagBlock.first + 1,      // 1281 live: a body Twisted Tranquility pulse (not kicked)
        TAG_SHADE_TWISTED   = kTagBlock.first + 2,      // 1282 live (heroic): a Shade pulse (not stopped)
        TAG_TREANT          = kTagBlock.first + 3,      // 1283 drill: a treant reaching the spirit (live: a log line)
        TAG_ROOTS           = kTagBlock.first + 4,      // 1284 reserved: Entangling Roots (a DBC aura, no registry hit)
        TAG_TORN            = kTagBlock.first + 5,      // 1285 live: the spirit torn down / the keeper lost
        TAG_WRATH           = kTagBlock.first + 6,      // 1286 live: a landed Wrath and the Curse of Theradras pulse
    };
    static_assert(TAG_WRATH <= kTagBlock.last, "Celebras's tags overflow kDrillTagsCelebras");

    // The looks (VISUALS-REPORT "Per-boss id constants", CELEBRAS; V had not run when D5 did: a shared-file request
    // asks V to name the same ids in _visuals.py). The DT file uses the spell visuals; the C++ only the displays.
    namespace Look
    {
        inline constexpr std::uint32_t kBeam = 94173;           // V: the twisted beam (ChannelKit, CHAIN 173)
        inline constexpr std::uint32_t kWrath = 94174;          // V: SV 3860 copy, anim 32
        inline constexpr std::uint32_t kRoots = 94175;          // V: SV 38 copy, anim 32
        inline constexpr std::uint32_t kCalm = 94012;           // shipped State ~6 yd (no kneel, section 10 #25 A)
        inline constexpr std::uint32_t kSpirit = 5101;          // GreenGhost_state
        inline constexpr std::uint32_t kShadow = 3619;          // Shadowform
        inline constexpr std::uint32_t kTreantDisplay = 9593;   // the Ent (13743's stock model)
        inline constexpr std::uint32_t kRise = 94117;           // shipped geyser
        inline constexpr std::uint32_t kTranquility = 11144;    // Tranquility Visual (~9 yd; VR: never SV 1283)
        inline constexpr std::uint32_t kSpiritDisplay = 13715;  // the Redeemed's model, already alpha 128
        inline constexpr std::uint32_t kShadeDisplay = 12350;   // Celebras's own model, smaller on the template
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kCelebras;
        // The units (section 3.6: built = spec). Script-set (Flex::SetHealth) on both difficulties.
        inline constexpr NH<std::uint32_t> kTreantHealth{ 2400, 7000 };
        inline constexpr std::uint32_t kShadeHealth = 9000;                 // heroic only
        inline constexpr NH<std::uint32_t> kSpiritHealth{ 6000, 46000 };    // normal per channel; heroic one pool

        // The Keeper Within: every 20 s (first at 10 s) the spirit steps out 15 yd from him for a 10 s channel
        inline constexpr std::uint32_t kSpiritFirstMs = 10000;
        inline constexpr std::uint32_t kSpiritEveryMs = 20000;
        inline constexpr std::uint32_t kSpiritChannelMs = 10000;
        inline constexpr float kSpiritDistYd = 15.f;
        inline constexpr std::uint32_t kSpiritTries = 6;                    // random bearings before the fallback
        inline constexpr float kHealCircleYd = 8.f;
        inline constexpr std::uint32_t kHealPct = 3;                        // header only: the DBC's 3% a tick
        inline constexpr std::uint32_t kHealTickMs = 1000;
        inline constexpr std::uint32_t kHealCircleWarnMs = 1500;            // the bots' Stack lead (no hit)
        // A finished channel: 8% off him (never the killing blow: the group lands it), Lucid 5 s (30% more taken)
        inline constexpr float kBurnPct = 8.f;
        inline constexpr std::uint32_t kLucidMs = 5000;
        inline constexpr std::uint32_t kLucidTakenPct = 30;                 // header only: the DBC's 30%
        inline constexpr std::uint32_t kSpiritReturnH = 6000;               // heroic: a finished channel's return
        // A torn spirit (normal) or the keeper lost (heroic): the group failure
        inline constexpr NH<float> kTornPct{ 20.f, 40.f };

        // Cursed Vigor: 10% more damage dealt a stack (his scripted hits by script, his melee by the aura)
        inline constexpr float kVigorPctPerStack = 10.f;
        inline constexpr std::uint32_t kVigorCap = 5;                       // normal (a torn spirit adds one)
        inline constexpr std::uint32_t kVigorLostEveryMs = 10000;           // heroic: one each 10 s, the keeper lost
        inline constexpr std::uint32_t kVigorCeiling = 60;                  // heroic technical ceiling (10 min), logged
        inline constexpr std::uint32_t kVigorReassertMs = 1000;             // rule 25

        // Tear It Down: 3 treants rise 18 yd beyond the spirit over a 120 degree arc, walk at 3.5 yd/s; cap 6 alive
        inline constexpr std::uint32_t kTreantsPerWave = 3;
        inline constexpr std::uint32_t kTreantCap = 6;
        inline constexpr float kTreantRiseYd = 18.f;
        inline constexpr float kTreantArcDeg = 120.f;
        inline constexpr float kTreantSpeed = 3.5f;
        inline constexpr float kTreantReachYd = 2.5f;                       // at the spirit (2D, plus both reaches)
        inline constexpr NH<std::uint32_t> kTearPerSec{ 500, 1500 };
        inline constexpr std::uint32_t kTearTickMs = 1000;
        inline constexpr std::uint32_t kTreantCorpseMs = 10000;

        // Twisted Tranquility: 4 s into the spirit's channel, 6 s, a pulse every 2 s (3): % on everyone, a 50% slow,
        // and a bite out of the spirit. Heroic: the Shade 30 yd out on the far side channels a second one.
        inline constexpr std::uint32_t kTwistedLeadMs = 4000;
        inline constexpr std::uint32_t kTwistedMs = 6000;                   // header only: the DBC's channel
        inline constexpr std::uint32_t kTwistedPulseMs = 2000;
        inline constexpr std::uint32_t kTwistedPulses = 3;
        inline constexpr NH<float> kTwistedPct{ 8.f, 15.f };
        inline constexpr NH<std::uint32_t> kTwistedSpirit{ 1500, 4000 };
        inline constexpr std::uint32_t kTwistedSlowPct = 50;                // header only: the DBC's rider
        inline constexpr std::uint32_t kTwistedSlowMs = 3000;               // header only: one pulse to the next + 1 s
        inline constexpr std::uint32_t kTwistedRetryMs = 500;               // a refused channel, inside the spirit's
        inline constexpr std::uint32_t kChannelLostGraceMs = 300;           // no hook yet: the channel is gone
        inline constexpr float kShadeDistYd = 30.f;

        // Entangling Roots: a 1.5 s bar on a random player (the tank included) as the treants rise; 6 s, Magic
        inline constexpr std::uint32_t kRootsCastMs = 1500;                 // header only: the DBC's bar
        inline constexpr std::uint32_t kRootsMs = 6000;                     // header only: the DBC's root
        inline constexpr NH<std::uint32_t> kRootsHundredthsPerTick{ 200, 500 };     // header only: the DBC's ticks
        inline constexpr std::uint32_t kRootsTickMs = 2000;                 // header only

        // Curse of Theradras: everyone, all fight
        inline constexpr std::uint32_t kCurseFirstMs = 5000;
        inline constexpr std::uint32_t kCurseEveryMs = 5000;
        inline constexpr NH<float> kCursePct{ 4.f, 6.f };

        // Wrath: a 2 s bar on his victim every 3 s (start to start), kickable (a spare interrupt)
        inline constexpr std::uint32_t kWrathFirstMs = 2000;
        inline constexpr std::uint32_t kWrathEveryMs = 3000;
        inline constexpr std::uint32_t kWrathCastMs = 2000;                 // header only: the DBC's bar
        inline constexpr NH<float> kWrathPct{ 10.f, 18.f };

        static_assert(kRootsCastMs >= kWarnFloorMs, "rule 7: the roots bar is the warning");
        static_assert(kWrathCastMs >= kWarnFloorMs, "rule 7: the Wrath bar is the warning");
        static_assert(kHealCircleWarnMs >= kWarnFloorMs, "rule 7");
        static_assert(kTwistedLeadMs + kTwistedPulses * kTwistedPulseMs == kSpiritChannelMs,
            "the channel ends with the spirit's");
        static_assert(kWrathEveryMs > kWrathCastMs, "a gap between Wrath bars for his melee and other bars");
        static_assert(kTreantCap >= kTreantsPerWave, "a full wave fits under the cap");
        static_assert(kSpiritEveryMs > kSpiritChannelMs, "one spirit at a time");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The fight time of the n-th spirit (0-based).
    inline constexpr std::uint64_t SpiritAtMs(std::uint32_t n)
    {
        return std::uint64_t(Tune::kSpiritFirstMs) + std::uint64_t(n) * Tune::kSpiritEveryMs;
    }

    // How many treants rise with a spirit: a wave of 3, none past 6 alive (the cap counts every live treant: the
    // walkers, the ones that turned on the group, a surviving guard).
    inline constexpr std::uint32_t RiseCount(std::uint32_t alive, std::uint32_t perWave = Tune::kTreantsPerWave,
        std::uint32_t cap = Tune::kTreantCap)
    {
        return alive >= cap ? 0u : std::min(perWave, cap - alive);
    }

    // [0, 2 pi).
    inline float WrapBearing(float b)
    {
        while (b < 0.f)
            b += DungeonKit::kTwoPi;
        while (b >= DungeonKit::kTwoPi)
            b -= DungeonKit::kTwoPi;
        return b;
    }

    // The rise bearings round the spirit (radians): on the side away from him, spread across the arc (the middle one
    // straight out, the others at +-half the arc). `outward` is the bearing from him to the spirit.
    inline std::array<float, Tune::kTreantsPerWave> RiseBearings(float outward, float arcDeg = Tune::kTreantArcDeg)
    {
        float const half = arcDeg * DungeonKit::kPi / 360.f;
        std::array<float, Tune::kTreantsPerWave> out{};
        for (std::uint32_t i = 0; i < Tune::kTreantsPerWave; ++i)
        {
            float const t = Tune::kTreantsPerWave == 1 ? 0.f
                : -half + 2.f * half * float(i) / float(Tune::kTreantsPerWave - 1);
            out[i] = WrapBearing(outward + t);
        }
        return out;
    }

    // The Shade's bearing from him: the far side from the spirit.
    inline float ShadeBearing(float spiritBearing)
    {
        return WrapBearing(spiritBearing + DungeonKit::kPi);
    }

    // Burn the Curse: 8% of his max health, never the killing blow (the group lands it: loot, XP and credit).
    inline constexpr std::uint32_t BurnAmount(std::uint32_t maxHealth, std::uint32_t health, float pct = Tune::kBurnPct)
    {
        std::uint32_t const want = std::uint32_t(double(maxHealth) * double(pct) / 100.0 + 0.5);
        std::uint32_t const room = health > 1 ? health - 1 : 0;
        return std::min(want, room);
    }

    // Cursed Vigor: the next stack count. Normal: one more, cap 5. Heroic (uncapped once the keeper is lost): one
    // more, held at the technical ceiling.
    inline constexpr std::uint32_t VigorNext(std::uint32_t stacks, bool uncapped)
    {
        std::uint32_t const top = uncapped ? Tune::kVigorCeiling : Tune::kVigorCap;
        return std::min(stacks + 1, top);
    }

    // The damage factor of his scripted hits at `stacks` (his melee takes the aura's own 10% a stack).
    inline constexpr float VigorFactor(std::uint32_t stacks)
    {
        return 1.f + Tune::kVigorPctPerStack * float(stacks) / 100.f;
    }

    // A channel's pulses due by its clock (pulses 1 and 2; the third lands with the channel's end, OnChannelFinished).
    inline constexpr std::uint32_t PulsesDueByTimer(std::uint64_t elapsedMs)
    {
        std::uint64_t const n = elapsedMs / Tune::kTwistedPulseMs;
        return std::uint32_t(std::min<std::uint64_t>(n, Tune::kTwistedPulses - 1));
    }

    // The spirit's health: normal a fresh pool each channel; heroic one pool for the fight (S:977-1002).
    struct Keeper
    {
        bool heroic = false;
        std::uint32_t pool = 0;     // heroic: what the spirit has between channels
        bool lost = false;          // heroic: the pool hit 0

        static Keeper For(bool isHeroic)
        {
            Keeper k;
            k.heroic = isHeroic;
            k.pool = Tune::kSpiritHealth(isHeroic);
            return k;
        }

        std::uint32_t MaxHealth() const { return Tune::kSpiritHealth(heroic); }

        // The health the spirit steps out with.
        std::uint32_t StepOutHealth() const { return heroic ? pool : MaxHealth(); }

        // A channel finished with `left` health: heroic banks it plus the return (to the cap).
        void Finished(std::uint32_t left)
        {
            if (heroic)
                pool = std::min(MaxHealth(), left + Tune::kSpiritReturnH);
        }

        // The spirit died: heroic loses the keeper for good.
        void Died()
        {
            if (heroic)
            {
                pool = 0;
                lost = true;
            }
        }
    };

    // A spirit's health after one cycle of the given damage (the arithmetic of S:930-933 and S:990-994): the
    // Twisted Tranquility pulses that land (body plus Shade), the treant-seconds on it; 0 = it died.
    inline constexpr std::uint32_t SpiritAfter(std::uint32_t health, bool heroic, std::uint32_t bodyPulses,
        std::uint32_t shadePulses, std::uint32_t treantSeconds)
    {
        std::uint64_t const dmg = std::uint64_t(bodyPulses + shadePulses) * Tune::kTwistedSpirit(heroic)
            + std::uint64_t(treantSeconds) * Tune::kTearPerSec(heroic);
        return dmg >= health ? 0u : std::uint32_t(health - dmg);
    }
}

#endif
