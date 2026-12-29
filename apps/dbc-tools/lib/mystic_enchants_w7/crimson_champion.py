"""
Classless enchants W7, Crimson Champion: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Crimson Champion (Protection
Warrior or Protection Paladin x Power Word: Shield)). The spells are
`source/world/mystic_enchants_crimson_champion.py`, the server side
`src/server/game/Entities/Player/EnchantCrimsonChampion.h` and
`src/server/scripts/Custom/custom_enchant_crimson_champion.cpp`.

Spells 227720-227739 (`reservations.mystic_enchants_3`).

A block with a shield deals 20% spell power plus 20% attack power Holy damage to the attacker (Holy Shield's shape: one
number per half) and gives a charge of Crimson Champion, at most once per second (`mystic_enchants_kit.block_hook`).
Shield Slam or Shield of Righteousness cast with 3 charges spends them for Crimson Burst: 60% plus 60% Holy damage
around the player, twice its damage as threat. The later amplifiers spend the same charges
(`MysticEnchants::CrimsonChampion::TrySpendCharges`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import SHIELD, AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_CRIMSON_CHAMPION = 76
SPELL_CRIMSON_CHAMPION_AURA = 227720    # the enchant; also answers the blocks (kit.block_hook)
SPELL_BLOCK_DAMAGE = 227721             # clause 1: the Holy damage to the attacker
SPELL_CHARGE = 227722                   # clause 1: the charges, a stacking buff (decision 10d)
SPELL_CRIMSON_BURST = 227723            # clause 2: the Holy damage around the player
ITEM_SCROLL_CRIMSON_CHAMPION = 79289

# The player spells the enchant names. Both have one rank only: no `spell_ranks` row, one trainer spell, one
# `hero_ability` row each (live, 2026-12-28), so the exact ids are every rank.
SHIELD_SLAM = 23922  # Shield Slam
SHIELD_OF_RIGHTEOUSNESS = 53600  # Shield of Righteousness
SPENDERS = (SHIELD_SLAM, SHIELD_OF_RIGHTEOUSNESS)

# The spec's numbers ([start] where marked).
BLOCK_POTENCY = 20.0        # [start] on spell power, and again on attack power
BURST_POTENCY = 60.0        # [start] the same split
BURST_TARGETS = 5
BURST_RADIUS = 8
BURST_THREAT = 2.0          # [start]
CHARGES = 3                 # the most the player holds, and what a spender takes
CHARGE_DURATION_S = 30      # default (the spec gives none; Empowered Light's 30 sec)
SPELL_LEVEL_BLOCK = 30      # Holy Shield 20925's (the potency anchor)
SPELL_LEVEL_BURST = 40      # Shield Slam 23922's

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 3031, 'Interface\\Icons\\Ability_Paladin_ShieldofVengeance'
ICON_BLOCK_DAMAGE = 453     # Holy Shield 20925's
ICON_BURST = 1874           # Holy Nova 15237's
VISUAL_BLOCK_DAMAGE = 8383  # Reflective Shield 33619's: a small holy hit on the attacker
VISUAL_BURST = 3643         # Holy Nova 15237's

BLOCK_TEXT = (
    f'Blocking an attack deals Holy damage to the attacker, based on your spell power and attack power, and gives you '
    f'a charge of Crimson Champion for {CHARGE_DURATION_S} sec, stacking up to {CHARGES} times. This can occur once '
    f'per second.'
)
BURST_TEXT = (
    f'Casting Shield Slam or Shield of Righteousness with {CHARGES} charges of Crimson Champion spends them for '
    f'Crimson Burst: Holy damage to up to {BURST_TARGETS} enemies in combat within {BURST_RADIUS} yards of you, based '
    f'on your spell power and attack power, causing a high amount of threat.'
)

# The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CRIMSON_CHAMPION, name='Crimson Champion', item=ITEM_SCROLL_CRIMSON_CHAMPION,
        aura=SPELL_CRIMSON_CHAMPION_AURA, icon=TEXTURE,
        clauses=(
            Clause(BLOCK_TEXT, all_of(SHIELD)),
            Clause(BURST_TEXT, all_of(SHIELD, any_of(*SPENDERS))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Nothing is taught, and neither hit counts as another spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
