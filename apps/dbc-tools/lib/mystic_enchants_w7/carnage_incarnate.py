"""
Classless enchants W7, Carnage Incarnate: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Carnage Incarnate (Bear x
Arms)). The spells are `source/world/mystic_enchants_carnage_incarnate.py`, the server side
`src/server/game/Entities/Player/EnchantCarnageIncarnate.h` and
`src/server/scripts/Custom/custom_enchant_carnage_incarnate.cpp`.

Spells 227760-227779 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_CARNAGE_INCARNATE = 78
SPELL_CARNAGE_INCARNATE_AURA = 227760
ITEM_SCROLL_CARNAGE_INCARNATE = 79291

# The player spells the enchant names (first ranks).
TASTE_FOR_BLOOD = 56636  # Taste for Blood, the talent (rank 1)
SWIPE_BEAR = 779  # Swipe (Bear)

ICON, TEXTURE = 2005, 'Interface\\Icons\\Ability_Warrior_BloodFrenzy'

# Stub (W7 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CARNAGE_INCARNATE, name='Carnage Incarnate', item=ITEM_SCROLL_CARNAGE_INCARNATE,
        aura=SPELL_CARNAGE_INCARNATE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Carnage Incarnate placeholder.',
                   all_of(TASTE_FOR_BLOOD, SWIPE_BEAR)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
