"""
Classless enchants W9, Oracle of the Eclipse: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Oracle of the Eclipse (Holy
Paladin x Restoration Shaman)). The spells are `source/world/mystic_enchants_oracle_of_the_eclipse.py`, the server side
`src/server/game/Entities/Player/EnchantOracleOfTheEclipse.h` and
`src/server/scripts/Custom/custom_enchant_oracle_of_the_eclipse.cpp`.

Spells 227920-227939 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ORACLE_OF_THE_ECLIPSE = 86
SPELL_ORACLE_OF_THE_ECLIPSE_AURA = 227920
ITEM_SCROLL_ORACLE_OF_THE_ECLIPSE = 79299

# The player spells the enchant names (first ranks).
HOLY_LIGHT = 635  # Holy Light
HEALING_WAVE = 331  # Healing Wave

ICON, TEXTURE = 2856, 'Interface\\Icons\\Ability_Druid_Eclipse'

# Stub (W9 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ORACLE_OF_THE_ECLIPSE, name='Oracle of the Eclipse', item=ITEM_SCROLL_ORACLE_OF_THE_ECLIPSE,
        aura=SPELL_ORACLE_OF_THE_ECLIPSE_AURA, icon=TEXTURE,
        clauses=(
            Clause('Oracle of the Eclipse placeholder.',
                   all_of(HOLY_LIGHT, HEALING_WAVE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
