/*
 * mod-dungeon-bosses: the tank trinket effects (tank trinket effects stage 1, 2026-12-10; user pick A for all three).
 * The ids mirror apps/dbc-tools/source/items/gnomeregan_effects.py (214248-214250, the `gnomeregan_items` reservation).
 * The engine glue is tank_trinkets.cpp; the script name keeps its dungeon's prefix (spell_gnomer_item_). The other two
 * tank trinkets, Heart of the Scale (blackrock_spire_effects.py, 206812-206813) and Deadman's Hand
 * (scarlet_monastery_effects.py, 212026-212027), are pure data: no script, so no ids here.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/tank_trinkets_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the health threshold (the Equip's effect 1 amount),
 * the shield's potency and duration, the lockout's duration. Only the decision to ring is a script rule.
 */

#ifndef MOD_DUNGEON_BOSSES_TANK_TRINKETS_LOGIC_H
#define MOD_DUNGEON_BOSSES_TANK_TRINKETS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstdint>

namespace TankTrinkets
{
    enum TankTrinketSpells : std::uint32_t
    {
        // Gnomeregan (`gnomeregan_items` 214240-214279)
        SPELL_RINGSIDE_BELL     = 214248,   // Equip: DUMMY, TAKEN_DAMAGE proc (spell_gnomer_item_ringside_bell)
        SPELL_SAVED_BY_THE_BELL = 214249,   // the shield (scaled per tier: cast the tier's copy)
        SPELL_RINGING_EARS      = 214250,   // the wearer's 60 sec lockout (one spell for every tier)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Ringside Bell

    // What the ring check reads, after the hit has landed (the engine runs TAKEN_DAMAGE procs after the damage).
    struct BellState
    {
        bool wearerAlive = false;
        bool belowThreshold = false;    // the wearer's health below the Equip's threshold percent after the hit
        bool ringingEars = false;       // the lockout is up
    };

    // The bell rings when a hit leaves the wearer alive below the threshold and the lockout is not up. A wearer who was
    // already below the threshold rings too (the lockout, not the crossing, limits it to once a minute); a killing
    // blow never rings it.
    constexpr bool BellRings(BellState const& state)
    {
        return state.wearerAlive && state.belowThreshold && !state.ringingEars;
    }
}

#endif
