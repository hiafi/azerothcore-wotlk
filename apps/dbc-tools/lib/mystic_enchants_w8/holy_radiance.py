"""
Classless enchants W8, Holy Radiance: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Holy Radiance (priest epic)).
The spells are `source/world/mystic_enchants_holy_radiance.py`, the server side
`src/server/game/Entities/Player/EnchantHolyRadiance.h` and
`src/server/scripts/Custom/custom_enchant_holy_radiance.cpp`.

Spells 227880-227899 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_HOLY_RADIANCE = 84
SPELL_HOLY_RADIANCE_AURA = 227880
ITEM_SCROLL_HOLY_RADIANCE = 79297

# The player spells the enchant names (first ranks).
RENEW = 139  # Renew
GREATER_HEAL = 2060  # Greater Heal
FLASH_HEAL = 2061  # Flash Heal

ICON, TEXTURE = 321, 'Interface\\Icons\\Spell_Holy_Renew'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOLY_RADIANCE, name='Holy Radiance', item=ITEM_SCROLL_HOLY_RADIANCE,
        aura=SPELL_HOLY_RADIANCE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Holy Radiance placeholder.',
                   all_of(RENEW, any_of(GREATER_HEAL, FLASH_HEAL))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
