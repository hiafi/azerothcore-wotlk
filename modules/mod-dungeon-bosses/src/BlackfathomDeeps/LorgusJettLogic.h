/*
 * mod-dungeon-bosses, Blackfathom Deeps D5: Lorgus Jett (12902), the counted shield: pure half (no engine headers;
 * tests/blackfathom_deeps_lorgus_jett_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md "Lorgus Jett"
 * (S:775-915, Build spec 877-915; rulings 31 to 35), handoff section 3.5 D5 digest and kick table, 3.6, 3.8, 3.9 row
 * 7, section 7 #18 and #25, section 10. The engine half is boss_lorgus_jett_rework.cpp.
 *
 *   Spells    221240-221250 of kSpellsLorgus (221240-221299), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/lorgus_jett.py at the same offsets
 *             (lib/test_blackfathom_deeps_lorgus_jett.py pins both sides); 221251-221299 spare
 *   Creatures 301940 Stormcall Totem, 301941 Grounding Totem (heroic); 301942 spare
 *   Tags      980 Overload, 981 Stormcall Totem standing (drill only), 982 Lightning Bolt landed (not kicked), 983 the
 *             shield recast landed (drill only): G1's row 7 numbers (BM MechanicDrill.h kBfdTagLo*), the same
 *             mechanics; 984 the zap and 985 the heroic thrown charges are the live fight's own (no drill line)
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LORGUS_JETT_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LORGUS_JETT_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace LorgusJett
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsLorgus;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 980, 999 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_LORGUS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_LORGUS;
    inline constexpr char kKey[] = "lorgus";     // the log key and `.dbtest bfd lorgus`

    template <typename T>
    using NH = DungeonKit::NH<T>;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------
    enum LorgusJettSpells : std::uint32_t
    {
        SPELL_LIGHTNING_SHIELD      = kSpellSlice.first + 0,    // his buff: stacks = charges; Magic (the purge)
        SPELL_STATIC                = kSpellSlice.first + 1,    // the zapped attacker's stacks, 10 s
        SPELL_ZAP                   = kSpellSlice.first + 2,    // a spent charge's zap: resolve copy (Nature)
        SPELL_LIGHTNING_BOLT        = kSpellSlice.first + 3,    // the 3 s bar at a random player (kickable, Nature)
        SPELL_LIGHTNING_BOLT_HIT    = kSpellSlice.first + 4,    // its landing: resolve copy (Nature)
        SPELL_OVERLOAD_HIT          = kSpellSlice.first + 5,    // the 8 yd burst: resolve copy (Nature)
        SPELL_OVERLOAD_LOOK         = kSpellSlice.first + 6,    // the burst's look (V SV_OVERLOAD 94119)
        SPELL_GROUNDED              = kSpellSlice.first + 7,    // the burn window: +50% damage taken (script amount)
        SPELL_SHIELD_RECAST         = kSpellSlice.first + 8,    // the 3 s recast bar (kickable, Nature)
        SPELL_CHARGE_BOLT           = kSpellSlice.first + 9,    // heroic: a charge left at 12 s, thrown (resolve copy)
        SPELL_STORMCALL_PULSE       = kSpellSlice.first + 10,   // a Stormcall Totem's charge to him (look only)
    };
    inline constexpr std::uint32_t kSpellsUsed = 11;
    static_assert(SPELL_STORMCALL_PULSE <= kSpellSlice.last, "the spells stay in the slice");

    enum LorgusJettCreatures : std::uint32_t
    {
        NPC_STORMCALL_TOTEM         = 301940,   // npc_bfd_stormcall_totem_rework
        NPC_GROUNDING_TOTEM         = 301941,   // npc_bfd_grounding_totem_rework (heroic)
    };
    static_assert(BlackfathomDeepsRework::kCreaturesLorgus.Contains(NPC_STORMCALL_TOTEM)
        && BlackfathomDeepsRework::kCreaturesLorgus.Contains(NPC_GROUNDING_TOTEM), "the creatures stay in the slice");

    enum LorgusJettTags : std::uint32_t
    {
        TAG_OVERLOAD                = kTagBlock.first + 0,      // 980: the 8 yd circle on him (live and drill)
        TAG_TOTEM                   = kTagBlock.first + 1,      // 981: a Stormcall Totem standing (drill only)
        TAG_BOLT                    = kTagBlock.first + 2,      // 982: a Lightning Bolt nobody kicked (live and drill)
        TAG_RECAST                  = kTagBlock.first + 3,      // 983: the recast nobody kicked (drill only)
        TAG_ZAP                     = kTagBlock.first + 4,      // 984: a spent charge's zap (live only)
        TAG_CHARGE_BOLT             = kTagBlock.first + 5,      // 985: heroic, the charges thrown at 12 s (live only)
    };
    static_assert(TAG_CHARGE_BOLT <= kTagBlock.last, "the tags stay in the block");

    // creature_text groups (the spec's table, 0-based; rule 33).
    enum LorgusJettTexts : std::uint8_t
    {
        TEXT_AGGRO                  = 0,        // yell
        TEXT_OVERLOAD               = 1,        // boss emote (type 41) as the shield bursts
        TEXT_RECAST                 = 2,        // yell as the recast lands
        TEXT_DEATH                  = 3,        // yell
    };

    // The BarLatch tags (DungeonKit::BarSpec::tag).
    enum LorgusJettBars : std::uint32_t
    {
        BAR_BOLT                    = 1,
        BAR_RECAST                  = 2,
    };

    // The fight's phases.
    enum class Phase : std::uint8_t
    {
        Shielded,       // charges on him: hits spend them, bolts, totems recharge (heroic: 12 s at most)
        Bursting,       // the shield is gone: Overload's 2 s warning
        Grounded,       // the burn window: +50% damage taken (no Grounding Totem standing), no casts
        Recasting       // the recast bar (or its wait): a kick sends him back to Grounded for 4 s more
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence; the spec's Build spec table)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // Lightning Shield: 6 charges on normal; heroic 8, 10, 12, 14 and on (+2 a cycle, no design cap).
        inline constexpr NH<std::uint32_t> kShieldCharges{ 6, 8 };
        inline constexpr std::uint32_t kHeroicChargeStep = 2;
        // Rule 48: the technical ceiling of the uncapped heroic charge count (logged once a pull when reached).
        inline constexpr std::uint32_t kChargeCeiling = 40;
        // A direct hit spends at most one charge every 1.5 s per attacker (each player's own gap; a pet's or totem's
        // hit counts as its owner's). D5 Q1 B (user 2026-12-11, handoff section 10 "Boss-wave tuning").
        inline constexpr std::uint32_t kSpendGapMs = 1500;
        // Heroic: the shield lasts 12 s; the aura's clock runs 0.5 s past it so the script's end always comes first.
        inline constexpr NH<std::uint32_t> kShieldLifeMs{ 0, 12000 };     // 0: until spent
        inline constexpr std::uint32_t kShieldAuraSlackMs = 500;

        // The zap: 8% (heroic 15%) of the reference row (the tank row on the tank). Normal: 50% more per Static stack,
        // counting at most 3. Heroic: a flat 15% a spend, no growth with Static (T-1 Q1 C, user 2026-12-11, handoff
        // section 10 "Lorgus heroic Static"); heroic Static still stacks (the count of this shield's spends, shown on
        // the player and read by the bot hold) up to the ceiling.
        inline constexpr NH<float> kZapPct{ 8.f, 15.f };
        inline constexpr float kStaticGrowth = 1.5f;
        inline constexpr NH<std::uint32_t> kStaticCap{ 3, 0 };           // 0: no design cap (heroic)
        inline constexpr NH<std::uint32_t> kZapCountedStatic{ 3, 0 };    // the stacks the zap grows with (0: flat)
        inline constexpr std::uint32_t kStaticCeiling = 20;             // rule 48: heroic technical ceiling
        inline constexpr std::uint32_t kStaticMs = 10000;
        // Bots hold fire on him at 2 Static (heroic 6: six flat zaps are 90% of the row; Rule20 below), never the
        // tank. Normal unchanged.
        inline constexpr NH<std::uint32_t> kHoldAtStatic{ 2, 6 };

        // Lightning Bolt: a 3 s bar at a random player, the tank included, only while shielded. Normal back to back
        // (0.5 s after the last one ended), heroic every 10 s from a bar's start.
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr NH<float> kBoltPct{ 20.f, 40.f };
        inline constexpr std::uint32_t kBoltGapMs = 500;
        inline constexpr std::uint32_t kHeroicBoltEveryMs = 10000;
        inline constexpr std::uint32_t kFirstBoltMs = 2000;             // after the shield goes up
        inline constexpr float kBoltRangeYd = 40.f;

        // Heroic: every charge still on him at 12 s is a 50% Nature bolt at a random player (spread round robin).
        inline constexpr float kChargeBoltPct = 50.f;

        // Overload: an 8 yd Circle on him after a 2 s warning, 35% (heroic 70%) and Weakened.
        inline constexpr std::uint32_t kOverloadWarnMs = 2000;
        inline constexpr float kOverloadRadiusYd = 8.f;
        inline constexpr NH<float> kOverloadPct{ 35.f, 70.f };

        // Grounded: 8 s of +50% damage taken and no casts; each stopped recast adds 4 s.
        inline constexpr std::uint32_t kGroundedMs = 8000;
        inline constexpr std::int32_t kGroundedPct = 50;
        inline constexpr std::uint32_t kRecastStopMs = 4000;
        inline constexpr std::uint32_t kRecastCastMs = 3000;

        // Stormcall Totems: one with each shield (heroic one more each cycle: 1, 2, 3, 4 and on); each standing totem
        // adds a charge every 4 s while he is shielded, up to that shield's charges.
        inline constexpr std::uint32_t kTotemCeiling = 6;               // rule 48: heroic totems a cycle
        inline constexpr std::uint32_t kTotemsAliveCeiling = 12;        // RB-57: no plant past this many standing
        inline constexpr std::uint32_t kRegenEveryMs = 4000;
        inline constexpr float kTotemMinYd = 8.f;                       // "about 10 yd from him"
        inline constexpr float kTotemMaxYd = 12.f;
        inline constexpr float kTotemApartYd = 4.f;
        inline constexpr NH<std::uint32_t> kStormcallHealth{ 600, 6000 };
        inline constexpr std::uint32_t kGroundingHealth = 8000;         // heroic only

        // Boss data.
        inline constexpr NH<std::uint8_t> kBoltKickPriority{ 2, 3 };    // rewarded normal, expected heroic
        inline constexpr std::uint8_t kRecastKickPriority = 2;
        inline constexpr std::uint8_t kPurgePriority = 2;
        inline constexpr std::int8_t kStormcallPriority = 2;
        inline constexpr std::int8_t kGroundingPriority = 3;            // the burn window waits on it

        inline constexpr std::uint32_t kRetryMs = 1000;
        inline constexpr std::uint32_t kReassertMs = 1000;              // rule 25: script amounts every 1 s

        static_assert(kOverloadWarnMs >= kWarnFloorMs, "rule 7, rule 81: the warning floor");
        static_assert(kBoltCastMs >= kWarnFloorMs && kRecastCastMs >= kWarnFloorMs, "bars are at least the floor");
        static_assert(kShieldLifeMs.heroic >= kSpendGapMs * 6, "heroic leaves time to spend a normal shield");
        static_assert(kShieldCharges.heroic >= kShieldCharges.normal, "value order: heroic at or above normal");
        static_assert(kZapPct.heroic >= kZapPct.normal && kBoltPct.heroic >= kBoltPct.normal
            && kOverloadPct.heroic >= kOverloadPct.normal, "value order: heroic at or above normal");
        static_assert(kStormcallHealth.heroic >= kStormcallHealth.normal, "value order");
        static_assert(kBoltKickPriority.heroic >= kBoltKickPriority.normal, "value order");
        static_assert(kHoldAtStatic.heroic >= kHoldAtStatic.normal, "value order");
        static_assert(kZapCountedStatic.normal == kStaticCap.normal, "normal: the zap counts every capped stack");
        static_assert(kHoldAtStatic.normal <= kStaticCap.normal && kHoldAtStatic.heroic <= kStaticCeiling,
            "the hold's count is reachable");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (pure, host-tested)
    // ----------------------------------------------------------------------------------------------------------------

    // The charges a shield of cycle `cycle` (0 = the pull's) starts with.
    constexpr std::uint32_t ShieldCharges(bool heroic, std::uint32_t cycle)
    {
        if (!heroic)
            return Tune::kShieldCharges.normal;
        std::uint64_t const want = std::uint64_t(Tune::kShieldCharges.heroic)
            + std::uint64_t(Tune::kHeroicChargeStep) * cycle;
        return want > Tune::kChargeCeiling ? Tune::kChargeCeiling : std::uint32_t(want);
    }

    // True when cycle `cycle`'s heroic charges are held at the technical ceiling (the one log line).
    constexpr bool ChargesAtCeiling(bool heroic, std::uint32_t cycle)
    {
        return heroic && std::uint64_t(Tune::kShieldCharges.heroic)
            + std::uint64_t(Tune::kHeroicChargeStep) * cycle >= Tune::kChargeCeiling;
    }

    // The Stormcall Totems planted with cycle `cycle`'s shield.
    constexpr std::uint32_t StormcallTotems(bool heroic, std::uint32_t cycle)
    {
        if (!heroic)
            return 1;
        return cycle + 1 > Tune::kTotemCeiling ? Tune::kTotemCeiling : cycle + 1;
    }

    // The most totems planted now, with `standing` already up (RB-57).
    constexpr std::uint32_t TotemsToPlant(std::uint32_t want, std::uint32_t standing)
    {
        if (standing >= Tune::kTotemsAliveCeiling)
            return 0;
        std::uint32_t const room = Tune::kTotemsAliveCeiling - standing;
        return want < room ? want : room;
    }

    // Static: the stacks counted for a zap (normal at most 3) and the stacks after it.
    constexpr std::uint32_t StaticCap(bool heroic)
    {
        return heroic ? Tune::kStaticCeiling : Tune::kStaticCap.normal;
    }

    constexpr std::uint32_t StaticAfterZap(bool heroic, std::uint32_t stacks)
    {
        std::uint32_t const cap = StaticCap(heroic);
        return stacks >= cap ? cap : stacks + 1;
    }

    // The zap's percent on an attacker that carries `stacks` Static before it: 8%, 12%, 18%, 27% (normal); heroic a
    // flat 15% whatever the stacks.
    inline float ZapPct(bool heroic, std::uint32_t stacks)
    {
        std::uint32_t const counted = std::min(stacks, Tune::kZapCountedStatic(heroic));
        return Tune::kZapPct(heroic) * std::pow(Tune::kStaticGrowth, float(counted));
    }

    // At most one charge every 1.5 s per attacker: a hit at `nowMs` may spend one when this attacker spent none of
    // this shield yet or its own last one is at least kSpendGapMs old.
    constexpr bool CanSpend(bool spentBefore, std::uint64_t lastSpendMs, std::uint64_t nowMs)
    {
        return !spentBefore || (nowMs >= lastSpendMs && nowMs - lastSpendMs >= Tune::kSpendGapMs);
    }

    // A Magic dispel on him: normal strips every charge; heroic half of the charges left (the floor of half), on every
    // dispel (section 10, R-1 Q4 B: a second purge of the same shield halves it again; never below one).
    constexpr std::uint32_t ChargesAfterDispel(bool heroic, std::uint32_t charges)
    {
        return heroic ? charges - charges / 2 : 0;
    }

    // `.dbtest bfd lorgus static`: the stacks to add so a player carrying `have` Static reaches the hold (none when
    // already at or past it; R-1-B n1: it sets the hold count, it never stacks on top of it).
    constexpr std::uint32_t StaticToHold(bool heroic, std::uint32_t have)
    {
        std::uint32_t const hold = Tune::kHoldAtStatic(heroic);
        return have < hold ? hold - have : 0;
    }

    // A recharge tick: each standing Stormcall Totem adds one, up to the shield's starting charges.
    constexpr std::uint32_t ChargesAfterRegen(std::uint32_t charges, std::uint32_t totems, std::uint32_t max)
    {
        std::uint64_t const want = std::uint64_t(charges) + totems;
        return want > max ? (charges > max ? charges : max) : std::uint32_t(want);
    }

    // Rule 11 (RB-17): a periodic beat's next due time, never starving another: max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        std::uint64_t const fromDue = dueMs + periodMs;
        std::uint64_t const fromNow = nowMs + periodMs / 2;
        return fromDue > fromNow ? fromDue : fromNow;
    }

    // Heroic: the shield's clock ran out (0 life: never).
    constexpr bool ShieldTimedOut(bool heroic, std::uint64_t raisedMs, std::uint64_t nowMs)
    {
        std::uint32_t const life = Tune::kShieldLifeMs(heroic);
        return life && nowMs >= raisedMs + life;
    }

    // The next bolt's start: normal 0.5 s after the last one ended; heroic 10 s after the last one started.
    constexpr std::uint64_t NextBoltAt(bool heroic, std::uint64_t startedMs, std::uint64_t endedMs)
    {
        return heroic ? startedMs + Tune::kHeroicBoltEveryMs : endedMs + Tune::kBoltGapMs;
    }

    // Grounded's damage-taken bonus: none while a Grounding Totem stands (heroic).
    constexpr std::int32_t GroundedBonusPct(bool groundingStanding)
    {
        return groundingStanding ? 0 : Tune::kGroundedPct;
    }

    // Heroic: the charges left at 12 s, spread round robin over `players` picked players (the first gets the extra):
    // bolts each. Empty with no player.
    inline std::vector<std::uint32_t> SpreadCharges(std::uint32_t charges, std::uint32_t players)
    {
        std::vector<std::uint32_t> out;
        if (!players)
            return out;
        out.assign(players, charges / players);
        for (std::uint32_t i = 0; i < charges % players; ++i)
            ++out[i];
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (section 3.6, rule 111): the heroic cycle on the pinned basis (600 a DPS bot, 1,776 effective)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Rule20
    {
        // One heroic cycle with no stopped recast: the 12 s shield, the 2 s warning, 8 s Grounded, the 3 s recast.
        inline constexpr std::uint32_t kHeroicCycleMs = Tune::kShieldLifeMs.heroic + Tune::kOverloadWarnMs
            + Tune::kGroundedMs + Tune::kRecastCastMs;
        // The most charges one attacker's hits can spend of one heroic shield (one each 1.5 s, the first at once,
        // none at 12 s).
        inline constexpr std::uint32_t kHeroicSpendable = Tune::kShieldLifeMs.heroic / Tune::kSpendGapMs;
        // The group's most (each attacker on its own gap, D5 Q1 B): five players spend up to 40 a 12 s shield, the
        // technical charge ceiling, so no shield's count outgrows what the group can spend (the regen aside).
        inline constexpr std::uint32_t kGroupSize = 5;
        inline constexpr std::uint32_t kHeroicGroupSpendable = kHeroicSpendable * kGroupSize;
        static_assert(kHeroicGroupSpendable >= Tune::kChargeCeiling, "the group can spend every heroic shield");

        // T-3 (the flat heroic zap and the bot hold at 6). The row line: each player's zaps of one shield stay under
        // 100% of the row (the tank row on the tank): at a flat 15%, six zaps (90%) and no more.
        inline constexpr float kRowPct = 100.f;
        inline constexpr std::uint32_t kHeroicZapsUnderRow = 6;
        static_assert(float(kHeroicZapsUnderRow) * Tune::kZapPct.heroic < kRowPct
            && float(kHeroicZapsUnderRow + 1) * Tune::kZapPct.heroic >= kRowPct,
            "six flat zaps, the most under the row");
        static_assert(Tune::kHoldAtStatic.heroic == kHeroicZapsUnderRow, "a bot holds at the last zap under the row");
        // The kill on the basis: 318,000 / about 36,000 a cycle = 8.8, so 9 shields (cycles 0-8, 8 to 24 charges).
        inline constexpr std::uint32_t kHeroicKillCycles = 9;
        // A bot group's spenders: the tank and three DPS (the healer deals no damage on map 48, handoff risk 9).
        // Every one of them spends on its own gap, so a shield of C charges takes ceil(C / 4) each while C stays at
        // or under 4 x 6 = 24: nobody passes the hold (the tank, who never holds, included) and nothing is thrown.
        inline constexpr std::uint32_t kBotSpenders = 4;
        inline constexpr std::uint32_t kBotGroupUnderRow = kBotSpenders * Tune::kHoldAtStatic.heroic;
        static_assert(ShieldCharges(true, kHeroicKillCycles - 1) <= kBotGroupUnderRow,
            "the bot group spends every shield of the kill with each bot under the row");
        static_assert((kBotGroupUnderRow + kBotSpenders - 1) / kBotSpenders <= kHeroicSpendable,
            "the even split fits inside the 12 s shield");
    }
}

#endif
