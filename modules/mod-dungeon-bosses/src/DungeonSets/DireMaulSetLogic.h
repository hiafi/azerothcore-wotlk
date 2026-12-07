/*
 * mod-dungeon-bosses, dungeon sets: the Dire Maul jewelry sets (docs/dungeons/dire-maul-rework.md ## Loot, "Jewelry
 * sets", rulings 117 and 123). The ids mirror apps/dbc-tools/source/items/dire_maul_sets.py (the `dire_maul_items`
 * reservation's SETS slice 217070-217089). The engine glue is dire_maul_set_bonuses.cpp.
 *
 * Pure: no engine headers, so the host test (tests/dire_maul_set_bonuses_test.cpp) includes it.
 *
 * Every number a tooltip reads from the spell data stays there (durations, the mana percent, the haste, the proc
 * chances and cooldowns, the strike's potency). What lives here are the script numbers: the two health lines and the
 * shield's share of maximum health. Each one is also a constant in dire_maul_sets.py's "Set bonus numbers" block, and
 * lib/test_dire_maul_sets.py checks the two agree.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_SET_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_SET_LOGIC_H

#include <cstdint>

namespace DireMaulSet
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const
        {
            return id >= first && id <= last;
        }
    };

    // ids.yaml reservation `dire_maul_items`, the SETS slice: five per set, the 2 piece bonus at +0.
    IdSlice constexpr kSpellsDireMaulSet{ 217070, 217089 };

    enum DireMaulSetSpells : std::uint32_t
    {
        // Eye of the Demon (tank, ItemSet 1014)
        SPELL_EYE_OF_THE_DEMON              = 217070,   // 2 piece (spell_dmaul_set_eye_of_the_demon)
        SPELL_EYE_OF_THE_DEMON_SHIELD       = 217071,   // (spell_dmaul_set_eye_of_the_demon_shield)
        SPELL_CLOSED_EYE                    = 217072,   // the visible lockout
        // Emerald Tempest (healer, 1015)
        SPELL_EMERALD_TEMPEST               = 217075,   // 2 piece (spell_dmaul_set_emerald_tempest)
        SPELL_EMERALD_TEMPEST_MANA          = 217076,
        // Elder Magus's Guile (caster, 1016)
        SPELL_ELDER_MAGUS_GUILE             = 217080,   // 2 piece (spell_dmaul_set_elder_magus_guile)
        SPELL_ELDER_MAGUS_GUILE_HASTE       = 217081,
        // Vigor of the Ogre King (physical, 1017)
        SPELL_VIGOR_OF_THE_OGRE_KING        = 217085,   // 2 piece (spell_dmaul_set_vigor_of_the_ogre_king)
        SPELL_VIGOR_STRIKE                  = 217086,   // after a melee hit (attack power)
        SPELL_VIGOR_STRIKE_RANGED           = 217087,   // after a ranged hit (ranged attack power)
    };

    // Eye of the Demon: a hit that takes the wearer from 35% health or more to below 35%; the shield absorbs 10% of
    // maximum health.
    std::uint32_t constexpr kEyeHealthLinePct = 35;
    std::uint32_t constexpr kEyeShieldHealthPct = 10;
    // Emerald Tempest: the healed player was below 35% health before the heal landed.
    std::uint32_t constexpr kTempestHealthLinePct = 35;

    // `pct` percent of `amount`, rounded down, at most INT32_MAX (the shield's amount).
    constexpr std::uint32_t PctOf(std::uint32_t amount, std::uint32_t pct)
    {
        std::uint64_t const part = static_cast<std::uint64_t>(amount) * pct / 100;
        return part > 0x7FFFFFFF ? 0x7FFFFFFFu : static_cast<std::uint32_t>(part);
    }

    // The hit of `damage` that left the unit at `healthAfter` (alive) took it from `linePct` percent of `maxHealth`
    // or more to below it (the Haunted Deathless / Zealot's martyr shape).
    constexpr bool CrossedHealthLine(std::uint32_t healthAfter, std::uint32_t damage, std::uint32_t maxHealth,
        std::uint32_t linePct)
    {
        if (!maxHealth || !healthAfter || !damage)
            return false;
        std::uint64_t const line = static_cast<std::uint64_t>(maxHealth) * linePct;
        std::uint64_t const after = static_cast<std::uint64_t>(healthAfter) * 100;
        std::uint64_t const before = (static_cast<std::uint64_t>(healthAfter) + damage) * 100;
        return after < line && before >= line;
    }

    // Eye of the Demon's check: the crossing, and not while the lockout (Closed Eye) is on the wearer.
    constexpr bool EyeShieldPasses(std::uint32_t healthAfter, std::uint32_t damage, std::uint32_t maxHealth,
        bool lockedOut)
    {
        return !lockedOut && CrossedHealthLine(healthAfter, damage, maxHealth, kEyeHealthLinePct);
    }

    // The healed unit was below `linePct` percent of `maxHealth` the moment the heal landed: its health now minus the
    // effective heal (overhealing excluded). A dead unit (no health now) never counts.
    constexpr bool BelowLineBeforeHeal(std::uint32_t healthNow, std::uint32_t effectiveHeal, std::uint32_t maxHealth,
        std::uint32_t linePct)
    {
        if (!maxHealth || !healthNow)
            return false;
        std::uint64_t const before = healthNow > effectiveHeal ? healthNow - effectiveHeal : 0;
        if (!before)
            return false;
        return before * 100 < static_cast<std::uint64_t>(maxHealth) * linePct;
    }

    // Emerald Tempest's check: a heal by the wearer, on a player (the wearer included, no pets) below the line before
    // it landed, by a wearer who has mana.
    constexpr bool TempestPasses(bool byWearer, bool targetIsPlayer, bool wearerHasMana, std::uint32_t healthNow,
        std::uint32_t effectiveHeal, std::uint32_t maxHealth)
    {
        return byWearer && targetIsPlayer && wearerHasMana &&
            BelowLineBeforeHeal(healthNow, effectiveHeal, maxHealth, kTempestHealthLinePct);
    }

    // Vigor of the Ogre King: the strike a hit calls (ranged attack power after a ranged hit).
    constexpr std::uint32_t VigorStrikeFor(bool rangedHit)
    {
        return rangedHit ? SPELL_VIGOR_STRIKE_RANGED : SPELL_VIGOR_STRIKE;
    }

    // The chance the engine rolls for a set bonus proc (Aura::CalcProcChance, Systems.md section 5): the spell_proc
    // chance times (1 + Proc Chance / 100); a negative Proc Chance counts as none. Set bonuses carry no item, so
    // Proc Chance applies; the scripts here never roll themselves (the engine rolls after their CheckProc).
    constexpr float ProcChancePct(float basePct, float procChancePct)
    {
        return basePct * (1.0f + (procChancePct > 0.0f ? procChancePct : 0.0f) / 100.0f);
    }

    // One roll per cast (the Molten / Death Knight OncePerCastGuard shape, pure): an event with no spell (an auto
    // attack) or a periodic tick always counts; a cast with an explicit unit target counts only its hit on that unit;
    // a cast without one counts the first event of the same spell object in the same game-time millisecond. The
    // engine calls a script's CheckProc before it rolls, so the first event of a cast is the cast's one roll.
    struct CastEvent
    {
        std::uint64_t spellKey = 0;     // the Spell object's address (0: no spell, an auto attack)
        std::uint32_t spellId = 0;
        std::int64_t timeMs = 0;
        std::uint64_t castTarget = 0;   // raw guid of the cast's explicit unit target (0: none)
        std::uint64_t actionTarget = 0; // raw guid of the unit this event hit
        bool periodic = false;
    };

    class CastGuard
    {
    public:
        constexpr bool First(CastEvent const& event)
        {
            if (!event.spellKey || event.periodic)
                return true;
            if (event.castTarget)
                return event.castTarget == event.actionTarget;
            if (_spellKey == event.spellKey && _spellId == event.spellId && _timeMs == event.timeMs)
                return false;
            _spellKey = event.spellKey;
            _spellId = event.spellId;
            _timeMs = event.timeMs;
            return true;
        }

    private:
        std::uint64_t _spellKey = 0;
        std::uint32_t _spellId = 0;
        std::int64_t _timeMs = 0;
    };
}

#endif
