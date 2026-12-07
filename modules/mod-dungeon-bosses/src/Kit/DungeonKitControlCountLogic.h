/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F62): pure rules of a boss
 * that counts the controls landed on it by kind (Guard Fengus's Shrug It Off, N GF3; King Gordok's Da Court reuses
 * Fengus's chase, HM6/HM7). No engine headers; host-tested by tests/dire_maul_kit_test.cpp. The engine half is
 * DungeonKitControlCount.h (ControlCounter, from the boss's SpellHit).
 *
 * The kinds and their bits are mod-boss-mechanics' (MechanicDescriptor.h ControlKind, ControlBit; Dire Maul BM-D2,
 * F61): the same order, so a spell's kinds as the bots classify them (BossMechanics::ControlKindsOf) are the kinds the
 * boss counts (BM-D2 report, risk 4). DungeonKitControlCount.cpp checks the parity at compile time.
 *
 *   ControlKindId     Slow, Root, Stun, Knockback, Taunt (BM's ControlKind order)
 *   ControlCountRule  per kind, the percent a use works at by its place in the count (Fengus: 100, 50, 0) and the
 *                     longest it may last (Fengus: 4 s for slows, roots and stuns); the taunt's own times (3 s, 1.5 s,
 *                     none)
 *   ControlCount      the counter: Use(kinds) judges one landed spell (every kind it carries counts), Reset for a new
 *                     chase; WorthOf / WorthBits answer what the next of a kind would do, in BM's worth values
 *   ControlVerdict    what one landed spell does: the aura's new duration (0: shrugged off), the knockback's percent,
 *                     the taunt's time, and which kinds were shrugged
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CONTROL_COUNT_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_CONTROL_COUNT_LOGIC_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace DungeonKit
{
    // mod-boss-mechanics' ControlKind order (MechanicDescriptor.h), bit k = 1 << k.
    enum class ControlKindId : std::uint8_t
    {
        Slow,
        Root,
        Stun,
        Knockback,
        Taunt
    };

    std::size_t constexpr kControlKindCount = 5;
    std::uint8_t constexpr kControlKindAll = 0x1F;
    // The kinds that live on an aura on the boss (their duration is cut); a knockback is a push, not an aura.
    std::uint8_t constexpr kControlAuraKinds = 0x17;   // Slow, Root, Stun, Taunt

    constexpr std::uint8_t ControlKindBit(ControlKindId k)
    {
        return static_cast<std::uint8_t>(1u << static_cast<std::uint8_t>(k));
    }

    inline std::array<char const*, kControlKindCount> constexpr kControlKindNames{ { "slow", "root", "stun",
        "knockback", "taunt" } };

    inline char const* ControlKindIdName(ControlKindId k)
    {
        return kControlKindNames[static_cast<std::uint8_t>(k)];
    }

    // mod-boss-mechanics' worth values (kControlSpent 0, kControlHalf 1, kControlFull 2).
    std::uint8_t constexpr kWorthSpent = 0;
    std::uint8_t constexpr kWorthHalf = 1;
    std::uint8_t constexpr kWorthFull = 2;

    // Steps per kind: the use's place in the count (0 = the first of the kind) to its percent; past the last step the
    // last one holds (Fengus: 100, 50, 0, then 0 for ever).
    std::size_t constexpr kControlSteps = 4;

    struct ControlCountRule
    {
        // Percent a use works at, by its place in the count, per kind. Shown as { first, second, third, ... }.
        std::array<std::array<std::uint8_t, kControlSteps>, kControlKindCount> pct{ {
            { { 100, 50, 0, 0 } }, { { 100, 50, 0, 0 } }, { { 100, 50, 0, 0 } }, { { 100, 50, 0, 0 } },
            { { 100, 50, 0, 0 } } } };
        std::uint8_t steps = 3;                 // places that differ (1 to kControlSteps); the rest repeat the last
        // The longest an aura kind may last at full (ms; 0: as the spell says), before the percent.
        std::array<std::uint32_t, kControlKindCount> capMs{ { 4000, 4000, 4000, 0, 0 } };
        // The taunt's time by place (ms), in place of its aura's duration: he turns on the taunter this long.
        std::array<std::uint32_t, kControlSteps> tauntMs{ { 3000, 1500, 0, 0 } };
    };

    // One landed spell, judged.
    struct ControlVerdict
    {
        std::uint8_t kinds = 0;                 // the kinds it carried (and counted)
        std::uint8_t shrugged = 0;              // kinds that did nothing (their percent 0)
        std::uint8_t firstUse = 0;              // kinds counted for the first time this chase
        // The aura's new duration on the boss (ms) for the aura kinds it carried: the shortest of theirs, from
        // `auraMs` (the duration it landed with), each capped by its kind and cut by its percent. 0: remove it (or
        // no aura kind). Taunt alone: its taunt time.
        std::uint32_t auraMs = 0;
        bool hasAuraKind = false;
        std::uint8_t knockbackPct = 0;          // the push's percent (0: none, or no knockback carried)
        std::uint32_t tauntMs = 0;              // he turns on the caster this long (0: no taunt, or shrugged)
        std::array<std::uint8_t, kControlKindCount> place{};   // per kind carried: its place in the count (0 first)

        bool AnyShrugged() const { return shrugged != 0; }
        bool AllShrugged() const { return kinds && shrugged == kinds; }
    };

    class ControlCount
    {
    public:
        ControlCount() = default;
        explicit ControlCount(ControlCountRule const& rule) : _rule(rule) { }

        void SetRule(ControlCountRule const& rule) { _rule = rule; }
        ControlCountRule const& Rule() const { return _rule; }

        // A new chase: every kind fresh.
        void Reset() { _uses.fill(0); }

        std::uint8_t Uses(ControlKindId k) const { return _uses[static_cast<std::size_t>(k)]; }

        // The percent the next use of `k` would work at.
        std::uint8_t NextPct(ControlKindId k) const { return PctAt(k, Uses(k)); }

        // The next use of `k` in mod-boss-mechanics' worth values: 100% or more full, 1-99% half, 0 spent.
        std::uint8_t WorthOf(ControlKindId k) const
        {
            std::uint8_t const p = NextPct(k);
            return p >= 100 ? kWorthFull : (p ? kWorthHalf : kWorthSpent);
        }

        // The kinds whose next use still does something (ControlKindBit bits).
        std::uint8_t FreshBits() const
        {
            std::uint8_t bits = 0;
            for (std::size_t k = 0; k < kControlKindCount; ++k)
                if (NextPct(static_cast<ControlKindId>(k)))
                    bits |= static_cast<std::uint8_t>(1u << k);
            return bits;
        }

        // One landed spell carrying `kinds` (ControlKindBit bits), whose aura on the boss landed with `auraMs` (0: no
        // aura found, e.g. a knockback). Every kind it carries counts once.
        ControlVerdict Use(std::uint8_t kinds, std::uint32_t auraMs)
        {
            ControlVerdict v;
            v.kinds = static_cast<std::uint8_t>(kinds & kControlKindAll);
            std::uint32_t shortest = 0;
            bool anyAura = false;
            for (std::size_t k = 0; k < kControlKindCount; ++k)
            {
                std::uint8_t const bit = static_cast<std::uint8_t>(1u << k);
                if (!(v.kinds & bit))
                    continue;
                ControlKindId const kind = static_cast<ControlKindId>(k);
                std::uint8_t const place = _uses[k];
                std::uint8_t const pct = PctAt(kind, place);
                v.place[k] = place;
                if (place == 0)
                    v.firstUse |= bit;
                if (_uses[k] < 255)
                    ++_uses[k];
                if (!pct)
                    v.shrugged |= bit;
                if (kind == ControlKindId::Knockback)
                {
                    v.knockbackPct = pct;
                    continue;
                }
                std::uint32_t ms = 0;
                if (kind == ControlKindId::Taunt)
                {
                    ms = pct ? _rule.tauntMs[StepOf(place)] : 0;
                    v.tauntMs = ms;
                }
                else
                    ms = Cut(auraMs, _rule.capMs[k], pct);
                shortest = anyAura ? (ms < shortest ? ms : shortest) : ms;
                anyAura = true;
            }
            v.hasAuraKind = anyAura;
            v.auraMs = anyAura ? shortest : 0;
            return v;
        }

    private:
        std::size_t StepOf(std::uint8_t place) const
        {
            std::size_t const steps = _rule.steps < 1 ? 1 : (_rule.steps > kControlSteps ? kControlSteps : _rule.steps);
            return place < steps ? place : steps - 1;
        }

        std::uint8_t PctAt(ControlKindId k, std::uint8_t place) const
        {
            return _rule.pct[static_cast<std::size_t>(k)][StepOf(place)];
        }

        // `auraMs` capped by `capMs` (0: no cap), then cut to `pct` percent.
        static std::uint32_t Cut(std::uint32_t auraMs, std::uint32_t capMs, std::uint8_t pct)
        {
            std::uint32_t const base = capMs && auraMs > capMs ? capMs : auraMs;
            return static_cast<std::uint32_t>(std::uint64_t(base) * pct / 100u);
        }

        ControlCountRule _rule;
        std::array<std::uint8_t, kControlKindCount> _uses{};
    };
}

#endif
