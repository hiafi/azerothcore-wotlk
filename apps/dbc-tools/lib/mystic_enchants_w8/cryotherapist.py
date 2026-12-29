"""
Classless enchants W8, Cryotherapist: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cryotherapist (Frost Mage x
Holy Priest)). The spells are `source/world/mystic_enchants_cryotherapist.py`, the server side
`src/server/game/Entities/Player/EnchantCryotherapist.h` and
`src/server/scripts/Custom/custom_enchant_cryotherapist.cpp`.

Spells 227800-227819 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CRYOTHERAPIST = 80
SPELL_CRYOTHERAPIST_AURA = 227800
ITEM_SCROLL_CRYOTHERAPIST = 79293

# The player spells the enchant names (first ranks).
FROSTBOLT = 116  # Frostbolt
ICE_LANCE = 30455  # Ice Lance
FLASH_HEAL = 2061  # Flash Heal
GREATER_HEAL = 2060  # Greater Heal

ICON, TEXTURE = 2133, 'Interface\\Icons\\Spell_Frost_IceFloes'

# Stub (W8 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CRYOTHERAPIST, name='Cryotherapist', item=ITEM_SCROLL_CRYOTHERAPIST,
        aura=SPELL_CRYOTHERAPIST_AURA, icon=TEXTURE,
        clauses=(
            Clause('Cryotherapist placeholder.',
                   all_of(any_of(FROSTBOLT, ICE_LANCE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
