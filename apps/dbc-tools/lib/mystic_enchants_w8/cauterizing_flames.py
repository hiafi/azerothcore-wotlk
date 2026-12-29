"""
Classless enchants W8, Cauterizing Flames: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cauterizing Flames (Holy Priest
x Fire Mage)). The spells are `source/world/mystic_enchants_cauterizing_flames.py`, the server side
`src/server/game/Entities/Player/EnchantCauterizingFlames.h` and
`src/server/scripts/Custom/custom_enchant_cauterizing_flames.cpp`.

Spells 227780-227799 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_CAUTERIZING_FLAMES = 79
SPELL_CAUTERIZING_FLAMES_AURA = 227780
ITEM_SCROLL_CAUTERIZING_FLAMES = 79292

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914  # Holy Fire
FIREBALL = 133  # Fireball

ICON, TEXTURE = 937, 'Interface\\Icons\\Spell_Fire_Incinerate'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CAUTERIZING_FLAMES, name='Cauterizing Flames', item=ITEM_SCROLL_CAUTERIZING_FLAMES,
        aura=SPELL_CAUTERIZING_FLAMES_AURA, icon=TEXTURE,
        clauses=(
            Clause('Cauterizing Flames placeholder.',
                   all_of(HOLY_FIRE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
