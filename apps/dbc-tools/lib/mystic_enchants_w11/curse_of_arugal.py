"""
Classless enchants W11, Curse of Arugal: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Curse of Arugal (Cat x Shadow
priest)). The spells are `source/world/mystic_enchants_curse_of_arugal.py`, the server side
`src/server/game/Entities/Player/EnchantCurseOfArugal.h` and
`src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp`.

Spells 228280-228299 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import DRUID
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_CURSE_OF_ARUGAL = 98
SPELL_CURSE_OF_ARUGAL_AURA = 228280
SPELL_WORGEN_FORM = 228281  # the form: Cat Form with another look
ITEM_SCROLL_CURSE_OF_ARUGAL = 79311

# The player spells the enchant names (first ranks).
CAT_FORM = 768  # Cat Form
MIND_BLAST = 8092  # Mind Blast
VAMPIRIC_TOUCH = 34914  # Vampiric Touch

ICON, TEXTURE = 1178, 'Interface\\Icons\\Ability_Mount_BlackDireWolf'

# 1-based, the order of the clauses (EnchantCurseOfArugal.h Clauses).
CLAUSE_FORM = 1

# Stub (W11 WP1): the texts are placeholders. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CURSE_OF_ARUGAL, name='Curse of Arugal', item=ITEM_SCROLL_CURSE_OF_ARUGAL,
        aura=SPELL_CURSE_OF_ARUGAL_AURA, icon=TEXTURE,
        clauses=(
            Clause('Curse of Arugal placeholder.', all_of(CAT_FORM, any_of(MIND_BLAST, VAMPIRIC_TOUCH))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CURSE_OF_ARUGAL, SPELL_WORGEN_FORM, DRUID, original=CAT_FORM),
)
