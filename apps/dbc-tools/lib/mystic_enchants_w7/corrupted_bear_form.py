"""
Classless enchants W7, Corrupted Bear Form: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Corrupted Bear Form (Bear x
Affliction)). The spells are `source/world/mystic_enchants_corrupted_bear_form.py`, the server side
`src/server/game/Entities/Player/EnchantCorruptedBearForm.h` and
`src/server/scripts/Custom/custom_enchant_corrupted_bear_form.cpp`.

Spells 227740-227759 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CORRUPTED_BEAR_FORM = 77
SPELL_CORRUPTED_BEAR_FORM_AURA = 227740
ITEM_SCROLL_CORRUPTED_BEAR_FORM = 79290

# The player spells the enchant names (first ranks).
BEAR_FORM = 5487  # Bear Form
DIRE_BEAR_FORM = 9634  # Dire Bear Form (not a rank of Bear Form: spell_ranks has neither)
CORRUPTION = 172  # Corruption

ICON, TEXTURE = 107, 'Interface\\Icons\\Ability_Racial_BearForm'

# Stub (W7 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CORRUPTED_BEAR_FORM, name='Corrupted Bear Form', item=ITEM_SCROLL_CORRUPTED_BEAR_FORM,
        aura=SPELL_CORRUPTED_BEAR_FORM_AURA, icon=TEXTURE,
        clauses=(
            Clause('Corrupted Bear Form placeholder.',
                   all_of(any_of(BEAR_FORM, DIRE_BEAR_FORM))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
