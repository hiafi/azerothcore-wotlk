/*
 * mod-dungeon-bosses, Sunken Temple D6H: Wake the Dreamer (the Shade's hard mode), pure half (no engine headers;
 * tests/sunk_wake_the_dreamer_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md "Hard mode" (S:1419-1465),
 * handoff section 3.5 D6H digest, 3.6, 3.7, 3.8 and section 10; D6's hooks in ShadeFight.h (D6-SHADEFIGHT-READY.txt).
 *
 *   Spells    the WP's ids, inside kSpellsShadeHardMode (224160-224239), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/shade_hard_mode.py
 *   Tags      G1's numbers (G1-TAGS-READY.txt), inside kDrillTagsShadeHardMode (1530-1539)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the waves, stage 2, the beds, the holds, the Lull's timing, the font's refusals (pure, host-tested)
 *   Budget    rule 20: the spec's stage budgets as static_asserts
 *
 *   Creatures kCreaturesShadeHardMode 302175-302189 (the brood: Wyrmkin, Wanderer, Scalebane)
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot). Every time is the fight's clock (ms
 * since the pull, ShadeFight::ClockMs).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WAKE_THE_DREAMER_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WAKE_THE_DREAMER_LOGIC_H

#include "ShadeOfEranikusLogic.h"
#include "SunkenTempleRework.h"
#include <array>
#include <cstdint>

namespace WakeTheDreamer
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesShadeHardMode;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsShadeHardMode;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_SHADE;
    inline constexpr std::uint32_t kKillSlot = SunkenTempleRework::SLOT_HM_SHADE;     // the instance writes it
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_SHADE_OF_ERANIKUS;
    inline constexpr std::uint32_t kFontEntry = SunkenTempleRework::GO_ESSENCE_FONT;
    inline constexpr char kKey[] = "shadehm";               // the log key and `.dbtest sunk shadehm`

    // SPELL_<NAME> = kSpellSlice.first + n (shade_hard_mode.py declares the same ids).
    enum WakeTheDreamerSpells : std::uint32_t
    {
        SPELL_HM_LULL_BAR       = kSpellSlice.first + 0,    // Wyrmkin: Lull, the 2.5 s kickable bar (SV 87, Sleep)
        SPELL_HM_DRINK_LOOK     = kSpellSlice.first + 1,    // Wanderer: the drink's look as a cloud goes (SV 101)
        SPELL_HM_CLEAVE         = kSpellSlice.first + 2,    // Scalebane: Cleave's hit (resolve copy, Physical)
        SPELL_HM_CLEAVE_LOOK    = kSpellSlice.first + 3,    // Scalebane: Cleave's swing at the resolve (SV 219)
        SPELL_HM_SUNDER         = kSpellSlice.first + 4,    // Scalebane: its tank's armor cut (stacks)
    };
    inline constexpr std::uint32_t kSpellsUsed = 5;
    static_assert(SPELL_HM_SUNDER == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");
    static_assert(SPELL_HM_SUNDER <= kSpellSlice.last, "the spells stay inside the slice");

    // The brood (spec "New entries on the looks of his stock children"), from the west opening (section 7 #19 A).
    enum WakeTheDreamerCreatures : std::uint32_t
    {
        NPC_HM_WYRMKIN      = kCreatureSlice.first + 0,     // 302175 npc_shade_hm_wyrmkin_rework (Wyrmkin 5280's look)
        NPC_HM_WANDERER     = kCreatureSlice.first + 1,     // 302176 npc_shade_hm_wanderer_rework (Wanderer 5283's)
        NPC_HM_SCALEBANE    = kCreatureSlice.first + 2,     // 302177 npc_shade_hm_scalebane_rework (Scalebane 5277's)
    };
    static_assert(NPC_HM_SCALEBANE <= kCreatureSlice.last, "the creatures stay inside the slice");

    constexpr bool IsBrood(std::uint32_t entry)
    {
        return entry == NPC_HM_WYRMKIN || entry == NPC_HM_WANDERER || entry == NPC_HM_SCALEBANE;
    }

    // creature_text groups of 5709 (D6 owns 0-9; the rev rev_shade_hard_mode_sunken_temple.sql writes these).
    enum WakeTheDreamerTexts : std::uint8_t
    {
        YELL_HM_WAKE    = 10,   // the font is used: "Who wakes the dreamer? No. No! I was not to be woken!"
        YELL_HM_BROOD   = 11,   // a wave: "Come, my children!"
        YELL_HM_STAGE2  = 12,   // stage 2: "I am awake. And the Nightmare is awake with me."
    };
    static_assert(YELL_HM_WAKE > ShadeOfEranikus::kTextGroupLastD6, "D6H's groups follow D6's");

    // G1-TAGS-READY.txt (FINAL): the same numbers for the same mechanics.
    enum WakeTheDreamerTags : std::uint32_t
    {
        TAG_HM_BED          = kTagBlock.first + 0,  // 1530 stage 2 bed: a count-1 Soak where an add died, group (log)
        TAG_HM_LULL         = kTagBlock.first + 1,  // 1531 a Wyrmkin's Lull not kicked, group
        TAG_HM_CLEAVE       = kTagBlock.first + 2,  // 1532 a Scalebane's Cleave (Frontal on its tank), gated
        TAG_HM_WANDERER     = kTagBlock.first + 3,  // 1533 a Wanderer reaching a cloud, group
        TAG_HM_BROOD        = kTagBlock.first + 4,  // 1534 a brood add still standing (kill body), group
        TAG_HM_HOLDS        = kTagBlock.first + 5,  // 1535 held kills (HoldEntry at 20%), brood waves, live-only
        TAG_HM_LULL_BAR     = kTagBlock.first + 6,  // 1536 the Lull bar's BarLatch id, live-only
    };
    static_assert(TAG_HM_BED == 1530 && TAG_HM_HOLDS == 1535, "G1-TAGS-READY");
    static_assert(TAG_HM_LULL_BAR <= kTagBlock.last, "the tags stay inside the block");

    namespace Visuals
    {
        inline constexpr std::uint32_t kStage2BodyCdi = 2717;      // V's SH_HM_BODY_CDI (DragonSkin1Green, alpha 255)
        inline constexpr float kStage2BodyScale = 0.8f;             // V's SH_HM_BODY_SCALE
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = SunkenTempleRework::Health::kShadeHardMode;
        inline constexpr std::uint32_t kTickMs = ShadeOfEranikus::Tune::kTickMs;

        // The heroic fight with 20 s clouds; stage 2 at 40%.
        inline constexpr std::uint32_t kCloudLifeMs = 20000;
        inline constexpr float kStage2Pct = 40.f;

        // Stage 2's beds: every dead Nightmare, whelp or brood add leaves a one-sleeper cloud for 15 s, armed at once.
        inline constexpr std::uint32_t kBedLifeMs = 15000;
        inline constexpr std::uint32_t kBedArmMs = 0;

        // The holds (P4, stage 2): a bed-giving add is held at 20% until the next Nightmare is this close (spec 15 s;
        // 14 s so a bed made at the release still outlives the landing: designer question 1).
        inline constexpr float kHoldPct = 20.f;
        inline constexpr std::uint32_t kHoldReleaseMs = 14000;

        // The brood waves: with his sleeps at 30, 75 and 120 s and at 165 s (he no longer sleeps by then).
        inline constexpr std::uint32_t kWaveCount = 4;
        inline constexpr std::uint32_t kWyrmkinHealth = 15000;
        inline constexpr std::uint32_t kWandererHealth = 15000;
        inline constexpr std::uint32_t kScalebaneHealth = 30000;
        inline constexpr float kWaveSpacingYd = 4.f;               // the adds stand this far apart along the opening

        // Wyrmkin: Lull, a 2.5 s kickable bar every 12 s; landed, a random player sleeps 2 s (Restless after).
        inline constexpr std::uint32_t kLullCastMs = 2500;
        inline constexpr std::uint32_t kLullEveryMs = 12000;
        inline constexpr std::uint32_t kLullFirstMs = 5000;         // after the Wyrmkin arrives
        inline constexpr std::uint8_t kLullKickPriority = 3;        // above the Roar's 2 (the overload: kill it first)

        // Wanderer: walks to the nearest cloud and drinks it (the cloud goes; its sleeper sleeps on to the end).
        inline constexpr float kWandererSpeed = 5.f;                // yd/s (designer question 2)
        inline constexpr float kWandererReachYd = 3.f;              // inside the 5 yd cloud
        inline constexpr std::uint32_t kWandererPickMs = 500;       // the re-pick and the target check
        inline constexpr std::uint32_t kDrinkPauseMs = 1500;        // after a drink, before the next walk

        // Scalebane: Cleave, a 90 degree 8 yd Frontal on its tank every 8 s, 50% Weakened; landed, its tank's armor
        // -8% a stack (the technical ceiling 5 stacks, logged, RB-121), 15 s.
        inline constexpr std::uint32_t kCleaveFirstMs = 4000;
        inline constexpr std::uint32_t kCleaveEveryMs = 8000;
        inline constexpr std::uint32_t kCleaveWarnMs = 2000;
        inline constexpr float kCleaveArcDeg = 90.f;
        inline constexpr float kCleaveLengthYd = 8.f;
        inline constexpr float kCleavePct = 50.f;
        inline constexpr std::int32_t kSunderArmorPct = 8;
        inline constexpr std::uint32_t kSunderMaxStacks = 5;
        inline constexpr std::uint32_t kSunderMs = 15000;

        static_assert(kCleaveWarnMs >= kWarnFloorMs, "rule 7");
        static_assert(kLullCastMs >= kWarnFloorMs, "rule 7: a kick needs the time to land");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Wave k arrives (0-based): with his k-th sleep (30, 75, 120 s) and at 165 s; none after the fourth.
    constexpr std::uint64_t WaveAt(std::uint32_t k)
    {
        return ShadeOfEranikus::DreamerSleepAt(k);
    }

    struct WaveMix
    {
        std::uint32_t wyrmkin = 0;
        std::uint32_t wanderer = 0;
        std::uint32_t scalebane = 0;

        constexpr std::uint32_t Count() const { return wyrmkin + wanderer + scalebane; }
    };

    // The spec's table (decision 48 A): a Wyrmkin; a Wyrmkin and a Wanderer; a Scalebane and a Wyrmkin; a Scalebane
    // and two Wyrmkin.
    constexpr WaveMix WaveOf(std::uint32_t k)
    {
        switch (k)
        {
            case 0: return { 1, 0, 0 };
            case 1: return { 1, 1, 0 };
            case 2: return { 1, 0, 1 };
            case 3: return { 2, 0, 1 };
            default: return {};
        }
    }

    constexpr std::uint32_t WaveHealth(std::uint32_t k)
    {
        WaveMix const m = WaveOf(k);
        return m.wyrmkin * Tune::kWyrmkinHealth + m.wanderer * Tune::kWandererHealth
            + m.scalebane * Tune::kScalebaneHealth;
    }

    constexpr std::uint32_t BroodHealth(std::uint32_t entry)
    {
        switch (entry)
        {
            case NPC_HM_WYRMKIN: return Tune::kWyrmkinHealth;
            case NPC_HM_WANDERER: return Tune::kWandererHealth;
            case NPC_HM_SCALEBANE: return Tune::kScalebaneHealth;
            default: return 0;
        }
    }

    // The i-th add of a wave (0-based) stands this far along the opening from its middle: 0, +s, -s, +2s ...
    constexpr float WaveOffsetYd(std::uint32_t i)
    {
        if (i == 0)
            return 0.f;
        float const step = float((i + 1) / 2) * Tune::kWaveSpacingYd;
        return (i % 2) ? step : -step;
    }

    // He wakes: stage 2 at 40% (once; never back).
    constexpr bool Stage2Due(bool inStage2, float healthPct)
    {
        return !inStage2 && healthPct <= Tune::kStage2Pct;
    }

    // An add whose death leaves a stage 2 bed: his whelps, the personal Nightmares and the brood (not the Dreamwalker:
    // he no longer sleeps, S:1452).
    constexpr bool GivesBed(std::uint32_t entry)
    {
        return entry == ShadeOfEranikus::NPC_SH_WHELP || entry == ShadeOfEranikus::NPC_SH_NIGHTMARE || IsBrood(entry);
    }

    constexpr bool BedWanted(bool inStage2, std::uint32_t entry, bool insideRoom)
    {
        return inStage2 && insideRoom && GivesBed(entry);
    }

    // A bed made at `madeAt` is a shelter for the Nightmare landing at `nightmareAt`: alive past the landing by D6's
    // margin and made before the bar starts (D6 registers the Soaks at the cast start; a bed made during the 4 s bar
    // shelters a player who steps in, but carries no Soak: a request to D6 in the report).
    constexpr bool BedShelters(std::uint64_t madeAt, std::uint64_t nightmareAt)
    {
        return madeAt + Tune::kBedLifeMs >= nightmareAt + ShadeOfEranikus::Tune::kCloudAliveMarginMs
            && madeAt + ShadeOfEranikus::Tune::kNightmareCastMs <= nightmareAt;
    }

    // The holds release this close to a Nightmare: a kill at the release still makes a shelter, and the window opens
    // before the bar.
    static_assert(BedShelters(0, Tune::kHoldReleaseMs), "a bed made at the hold's release shelters");
    static_assert(Tune::kHoldReleaseMs > ShadeOfEranikus::Tune::kNightmareCastMs, "the release opens before the bar");

    // The held entries (stage 2): the bed givers a group may hold at 20%, not the Wanderer (it eats the beds).
    inline constexpr std::array<std::uint32_t, 4> kHeldEntries{ { ShadeOfEranikus::NPC_SH_WHELP,
        ShadeOfEranikus::NPC_SH_NIGHTMARE, NPC_HM_WYRMKIN, NPC_HM_SCALEBANE } };

    // A Lull landing at `landAt` shelters its target from the Nightmare landing at `nightmareAt` (asleep through it,
    // with the 90% cut): a gift, not a cost.
    constexpr bool LullShelters(std::uint64_t landAt, std::uint64_t nightmareAt)
    {
        return landAt <= nightmareAt
            && nightmareAt - landAt <= ShadeOfEranikus::Tune::kSleepMs + Tune::kTickMs;
    }

    // The Lull due at `dueAt` starts then, unless it would shelter: then it waits to land a tick after the Nightmare.
    constexpr std::uint64_t LullStartAt(std::uint64_t dueAt, std::uint64_t nightmareAt)
    {
        if (!LullShelters(dueAt + Tune::kLullCastMs, nightmareAt))
            return dueAt;
        return nightmareAt + Tune::kTickMs - Tune::kLullCastMs;
    }

    // The Scalebane's armor cut after one more Cleave: capped (RB-121 ceiling, logged once).
    constexpr std::uint32_t SunderAfter(std::uint32_t stacks)
    {
        return stacks < Tune::kSunderMaxStacks ? stacks + 1 : Tune::kSunderMaxStacks;
    }

    constexpr std::int32_t SunderArmorPct(std::uint32_t stacks)
    {
        return std::int32_t(stacks) * Tune::kSunderArmorPct;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The font (go_essence_font_wake.cpp): who sees the option, and what a refused select says.
    // ----------------------------------------------------------------------------------------------------------------
    enum FontActions : std::uint32_t
    {
        kActionWake = 1001,     // GOSSIP_ACTION_INFO_DEF + 1
        kActionSleep = 1002,
    };

    // The option shows to a living human out of combat while the instance holds it open (heroic, the Shade neither
    // fighting nor DONE); everyone else gets the font's stock use (its quest).
    constexpr bool FontOffersOption(bool open, bool bot, bool alive, bool inCombat)
    {
        return open && !bot && alive && !inCombat;
    }

    constexpr std::uint32_t ActionFor(bool armed)
    {
        return armed ? kActionSleep : kActionWake;
    }

    // The flag the action asks for (0 / 1; 2: not the font's action).
    constexpr std::uint32_t WantedFor(std::uint32_t action)
    {
        return action == kActionWake ? 1u : action == kActionSleep ? 0u : 2u;
    }

    constexpr char const* RefusalNotice(SunkenTempleRework::ArmCheck c)
    {
        switch (c)
        {
            case SunkenTempleRework::ArmCheck::NotHeroic:
                return "The font is still. Only a heroic dream can be woken.";
            case SunkenTempleRework::ArmCheck::InCombat:
                return "You cannot do that while in combat.";
            case SunkenTempleRework::ArmCheck::Fighting:
                return "The dreamer is already awake and fighting.";
            case SunkenTempleRework::ArmCheck::Done:
                return "The dreamer is gone. There is nothing left to wake.";
            default:
                return "The font does not answer.";
        }
    }

    inline constexpr char kOptionWake[] = "Wake the dreamer.";
    inline constexpr char kOptionSleep[] = "Let the dreamer sleep.";
    inline constexpr char kConfirmWake[] = "Wake the Shade of Eranikus? He fights as the hard mode Wake the Dreamer "
        "until he dies or the font is used again.";
    inline constexpr char kConfirmSleep[] = "Let the dreamer sleep? The next pull is the plain heroic fight.";
    inline constexpr char kArmedLine[] = "The Essence Font stirs. Wake the Dreamer is armed: the Shade will wake.";
    inline constexpr char kClearedLine[] = "The Essence Font stills. Wake the Dreamer is cleared: the dreamer sleeps "
        "on.";

    // ----------------------------------------------------------------------------------------------------------------
    // Budget (rule 20; the spec's Hard mode budget, S:1456-1462): the group's 5,550 x 0.85 a second.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Budget
    {
        inline constexpr std::uint32_t kGroupDps = 5550u * 85u / 100u;                         // 4,717
        inline constexpr std::uint32_t kStage1Seconds = 125;
        inline constexpr std::uint32_t kStage2Seconds = 75;
        inline constexpr std::uint32_t kStage1Dealt = kGroupDps * kStage1Seconds;              // 589,625
        inline constexpr std::uint32_t kStage2Dealt = kGroupDps * kStage2Seconds;              // 353,775

        // Stage 1: the first four Nightmare sets (D6's heroic sets), the whelps to 125 s, three Dreamwalkers, the
        // first three waves.
        constexpr std::uint32_t Stage1Nightmares()
        {
            std::uint32_t total = 0;
            for (std::uint32_t k = 0; k < 4; ++k)
                total += ShadeOfEranikus::SetSize(k) * ShadeOfEranikus::PersonalNightmareHealth(k);
            return total;
        }
        // The whelps' health that arrives in (fromMs, toMs].
        constexpr std::uint32_t WhelpsBetween(std::uint64_t fromMs, std::uint64_t toMs)
        {
            std::uint32_t health = 0;
            for (std::uint32_t k = 0; ShadeOfEranikus::WhelpAt(k) <= toMs; ++k)
                if (ShadeOfEranikus::WhelpAt(k) > fromMs)
                    health += ShadeOfEranikus::Tune::kWhelpsPerWave * ShadeOfEranikus::Tune::kWhelpHealth;
            return health;
        }
        inline constexpr std::uint32_t kStage1Ms = kStage1Seconds * 1000;
        inline constexpr std::uint32_t kStage1Whelps = WhelpsBetween(0, kStage1Ms);
        inline constexpr std::uint32_t kStage1Dreamwalkers = 3 * ShadeOfEranikus::Tune::kDreamwalkerHealth.heroic;
        inline constexpr std::uint32_t kStage1Brood = WaveHealth(0) + WaveHealth(1) + WaveHealth(2);
        inline constexpr std::uint32_t kStage1Adds = Stage1Nightmares() + kStage1Whelps + kStage1Dreamwalkers
            + kStage1Brood;
        inline constexpr std::uint32_t kStage1OnHim = kStage1Dealt - kStage1Adds;
        static_assert(Stage1Nightmares() == 144000, "the spec's stage 1 Nightmares");
        static_assert(kStage1Whelps == 48000, "the spec's stage 1 whelps");
        static_assert(kStage1Dreamwalkers == 60000, "the spec's three Dreamwalkers");
        static_assert(kStage1Brood == 90000, "the spec's three waves");
        static_assert(kStage1OnHim >= Tune::kHealth / 100u * std::uint32_t(100.f - Tune::kStage2Pct),
            "stage 1 takes him to 40%");

        // Stage 2: the Nightmares from beds (the spec's about 100,000), the whelps to 200 s, the last wave.
        inline constexpr std::uint32_t kStage2Nightmares = 100000;
        inline constexpr std::uint32_t kStage2Whelps = WhelpsBetween(kStage1Ms, kStage1Ms + kStage2Seconds * 1000);
        inline constexpr std::uint32_t kStage2Brood = WaveHealth(3);
        inline constexpr std::uint32_t kStage2OnHim = kStage2Dealt - kStage2Nightmares - kStage2Whelps - kStage2Brood;
        static_assert(kStage2Whelps == 32000, "the spec's stage 2 whelps");
        static_assert(kStage2Brood == 60000, "the spec's last wave");
        static_assert(kStage2OnHim >= Tune::kHealth / 100u * std::uint32_t(Tune::kStage2Pct), "stage 2 finishes him");

        // The busiest 45 s (around the third sleep): the spec's about 145,000 of adds against this.
        inline constexpr std::uint32_t kBusiestDealt = kGroupDps * 45u;                         // 212,265
    }

    // Rule 153: every hard mode value at least the heroic one.
    static_assert(Tune::kHealth >= SunkenTempleRework::Health::kShade.heroic, "health at least heroic");
    static_assert(Tune::kCloudLifeMs <= ShadeOfEranikus::Tune::kCloudLifeMs, "shorter clouds: harder, not easier");
    static_assert(Tune::kCleavePct >= ShadeOfEranikus::Tune::kBreathPct.heroic, "the Frontal at least his heroic one");
}

#endif
