"""
Classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Holy Fire)). The spells are
`source/world/mystic_enchants_amp_holy_fire.py`, the server side `src/server/game/Entities/Player/EnchantAmpHolyFire.h`
and `src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp`.

Spells 227000-227009 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_HOLY_FIRE = 38
SPELL_AMP_HOLY_FIRE_AURA = 227000
ITEM_SCROLL_AMP_HOLY_FIRE = 79244

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_HOLY_FIRE, name='Sacred Embers', item=ITEM_SCROLL_AMP_HOLY_FIRE,
        aura=SPELL_AMP_HOLY_FIRE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Sacred Embers placeholder.',
                   all_of(HOLY_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
