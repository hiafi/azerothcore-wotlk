/*
 * mod-dungeon-bosses, Molten Core: Golemagg's pure rules and numbers (D8;
 * docs/dungeons/molten-core-golemagg-rework.md; HANDOFF 3.12, 7.7 j). No engine header: tests/mcore_golemagg_test.cpp
 * includes it as it is, and apps/dbc-tools/lib/test_mcore_golemagg.py reads the ids and the numbers out of it.
 *
 * SlagLoop is the fight's clock. Molten for 30 s, then Crusted for up to 20 s, from the pull. While Crusted, each dog
 * brought to half is noted; the second one cracks the crust and he is Molten again at once (heroic: Overheated, +1). A
 * Crusted that runs out cools him to nothing.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_GOLEMAGG_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_GOLEMAGG_LOGIC_H

#include "MoltenCoreRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace McGolemagg
{
    using namespace MoltenCoreRework;

    constexpr std::uint32_t kSlot = SLOT_GOLEMAGG;
    inline constexpr char kRagerScript[] = "npc_core_rager_rework";

    enum GolemaggSpell : std::uint32_t
    {
        // Kept as stock
        SPELL_PYROBLAST                 = 20228,
        SPELL_TRUST_AURA                = 20556,    // on him: Trust on every dog within 30 yd, each second
        SPELL_MANGLE                    = 19820,
        SPELL_FULL_HEAL                 = 17683,

        SPELL_MOLTEN                    = 225480,   // the state's look
        SPELL_CRUSTED                   = 225481,   // the state: half damage taken
        SPELL_OVERHEATED                = 225482,   // heroic: +20% damage taken a stack
        SPELL_SPLASH_HIT                = 225483,   // 30% Fire in 3 yd (resolve copy)
        SPELL_QUAKE_HIT                 = 225484,   // 30% Physical round him (resolve copy)
        SPELL_QUAKE_LOOK                = 225485,
        SPELL_CHAIN_HIT                 = 225486,   // 40% Fire to whoever crosses a taut chain (resolve copy)
        SPELL_REFUSE_LOOK               = 225487,   // on the dog
        SPELL_WOUND_LOOK                = 225488,   // on him
        SPELL_CRACK_LOOK                = 225489,
        SPELL_SIC_MARK                  = 225490,   // on the prey
    };

    enum GolemaggTag : std::uint32_t
    {
        TAG_SPLASH                      = 1725,
        TAG_QUAKE                       = 1726,
        TAG_QUAKE_TANK                  = 1727,
        TAG_CHAIN                       = 1728,
        TAG_SIC                         = 1729,
        TAG_DOG_HOLD                    = 1730,
    };

    // creature_text groups
    enum GolemaggText : std::uint8_t
    {
        EMOTE_CRUSTED                   = 0,
        EMOTE_MOLTEN                    = 1,
        EMOTE_CRACK                     = 2,
        EMOTE_SIC                       = 3,        // $n: the prey
        EMOTE_OVERHEATED                = 4,

        EMOTE_RAGER_REFUSE              = 0,        // the Core Rager's stock line
    };

    struct Tune
    {
        // N1
        static constexpr std::uint32_t kMoltenMs = 30000;
        static constexpr std::uint32_t kCrustedMs = 20000;
        static constexpr std::int32_t kCrustedTakenPct = -50;
        // NP
        static constexpr std::uint32_t kPyroEveryMs = 7000;
        static constexpr std::uint32_t kPyroPer = 10;
        // N2
        static constexpr std::uint32_t kSplashEveryMs = 1000;
        static constexpr std::uint32_t kSplashPer = 10;
        static constexpr std::uint32_t kSplashWarnMs = 1500;
        static constexpr float kSplashRadius = 3.f;
        static constexpr float kSplashAwayYd = 5.f;
        static constexpr float kSplashPct = 30.f;
        // N3
        static constexpr std::uint32_t kQuakeEveryMs = 5000;
        static constexpr std::uint32_t kQuakeWarnMs = 2000;
        static constexpr float kQuakeRadius = 18.f;
        static constexpr float kQuakePct = 30.f;
        // N4
        static constexpr float kTautYd = 30.f;          // Trust's own reach
        static constexpr float kSlackYd = 27.f;         // a dog that hovers at 30 warns once, not again and again
        static constexpr std::uint32_t kChainWarnMs = 2000;     // seen to burn, and harmless, this long (user ruling)
        static constexpr float kChainWidth = 2.f;
        static constexpr float kChainPct = 40.f;
        // N5
        static constexpr std::int32_t kRefusePct = 50;
        static constexpr float kWoundPct = 2.f;
        static constexpr float kWoundPctHeroic = 1.25f;         // half a dog costs about as much as it wounds him
        static constexpr std::uint32_t kRagerHealth = 12500;
        static constexpr std::uint32_t kRagerHealthHeroic = 15000;
        static constexpr float kLeashYd = 100.f;
        // The dogs' bite on their tank (stock)
        static constexpr std::uint32_t kMangleFirstMs = 7000;
        static constexpr std::uint32_t kMangleEveryMs = 10000;
        // N7
        static constexpr std::uint32_t kSicAtMs = 10000;
        static constexpr std::uint32_t kSicMs = 10000;
        static constexpr std::uint32_t kSicGraceMs = 1500;  // no bite sooner: the prey may have stood beside it
        static constexpr float kSicSpeed = 6.3f;            // yd/s; a player runs 7
        static constexpr float kSicReachYd = 4.f;
        static constexpr float kSicFleeYd = 8.f;
        static constexpr float kSicFromYd = 10.f;           // rather a prey this far from the dog, and more
        // H8
        static constexpr std::uint32_t kHeatTakenPct = 20;
        static constexpr std::uint32_t kHeatSplashPer = 20;
        static constexpr float kHeatQuakeYd = 3.f;
        // A ceiling for the floor and the registry's budget, not a rule of the fight: ten cracks in a row is past the
        // length of a kill.
        static constexpr std::uint32_t kHeatCeiling = 10;
        // The brand of Koro's Inspire (brands.py INSPIRE_DAMAGE_PCT)
        static constexpr float kInspiredPct = 25.f;
        // Bots (section 7 #26): crack up to this many stacks, then let one Crusted run out.
        static constexpr std::uint32_t kBotHeat = 2;
        // Bots: in a Crusted they let run out, the melee wait this far outside the Earthquake.
        static constexpr float kMeleeWaitYd = 2.f;
        static constexpr float kMeleeSpotYd = 3.f;              // each one's place, its middle this much further out
        static constexpr float kMeleeAsideRad = 0.6f;           // off the dogs' hold: 15 yd and more from their tank
        // Due as the first Earthquake lands, renewed with half left: too little time to go back to him and return.
        static constexpr std::uint32_t kMeleeSpotMs = 5000;
        static constexpr std::uint32_t kMeleeSpotRenewMs = 2500;
        // Bots: both dogs are held here, seen from him. Outside a two-stack Earthquake (24 yd), and near enough that a
        // dog brought back after a Sic lets its chain go slack wherever in the hold it stands.
        static constexpr float kHoldYd = 25.f;
        static constexpr float kGroundUpYd = 8.f;               // his floor climbs by up to 9 yd over 33 yd
        static constexpr float kHoldBearingDeg = 60.f;
        static constexpr float kHoldRadius = 3.f;
        static constexpr std::uint32_t kHoldMs = 20000;
        static constexpr std::uint32_t kHoldRenewMs = 15000;
    };

    constexpr std::uint32_t RagerHealth(bool heroic, std::uint32_t players)
    {
        return (heroic ? Tune::kRagerHealthHeroic : Tune::kRagerHealth) * players;
    }

    // `perTen`: 1 per 10 players, `perTwenty`: 1 per 20 (both at least 1).
    constexpr std::uint32_t SplashCount(std::uint32_t perTen, std::uint32_t perTwenty, std::uint32_t heat)
    {
        return perTen + perTwenty * heat;
    }

    constexpr float QuakeRadius(std::uint32_t heat)
    {
        return Tune::kQuakeRadius + Tune::kHeatQuakeYd * static_cast<float>(heat);
    }

    constexpr std::uint32_t WoundOf(std::uint32_t maxHealth, bool heroic)
    {
        double const pct = heroic ? Tune::kWoundPctHeroic : Tune::kWoundPct;
        return static_cast<std::uint32_t>(static_cast<double>(maxHealth) * pct / 100.0);
    }

    // The chain is taut past 30 yd (it burns `kChainWarnMs` later) and goes cold within 27.
    constexpr bool ChainTaut(bool taut, float yd)
    {
        return yd > (taut ? Tune::kSlackYd : Tune::kTautYd);
    }

    // The dogs' tank spot for the bots, on the plane.
    inline Vec2 HoldSpot(Vec2 const& boss)
    {
        float const bearing = Tune::kHoldBearingDeg * 3.14159265f / 180.f;
        return Vec2{ boss.x + std::cos(bearing) * Tune::kHoldYd, boss.y + std::sin(bearing) * Tune::kHoldYd };
    }

    // The bots turn on the dogs in this Crusted (else they stay on him and let it cool).
    constexpr bool BotsCrack(bool heroic, std::uint32_t heat)
    {
        return !heroic || heat < Tune::kBotHeat;
    }

    // Bots: the melee stand this far from him and more, until he is Molten again. 0: they stay on their target.
    constexpr float MeleeWaitYd(bool heroic, bool molten, std::uint32_t heat)
    {
        return molten || BotsCrack(heroic, heat) ? 0.f : QuakeRadius(heat) + Tune::kMeleeWaitYd;
    }

    // The bearings a waiting melee bot tries: `own`, where it stands, then ever further to both sides, but none near
    // the dogs' hold (`hold`), where their tank and the chains are.
    inline std::vector<float> MeleeWaitBearings(float own, float hold)
    {
        constexpr float kPi = 3.14159265f;
        std::vector<float> out;
        for (float off = 0.f; off <= kPi; off += 0.35f)
            for (float const side : { 1.f, -1.f })
                if ((off > 0.f || side > 0.f)
                    && std::fabs(std::remainder(own + side * off - hold, 2.f * kPi)) >= Tune::kMeleeAsideRad)
                    out.push_back(own + side * off);
        return out;
    }

    struct PreyView
    {
        float yards = 0.f;          // to the dog that will hunt
        bool spared = false;        // a tank who holds nothing now, a brand's carrier: only when nobody else is left
    };

    // The dog's prey (section 7, 2026-12-23): anyone not spared who stands 10 yd and more from it, else anyone not
    // spared, else anyone. `roll` is any random number.
    inline std::optional<std::size_t> PreyOf(std::vector<PreyView> const& all, std::uint32_t roll)
    {
        for (int step = 0; step < 3; ++step)
        {
            std::vector<std::size_t> pool;
            for (std::size_t i = 0; i < all.size(); ++i)
                if ((step == 2 || !all[i].spared) && (step > 0 || all[i].yards >= Tune::kSicFromYd))
                    pool.push_back(i);
            if (!pool.empty())
                return pool[roll % pool.size()];
        }
        return std::nullopt;
    }

    // Who the bots' main tank is matters only beside another one: with both alive the main tank leaves the hunting dog
    // alone (it ignores taunts, and chasing it would drag it to Golemagg). A lone tank keeps every order it has.
    constexpr bool MainTankLeavesHunter(std::size_t livingTanks) { return livingTanks >= 2; }

    enum class Slag : std::uint8_t
    {
        Molten,
        Crusted
    };

    // What happened in one step of the clock.
    struct SlagStep
    {
        bool splash = false;
        bool sic = false;
        bool quake = false;         // its warning starts
        bool hardened = false;      // Molten ran out
        bool cooled = false;        // Crusted ran its full time: Molten, and no heat left
    };

    class SlagLoop
    {
    public:
        void Start(bool heroic)
        {
            *this = SlagLoop();
            _heroic = heroic;
        }

        SlagStep Update(std::uint32_t diffMs)
        {
            SlagStep step;
            std::uint32_t const before = _ms;
            _ms += diffMs;
            if (_state == Slag::Molten)
            {
                if (_ms >= Tune::kMoltenMs)
                {
                    Enter(Slag::Crusted, _ms - Tune::kMoltenMs);
                    step.hardened = true;
                    return step;
                }

                step.splash = _ms / Tune::kSplashEveryMs != before / Tune::kSplashEveryMs;
                step.sic = before < Tune::kSicAtMs && _ms >= Tune::kSicAtMs;
                return step;
            }

            if (_ms >= Tune::kCrustedMs)
            {
                Enter(Slag::Molten, _ms - Tune::kCrustedMs);
                _heat = 0;
                step.cooled = true;
                return step;
            }

            // The first lands 5 s after the crust, the fourth as it goes.
            step.quake = Quakes(_ms) != Quakes(before);
            return step;
        }

        // `dog` (0 or 1) was brought to half. True: the second one of this Crusted, the crust cracks.
        bool Halved(std::size_t dog)
        {
            if (_state != Slag::Crusted || dog >= _halved.size())
                return false;

            _halved[dog] = true;
            if (!_halved[0] || !_halved[1])
                return false;

            Enter(Slag::Molten, 0);
            if (_heroic)
                _heat = std::min(_heat + 1, Tune::kHeatCeiling);

            return true;
        }

        // `.dbtest`: the state's end now, as if its time had run out.
        void Skip() { _ms = _state == Slag::Molten ? Tune::kMoltenMs : Tune::kCrustedMs; }
        void SetHeat(std::uint32_t heat) { _heat = std::min(heat, Tune::kHeatCeiling); }

        Slag State() const { return _state; }
        bool Molten() const { return _state == Slag::Molten; }
        std::uint32_t StateMs() const { return _ms; }
        std::uint32_t Heat() const { return _heat; }
        bool WasHalved(std::size_t dog) const { return dog < _halved.size() && _halved[dog]; }

    private:
        // Warnings started by `ms` into a Crusted.
        static constexpr std::uint32_t Quakes(std::uint32_t ms)
        {
            return (ms + Tune::kQuakeWarnMs) / Tune::kQuakeEveryMs;
        }

        void Enter(Slag state, std::uint32_t ms)
        {
            _state = state;
            _ms = ms;
            _halved = {};
        }

        Slag _state = Slag::Molten;
        std::uint32_t _ms = 0;
        std::uint32_t _heat = 0;
        std::array<bool, 2> _halved{};
        bool _heroic = false;
    };

    // Registry mechanics of his own at once, at worst: the circles of the last 2.5 s (the warning and the tail), the
    // Earthquake and its tank hit, two chains with a hit each, the prey's run, two holds.
    constexpr std::uint32_t PeakMechanics(std::uint32_t perTen, std::uint32_t perTwenty, std::uint32_t heat)
    {
        return SplashCount(perTen, perTwenty, heat) * 3 + 2 + 4 + 1 + 2;
    }
}

#endif
