"""
Classless enchants W5, Marked for Judgement (working name) (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Marksmanship x Retribution (epic)). The
spells are `source/world/mystic_enchants_mm_ret.py`, the server side `src/server/game/Entities/Player/EnchantMmRet.h`
and `src/server/scripts/Custom/custom_enchant_mm_ret.cpp`.

Spells 227330-227349 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_MM_RET = 64
SPELL_MM_RET_AURA = 227330
ITEM_SCROLL_MM_RET = 79262

# The player spells the enchant names (first ranks).
AIMED_SHOT = 19434    # Aimed Shot
JUDGEMENT = 201060    # Judgement

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W5 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MM_RET, name='Marked for Judgement', item=ITEM_SCROLL_MM_RET,
        aura=SPELL_MM_RET_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Marked for Judgement placeholder.',
                   all_of(AIMED_SHOT)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
