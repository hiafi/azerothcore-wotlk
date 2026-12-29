"""
Classless enchants W8, Dark Surgeon: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Dark Surgeon (Assassination x
Holy Priest)). The spells are `source/world/mystic_enchants_dark_surgeon.py`, the server side
`src/server/game/Entities/Player/EnchantDarkSurgeon.h` and
`src/server/scripts/Custom/custom_enchant_dark_surgeon.cpp`.

Spells 227860-227879 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_DARK_SURGEON = 83
SPELL_DARK_SURGEON_AURA = 227860
ITEM_SCROLL_DARK_SURGEON = 79296

# The player spells the enchant names (first ranks).
MUTILATE = 1329  # Mutilate, a talent
HOLY_NOVA = 15237  # Holy Nova

ICON, TEXTURE = 2118, 'Interface\\Icons\\Ability_Rogue_SinisterCalling'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DARK_SURGEON, name='Dark Surgeon', item=ITEM_SCROLL_DARK_SURGEON,
        aura=SPELL_DARK_SURGEON_AURA, icon=TEXTURE,
        clauses=(
            Clause('Dark Surgeon placeholder.',
                   all_of(MUTILATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
