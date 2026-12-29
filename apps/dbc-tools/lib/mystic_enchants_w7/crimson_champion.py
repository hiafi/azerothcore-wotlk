"""
Classless enchants W7, Crimson Champion: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Crimson Champion (Protection
Warrior or Protection Paladin x Power Word: Shield)). The spells are
`source/world/mystic_enchants_crimson_champion.py`, the server side
`src/server/game/Entities/Player/EnchantCrimsonChampion.h` and
`src/server/scripts/Custom/custom_enchant_crimson_champion.cpp`.

Spells 227720-227739 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import SHIELD, AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CRIMSON_CHAMPION = 76
SPELL_CRIMSON_CHAMPION_AURA = 227720
ITEM_SCROLL_CRIMSON_CHAMPION = 79289

# The player spells the enchant names (first ranks).
SHIELD_SLAM = 23922  # Shield Slam
SHIELD_OF_RIGHTEOUSNESS = 53600  # Shield of Righteousness

ICON, TEXTURE = 3031, 'Interface\\Icons\\Ability_Paladin_ShieldofVengeance'

# Stub (W7 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CRIMSON_CHAMPION, name='Crimson Champion', item=ITEM_SCROLL_CRIMSON_CHAMPION,
        aura=SPELL_CRIMSON_CHAMPION_AURA, icon=TEXTURE,
        clauses=(
            Clause('Crimson Champion placeholder.',
                   all_of(SHIELD, any_of(SHIELD_SLAM, SHIELD_OF_RIGHTEOUSNESS))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
