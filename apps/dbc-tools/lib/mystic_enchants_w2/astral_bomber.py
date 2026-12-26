"""
Classless enchants W2, Astral Bomber: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Astral Bomber). The spells are
`source/world/mystic_enchants_astral_bomber.py`, the server side `src/server/game/Entities/Player/EnchantAstralBomber.h`
and `src/server/scripts/Custom/custom_enchant_astral_bomber.cpp`.

Spells 226600-226619 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ASTRAL_BOMBER = 29
SPELL_ASTRAL_BOMBER_AURA = 226600
ITEM_SCROLL_ASTRAL_BOMBER = 79219

# The player spells the enchant names (first ranks).
STARFIRE = 2912                 # Starfire
STARSURGE = 200333              # Starsurge
ECLIPSE = 48516                 # Eclipse, the talent (Balance row 8)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ASTRAL_BOMBER, name='Astral Bomber', item=ITEM_SCROLL_ASTRAL_BOMBER,
        aura=SPELL_ASTRAL_BOMBER_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Astral Bomber placeholder.',
                   all_of(any_of(STARFIRE, STARSURGE), ECLIPSE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
