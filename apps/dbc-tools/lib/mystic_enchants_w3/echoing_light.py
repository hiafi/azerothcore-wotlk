"""
Classless enchants W3, Echoing Light (Smite Priest x Elemental; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Smite Priest x Elemental). The spells
are `source/world/mystic_enchants_echoing_light.py`, the server side
`src/server/game/Entities/Player/EnchantEchoingLight.h` and
`src/server/scripts/Custom/custom_enchant_echoing_light.cpp`.

Spells 226840-226859 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ECHOING_LIGHT = 44
SPELL_ECHOING_LIGHT_AURA = 226840
ITEM_SCROLL_ECHOING_LIGHT = 79231

# The player spells the enchant names (first ranks).
LIGHTNING_OVERLOAD = 30675      # Lightning Overload (Elemental row 7), rank 1
SURGE_OF_LIGHT = 33150          # Surge of Light (Holy row 5), rank 1
BOOMING_ECHOES = 202535         # Booming Echoes rank 3 (Elemental row 7): the Echo half

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ECHOING_LIGHT, name='Echoing Light', item=ITEM_SCROLL_ECHOING_LIGHT,
        aura=SPELL_ECHOING_LIGHT_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Echoing Light placeholder.',
                   all_of(LIGHTNING_OVERLOAD, SURGE_OF_LIGHT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
