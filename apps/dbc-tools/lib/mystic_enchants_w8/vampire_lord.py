"""
Classless enchants W8, Vampire Lord: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Vampire Lord (Shadow casters x
Holy Paladin)). The spells are `source/world/mystic_enchants_vampire_lord.py`, the server side
`src/server/game/Entities/Player/EnchantVampireLord.h` and
`src/server/scripts/Custom/custom_enchant_vampire_lord.cpp`.

Spells 227820-227839 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_VAMPIRE_LORD = 81
SPELL_VAMPIRE_LORD_AURA = 227820
ITEM_SCROLL_VAMPIRE_LORD = 79294

# The player spells the enchant names (first ranks).
SHADOW_BOLT = 686  # Shadow Bolt

ICON, TEXTURE = 147, 'Interface\\Icons\\Spell_Shadow_VampiricAura'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_VAMPIRE_LORD, name='Vampire Lord', item=ITEM_SCROLL_VAMPIRE_LORD,
        aura=SPELL_VAMPIRE_LORD_AURA, icon=TEXTURE,
        clauses=(
            Clause('Vampire Lord placeholder.',
                   all_of(SHADOW_BOLT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
