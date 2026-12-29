"""
Classless enchants W7, Stormhammer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Stormhammer (Protection Warrior
x shaman lightning)). The spells are `source/world/mystic_enchants_stormhammer.py`, the server side
`src/server/game/Entities/Player/EnchantStormhammer.h` and `src/server/scripts/Custom/custom_enchant_stormhammer.cpp`.

Spells 227700-227719 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_STORMHAMMER = 75
SPELL_STORMHAMMER_AURA = 227700
ITEM_SCROLL_STORMHAMMER = 79288

# The player spells the enchant names (first ranks).
THUNDER_CLAP = 6343  # Thunder Clap
CONCUSSION_BLOW = 12809  # Concussion Blow, a talent
LIGHTNING_BOLT = 403  # Lightning Bolt
CHAIN_LIGHTNING = 421  # Chain Lightning
STORMSTRIKE = 17364  # Stormstrike, a talent

ICON, TEXTURE = 25, 'Interface\\Icons\\Ability_ThunderBolt'

# Stub (W7 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STORMHAMMER, name='Stormhammer', item=ITEM_SCROLL_STORMHAMMER,
        aura=SPELL_STORMHAMMER_AURA, icon=TEXTURE,
        clauses=(
            Clause('Stormhammer placeholder.',
                   all_of(THUNDER_CLAP, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING, STORMSTRIKE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
