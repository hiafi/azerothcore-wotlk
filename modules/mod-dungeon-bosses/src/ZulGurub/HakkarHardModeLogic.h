/*
 * mod-dungeon-bosses, Zul'Gurub D10H: Hakkar's hard mode, Aspects (heroic only): the pure, host-testable part (no
 * engine headers; tests/zg_hakkar_hard_mode_test.cpp). WP-D10H owns this file: the spell ids of its slice, its
 * creatures (the top of Hakkar's range), its texts (after D10's), its registry tags, every number of the aspects (rule
 * 12) and the rules the engine side calls: the drink order of the loa, which course runs in which cycle, the soak
 * window each drink asks for, Venom's clock, the Gaze, the Oath, the lanes' clip to the deck and the reward ladder.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## Hakkar", "### Hard mode" (HK9-HK18, rulings 9, 12, 13, 139-143),
 * the Build spec's HK rows; HANDOFF section 3.7.10, section 3.5 rules 1-40 (32, 33), section 7 #4 A, #7 A, #22 A,
 * Df-21, Df-22, Df-23 and section 10. The fight is D10's (boss_hakkar_rework, HakkarFight.h); this WP adds the aspects.
 * The units "as Mar'li's and Arlokk's" (SPEC Build spec) read their numbers from MarliLogic.h and ArlokkLogic.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_HAKKAR_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_HAKKAR_HARD_MODE_LOGIC_H

#include "ArlokkLogic.h"
#include "HakkarLogic.h"
#include "MarliLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace ZgHakkarHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_HAKKAR;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "hakkarhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesHakkar, from ZgHakkar::kHardModeCreatureFirst).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsHakkarHardMode;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesHakkar;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/hakkar_hard_mode.py declares the same ids; its test pins them)
    enum Spells : std::uint32_t
    {
        SPELL_SHRIEK_BAR        = kSpellSlice.first + 0,    // HK9 Deafening Shriek: the 2 s bar (look; no effect)
        SPELL_DEAFENED          = kSpellSlice.first + 1,    // HK9 silenced 6 s (casting when the bar ends)
        SPELL_DIVE_HIT          = kSpellSlice.first + 2,    // HK10 the lane: 90% (a copy of the resolve spell)
        SPELL_DIVE_KNOCKDOWN    = kSpellSlice.first + 3,    // HK10 the lane's rider: knocked down 2 s
        SPELL_DIVE_LOOK         = kSpellSlice.first + 4,    // HK10 the dive's Charge kit on him and the shade (look)
        SPELL_WAKE_BURN         = kSpellSlice.first + 5,    // HK10 the Burning Wake: 20% a second for 15 s (resolve)
        SPELL_NOXIOUS_FUMES     = kSpellSlice.first + 6,    // HK10 1% a second for 10 s a stack (a pool boiled away)
        SPELL_VENOM             = kSpellSlice.first + 7,    // HK11 1% every 3 s a stack, until the drink
        SPELL_BROOD_BITE        = kSpellSlice.first + 8,    // HK13 a latched Spawn of Shadra: 20% a second
        SPELL_OVER_THE_EDGE     = kSpellSlice.first + 9,    // HK14 dragged over the deck's edge: an outright kill
        SPELL_LACERATE          = kSpellSlice.first + 10,   // HK15 2% every 3 s a stack, the rest of the fight
        SPELL_OATH_RISE         = kSpellSlice.first + 11,   // HK16 an oathbound Son rises at full health (look)
        SPELL_MARK_HUNT         = kSpellSlice.first + 12,   // HK17 the Mark of Bethekk (the Hunt: one, flat)
        SPELL_MARK_GAZE         = kSpellSlice.first + 13,   // HK18 the three Marks of the Gaze (the ledger's holders)
        SPELL_PROWLER_BITE      = kSpellSlice.first + 14,   // HK17 a prowler's bite on its Mark: 10%
        SPELL_PROWLER_BURST     = kSpellSlice.first + 15,   // HK17 a dead prowler bursts: 50% (a copy of the resolve)
        SPELL_GAZE_MIRROR       = kSpellSlice.first + 16,   // HK18 the Gaze as a stack count on him (the mirror)
        SPELL_FEAST             = kSpellSlice.first + 17,   // HK18 the Gaze at 100: a Mark dies (an outright kill)
        SPELL_FED               = kSpellSlice.first + 18,   // HK18 his +25% damage done a stack, the rest of the fight
    };
    std::uint32_t constexpr kSpellCount = 19;

    // ---- creatures (hakkar_hard_mode.py; health by script, flat, at the pull's test scale) ----
    enum Creatures : std::uint32_t
    {
        NPC_SPAWN_OF_SHADRA     = ZgHakkar::kHardModeCreatureFirst + 0,    // 301493 HK13 the brood
        NPC_COCOON              = ZgHakkar::kHardModeCreatureFirst + 1,    // 301494 HK14 the cocoon (Vehicle 531)
        NPC_DRAGGER             = ZgHakkar::kHardModeCreatureFirst + 2,    // 301495 HK14 the dragging spider
        NPC_PROWLER             = ZgHakkar::kHardModeCreatureFirst + 3,    // 301496 HK17 Bethekk's prowler
        NPC_HIREEK_SHADE        = ZgHakkar::kHardModeCreatureFirst + 4,    // 301497 HK10 the second lane's flyer
    };
    std::uint32_t constexpr kCreatureCount = 5;

    // The ladder chest (section 7 #7 A; KT-R's chest contract; the template is this WP's rev).
    std::uint32_t constexpr GO_LADDER_CHEST = ZulGurubRework::GO_HAKKAR_LADDER_CHEST;

    // ---- texts (creature_text 14834; this WP's rev). D10's groups end at ZgHakkar::kLastText (13). ----
    enum Texts : std::uint8_t
    {
        TEXT_LOA_FIRST          = 14,   // "Hir'eek is mine!" ... "Bethekk is mine!": 14 + the loa (drink order)
        TEXT_SHRIEK             = 19,   // "%s shrieks with the voice of Hir'eek!" (emote)
        TEXT_DIVE               = 20,   // "%s spreads Hir'eek's wings and dives!" (emote)
        TEXT_WRAP               = 21,   // "Shadra's spiders wrap $n for the feast!" (emote)
        TEXT_OVER_THE_EDGE      = 22,   // "$n is dragged over the edge." (emote)
        TEXT_OATH               = 23,   // "The Sons of Hakkar swear Shirvallah's oath!" (emote)
        TEXT_OATH_RISE          = 24,   // "A Son of Hakkar rises. Its oath holds!" (emote)
        TEXT_HUNT               = 25,   // "Bethekk hunts $n." (emote)
        TEXT_GAZE_NARROWS       = 26,   // "Bethekk's eyes narrow." (emote)
        TEXT_FEAST              = 27,   // "Bethekk feasts on $n!" (emote)
    };
    std::uint8_t constexpr kFirstText = TEXT_LOA_FIRST;
    std::uint8_t constexpr kLastText = TEXT_FEAST;

    inline std::uint8_t LoaText(std::uint32_t loa)
    {
        return std::uint8_t(TEXT_LOA_FIRST + loa);
    }

    // ---- registry tags (mod-boss-mechanics ZulGurubDrillTags.h, Hakkar's block 390-429: tag = 390 + 2 x the HK
    // number, the odd one after it a second shape of the same mechanic; a shared-file request adds 410, 411, 424) ----
    std::uint32_t constexpr TAG_SHRIEK = 408;           // HK9 Quiet (kZgTagHireekShriek, BM-Z1)
    std::uint32_t constexpr TAG_DIVE = 410;             // HK10 the two dive lanes and the targets' spots
    std::uint32_t constexpr TAG_WAKE = 411;             // HK10 the Burning Wake on each lane
    std::uint32_t constexpr TAG_BURST = 424;            // HK17 a dead prowler's burst

    // ---- the ladder's lists. L-2 fills the two reference_loot_template entries and links them from his lootid at a
    // LootMode bit he never sets (DungeonKitLoot.h: an unreferenced entry is a boot error); the ids are this WP's
    // proposal at the top of the zul_gurub loot_reference block. The stock items below need no row. ----
    std::uint32_t constexpr kLadderHeroicListRef = 1700958;     // his heroic list (2 aspects and up)
    std::uint32_t constexpr kLadderHardModeListRef = 1700959;   // the six hard mode items (3 aspects and up)
    std::uint32_t constexpr kHardModeListSize = 6;              // Df-23: distinct, capped at the list
    // The grab bag (ruling 13, Df-22, gear stage Z13 B): Fiery Core (the T1 material), Illusion Dust and one of the six
    // rare-tier raw gems at random. The mounts (ruling 146, Df-23): the Swift Zulian Tiger, the Swift Razzashi Raptor.
    std::uint32_t constexpr kItemFieryCore = 17010;
    std::uint32_t constexpr kItemIllusionDust = 16204;
    inline constexpr std::array<std::uint32_t, 6> kGrabBagGems{ { 7910, 12800, 12361, 12799, 70827, 12364 } };
    inline constexpr std::array<std::uint32_t, 2> kLadderMounts{ { 19902, 19872 } };

    namespace Tune
    {
        // The heroic's health at every aspect count (SPEC "Hard mode": "fewer aspects make the same fight easier,
        // not shorter"); the Sons 5,500 a player (HM column of the Build spec).
        std::uint32_t constexpr kHealthPerPlayer = 1055000;
        std::uint32_t constexpr kSonHealthPerPlayer = 5500;

        // ---- Hir'eek (HK9, HK10) ----
        // The mark: at 5 s every cycle, a 2 s bar; anyone casting when it ends is silenced 6 s.
        std::uint32_t constexpr kShriekAtMs = 5000;
        std::uint32_t constexpr kShriekCastMs = 2000;
        std::uint32_t constexpr kDeafenedMs = 6000;
        // The course: at 15 and 35 s he leaves his tank and dives in two crossing lanes through two players, 8 yd
        // wide, 90% and a knockdown (2 s, Jeklik's); a 2 s warning. The targets are named 2 s before the lanes show
        // (the bots' walk to the aim: BM-Z3 PoolLaneAims, a 15 yd aim; rule 25). Each lane burns 15 s (the Burning
        // Wake, 20% a second: Jeklik's heroic wake, the spec names no number) and boils away every pool it crosses.
        std::uint32_t constexpr kDiveStrikeFirstMs = 15000;
        std::uint32_t constexpr kDiveStrikeSecondMs = 35000;
        std::uint32_t constexpr kDiveWarnMs = 2000;
        std::uint32_t constexpr kDiveAimLeadMs = 2000;          // the targets named this long before the lanes
        std::uint32_t constexpr kDiveLanes = 2;
        float constexpr kDiveWidthYd = 8.f;
        float constexpr kDiveLengthYd = 60.f;
        float constexpr kDiveAimYd = 15.f;
        float constexpr kDivePct = 90.f;
        std::uint32_t constexpr kKnockdownMs = 2000;
        float constexpr kDiveSpeed = 40.f;                      // yd/s, his charge along the first lane
        float constexpr kDiveEdgeInsetYd = 3.f;                 // he stops this far inside the deck's edge (rule 19)
        std::uint32_t constexpr kDiveReturnGraceMs = 1000;      // then back to his tank
        float constexpr kShadeHeightYd = 4.f;
        std::uint32_t constexpr kWakeMs = 15000;
        std::uint32_t constexpr kWakeTickMs = 1000;
        float constexpr kWakePct = 20.f;
        // BM-Z3 lane aims (its question 7's defaults): no pool crossed while 60% of the deck is clean; below it the
        // most floor back, 4 Fumes stacks a dive at most, 3 poisoned pools kept.
        std::uint32_t constexpr kDiveMaxStacks = 4;
        std::uint32_t constexpr kDiveKeepGood = 3;
        float constexpr kDiveBoilBelow = 0.6f;
        // Noxious Fumes (rulings 141, 142): every pool boiled away puts a stack on every player (a black one three),
        // 1% a second for 10 s, stacking and refreshed. Ceiling 20 (rule 26: 20% a second; the lane aims keep a dive
        // at 4).
        std::uint32_t constexpr kFumesHundredths = 100;
        std::uint32_t constexpr kFumesMs = 10000;
        std::uint32_t constexpr kFumesTickMs = 1000;
        std::uint32_t constexpr kFumesMaxStacks = 20;

        // ---- Hethiss (HK11, HK12) ----
        // The mark: every 3 s in a pool leaves a stack of Venom, 1% every 3 s each; only the drink takes them off.
        // Ceiling 20 (rule 26: a whole cycle hidden in a pool is 20 stacks).
        std::uint32_t constexpr kVenomEveryMs = 3000;
        std::uint32_t constexpr kVenomHundredths = 100;
        std::uint32_t constexpr kVenomTickMs = 3000;
        std::uint32_t constexpr kVenomMaxStacks = 20;
        // Bots: the soak window "as late as it can be" (BM-Z3 question 5: its model's worst walk is 4.6 s at 40).
        std::uint32_t constexpr kVenomLeadMs = 5000;
        // The course: a poisoned pool with anyone in it while he drinks grows 2 yd and keeps it (once a drink; the
        // ledger's MaxRadius 16 yd is the cap). Bots: out 1.5 s before the drink (BM-Z3's OutBy).
        float constexpr kSerpentGrowYd = 2.f;
        std::uint32_t constexpr kSerpentOutByMs = 1500;

        // ---- Shadra (HK13, HK14) ----
        // The mark: 1 Spawn of Shadra per 5 players with every wave of Sons, latched on a random player, 20% a second
        // until it is killed. Health as Mar'li's Spawn (SPEC Build spec: "as Mar'li's").
        std::uint32_t constexpr kBroodPerK = 5;
        std::uint32_t constexpr kBroodHealth = ZgMarli::Tune::kSpawnHealth;
        std::uint32_t constexpr kBroodBiteHundredths = 2000;
        float constexpr kBroodLatchYd = 5.f;
        float constexpr kBroodSpawnOffsetYd = 2.f;
        // The course: at 30 s 1 player per 5 is wrapped and dragged by a spider toward the nearest edge; one dragged
        // over the edge is dead. The cocoon as Mar'li's (Vehicle 531, 10,000 flat: cut free when it dies); the spider
        // as her Spawn (killed, the drag stops and it leaves a 4 yd pool: rulings 142, 143). The drag walks at
        // Mar'li's 2.5 yd/s from 2 s after the wrap.
        std::uint32_t constexpr kWrapAtMs = 30000;
        std::uint32_t constexpr kWrapPerK = 5;
        std::uint32_t constexpr kCocoonHealth = ZgMarli::Tune::kCocoonHealth;
        std::uint32_t constexpr kDraggerHealth = ZgMarli::Tune::kSpawnHealth;
        std::uint32_t constexpr kDragDelayMs = 2000;
        float constexpr kDragYdPerSec = 2.5f;                   // Mar'li's walk (marli.py DRAG_WALK_RATE 1.0)
        float constexpr kDraggerLeadYd = 2.f;
        float constexpr kSpiderPoolYd = 4.f;

        // ---- Shirvallah (HK15, HK16) ----
        // The mark: his melee leaves a stack of Lacerate on his tank, 2% every 3 s a stack, for the rest of the
        // fight. At most one stack a tank every 10 s (rule 26), at most 20 (13% a second at the ceiling).
        std::uint32_t constexpr kLacerateHundredths = 200;
        std::uint32_t constexpr kLacerateTickMs = 3000;
        std::uint32_t constexpr kLacerateEveryMs = 10000;
        std::uint32_t constexpr kLacerateMaxStacks = 20;
        // The course: the three Sons of a wave die within 10 s of each other or rise again at full health. Bots:
        // BM-Z1's kill together, leveled within 10%, held at 5% (Thekal's TK1 pattern).
        std::uint32_t constexpr kOathWindowMs = 10000;
        float constexpr kOathLevelPct = 10.f;
        float constexpr kOathFloorPct = 5.f;

        // ---- Bethekk (HK17, HK18) ----
        // The mark: one player (flat) carries the Mark of Bethekk, passed every 30 s (from 10 s after the pull, off
        // the drink and the wrap); 1 prowler per 10 players comes for the Marks every 20 s. A dead prowler bursts 2 s
        // later, Circle 6 yd, 50%. The prowler as Arlokk's (health, its bite 10% every 2 s).
        std::uint32_t constexpr kHuntMarks = 1;
        std::uint32_t constexpr kMarkFirstMs = 10000;
        std::uint32_t constexpr kMarkPassMs = 30000;
        std::uint32_t constexpr kProwlerFirstMs = 20000;
        std::uint32_t constexpr kProwlerEveryMs = 20000;
        std::uint32_t constexpr kProwlerPerK = 10;
        std::uint32_t constexpr kProwlerHealth = ZgArlokk::Tune::kProwlerHealth;
        std::uint32_t constexpr kProwlerBiteHundredths = 1000;
        std::uint32_t constexpr kProwlerBiteEveryMs = ZgArlokk::Tune::kBiteEveryMs;
        float constexpr kProwlerBiteYd = 5.f;
        std::uint32_t constexpr kBurstDelayMs = 2000;
        float constexpr kBurstRadiusYd = 6.f;
        float constexpr kBurstPct = 50.f;
        // The course: three Marks in place of one, hidden only inside a pool (a black one too). The Gaze rises 1 a
        // second for each Mark in the open and falls 1 a second while every Mark is hidden; at 100 a Mark dies and he
        // gains 25% damage done for the rest of the fight (10 stacks at most, rule 26), the Gaze back to 0.
        std::uint32_t constexpr kGazeMarks = 3;
        std::uint32_t constexpr kGazeMax = 100;
        std::uint32_t constexpr kGazeNarrowsAt = 75;
        std::uint32_t constexpr kFedPct = 25;
        std::uint32_t constexpr kFedMaxStacks = 10;
    }

    // Hard mode at least heroic on every value (mem:feedback_hard-mode-at-least-heroic).
    static_assert(Tune::kHealthPerPlayer >= ZgHakkar::Tune::kHeroicHealthPerPlayer, "HM health >= heroic");
    static_assert(Tune::kSonHealthPerPlayer >= ZgHakkar::Tune::kHeroicSonHealthPerPlayer, "HM Sons >= heroic");
    static_assert(Tune::kBurstPct >= ZgArlokk::Tune::kBurstPct, "the burst at least Arlokk's");
    static_assert(kFirstText == ZgHakkar::kLastText + 1, "D10H's texts follow D10's");

    // ---- the drink order (SPEC "The frame", ruling 141) ----

    inline bool HasLoa(std::uint32_t mask, std::uint32_t loa)
    {
        return loa < ZulGurubRework::kLoaCount && ((mask >> loa) & 1u) != 0;
    }

    // The loa he drinks at drink n (1-based): the n-th unbound loa in the fixed order (Hir'eek, Hethiss, Shadra,
    // Shirvallah, Bethekk), skipping the ones still bound; kLoaCount when none is left.
    inline std::uint32_t LoaAtDrink(std::uint32_t mask, std::uint32_t n)
    {
        std::uint32_t seen = 0;
        for (std::uint32_t loa = 0; loa < ZulGurubRework::kLoaCount; ++loa)
            if (HasLoa(mask, loa) && ++seen == n)
                return loa;
        return ZulGurubRework::kLoaCount;
    }

    // The drink (1-based) at which he drinks `loa` (0: never, it is bound).
    inline std::uint32_t DrinkOfLoa(std::uint32_t mask, std::uint32_t loa)
    {
        if (!HasLoa(mask, loa))
            return 0;
        std::uint32_t n = 0;
        for (std::uint32_t i = 0; i <= loa; ++i)
            n += HasLoa(mask, i) ? 1u : 0u;
        return n;
    }

    // A course runs in cycle `cycle` (drink n opens cycle n) once he has drunk the loa (`forced`: the GM's `loa`
    // command made it run now).
    inline bool CourseInCycle(std::uint32_t mask, std::uint32_t forced, std::uint32_t loa, std::uint32_t cycle)
    {
        if (HasLoa(forced, loa))
            return true;
        std::uint32_t const drink = DrinkOfLoa(mask, loa);
        return drink && cycle >= drink;
    }

    // A course that acts at a drink (the Serpent's Blood) runs at drink n when he drank the loa at an earlier drink.
    inline bool CourseAtDrink(std::uint32_t mask, std::uint32_t forced, std::uint32_t loa, std::uint32_t n)
    {
        if (HasLoa(forced, loa))
            return true;
        std::uint32_t const drink = DrinkOfLoa(mask, loa);
        return drink && n > drink;
    }

    // ---- the soak window each drink asks for (HakkarFight ConfigureDrink; BM-Z3 DrinkSpec) ----

    struct DrinkRule
    {
        std::uint32_t leadMs = ZgHakkar::Tune::kSoakLeadMs;     // HK11: shorter with Venom
        std::uint32_t outByMs = 0;                              // HK12: out before the drink once the course runs
        bool holdersStay = false;                               // HK18: the Marks stay hidden through this drink
    };

    // Venom (the mark) shortens every window; the Serpent's Blood (the course) closes it 1.5 s early; the Marks stay
    // in their pools through a drink unless the Serpent's Blood would grow them (BM-Z3 question 3), so the Gaze climbs
    // for 8 s only once both courses run ("how they meet").
    inline DrinkRule DrinkRuleFor(std::uint32_t mask, std::uint32_t forced, std::uint32_t n)
    {
        DrinkRule r;
        if (HasLoa(mask, ZulGurubRework::LOA_HETHISS))
            r.leadMs = Tune::kVenomLeadMs;
        bool const serpent = CourseAtDrink(mask, forced, ZulGurubRework::LOA_HETHISS, n);
        if (serpent)
            r.outByMs = Tune::kSerpentOutByMs;
        r.holdersStay = HasLoa(mask, ZulGurubRework::LOA_BETHEKK) && !serpent;
        return r;
    }

    // ---- the cycle's beats of the aspects (rule 30: one fired mask a cycle, as D10's) ----

    enum class HmBeat : std::uint8_t
    {
        Shriek,         // 5 s (the mark)
        DiveFirst,      // the targets named 4 s before the strike at 15 s (the course)
        Wrap,           // 30 s (the course)
        DiveSecond,     // 4 s before the strike at 35 s (the course)
    };
    std::size_t constexpr kHmBeatCount = 4;

    struct HmBeatAt
    {
        HmBeat beat;
        std::uint32_t offsetMs;
    };

    inline char const* HmBeatName(HmBeat b)
    {
        switch (b)
        {
            case HmBeat::Shriek: return "shriek";
            case HmBeat::DiveFirst: return "dive-1";
            case HmBeat::Wrap: return "wrap";
            case HmBeat::DiveSecond: return "dive-2";
        }
        return "?";
    }

    inline std::uint32_t DiveLeadMs()
    {
        return Tune::kDiveAimLeadMs + Tune::kDiveWarnMs;
    }

    inline std::vector<HmBeatAt> HmCycleBeats()
    {
        std::vector<HmBeatAt> out = {
            { HmBeat::Shriek, Tune::kShriekAtMs },
            { HmBeat::DiveFirst, Tune::kDiveStrikeFirstMs - DiveLeadMs() },
            { HmBeat::Wrap, Tune::kWrapAtMs },
            { HmBeat::DiveSecond, Tune::kDiveStrikeSecondMs - DiveLeadMs() },
        };
        std::stable_sort(out.begin(), out.end(),
            [](HmBeatAt const& a, HmBeatAt const& b) { return a.offsetMs < b.offsetMs; });
        return out;
    }

    // Whether a beat runs in cycle `cycle` with these aspects.
    inline bool HmBeatDue(HmBeat beat, std::uint32_t mask, std::uint32_t forced, std::uint32_t cycle)
    {
        switch (beat)
        {
            case HmBeat::Shriek:
                return HasLoa(mask, ZulGurubRework::LOA_HIREEK);
            case HmBeat::DiveFirst:
            case HmBeat::DiveSecond:
                return CourseInCycle(mask, forced, ZulGurubRework::LOA_HIREEK, cycle);
            case HmBeat::Wrap:
                return CourseInCycle(mask, forced, ZulGurubRework::LOA_SHADRA, cycle);
        }
        return false;
    }

    // The Hunt's clock on the fight time: the Marks passed at 10, 40, 70 s ... (cycle offsets 10 and 40).
    inline std::uint32_t NextMarkPassMs(std::uint32_t nowMs)
    {
        if (nowMs < Tune::kMarkFirstMs)
            return Tune::kMarkFirstMs;
        return Tune::kMarkFirstMs + ((nowMs - Tune::kMarkFirstMs) / Tune::kMarkPassMs + 1) * Tune::kMarkPassMs;
    }

    // ---- Venom's clock (HK11): every 3 s spent in a pool is a stack ----

    struct VenomClock
    {
        std::uint32_t ms = 0;

        // `dtMs` more in a pool; the stacks earned now.
        std::uint32_t Add(std::uint32_t dtMs)
        {
            ms += dtMs;
            std::uint32_t const n = ms / Tune::kVenomEveryMs;
            ms %= Tune::kVenomEveryMs;
            return n;
        }
    };

    // ---- the Gaze (HK18) ----

    // One second: +1 for each living Mark in the open; else -1 (every Mark hidden, or none alive); 0..max.
    inline std::uint32_t GazeStep(std::uint32_t value, std::uint32_t open, std::uint32_t max = Tune::kGazeMax)
    {
        if (open)
            return std::min(max, value + open);
        return value ? value - 1 : 0;
    }

    // Seconds from `value` to the Feast with `open` Marks in the open (0: never).
    inline std::uint32_t SecondsToFeast(std::uint32_t value, std::uint32_t open)
    {
        if (!open)
            return 0;
        std::uint32_t const left = value >= Tune::kGazeMax ? 0 : Tune::kGazeMax - value;
        return (left + open - 1) / open;
    }

    // ---- the Oath (HK16) ----

    struct OathMember
    {
        std::uint64_t son = 0;
        std::uint32_t wave = 0;
        bool fallen = false;
        std::uint32_t fallenAt = 0;
    };

    enum class OathVerdict : std::uint8_t
    {
        Holding,        // someone still stands, nobody's 10 s are up
        Kept,           // every living member of the wave lies fallen: they all die
        Rise,           // a member's 10 s are up first: it rises at full health
    };

    // The wave's verdict now. `rise` gets the members whose window ran out (Rise).
    inline OathVerdict JudgeOath(std::vector<OathMember> const& members, std::uint32_t wave, std::uint32_t nowMs,
        std::vector<std::uint64_t>* rise = nullptr)
    {
        bool any = false;
        bool allDown = true;
        std::vector<std::uint64_t> due;
        for (OathMember const& m : members)
        {
            if (m.wave != wave)
                continue;
            any = true;
            if (!m.fallen)
                allDown = false;
            else if (nowMs >= m.fallenAt + Tune::kOathWindowMs)
                due.push_back(m.son);
        }
        if (!any)
            return OathVerdict::Holding;
        if (allDown)
            return OathVerdict::Kept;
        if (!due.empty())
        {
            if (rise)
                *rise = std::move(due);
            return OathVerdict::Rise;
        }
        return OathVerdict::Holding;
    }

    // ---- the dive lanes ----

    // How far along a lane from (ox, oy) at `bearing` he can charge and stay on the deck `insetYd` inside its edges
    // (the outline and the block), in 1 yd steps, up to `length`. 0 when the first yard already leaves it.
    inline float LaneOnDeckYd(float ox, float oy, float bearing, float length, float insetYd)
    {
        float const c = std::cos(bearing);
        float const s = std::sin(bearing);
        float ok = 0.f;
        for (float d = 1.f; d <= length; d += 1.f)
        {
            float const x = ox + c * d;
            float const y = oy + s * d;
            if (!ZgHakkar::OnDeck(x, y) || ZgHakkar::EdgeDistance(x, y) < insetYd)
                break;
            ok = d;
        }
        return ok;
    }

    // A lane straight through a point (the fallback when the ledger gives no aim): the bearing from the origin.
    inline float BearingTo(float ox, float oy, float tx, float ty)
    {
        return std::atan2(ty - oy, tx - ox);
    }

    // ---- the Wrap's drag (HK14) ----

    // The nearest point of the deck's outer edge that is a drop: the outline sampled every yard, the stair heads' 12
    // yd left out (the stairs lead down, they are no drop: NAVMESH 10, D10's kSonStairClearYd).
    inline ZgHakkar::Vec2 NearestDropPoint(float x, float y)
    {
        ZgHakkar::Vec2 best = ZgHakkar::NearestOutlinePoint(x, y);
        float bestD = -1.f;
        std::size_t const n = ZgHakkar::kDeckOutline.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            ZgHakkar::Vec2 const a = ZgHakkar::kDeckOutline[i];
            ZgHakkar::Vec2 const b = ZgHakkar::kDeckOutline[(i + 1) % n];
            float const len = std::hypot(b.x - a.x, b.y - a.y);
            std::size_t const steps = std::max<std::size_t>(1, std::size_t(len));
            for (std::size_t k = 0; k <= steps; ++k)
            {
                float const t = float(k) / float(steps);
                ZgHakkar::Vec2 const p{ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
                bool nearStair = false;
                for (ZgHakkar::Vec2 const& st : ZgHakkar::kStairHeads)
                    if (std::hypot(p.x - st.x, p.y - st.y) < ZgHakkar::Tune::kSonStairClearYd)
                        nearStair = true;
                if (nearStair)
                    continue;
                float const d = std::hypot(p.x - x, p.y - y);
                if (bestD < 0.f || d < bestD)
                {
                    bestD = d;
                    best = p;
                }
            }
        }
        return best;
    }

    // Where the drag's walk ends: `stopShortYd` before the drop point, on the line from (x, y) (the floor's z is the
    // engine's).
    inline ZgHakkar::Vec2 DragEnd(float x, float y, float stopShortYd = 0.5f)
    {
        ZgHakkar::Vec2 const e = NearestDropPoint(x, y);
        float const d = std::hypot(e.x - x, e.y - y);
        if (d <= stopShortYd)
            return { x, y };
        float const t = (d - stopShortYd) / d;
        return { x + (e.x - x) * t, y + (e.y - y) * t };
    }

    // Seconds the spider needs from (x, y) to the nearest drop at the drag's pace.
    inline float DragSeconds(float x, float y)
    {
        ZgHakkar::Vec2 const e = NearestDropPoint(x, y);
        return std::hypot(e.x - x, e.y - y) / Tune::kDragYdPerSec;
    }

    // ---- picks ----

    struct MarkCandidate
    {
        std::uint64_t guid = 0;
        bool tank = false;          // a tank spec (marked only when nobody else is left)
        bool markedNow = false;     // holds a Mark now (passed on to someone new first)
        bool markedBefore = false;  // has held one this fight (new players first)
    };

    // `count` Marks from the candidates (his tank and the held are already out): new players first, then those who
    // held one before but not now, then the current holders, tanks last in each tier; random inside a tier
    // (`rand(n)` returns [0, n)).
    template <class Rand>
    std::vector<std::uint64_t> PickMarks(std::vector<MarkCandidate> candidates, std::uint32_t count, Rand&& rand)
    {
        for (std::size_t i = candidates.size(); i > 1; --i)
            std::swap(candidates[i - 1], candidates[std::size_t(rand(std::uint32_t(i)))]);
        auto tier = [](MarkCandidate const& c)
        {
            std::uint32_t const t = c.markedNow ? 2u : c.markedBefore ? 1u : 0u;
            return t + (c.tank ? 3u : 0u);
        };
        std::stable_sort(candidates.begin(), candidates.end(),
            [&](MarkCandidate const& a, MarkCandidate const& b) { return tier(a) < tier(b); });
        std::vector<std::uint64_t> out;
        for (MarkCandidate const& c : candidates)
        {
            if (out.size() >= count)
                break;
            out.push_back(c.guid);
        }
        return out;
    }

    // ---- the reward ladder (rulings 12, 13; Df-21, Df-22, Df-23; section 7 #7 A) ----

    // "Per 10 players" on the held count (unclamped, as the loot count), rounded down, at least 1.
    inline std::uint32_t PerTen(std::uint32_t held)
    {
        return std::max<std::uint32_t>(1, held / 10);
    }

    struct Ladder
    {
        std::uint32_t aspects = 0;
        std::uint32_t perTen = 1;
        std::uint32_t grabBags = 0;         // 1 aspect and up: each a Fiery Core, an Illusion Dust and a gem
        std::uint32_t heroicItems = 0;      // 2 aspects and up: 1 per 10 from his heroic list
        std::uint32_t hardModeItems = 0;    // 3 / 4 / 5 aspects: 1 / 2 / 3 per 10, distinct, at most the list's 6
        std::uint32_t mounts = 0;           // 4 / 5 aspects: 1 / 2 per 10, with repeats
        bool title = false;                 // 5 aspects: Godslayer to every player on the map
    };

    // The ladder is cumulative below 3 aspects (ruling 13 "adds"); the hard mode items and mounts are the rung's own
    // (ruling 12: 3 aspects 1 item per 10, 4 aspects 2 items and 1 mount per 10, 5 aspects 3 items and 2 mounts).
    inline Ladder LadderFor(std::uint32_t aspects, std::uint32_t held)
    {
        Ladder l;
        l.aspects = std::min<std::uint32_t>(aspects, ZulGurubRework::kLoaCount);
        l.perTen = PerTen(held);
        if (l.aspects >= 1)
            l.grabBags = l.perTen;
        if (l.aspects >= 2)
            l.heroicItems = l.perTen;
        if (l.aspects >= 3)
            l.hardModeItems = std::min(kHardModeListSize, l.perTen * (l.aspects - 2));
        if (l.aspects >= 4)
            l.mounts = l.perTen * (l.aspects - 3);
        l.title = l.aspects >= ZulGurubRework::kLoaCount;
        return l;
    }

    // Chest rows the ladder asks (a grab bag is three rows).
    inline std::uint32_t LadderRows(Ladder const& l)
    {
        return l.grabBags * 3 + l.heroicItems + l.hardModeItems + l.mounts;
    }

    // ---- rule 30: when do the beats meet (the report's table; the host test checks it) ----

    struct Window
    {
        std::uint32_t from = 0;
        std::uint32_t to = 0;       // exclusive
    };

    inline bool Overlaps(Window a, Window b)
    {
        return a.from < b.to && b.from < a.to;
    }

    inline Window ShriekWindow()
    {
        return { Tune::kShriekAtMs, Tune::kShriekAtMs + Tune::kShriekCastMs };
    }

    inline Window DiveWarnWindow(std::uint32_t strikeMs)
    {
        return { strikeMs - Tune::kDiveWarnMs, strikeMs };
    }

    inline Window WakeWindow(std::uint32_t strikeMs)
    {
        return { strikeMs, strikeMs + Tune::kWakeMs };
    }

    // The drink [0, 8 s) of each cycle, and the soak window [60 - lead, 60 - outBy) before the next.
    inline Window DrinkWindow()
    {
        return { 0, ZgHakkar::Tune::kDrinkMs };
    }

    inline Window SoakWindow(DrinkRule const& r)
    {
        return { ZgHakkar::Tune::kCycleMs - r.leadMs, ZgHakkar::Tune::kCycleMs - r.outByMs };
    }
}

#endif
