/*
 * mod-dungeon-bosses, Molten Core: Majordomo Executus's pure rules and numbers (D9;
 * docs/dungeons/molten-core-majordomo-rework.md). No engine header: tests/mcore_majordomo_test.cpp includes it as it
 * is. The data twin is apps/dbc-tools/source/npcs/molten_core/majordomo.py (lib/test_mcore_majordomo.py pins both).
 *
 *   The household   eight guards in two wings, one of each kind in a wing; he himself cannot be attacked
 *   Type timers     one clock per ability, not per guard: the living of its kind take turns
 *   Wing shields    white returns half of Physical, purple half of spell damage; they trade every 30 s
 *   The coals       a thrown player carries a coal to a guard: 15 s without its shield or a Ward
 *   Inheritance     normal: the last guard takes up the dead kinds' signatures; heroic: every survivor, from the death
 *                   of the second of a kind
 *
 * Numbers the design leaves open are marked "D9:" and listed as designer questions in the stage report.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_MAJORDOMO_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_MAJORDOMO_LOGIC_H

#include "BrandsLogic.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace McMajordomo
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_MAJORDOMO;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------

    enum Spell : std::uint32_t
    {
        SPELL_SHIELD_WHITE          = 225560,   // returns half of the Physical damage (the bots' filter reads it)
        SPELL_SHIELD_PURPLE         = 225561,   // returns half of the spell damage
        SPELL_RETURN_WHITE          = 225562,   // what the white shield returns (script amount)
        SPELL_RETURN_PURPLE         = 225563,   // what the purple shield returns
        SPELL_RETURN_WARD           = 225564,   // what a Ward returns
        SPELL_INTO_THE_COALS        = 225565,   // the throw (look, on the thrown player)
        SPELL_COAL_BURN             = 225566,   // 10% a second on the Hot Coal (resolve copy)
        SPELL_COAL_CARRIED          = 225567,   // the coal in hand, 15 s
        SPELL_COAL_CARRY_BURN       = 225568,   // 5% a second to its carrier
        SPELL_COAL_FLIGHT           = 225569,   // the coal's flight into the guard
        SPELL_BURNED_GUARD          = 225570,   // 15 s: no shield, no Ward, no Renew
        SPELL_CHARGE                = 225571,   // the rush (look)
        SPELL_THUNDER_CLAP          = 225572,   // the clap (look)
        SPELL_THUNDER_CLAP_HIT      = 225573,   // 30% within 8 yd, attacks and casts slower for 10 s
        SPELL_FLAME_STRIKE          = 225574,   // the 2 s bar
        SPELL_FLAME_STRIKE_HIT      = 225575,   // 40% within 4 yd (resolve copy)
        SPELL_FLAME_STRIKE_GROUND   = 225576,   // the burning floor (look, on a stalker)
        SPELL_FLAME_STRIKE_BURN     = 225577,   // 20% a second (resolve copy)
        SPELL_SHADOW_STEP           = 225578,   // the step (look)
        SPELL_VOLLEY                = 225579,   // the 3 s cast: kick it
        SPELL_VOLLEY_HIT            = 225580,   // 30% within 30 yd
        SPELL_WARD_CAST             = 225581,   // the 2 s cast: kick it
        SPELL_WARD                  = 225582,   // 10 s: all damage returned
        SPELL_RENEW                 = 225583,   // 4% over 12 s (Magic: a purge takes it)
        SPELL_FIREBALL              = 225584,   // the 2 s bar
        SPELL_FIREBALL_HIT          = 225585,   // 20% on a random player
        SPELL_SHADOW_BOLT           = 225586,   // the 2 s bar
        SPELL_SHADOW_BOLT_HIT       = 225587,   // 25% on the guard's tank
        SPELL_HOLY_FIRE             = 225588,   // the 2 s cast: kick it
        SPELL_HOLY_FIRE_HIT         = 225589,   // 20% on the guard's tank
        SPELL_HOLY_FIRE_BURN        = 225590,   // 3% a second for 10 s (Magic: a healer dispels it)
        SPELL_CHAMPION              = 225591,   // the last guard (look: larger)
        SPELL_ENCOURAGEMENT         = 225592,   // +8% damage a dead guard, 7 at most
        SPELL_IGNITE                = 225593,   // heroic: 2% a second for 10 s, everyone
        SPELL_SHADOW_CRASH          = 225594,   // heroic: the orb leaves (look)
        SPELL_SHADOW_CRASH_HIT      = 225595,   // heroic: 50% within 6 yd (resolve copy)
        SPELL_WHIRLWIND             = 225596,   // heroic: the spin (look), 4 s
        SPELL_WHIRLWIND_HIT         = 225597,   // heroic: 20% a second within 8 yd (resolve copy)
        SPELL_HOLY_NOVA             = 225598,   // heroic: the pulse (look)
        SPELL_HOLY_NOVA_HIT         = 225599,   // heroic: 25% within 10 yd (resolve copy)
        SPELL_HOLY_NOVA_HEAL        = 225600,   // heroic: 2% to every guard in it (script amount)
        SPELL_SHADOW_CRASH_LANDS    = 225601,   // heroic: the orb lands (look, on a stalker)
    };
    constexpr std::uint32_t kSpellFirst = 225560;
    constexpr std::uint32_t kSpellLast = 225601;

    // Stock spells the script still casts (boss_majordomo_executus.cpp).
    enum StockSpell : std::uint32_t
    {
        SPELL_SEPARATION_ANXIETY    = 21095,    // on a guard more than 40 yd from him
        SPELL_TELEPORT_SELF         = 19484,
        SPELL_SUMMON_RAGNAROS       = 19774,
        SPELL_ELEMENTAL_FIRE        = 19773,
        SPELL_RAGNA_EMERGE          = 20568,
        SPELL_RAGNAROS_FADE         = 21107,
        SPELL_RAGNAROS_SUBMERGED    = 21859,
    };

    enum Guard : std::uint32_t
    {
        NPC_FLAME_CASTER            = 302340,
        NPC_SHADOW_WEAVER           = 302341,
    };

    enum Tag : std::uint32_t
    {
        TAG_COALS                   = 1740,     // the Hot Coal
        TAG_CHARGE                  = 1741,     // the others keep off the charged player
        TAG_FLAME_STRIKE            = 1742,
        TAG_FLAME_STRIKE_BURN       = 1743,
        TAG_SHADOW_CRASH            = 1744,
        TAG_WHIRLWIND               = 1745,
        TAG_HOLY_NOVA               = 1746,
        TAG_CARRY                   = 1747,     // bots: a carrier runs to the called guard
        TAG_PARK_NORTH              = 1748,     // bots: the north Elite's place
        TAG_PARK_SOUTH              = 1749,
    };

    // creature_text groups of 12018: stock 0 to 11, ours from 12 (rev_majordomo_molten_core.sql).
    enum Text : std::uint8_t
    {
        SAY_AGGRO                   = 0,
        SAY_SLAY                    = 2,
        SAY_DEFEAT                  = 3,
        SAY_SUMMON_MAJ              = 4,
        SAY_ARRIVAL2_MAJ            = 5,
        SAY_LAST_ADD                = 6,
        SAY_DEFEAT_2                = 7,
        SAY_DEFEAT_3                = 8,
        SAY_RAG_SUM_1               = 9,
        SAY_RAG_SUM_2               = 10,
        SAY_DEATH                   = 11,
        EMOTE_TRADE                 = 12,
        EMOTE_COALS                 = 13,
        EMOTE_DUTY                  = 14,
        SAY_ARRIVAL1_RAG            = 1,        // Ragnaros's own groups
        SAY_ARRIVAL3_RAG            = 3,
    };

    inline constexpr char kGuardScript[] = "npc_mcore_majordomo_guard";
    constexpr std::uint32_t kGossipMenu = 4108;
    constexpr std::uint32_t kFactionFriendly = 1080;

    // ----------------------------------------------------------------------------------------------------------------
    // The household
    // ----------------------------------------------------------------------------------------------------------------

    enum Kind : std::uint8_t
    {
        KIND_ELITE,
        KIND_CASTER,
        KIND_WEAVER,
        KIND_HEALER,
        KIND_COUNT
    };

    enum Wing : std::uint8_t
    {
        WING_NORTH,
        WING_SOUTH,
        WING_COUNT
    };

    constexpr std::size_t kGuards = std::size_t(KIND_COUNT) * WING_COUNT;

    struct KindRow
    {
        std::uint32_t entry;
        char const* key;
        std::int8_t killRank;       // bots: Healers, Weavers, Casters, Elites
    };

    inline constexpr std::array<KindRow, KIND_COUNT> kKinds{ {
        { NPC_FLAMEWAKER_ELITE, "elite", 3 },
        { NPC_FLAME_CASTER, "caster", 4 },
        { NPC_SHADOW_WEAVER, "weaver", 5 },
        { NPC_FLAMEWAKER_HEALER, "healer", 6 },
    } };

    constexpr Kind KindOf(std::uint32_t entry)
    {
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
            if (kKinds[k].entry == entry)
                return Kind(k);
        return KIND_COUNT;
    }

    constexpr std::size_t IndexOf(Wing wing, Kind kind) { return std::size_t(wing) * KIND_COUNT + kind; }
    constexpr Kind KindAt(std::size_t i) { return Kind(i % KIND_COUNT); }
    constexpr Wing WingAt(std::size_t i) { return Wing(i / KIND_COUNT); }

    struct Spot
    {
        float x;
        float y;
    };

    constexpr float kFloorZ = -118.97f;
    // Stock's eight spawn points (creature_summon_groups 12018), four a wing: by wing, then kind.
    inline constexpr std::array<Spot, kGuards> kSpots{ {
        { 752.349f, -1159.19f }, { 738.015f, -1152.22f }, { 747.323f, -1149.24f }, { 761.652f, -1164.3f },
        { 757.246f, -1189.79f }, { 745.916f, -1199.35f }, { 757.364f, -1198.31f }, { 766.734f, -1183.16f },
    } };
    // Bots: where a wing's tank holds its Elite: out of its Healer's Nova, 37 yd from the other wing.
    inline constexpr std::array<Spot, WING_COUNT> kParks{ { { 750.f, -1156.f }, { 757.f, -1193.f } } };
    constexpr Spot kCoals{ 736.5f, -1176.35f };     // the Hot Coal (gameobject 178164)
    constexpr float kCoalsZ = -118.1f;

    constexpr float YardsSq(Spot a, Spot b)
    {
        return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (every percent is of the reference row)
    // ----------------------------------------------------------------------------------------------------------------

    struct Tune
    {
        static constexpr std::uint32_t kGuardHealth = 37500;        // a player, each guard
        static constexpr std::uint32_t kGuardHealthHeroic = 50000;
        static constexpr float kRoomYd = 100.f;
        // N1 the wing shields
        static constexpr std::uint32_t kTradeEveryMs = 30000;
        static constexpr std::uint32_t kTradeFastFromMs = 360000;
        static constexpr std::uint32_t kTradeFastEveryMs = 10000;
        static constexpr std::uint32_t kTradeWarnMs = 3000;
        static constexpr std::uint32_t kReturnPct = 50;
        static constexpr float kMixedYd = 15.f;
        static constexpr std::uint32_t kShieldPollMs = 500;
        // N2 into the coals
        static constexpr std::uint32_t kThrowFirstMs = 15000;
        static constexpr std::uint32_t kThrowEveryMs = 30000;
        static constexpr std::uint32_t kThrowWarnMs = 2000;         // D9: the emote stands this long before it
        static constexpr std::uint32_t kThrowPer = 10;
        static constexpr float kCoalsYd = 5.f;                      // the Hot Coal's own trap radius
        static constexpr float kCoalsPct = 10.f;
        static constexpr std::uint32_t kCoalTickMs = 1000;
        static constexpr float kLandYd = 2.5f;                      // the thrown land on a ring this wide
        static constexpr std::uint32_t kCoalArriveMs = 5000;        // not seen on the coals by then: no coal
        static constexpr std::uint32_t kCarryMs = 15000;
        static constexpr float kCarryPct = 5.f;
        static constexpr float kDeliverYd = 5.f;
        static constexpr float kFlightSpeed = 20.f;
        static constexpr std::uint32_t kBurnedMs = 15000;
        // N3 Charge, then Thunderclap
        static constexpr std::uint32_t kChargeTurnMs = 1500;
        static constexpr float kChargeSpeed = 40.f;                 // D9
        static constexpr float kChargeMinYd = 8.f;                  // D9: nobody farther than this, no charge
        static constexpr float kClapYd = 8.f;
        static constexpr float kClapPct = 30.f;
        static constexpr std::int32_t kClapSlowPct = 20;            // D9: "slowed", no number
        static constexpr std::uint32_t kClapSlowMs = 10000;
        // N4 Flame Strike
        static constexpr std::uint32_t kStrikeWarnMs = 2000;
        static constexpr std::uint32_t kStrikePer = 5;
        static constexpr float kStrikeYd = 4.f;
        static constexpr float kStrikePct = 40.f;
        static constexpr std::uint32_t kFloorMs = 30000;
        static constexpr std::uint32_t kFloorTickMs = 1000;
        static constexpr std::uint32_t kFloorGraceMs = 1000;
        static constexpr float kFloorPct = 20.f;
        // N5 Shadow Step, Shadow Bolt Volley
        static constexpr float kStepMinYd = 15.f;
        static constexpr float kStepBesideYd = 2.f;
        static constexpr std::uint32_t kVolleyCastMs = 3000;
        static constexpr float kVolleyYd = 30.f;
        static constexpr float kVolleyPct = 30.f;
        // N6 Ward
        static constexpr float kWardBelowPct = 30.f;
        static constexpr std::uint32_t kWardCastMs = 2000;
        static constexpr std::uint32_t kWardMs = 10000;
        static constexpr std::uint32_t kWardGapMs = 30000;          // D9: from the cast, a kicked one too
        // N7 Renew
        static constexpr std::uint32_t kRenewMs = 12000;
        static constexpr std::uint32_t kRenewTickMs = 3000;
        static constexpr float kRenewTickPct = 1.f;                 // of the guard's health: 4% in all
        // NF, NB the baselines
        static constexpr std::uint32_t kBoltCastMs = 2000;
        static constexpr float kFireballPct = 20.f;
        static constexpr float kShadowBoltPct = 25.f;
        static constexpr float kHolyFirePct = 20.f;
        static constexpr float kHolyBurnPct = 3.f;
        static constexpr std::uint32_t kHolyBurnMs = 10000;
        static constexpr std::uint32_t kHolyBurnTickMs = 1000;
        // NE, NS
        static constexpr std::uint32_t kEncouragePct = 8;
        static constexpr std::uint32_t kEncourageMax = 7;
        static constexpr std::uint32_t kInspirePct = 25;            // Koro's standard (BrandTune)
        static constexpr float kSeparationYd = 40.f;
        static constexpr std::int32_t kChampionScalePct = 30;       // D9: the look
        // Heroic
        static constexpr float kIgnitePct = 2.f;
        static constexpr std::uint32_t kIgniteMs = 10000;
        static constexpr std::uint32_t kIgniteTickMs = 1000;
        static constexpr std::uint32_t kCrashMs = 3000;
        static constexpr float kCrashYd = 6.f;
        static constexpr float kCrashPct = 50.f;
        static constexpr std::uint32_t kWhirlWarnMs = 1500;
        static constexpr std::uint32_t kWhirlMs = 4000;
        static constexpr std::uint32_t kWhirlTickMs = 1000;
        static constexpr float kWhirlYd = 8.f;
        static constexpr float kWhirlPct = 20.f;
        static constexpr std::uint32_t kNovaWarnMs = 1500;
        static constexpr float kNovaYd = 10.f;
        static constexpr float kNovaPct = 25.f;
        static constexpr float kNovaHealPct = 2.f;
        // Walking back, and the bots
        static constexpr std::uint32_t kWalkMaxMs = 12000;          // then he is put on his spot
        static constexpr float kParkYd = 4.f;
        static constexpr std::uint32_t kParkRenewMs = 15000;
        static constexpr float kCarrySpotYd = 3.f;
        static constexpr std::uint32_t kSlayYellPct = 25;
    };

    constexpr std::uint32_t GuardHealthPerPlayer(bool heroic)
    {
        return heroic ? Tune::kGuardHealthHeroic : Tune::kGuardHealth;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The type timers
    // ----------------------------------------------------------------------------------------------------------------

    enum Ability : std::uint8_t
    {
        AB_FLAME_STRIKE,
        AB_CHARGE,
        AB_STEP,
        AB_WHIRLWIND,
        AB_HOLY_NOVA,
        AB_SHADOW_CRASH,
        AB_IGNITE,
        AB_RENEW,
        AB_FIREBALL,            // the baselines come last: a signature due in the same step goes first
        AB_SHADOW_BOLT,
        AB_HOLY_FIRE,
        AB_COUNT,
        AB_WARD = AB_COUNT      // no clock: a guard under 30% calls it
    };

    enum class Duty : std::uint8_t
    {
        Signature,      // normal: the Champion's too; heroic: every survivor's
        Heroic,         // heroic only, inherited
        Second,         // Renew: inherited on heroic, never by normal's Champion
        Baseline        // dies with its kind
    };

    struct AbilityRow
    {
        char const* key;
        Kind kind;
        Duty duty;
        std::uint32_t firstMs;
        std::uint32_t everyMs;
        bool instant;               // needs no free caster (a cast beside whatever he does)
        std::uint32_t retryMs;      // every caster is busy: it waits this long, then skips its turn
    };

    inline constexpr std::array<AbilityRow, AB_COUNT> kAbilities{ {
        { "strike", KIND_CASTER, Duty::Signature, 5000, 15000, false, 6000 },
        { "charge", KIND_ELITE, Duty::Signature, 8000, 20000, false, 6000 },
        { "step", KIND_WEAVER, Duty::Signature, 12000, 20000, false, 6000 },
        { "whirl", KIND_ELITE, Duty::Heroic, 18000, 20000, false, 6000 },
        { "nova", KIND_HEALER, Duty::Heroic, 3000, 20000, false, 6000 },
        { "crash", KIND_WEAVER, Duty::Heroic, 2000, 20000, true, 0 },
        { "ignite", KIND_CASTER, Duty::Heroic, 20000, 30000, true, 0 },
        { "renew", KIND_HEALER, Duty::Second, 10000, 15000, true, 0 },
        { "fireball", KIND_CASTER, Duty::Baseline, 3000, 3000, false, 900 },
        { "shadowbolt", KIND_WEAVER, Duty::Baseline, 4000, 5000, false, 1500 },     // D9: no cadence in the design
        { "holyfire", KIND_HEALER, Duty::Baseline, 6000, 10000, false, 2500 },      // D9
    } };

    using Living = std::array<bool, kGuards>;

    constexpr std::uint32_t CountLiving(Living const& alive)
    {
        std::uint32_t n = 0;
        for (bool const a : alive)
            n += a ? 1 : 0;
        return n;
    }

    constexpr std::uint32_t LivingOf(Kind kind, Living const& alive)
    {
        return (alive[IndexOf(WING_NORTH, kind)] ? 1 : 0) + (alive[IndexOf(WING_SOUTH, kind)] ? 1 : 0);
    }

    // Whether `duty` passes to the survivors once both of its kind are dead.
    constexpr bool Passes(Duty duty, bool heroic, std::uint32_t living)
    {
        if (duty == Duty::Baseline)
            return false;
        return heroic || (duty == Duty::Signature && living == 1);
    }

    // Who may cast an ability of `kind`: its living twins, else the heirs. Empty: nobody.
    inline std::vector<std::size_t> CasterPool(Kind kind, Duty duty, bool heroic, Living const& alive)
    {
        std::vector<std::size_t> pool;
        if (duty == Duty::Heroic && !heroic)
            return pool;

        bool const own = LivingOf(kind, alive) > 0;
        if (!own && !Passes(duty, heroic, CountLiving(alive)))
            return pool;
        for (std::size_t i = 0; i < kGuards; ++i)
            if (alive[i] && (!own || KindAt(i) == kind))
                pool.push_back(i);
        return pool;
    }

    // The next of `pool` after `last` that `free(i)` accepts (the twins, or the heirs, take turns).
    template <class Free>
    std::optional<std::size_t> TakeTurn(std::vector<std::size_t> const& pool, std::size_t last, Free&& free)
    {
        for (bool const after : { true, false })
            for (std::size_t const i : pool)
                if ((i > last) == after && free(i))
                    return i;
        return std::nullopt;
    }

    // The first due time after `now` on the grid due, due + every, ...
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t every, std::uint32_t now)
    {
        if (!every || now < due)
            return due;
        return due + ((now - due) / every + 1) * every;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The trades and the throws
    // ----------------------------------------------------------------------------------------------------------------

    // The first trade after `ms`: 0:30, 1:00, ... 6:00, then every 10 s.
    constexpr std::uint32_t TradeAfter(std::uint32_t ms)
    {
        if (ms < Tune::kTradeFastFromMs)
            return (ms / Tune::kTradeEveryMs + 1) * Tune::kTradeEveryMs;
        return (ms / Tune::kTradeFastEveryMs + 1) * Tune::kTradeFastEveryMs;
    }

    constexpr std::uint32_t ThrowAfter(std::uint32_t ms)
    {
        return ms < Tune::kThrowFirstMs ? Tune::kThrowFirstMs
            : NextDue(Tune::kThrowFirstMs, Tune::kThrowEveryMs, ms);
    }

    // A brand waits out the 3 s before a trade or a throw (HANDOFF 3.12). `trades`: the Champion's wings trade no more.
    constexpr bool BrandBusyAt(std::uint32_t ms, bool trades = true)
    {
        return (trades && MoltenCoreKit::EndingSoon(TradeAfter(ms) - ms))
            || MoltenCoreKit::EndingSoon(ThrowAfter(ms) - ms);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The shields
    // ----------------------------------------------------------------------------------------------------------------

    enum Wears : std::uint8_t
    {
        WEARS_NONE                  = 0,
        WEARS_WHITE                 = 1,
        WEARS_PURPLE                = 2,
        WEARS_WARD                  = 4,
    };

    struct GuardView
    {
        bool alive = false;
        bool burned = false;
        bool away = false;          // stepped, charging or walking back: it keeps its own color and mixes with nobody
        Spot at{};
    };

    constexpr std::uint8_t ColorOf(Wing wing, Wing white) { return wing == white ? WEARS_WHITE : WEARS_PURPLE; }

    // What every guard wears now. The last guard (the Champion) and a burned one wear nothing; a guard within 15 yd of
    // one of the other color wears both (Mixed ranks).
    inline std::array<std::uint8_t, kGuards> ShieldsOf(std::array<GuardView, kGuards> const& guards, Wing white)
    {
        std::array<std::uint8_t, kGuards> out{};
        std::uint32_t living = 0;
        for (GuardView const& g : guards)
            living += g.alive ? 1 : 0;
        if (living < 2)
            return out;

        for (std::size_t i = 0; i < kGuards; ++i)
        {
            GuardView const& g = guards[i];
            if (!g.alive || g.burned)
                continue;

            out[i] = ColorOf(WingAt(i), white);
            if (g.away)
                continue;
            for (std::size_t j = 0; j < kGuards; ++j)
            {
                GuardView const& o = guards[j];
                if (WingAt(j) != WingAt(i) && o.alive && !o.burned && !o.away
                    && YardsSq(g.at, o.at) <= Tune::kMixedYd * Tune::kMixedYd)
                    out[i] |= ColorOf(WingAt(j), white);
            }
        }
        return out;
    }

    // The part of a hit that comes back on who dealt it. A guard's current target is never burned.
    constexpr std::uint32_t ReturnPct(std::uint8_t wears, bool physical, bool byItsTarget)
    {
        if (byItsTarget)
            return 0;
        if (wears & WEARS_WARD)
            return 100;
        return wears & (physical ? WEARS_WHITE : WEARS_PURPLE) ? Tune::kReturnPct : 0;
    }

    constexpr std::uint32_t ReturnedOf(std::uint32_t damage, std::uint32_t pct)
    {
        return std::uint32_t(std::uint64_t(damage) * pct / 100);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encouragement, the coal, the crowd
    // ----------------------------------------------------------------------------------------------------------------

    // A guard's percent after `dead` deaths, and under a standard of Koro's brand.
    constexpr float GuardPct(float pct, std::uint32_t dead, bool inspired)
    {
        return pct * float(100 + Tune::kEncouragePct * std::min(dead, Tune::kEncourageMax)) / 100.f
            * (inspired ? float(100 + Tune::kInspirePct) / 100.f : 1.f);
    }

    // Where the `i`th of `n` thrown players lands on the coals.
    inline Spot LandingSpot(std::uint32_t i, std::uint32_t n)
    {
        float const a = 6.2831853f * float(i) / float(std::max(1u, n));
        return { kCoals.x + std::cos(a) * Tune::kLandYd, kCoals.y + std::sin(a) * Tune::kLandYd };
    }

    enum class CoalStep : std::uint8_t
    {
        Wait,       // on the coals, or not there yet
        Take,       // off them: the coal is picked up
        Lost        // never got there
    };

    // A throw only asks the client to move: until it answers, the server has the player where they stood before, off
    // the coals. So the coal is armed only once they have been `seen` on them (this look counts), and a throw that
    // never lands gives none.
    constexpr CoalStep CoalPickup(bool& seen, bool onCoals, std::uint32_t sinceThrowMs)
    {
        if (onCoals)
        {
            seen = true;
            return CoalStep::Wait;
        }
        if (seen)
            return CoalStep::Take;
        return sinceThrowMs >= Tune::kCoalArriveMs ? CoalStep::Lost : CoalStep::Wait;
    }

    struct CoalTarget
    {
        std::size_t guard = 0;
        std::int8_t killRank = 0;
        bool warded = false;
        bool burned = false;
        bool taken = false;         // another bot already carries a coal to it
    };

    // The guard a bot brings its coal to: a Warded one, else the first of the kill order that has its shield. Humans
    // go where their own target is.
    inline std::optional<std::size_t> CallGuard(std::vector<CoalTarget> const& guards)
    {
        std::optional<std::size_t> best;
        int bestScore = 0;
        for (CoalTarget const& g : guards)
        {
            int const score = 1000 + g.killRank + (g.warded ? 200 : 0) - (g.burned ? 100 : 0) - (g.taken ? 400 : 0);
            if (!best || score > bestScore)
            {
                best = g.guard;
                bestScore = score;
            }
        }
        return best;
    }

    // Registry records at once with `raid` players: the coals, the strikes and their floors (a new one a death: at most
    // two burn together at the pace of the kill), the charge ring, the carriers' spots, the parks, heroic's three.
    constexpr std::uint32_t PeakMechanics(std::uint32_t raid, bool heroic)
    {
        auto const per = [raid](std::uint32_t k) { return std::max(1u, (raid + k / 2) / k); };
        return 1 + per(Tune::kStrikePer) + 2 + 1 + per(Tune::kThrowPer) + 2 + (heroic ? 3 : 0);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Cache of the Firelord (instance_molten_core_rework.cpp fills it: his items join the chest's own table when it
    // is first opened)
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t kCacheItemsMax = 40;    // no raid is owed more: a save that says so is not believed

    // The items owed at his win: the frame's count (1 per 5 of the raid held at the pull). A slot set DONE by hand has
    // none, so it counts the players there are.
    constexpr std::uint32_t CacheItems(std::uint32_t counted, std::uint32_t players)
    {
        return std::min(counted ? counted : std::max(1u, players / 5), kCacheItemsMax);
    }

    // The end of the instance's save string: " L <items owed>". The states' reader stops before it.
    inline std::string FormatCacheSave(std::uint32_t owed)
    {
        return " L " + std::to_string(owed);
    }

    // What the string says is still owed; 0 for a save without it (the stock script's, an older one).
    inline std::uint32_t ReadCacheSave(std::string const& save)
    {
        std::size_t const at = save.rfind(" L ");
        std::uint32_t owed = 0;
        if (at == std::string::npos)
            return 0;
        for (std::size_t i = at + 3; i < save.size() && save[i] >= '0' && save[i] <= '9' && owed <= kCacheItemsMax; ++i)
            owed = owed * 10 + std::uint32_t(save[i] - '0');
        return owed <= kCacheItemsMax ? owed : 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The defeat and the summoning (stock's times)
    // ----------------------------------------------------------------------------------------------------------------

    enum Scene : std::uint8_t
    {
        SCENE_DEFEAT_2              = 1,
        SCENE_DEFEAT_3,
        SCENE_TELEPORT,
        SCENE_WALK,
        SCENE_BEHOLD,
        SCENE_EMERGE,
        SCENE_RAGNAROS_1,
        SCENE_INFIDELS,
        SCENE_RAGNAROS_3,
        SCENE_FIRE,
    };

    struct SceneTime
    {
        static constexpr std::uint32_t kDefeat2 = 7500;
        static constexpr std::uint32_t kDefeat3 = 8000;
        static constexpr std::uint32_t kTeleport = 21500;
        static constexpr std::uint32_t kWalk = 5000;
        static constexpr std::uint32_t kBehold = 11500;
        static constexpr std::uint32_t kEmerge = 15000;
        static constexpr std::uint32_t kRagnaros1 = 16700;
        static constexpr std::uint32_t kInfidels = 11700;
        static constexpr std::uint32_t kRagnaros3 = 8700;
        static constexpr std::uint32_t kFire = 16500;
        static constexpr std::uint32_t kGone = 10000;
    };

    constexpr Point3 kSummonWalk{ 830.9636f, -814.7055f, -228.9733f, 0.f };
    constexpr std::uint32_t kSummonWalkPoint = 1;
}

#endif
