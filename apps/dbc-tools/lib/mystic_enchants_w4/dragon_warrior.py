"""
Classless enchants W4, Dragon Warrior: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Dragon Warrior). The spells are
`source/world/mystic_enchants_dragon_warrior.py`, the server side
`src/server/game/Entities/Player/EnchantDragonWarrior.h` and
`src/server/scripts/Custom/custom_enchant_dragon_warrior.cpp`.

Spells 227110-227129 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_DRAGON_WARRIOR = 53
SPELL_DRAGON_WARRIOR_AURA = 227110
ITEM_SCROLL_DRAGON_WARRIOR = 79251

# The player spells the enchant names (first ranks).
SLAM = 1464           # Slam
BLOODTHIRST = 23881   # Bloodthirst
EXECUTE = 5308        # Execute

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DRAGON_WARRIOR, name='Dragon Warrior', item=ITEM_SCROLL_DRAGON_WARRIOR,
        aura=SPELL_DRAGON_WARRIOR_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Dragon Warrior placeholder.',
                   all_of(SLAM, any_of(BLOODTHIRST, EXECUTE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
