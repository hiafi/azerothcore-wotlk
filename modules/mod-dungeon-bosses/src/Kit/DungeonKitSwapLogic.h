/*
 * mod-dungeon-bosses, the shared dungeon kit (Uldaman WP-KT-U, handoff section 3.11, FACTS-FRAMEWORK F9, F10): pure
 * rules for a swap rotation, several units taking turns at the front (the Lost Dwarves' Switch Viking, LD1; the
 * Seven's rise and fade generalized). No engine headers; host-tested by tests/kit_swap_test.cpp. The engine half is
 * DungeonKitSwap.h (SwapRotation, HandOverThreat).
 *
 *   SwapClock      `count` members in a fixed rotation order: one active, the others out back, each out-back member
 *                  on a spot of its own. Every period the active one calls (callAheadMs before) and swaps with the
 *                  next in the order: the newcomer leaves its spot and the outgoing one takes that spot (the member
 *                  that stays out back never walks). A due swap waits for Commit (the engine holds it while the
 *                  outgoing one finishes a cast); OverdueMs says for how long. SetPeriod applies from the next wait.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SWAP_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_SWAP_LOGIC_H

#include <algorithm>
#include <cstdint>
#include <vector>

namespace DungeonKit
{
    class SwapClock
    {
    public:
        static std::uint8_t constexpr kNoSpot = 0xFF;

        // Advance's events, a bit mask.
        static std::uint8_t constexpr kCall = 1;    // the call (the yell) before a swap: once per swap
        static std::uint8_t constexpr kSwap = 2;    // a swap became due this advance (it stays due until Commit)

        SwapClock() = default;
        // `count` members (member 0 active first), a swap every `periodMs`, the first after `firstMs` (0: one
        // period), the call `callAheadMs` before each swap (0: at the swap itself).
        SwapClock(std::uint8_t count, std::uint32_t periodMs, std::uint32_t firstMs = 0, std::uint32_t callAheadMs = 0)
            : _count(std::max<std::uint8_t>(1, count)), _periodMs(std::max<std::uint32_t>(1, periodMs)),
              _callAheadMs(callAheadMs)
        {
            _leftMs = firstMs ? firstMs : _periodMs;
            _spots.assign(_count, kNoSpot);
            for (std::uint8_t k = 1; k < _count; ++k)
                _spots[k] = static_cast<std::uint8_t>(k - 1);     // out back in rotation order after member 0
        }

        std::uint8_t Count() const { return _count; }
        std::uint8_t Active() const { return _active; }
        // The next member in the rotation order.
        std::uint8_t Next() const { return static_cast<std::uint8_t>((_active + 1) % _count); }
        std::uint32_t PeriodMs() const { return _periodMs; }
        std::uint32_t LeftMs() const { return _leftMs; }
        std::uint32_t Swaps() const { return _swaps; }
        bool SwapDue() const { return _due; }
        bool Called() const { return _called; }
        std::uint32_t OverdueMs() const { return _overdueMs; }

        // Member `m`'s out-back spot (kNoSpot: the active member, or out of range). Spots run 0 .. count - 2.
        std::uint8_t SpotOf(std::uint8_t m) const { return m < _count ? _spots[m] : kNoSpot; }
        // The member on spot `s` (kNoSpot: none).
        std::uint8_t OnSpot(std::uint8_t s) const
        {
            for (std::uint8_t m = 0; m < _count; ++m)
                if (_spots[m] == s)
                    return m;
            return kNoSpot;
        }
        // The out-back members in rotation order from the next one.
        std::vector<std::uint8_t> OutBack() const
        {
            std::vector<std::uint8_t> out;
            for (std::uint8_t k = 1; k < _count; ++k)
                out.push_back(static_cast<std::uint8_t>((_active + k) % _count));
            return out;
        }

        // `diffMs` passes. Returns the events (kCall, kSwap) that happened in it. A single member never swaps.
        std::uint8_t Advance(std::uint32_t diffMs)
        {
            if (_count < 2)
                return 0;
            std::uint8_t events = 0;
            if (_due)
            {
                _overdueMs += diffMs;
                return 0;
            }
            if (diffMs >= _leftMs)
            {
                _overdueMs = diffMs - _leftMs;
                _leftMs = 0;
                _due = true;
                events |= kSwap;
            }
            else
                _leftMs -= diffMs;
            if (!_called && _leftMs <= _callAheadMs)
            {
                _called = true;
                events |= kCall;
            }
            return events;
        }

        // The swap: `incoming` (default the next in the order) becomes active and the outgoing member takes its
        // spot. The wait restarts at the period. Works whether or not the swap was due (a forced swap). Returns the
        // outgoing member.
        std::uint8_t Commit(std::uint8_t incoming = kNoSpot)
        {
            if (incoming == kNoSpot)
                incoming = Next();
            std::uint8_t const outgoing = _active;
            if (_count < 2 || incoming >= _count || incoming == outgoing)
                return outgoing;
            _spots[outgoing] = _spots[incoming];
            _spots[incoming] = kNoSpot;
            _active = incoming;
            ++_swaps;
            _leftMs = _periodMs;
            _due = false;
            _called = false;
            _overdueMs = 0;
            return outgoing;
        }

        // A new period from the next wait on (the running wait is kept).
        void SetPeriod(std::uint32_t periodMs) { _periodMs = std::max<std::uint32_t>(1, periodMs); }

        // The running wait set to `ms` from now (a held swap: not due again until then; the call fires anew).
        void Delay(std::uint32_t ms)
        {
            _leftMs = std::max<std::uint32_t>(1, ms);
            _due = false;
            _called = false;
            _overdueMs = 0;
        }

    private:
        std::uint8_t _count = 1;
        std::uint8_t _active = 0;
        std::uint32_t _periodMs = 1;
        std::uint32_t _callAheadMs = 0;
        std::uint32_t _leftMs = 1;
        std::uint32_t _swaps = 0;
        std::uint32_t _overdueMs = 0;
        bool _due = false;
        bool _called = false;
        std::vector<std::uint8_t> _spots;
    };
}

#endif
