/*
 * mod-dungeon-bosses, Razorfen Downs D6: Amnennar the Coldbringer (7358), pure half (no engine headers;
 * tests/razorfen_downs_amnennar_test.cpp). Build spec docs/dungeons/razorfen-downs-rework.md "Amnennar the
 * Coldbringer" (S:804-1038, Build spec 1003-1038; rulings 22 to 24, section 7 #26 A), handoff section 3.5 D6 digest,
 * 3.6, 3.8, 3.9 row 7, 3.11 and section 10. The engine half is boss_amnennar_the_coldbringer_rework.cpp; the hard mode
 * hooks are AmnennarFight.h (D6H's The Long Cold raises AmnennarNumbers and holds the timeline).
 *
 *   AM1 Frost Spectres   55% and 30%: 2 and 2 (heroic 3 and 3, then one more every 20 s, no cap) untargetable stock
 *                        Frost Spectres (8585) drift through the room at walking pace (KT's Roamers); each glows 2 s
 *                        every 12 s, staggered, then Frost Nova: 8 yd (heroic 10), 30% (heroic 50%), Weakened, Frozen
 *                        (a 3 s root, Magic).
 *   AM2 Shatter          1.5 s into a Frozen player's root he throws an Ice Lance (38 yd/s): 30% (heroic 50%), dealt
 *                        only if the player is still Frozen when it lands (a dispel saves it).
 *   AM3 Blizzard         10 s, then every 20 s: a random player who is not his target is marked (an emote, no bar);
 *                        2 s later a storm of radius 6 (section 7 #26 A) follows them at half a player's speed, 12 s:
 *                        8% a second (heroic 12%) and a 30% slow (per player), no Weakened. Heroic: after its chase the
 *                        storm drifts like a spectre for the fight.
 *   AM4 Death and Decay  from 70%, every 25 s, under his target: 8 yd, live after 2 s, 20 s (heroic fades too, ruling
 *                        24; The Long Cold: never), 10% a second (heroic 15%), no Weakened.
 *   AM5 the casts        Frostbolt on his target (3 s, kickable, 10% and a 4 s slow, every 6 s: HANDOFF section 10
 *                        #45 B); from 70% Shadow Bolt
 *                        (2 s, kickable, 15% to a random player, every 8 s) or heroic Shadow Bolt Volley (2.5 s,
 *                        kickable, 30% to everyone, every 12 s); Amnennar's Wrath (a knockback on the tank, 10%, every
 *                        15 s); Frost Armor (a purgeable Magic buff recast every 30 s: melee attackers are slowed).
 *   AM6 heroic shadow    a spectre that drifts through a live Death and Decay turns to shadow for 20 s: its nova is
 *                        Shadow Nova (no root), 50% and Weakened, then Grave Rot 60% over 10 s (Magic).
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is AmnennarArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_LOGIC_H

#include "RazorfenDownsRework.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace Amnennar
{
    using RazorfenDownsRework::NH;
    using RazorfenDownsRework::Vec2;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsAmnennar;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsAmnennar;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_AMNENNAR;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_AMNENNAR;
    inline constexpr char kKey[] = "amnennar";              // the log key and `.dbtest rfd amnennar`

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (kCreaturesAmnennar 301989-301991; dbc-tools source/npcs/razorfen_downs/amnennar_the_coldbringer.py)
    // ----------------------------------------------------------------------------------------------------------------
    enum AmnennarCreatures : std::uint32_t
    {
        NPC_STORM           = RazorfenDownsRework::NPC_AMNENNAR_STORM,      // AM3 the Blizzard storm (a kit helper)
        NPC_SHADOW_SPECTRE  = RazorfenDownsRework::NPC_SHADOW_SPECTRE,      // AM6 reserved (the turn is an aura)
        NPC_DECAY           = RazorfenDownsRework::NPC_DND_STALKER,         // AM4 the Death and Decay stalker
        NPC_SPECTRE         = RazorfenDownsRework::NPC_FROST_SPECTRE,       // AM1 the stock Frost Spectre 8585
    };
    static_assert(RazorfenDownsRework::kCreaturesAmnennar.first == NPC_STORM);
    static_assert(RazorfenDownsRework::kCreaturesAmnennar.last == NPC_DECAY);

    // The spectres' looks (WP V's _visuals.py DISPLAY_FROST_SPECTRE and DISPLAY_SHADOW_SPECTRE): the stock ghost and
    // its purple twin, swapped on a spectre while it is turned to shadow (AM6).
    inline constexpr std::uint32_t kDisplayFrostSpectre = 146;
    inline constexpr std::uint32_t kDisplayShadowSpectre = 10701;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (amnennar_the_coldbringer.py names the same ids at the same offsets; lib/test_razorfen_downs_amnennar.py
    // pins both). Rule 84: every stock spell he keeps is a copy in this slice.
    // ----------------------------------------------------------------------------------------------------------------
    enum AmnennarSpells : std::uint32_t
    {
        SPELL_FROSTBOLT         = kSpellSlice.first + 0,    // AM5 the 3 s bar on his target (Frost, kickable)
        SPELL_FROSTBOLT_HIT     = kSpellSlice.first + 1,    // AM5 its hit: resolve copy (Frost)
        SPELL_FROSTBOLT_SLOW    = kSpellSlice.first + 2,    // AM5 its 4 s 50% slow (the hit's rider)
        SPELL_SHADOW_BOLT       = kSpellSlice.first + 3,    // AM5 the 2 s bar at a random player (Shadow, kickable)
        SPELL_SHADOW_BOLT_HIT   = kSpellSlice.first + 4,    // AM5 its hit: resolve copy (Shadow)
        SPELL_VOLLEY            = kSpellSlice.first + 5,    // AM5 heroic, the 2.5 s bar (Shadow, kickable)
        SPELL_VOLLEY_HIT        = kSpellSlice.first + 6,    // AM5 heroic, its hit on everyone: resolve copy (Shadow)
        SPELL_WRATH             = kSpellSlice.first + 7,    // AM5 Amnennar's Wrath: the knockback on his target
        SPELL_WRATH_HIT         = kSpellSlice.first + 8,    // AM5 its hit: resolve copy (Frost)
        SPELL_FROST_ARMOR       = kSpellSlice.first + 9,    // AM5 the buff on him (Magic: a purge takes it)
        SPELL_FROST_ARMOR_CHILL = kSpellSlice.first + 10,   // AM5 a melee attacker's 5 s slow
        SPELL_SPECTRE_GLOW      = kSpellSlice.first + 11,   // AM1 the 2 s glow on a spectre (look)
        SPELL_NOVA_HIT          = kSpellSlice.first + 12,   // AM1 the spectre's Frost Nova: resolve copy (Frost)
        SPELL_NOVA_LOOK         = kSpellSlice.first + 13,   // AM1 its burst on the spectre (look)
        SPELL_FROZEN            = kSpellSlice.first + 14,   // AM1 the 3 s root (Magic; the nova's rider)
        SPELL_ICE_LANCE         = kSpellSlice.first + 15,   // AM2 the missile (look; 38 yd/s)
        SPELL_ICE_LANCE_HIT     = kSpellSlice.first + 16,   // AM2 its hit: resolve copy (Frost)
        SPELL_BLIZZARD_MARK     = kSpellSlice.first + 17,   // AM3 the mark on the storm's player (a clock)
        SPELL_STORM_LOOK        = kSpellSlice.first + 18,   // AM3 the storm on its stalker (look)
        SPELL_STORM_HIT         = kSpellSlice.first + 19,   // AM3 the storm's tick: resolve copy (Frost)
        SPELL_STORM_CHILL       = kSpellSlice.first + 20,   // AM3 its 30% slow, per player (the tick's rider)
        SPELL_DECAY_LOOK        = kSpellSlice.first + 21,   // AM4 the runes on their stalker (look)
        SPELL_DECAY_HIT         = kSpellSlice.first + 22,   // AM4 its tick: resolve copy (Shadow)
        SPELL_SHADOW_TURN       = kSpellSlice.first + 23,   // AM6 heroic, a spectre turned to shadow for 20 s (look)
        SPELL_SHADOW_NOVA_HIT   = kSpellSlice.first + 24,   // AM6 heroic, Shadow Nova: resolve copy (Shadow)
        SPELL_SHADOW_NOVA_LOOK  = kSpellSlice.first + 25,   // AM6 heroic, its burst on the spectre (look)
        SPELL_GRAVE_ROT         = kSpellSlice.first + 26,   // AM6 heroic, 60% over 10 s (Magic; the nova's rider)
    };
    inline constexpr std::uint32_t kSpellsUsed = 27;
    static_assert(SPELL_GRAVE_ROT <= kSpellSlice.last);
    static_assert(kSpellSlice.first + kSpellsUsed - 1 == SPELL_GRAVE_ROT);

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (G1's drill row 7, BM src/MechanicDrill.h "Razorfen Downs shapes": the same numbers for the same mechanics;
    // 1156 and up are live-only)
    // ----------------------------------------------------------------------------------------------------------------
    enum AmnennarTags : std::uint32_t
    {
        TAG_NOVA            = kTagBlock.first + 0,      // 1150 spectre Frost Nova (8 yd)
        TAG_NOVA_HEROIC     = kTagBlock.first + 1,      // 1151 heroic spectre Frost Nova (10 yd, 50%)
        TAG_BLIZZARD        = kTagBlock.first + 2,      // 1152 the Blizzard storm catching its mark (and anyone)
        TAG_DECAY           = kTagBlock.first + 3,      // 1153 Death and Decay (8 yd)
        TAG_FROSTBOLT       = kTagBlock.first + 4,      // 1154 Frostbolt not kicked (its landed hit)
        TAG_SHADOW_BOLT     = kTagBlock.first + 5,      // 1155 Shadow Bolt (heroic Volley) not kicked
        TAG_ICE_LANCE       = kTagBlock.first + 6,      // 1156 live-only: Shatter's Ice Lance landed
        TAG_SHADOW_NOVA     = kTagBlock.first + 7,      // 1157 live-only: a shadow spectre's Shadow Nova
        TAG_WRATH           = kTagBlock.first + 8,      // 1158 live-only: Amnennar's Wrath on the tank
        TAG_BLIZZARD_FLEE   = kTagBlock.first + 9,      // 1159 live-only: the mark's flee circle on the storm
    };
    static_assert(TAG_BLIZZARD_FLEE <= kTagBlock.last);

    // Bars (the BarLatch's own ids for this boss; not registry tags).
    enum AmnennarBars : std::uint32_t
    {
        BAR_FROSTBOLT       = 1,
        BAR_SHADOW_BOLT     = 2,
        BAR_VOLLEY          = 3,
    };

    // creature_text groups of 7358: 0-5 the stock rows (kept, spec "All stay where they are"), 6-9 D6's new lines,
    // 10-19 D6H's (The Long Cold's Cast Down yells; D6H's own rev writes them).
    enum AmnennarTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "You'll never leave this place alive."
        YELL_SUMMON_55      = 1,    // "To me, my servants!"
        YELL_SUMMON_30      = 2,    // "Come, spirits - attend your master!"
        YELL_70             = 3,    // "I am the hand of the Lich King!"
        SAY_KILL            = 4,    // "Too easy."
        EMOTE_WRAITHS       = 5,    // "%s begins to summon wraiths out of the freezing cold air!"
        EMOTE_BLIZZARD      = 6,    // new: the storm's mark, naming the player
        YELL_FIRST_DECAY    = 7,    // new: the first Death and Decay
    };
    inline constexpr std::uint8_t kTextGroupHardModeFirst = 10;     // D6H's groups: 10-19
    inline constexpr std::uint8_t kTextGroupHardModeLast = 19;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence here; damage is a percent of the difficulty's reference row)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kAmnennar;

        // The stages (spec "Three stages on his stock yells").
        inline constexpr float kMarkShadowPct = 70.f;           // YELL_70; Death and Decay and the shadow casts
        inline constexpr float kMarkSpectresPct = 55.f;         // YELL_SUMMON_55; the first spectres
        inline constexpr float kMarkMoreSpectresPct = 30.f;     // YELL_SUMMON_30; more spectres

        // AM1 Frost Spectres
        inline constexpr NH<std::uint32_t> kSpectresAt55{ 2, 3 };
        inline constexpr NH<std::uint32_t> kSpectresAt30{ 2, 3 };
        inline constexpr NH<std::uint32_t> kTrickleEveryMs{ 0, 20000 };   // heroic: one more every 20 s after 30%
        inline constexpr float kSpectreSpeed = 2.5f;            // walking pace (yd/s)
        inline constexpr std::uint32_t kNovaPeriodMs = 12000;
        inline constexpr std::uint32_t kNovaGlowMs = 2000;
        inline constexpr NH<float> kNovaYd{ 8.f, 10.f };
        inline constexpr NH<float> kNovaPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kFrozenMs = 3000;
        inline constexpr float kSpectreSpawnMinYd = 8.f;        // a new spectre stands this far from every player
        inline constexpr float kSpectreFloorDeltaYd = 4.f;      // Roamers: legs keep to the floor they stand on

        // AM2 Shatter
        inline constexpr std::uint32_t kLanceDelayMs = 1500;    // into the root
        inline constexpr float kLanceSpeed = 38.f;              // yd/s (Ice Lance 30455)
        inline constexpr std::uint32_t kLanceLatestMs = 1400;   // the landing is judged inside the 3 s root
        inline constexpr NH<float> kLancePct{ 30.f, 50.f };

        // AM3 Blizzard
        inline constexpr std::uint32_t kBlizzardFirstMs = 10000;
        inline constexpr std::uint32_t kBlizzardEveryMs = 20000;
        inline constexpr std::uint32_t kBlizzardWarnMs = 2000;
        inline constexpr std::uint32_t kBlizzardChaseMs = 12000;
        inline constexpr float kStormRadiusYd = 6.f;            // section 7 #26 A: radius 6 (113 sq yd)
        inline constexpr float kStormSpeed = 3.5f;              // half a player's 7 yd/s
        inline constexpr NH<float> kStormPct{ 8.f, 12.f };      // a second
        inline constexpr std::uint32_t kStormTickMs = 1000;
        inline constexpr std::uint32_t kStormSlowPct = 30;
        inline constexpr std::uint32_t kStormSlowMs = 1500;     // the rider outlasts one tick
        inline constexpr NH<bool> kStormsLinger{ false, true }; // heroic: the storm drifts for the fight
        // HANDOFF section 10 #49 B: heroic drifting storms capped at 4 live, the oldest ends (0: no cap; normal storms
        // end with their chase).
        inline constexpr NH<std::uint32_t> kMaxDriftingStorms{ 0, 4 };
        inline constexpr float kFleeNearYd = 14.f;              // the mark runs it in a band off the group
        inline constexpr float kFleeFarYd = 30.f;
        inline constexpr std::uint32_t kFightLongMs = 30u * 60u * 1000u;    // "for the fight"

        // AM4 Death and Decay
        inline constexpr std::uint32_t kDecayAfterMarkMs = 3000;    // the first one 3 s after 70% (spec: 27 s, 30 s)
        inline constexpr std::uint32_t kDecayEveryMs = 25000;
        inline constexpr float kDecayRadiusYd = 8.f;
        inline constexpr std::uint32_t kDecayWarnMs = 2000;
        inline constexpr std::uint32_t kDecayLifeMs = 20000;    // normal and heroic (ruling 24); 0: the fight
        inline constexpr NH<float> kDecayPct{ 10.f, 15.f };     // a second
        inline constexpr std::uint32_t kDecayTickMs = 1000;

        // AM5 the casts
        inline constexpr std::uint32_t kFrostboltCastMs = 3000;
        inline constexpr std::uint32_t kFrostboltFirstMs = 2000;
        inline constexpr std::uint32_t kFrostboltEveryMs = 6000;   // HANDOFF section 10 #45 B (was 4 s)
        inline constexpr float kFrostboltPct = 10.f;            // a starting guess (the spec), the tank row on the tank
        inline constexpr std::uint32_t kFrostboltSlowMs = 4000;
        inline constexpr std::uint32_t kShadowBoltCastMs = 2000;
        inline constexpr std::uint32_t kShadowBoltEveryMs = 8000;
        inline constexpr float kShadowBoltPct = 15.f;
        inline constexpr std::uint32_t kVolleyCastMs = 2500;
        inline constexpr std::uint32_t kVolleyEveryMs = 12000;
        inline constexpr float kVolleyPct = 30.f;
        inline constexpr std::uint32_t kShadowAfterMarkMs = 1000;   // the first shadow cast 1 s after 70%
        inline constexpr std::uint32_t kWrathFirstMs = 12000;
        inline constexpr std::uint32_t kWrathEveryMs = 15000;
        inline constexpr float kWrathPct = 10.f;
        inline constexpr std::uint32_t kFrostArmorEveryMs = 30000;
        inline constexpr std::uint32_t kFrostArmorChillMs = 5000;
        inline constexpr std::uint32_t kFrostArmorSlowPct = 30;
        inline constexpr float kCastRangeYd = 45.f;             // his picks: players within this (the room)
        // The summit's shapes (storms, Death and Decay, the spectres' novas) keep to this height band: the spiral's
        // upper stretch runs 2-6 yd below the summit under its north wall and east edge (F-1 QUEUE, D6H request 3).
        inline constexpr float kSummitZToleranceYd = 2.5f;

        // AM6 heroic shadow spectres
        inline constexpr std::uint32_t kShadowTurnMs = 20000;
        inline constexpr float kShadowNovaPct = 50.f;
        inline constexpr float kGraveRotPct = 60.f;             // over kGraveRotMs
        inline constexpr std::uint32_t kGraveRotMs = 10000;

        // Kick priorities (the descriptor): heroic the Volley first, Frostbolt after (the spec's interrupt list).
        inline constexpr std::uint8_t kKickShadow = 2;
        inline constexpr std::uint8_t kKickFrostbolt = 1;
        inline constexpr std::uint8_t kDispelFrozen = 2;
        inline constexpr std::uint8_t kDispelGraveRot = 1;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AmnennarNumbers: this pull's values. NumbersFor(heroic) at the pull; the hard mode package raises any of them
    // (AmnennarFight::Numbers(), section 3.7: every value at least heroic) and D6 reads them at every firing.
    // ----------------------------------------------------------------------------------------------------------------
    struct AmnennarNumbers
    {
        std::uint32_t spectresAt55 = 0;
        std::uint32_t spectresAt30 = 0;
        std::uint32_t trickleEveryMs = 0;           // 0: none
        float novaYd = 0.f;
        float novaPct = 0.f;
        float lancePct = 0.f;
        float stormPct = 0.f;                       // a second
        bool stormsLinger = false;                  // a storm drifts for the fight after its chase
        float decayPct = 0.f;                       // a second
        std::uint32_t decayLifeMs = 0;              // 0: never fades (The Long Cold)
        bool volley = false;                        // Shadow Bolt Volley instead of Shadow Bolt
        float shadowBoltPct = 0.f;
        float volleyPct = 0.f;
        std::uint32_t volleyEveryMs = 0;
        bool shadowSpectres = false;                // AM6
        float shadowNovaPct = 0.f;
        float graveRotPct = 0.f;
        // The caps (0: no cap): the live Death and Decays (The Long Cold only, user ruling STAGE-D6H Q1 D) and the
        // drifting storms (heroic 4, section 10 #49 B; The Long Cold the same); the oldest ends when a new one comes.
        // NumbersAtLeast leaves them out: a cap is held against the heroic's own peak at its kill instead
        // (CapsAtLeastHeroic).
        std::uint32_t maxLiveDecays = 0;
        std::uint32_t maxDriftingStorms = 0;
    };

    constexpr AmnennarNumbers NumbersFor(bool heroic)
    {
        AmnennarNumbers n;
        n.spectresAt55 = Tune::kSpectresAt55(heroic);
        n.spectresAt30 = Tune::kSpectresAt30(heroic);
        n.trickleEveryMs = Tune::kTrickleEveryMs(heroic);
        n.novaYd = Tune::kNovaYd(heroic);
        n.novaPct = Tune::kNovaPct(heroic);
        n.lancePct = Tune::kLancePct(heroic);
        n.stormPct = Tune::kStormPct(heroic);
        n.stormsLinger = Tune::kStormsLinger(heroic);
        n.decayPct = Tune::kDecayPct(heroic);
        n.decayLifeMs = Tune::kDecayLifeMs;
        n.volley = heroic;
        n.shadowBoltPct = Tune::kShadowBoltPct;
        n.volleyPct = Tune::kVolleyPct;
        n.volleyEveryMs = Tune::kVolleyEveryMs;
        n.shadowSpectres = heroic;
        n.shadowNovaPct = Tune::kShadowNovaPct;
        n.graveRotPct = Tune::kGraveRotPct;
        n.maxDriftingStorms = Tune::kMaxDriftingStorms(heroic);
        return n;
    }

    // A lifetime as "at least": 0 means forever, longer than any number.
    constexpr bool LifeAtLeast(std::uint32_t a, std::uint32_t b)
    {
        return a == 0 || (b != 0 && a >= b);
    }

    // `a` stands or rises on every value against `b` (section 3.7, memory rule: the hard mode at least heroic; a
    // trickle of 0 is none, so a faster trickle is a smaller non-zero period, as is a faster Volley). The caps are
    // not compared here (CapsAtLeastHeroic).
    constexpr bool NumbersAtLeast(AmnennarNumbers const& a, AmnennarNumbers const& b)
    {
        bool const trickle = b.trickleEveryMs == 0 || (a.trickleEveryMs != 0 && a.trickleEveryMs <= b.trickleEveryMs);
        bool const volleyPace = !b.volley || (a.volley && a.volleyEveryMs <= b.volleyEveryMs);
        return a.spectresAt55 >= b.spectresAt55 && a.spectresAt30 >= b.spectresAt30 && trickle
            && a.novaYd >= b.novaYd && a.novaPct >= b.novaPct && a.lancePct >= b.lancePct && a.stormPct >= b.stormPct
            && (a.stormsLinger || !b.stormsLinger) && a.decayPct >= b.decayPct
            && LifeAtLeast(a.decayLifeMs, b.decayLifeMs) && (a.volley || !b.volley) && volleyPace
            && a.shadowBoltPct >= b.shadowBoltPct && a.volleyPct >= b.volleyPct
            && (a.shadowSpectres || !b.shadowSpectres) && a.shadowNovaPct >= b.shadowNovaPct
            && a.graveRotPct >= b.graveRotPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (handoff section 3.6, LS N8): the heroic timeline at the pinned basis, about 1,776 effective a second
    // (600 per DPS bot, 0.80 uptime). Heroic never holds, so his cast clock is the fight's. These model D6's own
    // clocks: a storm is summoned on the Blizzard beat, chases from its warning's end for kBlizzardChaseMs, then
    // drifts for the fight; a Death and Decay is in the fight from its beat to its warning plus its life.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr std::uint32_t kHeroicEffectiveDps = 1776;

    // The fight's clock when `pctDone` of `health` is gone at the basis.
    constexpr std::uint64_t HeroicMsAt(std::uint32_t health, float pctDone)
    {
        return std::uint64_t(float(health) * pctDone / 100.f) * 1000u / kHeroicEffectiveDps;
    }

    constexpr std::uint64_t HeroicKillMs()
    {
        return HeroicMsAt(Tune::kHealth.heroic, 100.f);
    }

    // Storms summoned by `ms` (the Blizzard beats from kBlizzardFirstMs).
    constexpr std::uint32_t HeroicStormsAt(std::uint64_t ms)
    {
        return ms < Tune::kBlizzardFirstMs ? 0u
            : std::uint32_t((ms - Tune::kBlizzardFirstMs) / Tune::kBlizzardEveryMs + 1);
    }

    // Storms drifting at `ms` (past their warning and chase), before and after the heroic cap (section 10 #49 B).
    constexpr std::uint32_t HeroicDriftingStormsUncappedAt(std::uint64_t ms)
    {
        std::uint64_t const lag = Tune::kBlizzardWarnMs + Tune::kBlizzardChaseMs;
        return ms < lag ? 0u : HeroicStormsAt(ms - lag);
    }

    constexpr std::uint32_t HeroicDriftingStormsAt(std::uint64_t ms)
    {
        std::uint32_t const n = HeroicDriftingStormsUncappedAt(ms);
        std::uint32_t const cap = Tune::kMaxDriftingStorms.heroic;
        return cap && n > cap ? cap : n;
    }

    // The most Death and Decays in the fight at once before `killMs` (beats from 70% + kDecayAfterMarkMs, every
    // kDecayEveryMs; each from its beat to its warning plus `lifeMs`, 0: the fight).
    constexpr std::uint32_t HeroicPeakLiveDecays(std::uint64_t killMs, std::uint32_t lifeMs)
    {
        std::uint64_t const first = HeroicMsAt(Tune::kHealth.heroic, 100.f - Tune::kMarkShadowPct)
            + Tune::kDecayAfterMarkMs;
        std::uint32_t peak = 0;
        for (std::uint64_t at = first; at <= killMs; at += Tune::kDecayEveryMs)
        {
            std::uint32_t live = 0;
            for (std::uint64_t before = first; before <= at; before += Tune::kDecayEveryMs)
                if (lifeMs == 0 || before + Tune::kDecayWarnMs + lifeMs > at)
                    ++live;
            peak = live > peak ? live : peak;
        }
        return peak;
    }

    // Heroic's peaks at its kill (both counts only grow with the clock for the storms; the decays fade).
    constexpr std::uint32_t HeroicPeakDriftingStorms()
    {
        return HeroicDriftingStormsAt(HeroicKillMs());
    }

    // Live storms at the kill: the capped drifting ones plus those still in their warning or chase.
    constexpr std::uint32_t HeroicPeakLiveStorms()
    {
        return HeroicDriftingStormsAt(HeroicKillMs()) + HeroicStormsAt(HeroicKillMs())
            - HeroicDriftingStormsUncappedAt(HeroicKillMs());
    }

    constexpr std::uint32_t HeroicPeakLiveDecays()
    {
        return HeroicPeakLiveDecays(HeroicKillMs(), Tune::kDecayLifeMs);
    }

    // A cap holds at least what a heroic pull shows at its kill (0: no cap, always enough).
    constexpr bool CapAtLeast(std::uint32_t cap, std::uint32_t heroicPeak)
    {
        return cap == 0 || cap >= heroicPeak;
    }

    constexpr bool CapsAtLeastHeroic(AmnennarNumbers const& n)
    {
        return CapAtLeast(n.maxLiveDecays, HeroicPeakLiveDecays())
            && CapAtLeast(n.maxDriftingStorms, HeroicPeakDriftingStorms());
    }

    // How many of `count` live units a cap ends (the oldest first; 0 with no cap).
    constexpr std::uint32_t CapOverflow(std::size_t count, std::uint32_t cap)
    {
        return cap != 0 && count > cap ? std::uint32_t(count - cap) : 0u;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Stages and health marks
    // ----------------------------------------------------------------------------------------------------------------
    enum class Stage : std::uint8_t
    {
        Frost,              // 100 to 70%
        FrostShadow,        // 70 to 55%: Death and Decay, the shadow casts
        Spectres,           // 55 to 30%
        MoreSpectres,       // 30% on
    };

    constexpr Stage StageFor(float hpPct)
    {
        if (hpPct <= Tune::kMarkMoreSpectresPct)
            return Stage::MoreSpectres;
        if (hpPct <= Tune::kMarkSpectresPct)
            return Stage::Spectres;
        if (hpPct <= Tune::kMarkShadowPct)
            return Stage::FrostShadow;
        return Stage::Frost;
    }

    constexpr char const* StageName(Stage s)
    {
        switch (s)
        {
            case Stage::Frost:
                return "frost";
            case Stage::FrostShadow:
                return "frost-shadow";
            case Stage::Spectres:
                return "spectres";
            case Stage::MoreSpectres:
                return "more-spectres";
        }
        return "?";
    }

    // The marks are crossed in order, once each a pull (a big hit may cross two in one tick: both fire, in order).
    enum HealthMark : std::uint8_t
    {
        MARK_70 = 0x1,
        MARK_55 = 0x2,
        MARK_30 = 0x4,
    };

    // The marks reached at `hpPct` that `fired` does not hold yet, in order (70, 55, 30).
    inline std::vector<HealthMark> MarksDue(float hpPct, std::uint8_t fired)
    {
        std::vector<HealthMark> out;
        if (hpPct <= Tune::kMarkShadowPct && !(fired & MARK_70))
            out.push_back(MARK_70);
        if (hpPct <= Tune::kMarkSpectresPct && !(fired & MARK_55))
            out.push_back(MARK_55);
        if (hpPct <= Tune::kMarkMoreSpectresPct && !(fired & MARK_30))
            out.push_back(MARK_30);
        return out;
    }

    // The spectres a mark brings.
    constexpr std::uint32_t SpectresAt(HealthMark mark, AmnennarNumbers const& n)
    {
        return mark == MARK_55 ? n.spectresAt55 : mark == MARK_30 ? n.spectresAt30 : 0u;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks
    // ----------------------------------------------------------------------------------------------------------------

    // One candidate player as the picks see them.
    struct PlayerView
    {
        std::uint64_t guid = 0;
        bool alive = true;
        bool victim = false;        // his current target
        bool held = false;          // rooted (Frozen) or otherwise unable to move
        bool marked = false;        // already carries a storm
        bool climbing = false;      // The Long Cold: cast down and not back at the summit (AmnennarHardMode::OnClimb)
        float distYd = 0.f;         // from him
    };

    // AM3: who may carry the next storm: alive, not his target (the spec), not held (LS B14: a pick never lands on a
    // rooted player), not already marked, not on the climb (R-1-C M-1: he cannot see the ramp), within range. Index
    // order kept (the caller draws one at random).
    inline std::vector<std::size_t> StormCandidates(std::vector<PlayerView> const& players, float rangeYd)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            PlayerView const& p = players[i];
            if (p.alive && !p.victim && !p.held && !p.marked && !p.climbing && p.distYd <= rangeYd)
                out.push_back(i);
        }
        return out;
    }

    // AM5 Shadow Bolt (and heroic the Volley's targets): any living player in range, the tank included (section 7 #34
    // A), never one on the climb (M-1).
    inline std::vector<std::size_t> BoltCandidates(std::vector<PlayerView> const& players, float rangeYd)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < players.size(); ++i)
            if (players[i].alive && !players[i].climbing && players[i].distYd <= rangeYd)
                out.push_back(i);
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AM2 Shatter
    // ----------------------------------------------------------------------------------------------------------------

    // The lance's flight from him to a player `distYd` away, judged no later than kLanceLatestMs (the 3 s root holds
    // the lance's landing: cast 1.5 s in, judged by 2.9 s).
    constexpr std::uint32_t LanceFlightMs(float distYd)
    {
        float const ms = distYd > 0.f ? distYd / Tune::kLanceSpeed * 1000.f : 0.f;
        return ms >= float(Tune::kLanceLatestMs) ? Tune::kLanceLatestMs : std::uint32_t(ms);
    }

    static_assert(Tune::kLanceDelayMs + Tune::kLanceLatestMs < Tune::kFrozenMs,
        "the lance is judged inside the root (ruling 23)");

    // ----------------------------------------------------------------------------------------------------------------
    // AM6 heroic: a spectre turns to shadow when it stands inside a live Death and Decay
    // ----------------------------------------------------------------------------------------------------------------

    // A spectre's nova: Frost (Frozen, then Shatter at the summit) or Shadow (Shadow Nova, then Grave Rot; no root).
    enum class SpectreKind : std::uint8_t
    {
        Frost,
        Shadow,
    };

    struct DecayView
    {
        Vec2 at;
        bool live = false;          // past its 2 s warning
    };

    inline bool InsideLiveDecay(Vec2 spectre, std::vector<DecayView> const& decays, float radiusYd)
    {
        for (DecayView const& d : decays)
            if (d.live && DungeonKit::Distance(spectre, d.at) <= radiusYd)
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Clocks
    // ----------------------------------------------------------------------------------------------------------------

    // The next beat of a fixed cadence after `now` (a timer that fell behind keeps its phase, never fires twice).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint32_t everyMs)
    {
        if (!everyMs)
            return due;
        std::uint64_t next = due + everyMs;
        if (next <= now)
            next += ((now - next) / everyMs + 1) * everyMs;
        return next;
    }

    // The Death and Decay stalker's despawn (0: none, the fight's cleanup takes it).
    constexpr std::uint32_t DecayStalkerLifeMs(std::uint32_t lifeMs)
    {
        return lifeMs ? lifeMs + Tune::kDecayWarnMs : 0u;
    }
}

#endif
