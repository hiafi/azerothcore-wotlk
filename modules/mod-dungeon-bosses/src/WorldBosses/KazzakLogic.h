/*
 * mod-dungeon-bosses, T1 world bosses W2: Lord Kazzak (12397, map 0), the pure, host-testable part (no engine
 * headers; tests/world_bosses_kazzak_test.cpp). The spell ids of the Kazzak slice (215290-215369), his four units
 * (301315-301318), the registry tags (the world-bosses-shapes drill's Kazzak block 50-89, mod-boss-mechanics
 * WorldBossesDrillTags.h), the text groups (stock 0-7 untouched, new 8-13), the tuning (`namespace Tune`: every
 * percent and timer of the build spec KZ1-KZ15 as a named constant, HANDOFF section 3.5 rule 22) and the rules a host
 * test pins: the Doom Clock and its
 * bites, the volley beat and Twisted Reflection's cadence, the marks' wave and the Brands' 0.3 s stagger (never within
 * 1 s of a volley), the Frenzy windows, the picks (Twisted Reflection never a tank and players with no wave job first,
 * Mark of Kazzak never a tank, the two marks never the same player), the Brand split and Legion's Scar, the rifts'
 * bearings and spacing, the shade walk and the missed-swap cap on Void Bolt.
 *
 * Build spec: docs/dungeons/world-bosses-t1-rework.md "## Lord Kazzak" (KZ1-KZ15), rulings 9, 26-44; HANDOFF section
 * 3.7.2, section 3.5 rules 1-39 and the kick and dispel table, section 7 #10 A, #11 A, #18 A, #24 A, #26 A, #27 A,
 * and section 10 (STAGE-G1 Q1: Brand is one Soak per bearer, need 4, exclusive claims, the damage split among those
 * inside).
 * Health per player is WorldBossesRework.h kKazzak.healthPerPlayer: never restated here.
 *
 * No stock code is mirrored here. The stock unit ran SmartAI 12397 (17 rows, dropped by the W2 rev): Shadow Bolt Volley
 * 30354, Thunderclap 36706, Void Bolt 21066, Mark of Kazzak 21056, Twisted Reflection 21063 and Frenzy 32964 are no
 * longer cast; their reworked forms are copies in the slice (section 7 #7 A). Cleave 31779 (shared with Doom Lord
 * Kazzak 18728) is cast unchanged.
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSSES_KAZZAK_LOGIC_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSSES_KAZZAK_LOGIC_H

#include "DungeonKitLogic.h"
#include "WorldBossKitLogic.h"
#include "WorldBossesRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace KazzakRework
{
    using Key = std::uint64_t;

    // Every spell of this WP sits in this slice (WorldBossesRework.h; ids.yaml reservation `world_bosses_t1`).
    inline constexpr WorldBossesRework::IdSlice kSpellSlice = WorldBossesRework::kSpellsKazzak;

    // Declared in apps/dbc-tools source/npcs/world_bosses_t1/lord_kazzak.py (same ids;
    // lib/test_world_bosses_t1_kazzak.py pins each name to its offset).
    enum KazzakSpells : std::uint32_t
    {
        SPELL_SUPREME_MODE          = kSpellSlice.first + 0,    // KZ1: the Doom Clock, a 4 min countdown buff on him
        SPELL_CLOCK_VOLLEY          = kSpellSlice.first + 1,    // KZ1: at zero, 30% to everyone every second
        SPELL_SHADOW_BOLT_VOLLEY    = kSpellSlice.first + 2,    // KZ3: 15% to everyone every 8 s
        SPELL_TWISTED_REFLECTION    = kSpellSlice.first + 3,    // KZ4: Magic, 45 s; a hit on the bearer heals him
        SPELL_TWISTED_HEAL          = kSpellSlice.first + 4,    // KZ4: 33,000 on him
        SPELL_MARK_OF_KAZZAK        = kSpellSlice.first + 5,    // KZ5: Curse, the 8 s fuse and the mana drain
        SPELL_MARK_BURST            = kSpellSlice.first + 6,    // KZ5: 50% on the others in 10 yd (resolve copy)
        SPELL_BRAND                 = kSpellSlice.first + 7,    // KZ6: the bearer's glow (the fuse)
        SPELL_BRAND_BURST           = kSpellSlice.first + 8,    // KZ6: a share of the 200% split (script hit)
        SPELL_LEGIONS_SCAR          = kSpellSlice.first + 9,    // KZ7: 1 s, x11 Brand damage
        SPELL_FRENZY                = kSpellSlice.first + 10,   // KZ8: +30% damage done, 10 s
        SPELL_FRENZY_VOLLEY         = kSpellSlice.first + 11,   // KZ8: the volley under Frenzy, 19.5%, every 2 s
        SPELL_VOID_BOLT             = kSpellSlice.first + 12,   // KZ12: 1.5 s cast, 60% of the tank row
        SPELL_VOIDBOUND             = kSpellSlice.first + 13,   // KZ12: +50% Shadow damage taken, 20 s
        SPELL_THUNDERCLAP           = kSpellSlice.first + 14,   // KZ13: 15% within 20 yd, attack slow 10 s
        SPELL_SOUL_HARVEST          = kSpellSlice.first + 15,   // KZ11: the tear's look on each harvested player
        SPELL_CAPTURE_SOUL          = kSpellSlice.first + 16,   // KZ2: a soul arrives, 95,000 on him
        SPELL_DEATH_SOUL            = kSpellSlice.first + 17,   // KZ2: a death within 50 yd, 47,500 on him
        SPELL_FEL_RIFT              = kSpellSlice.first + 18,   // KZ9: the portal on the rift stalker (SV 10491)
        SPELL_INFERNO               = kSpellSlice.first + 19,   // KZ9: the meteor 2.5 s before the landing (SV 4859)
        SPELL_INFERNAL_LANDING      = kSpellSlice.first + 20,   // KZ9: the 8 yd landing, 50% (resolve copy)
        SPELL_IMMOLATION            = kSpellSlice.first + 21,   // KZ10: the flame ring on the infernal (SV 8313)
        SPELL_IMMOLATION_ZONE       = kSpellSlice.first + 22,   // KZ10: the zone's tick on ranged and healers (resolve)
        SPELL_SIPHONED_SOUL_MARK    = kSpellSlice.first + 23,   // KZ14: the 15 min mark on release
        SPELL_SIPHONED_SOUL         = kSpellSlice.first + 24,   // KZ14: -50% damage done, 30 s
        SPELL_MARK_CARRIER_BURST    = kSpellSlice.first + 25,   // KZ5: the carrier's own 25%
        SPELL_IMMOLATION_BURN       = kSpellSlice.first + 26,   // KZ10: the tick on melee and tanks inside (script)
        SPELL_FEL_RIFT_GROUND       = kSpellSlice.first + 27,   // KZ9: the fel flame ring on the rift (SV 90855)
        SPELL_SOUL_STREAK           = kSpellSlice.first + 28,   // KZ2: the soul's streak to him (SV 9253)
        SPELL_SOUL_RELEASE          = kSpellSlice.first + 29,   // KZ11: the shade's flash as it reaches him (SV 4490)
        // kSpellSlice.first + 30 .. kSpellSlice.last (215320-215369): spare
    };
    std::uint32_t constexpr kSpellCount = 30;
    static_assert(kSpellSlice.Contains(SPELL_SUPREME_MODE) && kSpellSlice.Contains(SPELL_SOUL_RELEASE),
        "Kazzak's spells sit in the slice");
    static_assert(SPELL_SOUL_RELEASE == kSpellSlice.first + kSpellCount - 1, "kSpellCount counts every spell");

    // Stock spells cast unchanged (section 3.5 rule 15: never edited). Cleave is shared with Doom Lord Kazzak 18728.
    std::uint32_t constexpr SPELL_STOCK_CLEAVE = 31779;

    // His units (WorldBossesRework.h kCreaturesKazzak 301315-301334; HANDOFF section 3.3).
    enum KazzakCreatures : std::uint32_t
    {
        NPC_HARVESTED_SOUL          = 301315,   // KZ11: a harvested soul's shade (stock wisp x2.0)
        NPC_DEATH_SHADE             = 301316,   // KZ2: a dead player's shade (the same wisp x1.5)
        NPC_KAZZAK_INFERNAL         = 301317,   // KZ10: the landed infernal (CDI 7029)
        NPC_FEL_RIFT                = 301318,   // KZ9: the rift's stalker (CDI 11686 at 0.35; also the ground disc)
    };
    static_assert(WorldBossesRework::kCreaturesKazzak.Contains(NPC_HARVESTED_SOUL)
        && WorldBossesRework::kCreaturesKazzak.Contains(NPC_FEL_RIFT), "Kazzak's units sit in his slice");

    // Registry tags: the world-bosses-shapes drill's Kazzak block (mod-boss-mechanics src/WorldBossesDrillTags.h,
    // kWbTagMarkOfKazzak 50, kWbTagBrand 51, kWbTagFelRift 52, kWbTagImmolation 53; change both together, LESSONS U10:
    // modules/mod-dpssim tools/test_mechanics_sweep.py fails on a live tag with no bar).
    enum KazzakTags : std::uint32_t
    {
        TAG_MARK_OF_KAZZAK  = 50,   // KZ5: RunOut(10) on each carrier, never a tank
        TAG_BRAND           = 51,   // KZ6: one Soak per bearer, 8 yd, need 4, exclusive claims
        TAG_FEL_RIFT        = 52,   // KZ9: an infernal's landing, Circle(point, 8)
        TAG_IMMOLATION      = 53,   // KZ10: 8 yd on each infernal, ranged and healers only (section 7 #11 A)
    };

    // creature_text 12397: groups 0-7 are stock and untouched; 8-13 are the W2 rev's (section 3.5 rule 30). Emotes are
    // type 41 with TextRange 2 (section 7 #27 A).
    enum KazzakTexts : std::uint8_t
    {
        SAY_RESPAWN         = 0,    // stock (the intro on respawn)
        SAY_AGGRO           = 1,    // stock, two lines
        EMOTE_FRENZY        = 3,    // stock "%s goes into a frenzy!"
        SAY_EVADE           = 5,    // stock
        SAY_DEATH           = 6,    // stock
        EMOTE_SOUL_HARVEST  = 8,    // new raid emote: "%s tears the souls from the living!"
        EMOTE_MARKS         = 9,    // new raid emote: "%s brands the unworthy!"
        SAY_CLOCK_ZERO      = 10,   // new yell: "Your time is spent."
        SAY_SOUL_ARRIVES    = 11,   // stock line moved: "Kirel narak!" (broadcast 20081)
        SAY_RIFTS           = 12,   // stock line moved: "All life must be eradicated!" (broadcast 20079)
        SAY_PLAYER_KILL     = 13,   // stock line: "Contemptible wretch!" (broadcast 20082)
    };
    static_assert(EMOTE_SOUL_HARVEST == WorldBossesRework::kKazzak.firstNewTextGroup, "new text groups start at 8");

    // `.wbtest mech kazzak <mechanic>`: the AI's OnAction ids (far below WorldBossesRework::ACTION_PULL).
    enum KazzakActions : std::int32_t
    {
        ACTION_TEST_VOLLEY      = 1,
        ACTION_TEST_TWISTED     = 2,
        ACTION_TEST_MARKS       = 3,
        ACTION_TEST_HARVEST     = 4,
        ACTION_TEST_FRENZY      = 5,    // Frenzy and its rifts
        ACTION_TEST_RIFTS       = 6,    // the rifts alone
        ACTION_TEST_VOID_BOLT   = 7,
        ACTION_TEST_THUNDERCLAP = 8,
        ACTION_TEST_SOUL        = 9,    // one harvested shade now (on the GM's target's bearing)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning: every number of the build spec, named (rule 22). Percents are of the reference row (60h through BM's
    // entry key: 4,120 non-tank, 4,110 tank); heals and add health are flat (SPEC: they cost the same share at every
    // size).
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // KZ1 the Doom Clock (ruling 9: a hard 4 min; nothing gives time back).
        std::uint32_t constexpr kClockMs = 240000;
        std::uint32_t constexpr kClockVolleyEveryMs = 1000;
        float constexpr kClockVolleyPct = 30.f;
        // Bites (ruling 36): a soul that arrives 10 s, a failed mark 5 s.
        std::uint32_t constexpr kBiteSoulMs = 10000;
        std::uint32_t constexpr kBiteMarkMs = 5000;
        std::uint32_t constexpr kBiteBrandMs = 5000;

        // KZ2 Capture Soul (ruling 30: x4/3 of stock 70,000; ruling 43: a death is half a heal and a soul).
        std::uint32_t constexpr kCaptureSoulHeal = 95000;
        std::uint32_t constexpr kDeathSoulHeal = kCaptureSoulHeal / 2;
        float constexpr kDeathSoulYd = 50.f;

        // KZ3 the volley: 15% to everyone every 8 s, the first at 8 s. The bolts fly at this speed (yd/s), so every
        // bolt of a volley has landed kTwistedDelayMs later (60 yd / 40 = 1.5 s).
        std::uint32_t constexpr kVolleyFirstMs = 8000;
        std::uint32_t constexpr kVolleyEveryMs = 8000;
        float constexpr kVolleyPct = 15.f;
        float constexpr kVolleyMissileSpeed = 40.f;
        float constexpr kVolleyRangeYd = 100.f;

        // KZ4 Twisted Reflection (ruling 30: 33,000; section 7 #27 A: never the two tanks; only a hit above 0 after
        // absorbs heals). After every second volley, once its bolts have landed. Design batch 7 A: players with no
        // wave job (no Mark of Kazzak, no Brand, not inside a live Brand's share) first, since they can still avoid
        // healing him (PickTwisted).
        std::uint32_t constexpr kTwistedPerPlayers = 5;
        std::uint32_t constexpr kTwistedEveryNthVolley = 2;
        std::uint32_t constexpr kTwistedDelayMs = 1500;
        std::uint32_t constexpr kTwistedMs = 45000;
        std::uint32_t constexpr kTwistedHeal = 33000;

        // KZ5 / KZ6 the two marks (ruling 31): from 0:10 every 20 s, both sets at once, 8 s fuses.
        std::uint32_t constexpr kMarksFirstMs = 10000;
        std::uint32_t constexpr kMarksEveryMs = 20000;
        std::uint32_t constexpr kMarkFuseMs = 8000;
        // Mark of Kazzak (ruling 34; design batch 8 A): 1 per 5, never a tank (his victim or the off tank, who takes
        // him at the next Voidbound swap); carried out, 10 yd; the carrier 25%, the others
        // 50%; a 5% of max mana drain each second (flavor). The curse lasts one second past the fuse (rule 37): the
        // burst is the registry's resolve at 8 s, never the aura's expiry.
        std::uint32_t constexpr kMarkPerPlayers = 5;
        float constexpr kMarkYd = 10.f;
        float constexpr kMarkCarrierPct = 25.f;
        float constexpr kMarkOthersPct = 50.f;
        std::uint32_t constexpr kMarkManaPct = 5;
        std::uint32_t constexpr kMarkAuraMs = kMarkFuseMs + 1000;
        // Brand of the Legion (ruling 35): 1 per 10, tanks included; 200% split among everyone inside 8 yd, the bearer
        // included; fewer than four inside bites the clock; bursts 0.3 s apart. The glow outlasts the last burst at 40.
        std::uint32_t constexpr kBrandPerPlayers = 10;
        float constexpr kBrandYd = 8.f;
        float constexpr kBrandTotalPct = 200.f;
        std::uint32_t constexpr kBrandNeed = 4;
        // The registry Soak counts the others only: a bearer carries the Brand's glow, which no Brand lets in
        // (Eligibility::excludeAuras), so the bots send kBrandNeed - 1 others to each bearer and no bearer is ever
        // drawn into another Brand (STAGE-G1 Q1: one Soak per bearer, exclusive claims).
        std::uint32_t constexpr kBrandSoakCount = kBrandNeed - 1;
        // Bearers are drawn this far apart where the raid allows (two 8 yd shares and a 4 yd gap).
        float constexpr kBrandApartYd = 2.f * kBrandYd + 4.f;
        std::uint32_t constexpr kBrandStaggerMs = 300;
        std::uint32_t constexpr kBrandAuraMs = 10000;
        // The share's height band: a player on a ledge above the bearer is not "within 8 yd" (BM's default zTolerance).
        float constexpr kBrandZYd = 6.f;
        // KZ7 Legion's Scar (ruling 40): +1,000% damage taken from Brand of the Legion only, for 1 s.
        std::uint32_t constexpr kScarMs = 1000;
        std::uint32_t constexpr kScarMultiplier = 11;

        // KZ8 Frenzy (ruling 38): at 1:00, 2:00, 3:00, 10 s of +30% damage done and a volley every 2 s (section 7 #27
        // A: the KZ3 volley under +30%, five a Frenzy). His script hits ignore his modifiers, so the Frenzy volley's
        // percent carries the 30% itself.
        inline constexpr std::array<std::uint32_t, 3> kFrenzyAtMs{ { 60000, 120000, 180000 } };
        std::uint32_t constexpr kFrenzyMs = 10000;
        std::uint32_t constexpr kFrenzyVolleyEveryMs = 2000;
        std::uint32_t constexpr kFrenzyVolleys = 5;
        float constexpr kFrenzyDamagePct = 30.f;
        float constexpr kFrenzyVolleyPct = kVolleyPct * (100.f + kFrenzyDamagePct) / 100.f;

        // KZ9 the fel rifts (ruling 41): 1 per 10 as each Frenzy starts, 25 yd out on ground bearings (section 7 #18
        // A); the meteor 2.5 s before the landing; the landing 5 s after the rift: Circle 8 yd, 50%.
        std::uint32_t constexpr kRiftPerPlayers = 10;
        float constexpr kRiftYd = 25.f;
        // A rift that finds no ground at 25 yd tries this ring before it is skipped.
        float constexpr kRiftFallbackYd = 15.f;
        std::uint32_t constexpr kRiftLandMs = 5000;
        std::uint32_t constexpr kInfernoLeadMs = 2500;
        float constexpr kLandYd = 8.f;
        // Two rifts of a wave land at least this far apart (R-1 KZ m3: two 8 yd landings never overlap); each asked
        // bearing steps kRiftStepRad at a time, kRiftBearingTries bearings a ring, before the next ring.
        float constexpr kRiftApartYd = 2.f * kLandYd;
        float constexpr kRiftStepRad = WorldBossKit::kPi / 8.f;
        std::uint32_t constexpr kRiftBearingTries = 16;
        float constexpr kLandPct = 50.f;
        // The ground disc under each rift (the shipped Uldaman fire disc, a creature display): radius / 4.8 yd.
        std::uint32_t constexpr kRiftDiscDisplay = 90874;
        float constexpr kRiftDiscScale = kLandYd / 4.8f;
        // The stalkers outlive the landing by this much (the portal closes after the infernal is through).
        std::uint32_t constexpr kRiftLingerMs = 2000;

        // KZ10 the infernal (ruling 41): 100,000 flat, Immolation 10% every 2 s within 8 yd.
        std::uint32_t constexpr kInfernalHealth = 100000;
        float constexpr kImmolationYd = 8.f;
        float constexpr kImmolationPct = 10.f;
        std::uint32_t constexpr kImmolationTickMs = 2000;
        // The zone lasts as long as its infernal: this is only the registry's upper bound.
        std::uint32_t constexpr kImmolationZoneMs = 10 * 60 * 1000;

        // KZ11 Soul Harvest (ruling 42): at 0:30, 1:30, 2:30, 1 per 5, tanks included; a shade 30 yd out on a ground
        // bearing walks in over 12 s (2.5 yd/s: the creature's walk speed 1.0); 50,000 flat (a death shade too,
        // section 7 #27 A). A shade arrives when it is this close to his center.
        inline constexpr std::array<std::uint32_t, 3> kHarvestAtMs{ { 30000, 90000, 150000 } };
        std::uint32_t constexpr kHarvestPerPlayers = 5;
        float constexpr kShadeRingYd = 30.f;
        std::uint32_t constexpr kShadeWalkMs = 12000;
        float constexpr kShadeSpeedYdPerSec = kShadeRingYd * 1000.f / float(kShadeWalkMs);
        float constexpr kShadeArriveYd = 2.f;
        std::uint32_t constexpr kShadeHealth = 50000;
        std::uint32_t constexpr kDeathShadeHealth = 50000;
        // The walk is re-aimed at him this often (he moves; a stun or root ends a leg).
        std::uint32_t constexpr kShadeLegMs = 1000;
        float constexpr kShadeScale = 2.0f;
        float constexpr kDeathShadeScale = 1.5f;

        // KZ12 Void Bolt (ruling 38): every 16 s, a 1.5 s cast on the current tank, 60% of the tank row; Voidbound
        // +50% Shadow taken for 20 s (STAGE-G1 Q2 open with the user: the spec value is built).
        std::uint32_t constexpr kVoidBoltFirstMs = 12000;
        std::uint32_t constexpr kVoidBoltEveryMs = 16000;
        std::uint32_t constexpr kVoidBoltCastMs = 1500;
        float constexpr kVoidBoltTankPct = 60.f;
        std::uint32_t constexpr kVoidboundMs = 20000;
        std::uint32_t constexpr kVoidboundTakenPct = 50;
        // A refused cast (moving, silenced by nothing he is immune to) retries this soon (rule 14).
        std::uint32_t constexpr kVoidBoltRetryMs = 1000;
        // Design batch 9 A: a bolt on a tank still Voidbound (a missed swap: 60% x 1.5) is capped at this percent of
        // the tank's max health (ruling 5's ceiling for one failure).
        std::uint32_t constexpr kMissedSwapCapPct = 75;

        // KZ13 Thunderclap (ruling 39): every 10 to 14 s, 15% within 20 yd, attack speed -30% for 10 s, not Magic.
        std::uint32_t constexpr kThunderclapFirstMs = 14000;
        std::uint32_t constexpr kThunderclapMinMs = 10000;
        std::uint32_t constexpr kThunderclapMaxMs = 14000;
        float constexpr kThunderclapYd = 20.f;
        float constexpr kThunderclapPct = 15.f;
        std::uint32_t constexpr kThunderclapSlowPct = 30;
        std::uint32_t constexpr kThunderclapSlowMs = 10000;

        // KZ15 Cleave: stock 31779 every 8 to 12 s.
        std::uint32_t constexpr kCleaveFirstMs = 7000;
        std::uint32_t constexpr kCleaveMinMs = 8000;
        std::uint32_t constexpr kCleaveMaxMs = 12000;

        // KZ14 Siphoned Soul (ruling 28): -50% damage done for 30 s.
        std::uint32_t constexpr kSiphonedMs = 30000;
        std::uint32_t constexpr kSiphonedDonePct = 50;

        // "Contemptible wretch!" at most this often (a wipe would otherwise yell once per death).
        std::uint32_t constexpr kKillYellCooldownMs = 10000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KZ1 The Doom Clock: a deadline on the fight clock. Bites pull it in; nothing pushes it back (ruling 9). The test
    // command may set the time left (`.wbtest clock`), which is the one way to raise it.
    // ----------------------------------------------------------------------------------------------------------------
    struct DoomClock
    {
        std::uint32_t deadlineMs = Tune::kClockMs;      // fight ms at which the clock reads zero
        std::uint32_t bittenMs = 0;                     // the sum of every bite
        std::uint32_t bites = 0;
        // The time left at the last update, bite or set (R-1 KZ m5: the fight-end summary reads it; the fight clock
        // reads 0 once the fight has ended).
        std::uint32_t lastLeftMs = Tune::kClockMs;

        std::uint32_t LeftAt(std::uint32_t nowMs) const { return deadlineMs > nowMs ? deadlineMs - nowMs : 0; }
        bool ZeroAt(std::uint32_t nowMs) const { return LeftAt(nowMs) == 0; }

        // Takes `ms` off what is left (never below zero); returns the time left after it.
        std::uint32_t Bite(std::uint32_t nowMs, std::uint32_t ms)
        {
            std::uint32_t const left = LeftAt(nowMs);
            std::uint32_t const take = std::min(left, ms);
            deadlineMs -= take;
            bittenMs += take;
            ++bites;
            return Note(nowMs);
        }

        void SetLeft(std::uint32_t nowMs, std::uint32_t leftMs)
        {
            deadlineMs = nowMs + leftMs;
            Note(nowMs);
        }

        // Records the time left now (every fight update); returns it.
        std::uint32_t Note(std::uint32_t nowMs)
        {
            lastLeftMs = LeftAt(nowMs);
            return lastLeftMs;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The beat (fight ms from the pull)
    // ----------------------------------------------------------------------------------------------------------------

    // The k-th beat volley (k from 1) and whether Twisted Reflection follows it (every second volley: 16 s, 32 s ...).
    constexpr std::uint32_t BeatVolleyAt(std::uint32_t k)
    {
        return Tune::kVolleyFirstMs + (k - 1) * Tune::kVolleyEveryMs;
    }

    constexpr bool TwistedAfterVolley(std::uint32_t k)
    {
        return k > 0 && k % Tune::kTwistedEveryNthVolley == 0;
    }

    // The Frenzy window that holds `ms` (index 0-2), or -1.
    constexpr int FrenzyAt(std::uint32_t ms)
    {
        for (std::size_t i = 0; i < Tune::kFrenzyAtMs.size(); ++i)
            if (ms >= Tune::kFrenzyAtMs[i] && ms < Tune::kFrenzyAtMs[i] + Tune::kFrenzyMs)
                return int(i);
        return -1;
    }

    // The i-th Frenzy's volleys (j from 1 to 5): 2 s apart from its start, the last at its end.
    constexpr std::uint32_t FrenzyVolleyAt(std::size_t frenzy, std::uint32_t j)
    {
        return Tune::kFrenzyAtMs[frenzy] + j * Tune::kFrenzyVolleyEveryMs;
    }

    // A beat volley that falls on a Frenzy volley's second is that volley (one cast, at the Frenzy percent): the beat
    // keeps its count for Twisted Reflection.
    constexpr bool BeatMergesIntoFrenzy(std::uint32_t beatMs)
    {
        for (std::size_t i = 0; i < Tune::kFrenzyAtMs.size(); ++i)
            for (std::uint32_t j = 1; j <= Tune::kFrenzyVolleys; ++j)
                if (FrenzyVolleyAt(i, j) == beatMs)
                    return true;
        return false;
    }

    // Every volley (beat and Frenzy, merged) up to `untilMs`, ascending.
    inline std::vector<std::uint32_t> VolleyTimes(std::uint32_t untilMs)
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t k = 1; BeatVolleyAt(k) <= untilMs; ++k)
            out.push_back(BeatVolleyAt(k));
        for (std::size_t i = 0; i < Tune::kFrenzyAtMs.size(); ++i)
            for (std::uint32_t j = 1; j <= Tune::kFrenzyVolleys; ++j)
                if (FrenzyVolleyAt(i, j) <= untilMs)
                    out.push_back(FrenzyVolleyAt(i, j));
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }

    // The n-th mark wave (n from 1): 0:10, 0:30, 0:50 ...
    constexpr std::uint32_t MarkWaveAt(std::uint32_t n)
    {
        return Tune::kMarksFirstMs + (n - 1) * Tune::kMarksEveryMs;
    }

    // The i-th Brand of a wave (i from 0) bursts this long after the wave: the fuse, then 0.3 s apart (the Mark of
    // Kazzak bursts with the first).
    constexpr std::uint32_t BrandBurstDelay(std::uint32_t i)
    {
        return Tune::kMarkFuseMs + i * Tune::kBrandStaggerMs;
    }

    // The smallest distance (ms) from `atMs` to any volley in `volleys`.
    inline std::uint32_t GapToVolley(std::uint32_t atMs, std::vector<std::uint32_t> const& volleys)
    {
        std::uint32_t best = 0xFFFFFFFFu;
        for (std::uint32_t v : volleys)
            best = std::min(best, v > atMs ? v - atMs : atMs - v);
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks (section 3.5 rules 12, 16, 35; RB-36: the pick set is this one function, the hit set the registry's)
    // ----------------------------------------------------------------------------------------------------------------

    struct Candidate
    {
        Key key = 0;
        bool currentTank = false;   // his victim
        bool tankSpec = false;      // a tank by spec (the other tank)
        bool twisted = false;       // carries Twisted Reflection
        bool busy = false;          // a wave job: carries Mark of Kazzak or a Brand, or stands in a live Brand's share
        float x = 0.f;              // where the player stands at the pick (the Brands' spread)
        float y = 0.f;
    };

    inline bool IsTank(Candidate const& c)
    {
        return c.currentTank || c.tankSpec;
    }

    // `count` distinct keys drawn from the candidates passing `allow`, tier by tier: `tierOf(c)` in [0, tiers), tier 0
    // first; a later tier fills in only when the earlier ones run out. `rand(n)` returns [0, n).
    template <typename Allow, typename TierOf, typename Rand>
    std::vector<Key> DrawTiered(std::vector<Candidate> const& candidates, std::uint32_t count, Allow&& allow,
        TierOf&& tierOf, std::uint32_t tiers, Rand&& rand)
    {
        std::vector<Key> out;
        for (std::uint32_t tier = 0; tier < tiers && out.size() < count; ++tier)
        {
            std::vector<Key> pool;
            for (Candidate const& c : candidates)
                if (allow(c) && std::uint32_t(tierOf(c)) == tier
                    && std::find(out.begin(), out.end(), c.key) == out.end())
                    pool.push_back(c.key);
            while (out.size() < count && !pool.empty())
            {
                std::size_t const i = std::size_t(rand(std::uint32_t(pool.size()))) % pool.size();
                out.push_back(pool[i]);
                pool.erase(pool.begin() + std::ptrdiff_t(i));
            }
        }
        return out;
    }

    // `count` distinct keys drawn from the candidates passing `allow`, preferring those passing `prefer` (the rest fill
    // in only when the preferred run out).
    template <typename Allow, typename Prefer, typename Rand>
    std::vector<Key> DrawDistinct(std::vector<Candidate> const& candidates, std::uint32_t count, Allow&& allow,
        Prefer&& prefer, Rand&& rand)
    {
        return DrawTiered(candidates, count, allow, [&prefer](Candidate const& c) { return prefer(c) ? 0u : 1u; }, 2,
            rand);
    }

    // KZ4's preference tier (design batch 7 A, R-1 KZ M1): 0 no wave job and no Twisted Reflection; 1 no wave job but
    // already bearing it (a refresh: no new player heals him); 2 a wave job (a Mark carrier, a Brand bearer or sharer
    // cannot avoid a hit, so a bearer among them heals him through no mistake) without it; 3 a wave job and bearing it.
    inline std::uint32_t TwistedTier(Candidate const& c)
    {
        return (c.busy ? 2u : 0u) + (c.twisted ? 1u : 0u);
    }

    // KZ4: never a tank (section 7 #27 A: both tanks); players with no wave job first, then those already bearing it,
    // then the busy ones (the fallback the caller logs).
    template <typename Rand>
    std::vector<Key> PickTwisted(std::vector<Candidate> const& candidates, std::uint32_t count, Rand&& rand)
    {
        return DrawTiered(candidates, count, [](Candidate const& c) { return !IsTank(c); }, TwistedTier, 4, rand);
    }

    struct MarkWave
    {
        std::vector<Key> brands;    // KZ6 bearers
        std::vector<Key> marks;     // KZ5 carriers
    };

    // KZ6: the Brand bearers, tanks included, one at a time: each prefers a player standing at least kBrandApartYd
    // from every bearer already drawn (each Brand needs its own group: two shares that touch kill through the Scar),
    // then a player without Twisted Reflection. The tiers fall back in that order, so a raid bunched on one spot still
    // gets its Brands.
    template <typename Rand>
    std::vector<Key> PickBrandBearers(std::vector<Candidate> const& candidates, std::uint32_t count, Rand&& rand)
    {
        std::vector<Candidate const*> picked;
        auto const apart = [&picked](Candidate const& c)
        {
            for (Candidate const* p : picked)
                if (std::hypot(c.x - p->x, c.y - p->y) < Tune::kBrandApartYd)
                    return false;
            return true;
        };
        auto const isPicked = [&picked](Candidate const& c)
        {
            return std::find(picked.begin(), picked.end(), &c) != picked.end();
        };
        while (picked.size() < count)
        {
            bool found = false;
            for (int tier = 0; tier < 4 && !found; ++tier)
            {
                std::vector<Candidate const*> pool;
                for (Candidate const& c : candidates)
                    if (!isPicked(c) && (tier >= 2 || apart(c)) && (tier % 2 == 1 || !c.twisted))
                        pool.push_back(&c);
                if (pool.empty())
                    continue;
                picked.push_back(pool[std::size_t(rand(std::uint32_t(pool.size()))) % pool.size()]);
                found = true;
            }
            if (!found)
                break;
        }
        std::vector<Key> out;
        for (Candidate const* c : picked)
            out.push_back(c->key);
        return out;
    }

    // KZ5 / KZ6: the Brands first (PickBrandBearers), then the Marks (never a tank: design batch 8 A, the off tank
    // takes him at the next Voidbound swap and would drag him to the carrier; never a Brand bearer of the same wave:
    // "never the same player twice"; players without Twisted Reflection first: a bearer hit by a burst heals him).
    template <typename Rand>
    MarkWave PickMarkWave(std::vector<Candidate> const& candidates, std::uint32_t brands, std::uint32_t marks,
        Rand&& rand)
    {
        MarkWave wave;
        wave.brands = PickBrandBearers(candidates, brands, rand);
        wave.marks = DrawDistinct(candidates, marks, [&wave](Candidate const& c)
        {
            return !IsTank(c) && std::find(wave.brands.begin(), wave.brands.end(), c.key) == wave.brands.end();
        }, [](Candidate const& c) { return !c.twisted; }, rand);
        return wave;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KZ6 / KZ7 the split and the Scar
    // ----------------------------------------------------------------------------------------------------------------

    // One share of a Brand: the 200% split evenly among everyone inside (DungeonKit::SplitShares in the engine), times
    // eleven on a player still carrying Legion's Scar from a Brand less than 1 s ago (ruling 40: Brand damage only).
    constexpr std::uint32_t BrandHit(std::uint32_t share, bool scarred)
    {
        return scarred ? share * Tune::kScarMultiplier : share;
    }

    // Fewer than four inside (the bearer counted): the burst bites the clock.
    constexpr bool BrandShort(std::uint32_t inside)
    {
        return inside < Tune::kBrandNeed;
    }

    // R-1 KZ m2: a Brand whose bearer is dead, released or gone at the burst fizzles: no share, no Scar, no bite (the
    // death already healed him and left a shade).
    constexpr bool BrandFizzles(bool bearerPresent, bool bearerAlive)
    {
        return !bearerPresent || !bearerAlive;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KZ12 Void Bolt on a tank still Voidbound (design batch 9 A)
    // ----------------------------------------------------------------------------------------------------------------

    // The bolt's hit (after Voidbound's +50%, before resists and absorbs), capped at Tune::kMissedSwapCapPct of the
    // tank's max health when the tank was still Voidbound (a missed swap); a bolt on a fresh tank is never touched.
    constexpr std::uint32_t VoidBoltHit(std::uint32_t damage, std::uint32_t maxHealth, bool voidbound)
    {
        if (!voidbound)
            return damage;
        std::uint64_t const cap = std::uint64_t(maxHealth) * Tune::kMissedSwapCapPct / 100;
        return std::uint32_t(std::min<std::uint64_t>(damage, cap));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KZ4 / KZ2 heals
    // ----------------------------------------------------------------------------------------------------------------

    // Section 7 #27 A: only damage above 0 after absorbs heals him (a fully absorbed hit heals nothing).
    constexpr std::uint32_t TwistedHealFor(std::uint32_t damageAfterAbsorbs)
    {
        return damageAfterAbsorbs ? Tune::kTwistedHeal : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KZ9 / KZ11 bearings (the ground rule's asked bearing; WorldBossKit::RingSpot steps 45 degrees from it)
    // ----------------------------------------------------------------------------------------------------------------

    // `count` rifts spread evenly round him from `start` (radians, frame bearing), so two never ask the same bearing.
    inline std::vector<float> RiftBearings(std::uint32_t count, float start)
    {
        std::vector<float> out;
        if (!count)
            return out;
        float const twoPi = 2.f * float(DungeonKit::kPi);
        for (std::uint32_t i = 0; i < count; ++i)
        {
            float b = std::fmod(start + twoPi * float(i) / float(count), twoPi);
            out.push_back(b < 0.f ? b + twoPi : b);
        }
        return out;
    }

    struct RiftSpot
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float ringYd = 0.f;         // Tune::kRiftYd, or the fallback ring
        std::uint32_t tries = 0;    // bearings looked at, this one included
    };

    // Places a wave's rifts (R-1 KZ m3). For each asked bearing: the 25 yd ring, then the 15 yd ring; on each, the
    // asked bearing, then +22.5, -22.5, +45 ... degrees (WorldBossKit::BearingAt), taking the first spot that passes
    // the ground rule (`pick(ringYd, bearing)` returns std::optional<RiftSpot> with x, y, z set, nullopt when the cell
    // fails) and lies at least Tune::kRiftApartYd from every rift already placed in this wave. nullopt: skipped.
    template <typename Pick>
    std::vector<std::optional<RiftSpot>> PlaceRifts(std::vector<float> const& asked, Pick&& pick)
    {
        std::vector<std::optional<RiftSpot>> out;
        std::vector<RiftSpot> placed;
        auto const clear = [&placed](RiftSpot const& s)
        {
            for (RiftSpot const& p : placed)
                if (std::hypot(s.x - p.x, s.y - p.y) < Tune::kRiftApartYd)
                    return false;
            return true;
        };
        for (float bearing : asked)
        {
            std::optional<RiftSpot> got;
            std::uint32_t tries = 0;
            for (float ring : { Tune::kRiftYd, Tune::kRiftFallbackYd })
            {
                for (std::uint32_t i = 0; i < Tune::kRiftBearingTries && !got; ++i)
                {
                    ++tries;
                    std::optional<RiftSpot> s = pick(ring, WorldBossKit::BearingAt(bearing, i, Tune::kRiftStepRad));
                    if (s && clear(*s))
                    {
                        s->ringYd = ring;
                        s->tries = tries;
                        got = s;
                    }
                }
                if (got)
                    break;
            }
            if (got)
                placed.push_back(*got);
            out.push_back(got);
        }
        return out;
    }

    // How long a shade takes from `fromYd` to arrival at the creature walk speed of Tune::kShadeSpeedYdPerSec.
    constexpr std::uint32_t ShadeWalkMs(float fromYd)
    {
        return fromYd <= Tune::kShadeArriveYd ? 0
            : std::uint32_t((fromYd - Tune::kShadeArriveYd) / Tune::kShadeSpeedYdPerSec * 1000.f);
    }
}

#endif
