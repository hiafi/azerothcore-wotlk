"""
Classless enchants W8, Grove Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Grove Ranger (Hunter x
Restoration Druid)). The spells are `source/world/mystic_enchants_grove_ranger.py`, the server side
`src/server/game/Entities/Player/EnchantGroveRanger.h` and
`src/server/scripts/Custom/custom_enchant_grove_ranger.cpp`.

Spells 227840-227859 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_GROVE_RANGER = 82
SPELL_GROVE_RANGER_AURA = 227840
ITEM_SCROLL_GROVE_RANGER = 79295

# The player spells the enchant names (first ranks).
HEALING_TOUCH = 5185  # Healing Touch
REGROWTH = 8936  # Regrowth

ICON, TEXTURE = 2249, 'Interface\\Icons\\Ability_Druid_EmpoweredRejuvination'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_GROVE_RANGER, name='Grove Ranger', item=ITEM_SCROLL_GROVE_RANGER,
        aura=SPELL_GROVE_RANGER_AURA, icon=TEXTURE,
        clauses=(
            Clause('Grove Ranger placeholder.',
                   all_of(any_of(HEALING_TOUCH, REGROWTH))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
