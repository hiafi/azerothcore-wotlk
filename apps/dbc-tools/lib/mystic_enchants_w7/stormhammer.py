"""
Classless enchants W7, Stormhammer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Stormhammer (Protection Warrior
x shaman lightning)). The spells are `source/world/mystic_enchants_stormhammer.py`, the server side
`src/server/game/Entities/Player/EnchantStormhammer.h` and `src/server/scripts/Custom/custom_enchant_stormhammer.cpp`.

Spells 227700-227719 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_STORMHAMMER = 75
SPELL_STORMHAMMER_AURA = 227700
SPELL_CHARGED_AIR = 227701          # the window: more threat from the lightning spells
SPELL_STORMHAMMER = 227702          # taught: counts as Concussion Blow, with its own cooldown
ITEM_SCROLL_STORMHAMMER = 79288

# The player spells the enchant names (first ranks).
THUNDER_CLAP = 6343  # Thunder Clap
CONCUSSION_BLOW = 12809  # Concussion Blow, a talent
LIGHTNING_BOLT = 403  # Lightning Bolt
CHAIN_LIGHTNING = 421  # Chain Lightning
STORMSTRIKE = 17364  # Stormstrike, a talent

WARRIOR = 1
LINE_WARRIOR_PROTECTION = 257       # write_class_advancement.SPEC_SKILL_LINES[163]

# The numbers ([start]: TANK-HEALER-MAPPING section 4).
WINDOW_MS = 8000
WINDOW_THREAT_PCT = 100
HAMMER_AP_POTENCY = 60.0            # [start] attack power; decision 2: a quarter of it on spell power
HAMMER_SP_POTENCY = 15.0
HAMMER_THREAT = 2.0                 # [start] its spell_threat multiplier
HAMMER_RAGE = 15
HAMMER_RANGE_YARDS = 30.0
COOLDOWN_MS = 30000                 # its own, never linked to Concussion Blow's (user ruling 2026-12-28)
SPELL_LEVEL = 30                    # Concussion Blow's

ICON, TEXTURE = 25, 'Interface\\Icons\\Ability_ThunderBolt'
ICON_HAMMER = 1664                  # INV_Hammer_01: Concussion Blow's button has the enchant's icon
ICON_WINDOW = 199                   # Spell_Nature_ThunderClap, Thunder Clap's

WINDOW_TEXT = (
    f'Damaging an enemy with Thunder Clap makes your Lightning Bolt, Chain Lightning and Stormstrike cause '
    f'{WINDOW_THREAT_PCT}% more threat for {WINDOW_MS // 1000} sec.'
)
HAMMER_TEXT = (
    f'Teaches you Stormhammer: throw a hammer of lightning up to {HAMMER_RANGE_YARDS:g} yards for {HAMMER_RAGE} rage, '
    'dealing Nature damage based on your attack power and spell power and causing high threat. It does not stun. Needs '
    'a melee weapon. Counts as Concussion Blow but has its own cooldown.'
)

# The key ability goes first in `all_of`. Each clause works alone.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_STORMHAMMER, name='Stormhammer', item=ITEM_SCROLL_STORMHAMMER,
        aura=SPELL_STORMHAMMER_AURA, icon=TEXTURE,
        clauses=(
            Clause(WINDOW_TEXT, all_of(THUNDER_CLAP, any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING, STORMSTRIKE))),
            Clause(HAMMER_TEXT, all_of(CONCUSSION_BLOW)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_STORMHAMMER, SPELL_STORMHAMMER, WARRIOR, original=CONCUSSION_BLOW),
)
