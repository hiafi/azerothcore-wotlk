/*
 * mod-dungeon-bosses, Zul'Gurub D4: High Priest Thekal (14509) with Zealot Lor'Khan (11347) and Zealot Zath (11348),
 * the pure, host-testable part (no engine headers; tests/zg_thekal_test.cpp). WP-D4 owns this file.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priest Thekal" (TK1-TK21, rulings 81-98); HANDOFF section
 * 3.7.4, sections 3.5 (rules 1-40), 3.6, 3.8 (NM 4: the hall, no drop anywhere) and section 7 #16 A (the tank holds
 * Thekal at the east end, the raid uses the west half and the corridor). Every number the fight uses is a named
 * constant here (rule 12); health per player and percents are the spec's, timers the spec's or a named default.
 *
 * What lives here:
 *   - ids: the spell slice (215700-215769), the creatures (301435-301439; 301440-301444 are D4H's), texts, tags;
 *   - Tune: the numbers;
 *   - OathBook: the Blood Oath (TK1, TK2): who lies dead and since when, who rises, Broken Oath, Oathbound Fury;
 *   - the Blessing's turn order (TK3, TK17), Shared Blood (TK10), the Bladestorm's radius and walk (TK4), the Maul
 *     swap rule (TK16), the hall and its spots, the kill-together floor (rule 20 numbers);
 *   - BeatsMeet: the "when do these beats meet" table of rule 30.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_THEKAL_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_THEKAL_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace ZgThekal
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_THEKAL;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_THEKAL;
    char constexpr kKey[] = "thekal";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsThekal;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesThekal;
    // The hard mode (D4H, Tigers) keeps its own slice in ThekalHardModeLogic.h and takes the top five creature ids.
    inline constexpr IdRange kCreaturesD4{ 301435, 301439 };
    inline constexpr IdRange kCreaturesD4H{ 301440, 301444 };

    // ---- units ------------------------------------------------------------------------------------------------------

    std::uint32_t constexpr kEntryLorkhan = ZulGurubRework::NPC_ZEALOT_LORKHAN;     // 11347
    std::uint32_t constexpr kEntryZath = ZulGurubRework::NPC_ZEALOT_ZATH;           // 11348
    std::uint32_t constexpr kEntryGuardian = 15068;     // Zulian Guardian (stock template, summoned by script)

    enum Creatures : std::uint32_t
    {
        NPC_SPIRIT_THEKAL       = 301435,   // TK17 hard mode only (D4H's spirits); kickable, takes no damage
        NPC_SPIRIT_LORKHAN      = 301436,   // TK17 heroic tiger phase: the Prayer on the tiger
        NPC_SPIRIT_ZATH         = 301437,   // TK17 heroic tiger phase: Shadowstrike
        NPC_ZATH_SHADOW         = 301438,   // TK6 heroic: the shadows that strike beside Zath (helpers)
        NPC_SHIRVALLAH_SPIRIT   = 301439,   // TK3 the tiger spirit that roars over the blessed one (helper)
    };

    // The three of the oath. The order is the Blessing's (TK3: Thekal, Lor'Khan, Zath).
    enum Member : std::uint8_t
    {
        MEMBER_THEKAL = 0,
        MEMBER_LORKHAN = 1,
        MEMBER_ZATH = 2,
        MEMBER_COUNT = 3,
    };

    inline constexpr std::array<char const*, MEMBER_COUNT> kMemberKeys = { { "thekal", "lorkhan", "zath" } };

    // ---- spells (the slice 215700-215769; 215740-215769 spare) ------------------------------------------------------

    enum Spells : std::uint32_t
    {
        SPELL_BROKEN_OATH           = 215700,   // TK1 +10% damage done a stack, the rest of the fight (tiger too)
        SPELL_OATHBOUND_FURY        = 215701,   // TK2 +50% damage, 30% haste while one lies dead (H grows)
        SPELL_BLESSING              = 215702,   // TK3 Blessing of Shirvallah: 30% haste, Magic, 8 s (purge: haste)
        SPELL_SPIRIT_ROAR           = 215703,   // TK3 the tiger spirit's roar over the blessed one (look)
        SPELL_BLADESTORM_STATE      = 215704,   // TK4 the spin's look on Thekal, 8 s
        SPELL_BLADESTORM_HIT        = 215705,   // TK4 the zone's hit (resolve copy, Physical)
        SPELL_BLADESTORM_WOUND      = 215706,   // TK4 healing taken -50%, 2 s (the zone's rider)
        SPELL_REND                  = 215707,   // TK4 heroic: 5% a second for 10 s, a stack a hit
        SPELL_PRAYER_OF_HEALING     = 215708,   // TK5 the 8 s cast (Lor'Khan, his spirit), Holy, interruptible
        SPELL_PRAYER_HEAL           = 215709,   // TK5 the heal: 25% of each target's max health (script amount)
        SPELL_PRAYER_SHIELD         = 215710,   // TK5 the shield, 3,000 a player (H 3,500; script amount)
        SPELL_LIGHTNING_SHIELD      = 215711,   // TK5 heroic: the shield as a Lightning Shield
        SPELL_LIGHTNING_DISCHARGE   = 215712,   // TK5 heroic: 15% to the raid at half and at the break
        SPELL_SMITE                 = 215713,   // TK7 2 s cast, 25%, Holy
        SPELL_SMITE_VOLLEY          = 215714,   // TK7 heroic: the Prayer's instant Smites, 1 per 5 at once
        SPELL_GREAT_HEAL            = 215715,   // TK8 4 s cast, 15% of the target's max health (script amount)
        SPELL_MORTAL_CLEAVE         = 215716,   // TK9 40% of the tank row, healing -50% for 5 s
        SPELL_SILENCE               = 215717,   // TK9 a random player, 6 s, Magic
        SPELL_GOUGE                 = 215718,   // Zath: 2 s on his tank (ruling 16: no threat drop)
        SPELL_BLIND                 = 215719,   // Zath: 2 s on a random player in melee (ruling 15)
        SPELL_SHADOWSTRIKE_HIT      = 215720,   // TK6 the cone's hit (resolve copy, Shadow)
        SPELL_SHADOWSTEP            = 215721,   // TK6 the step behind (look)
        SPELL_SHADOWSTRIKE_CAST     = 215722,   // TK6 the 1.5 s bar on the striker (must land: InterruptFlags 0)
        SPELL_SHADOWSTRIKE_MARK     = 215723,   // TK6 the struck player's tell, 2 s
        SPELL_SHADOW_FORM           = 215724,   // TK6 heroic: the shadows' look
        SPELL_POUNCE_MARK           = 215725,   // TK11 the marked player's tell, 2.5 s
        SPELL_POUNCE_HIT            = 215726,   // TK11 the marked player's 40%
        SPELL_POUNCE_SPLASH         = 215727,   // TK11 the others within 8 yd (resolve copy, Physical)
        SPELL_POUNCE_KNOCKDOWN      = 215728,   // TK11 2 s knockdown
        SPELL_FORCE_PUNCH_CAST      = 215729,   // TK12 the 1.5 s bar (must land)
        SPELL_FORCE_PUNCH_HIT       = 215730,   // TK12 the circle's hit (resolve copy, Physical)
        SPELL_FORCE_PUNCH_KNOCKBACK = 215731,   // TK12 the 20 yd knockback
        SPELL_ROAR                  = 215732,   // TK13 15% (H 20%) to everyone fighting
        SPELL_LACERATE              = 215733,   // TK14 heroic: 2% a 3 s a stack, the rest of the fight
        SPELL_MAUL                  = 215734,   // TK16 heroic: the tank's hit (look; the stack is Lacerate's)
        SPELL_GUARDIAN_LEAP_HIT     = 215735,   // TK15 heroic: the leap's circle (resolve copy, Physical)
        SPELL_FRENZY                = 215736,   // phase 2: every 30 s, +50% attack speed 10 s, Enrage (soothe)
        SPELL_ENRAGE                = 215737,   // phase 2: at 20%, +50% damage done (the soft enrage)
        SPELL_LOST_TO_THE_TIGER     = 215738,   // TK21 the hard enrage, +300% damage done
        SPELL_SPIRIT_RISE           = 215739,   // TK17 a spirit rising (look)
    };
    std::uint32_t constexpr kFirstSpell = SPELL_BROKEN_OATH;
    std::uint32_t constexpr kLastSpell = SPELL_SPIRIT_RISE;

    // Stock spells cast unchanged (rule 22: only rescaled stock spells become copies).
    enum StockSpells : std::uint32_t
    {
        SPELL_TIGER_FORM            = 24169,    // Thekal Transform: the tiger model, a full heal
        SPELL_RISE_IMPACT_VISUAL    = 24171,    // Resurrection Impact Visual (the tiger rise, a broken oath)
        SPELL_SINISTER_STRIKE       = 15581,
        SPELL_KICK                  = 15614,
        SPELL_SWEEPING_STRIKES      = 18765,
    };

    // ---- texts (rule 35: stock groups untouched; new groups after the stock max) ------------------------------------

    enum TextsThekal : std::uint8_t
    {
        SAY_TIGER                   = 0,    // stock: "Shirvallah, fill me with your RAGE!" (the tiger rise only)
        SAY_DEATH                   = 1,    // stock
        EMOTE_THEKAL_DIES           = 2,    // stock "%s dies."
        SAY_PULL                    = 3,    // "Three were sworn. Three will answer you."
        EMOTE_THEKAL_RISES          = 4,    // "%s rises. The oath is not done with him!"
        EMOTE_THEKAL_BLESSED        = 5,    // "Shirvallah's eyes turn to %s!"
        EMOTE_ROAR                  = 6,    // "%s roars, and every wound opens!"
        EMOTE_LOST_TO_THE_TIGER     = 7,    // "%s is lost to the tiger!"
        // 8: D4H's "RISE, brothers! The tiger takes us all!" (its own rev).
    };

    enum TextsZealot : std::uint8_t
    {
        EMOTE_ZEALOT_DIES           = 0,    // stock "%s dies."
        EMOTE_ZEALOT_RISES          = 1,    // "%s rises. The oath is not done with him!"
        EMOTE_ZEALOT_BLESSED        = 2,    // "Shirvallah's eyes turn to %s!"
    };

    enum TextsSpirit : std::uint8_t
    {
        EMOTE_SPIRIT_RISES          = 0,    // "The oath calls %s back!" (H)
    };

    // ---- registry tags (BM ZulGurubDrillTags.h, Thekal's block 270-289: TKn = 269 + n; shared-file request) ---------

    std::uint32_t constexpr TAG_BLOOD_OATH = 270;       // TK1 the kill-together floor (G1 row 8)
    std::uint32_t constexpr TAG_BLADESTORM = 273;       // TK4
    std::uint32_t constexpr TAG_SHADOWSTRIKE = 275;     // TK6
    std::uint32_t constexpr TAG_POUNCE = 280;           // TK11
    std::uint32_t constexpr TAG_FORCE_PUNCH = 281;      // TK12
    std::uint32_t constexpr TAG_GUARDIAN_LEAP = 284;    // TK15
    std::uint32_t constexpr TAG_PARK = 289;             // the tank spots (section 7 #16 A)
    inline constexpr std::array<std::uint32_t, 7> kTags = { { TAG_BLOOD_OATH, TAG_BLADESTORM, TAG_SHADOWSTRIKE,
        TAG_POUNCE, TAG_FORCE_PUNCH, TAG_GUARDIAN_LEAP, TAG_PARK } };

    // ---- the hall (NM 4; section 3.8) -------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    // NM 4: the hall x -11724..-11675 by y -2028..-1958 (long axis east-west; east is -y), floor z 58.4 (west) to 66
    // (east); the west corridor y -1958..-1937 at z 58.5; a 135 sq yd cut-out at x -11714..-11687, y -2010..-1995.
    // Section 7 #16 A: Thekal's tank holds him at the east end, between the cut-out and the east wall (6 yd from each).
    inline constexpr Spot kThekalTankSpot{ -11700.0f, -2016.5f, 61.0f };
    // Zath is tanked apart (TK1 "tanked apart"), on the north side of the hall's middle, 33 yd from Thekal's spot.
    inline constexpr Spot kZathTankSpot{ -11688.0f, -1986.0f, 63.0f };
    // The hall's centroid (NM r_thekal: -11701.1, -1990.4): picks and the arena measure from it.
    inline constexpr Spot kHallCenter{ -11701.1f, -1990.4f, 62.4f };
    // A player farther than this from the hall's centroid is not in the fight's picks (rule 14): the hall's corners
    // and the corridor's far end lie within 55 yd.
    float constexpr kPickRadiusYd = 55.f;
    // The arena (leash): the hall and the corridor, with a z band (bounding boxes from NM r_thekal, padded 2 yd).
    inline constexpr Spot kArenaHallMin{ -11727.f, -2031.f, 54.f };
    inline constexpr Spot kArenaHallMax{ -11672.f, -1955.f, 80.f };
    inline constexpr Spot kArenaCorridorMin{ -11748.f, -1958.f, 54.f };
    inline constexpr Spot kArenaCorridorMax{ -11690.f, -1934.f, 70.f };
    float constexpr kParkYd = 5.f;

    // ---- tuning (rule 12) -------------------------------------------------------------------------------------------

    namespace Tune
    {
        // Health per player (Build spec; section 3.6), at the held count clamped 10-40.
        std::uint32_t constexpr kThekalHealth = 80000;
        std::uint32_t constexpr kThekalHeroicHealth = 92000;
        std::uint32_t constexpr kLorkhanHealth = 65000;
        std::uint32_t constexpr kLorkhanHeroicHealth = 75000;
        std::uint32_t constexpr kZathHealth = 75000;
        std::uint32_t constexpr kZathHeroicHealth = 86000;
        std::uint32_t constexpr kTigerHealth = 135000;
        std::uint32_t constexpr kTigerHeroicHealth = 155000;
        // Flat (rule 11: the count scales, not the health).
        std::uint32_t constexpr kGuardianHealth = 20000;
        // TK5: the shield, per player (held count clamped, test scale). GAP-1 (user ruling 2026-12-03, rule 20 B): the
        // spec's 8,000 (160,000 at 20) took the bots (about 12,400 a second, half the spec's group) 12.9 s against the
        // 8 s cast. 3,000 (60,000) breaks in 4.8 s plus a 1.5 s switch; heroic 3,500 (70,000 at 13,020) in 5.4 s.
        std::uint32_t constexpr kPrayerShieldPerPlayer = 3000;
        std::uint32_t constexpr kHeroicPrayerShieldPerPlayer = 3500;

        // TK1, TK2 the Blood Oath.
        std::uint32_t constexpr kDownWindowMs = 10000;      // one that falls lies dead this long
        std::uint32_t constexpr kRiseHealthPct = 50;        // normal (ruling 83)
        std::uint32_t constexpr kRiseHealthPctHeroic = 100; // heroic (ruling 88)
        std::uint32_t constexpr kBrokenOathPct = 10;        // a stack, on all three, the rest of the fight
        std::uint32_t constexpr kFuryDamagePct = 50;
        std::uint32_t constexpr kFuryHastePct = 30;
        std::uint32_t constexpr kFuryGrowthPctPerSec = 10;  // heroic: +10% a second from the window's start
        // Rule 26: heroic Fury has no cap in the spec; this safety ceiling (+250%) sits above anything one 10 s window
        // reaches (+150%) and is reached only when falls chain for 20 s (designer question 2).
        std::uint32_t constexpr kFuryHeroicCeilingPct = 250;

        // TK3 the Blessing.
        std::uint32_t constexpr kBlessingEveryMs = 15000;
        std::uint32_t constexpr kBlessingFirstMs = 15000;
        std::uint32_t constexpr kBlessingMs = 8000;
        std::uint32_t constexpr kBlessingHastePct = 30;
        // Phase 2, normal: Thekal's turn only, every 45 s (Bloodlust and three Pounces).
        std::uint32_t constexpr kTigerBlessingEveryMs = 45000;
        std::uint32_t constexpr kTigerBlessingFirstMs = 20000;

        // TK4 Bladestorm.
        float constexpr kBladestormYd = 10.f;
        float constexpr kBladestormGrowthYdPerSec = 2.f;     // heroic: 26 yd at 8 s
        float constexpr kBladestormPct = 35.f;               // a second
        std::uint32_t constexpr kBladestormWalkPct = 70;     // of his run speed
        std::uint32_t constexpr kBladestormWalkPctHeroic = 30;
        std::uint32_t constexpr kBladestormRetargetMs = 2000;   // normal: a new random player every 2 s
        std::uint32_t constexpr kBladestormWarnMs = 1000;
        std::uint32_t constexpr kBladestormTickMs = 1000;
        float constexpr kRendPct = 5.f;                      // heroic, a second, 10 s, a stack a hit

        // TK5 Prayer of Healing, TK7 Smite, TK8 Great Heal.
        std::uint32_t constexpr kPrayerCastMs = 8000;
        std::uint32_t constexpr kPrayerHealPct = 25;
        std::uint32_t constexpr kDischargeAtPct = 50;        // heroic: the shield discharges at half and at the break
        float constexpr kDischargePct = 15.f;
        std::uint32_t constexpr kSmiteVolleyEveryMs = 2000;  // heroic: while he prays
        std::uint32_t constexpr kSmiteVolleyPer = 5;         // 1 per 5
        float constexpr kSmitePct = 25.f;
        std::uint32_t constexpr kSmiteGapMs = 500;           // "without a pause": the next bar half a second after
        std::uint32_t constexpr kGreatHealEveryMs = 20000;
        std::uint32_t constexpr kGreatHealFirstMs = 12000;
        std::uint32_t constexpr kGreatHealPct = 15;

        // TK6 Shadowstrike.
        std::uint32_t constexpr kShadowstrikeRounds = 3;
        std::uint32_t constexpr kShadowstrikeRoundMs = 2500;
        std::uint32_t constexpr kShadowstrikeWarnMs = 1500;
        float constexpr kShadowstrikeYd = 25.f;
        // Section 3.5 row D4: the cone's angle is a named constant (the spec gives the length only; designer Q3).
        float constexpr kShadowstrikeConeDeg = 60.f;
        float constexpr kShadowstrikePct = 70.f;
        float constexpr kShadowstrikePctHeroic = 90.f;
        std::uint32_t constexpr kShadowstrikePerHeroic = 5;  // 1 per 5 at once (Zath and his shadows)
        float constexpr kShadowstepBehindYd = 2.5f;

        // TK9 Mortal Cleave, Silence.
        std::uint32_t constexpr kCleaveEveryMs = 15000;
        std::uint32_t constexpr kCleaveFirstMs = 6000;
        float constexpr kCleaveTankPct = 40.f;
        std::uint32_t constexpr kSilenceEveryMs = 20000;
        std::uint32_t constexpr kSilenceFirstMs = 9000;

        // Zath's kit.
        std::uint32_t constexpr kSinisterEveryMs = 8000;
        std::uint32_t constexpr kSinisterFirstMs = 4000;
        std::uint32_t constexpr kGougeEveryMs = 20000;
        std::uint32_t constexpr kGougeFirstMs = 14000;
        std::uint32_t constexpr kBlindEveryMs = 15000;
        std::uint32_t constexpr kBlindFirstMs = 7000;
        float constexpr kBlindMeleeYd = 6.f;
        std::uint32_t constexpr kKickCheckMs = 1000;
        std::uint32_t constexpr kKickEveryMs = 12000;
        std::uint32_t constexpr kSweepingEveryMs = 60000;
        std::uint32_t constexpr kSweepingFirstMs = 13000;

        // The tiger rise (the stock timing: 3 s to stand, 6 s more to the form).
        std::uint32_t constexpr kRiseStandMs = 3000;
        std::uint32_t constexpr kRiseFormMs = 6000;

        // TK11 Pounce.
        std::uint32_t constexpr kPounceEveryMs = 15000;
        std::uint32_t constexpr kPounceFirstMs = 8000;
        std::uint32_t constexpr kPounceWarnMs = 2000;
        std::uint32_t constexpr kPounceChainGapMs = 2500;    // blessed: three in a row
        std::uint32_t constexpr kPounceChain = 3;
        float constexpr kPounceYd = 8.f;
        float constexpr kPounceMinRangeYd = 8.f;
        float constexpr kPouncePct = 40.f;
        float constexpr kPounceJumpSpeedZ = 10.f;
        std::uint32_t constexpr kPounceJumpLeadMs = 500;     // he leaves this long before the landing

        // TK12 Force Punch.
        std::uint32_t constexpr kPunchEveryMs = 18000;
        std::uint32_t constexpr kPunchFirstMs = 5000;
        std::uint32_t constexpr kPunchCastMs = 1500;
        float constexpr kPunchYd = 10.f;
        float constexpr kPunchPct = 30.f;

        // TK13 Roar, Guardians, Frenzy, Enrage.
        std::uint32_t constexpr kRoarEveryMs = 20000;
        std::uint32_t constexpr kRoarFirstMs = 12000;
        float constexpr kRoarPct = 15.f;
        float constexpr kRoarPctHeroic = 20.f;
        std::uint32_t constexpr kGuardiansEveryMs = 30000;
        std::uint32_t constexpr kGuardiansFirstMs = 10000;
        std::uint32_t constexpr kGuardiansPer = 5;           // 1 per 5
        float constexpr kGuardianSpawnYd = 6.f;
        std::uint32_t constexpr kGuardianCorpseMs = 5000;
        std::uint32_t constexpr kFrenzyEveryMs = 30000;
        std::uint32_t constexpr kFrenzyFirstMs = 30000;
        std::uint32_t constexpr kEnrageBelowPct = 20;

        // TK14-TK16 heroic tiger.
        std::uint32_t constexpr kLeapEveryMs = 8000;         // each Guardian
        std::uint32_t constexpr kLeapFirstMs = 4000;
        std::uint32_t constexpr kLeapWarnMs = 1500;
        float constexpr kLeapYd = 6.f;
        float constexpr kLeapPct = 20.f;
        float constexpr kLeapJumpSpeedZ = 8.f;
        std::uint32_t constexpr kMaulEveryMs = 20000;
        std::uint32_t constexpr kMaulFirstMs = 10000;
        std::uint32_t constexpr kMaulSwapEvery = 2;          // the tanks trade at every second stack: 2, 4, 6

        // TK17 heroic tiger phase: the spirits on the zealots' turns.
        std::uint32_t constexpr kSpiritMs = 8000;

        // TK21 the hard enrage (ruling 85).
        std::uint32_t constexpr kHardEnrageMs = 450000;      // 7:30

        // The tank spots (Park): renewed before they lapse.
        std::uint32_t constexpr kParkMs = 60000;
        std::uint32_t constexpr kParkRenewMs = 50000;

        // TK1 bots: the kill-together floor (BM-Z1 AddKillTogether). Rule 20 numbers: once the first falls, the
        // other two must die inside 10 s. At 20 the two zealots at a floor f hold f x (65,000 + 75,000) x 20; the
        // bots' throughput (about half the spec's 24,800 effective raid DPS, about 12,400) clears 3% (84,000) in
        // 6.8 s: inside the window with 3 s to spare. Spec DPS clears it in 3.4 s. Leveled within 10%.
        float constexpr kOathFloorPct = 3.f;
        float constexpr kOathLevelPct = 10.f;
        // BR-TK (bot run 2026-12-06: the three fell one at a time). Evened: the bots go to the healthiest once two
        // are 2% apart, so the bars reach the floor together (a member held at 3% lost 38,343 to DoTs and pets in 9 s
        // in that run and fell). The backstop: a DPS bot ignores a member 15% below the healthiest other.
        float constexpr kOathEvenPct = 2.f;
        float constexpr kOathLevelHoldPct = 15.f;
        // BR-F (R-BR m2): the target priorities of phase 1. The three are one kill-together group (by guid) at
        // kOathPriority; Lor'Khan's shield first (SPEC "Bots": kill order) is a guid entry above it while his Prayer
        // or Lightning Shield is up. By entry it lost to the group's guid entry (BM picks a guid entry over any entry
        // one), so the bots leveled a shielded Lor'Khan as a plain member.
        std::int8_t constexpr kOathPriority = 1;
        std::int8_t constexpr kShieldFirstPriority = 3;
        // The "zg thekal balance" log line (the members' health and spread) every this often in phase 1.
        std::uint32_t constexpr kBalanceLogEveryMs = 5000;
        // The bots' measured share of the spec's raid DPS (section 3.6 "Bot throughput": about half).
        std::uint32_t constexpr kBotThroughputPct = 50;
        std::uint32_t constexpr kEffectiveRaidDps20 = 24800;
    }

    // ---- pure rules -------------------------------------------------------------------------------------------------

    inline std::uint32_t HealthPerPlayer(Member m, bool heroic)
    {
        switch (m)
        {
            case MEMBER_THEKAL: return heroic ? Tune::kThekalHeroicHealth : Tune::kThekalHealth;
            case MEMBER_LORKHAN: return heroic ? Tune::kLorkhanHeroicHealth : Tune::kLorkhanHealth;
            case MEMBER_ZATH: return heroic ? Tune::kZathHeroicHealth : Tune::kZathHealth;
            default: return 0;
        }
    }

    inline std::uint32_t TigerHealthPerPlayer(bool heroic)
    {
        return heroic ? Tune::kTigerHeroicHealth : Tune::kTigerHealth;
    }

    // The health a member rises with, from its max (TK1: half; heroic full).
    inline std::uint32_t RiseHealth(std::uint32_t maxHealth, bool heroic)
    {
        std::uint64_t const pct = heroic ? Tune::kRiseHealthPctHeroic : Tune::kRiseHealthPct;
        return std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::uint64_t(maxHealth) * pct / 100));
    }

    // TK2: Oathbound Fury's damage percent `msSinceOpen` into the window (normal flat; heroic +10% a whole second,
    // held at the ceiling).
    inline std::uint32_t FuryDamagePct(bool heroic, std::uint32_t msSinceOpen)
    {
        if (!heroic)
            return Tune::kFuryDamagePct;
        std::uint32_t const grown = Tune::kFuryDamagePct + Tune::kFuryGrowthPctPerSec * (msSinceOpen / 1000);
        return std::min(grown, Tune::kFuryHeroicCeilingPct);
    }

    // TK4: the storm's radius `msIntoSpin` into it (heroic grows 2 yd a whole second; 26 yd at 8 s).
    inline float BladestormRadius(bool heroic, std::uint32_t msIntoSpin)
    {
        if (!heroic)
            return Tune::kBladestormYd;
        std::uint32_t const secs = std::min<std::uint32_t>(msIntoSpin, Tune::kBlessingMs) / 1000;
        return Tune::kBladestormYd + Tune::kBladestormGrowthYdPerSec * float(secs);
    }

    inline std::uint32_t BladestormWalkPct(bool heroic)
    {
        return heroic ? Tune::kBladestormWalkPctHeroic : Tune::kBladestormWalkPct;
    }

    // Ruling 90: a growing storm stays outrunnable. The edge's speed toward a runner = his walk + the growth; a
    // runner at `runSpeed` keeps ahead while this is below it.
    inline float BladestormEdgeSpeed(bool heroic, float runSpeed)
    {
        return runSpeed * float(BladestormWalkPct(heroic)) / 100.f + (heroic ? Tune::kBladestormGrowthYdPerSec : 0.f);
    }

    inline float ShadowstrikePct(bool heroic)
    {
        return heroic ? Tune::kShadowstrikePctHeroic : Tune::kShadowstrikePct;
    }

    // TK16: the tanks trade at every second Maul on the tank holding him (2, 4, 6 of his Maul stacks). Counted per
    // holder, as D4H's: a Guardian leap or a Pounce splash also adds Lacerate stacks to the tank, so the whole stack
    // count's parity would skip trades (R-PRI-B m1).
    struct MaulHolderCount
    {
        std::uint64_t holder = 0;
        std::uint32_t mauls = 0;

        // A Maul on `tank` (its raw guid); true on the Maul the tanks trade at (the count then restarts).
        bool Maul(std::uint64_t tank)
        {
            if (tank != holder)
            {
                holder = tank;
                mauls = 0;
            }
            if (++mauls < Tune::kMaulSwapEvery)
                return false;
            mauls = 0;
            return true;
        }
    };

    // TK10 Shared Blood: the blessed one's health percent rises to the highest living member's (never lowered).
    inline float SharedBloodPct(std::array<float, MEMBER_COUNT> const& pcts, std::array<bool, MEMBER_COUNT> const& up,
        Member blessed)
    {
        float best = pcts[blessed];
        for (std::uint8_t i = 0; i < MEMBER_COUNT; ++i)
            if (up[i])
                best = std::max(best, pcts[i]);
        return best;
    }

    // BR-TK: the bars as the bots should see them: the healthiest member standing (where the DPS goes) and the spread
    // (its percent minus the lowest standing one's). Nobody standing: MEMBER_COUNT and 0.
    struct OathBalance
    {
        Member top = MEMBER_COUNT;
        float spread = 0.f;
    };

    inline OathBalance BalanceOf(std::array<float, MEMBER_COUNT> const& pcts, std::array<bool, MEMBER_COUNT> const& up)
    {
        OathBalance b;
        for (std::uint8_t i = 0; i < MEMBER_COUNT; ++i)
            if (up[i] && (b.top == MEMBER_COUNT || pcts[i] > pcts[b.top]))
                b.top = static_cast<Member>(i);
        if (b.top == MEMBER_COUNT)
            return b;
        float low = pcts[b.top];
        for (std::uint8_t i = 0; i < MEMBER_COUNT; ++i)
            if (up[i])
                low = std::min(low, pcts[i]);
        b.spread = pcts[b.top] - low;
        return b;
    }

    // TK3: the member the Blessing goes to on turn `turn` (0, 1, 2, ... in the order Thekal, Lor'Khan, Zath). A
    // member lying dead passes the turn to the next living one in the order (designer question 4); nobody living:
    // MEMBER_COUNT.
    inline Member BlessingTarget(std::uint32_t turn, std::array<bool, MEMBER_COUNT> const& up)
    {
        for (std::uint32_t k = 0; k < MEMBER_COUNT; ++k)
        {
            Member const m = static_cast<Member>((turn + k) % MEMBER_COUNT);
            if (up[m])
                return m;
        }
        return MEMBER_COUNT;
    }

    // TK17 heroic tiger phase: Thekal's turn is the tiger's own Blessing; the zealots' turns raise their spirits.
    enum class TigerTurn : std::uint8_t
    {
        Tiger,
        SpiritLorkhan,
        SpiritZath,
    };

    inline TigerTurn TigerTurnFor(std::uint32_t turn)
    {
        switch (turn % MEMBER_COUNT)
        {
            case MEMBER_LORKHAN: return TigerTurn::SpiritLorkhan;
            case MEMBER_ZATH: return TigerTurn::SpiritZath;
            default: return TigerTurn::Tiger;
        }
    }

    // The Blessing's period in phase 2: heroic keeps the 15 s turns (ruling 88), normal blesses the tiger every 45 s
    // (every turn is the tiger's there).
    inline std::uint32_t TigerBlessingEveryMs(bool heroic)
    {
        return heroic ? Tune::kBlessingEveryMs : Tune::kTigerBlessingEveryMs;
    }

    // TK5: the shield's amount a player (GAP-1: heroic a step above normal).
    constexpr std::uint32_t PrayerShieldPerPlayer(bool heroic)
    {
        return heroic ? Tune::kHeroicPrayerShieldPerPlayer : Tune::kPrayerShieldPerPlayer;
    }

    // The heroic shield's discharge points: true when the absorb left (of `full`) has reached half.
    inline bool ShieldAtHalf(std::uint32_t left, std::uint32_t full)
    {
        return full && std::uint64_t(left) * 100 <= std::uint64_t(full) * Tune::kDischargeAtPct;
    }

    // Rule 20: seconds to clear the last two members from the floor at `dps` (both zealots, the worst case: Thekal
    // falls first). Health per player x 20 x floor%.
    inline float FloorClearSeconds(std::uint32_t players, float floorPct, std::uint32_t dps, bool heroic)
    {
        if (!dps)
            return 0.f;
        float const pool = float(HealthPerPlayer(MEMBER_LORKHAN, heroic) + HealthPerPlayer(MEMBER_ZATH, heroic))
            * float(std::clamp<std::uint32_t>(players, 10, 40)) * floorPct / 100.f;
        return pool / float(dps);
    }

    // The next due time of a beat (RB-17): on its grid, never a burst of catch-ups after a stall.
    inline std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ---- TK1 the Blood Oath -----------------------------------------------------------------------------------------

    class OathBook
    {
    public:
        struct FallResult
        {
            bool accepted = false;      // false: already down, or the oath is over (all three fell together)
            bool allDown = false;       // all three lie dead now: the tiger rises
            bool windowOpened = false;  // the first to fall: Oathbound Fury starts
        };

        void Reset()
        {
            _down = { { false, false, false } };
            _downAt = { { 0, 0, 0 } };
            _brokenOaths = 0;
            _windowOpenAt = 0;
            _done = false;
        }

        FallResult Fall(Member m, std::uint32_t now)
        {
            FallResult r;
            if (m >= MEMBER_COUNT || _done || _down[m])
                return r;
            r.accepted = true;
            r.windowOpened = !AnyDown();
            if (r.windowOpened)
                _windowOpenAt = now;
            _down[m] = true;
            _downAt[m] = now;
            if (AllDown())
            {
                r.allDown = true;
                _done = true;
            }
            return r;
        }

        // The members whose 10 s ran out with the others not all dead: they rise (call Rise for each).
        std::array<bool, MEMBER_COUNT> DueRisers(std::uint32_t now) const
        {
            std::array<bool, MEMBER_COUNT> out = { { false, false, false } };
            if (_done)
                return out;
            for (std::uint8_t i = 0; i < MEMBER_COUNT; ++i)
                if (_down[i] && now - _downAt[i] >= Tune::kDownWindowMs)
                    out[i] = true;
            return out;
        }

        // A broken oath: `m` rises and every member takes a stack. Returns the stack count after it.
        std::uint32_t Rise(Member m)
        {
            if (m >= MEMBER_COUNT || !_down[m] || _done)
                return _brokenOaths;
            _down[m] = false;
            ++_brokenOaths;
            return _brokenOaths;
        }

        bool IsDown(Member m) const { return m < MEMBER_COUNT && _down[m]; }
        bool AnyDown() const { return _down[0] || _down[1] || _down[2]; }
        bool AllDown() const { return _down[0] && _down[1] && _down[2]; }
        bool Done() const { return _done; }
        std::uint32_t BrokenOaths() const { return _brokenOaths; }
        std::uint32_t DownAt(Member m) const { return m < MEMBER_COUNT ? _downAt[m] : 0; }
        std::uint32_t LeftMs(Member m, std::uint32_t now) const
        {
            if (!IsDown(m) || now - _downAt[m] >= Tune::kDownWindowMs)
                return 0;
            return Tune::kDownWindowMs - (now - _downAt[m]);
        }
        // Fury's clock: the first fall of the current window (the window closes when nobody lies dead).
        std::uint32_t WindowOpenAt() const { return _windowOpenAt; }
        std::array<bool, MEMBER_COUNT> Up() const { return { { !_down[0], !_down[1], !_down[2] } }; }
        std::uint32_t LivingCount() const
        {
            return std::uint32_t(!_down[0]) + std::uint32_t(!_down[1]) + std::uint32_t(!_down[2]);
        }

    private:
        std::array<bool, MEMBER_COUNT> _down = { { false, false, false } };
        std::array<std::uint32_t, MEMBER_COUNT> _downAt = { { 0, 0, 0 } };
        std::uint32_t _brokenOaths = 0;
        std::uint32_t _windowOpenAt = 0;
        bool _done = false;
    };

    // ---- rule 30: when do these beats meet --------------------------------------------------------------------------

    // The first time at which two beats (first, period) both fire; 0 when they never meet up to `until`.
    inline std::uint32_t BeatsMeet(std::uint32_t firstA, std::uint32_t everyA, std::uint32_t firstB,
        std::uint32_t everyB, std::uint32_t until)
    {
        if (!everyA || !everyB)
            return 0;
        for (std::uint32_t a = firstA; a <= until; a += everyA)
        {
            if (a < firstB)
                continue;
            if ((a - firstB) % everyB == 0)
                return a;
        }
        return 0;
    }
}

#endif
