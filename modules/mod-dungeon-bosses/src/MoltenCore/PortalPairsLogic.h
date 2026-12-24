/*
 * mod-dungeon-bosses, Molten Core: the pure half of the portal pairs (PortalPairs.h; HANDOFF 3.11, exported by D5).
 * No engine header: tests/mcore_shazzrah_test.cpp includes it as it is.
 *
 *   PortalLinks   which end leads to which. An end has one partner or none; linking an end again unlinks the old pair.
 *   ExitSpot      where the n-th traveler of a wave stands round the portal they come out of.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_PORTAL_PAIRS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_PORTAL_PAIRS_LOGIC_H

#include "MoltenCoreRework.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace MoltenCoreKit
{
    constexpr std::uint32_t kNoPortal = 0xFFFFFFFF;

    class PortalLinks
    {
    public:
        // A new end with no partner. Its number: 0, 1, 2 ... until Clear.
        std::uint32_t Add()
        {
            _partner.push_back(kNoPortal);
            return static_cast<std::uint32_t>(_partner.size() - 1);
        }

        bool Link(std::uint32_t a, std::uint32_t b)
        {
            if (a == b || a >= _partner.size() || b >= _partner.size())
                return false;

            Unlink(a);
            Unlink(b);
            _partner[a] = b;
            _partner[b] = a;
            return true;
        }

        void Unlink(std::uint32_t end)
        {
            std::uint32_t const other = Partner(end);
            if (other == kNoPortal)
                return;

            _partner[end] = kNoPortal;
            _partner[other] = kNoPortal;
        }

        std::uint32_t Partner(std::uint32_t end) const { return end < _partner.size() ? _partner[end] : kNoPortal; }
        std::size_t Count() const { return _partner.size(); }
        void Clear() { _partner.clear(); }

    private:
        std::vector<std::uint32_t> _partner;
    };

    // Eight to a ring, the next eight turned half a step, so no more than a few stand on one spot.
    inline MoltenCoreRework::Vec2 ExitSpot(MoltenCoreRework::Vec2 const& portal, std::uint32_t n, float ringYd)
    {
        float const step = 6.2831853f / 8.f;
        float const angle = step * static_cast<float>(n % 8) + ((n / 8) % 2 ? step / 2.f : 0.f);
        return { portal.x + std::cos(angle) * ringYd, portal.y + std::sin(angle) * ringYd };
    }
}

#endif
