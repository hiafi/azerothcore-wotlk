"""
Classless enchants W11, Serpent Form: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Serpent Form (Cat x
Assassination)). The spells are `source/world/mystic_enchants_serpent_form.py`, the server side
`src/server/game/Entities/Player/EnchantSerpentForm.h` and `src/server/scripts/Custom/custom_enchant_serpent_form.cpp`.

Spells 228260-228279 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import DRUID
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_SERPENT_FORM = 97
SPELL_SERPENT_FORM_AURA = 228260
SPELL_SERPENT_FORM = 228261  # the form: Cat Form with another look
ITEM_SCROLL_SERPENT_FORM = 79310

# The player spells the enchant names (first ranks).
CAT_FORM = 768  # Cat Form

ICON, TEXTURE = 2225, 'Interface\\Icons\\Ability_Hunter_SerpentSwiftness'

# 1-based, the order of the clauses (EnchantSerpentForm.h Clauses).
CLAUSE_FORM = 1

# Stub (W11 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SERPENT_FORM, name='Serpent Form', item=ITEM_SCROLL_SERPENT_FORM,
        aura=SPELL_SERPENT_FORM_AURA, icon=TEXTURE,
        clauses=(
            Clause('Serpent Form placeholder.', all_of(CAT_FORM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_SERPENT_FORM, SPELL_SERPENT_FORM, DRUID, original=CAT_FORM),
)
