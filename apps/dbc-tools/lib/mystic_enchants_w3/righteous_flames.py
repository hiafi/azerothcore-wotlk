"""
Classless enchants W3, Righteous Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Righteous Flames). The spells are
`source/world/mystic_enchants_righteous_flames.py`, the server side
`src/server/game/Entities/Player/EnchantRighteousFlames.h` and
`src/server/scripts/Custom/custom_enchant_righteous_flames.cpp`.

Spells 226800-226819 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_RIGHTEOUS_FLAMES = 42
SPELL_RIGHTEOUS_FLAMES_AURA = 226800
ITEM_SCROLL_RIGHTEOUS_FLAMES = 79229

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire
FIREBALL = 133                  # Fireball (Mage)
PYROBLAST = 11366               # Pyroblast (Mage)
FLAMESTRIKE = 2120              # Flamestrike (Mage)
SCORCH = 2948                   # Scorch (Mage)
IMMOLATE = 348                  # Immolate (Warlock)
INCINERATE = 29722              # Incinerate (Warlock)
SOUL_FIRE = 6353                # Soul Fire (Warlock)
SEARING_PAIN = 5676             # Searing Pain (Warlock)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_RIGHTEOUS_FLAMES, name='Righteous Flames', item=ITEM_SCROLL_RIGHTEOUS_FLAMES,
        aura=SPELL_RIGHTEOUS_FLAMES_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Righteous Flames placeholder.',
                   all_of(HOLY_FIRE, any_of(FIREBALL, PYROBLAST, FLAMESTRIKE, SCORCH, IMMOLATE, INCINERATE, SOUL_FIRE,
                                            SEARING_PAIN))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
