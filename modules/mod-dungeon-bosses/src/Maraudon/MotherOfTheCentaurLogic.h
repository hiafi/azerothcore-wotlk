/*
 * mod-dungeon-bosses, Maraudon D9H: the hard mode Mother of the Centaur (Princess Theradras, heroic only, human only)
 * and Zaetar's Bound Spirit 302107, pure half (no engine headers; tests/mara_mother_of_the_centaur_test.cpp). WP-S0
 * pre-wired the stub (handoff section 3.2); D9H filled it. Build spec docs/dungeons/maraudon-rework.md (Mother of the
 * Centaur, S:1734-1830), handoff section 3.5 D9H digest, 3.6, 3.7, 3.8, 3.9, 3.11 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsMother (222910-223009), declared in apps/dbc-tools
 *             source/npcs/maraudon/theradras_hard_mode.py
 *   Tags      the GM drill's tags, inside kDrillTagsMother (1380-1399; bots never fight the hard mode)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the Khans' schedule, Blood of the Khans, the War Standard's haste, the Free trigger and the numbers the
 *             package raises on D9's Numbers (MotherNumbers, FreeNumbers; rule 136 checked by the host test)
 *
 *   Creatures kCreaturesMother 302100-302111: the five fight Khans 302100-302104, the War Standard 302105, Zaetar
 *             Freed 302106, Zaetar's Bound Spirit 302107 (npc_zaetar_bound_spirit), the inside ghosts of Gelk, Kolk
 *             and Magra 302108-302110 (copies of 12239-12241 at kGelkGhostSpot, kKolkGhostSpot, kMagraGhostSpot).
 *             The arming rules (HardModeArmCheck, HardModeOpen, HardModePull, HardModeLootLit, PickAmuletHolder) are
 *             the instance's, in MaraudonRework.h; this header consumes them. Engine hooks: TheradrasFight.h
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is TheradrasArena(); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_MOTHER_OF_THE_CENTAUR_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_MOTHER_OF_THE_CENTAUR_LOGIC_H

#include "MaraudonRework.h"
#include "TheradrasLogic.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace MotherOfTheCentaur
{
    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsMother;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsMother;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesMother;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_THERADRAS;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_THERADRAS;
    inline constexpr char kKey[] = "mother";                // the log key and `.dbtest mara mother`
    inline constexpr std::uint32_t kBoundSpiritEntry = MaraudonRework::NPC_ZAETAR_BOUND_SPIRIT;
    inline constexpr char kBoundSpiritKey[] = "bound";      // `.dbtest mara bound`

    // The script names theradras_hard_mode.cpp registers (bound by theradras_hard_mode.py).
    inline constexpr char kKhanScriptName[] = "npc_mara_mother_khan_rework";             // 302100-302104
    inline constexpr char kStandardScriptName[] = "npc_mara_war_standard_rework";        // 302105
    inline constexpr char kZaetarFreedScriptName[] = "npc_mara_zaetar_freed_rework";     // 302106
    inline constexpr char kGhostScriptName[] = "npc_mara_khan_ghost_rework";             // 302108-302110

    // Gossip and npc_text (the shared Q and D9H block: menus 5300068 on, texts 900192 on; D9H takes the first two of
    // each, free on the live DB, SELECT 2026-12-17). Rows in rev_theradras_hard_mode_maraudon.sql.
    inline constexpr std::uint32_t kBoundSpiritMenu = 5300068;
    inline constexpr std::uint32_t kBoundSpiritText = 900192;
    inline constexpr std::uint32_t kGhostMenu = 5300069;
    inline constexpr std::uint32_t kGhostText = 900193;

    // Stock: Manifest Spirit (the Amulet of Spirits' use, Spell.dbc 21960): the ghosts' stock SmartAI turns the ghost
    // into its Khan on this spell hit (smart_scripts 12239-12241 row 0, update_template with the level).
    inline constexpr std::uint32_t SPELL_STOCK_MANIFEST_SPIRIT = 21960;

    enum MotherOfTheCentaurSpells : std::uint32_t
    {
        SPELL_BLOOD_OF_THE_KHANS    = kSpellSlice.first + 0,    // 222910 +20% damage done a stack (her, the Khans)
        SPELL_MENDING_BAR           = kSpellSlice.first + 1,    // 222911 Gelk's 3 s kickable bar
        SPELL_MENDING_HEAL          = kSpellSlice.first + 2,    // 222912 4% of her health (SV 58)
        SPELL_STAMPEDE_BAR          = kSpellSlice.first + 3,    // 222913 Kolk's 2 s bar
        SPELL_STAMPEDE_HIT          = kSpellSlice.first + 4,    // 222914 the lane: resolve copy, Physical
        SPELL_STAMPEDE_LOOK         = kSpellSlice.first + 5,    // 222915 the run (SV 867)
        SPELL_SWEEP_BAR             = kSpellSlice.first + 6,    // 222916 Magra's 2 s bar
        SPELL_SWEEP_HIT             = kSpellSlice.first + 7,    // 222917 the cone: resolve copy, Physical
        SPELL_WAR_STANDARD_HASTE    = kSpellSlice.first + 8,    // 222918 +5% attack speed a stack
        SPELL_VOLLEY_LOOK           = kSpellSlice.first + 9,    // 222919 Veng's shot (SV 567)
        SPELL_VOLLEY_HIT            = kSpellSlice.first + 10,   // 222920 the circles: resolve copy, Physical
        SPELL_ZAETAR_ROOT           = kSpellSlice.first + 11,   // 222921 3 s root on her (mechanic Root)
        SPELL_ZAETAR_HEAL           = kSpellSlice.first + 12,   // 222922 5% of a player's health
        SPELL_BOUND_CALM            = kSpellSlice.first + 13,   // 222923 the Bound Spirit's calm (SV 94012)
    };
    inline constexpr std::uint32_t kSpellsUsed = 14;
    static_assert(SPELL_BOUND_CALM == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");
    static_assert(SPELL_BOUND_CALM <= kSpellSlice.last, "D9H's spells stay in its slice");

    // The GM drill's tags (G1 row 10, maraudon-mother; 1380-1386 are G1's published meanings) and the bars' own ids.
    enum MotherOfTheCentaurTags : std::uint32_t
    {
        TAG_MENDING         = kTagBlock.first + 0,      // 1380 Gelk's Mending not kicked (the heal landed)
        TAG_STAMPEDE        = kTagBlock.first + 1,      // 1381 Kolk's lane
        TAG_SWEEP           = kTagBlock.first + 2,      // 1382 Magra's cone
        TAG_STANDARD        = kTagBlock.first + 3,      // 1383 a War Standard still standing (the haste tick)
        TAG_VOLLEY          = kTagBlock.first + 4,      // 1384 Veng's circles
        TAG_KHAN            = kTagBlock.first + 5,      // 1385 a fight Khan still standing (Blood of the Khans)
        TAG_FREE            = kTagBlock.first + 6,      // 1386 Blood, Grief and Zaetar: the live-only beats
        TAG_BAR_MENDING     = kTagBlock.first + 7,      // 1387 BarLatch id (not a registry tag)
        TAG_BAR_STAMPEDE    = kTagBlock.first + 8,      // 1388 BarLatch id
        TAG_BAR_SWEEP       = kTagBlock.first + 9,      // 1389 BarLatch id
    };
    static_assert(TAG_BAR_SWEEP <= kTagBlock.last, "D9H's tags stay in its block");

    // creature_text: Theradras 12201 groups 10-19 are D9H's (TheradrasLogic.h kTextGroupHardModeFirst..Last); Zaetar
    // Freed 302106 and the Bound Spirit 302107 group 0. Rows in rev_theradras_hard_mode_maraudon.sql.
    enum MotherOfTheCentaurTexts : std::uint8_t
    {
        YELL_MOTHER_START   = Theradras::kTextGroupHardModeFirst + 0,   // 10 "My sons! Your mother calls!"
        EMOTE_KHAN_ARRIVES  = Theradras::kTextGroupHardModeFirst + 1,   // 11 "%s calls $n to her side!"
        EMOTE_MENDING       = Theradras::kTextGroupHardModeFirst + 2,   // 12 "%s's son $n mends her wounds..."
    };
    static_assert(EMOTE_MENDING <= Theradras::kTextGroupHardModeLast, "D9H's lines stay in groups 10-19");
    inline constexpr std::uint8_t kYellZaetarFree = 0;      // Zaetar Freed 302106: "Free! Free from my bonds at last!"
    inline constexpr std::uint8_t kWhisperBoundArmed = 0;   // the Bound Spirit 302107, to all: "No. Do not wake them."

    // ----------------------------------------------------------------------------------------------------------------
    // The Khans
    // ----------------------------------------------------------------------------------------------------------------
    enum class Khan : std::uint8_t
    {
        Gelk = 0,       // 10 s, Mother's Mending
        Kolk = 1,       // 40 s, Stampede
        Magra = 2,      // 70 s, Reaping Sweep
        Maraudos = 3,   // 100 s, War Standard
        Veng = 4,       // 130 s, Volley
    };
    inline constexpr std::uint32_t kKhanCount = 5;
    inline constexpr std::array<Khan, kKhanCount> kKhanOrder{ {
        Khan::Gelk, Khan::Kolk, Khan::Magra, Khan::Maraudos, Khan::Veng } };

    constexpr std::uint32_t Index(Khan k) { return std::uint32_t(k); }
    constexpr std::uint32_t KhanEntry(Khan k) { return MaraudonRework::NPC_FIGHT_KHAN_FIRST + Index(k); }

    constexpr char const* KhanName(Khan k)
    {
        return k == Khan::Gelk ? "gelk" : k == Khan::Kolk ? "kolk" : k == Khan::Magra ? "magra"
            : k == Khan::Maraudos ? "maraudos" : "veng";
    }

    // The Khan of a fight entry; false when `entry` is not one of 302100-302104.
    constexpr bool KhanOf(std::uint32_t entry, Khan& out)
    {
        if (entry < MaraudonRework::NPC_FIGHT_KHAN_FIRST || entry > MaraudonRework::NPC_FIGHT_KHAN_LAST)
            return false;
        out = Khan(entry - MaraudonRework::NPC_FIGHT_KHAN_FIRST);
        return true;
    }

    // The inside ghosts (section 7 #14 A) and the stock Khan each manifests into (12239-12241's SmartAI targets).
    constexpr std::uint32_t GhostKhanEntry(std::uint32_t ghostEntry)
    {
        return ghostEntry == MaraudonRework::NPC_SPIRIT_OF_GELK ? std::uint32_t(MaraudonRework::NPC_KHAN_GELK)
            : ghostEntry == MaraudonRework::NPC_SPIRIT_OF_KOLK ? std::uint32_t(MaraudonRework::NPC_KHAN_KOLK)
            : ghostEntry == MaraudonRework::NPC_SPIRIT_OF_MAGRA ? std::uint32_t(MaraudonRework::NPC_KHAN_MAGRA) : 0;
    }

    // The arrivals (NAVMESH 5.9: 28 yd from the Remains toward bearing 261, +-60, all dry floor; rule 140: room
    // coordinates, never relative to her). z is the Remains' floor; the engine half drops each on the floor filter's
    // cell (rule 133) and keeps this point when the filter refuses it. Facing the Remains.
    inline constexpr std::array<MaraudonRework::Point3, kKhanCount> kKhanArrivals{ {
        { 1.8f, 52.8f, -126.89f, 0.362f },      // Gelk
        { 10.2f, 41.1f, -126.89f, 0.883f },     // Kolk
        { 23.4f, 35.1f, -126.89f, 1.407f },     // Magra
        { 37.8f, 36.5f, -126.89f, 1.930f },     // Maraudos
        { 49.6f, 45.0f, -126.89f, 2.456f },     // Veng
    } };
    inline constexpr float kKhanArrivalYd = 28.f;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = MaraudonRework::Health::kMother;        // section 3.6
        inline constexpr std::uint32_t kFightKhanHealth = MaraudonRework::Health::kFightKhan;
        inline constexpr std::uint32_t kWarStandardHealth = MaraudonRework::Health::kWarStandard;

        // The Khans arrive on the fight's clock (S:1767-1770), never on her health.
        inline constexpr std::array<std::uint32_t, kKhanCount> kKhanAtMs{ { 10000, 40000, 70000, 100000, 130000 } };
        inline constexpr std::uint32_t kTrickFirstMs = 3000;        // a Khan's first trick after his arrival
        inline constexpr std::uint32_t kUpkeepMs = 1000;            // Blood, the haste, the Free check
        inline constexpr std::uint32_t kRetryMs = 1000;             // a trick with nobody to aim at, again in 1 s

        // Blood of the Khans: +20% damage a living Khan, her and his brothers (no design cap: five Khans at most).
        inline constexpr float kBloodPct = 20.f;
        inline constexpr std::uint32_t kBloodCeiling = kKhanCount;  // RB-121: the natural ceiling, logged

        // Gelk: Mother's Mending, a 3 s kickable bar every 12 s, heals her 4%.
        inline constexpr std::uint32_t kMendingEveryMs = 12000;
        inline constexpr std::uint32_t kMendingCastMs = 3000;
        inline constexpr float kMendingHealPct = 4.f;
        inline constexpr std::uint8_t kMendingKickPriority = 3;    // the only kick of the fight

        // Kolk: Stampede, every 10 s at the farthest player down a 6 yd lane, 2 s of warning, 80% (the tank too).
        inline constexpr std::uint32_t kStampedeEveryMs = 10000;
        inline constexpr std::uint32_t kStampedeCastMs = 2000;
        inline constexpr float kStampedeWidthYd = 6.f;
        inline constexpr float kStampedeOverrunYd = 5.f;
        inline constexpr float kStampedePct = 80.f;
        inline constexpr float kStampedeRayYd = 40.f;
        inline constexpr float kStampedeSpeed = 24.f;
        inline constexpr float kStampedeZToleranceYd = 4.f;    // the platform's rise (NAVMESH 5.9: 3.5 yd at 30 yd)

        // Magra: Reaping Sweep, every 8 s a 2 s frontal at a random player, the tank included, 80%.
        inline constexpr std::uint32_t kSweepEveryMs = 8000;
        inline constexpr std::uint32_t kSweepCastMs = 2000;
        inline constexpr float kSweepConeDeg = 90.f;
        inline constexpr float kSweepLengthYd = 10.f;
        inline constexpr float kSweepPct = 80.f;
        inline constexpr float kSweepPickYd = 40.f;            // the random player is picked within this of Magra

        // Maraudos: War Standard, a 15,000 banner every 20 s; while one stands every enemy gains a haste stack a
        // second (+5% attack speed each; RB-121 ceiling 20, logged); with none standing the stacks fall off.
        inline constexpr std::uint32_t kStandardEveryMs = 20000;
        inline constexpr float kStandardHastePct = 5.f;
        inline constexpr std::uint32_t kStandardHasteCeiling = 20;
        inline constexpr float kStandardScanYd = 150.f;

        // Veng: Volley, every 8 s three 8 yd circles under random players, the tank included, 2 s, 60%.
        inline constexpr std::uint32_t kVolleyEveryMs = 8000;
        inline constexpr std::uint32_t kVolleyWarnMs = 2000;
        inline constexpr std::uint32_t kVolleyCount = 3;
        inline constexpr float kVolleyYd = 8.f;
        inline constexpr float kVolleyPct = 60.f;

        // Free (the fifth Khan dead): every bond shatters (D9's ShatterAll: a Grief stack each), Grief every 5 s with
        // no design cap (RB-121 ceiling 40, D9's log), Zaetar roots her 3 s every 15 s and heals everyone 5% per 3 s.
        inline constexpr std::uint32_t kFreeGriefClockMs = 5000;
        inline constexpr std::uint32_t kFreeGriefCeiling = 40;
        inline constexpr std::uint32_t kZaetarRootFirstMs = 5000;
        inline constexpr std::uint32_t kZaetarRootEveryMs = 15000;
        inline constexpr std::uint32_t kZaetarRootMs = 3000;
        inline constexpr std::uint32_t kZaetarHealEveryMs = 3000;
        inline constexpr float kZaetarHealPct = 5.f;

        static_assert(kMendingCastMs >= kWarnFloorMs && kStampedeCastMs >= kWarnFloorMs
            && kSweepCastMs >= kWarnFloorMs && kVolleyWarnMs >= kWarnFloorMs, "rule 7: every warning at least 1.5 s");
        static_assert(kTrickFirstMs >= 1000 && kKhanAtMs[0] > 0, "a Khan never acts the tick he arrives");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (host-tested)
    // ----------------------------------------------------------------------------------------------------------------

    // The next Khan (index `summoned`) is due at `clockMs`.
    constexpr bool KhanDue(std::uint64_t clockMs, std::uint32_t summoned)
    {
        return summoned < kKhanCount && clockMs >= Tune::kKhanAtMs[summoned];
    }

    // Blood of the Khans: her stacks are the living Khans; a Khan's are his living brothers (S:1765 "her and his
    // brothers"). Never above the natural ceiling.
    constexpr std::uint32_t BloodStacks(std::uint32_t livingKhans, bool isKhan)
    {
        std::uint32_t const n = isKhan ? (livingKhans ? livingKhans - 1 : 0) : livingKhans;
        return n < Tune::kBloodCeiling ? n : Tune::kBloodCeiling;
    }

    // The War Standard's haste after one more second: a stack more while a banner stands (to the ceiling), none when
    // every banner is down.
    constexpr std::uint32_t HasteStacksAfterTick(std::uint32_t have, std::uint32_t bannersStanding)
    {
        if (!bannersStanding)
            return 0;
        return have + 1 < Tune::kStandardHasteCeiling ? have + 1 : Tune::kStandardHasteCeiling;
    }

    // Free: all five Khans have come and none lives.
    constexpr bool FreeReady(std::uint32_t summoned, std::uint32_t living)
    {
        return summoned >= kKhanCount && living == 0;
    }

    // A recurring beat: the next due time after `due` fired at `now` (never in the past).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint64_t now, std::uint32_t every)
    {
        std::uint64_t const next = due + every;
        return next > now ? next : now + every;
    }

    // OnEngage: "the sons hold the chains" (S:1757-1762): no cracking; Stone at column 0 (40%), Dust and Sight at their
    // third column. Every other heroic value carries over.
    inline Theradras::Numbers MotherNumbers(Theradras::Numbers n)
    {
        n.cracking = false;
        n.pinColumn = { { 0, 2, 2 } };
        return n;
    }

    // Free (S:1782-1786): Grief every 5 s, no design cap (the RB-121 ceiling stays at least the heroic's).
    inline Theradras::Numbers FreeNumbers(Theradras::Numbers n)
    {
        n.griefClockMs = Tune::kFreeGriefClockMs;
        n.griefCeiling = std::max(n.griefCeiling, Tune::kFreeGriefCeiling);
        return n;
    }

    // Rule 136 for the package's own numbers (the heroic has no Khans: each is checked against the spec's value).
    constexpr bool PackageNumbersAtLeastSpec()
    {
        return Tune::kHealth >= MaraudonRework::Health::kTheradras.heroic && Tune::kFightKhanHealth >= 50000
            && Tune::kWarStandardHealth >= 15000 && Tune::kBloodPct >= 20.f && Tune::kMendingHealPct >= 4.f
            && Tune::kMendingEveryMs <= 12000 && Tune::kStampedePct >= 80.f && Tune::kStampedeEveryMs <= 10000
            && Tune::kSweepPct >= 80.f && Tune::kSweepEveryMs <= 8000 && Tune::kStandardEveryMs <= 20000
            && Tune::kVolleyPct >= 60.f && Tune::kVolleyEveryMs <= 8000 && Tune::kVolleyCount >= 3
            && Tune::kFreeGriefClockMs <= 5000 && Tune::kZaetarRootEveryMs <= 15000
            && Tune::kZaetarHealEveryMs <= 3000 && Tune::kZaetarHealPct <= 5.f;
    }
    static_assert(PackageNumbersAtLeastSpec(), "rule 136: the package's numbers at least the spec's");
}

#endif
