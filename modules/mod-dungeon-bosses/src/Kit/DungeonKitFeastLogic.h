/*
 * mod-dungeon-bosses, the shared dungeon kit: the feast's pure rules (promoted from Razorfen Downs'
 * RazorfenDownsKitLogic.h, RFD WP-S0 P6, by Maraudon KT-MAR, HANDOFF section 7 #9 A; behavior unchanged). The boss
 * eats a unit for a heal and a stack (RFD: the Idol's Devour, Glutton's Feeding; Maraudon: Noxxion's Reabsorb,
 * Meshlok's Harvest). No engine headers; host-tested by tests/kit_feast_test.cpp (and by RFD's
 * tests/razorfen_downs_shared_test.cpp through its re-export). The engine half is DungeonKitFeast.h.
 *
 *   PickFood     the meal: the nearest valid food (in reach when maxYd > 0), ties within kFoodTieYd broken by the
 *                lower rank, then the lower guid
 *   FeastClock   one meal: Approach (the boss walks to it or it is pulled in; `approachMs` 0 = no limit) until
 *                within reachYd, then Eating for mealMs, then the Meal step (heal, stack, consume)
 *   FeastStacks  the stacks a fight has eaten, capped (`cap` 0 = none)
 *   HealAmount   a meal's heal: `pct` percent of the maximum health, rounded
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FEAST_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FEAST_LOGIC_H

#include "DungeonKitMath.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // The food pick
    // ----------------------------------------------------------------------------------------------------------------
    struct FoodView
    {
        std::uint64_t guid = 0;
        Vec2 at;
        float z = 0.f;
        std::uint32_t rank = 0;     // the WP's tie-break (lower first): a corpse kind, an add's priority
        bool valid = true;          // false: eaten, dead, out of the room, already claimed
    };

    float constexpr kFoodTieYd = 0.1f;

    // The index of the food to eat, or nothing (no valid food, or none within maxYd when maxYd > 0).
    inline std::optional<std::size_t> PickFood(std::vector<FoodView> const& foods, Vec2 from, float maxYd = 0.f)
    {
        std::optional<std::size_t> best;
        float bestYd = 0.f;
        for (std::size_t i = 0; i < foods.size(); ++i)
        {
            FoodView const& f = foods[i];
            if (!f.valid)
                continue;

            float const yd = std::hypot(f.at.x - from.x, f.at.y - from.y);
            if (maxYd > 0.f && yd > maxYd)
                continue;

            if (!best)
            {
                best = i;
                bestYd = yd;
                continue;
            }
            FoodView const& b = foods[*best];
            bool better = false;
            if (yd < bestYd - kFoodTieYd)
                better = true;
            else if (yd <= bestYd + kFoodTieYd)
                better = f.rank < b.rank || (f.rank == b.rank && f.guid < b.guid);
            if (better)
            {
                best = i;
                bestYd = yd;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // One meal's clock
    // ----------------------------------------------------------------------------------------------------------------
    struct FeastTuning
    {
        std::uint32_t mealMs = 3000;        // eating, from the arrival to the Meal step
        float healPct = 0.f;                // percent of the boss's maximum health at the Meal step
        std::uint32_t stackCap = 0;         // 0: no cap
        float reachYd = 3.f;                // the boss and the food this close: arrived
        std::uint32_t approachMs = 8000;    // 0: no limit; past it the meal fails (TimedOut)
    };

    enum class FeastPhase : std::uint8_t
    {
        Idle,
        Approach,
        Eating,
        Done,
    };

    enum class FeastStep : std::uint8_t
    {
        None,
        Arrived,        // Approach -> Eating
        Meal,           // Eating -> Done: heal, stack, consume the food
        TimedOut,       // Approach -> Done without a meal
    };

    class FeastClock
    {
    public:
        void Begin(FeastTuning const& tuning)
        {
            _tuning = tuning;
            _phase = FeastPhase::Approach;
            _ms = 0;
        }

        // `distanceYd`: the boss to the food now.
        FeastStep Update(std::uint32_t diff, float distanceYd)
        {
            switch (_phase)
            {
                case FeastPhase::Approach:
                    _ms += diff;
                    if (distanceYd <= _tuning.reachYd)
                    {
                        _phase = FeastPhase::Eating;
                        _ms = 0;
                        return FeastStep::Arrived;
                    }
                    if (_tuning.approachMs && _ms >= _tuning.approachMs)
                    {
                        _phase = FeastPhase::Done;
                        return FeastStep::TimedOut;
                    }
                    return FeastStep::None;
                case FeastPhase::Eating:
                    _ms += diff;
                    if (_ms >= _tuning.mealMs)
                    {
                        _phase = FeastPhase::Done;
                        return FeastStep::Meal;
                    }
                    return FeastStep::None;
                default:
                    return FeastStep::None;
            }
        }

        void Stop() { _phase = FeastPhase::Idle; _ms = 0; }
        FeastPhase Phase() const { return _phase; }
        bool Active() const { return _phase == FeastPhase::Approach || _phase == FeastPhase::Eating; }
        std::uint32_t PhaseMs() const { return _ms; }
        FeastTuning const& Tuning() const { return _tuning; }

    private:
        FeastTuning _tuning;
        FeastPhase _phase = FeastPhase::Idle;
        std::uint32_t _ms = 0;
    };

    // The stacks eaten this fight.
    class FeastStacks
    {
    public:
        explicit FeastStacks(std::uint32_t cap = 0) : _cap(cap) { }

        void SetCap(std::uint32_t cap) { _cap = cap; }
        // One meal: the stacks after it (unchanged at the cap).
        std::uint32_t Eat()
        {
            if (!AtCap())
                ++_stacks;
            return _stacks;
        }
        bool AtCap() const { return _cap && _stacks >= _cap; }
        std::uint32_t Stacks() const { return _stacks; }
        std::uint32_t Cap() const { return _cap; }
        void Reset() { _stacks = 0; }

    private:
        std::uint32_t _cap = 0;
        std::uint32_t _stacks = 0;
    };

    inline std::uint32_t HealAmount(std::uint32_t maxHealth, float pct)
    {
        if (pct <= 0.f)
            return 0;

        return std::uint32_t(std::lround(double(maxHealth) * double(pct) / 100.0));
    }
}

#endif
