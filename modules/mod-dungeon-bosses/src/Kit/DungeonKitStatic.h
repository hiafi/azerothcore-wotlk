/*
 * mod-dungeon-bosses, the shared dungeon kit (Wailing Caverns WP-KT-WC, handoff section 3.11, F30): the Static meter, a
 * per-player charge that grows with every yard moved, drains while standing still and discharges at a line. Promoted
 * from Gnomeregan's Electrocutioner (src/Gnomeregan/ElectrocutionerLogic.h, EL6: GnomerElectro::StaticRules and
 * StaticCharge, this repository's own code) as a COPY: Gnomeregan is frozen and keeps its own, and
 * tests/kit_dream_test.cpp proves the two give the same numbers sample for sample. Pure; no engine headers.
 *
 * Wailing Caverns' Skum reuses it (S:1049-1201): +1 per yd, 2 per s drain standing still on normal, discharge at 20;
 * heroic: no drain while standing (NoDrainRules), only at a drain spot (a stalagmite, 5 per s: Drain), and Skum's own
 * meter when the tank drags him (Stampede excluded: the script skips those samples).
 *
 *   Rules            the meter's numbers (the Electrocutioner's defaults)
 *   NoDrainRules     the heroic variant: standing still sheds nothing
 *   Charge           one meter: Step (a 250 ms sample), Drain (a drain spot's share), Shown (the stack count)
 *   DrainSpotTake    a drain spot with a capacity (a stalagmite holds 60): what it takes from a meter this sample
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_STATIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_STATIC_H

#include "DungeonKitMath.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace DungeonKit::StaticMeter
{
    // The Electrocutioner's numbers (GnomerElectro::Tune kStatic*), the copy's defaults.
    namespace Tune
    {
        inline constexpr std::uint32_t kSampleMs = 250;
        inline constexpr float kPerYd = 1.f;
        inline constexpr float kDrainPerSec = 2.f;
        inline constexpr float kDischargeAt = 20.f;
        inline constexpr float kStillYd = 0.1f;          // less than this in a sample is standing still
        inline constexpr float kMaxStepYd = 8.f;         // 32 yd/s: a teleport or a snap-back, not a run
        inline constexpr std::uint32_t kBotStandAbove = 12;     // BM MoveCost threshold (Skum: 12, as Gnomeregan)
    }

    struct Rules
    {
        float perYd = Tune::kPerYd;
        float drainPerSec = Tune::kDrainPerSec;
        float dischargeAt = Tune::kDischargeAt;
        float stillYd = Tune::kStillYd;
        float maxStepYd = Tune::kMaxStepYd;
    };

    // Skum's heroic: Static no longer drains while standing still (only a drain spot takes it).
    constexpr Rules NoDrainRules()
    {
        Rules r;
        r.drainPerSec = 0.f;
        return r;
    }

    class Charge
    {
    public:
        // One sample `diffMs` after the last at `at` (the map position). True when it reaches the discharge: the
        // charge is then 0 again. The first sample only remembers the spot. (GnomerElectro::StaticCharge::Step.)
        bool Step(Vec2 at, std::uint32_t diffMs, Rules const& rules = {})
        {
            if (!_seen)
            {
                _seen = true;
                _last = at;
                return false;
            }
            float const moved = DungeonKit::Distance(_last, at);
            _last = at;
            if (moved > rules.maxStepYd)
                return false;                   // a teleport or a snap-back: adds nothing, drains nothing
            if (moved >= rules.stillYd)
                _value += moved * rules.perYd;
            else
                _value = std::max(0.f, _value - rules.drainPerSec * float(diffMs) / 1000.f);
            if (_value + 1e-4f >= rules.dischargeAt)
            {
                _value = 0.f;
                return true;
            }
            return false;
        }

        // A drain spot's share: takes up to `amount`, returns what it took (new for Skum's stalagmites).
        float Drain(float amount)
        {
            float const took = std::clamp(amount, 0.f, _value);
            _value -= took;
            return took;
        }

        // The stack count the aura shows.
        std::uint32_t Shown() const { return std::uint32_t(std::floor(_value + 1e-4f)); }
        float Value() const { return _value; }
        void Set(float value) { _value = std::max(0.f, value); }
        // A teleport or a death: the next sample starts again from where the player is.
        void Forget() { _seen = false; }

    private:
        Vec2 _last;
        float _value = 0.f;
        bool _seen = false;
    };

    // What a drain spot holding `left` takes this sample from a meter at `value`, at `perSec` over `diffMs`: the
    // least of the three. The caller lowers both (Charge::Drain, the spot's left) and crumbles the spot at 0.
    constexpr float DrainSpotTake(float left, float value, float perSec, std::uint32_t diffMs)
    {
        float const rate = perSec * float(diffMs) / 1000.f;
        float const want = value < rate ? value : rate;
        float const take = left < want ? left : want;
        return take > 0.f ? take : 0.f;
    }
}

#endif
