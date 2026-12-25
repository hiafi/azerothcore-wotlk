"""
Classless enchants W1, Harbinger of Flame: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_harbinger_of_flame.py`, the server side
`src/server/game/Entities/Player/EnchantHarbingerOfFlame.h` and
`src/server/scripts/Custom/custom_enchant_harbinger_of_flame.cpp`.

Spells 226580-226599 (`reservations.mystic_enchants_2`).

Any build can slot it, so the ignite is hybrid potency (the Powder Keg Fuse precedent,
`deadmines_hard_mode_effects.py`): the same potency of spell power and of attack power, with the base set to that one
potency (`base_potency`), not their sum. A caster's ignite then reads as a spell of that potency, a warrior's as an
attack of that potency.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant

ENCHANT_HARBINGER_OF_FLAME = 20
SPELL_HARBINGER_OF_FLAME_AURA = 226580     # also the proc aura: family 0, every damaging hit, 15%
SPELL_HARBINGER_IGNITE = 226581            # the ignite: a Fire hit and a Fire DoT on the target
SPELL_HARBINGER_KINDLE = 226582            # the visible buff: more Fire damage for you
SPELL_HARBINGER_MARK = 226583              # hidden, on the target, per caster: the once per 4 sec limit
ITEM_SCROLL_HARBINGER_OF_FLAME = 79218

# [start]
PROC_CHANCE_PCT = 15
IGNITE_POTENCY = 20.0                      # at once
IGNITE_DOT_POTENCY = 20.0                  # in total, over the DoT
IGNITE_DOT_DURATION_S = 4
IGNITE_DOT_TICK_S = 2
KINDLE_FIRE_PCT = 5
KINDLE_DURATION_S = 4
TARGET_LIMIT_S = 4                         # once per 4 sec per target, per caster
SPELL_LEVEL = 1

TEXTURE = 'Interface\\Icons\\Spell_Fire_SealOfFire'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HARBINGER_OF_FLAME, name='Harbinger of Flame', item=ITEM_SCROLL_HARBINGER_OF_FLAME,
        aura=SPELL_HARBINGER_OF_FLAME_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Your damaging spells and abilities, melee and ranged attacks included, have a '
                   f'{PROC_CHANCE_PCT}% chance to ignite the target: Fire damage at once and as much again over '
                   f'{IGNITE_DOT_DURATION_S} sec, and {KINDLE_FIRE_PCT}% more Fire damage for you for '
                   f'{KINDLE_DURATION_S} sec. Once every {TARGET_LIMIT_S} sec per target. The ignite scales with '
                   'your spell power and your attack power.'),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
