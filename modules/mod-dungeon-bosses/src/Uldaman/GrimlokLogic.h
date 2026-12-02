/*
 * mod-dungeon-bosses, Uldaman D7: Grimlok (4854) and his basilisk (301244), the pure, host-testable part (no engine
 * headers; tests/uldaman_grimlok_test.cpp). The spell ids of kSpellsGrimlok (214990-215029), the creature ids this WP
 * adds, the registry tags (the uldaman-shapes drill's Grimlok block 90-99, LESSONS A.3 #4), the text groups, the
 * tuning (`namespace Tune`, handoff section 3.5 rule 24) and the rules a host test pins: the field pick (never the
 * same twice in a row; heroic: a helpful one at his feet and a thrown Magma), the field membership (the hit set of the
 * field auras and of the registry circles, RB-36), the Jade Spines clock, the arcs between every pair of living
 * totems (heroic, ruling 26: at most four totems, six arcs), the Chain Bolt jumps, the bar order, the drag window
 * after a plant (HANDOFF s10 decision 3 B), the human call on a totem and the beat clocks (rule 11).
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## Grimlok" (GK0-GK6, Build spec 2067), rulings 8, 24, 25, 26 and 36;
 * handoff section 3.5 row D7, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (the warren), 3.9 row 8,
 * section 7 #9 A (Chain Bolt the Nature kick reward; the plant and the spikes on Physical bars), #10 A (Bloodlust a
 * purge reward, Jade Spines not purgeable), #11 A (Windfury a Stack for the ranged and the healer; the basilisk tanked
 * with Grimlok and dragged by its own tank), #24 A (the tank in every pick), #25 A, #26 (g) A (the basilisk its own
 * entry), #28 A (the totem clones), section 10. Health is UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: the stock units ran SmartAI 4854 (Lightning Bolt 9532, Chain Bolt 8292, Shrink 11892,
 * Tremor Totem 8143, Bloodlust 6742) and 4863 (Reflection 9906, Crystalline Slumber 3636; that SmartAI stays on the
 * three trash basilisks); every spell is a new row in the slice (rule 16).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_GRIMLOK_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_GRIMLOK_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace UldamanGrimlok
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsGrimlok;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsGrimlok;

    // Declared in apps/dbc-tools source/npcs/uldaman/grimlok.py (same ids; lib/test_uldaman_grimlok.py pins each name
    // to its offset).
    enum GrimlokSpells : std::uint32_t
    {
        SPELL_PLANT_STONESKIN       = kSpellSlice.first + 0,    // GK1: the 1.5 s Physical bar, named by its field
        SPELL_PLANT_WINDFURY        = kSpellSlice.first + 1,
        SPELL_PLANT_HEALING         = kSpellSlice.first + 2,
        SPELL_PLANT_MAGMA           = kSpellSlice.first + 3,
        SPELL_FIELD_STONESKIN       = kSpellSlice.first + 4,    // GK1: -50% damage taken inside (1.5 s, refreshed)
        SPELL_FIELD_WINDFURY        = kSpellSlice.first + 5,    // GK1: +30% attack and cast speed inside
        SPELL_FIELD_HEALING         = kSpellSlice.first + 6,    // GK1: the Healing Spring's mark (look and icon)
        SPELL_HEALING_SPRING        = kSpellSlice.first + 7,    // GK1: 1% of max health a second (the exact heal)
        SPELL_MAGMA_TICK            = kSpellSlice.first + 8,    // GK1: the Magma field's tick, resolve copy (Fire)
        SPELL_JADE_SPINES           = kSpellSlice.first + 9,    // GK2: +10% damage done a stack, on the basilisk
        SPELL_CHAIN_BOLT            = kSpellSlice.first + 10,   // GK3: the 2.5 s Nature bar at a player (the kick)
        SPELL_CHAIN_BOLT_HIT        = kSpellSlice.first + 11,   // GK3: each strike, resolve copy (Nature)
        SPELL_EARTHEN_SPIKES        = kSpellSlice.first + 12,   // GK4: the 2 s Physical bar
        SPELL_EARTHEN_SPIKES_HIT    = kSpellSlice.first + 13,   // GK4: a 5 yd circle, resolve copy (Nature)
        SPELL_SPIKES_ERUPT          = kSpellSlice.first + 14,   // GK4: the eruption look on a stalker (SV 12718)
        SPELL_BLOODLUST             = kSpellSlice.first + 15,   // GK5: Magic, +30% haste, 30 s (the purge reward)
        SPELL_MAGMA_LOB             = kSpellSlice.first + 16,   // GK6 heroic: the thrown totem, a missile (SV 3819)
        SPELL_MAGMA_LANDING         = kSpellSlice.first + 17,   // GK6 heroic: the 6 yd landing, resolve copy (Fire)
        SPELL_ARC_HIT               = kSpellSlice.first + 18,   // GK6 heroic: an arc's tick, resolve copy (Nature)
        SPELL_ARC_LOOK              = kSpellSlice.first + 19,   // GK6 heroic: the arc's channel chain (SV 8371)
        SPELL_MAGMA_LOOK            = kSpellSlice.first + 20,   // GK1: the 8 yd magma floor (SV 90610) on a stalker
        SPELL_MAGMA_LOOK_SMALL      = kSpellSlice.first + 21,   // GK6 heroic: the 6 yd lava ring (SV 90608)
        // kSpellSlice.first + 22 .. kSpellSlice.last (215012-215029): spare
    };
    std::uint32_t constexpr kSpellCount = 22;
    static_assert(kSpellSlice.Contains(SPELL_PLANT_STONESKIN) && kSpellSlice.Contains(SPELL_MAGMA_LOOK_SMALL),
        "Grimlok's spells sit in the slice");

    // Creatures. The four totems, the basilisk and the look stalker are UldamanRework.h's (NPC_STONESKIN_TOTEM 301240
    // .. NPC_MAGMA_TOTEM 301243, NPC_GRIMLOKS_BASILISK 301244, NPC_TOTEM_FIELD_LOOK 301245: the field rings, the arcs'
    // channel, the landings).
    using UldamanRework::NPC_TOTEM_FIELD_LOOK;
    // The basilisk's spawn (guid 27529 changes entry to 301244 in rev_grimlok_uldaman.sql; RB-3: found by spawn id).
    std::uint32_t constexpr kBasiliskSpawnId = 27529;

    // Registry tags: the uldaman-shapes drill's Grimlok block 90-99 (BM MechanicDrill.h, WP-G2 row 8; change both
    // together, LESSONS A.3 #4). 91 (the boss in a field) and 99 (a DPS on the basilisk) are the drill's judges only:
    // the live fight registers nothing under them.
    enum GrimlokTags : std::uint32_t
    {
        TAG_FIELD           = 90,   // GK1: a totem field, the tank's only (no damage): the drag
        TAG_DRAG            = 91,   // drill only: the boss in a field
        TAG_MAGMA_THROW     = 92,   // GK6 heroic: the thrown Magma totem's 6 yd landing
        TAG_MAGMA           = 93,   // GK1: the Magma field (everyone)
        TAG_WINDFURY        = 94,   // GK1: the Windfury Stack, the ranged and the healer
        TAG_ARC             = 95,   // GK6 heroic: an arc between two living totems
        TAG_CHAIN_BOLT      = 96,   // GK3: Chain Bolt not kicked (its first strike)
        TAG_CHAIN_SPREAD    = 97,   // GK3: every jump (the cast's 10 yd Spread is telegraph-only: posts nothing)
        TAG_SPIKES          = 98,   // GK4: Earthen Spikes
        TAG_BASILISK        = 99,   // drill only: a DPS on the basilisk
    };

    // The drill's names for the tags (lib/test_uldaman_grimlok.py diffs them against MechanicDrill.h when BM_SRC is
    // set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 10> kDrillTags{ {
        { TAG_FIELD, "kUlTagField" },
        { TAG_DRAG, "kUlTagDrag" },
        { TAG_MAGMA_THROW, "kUlTagMagmaThrow" },
        { TAG_MAGMA, "kUlTagMagma" },
        { TAG_WINDFURY, "kUlTagWindfury" },
        { TAG_ARC, "kUlTagArc" },
        { TAG_CHAIN_BOLT, "kUlTagChainBolt" },
        { TAG_CHAIN_SPREAD, "kUlTagChainSpread" },
        { TAG_SPIKES, "kUlTagSpikes" },
        { TAG_BASILISK, "kUlTagBasilisk" },
    } };

    // Texts (creature_text 4854; lines 0 and 1 are stock, the rest SP's lines, rev_grimlok_uldaman.sql).
    enum GrimlokTexts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // yell (stock)
        SAY_KILL            = 1,    // yell (stock)
        EMOTE_STONESKIN     = 2,    // 41, GK1
        EMOTE_WINDFURY      = 3,    // 41, GK1
        EMOTE_HEALING       = 4,    // 41, GK1
        EMOTE_MAGMA         = 5,    // 41, GK1
        SAY_SPIKES          = 6,    // yell, GK4
        SAY_BLOODLUST       = 7,    // yell, GK5
        EMOTE_MAGMA_THROW   = 8,    // 41, GK6 heroic (the target's name)
        SAY_DEATH           = 9,    // yell
    };

    // `.dbtest uldaman grimlok <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum GrimlokActions : std::int32_t
    {
        ACTION_TEST_PLANT           = 1,    // the next plant now (its type as the rules pick it)
        ACTION_TEST_STONESKIN       = 2,    // a plant of this type now (heroic: at his feet, and a thrown Magma)
        ACTION_TEST_WINDFURY        = 3,
        ACTION_TEST_HEALING         = 4,
        ACTION_TEST_MAGMA           = 5,
        ACTION_TEST_CHAIN           = 6,    // Chain Bolt now
        ACTION_TEST_SPIKES          = 7,    // Earthen Spikes now
        ACTION_TEST_BLOODLUST       = 8,    // Bloodlust now
        ACTION_TEST_THROW           = 9,    // a thrown Magma totem now (any difficulty)
        ACTION_TEST_BREAK           = 10,   // the oldest totem breaks now
        ACTION_TEST_SPINE           = 11,   // one Jade Spine now
    };

    enum GrimlokData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_PLANTS    = 2,
        DATA_TEST_TOTEMS    = 3,
        DATA_TEST_ARCS      = 4,
        DATA_TEST_SPINES    = 5,
        DATA_TEST_KICKS     = 6,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The four fields (GK1)
    // ----------------------------------------------------------------------------------------------------------------
    enum class TotemField : std::uint8_t
    {
        Stoneskin   = 0,
        Windfury    = 1,
        Healing     = 2,
        Magma       = 3,
    };
    std::size_t constexpr kFieldCount = 4;

    constexpr std::size_t IndexOf(TotemField f)
    {
        return static_cast<std::size_t>(f);
    }

    // Stoneskin, Windfury and Healing Spring help whoever stands in them; Magma hurts players only.
    constexpr bool IsHelpful(TotemField f)
    {
        return f != TotemField::Magma;
    }

    // GK2: every field but Magma grows the basilisk's spines.
    constexpr bool FeedsSpines(TotemField f)
    {
        return IsHelpful(f);
    }

    inline constexpr std::array<std::uint32_t, kFieldCount> kTotemEntries{ {
        UldamanRework::NPC_STONESKIN_TOTEM, UldamanRework::NPC_WINDFURY_TOTEM, UldamanRework::NPC_HEALING_SPRING_TOTEM,
        UldamanRework::NPC_MAGMA_TOTEM,
    } };
    inline constexpr std::array<std::uint32_t, kFieldCount> kPlantSpells{ {
        SPELL_PLANT_STONESKIN, SPELL_PLANT_WINDFURY, SPELL_PLANT_HEALING, SPELL_PLANT_MAGMA,
    } };
    // The aura a helpful field keeps on everyone inside (0: Magma has none, its registry zone owns the hit).
    inline constexpr std::array<std::uint32_t, kFieldCount> kFieldAuras{ {
        SPELL_FIELD_STONESKIN, SPELL_FIELD_WINDFURY, SPELL_FIELD_HEALING, 0,
    } };
    inline constexpr std::array<std::uint8_t, kFieldCount> kFieldEmotes{ {
        EMOTE_STONESKIN, EMOTE_WINDFURY, EMOTE_HEALING, EMOTE_MAGMA,
    } };
    inline constexpr std::array<char const*, kFieldCount> kFieldNames{ {
        "stoneskin", "windfury", "healing", "magma",
    } };

    constexpr std::optional<TotemField> FieldOfEntry(std::uint32_t entry)
    {
        for (std::size_t i = 0; i < kFieldCount; ++i)
            if (kTotemEntries[i] == entry)
                return static_cast<TotemField>(i);
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 2067 and "Tuning starting points"; ruling 36: heroic passes as built; section 7 #25 A: the
    // guesses as written; rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // GK1 Totem Fields: first at 6 s, every 20 s (heroic 18 s); a 1.5 s Physical bar, then a totem at his feet
        // and an 8 yd field. Normal: one at a time, standing until the next plant (or broken). Heroic: two a plant (a
        // helpful one at his feet and a thrown Magma), each standing 36 s (two plants), at most four at once (ruling
        // 26: a late plant's totems would otherwise overlap the next pair's; the oldest goes first, TotemsOverCap).
        std::uint32_t constexpr kPlantFirstMs = 6000;
        inline constexpr NH<std::uint32_t> kPlantEveryMs{ 20000, 18000 };
        std::uint32_t constexpr kPlantCastMs = 1500;
        static_assert(kPlantCastMs >= kWarningFloorMs, "the plant's bar meets the warning floor");
        float constexpr kFieldYd = 8.f;
        float constexpr kThrownMagmaYd = 6.f;               // heroic: never walls off the warren on its own
        // V: the Stoneskin field's earth disc (CDI 90872) at disc_scale(8) = 8 / 4.8 (the family quad is 9.6 yd).
        float constexpr kFieldDiscScale = kFieldYd / 4.8f;
        std::uint32_t constexpr kHeroicTotemLifeMs = 36000;
        std::uint32_t constexpr kHeroicTotemCap = 4;        // ruling 26: at most four totems, six arcs
        // HANDOFF s10 decision 3 B (the drag window): after a plant ends he starts no new bar for this long, so the
        // tank's drag gets him (and the basilisk) out of the fresh field before he roots in a cast again. The beats
        // keep their cadence (NextDue); he still swings.
        std::uint32_t constexpr kPlantDragMs = 2000;
        // R-2-S2B m5: a human's call on a helpful totem (ruling 16's tools; Ironaya's Conduit rule, F-1c m1): 3 s of
        // unbroken targeting, 10% of its health in human damage, or a human group's skull. A tab-target or a click to
        // read its name lifts nothing. Once called it stays called.
        float constexpr kHumanCallDamagePct = 10.f;
        std::uint32_t constexpr kHumanCallTargetMs = 3000;
        std::uint32_t constexpr kHumanCallPollMs = 500;
        std::uint32_t constexpr kTotemHealthNormal = 2000;  // the template (HealthModifier on the level 40 base)
        std::uint32_t constexpr kTotemHealthHeroic = 10000; // WP-H's override
        // A field's registry zones are cancelled with their totem; this is only their safety duration.
        std::uint32_t constexpr kFieldSafetyMs = 300000;
        // The field auras: refreshed on everyone inside every poll, each lasting a little longer than two polls.
        std::uint32_t constexpr kFieldPollMs = 500;
        std::uint32_t constexpr kFieldAuraMs = 1500;
        static_assert(kFieldAuraMs > 2 * kFieldPollMs, "a field aura outlasts two polls");
        float constexpr kFieldZBandYd = 6.f;
        float constexpr kStoneskinTakenPct = -50.f;
        float constexpr kWindfuryHastePct = 30.f;
        float constexpr kHealingPctPerSec = 1.f;            // of the unit's own max health (players, the king, his pet)
        std::uint32_t constexpr kHealingTickMs = 1000;
        // Magma: players only, Fire, 8% (heroic 12%) a second; the first tick a warning after the totem stands.
        inline constexpr NH<float> kMagmaPct{ 8.f, 12.f };
        std::uint32_t constexpr kMagmaTickMs = 1000;
        std::uint32_t constexpr kFieldWarnMs = kWarningFloorMs;

        // GK2 Jade Spines: every 3 s the basilisk spends in any field but Magma (summed over the fight), a stack:
        // +10% damage done, up to 5 (heroic 8); the count reasserted every second (rule 25).
        std::uint32_t constexpr kSpineEveryMs = 3000;
        inline constexpr NH<std::uint32_t> kSpineMax{ 5, 8 };
        float constexpr kSpineDamagePct = 10.f;
        float constexpr kSpineScalePct = 3.f;               // V: +3% model scale a stack (the aura's second effect)
        std::uint32_t constexpr kSpineReassertMs = 1000;
        static_assert(kSpineReassertMs >= 1000, "rule 25: reasserted every second");

        // GK3 Chain Bolt: first at 4 s, every 8 s (heroic 6 s); a 2.5 s Nature bar at a random player (the tank
        // included), jumping to 2 more within 10 yd: 15% (heroic 25%) each. Kicked: nothing lands (the reward).
        std::uint32_t constexpr kChainFirstMs = 4000;
        inline constexpr NH<std::uint32_t> kChainEveryMs{ 8000, 6000 };
        std::uint32_t constexpr kChainCastMs = 2500;
        static_assert(kChainCastMs >= kWarningFloorMs, "Chain Bolt's bar meets the warning floor");
        float constexpr kChainJumpYd = 10.f;
        std::uint32_t constexpr kChainJumps = 2;
        inline constexpr NH<float> kChainPct{ 15.f, 25.f };
        std::uint8_t constexpr kChainKickPriority = 2;

        // GK4 Earthen Spikes: first at 8 s, every 12 s (heroic 9 s); a 2 s Physical bar, 5 yd circles under 2
        // (heroic 3) random players (the tank included): 30% (heroic 45%) and Weakened.
        std::uint32_t constexpr kSpikesFirstMs = 8000;
        inline constexpr NH<std::uint32_t> kSpikesEveryMs{ 12000, 9000 };
        std::uint32_t constexpr kSpikesCastMs = 2000;
        static_assert(kSpikesCastMs >= kWarningFloorMs, "the spikes' bar meets the warning floor");
        inline constexpr NH<std::uint32_t> kSpikesCount{ 2, 3 };
        float constexpr kSpikesYd = 5.f;
        inline constexpr NH<float> kSpikesPct{ 30.f, 45.f };
        std::uint32_t constexpr kEruptLookMs = 3000;

        // GK5 Bloodlust: at 40% on him and the basilisk: Magic, +30% haste, 30 s (a purge reward, s7 #10 A).
        float constexpr kBloodlustAtPct = 40.f;
        std::uint32_t constexpr kBloodlustMs = 30000;
        float constexpr kBloodlustHastePct = 30.f;
        std::uint8_t constexpr kBloodlustPurgePriority = 2;

        // GK6 Linked Totems (heroic): the Magma totem flies 2 s to a random player's spot (the tank included): a 6 yd
        // landing, 45% and Weakened; then a 6 yd Magma field. Every living totem links to every other by a 2 yd arc,
        // 15% a second (Nature), no Weakened; drawn a warning before it ticks.
        std::uint32_t constexpr kMagmaFlightMs = 2000;
        static_assert(kMagmaFlightMs >= kWarningFloorMs, "the throw's flight meets the warning floor");
        float constexpr kMagmaLandingPct = 45.f;
        float constexpr kLobMissileSpeed = 15.f;            // yd/s: the lob leaves so it lands with the circle
        std::uint32_t constexpr kLobStalkerMs = 3000;
        float constexpr kArcWidthYd = 2.f;
        float constexpr kArcPct = 15.f;
        std::uint32_t constexpr kArcTickMs = 1000;
        std::uint32_t constexpr kArcWarnMs = kWarningFloorMs;
        // Normal's technical ceiling only (a plant replaces the one before; only `.dbtest` throws add more; logged once
        // when reached). Heroic's cap is ruling 26's four (kHeroicTotemCap; ruling 36 lifts no cap here).
        std::uint32_t constexpr kTotemCeiling = 16;
        static_assert(kHeroicTotemCap < kTotemCeiling, "the ceiling is a safety net above heroic's cap");

        // Bars: a refused cast retries in a second (rule 15); a bar gone with neither callback after this grace ends.
        std::uint32_t constexpr kBarRetryMs = 1000;
        std::uint32_t constexpr kBarLostGraceMs = 1000;
        std::uint32_t constexpr kKillLineCooldownMs = 5000;   // the stock SmartAI row 1's 5 s
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11: no beat starves another; a beat due during a bar keeps its cadence.
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // GK1: the next field. Normal: any of the four but the last one. Heroic (the totem at his feet): a helpful one, not
    // the last helpful one (the Magma totem is thrown beside it). Deterministic in `roll`.
    constexpr TotemField PickField(bool heroic, std::optional<TotemField> last, std::uint32_t roll)
    {
        std::array<TotemField, kFieldCount> pool{};
        std::size_t n = 0;
        for (std::size_t i = 0; i < kFieldCount; ++i)
        {
            TotemField const f = static_cast<TotemField>(i);
            if (heroic && !IsHelpful(f))
                continue;
            if (last && *last == f)
                continue;
            pool[n++] = f;
        }
        return pool[roll % n];
    }

    // GK1 / GK6: a field's radius (heroic's thrown Magma 6 yd, every other field 8 yd).
    constexpr float FieldRadius(bool thrownMagma)
    {
        return thrownMagma ? Tune::kThrownMagmaYd : Tune::kFieldYd;
    }

    // GK1: how many totems a plant stands (heroic: the helpful one and the thrown Magma).
    constexpr std::uint32_t TotemsPerPlant(bool heroic)
    {
        return heroic ? 2u : 1u;
    }

    // Is `p` (height `pz`) inside a field at `center` (height `cz`) of `radius`? The field auras, the heals and the
    // spines read this; the registry circles draw and judge the same disc (RB-36).
    inline bool InField(Vec2 center, float cz, float radius, Vec2 p, float pz)
    {
        return DungeonKit::Distance(center, p) <= radius && std::fabs(pz - cz) <= Tune::kFieldZBandYd;
    }

    // GK2: the spines clock. `accMs` sums the basilisk's time in a feeding field; every kSpineEveryMs of it is one
    // stack, up to the cap. Returns the stacks to add for `stepMs` more inside (`inside` false: nothing accrues).
    inline std::uint32_t AccrueSpines(std::uint32_t& accMs, std::uint32_t stepMs, bool inside, std::uint32_t have,
        std::uint32_t max)
    {
        if (!inside || have >= max)
            return 0;
        accMs += stepMs;
        std::uint32_t const earned = accMs / Tune::kSpineEveryMs;
        accMs %= Tune::kSpineEveryMs;
        return std::min(earned, max - have);
    }

    // GK1 / GK6: how many of the oldest standing totems go before one more stands (heroic: ruling 26's four; normal:
    // the technical ceiling).
    constexpr std::uint32_t TotemsOverCap(std::size_t standing, bool heroic)
    {
        std::size_t const cap = heroic ? Tune::kHeroicTotemCap : Tune::kTotemCeiling;
        return standing + 1 > cap ? static_cast<std::uint32_t>(standing + 1 - cap) : 0u;
    }

    // HANDOFF s10 decision 3 B: no new bar starts inside the drag window after a plant ends at `plantEndedAt`.
    constexpr bool InDragWindow(std::uint32_t now, std::optional<std::uint32_t> plantEndedAt)
    {
        return plantEndedAt && now < *plantEndedAt + Tune::kPlantDragMs;
    }

    // R-2-S2B m5: does a human's call on a totem count (Tune::kHumanCall*)?
    constexpr bool HumanCallCounts(std::uint32_t humanDamage, std::uint32_t maxHealth, std::uint32_t targetRunMs,
        bool skull)
    {
        return skull || targetRunMs >= Tune::kHumanCallTargetMs
            || (maxHealth && float(humanDamage) * 100.f >= Tune::kHumanCallDamagePct * float(maxHealth));
    }

    // GK6: the arcs `n` living totems make (every pair: 1, 3, 6 for 2, 3, 4).
    constexpr std::uint32_t ArcCount(std::uint32_t n)
    {
        return n < 2 ? 0u : n * (n - 1) / 2;
    }

    // GK4: the circles of a cast: one per player up to the count.
    constexpr std::uint32_t SpikesCount(bool heroic, std::uint32_t players)
    {
        return std::min(Tune::kSpikesCount(heroic), players);
    }

    // GK5: Bloodlust fires once, at 40% or below.
    constexpr bool BloodlustDue(float healthPct, bool fired)
    {
        return !fired && healthPct <= Tune::kBloodlustAtPct;
    }

    // GK3: the strikes of a Chain Bolt: the target (index `first`), then up to kChainJumps more, each the nearest
    // player not yet struck within kChainJumpYd of the last one struck. Returns indices into `points`.
    inline std::vector<std::size_t> ChainOrder(std::vector<Vec2> const& points, std::size_t first,
        float jumpYd = Tune::kChainJumpYd, std::uint32_t maxJumps = Tune::kChainJumps)
    {
        std::vector<std::size_t> order;
        if (first >= points.size())
            return order;
        order.push_back(first);
        std::vector<bool> struck(points.size(), false);
        struck[first] = true;
        std::size_t last = first;
        for (std::uint32_t jump = 0; jump < maxJumps; ++jump)
        {
            std::optional<std::size_t> best;
            float bestYd = jumpYd;
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                if (struck[i])
                    continue;
                float const d = DungeonKit::Distance(points[last], points[i]);
                if (d <= bestYd && (!best || d < bestYd))
                {
                    best = i;
                    bestYd = d;
                }
            }
            if (!best)
                break;
            struck[*best] = true;
            order.push_back(*best);
            last = *best;
        }
        return order;
    }

    // The bars (one at a time): the plant first, then the spikes, then Chain Bolt.
    enum class Bar : std::uint8_t
    {
        None,
        Plant,
        Spikes,
        Chain,
    };

    constexpr Bar NextBar(bool plantDue, bool spikesDue, bool chainDue)
    {
        if (plantDue)
            return Bar::Plant;
        if (spikesDue)
            return Bar::Spikes;
        if (chainDue)
            return Bar::Chain;
        return Bar::None;
    }

    constexpr std::uint32_t CastMsOf(Bar bar)
    {
        switch (bar)
        {
            case Bar::Plant:
                return Tune::kPlantCastMs;
            case Bar::Spikes:
                return Tune::kSpikesCastMs;
            case Bar::Chain:
                return Tune::kChainCastMs;
            default:
                return 0;
        }
    }

    // GK6: the lob leaves this long after the throw so it lands with the circle (a far one leaves at once).
    inline std::uint32_t LobDelayMs(float distYd)
    {
        float const flight = distYd / Tune::kLobMissileSpeed * 1000.f;
        return flight >= static_cast<float>(Tune::kMagmaFlightMs) ? 0u
            : static_cast<std::uint32_t>(std::lround(static_cast<float>(Tune::kMagmaFlightMs) - flight));
    }

    // A percent of `max`, rounded (the heals; at least 1 for a living unit).
    constexpr std::uint32_t PctOf(std::uint32_t max, float pct)
    {
        double const v = static_cast<double>(max) * static_cast<double>(pct) / 100.0;
        std::uint32_t const out = static_cast<std::uint32_t>(v + 0.5);
        return out ? out : 1u;
    }
}

#endif
