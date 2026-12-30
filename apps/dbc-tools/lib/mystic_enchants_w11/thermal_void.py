"""
Classless enchants W11, Thermal Void: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Thermal Void (Frost mage tank)).
The spells are `source/world/mystic_enchants_thermal_void.py`, the server side
`src/server/game/Entities/Player/EnchantThermalVoid.h` and `src/server/scripts/Custom/custom_enchant_thermal_void.cpp`.

Spells 228320-228339 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import CLOTH_CHEST, AddedSpell, Clause, Enchant, all_of, taught_spell

SHAMAN = 7

ENCHANT_THERMAL_VOID = 100
SPELL_THERMAL_VOID_AURA = 228320    # the slotted enchant
SPELL_CLOTH_ARMOR = 228321          # hidden: the armor the worn cloth adds under Ice Armor
SPELL_SNOWSTORM = 228322            # the storm around the player
SPELL_SNOWSTORM_HIT = 228323        # its damage each second
SPELL_CLAD_IN_FROST = 228324        # less damage taken, more Frost threat; Frost casts cut Ice Barrier's cooldown
SPELL_FROST_BLAST = 228325          # taught: counts as Frost Shock
ITEM_SCROLL_THERMAL_VOID = 79313

# The player spells the enchant names (first ranks).
ICE_ARMOR = 7302  # Ice Armor
ICE_BARRIER = 11426  # Ice Barrier
ROCKBITER_WEAPON = 8017  # Rockbiter Weapon
FROST_SHOCK = 8056  # Frost Shock

# The numbers (mapping section 4; [start] where marked). Hybrid: the potency on spell power, a quarter on attack power.
CLOTH_ARMOR_PCT = 300               # ruled: 300% more, four times the cloth's armor
STORM_DURATION_S = 12
STORM_RADIUS_YARDS = 8.0
STORM_SP_POTENCY = 10.0             # [start] each second
STORM_AP_POTENCY = 2.5
STORM_THREAT = 1.5                  # its spell_threat multiplier (Carnage Incarnate's)
CLAD_DAMAGE_TAKEN_PCT = 20          # [start]
CLAD_FROST_THREAT_PCT = 50          # [start]
CLAD_CUT_S = 1                      # off Ice Barrier per Frost spell cast
BLAST_SP_POTENCY = 60.0             # [start]
BLAST_AP_POTENCY = 15.0
BLAST_COOLDOWN_S = 6
BLAST_MANA_PCT = 4
BLAST_THREAT = 2.0                  # its spell_threat multiplier (Stormhammer's)
BLAST_CUT_S = 5                     # off Ice Barrier per landed Frost Blast
BLAST_STONESKIN = 10                # [start]

ICON, TEXTURE = 3260, 'Interface\\Icons\\Ability_Mage_ColdAsIce'
ICON_SNOWSTORM = 285                # Blizzard's
ICON_CLAD_IN_FROST = 119            # Spell_Frost_FrostArmor
ICON_FROST_BLAST = 56               # Spell_Frost_FreezingBreath

# Each of these forms multiplies item armor itself (the review's L1).
FORMS_TEXT = 'Does not work in Bear, Moonkin or Tree of Life Form, Metamorphosis or Dark Apotheosis.'

CLOTH_TEXT = (
    f'While Ice Armor is on you and Rockbiter Weapon is on your weapon, the armor of your cloth items is increased by '
    f'{CLOTH_ARMOR_PCT}%. Needs a cloth chest piece. Cloaks are cloth. Frost Armor does not count. '
    f'{FORMS_TEXT}'
)
STORM_TEXT = (
    f'With Rockbiter Weapon and a cloth chest piece, casting Ice Barrier surrounds you with a Snowstorm for '
    f'{STORM_DURATION_S} sec, which damages enemies in combat within {STORM_RADIUS_YARDS:g} yards every second and '
    f'causes high threat. You are also Clad in Frost for {STORM_DURATION_S} sec: you take {CLAD_DAMAGE_TAKEN_PCT}% '
    f'less damage, your Frost spells cause {CLAD_FROST_THREAT_PCT}% more threat, and each other Frost spell you cast '
    f'takes {CLAD_CUT_S} sec off the cooldown of Ice Barrier. You can recast Ice Barrier over your own; the larger '
    'shield stays.'
)
BLAST_TEXT = (
    f'Teaches you Frost Blast, an instant Frost attack that causes high threat, takes {BLAST_CUT_S} sec off the '
    f'cooldown of Ice Barrier and grants {BLAST_STONESKIN} Stoneskin. Needs Rockbiter Weapon and a cloth chest piece. '
    'Counts as Frost Shock but has its own cooldown.'
)

# 1-based, the order of the clauses (EnchantThermalVoid.h Clauses).
CLAUSE_CLOTH, CLAUSE_STORM, CLAUSE_FROST_BLAST = 1, 2, 3

# The key ability goes first in `all_of`. A spell requirement asks that the player knows it; the scripts ask that
# Rockbiter Weapon and Ice Armor are up. Each clause works alone.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_THERMAL_VOID, name='Thermal Void', item=ITEM_SCROLL_THERMAL_VOID,
        aura=SPELL_THERMAL_VOID_AURA, icon=TEXTURE,
        clauses=(
            Clause(CLOTH_TEXT, all_of(ICE_ARMOR, ROCKBITER_WEAPON, CLOTH_CHEST)),
            Clause(STORM_TEXT, all_of(ICE_BARRIER, ROCKBITER_WEAPON, CLOTH_CHEST)),
            Clause(BLAST_TEXT, all_of(ROCKBITER_WEAPON, CLOTH_CHEST)),
        ),
    ),
)

# The spells the enchant adds (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_THERMAL_VOID, SPELL_FROST_BLAST, SHAMAN, original=FROST_SHOCK),
)
