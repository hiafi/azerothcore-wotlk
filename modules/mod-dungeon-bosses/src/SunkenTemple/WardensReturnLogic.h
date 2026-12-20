/*
 * mod-dungeon-bosses, Sunken Temple D7H: The Wardens Return (Atal'alarion's hard mode), pure half (no engine headers;
 * tests/sunk_wardens_return_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md "Hard mode" (S:1650-1702),
 * handoff section 3.5 D7H digest, 3.6, 3.8, 3.9, 3.11 and section 10. The engine half is atalalarion_hard_mode.cpp
 * (the package on D7's AtalalarionFight.h hooks and the pit Defenders' AI).
 *
 *   Spells    the WP's ids, inside kSpellsAtalHardMode (224370-224449), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/atalalarion_hard_mode.py: the six feathers (one taken power each)
 *   Tags      G1-TAGS-READY's 1560-1563 (row 8, the GM drill `sunken-temple-wardens`) and 1564 (live-only)
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAtalHardMode 302195-302209: the six pit Defenders 302195-302200 (chain order)
 *
 * No chain comes by itself: a Defender lands on his statue's seal 5 s into the fight and 8 s after each chain falls,
 * in the Altar's order (Gasher, Zul'Lor, Zolo, Loro, Hukku, Mijan = statues 1 to 6, kChainOrder). His death drops
 * the chain into his seal (D7's DropChain: Bound in it, missed outside), and Atal'alarion takes his power (KT-ST's
 * DefenderPowers::Take on D7's 20 s cycle, TakenKit below) and a feather. The pit Defender is D8's statue Defender at
 * his heroic values: KT-ST's signature through Defenders::KitFor(true) (never forked) plus his kept stock kit.
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WARDENS_RETURN_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_WARDENS_RETURN_LOGIC_H

#include "DefendersLogic.h"
#include "DungeonKitFlexRules.h"
#include "SunkenTempleKitLogic.h"
#include "SunkenTempleRework.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace WardensReturn
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAtalHardMode;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAtalHardMode;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAtalHardMode;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_ATALALARION;
    inline constexpr std::uint32_t kKillSlot = SunkenTempleRework::SLOT_HM_ATALALARION;   // the instance writes it
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_ATALALARION;
    inline constexpr char kKey[] = "atalhm";                // the log key and `.dbtest sunk atalhm`

    using SunkenTempleKit::DefenderPower;
    using SunkenTempleKit::kDefenderPowerCount;

    // D7H: SPELL_<NAME> = kSpellSlice.first + n (atalalarion_hard_mode.py declares the same ids). The power index
    // order (KT-ST's DefenderPower): a feather a taken power, red, over his head (number-free text; SV_MARKERS).
    enum WardensReturnSpells : std::uint32_t
    {
        SPELL_FEATHER_GASHER    = kSpellSlice.first + 0,    // Rending Strikes taken (SV 94218)
        SPELL_FEATHER_ZULLOR    = kSpellSlice.first + 1,    // Frailty taken (SV 94219)
        SPELL_FEATHER_ZOLO      = kSpellSlice.first + 2,    // Forked Lightning taken (SV 94220)
        SPELL_FEATHER_LORO      = kSpellSlice.first + 3,    // Shield Wall taken (SV 94221)
        SPELL_FEATHER_HUKKU     = kSpellSlice.first + 4,    // Shadow Bolt Volley taken (SV 94222)
        SPELL_FEATHER_MIJAN     = kSpellSlice.first + 5,    // Healing Ward taken (SV 94223)
    };
    inline constexpr std::uint32_t kSpellsUsed = 6;
    static_assert(SPELL_FEATHER_MIJAN <= kSpellSlice.last);
    static_assert(SPELL_FEATHER_GASHER + kSpellsUsed - 1 == SPELL_FEATHER_MIJAN);
    inline constexpr std::array<std::uint32_t, kDefenderPowerCount> kFeatherSpells{ { SPELL_FEATHER_GASHER,
        SPELL_FEATHER_ZULLOR, SPELL_FEATHER_ZOLO, SPELL_FEATHER_LORO, SPELL_FEATHER_HUKKU, SPELL_FEATHER_MIJAN } };
    inline constexpr std::array<std::uint32_t, kDefenderPowerCount> kFeatherVisuals{ { 94218, 94219, 94220, 94221,
        94222, 94223 } };

    // The pit Defenders (the power index order = the chain order = statues 1 to 6). The adds they bring are D8's
    // (Defenders::NPC_*, D8's add AI): this WP mints no add.
    enum WardensReturnCreatures : std::uint32_t
    {
        NPC_PIT_GASHER          = kCreatureSlice.first + 0, // Gasher (CDI 6698, warrior 49)
        NPC_PIT_ZULLOR          = kCreatureSlice.first + 1, // Zul'Lor (CDI 6701, warrior 49)
        NPC_PIT_ZOLO            = kCreatureSlice.first + 2, // Zolo (CDI 6699, paladin 49)
        NPC_PIT_LORO            = kCreatureSlice.first + 3, // Loro (CDI 6700, warrior 49)
        NPC_PIT_HUKKU           = kCreatureSlice.first + 4, // Hukku (CDI 6702, mage 49)
        NPC_PIT_MIJAN           = kCreatureSlice.first + 5, // Mijan (CDI 6707, paladin 49)
    };
    inline constexpr std::uint32_t kCreaturesUsed = 6;
    static_assert(NPC_PIT_MIJAN <= kCreatureSlice.last);
    inline constexpr std::array<std::uint32_t, kDefenderPowerCount> kPitEntries{ { NPC_PIT_GASHER, NPC_PIT_ZULLOR,
        NPC_PIT_ZOLO, NPC_PIT_LORO, NPC_PIT_HUKKU, NPC_PIT_MIJAN } };
    // The pit Defenders' AI (atalalarion_hard_mode.py binds it on the six entries).
    inline constexpr char kPitScriptName[] = "npc_sunk_pit_defender_rework";

    // G1-TAGS-READY (FINAL): 1560-1562 are row 8's drill numbers (the GM drill `sunken-temple-wardens`; this file's
    // logs carry them on the same mechanic), 1563 live-only, 1564 this WP's own live-only tag; 1565-1569 stay free.
    // The live seal Park is D7's 1540 (LightSeal); the pit Defenders' and the taken powers' tags are D8's 1570-1581.
    enum WardensReturnTags : std::uint32_t
    {
        TAG_SEAL                = kTagBlock.first + 0,      // 1560 a pit Defender's seal (Park circle)  drill only
        TAG_HELD                = kTagBlock.first + 1,      // 1561 a pit Defender still standing (held)  drill only
        TAG_CLIP                = kTagBlock.first + 2,      // 1562 members within 8 yd of the held one   drill only
        TAG_FEATHERS            = kTagBlock.first + 3,      // 1563 Fury, the taken-power feathers         live-only
        TAG_LANDING             = kTagBlock.first + 4,      // 1564 a pit Defender's landing               live-only
    };
    static_assert(TAG_LANDING <= kTagBlock.last);

    // creature_text 8580 (D7's groups 0-9; the package's from 10; the rev rev_atalalarion_hard_mode_sunken_temple.sql).
    // Group 0 (stock "My banishment is ended! Let the blood flow!") is the arming's yell: D7's WatchArming speaks it as
    // the instance's saved flag turns on (Atalalarion::BanishmentYellDue).
    enum WardensReturnTexts : std::uint8_t
    {
        YELL_HM_LANDS           = 10,   // "My jailers. Come down and die with them."
        EMOTE_HM_TAKES          = 11,   // "%s takes the fallen Defender's power!"
        YELL_HM_FAST            = 12,   // "Break them faster!"
        YELL_HM_LAST            = 13,   // "Six jailers, six chains, all spent."
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr std::uint32_t kHealth = SunkenTempleRework::Health::kAtalHardMode;
        inline constexpr std::uint32_t kPitDefenderHealth = SunkenTempleRework::Health::kPitDefender;

        // The landings (S:1663): 5 s into the fight, then 8 s after each chain falls. The jump from his statue's
        // ledge (kDefenderSpots, 41 yd above the pit) to his seal takes kJumpMs; a jump that never reports its end
        // lands him by teleport kLandGraceMs later.
        inline constexpr std::uint32_t kFirstLandMs = 5000;
        inline constexpr std::uint32_t kNextLandMs = 8000;
        inline constexpr std::uint32_t kJumpMs = 1500;
        inline constexpr std::uint32_t kLandGraceMs = 1000;
        inline constexpr float kSnapYd = 3.f;               // landed farther than this from his seal: put on it

        // "Break them faster!": he died within this of landing (spec line table).
        inline constexpr std::uint32_t kFastKillMs = 15000;

        // The bots (S:1699-1702, P4): the pit Defender first in target priority; his last health held at 20% until
        // the boss stands in the seal and the bind is due (26 s after the last bind: the 182 s kill's pace).
        inline constexpr std::int8_t kTargetPitDefender = 4;        // above the ward (3), totem (2), adds (1)
        inline constexpr float kHoldPct = 20.f;
        inline constexpr std::uint32_t kHoldReleaseSinceBindMs = 26000;
        inline constexpr std::uint32_t kHoldWindowMs = 0;           // BeatClock::HeldUntilWithin: released at the beat
        inline constexpr std::uint32_t kHoldPollMs = 250;

        // Tag 1562's measure: members within this of the pit Defender when he dies (section 7 #14 A: AoE clipping a
        // held Defender is as designed; logged, not judged).
        inline constexpr float kClipYd = 8.f;

        // The DT file's HealthModifier: kPitDefenderHealth over creature_classlevelstats basehp0 at level 49.
        inline constexpr float kPitModifierWarrior = 18.710f;       // x 2,138 = 40,002
        inline constexpr float kPitModifierPaladin = 23.392f;       // x 1,710 = 40,000
        inline constexpr float kPitModifierMage = 26.721f;          // x 1,497 = 40,001

        // The taken Rending (S:1677, R-1 ruling #6 A): one bleed stack per landed swing of his (D7's OnMeleeHit), no
        // clock; uncapped on heroic (the aura's byte, 255, is the only ceiling); a bind clears it. At his 3.0 s swing a
        // 35 s gap between binds is about 11 stacks (S:1691). kNoClockMs keeps the driver's own clock for it from
        // ever coming due (Take with no first: the kit's cadence, never; fired once at most, after 49 days).
        inline constexpr std::uint32_t kNoClockMs = 0xFFFFFFFFu;
        inline constexpr std::uint32_t kSwingMs = 3000;             // creature_template 8580 BaseAttackTime
        inline constexpr std::uint32_t kRendLogEvery = 5;           // a log line at the first stack and every 5th
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The pit entry of a power (0: none).
    constexpr std::uint32_t PitEntry(DefenderPower p)
    {
        std::size_t const i = SunkenTempleKit::PowerIndex(p);
        return i < kDefenderPowerCount ? kPitEntries[i] : 0;
    }

    // The power a pit entry brings (nullopt: not a pit Defender).
    constexpr std::optional<DefenderPower> PowerOfPit(std::uint32_t entry)
    {
        for (std::size_t i = 0; i < kDefenderPowerCount; ++i)
            if (kPitEntries[i] == entry)
                return static_cast<DefenderPower>(i);
        return std::nullopt;
    }

    constexpr bool IsPitDefender(std::uint32_t entry)
    {
        return PowerOfPit(entry).has_value();
    }

    // The statue (1 to 6) of the n-th landing (0 to 5): the chain order; 0 past the sixth.
    constexpr std::uint32_t StatueAt(std::size_t order)
    {
        return order < SunkenTempleRework::kStatueCount ? SunkenTempleRework::kChainOrder[order] : 0;
    }

    // The statue (1 to 6) whose seal a pit entry lands on; 0 for anything else.
    constexpr std::uint32_t StatueOfPit(std::uint32_t entry)
    {
        std::optional<DefenderPower> const p = PowerOfPit(entry);
        return p ? StatueAt(SunkenTempleKit::PowerIndex(*p)) : 0;
    }

    // The stock statue Defender of the same power (D8's ExtrasOf reads it: the kept stock kit).
    constexpr std::uint32_t StatueEntryOfPit(std::uint32_t entry)
    {
        std::optional<DefenderPower> const p = PowerOfPit(entry);
        return p ? SunkenTempleKit::kStatueDefenderEntries[SunkenTempleKit::PowerIndex(*p)] : 0;
    }

    constexpr std::uint32_t FeatherOf(DefenderPower p)
    {
        std::size_t const i = SunkenTempleKit::PowerIndex(p);
        return i < kDefenderPowerCount ? kFeatherSpells[i] : 0;
    }

    // The jump's horizontal speed for a 2D distance: kJumpMs in the air (at least 1 yd/s).
    constexpr float JumpSpeedXY(float distYd)
    {
        float const v = distYd * 1000.f / float(Tune::kJumpMs);
        return v > 1.f ? v : 1.f;
    }

    // The fight clock at which the next jump starts for a landing due at `landAtMs`.
    constexpr std::uint64_t JumpStartAt(std::uint64_t landAtMs)
    {
        return landAtMs > Tune::kJumpMs ? landAtMs - Tune::kJumpMs : 0;
    }

    // The bots' hold on a pit Defender at 20% comes off when the boss stands in his seal and 26 s have passed since
    // the last bind (the pull before the first).
    constexpr bool HoldReleased(bool bossInSeal, std::uint64_t msSinceBind)
    {
        return bossInSeal && msSinceBind >= Tune::kHoldReleaseSinceBindMs;
    }

    // The BeatClock's next beat from now: the moment 26 s since the last bind comes (0: already).
    constexpr std::uint32_t HoldBeatInMs(std::uint64_t msSinceBind)
    {
        return msSinceBind >= Tune::kHoldReleaseSinceBindMs
            ? 0u : static_cast<std::uint32_t>(Tune::kHoldReleaseSinceBindMs - msSinceBind);
    }

    constexpr bool FastKill(std::uint64_t livedMs)
    {
        return livedMs < Tune::kFastKillMs;
    }

    // The pit Defender's kit: D8's KitFor at its heroic values ("his whole kit from his own pull, at its heroic
    // values"); KT-ST's preset, never forked.
    inline SunkenTempleKit::DefenderKit PitKit()
    {
        return Defenders::KitFor(true);
    }

    // Atal'alarion's taken powers: KT-ST's TakenDefenderKit (his 20 s cycle, heroic values, the ward's 1%) with D8's
    // ids (the same spells the pit Defenders cast; refflat values read their heroic column on the heroic map). His
    // own melee is the Strike: the taken Rending is the bleed alone, a stack per landed swing (OnMeleeHit), never on
    // the clock (R-1 GC M1).
    inline SunkenTempleKit::DefenderKit TakenKit()
    {
        SunkenTempleKit::DefenderKit const pit = PitKit();
        SunkenTempleKit::DefenderKit k = SunkenTempleKit::TakenDefenderKit();
        k.rending.strikeSpell = 0;
        k.rending.bleedSpell = pit.rending.bleedSpell;
        k.rending.cadence = { Tune::kNoClockMs, 0 };
        k.frailty.castSpell = pit.frailty.castSpell;
        k.frailty.debuffSpell = pit.frailty.debuffSpell;
        k.fork.spell = pit.fork.spell;
        k.fork.resolveSpell = pit.fork.resolveSpell;
        k.fork.tag = pit.fork.tag;
        k.wall.lookAura = pit.wall.lookAura;
        k.wall.tag = pit.wall.tag;
        k.volley.castSpell = pit.volley.castSpell;
        k.volley.resolveSpell = pit.volley.resolveSpell;
        k.volley.tag = pit.volley.tag;
        k.ward.wardEntry = pit.ward.wardEntry;
        k.ward.healSpell = pit.ward.healSpell;
        return k;
    }

    // A taken power that runs on his 20 s cycle. Shield Wall is passive; the Rending comes with his swings.
    constexpr bool TakenOnClock(DefenderPower p)
    {
        return SunkenTempleKit::PowerIndex(p) < kDefenderPowerCount && p != DefenderPower::ShieldWall
            && p != DefenderPower::RendingStrikes;
    }

    // The first firing of a power he takes now: its place in his 20 s cycle (kTakenCycleOffsetMs) from `cycleNowMs`
    // (D7's CycleMs). Nullopt off the clock (TakenOnClock): Take then keeps TakenKit's cadence.
    constexpr std::optional<std::uint32_t> TakenFirstMs(DefenderPower p, std::uint32_t cycleNowMs)
    {
        if (!TakenOnClock(p))
            return std::nullopt;
        return SunkenTempleKit::MsToCycleOffset(cycleNowMs,
            SunkenTempleKit::kTakenCycleOffsetMs[SunkenTempleKit::PowerIndex(p)], SunkenTempleKit::kTakenCycleMs);
    }

    // The swing's stack count that earns a log line: the first and every kRendLogEvery-th below `cap` (the bleed's
    // ceiling, RendingStacksAfter's); at the cap only when the last logged count was not the cap already, so a pinned
    // bleed logs once and not every swing (RF-1A NT-1). `lastLogged`: the stack count of the fight's last hm-rend line.
    constexpr bool RendLogged(std::uint32_t stacks, std::uint32_t lastLogged, std::uint32_t cap)
    {
        if (!stacks)
            return false;
        if (cap && stacks >= cap)
            return lastLogged != stacks;
        return stacks == 1 || stacks % Tune::kRendLogEvery == 0;
    }

    // The base (5-player) health he had before the hard mode raised it: max health over the held count's ladder (put
    // back on a wipe; the Blackrock Spire BaseBeforeHardMode rule).
    inline std::uint32_t BaseBeforeHardMode(std::uint32_t maxHealth, std::uint32_t players)
    {
        double const ladder = DungeonKit::Flex::Ladder(players);
        return static_cast<std::uint32_t>(std::lround(double(maxHealth) / (ladder > 0. ? ladder : 1.)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's counters and its one-line summary (rule 156)
    // ----------------------------------------------------------------------------------------------------------------
    struct Counters
    {
        std::uint32_t landed = 0;           // pit Defenders on their seals
        std::uint32_t landForced = 0;       // landed by teleport (the jump never reported its end)
        std::uint32_t landRefused = 0;      // a summon that failed (retried)
        std::uint32_t died = 0;             // pit Defenders killed
        std::uint32_t bound = 0;            // their chains that bound him
        std::uint32_t missed = 0;           // their chains that missed
        std::uint32_t fast = 0;             // killed inside kFastKillMs
        std::uint32_t taken = 0;            // powers he took
        std::uint32_t holdsReleased = 0;    // the bots' hold came off
        std::uint32_t clipMax = 0;          // the most members within 8 yd at a pit Defender's death
        std::uint32_t maxLivedS = 0;        // the longest a pit Defender stood
        std::uint32_t rendSwings = 0;       // the taken Rending: swings that stacked the bleed
        std::uint32_t rendMax = 0;          // the most bleed stacks on one victim
        std::uint32_t rendLogged = 0;       // the stack count of the last hm-rend line (RendLogged)
    };

    inline std::string SummaryLine(Counters const& c)
    {
        return "landed=" + std::to_string(c.landed) + " land_forced=" + std::to_string(c.landForced)
            + " land_refused=" + std::to_string(c.landRefused) + " died=" + std::to_string(c.died)
            + " bound=" + std::to_string(c.bound) + " missed=" + std::to_string(c.missed)
            + " fast=" + std::to_string(c.fast) + " taken=" + std::to_string(c.taken)
            + " holds_released=" + std::to_string(c.holdsReleased) + " clip_max=" + std::to_string(c.clipMax)
            + " max_lived=" + std::to_string(c.maxLivedS) + "s rend_swings=" + std::to_string(c.rendSwings)
            + " rend_max=" + std::to_string(c.rendMax);
    }
}

#endif
