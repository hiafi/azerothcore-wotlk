"""
Classless enchants W11, Thermal Void: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Thermal Void (Frost mage tank)).
The spells are `source/world/mystic_enchants_thermal_void.py`, the server side
`src/server/game/Entities/Player/EnchantThermalVoid.h` and `src/server/scripts/Custom/custom_enchant_thermal_void.cpp`.

Spells 228320-228339 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import CLOTH_CHEST, AddedSpell, Clause, Enchant, all_of

ENCHANT_THERMAL_VOID = 100
SPELL_THERMAL_VOID_AURA = 228320
ITEM_SCROLL_THERMAL_VOID = 79313

# The player spells the enchant names (first ranks).
ICE_ARMOR = 7302  # Ice Armor
ICE_BARRIER = 11426  # Ice Barrier
ROCKBITER_WEAPON = 8017  # Rockbiter Weapon

ICON, TEXTURE = 3260, 'Interface\\Icons\\Ability_Mage_ColdAsIce'

# 1-based, the order of the clauses (EnchantThermalVoid.h Clauses).
CLAUSE_CLOTH, CLAUSE_STORM, CLAUSE_FROST_BLAST = 1, 2, 3

# Stub (W11 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_THERMAL_VOID, name='Thermal Void', item=ITEM_SCROLL_THERMAL_VOID,
        aura=SPELL_THERMAL_VOID_AURA, icon=TEXTURE,
        clauses=(
            Clause('Thermal Void placeholder.', all_of(ICE_ARMOR, ROCKBITER_WEAPON, CLOTH_CHEST)),
            Clause('Thermal Void placeholder.', all_of(ICE_BARRIER, ROCKBITER_WEAPON, CLOTH_CHEST)),
            Clause('Thermal Void placeholder.', all_of(ROCKBITER_WEAPON, CLOTH_CHEST)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
