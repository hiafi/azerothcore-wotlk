/*
 * mod-dungeon-bosses, Sunken Temple D6: the Shade of Eranikus (5709), pure half (no engine headers;
 * tests/sunk_shade_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md (S:1304-1546, Build spec 1516),
 * handoff section 3.5 D6 digest, 3.6, 3.8, 3.9, 3.11 and section 10. The engine half is
 * boss_shade_of_eranikus_rework.cpp; the hard mode's hooks are ShadeFight.h (D6H fills the package).
 *
 *   Spells    the WP's ids, inside kSpellsShade (224060-224159), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/shade_of_eranikus.py (lib/test_sunk_shade_of_eranikus.py pins both lists)
 *   Tags      inside kDrillTagsShade (1510-1529): 1510-1518 G1's numbers for the same mechanics (G1-TAGS-READY, drill
 *             row 6), 1519-1522 this WP's own live-only tags
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the timetable (one 30 s cycle and his own sleeps on a 45 s clock), the Roar skip, the cloud sets, the
 *             Restless growth, the personal Nightmare's health, the Soak counts, the sleeper's hit, the rule 20 budget
 *
 *   Creatures kCreaturesShade 302160-302174: 302160 Lumbering Dreamwalker, 302161 Nightmare Whelp (heroic), 302162
 *             Nightmare (heroic, a sleeper's own), 302163 the cloud's look carrier; 302164-302174 spare
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(kSlot) (ShadeArena, 82 x 82).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_OF_ERANIKUS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_OF_ERANIKUS_LOGIC_H

#include "SunkenTempleRework.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace ShadeOfEranikus
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsShade;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsShade;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesShade;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_SHADE;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_SHADE_OF_ERANIKUS;
    inline constexpr char kKey[] = "shade";                 // the log key and `.dbtest sunk shade`

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (shade_of_eranikus.py declares the same ids)
    // ----------------------------------------------------------------------------------------------------------------
    enum ShadeOfEranikusSpells : std::uint32_t
    {
        SPELL_SH_CLOUD_LOOK         = kSpellSlice.first + 0,    // SH1 the cloud's lasting look on its carrier (94212)
        SPELL_SH_SLEEP              = kSpellSlice.first + 1,    // SH1 asleep 2 s: a sleep stun, 90% less damage taken
        SPELL_SH_RESTLESS           = kSpellSlice.first + 2,    // SH1 Restless (cannot sleep; bars the Soak's claim)
        SPELL_SH_RESTLESS_HIT       = kSpellSlice.first + 3,    // SH1 5% a second in a cloud while Restless (resolve)
        SPELL_SH_NIGHTMARE_BAR      = kSpellSlice.first + 4,    // SH2 the 4 s bar (must land: InterruptFlags 0)
        SPELL_SH_NIGHTMARE          = kSpellSlice.first + 5,    // SH2 Waking Nightmare's hit (resolve copy, Shadow)
        SPELL_SH_ROAR_BAR           = kSpellSlice.first + 6,    // SH3 Bellowing Roar, the 3 s kickable bar
        SPELL_SH_ROAR               = kSpellSlice.first + 7,    // SH3 the Roar's hit (resolve copy)
        SPELL_SH_ROAR_FEAR          = kSpellSlice.first + 8,    // SH3 the 2 s fear (registry rider)
        SPELL_SH_BREATH_LOOK        = kSpellSlice.first + 9,    // SH4 Corrosive Breath's look at the warning (2619)
        SPELL_SH_BREATH             = kSpellSlice.first + 10,   // SH4 the Breath's hit (resolve copy, Nature)
        SPELL_SH_CORROSION          = kSpellSlice.first + 11,   // SH4 the tank's armor cut (a third, 12 s)
        SPELL_SH_SWEEP_LOOK         = kSpellSlice.first + 12,   // SH4 Tail Sweep's look at the resolve (94215)
        SPELL_SH_SWEEP              = kSpellSlice.first + 13,   // SH4 the Sweep's hit (resolve copy)
        SPELL_SH_POISON             = kSpellSlice.first + 14,   // SH5 Lethargic Poison (Poison: 4% / 3 s, costs x2)
        SPELL_SH_POISON_IMPACT      = kSpellSlice.first + 15,   // SH5 the impact on a poisoned player (5100)
        SPELL_SH_DREAMER_SLEEPS     = kSpellSlice.first + 16,   // SH6 his 10 s sleep's look (the Zzz, 94216)
        SPELL_SH_PULSE              = kSpellSlice.first + 17,   // SH6 the Dreamwalker's pulse (resolve copy, Nature)
        SPELL_SH_DREAM_RETURNS      = kSpellSlice.first + 18,   // SH6 his 5% heal from a Dreamwalker taken back
        SPELL_SH_SLEPT              = kSpellSlice.first + 19,   // SH7 heroic: times slept (stacks; the Soak's order)
    };
    inline constexpr std::uint32_t kSpellsUsed = 20;
    static_assert(SPELL_SH_SLEPT == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");
    static_assert(SPELL_SH_SLEPT <= kSpellSlice.last, "the spells stay inside the slice");

    // Stock spells cast as they are (never redeclared; the stock SmartAI's reset rows 0 and 1, the rev drops them):
    // the Shade's translucent look and Thrash (approved: kept, S:1324).
    inline constexpr std::uint32_t SPELL_STOCK_PASSIVE_VISUAL = 12535;
    inline constexpr std::uint32_t SPELL_STOCK_THRASH = 8876;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum ShadeOfEranikusCreatures : std::uint32_t
    {
        NPC_SH_DREAMWALKER  = kCreatureSlice.first + 0,     // 302160 npc_lumbering_dreamwalker_rework (CDI 196)
        NPC_SH_WHELP        = kCreatureSlice.first + 1,     // 302161 npc_shade_nightmare_whelp_rework (heroic)
        NPC_SH_NIGHTMARE    = kCreatureSlice.first + 2,     // 302162 npc_shade_personal_nightmare_rework (heroic)
        NPC_SH_CLOUD        = kCreatureSlice.first + 3,     // 302163 the cloud's look carrier (a kit helper)
    };
    static_assert(NPC_SH_CLOUD <= kCreatureSlice.last, "the creatures stay inside the slice");

    // Only the combat adds join his fight (BossAI::JustSummoned zones every summon in while he is engaged): the cloud's
    // look carrier is a scriptless helper (the Vyletongue R-1-A M1 lesson).
    constexpr bool JoinsHisFight(std::uint32_t entry)
    {
        return entry == NPC_SH_DREAMWALKER || entry == NPC_SH_WHELP || entry == NPC_SH_NIGHTMARE;
    }

    // The looks (V's _visuals.py SH_*); the DT file wears them (lib/test_sunk_shade_of_eranikus.py pins both lists).
    namespace Visuals
    {
        inline constexpr std::uint32_t SH_CLOUD = 94212;                // Dream Cloud State, 5 yd
        inline constexpr std::uint32_t SH_NIGHTMARE = 94214;            // Waking Nightmare (SV 336's cast kit, red)
        inline constexpr std::uint32_t SH_ROAR = 4939;                  // Bellowing Roar: anim 74 and a shake
        inline constexpr std::uint32_t SH_TAIL_SWEEP = 94215;           // Tail Sweep dust
        inline constexpr std::uint32_t SH_SLEEP = 94216;                // the Zzz State
        inline constexpr std::uint32_t SH_CORROSIVE_BREATH = 2619;      // Acid Breath 12884's
        inline constexpr std::uint32_t SH_POISON_TINT = 90812;          // the Jade green tint State
        inline constexpr std::uint32_t SH_POISON_IMPACT = 5100;         // Poison_Impact_Chest
        inline constexpr std::uint32_t SH_DREAMWALKER_CDI = 196;        // DragonSpawn blue (not Wanderer 181)
        inline constexpr std::uint32_t SH_PERSONAL_NIGHTMARE_CDI = 10553;   // Nightmare Phantasm
        inline constexpr std::uint32_t SH_BROOD_CDI = 621;              // Nightmare Whelp
    }

    // creature_text groups of 5709 (the SQL rev rev_shade_of_eranikus_sunken_temple.sql; group 0 is the stock pull
    // yell, kept). D6 owns groups 0-9, D6H 10 and up (D6-SHADEFIGHT-READY).
    enum ShadeOfEranikusTexts : std::uint8_t
    {
        YELL_SH_AGGRO           = 0,    // stock: "This evil cannot be allowed to enter this world! Come my children!"
        EMOTE_SH_NIGHTMARE      = 1,
        YELL_SH_NIGHTMARE       = 2,
        EMOTE_SH_SLEEPS         = 3,
        YELL_SH_DREAM_RETURNS   = 4,
        EMOTE_SH_SLEEPER_WAKES  = 5,    // heroic: names the sleeper ($n)
        SAY_SH_DEATH            = 6,
    };
    inline constexpr std::uint8_t kTextGroupLastD6 = 9;

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (drill row 6; G1-TAGS-READY: 1510-1518 G1's numbers, 1519-1529 the WP's own)
    // ----------------------------------------------------------------------------------------------------------------
    enum ShadeOfEranikusTags : std::uint32_t
    {
        TAG_SH_CLOUD            = kTagBlock.first + 0,  // 1510 the clouds (PuddleSpec tag); the Restless tick
        TAG_SH_NIGHTMARE_SOAK   = kTagBlock.first + 1,  // 1511 a cloud's Soak in the Nightmare's last 2 s, group
        TAG_SH_ROAR             = kTagBlock.first + 2,  // 1512 Bellowing Roar not kicked (its hit), group
        TAG_SH_BREATH           = kTagBlock.first + 3,  // 1513 Corrosive Breath (Frontal), gated
        TAG_SH_SWEEP            = kTagBlock.first + 4,  // 1514 Tail Sweep (rear cone, 10 yd throw), gated
        TAG_SH_DREAMWALKER      = kTagBlock.first + 5,  // 1515 the Dreamwalker standing at the wake (log), group
        TAG_SH_WHELP            = kTagBlock.first + 6,  // 1516 heroic: a whelp woke a sleeper (log), group
        TAG_SH_NIGHTMARE_ADD    = kTagBlock.first + 7,  // 1517 heroic: a personal Nightmare caught its sleeper (log)
        TAG_SH_LIVE             = kTagBlock.first + 8,  // 1518 Lethargic Poison, Sleep, Restless (log)
        TAG_SH_NIGHTMARE        = kTagBlock.first + 9,  // 1519 Waking Nightmare's hit (RegistryHit), live-only
        TAG_SH_ROAR_BAR         = kTagBlock.first + 10, // 1520 the Roar bar's BarLatch id, live-only
        TAG_SH_NIGHTMARE_BAR    = kTagBlock.first + 11, // 1521 the Nightmare bar's BarLatch id, live-only
        TAG_SH_PULSE            = kTagBlock.first + 12, // 1522 the Dreamwalker's pulse (RegistryHit), live-only
    };
    static_assert(TAG_SH_PULSE <= kTagBlock.last, "the tags stay inside the block");

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kShade;

        // The fight's tick (the PuddleField's poll and tick: msInside moves in 250 ms steps).
        inline constexpr std::uint32_t kTickMs = 250;
        // The 30 s cycle that ends in Waking Nightmare (S:1340).
        inline constexpr std::uint32_t kCycleMs = 30000;

        // SH1 Deep Slumber cloud
        inline constexpr float kCloudRadiusYd = 5.f;
        inline constexpr std::uint32_t kCloudArmMs = 2000;          // the warning
        inline constexpr std::uint32_t kCloudLifeMs = 30000;        // after arming (hard mode 20 s: D6H's setter)
        inline constexpr std::uint32_t kCloudFirstMs = 2000;        // normal: under a random player, every 8 s
        inline constexpr std::uint32_t kCloudEveryMs = 8000;
        inline constexpr std::uint32_t kCloudLookLingerMs = 500;    // the look carrier outlives its cloud by this
        // Heroic: a set 15 s before each Nightmare, five, four, three, two, one, then none (S:1374); near the group:
        // floor spots 6-14 yd from the group's center, 11 yd apart, 6 yd off every player (no cloud arms on one).
        inline constexpr std::uint32_t kSetLeadMs = 15000;
        inline constexpr std::uint32_t kSetFirstSize = 5;
        inline constexpr float kSetMinYd = 6.f;
        inline constexpr float kSetMaxYd = 14.f;
        inline constexpr float kSetApartYd = 11.f;
        inline constexpr float kSetOffPlayersYd = 6.f;
        inline constexpr float kSetOffBossYd = 8.f;                 // out of his melee and his front and back

        // The sleep (stepping into a cloud; a heroic cloud takes one sleeper)
        inline constexpr std::uint32_t kSleepMs = 2000;
        // Playtest 2026-12-30: a cloud entered during the Nightmare's bar holds its sleeper this long past the landing.
        inline constexpr std::uint32_t kSleepPastLandingMs = 500;
        inline constexpr float kSleepTakenReductionPct = 90.f;      // SPELL_SH_SLEEP's MOD_DAMAGE_PERCENT_TAKEN -90
        // Restless: 10 s; heroic 5 s longer for every earlier sleep (S:1376), uncapped by design: 120 s is the
        // technical ceiling, logged once a pull when it binds (rule 48, RB-121).
        inline constexpr std::uint32_t kRestlessMs = 10000;
        inline constexpr NH<std::uint32_t> kRestlessGrowMs{ 0, 5000 };
        inline constexpr std::uint32_t kRestlessCeilingMs = 120000;
        inline constexpr float kRestlessTickPct = 5.f;              // each whole second in a cloud while Restless

        // SH2 Waking Nightmare: cast at 22 s of the cycle, lands at 26 (26, 56, 86 ...)
        inline constexpr std::uint32_t kNightmareCastAtMs = 22000;
        inline constexpr std::uint32_t kNightmareCastMs = 4000;
        inline constexpr NH<float> kNightmarePct{ 75.f, 120.f };
        inline constexpr float kNightmareAsleepPct = 7.f;           // what a sleeper takes (both difficulties)
        // BM-MA1's claim window: a bot claimer steps in to arrive 1.5 s before the landing (asleep within the next
        // 250 ms poll, so the 2 s sleep covers the landing) and leaves 0.1 s after it.
        inline constexpr std::uint32_t kNightmareLeadMs = 1500;
        inline constexpr std::uint32_t kNightmareStayMs = 100;
        inline constexpr float kNightmareSoakRadiusYd = 4.f;        // inside the 5 yd cloud by a yard
        inline constexpr std::uint32_t kCloudAliveMarginMs = 250;   // a Soak only on a cloud alive past the landing

        // SH3 Bellowing Roar: at 12 s of the cycle, a 3 s bar; skipped when it would land as one of his sleeps starts
        inline constexpr std::uint32_t kRoarAtMs = 12000;
        inline constexpr std::uint32_t kRoarCastMs = 3000;
        inline constexpr NH<float> kRoarPct{ 20.f, 40.f };
        inline constexpr std::uint32_t kRoarFearMs = 2000;

        // SH4 Corrosive Breath (5, 15, 25 s of the cycle) and Tail Sweep (10, 20 s), 2 s warnings
        inline constexpr std::uint32_t kBreathFirstMs = 5000;
        inline constexpr std::uint32_t kBreathEveryMs = 10000;
        inline constexpr std::uint32_t kBreathWarnMs = 2000;
        inline constexpr NH<float> kBreathPct{ 40.f, 50.f };
        inline constexpr float kBreathArcDeg = 60.f;
        inline constexpr float kBreathLengthYd = 20.f;
        inline constexpr std::uint32_t kCorrosionMs = 12000;
        inline constexpr std::int32_t kCorrosionArmorPct = 33;      // a third of the tank's armor
        inline constexpr std::uint32_t kSweepAtMs[2] = { 10000, 20000 };
        inline constexpr std::uint32_t kSweepWarnMs = 2000;
        inline constexpr NH<float> kSweepPct{ 40.f, 50.f };
        inline constexpr float kSweepArcDeg = 90.f;
        inline constexpr float kSweepLengthYd = 15.f;
        inline constexpr float kSweepThrowYd = 10.f;

        // SH5 Lethargic Poison: at 27 s of the cycle on two random players (the tank included)
        inline constexpr std::uint32_t kPoisonAtMs = 27000;
        inline constexpr std::uint32_t kPoisonTargets = 2;
        inline constexpr std::uint32_t kPoisonMs = 15000;
        inline constexpr std::uint32_t kPoisonTickMs = 3000;
        inline constexpr float kPoisonTickPct = 4.f;
        inline constexpr std::int32_t kPoisonCostPct = 100;         // abilities cost double

        // SH6 The Dreamer Sleeps: at 30 s, then every 45 s, for 10 s
        inline constexpr std::uint32_t kDreamerSleepFirstMs = 30000;
        inline constexpr std::uint32_t kDreamerSleepEveryMs = 45000;
        inline constexpr std::uint32_t kDreamerSleepMs = 10000;
        inline constexpr NH<std::uint32_t> kDreamwalkerHealth = SunkenTempleRework::Health::kDreamwalker;
        inline constexpr std::uint32_t kPulseEveryMs = 3000;
        inline constexpr NH<float> kPulsePct{ 10.f, 15.f };
        inline constexpr float kDreamHealPct = 5.f;
        inline constexpr NH<std::uint32_t> kDreamHealCap{ 2, 0 };   // twice at most on normal (0: no cap, heroic)
        inline constexpr float kDreamwalkerOutYd = 8.f;             // it walks out of him to his side

        // SH7 heroic: Come, my children (two whelps every 20 s) and the personal Nightmares
        inline constexpr std::uint32_t kWhelpFirstMs = 20000;
        inline constexpr std::uint32_t kWhelpEveryMs = 20000;
        inline constexpr std::uint32_t kWhelpsPerWave = 2;
        inline constexpr std::uint32_t kWhelpHealth = 4000;
        inline constexpr float kWhelpTouchYd = 2.5f;                // a whelp this close to a sleeper wakes them
        inline constexpr std::uint32_t kNightmareAddBase = 8000;
        inline constexpr std::uint32_t kNightmareAddPerSleep = 2000;    // for each earlier sleep, no cap by design
        inline constexpr std::uint32_t kNightmareAddCeiling = 100000;   // the technical ceiling (RB-121), logged
        inline constexpr float kNightmareAddSpeed = 5.f;            // yd/s: a running player keeps away
        inline constexpr float kNightmareAddReachYd = 3.f;

        static_assert(kNightmareCastMs >= kWarnFloorMs && kRoarCastMs >= kWarnFloorMs, "rule 7: bars");
        static_assert(kBreathWarnMs >= kWarnFloorMs && kSweepWarnMs >= kWarnFloorMs, "rule 7: the cones");
        static_assert(kCloudArmMs >= kWarnFloorMs, "rule 7: a cloud warns before it sleeps anyone");
        static_assert(kNightmareLeadMs + kTickMs < kSleepMs, "a claimer asleep at the window's open still sleeps at "
            "the landing");
        static_assert(kSleepPastLandingMs >= 2 * kTickMs, "the aura outlives the landing's tick");
        static_assert(kNightmareLeadMs < kNightmareCastMs, "the claim window opens inside the bar");
        static_assert(kNightmareSoakRadiusYd < kCloudRadiusYd, "the Soak sits inside its cloud");
        static_assert(kNightmareAsleepPct < kNightmarePct.normal, "sleeping is the shelter");
        static_assert(kSleepTakenReductionPct > 0.f && kSleepTakenReductionPct < 100.f, "a reduction, not immunity");
        // Rule 153: every heroic value at least the normal one.
        static_assert(kNightmarePct.heroic >= kNightmarePct.normal && kRoarPct.heroic >= kRoarPct.normal
            && kBreathPct.heroic >= kBreathPct.normal && kSweepPct.heroic >= kSweepPct.normal
            && kPulsePct.heroic >= kPulsePct.normal && kDreamwalkerHealth.heroic >= kDreamwalkerHealth.normal
            && kRestlessGrowMs.heroic >= kRestlessGrowMs.normal, "rule 153");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (host-tested). Every time is ms since the pull (the boss's _fightMs); k and n are 0-based.
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint64_t CycleStart(std::uint32_t c)
    {
        return std::uint64_t(c) * Tune::kCycleMs;
    }

    // Corrosive Breath's warning starts (5, 15, 25, 35 ...); it lands kBreathWarnMs later.
    constexpr std::uint64_t BreathAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kBreathFirstMs) + std::uint64_t(k) * Tune::kBreathEveryMs;
    }

    // Tail Sweep's warning starts (10, 20, 40, 50, 70 ...): two a cycle, none by the Nightmare.
    constexpr std::uint64_t SweepAt(std::uint32_t k)
    {
        return CycleStart(k / 2) + Tune::kSweepAtMs[k % 2];
    }

    constexpr std::uint64_t RoarAt(std::uint32_t n)
    {
        return CycleStart(n) + Tune::kRoarAtMs;
    }

    constexpr std::uint64_t RoarLandAt(std::uint32_t n)
    {
        return RoarAt(n) + Tune::kRoarCastMs;
    }

    constexpr std::uint64_t NightmareCastAt(std::uint32_t k)
    {
        return CycleStart(k) + Tune::kNightmareCastAtMs;
    }

    constexpr std::uint64_t NightmareLandAt(std::uint32_t k)
    {
        return NightmareCastAt(k) + Tune::kNightmareCastMs;
    }

    constexpr std::uint64_t PoisonAt(std::uint32_t k)
    {
        return CycleStart(k) + Tune::kPoisonAtMs;
    }

    // His own sleeps (30, 75, 120, 165 ...) and their wakes.
    constexpr std::uint64_t DreamerSleepAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kDreamerSleepFirstMs) + std::uint64_t(k) * Tune::kDreamerSleepEveryMs;
    }

    constexpr std::uint64_t DreamerWakeAt(std::uint32_t k)
    {
        return DreamerSleepAt(k) + Tune::kDreamerSleepMs;
    }

    // A time is one of his sleep starts.
    constexpr bool IsDreamerSleepStart(std::uint64_t t)
    {
        return t >= Tune::kDreamerSleepFirstMs && (t - Tune::kDreamerSleepFirstMs) % Tune::kDreamerSleepEveryMs == 0;
    }

    // The Roar is skipped when it would land as one of his sleeps starts (72 and 162 s: decision 59).
    constexpr bool RoarSkipped(std::uint32_t n)
    {
        return IsDreamerSleepStart(RoarLandAt(n));
    }

    // Normal: a cloud rises under a random player (2, 10, 18 ...; armed 2 s later).
    constexpr std::uint64_t CloudAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kCloudFirstMs) + std::uint64_t(k) * Tune::kCloudEveryMs;
    }

    // Heroic: the k-th set rises 15 s before the k-th Nightmare (11, 41, 71 ...) with 5 - k clouds, then none.
    constexpr std::uint64_t SetAt(std::uint32_t k)
    {
        return NightmareLandAt(k) - Tune::kSetLeadMs;
    }

    constexpr std::uint32_t SetSize(std::uint32_t k)
    {
        return k < Tune::kSetFirstSize ? Tune::kSetFirstSize - k : 0;
    }

    constexpr std::uint64_t WhelpAt(std::uint32_t k)
    {
        return std::uint64_t(Tune::kWhelpFirstMs) + std::uint64_t(k) * Tune::kWhelpEveryMs;
    }

    // How long a cloud's sleep lasts from `now`: 2 s, or past the landing of the Nightmare whose bar is up (`landsAt`;
    // 0: no bar). Any cloud entered after the telegraph shelters, the first second of the 4 s bar included.
    constexpr std::uint32_t CloudSleepMs(std::uint64_t now, std::uint64_t landsAt)
    {
        if (landsAt <= now)
            return Tune::kSleepMs;
        std::uint64_t const past = landsAt - now + Tune::kSleepPastLandingMs;
        return past > Tune::kSleepMs ? std::uint32_t(past) : Tune::kSleepMs;
    }

    // Restless after a sleep: 10 s, heroic 5 s more for each earlier sleep (`sleepsBefore`), at most the ceiling.
    constexpr std::uint32_t RestlessMs(bool heroic, std::uint32_t sleepsBefore)
    {
        std::uint64_t const ms = std::uint64_t(Tune::kRestlessMs)
            + std::uint64_t(Tune::kRestlessGrowMs(heroic)) * sleepsBefore;
        return ms > Tune::kRestlessCeilingMs ? Tune::kRestlessCeilingMs : std::uint32_t(ms);
    }

    constexpr bool RestlessCeilingBinds(bool heroic, std::uint32_t sleepsBefore)
    {
        return std::uint64_t(Tune::kRestlessMs) + std::uint64_t(Tune::kRestlessGrowMs(heroic)) * sleepsBefore
            > Tune::kRestlessCeilingMs;
    }

    // A sleeper's own Nightmare: 8,000 and 2,000 more for each earlier sleep (no cap by design; the ceiling).
    constexpr std::uint32_t PersonalNightmareHealth(std::uint32_t sleepsBefore)
    {
        std::uint64_t const hp = std::uint64_t(Tune::kNightmareAddBase)
            + std::uint64_t(Tune::kNightmareAddPerSleep) * sleepsBefore;
        return hp > Tune::kNightmareAddCeiling ? Tune::kNightmareAddCeiling : std::uint32_t(hp);
    }

    constexpr bool PersonalNightmareCeilingBinds(std::uint32_t sleepsBefore)
    {
        return std::uint64_t(Tune::kNightmareAddBase) + std::uint64_t(Tune::kNightmareAddPerSleep) * sleepsBefore
            > Tune::kNightmareAddCeiling;
    }

    // The registry percent that leaves a sleeper with kNightmareAsleepPct after the sleep's 90% cut (the registry's
    // hits ignore caster modifiers, not the target's): 7 / (1 - 0.9) = 70.
    constexpr float SleeperHitPct()
    {
        return Tune::kNightmareAsleepPct * 100.f / (100.f - Tune::kSleepTakenReductionPct);
    }

    // What a sleeper takes from a registry hit of `pct` (the aura's cut).
    constexpr float AfterSleepPct(float pct)
    {
        return pct * (100.f - Tune::kSleepTakenReductionPct) / 100.f;
    }

    // Normal: the Soak counts per cloud, summing to the eligible players (OneClaimPerBot): an even split, the first
    // clouds taking the remainder; a cloud left 0 gets no Soak.
    inline std::vector<std::uint32_t> SoakCounts(std::uint32_t eligible, std::uint32_t clouds)
    {
        std::vector<std::uint32_t> out(clouds, 0);
        if (clouds == 0)
            return out;
        std::uint32_t const base = eligible / clouds;
        std::uint32_t const extra = eligible % clouds;
        for (std::uint32_t i = 0; i < clouds; ++i)
            out[i] = std::min<std::uint32_t>(base + (i < extra ? 1 : 0), 255);
        return out;
    }

    // His heal when a Dreamwalker is taken back alive: twice at most on normal; heroic uncapped.
    constexpr bool DreamHealAllowed(bool heroic, std::uint32_t healsSoFar)
    {
        std::uint32_t const cap = Tune::kDreamHealCap(heroic);
        return cap == 0 || healsSoFar < cap;
    }

    // A whelp wakes a sleeper it touches.
    constexpr bool TouchWakes(float distanceYd)
    {
        return distanceYd <= Tune::kWhelpTouchYd;
    }

    // One Restless stay inside the clouds (the PuddleField's msInside: the time inside the union without a break).
    // Restless costs 5% for each whole second inside counted from the moment the player is both Restless and inside,
    // so a sleeper who wakes in the cloud and walks out within a second pays nothing.
    struct RestlessClock
    {
        bool started = false;
        std::uint32_t baseMs = 0;       // msInside when this Restless stay began
        std::uint32_t lastMs = 0;
        std::uint32_t credited = 0;     // whole seconds already turned into hits
    };

    inline std::uint32_t NewRestlessSeconds(RestlessClock& clock, std::uint32_t msInside)
    {
        if (!clock.started || msInside < clock.lastMs)
        {
            clock = RestlessClock{};
            clock.started = true;
            clock.baseMs = msInside;
        }
        clock.lastMs = msInside;
        std::uint32_t const seconds = (msInside - clock.baseMs) / 1000;
        if (seconds <= clock.credited)
            return 0;
        std::uint32_t const add = seconds - clock.credited;
        clock.credited = seconds;
        return add;
    }

    // Rule 20 (the spec's budgets, S:1388-1404 and S:1492-1497).
    namespace Budget
    {
        // Heroic, 150 s: five Nightmares, the personal Nightmares of a rotated group, whelps from 20 s to 140 s,
        // three Dreamwalkers; the group's 4,625 x 0.85 x 150 s.
        inline constexpr std::uint32_t kHeroicSeconds = 150;
        inline constexpr std::uint32_t kHeroicGroupDealt = 4625u * 85u * kHeroicSeconds / 100u;     // 589,687
        constexpr std::uint32_t HeroicNightmares()
        {
            std::uint32_t total = 0;
            for (std::uint32_t k = 0; k < Tune::kSetFirstSize; ++k)
                total += SetSize(k) * PersonalNightmareHealth(k);   // each of this set's sleepers slept k times before
            return total;
        }
        constexpr std::uint32_t HeroicWhelpWaves()
        {
            std::uint32_t n = 0;
            while (WhelpAt(n) <= std::uint64_t(kHeroicSeconds) * 1000)
                ++n;
            return n;
        }
        inline constexpr std::uint32_t kHeroicNightmares = HeroicNightmares();
        inline constexpr std::uint32_t kHeroicWhelps = HeroicWhelpWaves() * Tune::kWhelpsPerWave * Tune::kWhelpHealth;
        inline constexpr std::uint32_t kHeroicDreamwalkers = 3 * Tune::kDreamwalkerHealth.heroic;
        inline constexpr std::uint32_t kHeroicAdds = kHeroicNightmares + kHeroicWhelps + kHeroicDreamwalkers;
        static_assert(kHeroicNightmares == 160000, "the spec's heroic Nightmares (40, 40, 36, 28, 16 thousand)");
        static_assert(kHeroicWhelps == 56000, "the spec's heroic whelps");
        static_assert(kHeroicAdds == 276000, "the spec's heroic adds");

        // Normal, the built x2.0 health (section 3.6): the group's 2,220 x 0.85 a second.
        inline constexpr std::uint32_t kNormalGroupDps = 2220u * 85u / 100u;                     // 1,887
        inline constexpr std::uint32_t kNormalTotal = Tune::kHealth.normal + 2 * Tune::kDreamwalkerHealth.normal;
        inline constexpr std::uint32_t kNormalSeconds = (kNormalTotal + kNormalGroupDps - 1) / kNormalGroupDps;

        // The Dreamwalker window (10 s): the DPS it needs (rule 20).
        inline constexpr SunkenTempleRework::NH<std::uint32_t> kDreamwalkerDps{ Tune::kDreamwalkerHealth.normal * 1000
            / Tune::kDreamerSleepMs, Tune::kDreamwalkerHealth.heroic * 1000 / Tune::kDreamerSleepMs };
        static_assert(kDreamwalkerDps.normal == 1200 && kDreamwalkerDps.heroic == 2000, "handoff section 3.6");
    }
}

#endif
