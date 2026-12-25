"""
Classless enchants P1, Pure Shadow, its two amplifiers and Quickened Fury: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_pure_shadow.py`, the server side `src/server/game/Entities/Player/EnchantPureShadow.h` and
`src/server/scripts/Custom/custom_enchant_pure_shadow.cpp`.

Spells 226220-226299 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, enchant_on

ENCHANT_PURE_SHADOW = 2
SPELL_PURE_SHADOW_AURA = 226220
ITEM_SCROLL_PURE_SHADOW = 79200

ENCHANT_DEEPENING_SHADOW = 3
SPELL_DEEPENING_SHADOW_AURA = 226240
ITEM_SCROLL_DEEPENING_SHADOW = 79201

ENCHANT_PIERCING_SHADOW = 4
SPELL_PIERCING_SHADOW_AURA = 226260
ITEM_SCROLL_PIERCING_SHADOW = 79202

ENCHANT_QUICKENED_FURY = 5
SPELL_QUICKENED_FURY_AURA = 226280
ITEM_SCROLL_QUICKENED_FURY = 79203

# Pure Shadow's own spells: the visible stack and the burst it is spent on.
SPELL_PURE_SHADOW_STACKS = 226221
SPELL_SHADOW_CRASH = 226222
# The amplifiers' visible stacks, kept at the count and duration of 226221 by EnchantPureShadow.cpp.
SPELL_DEEPENING_SHADOW_STACKS = 226241
SPELL_PIERCING_SHADOW_STACKS = 226261

# The player spells the enchants name (one rank each in this fork).
SHADOW_BOLT = 686
SHADOWBURN = 17877
SHADOW_WORD_DEATH = 32379
SHADOWFURY = 30283
BUILDERS = (SHADOW_BOLT, SHADOWBURN, SHADOW_WORD_DEATH)

# SpellClassMask_1 of Shadowburn (family 5): Shadowburn alone carries this bit.
SHADOWBURN_CLASS_MASK = 0x80

# The numbers (PILOT-MAPPING section 1; first guesses for feel, not tuned).
MAX_STACKS = 10
STACK_DURATION_S = 15
SHADOW_CRASH_POTENCY = 200.0
SHADOW_CRASH_RADIUS_YD = 8.0        # Shadowfury's own area
DAMAGE_PCT_PER_STACK = 2
CRIT_PCT_PER_STACK = 1
FURY_REDUCTION_S = 5                # EnchantPureShadow.h SHADOWFURY_REDUCTION_MS

# SpellIcon.dbc ids and their texture paths (stock icons).
ICON_PURE_SHADOW, TEXTURE_PURE_SHADOW = 2179, 'Interface\\Icons\\Spell_Shadow_ShadowPower'
ICON_DEEPENING_SHADOW, TEXTURE_DEEPENING_SHADOW = 2206, 'Interface\\Icons\\Spell_Shadow_Shadesofdarkness'
ICON_PIERCING_SHADOW, TEXTURE_PIERCING_SHADOW = 2210, 'Interface\\Icons\\Spell_Shadow_FocusedPower'
ICON_QUICKENED_FURY, TEXTURE_QUICKENED_FURY = 1988, 'Interface\\Icons\\Spell_Shadow_Shadowfury'
ICON_SHADOW_CRASH = 1939            # Spell_Shadow_PainSpike, the stock Shadow Crash icon

BUILDER_TEXT = (
    f'Casting Shadow Bolt, Shadowburn or Shadow Word: Death grants Pure Shadow for {STACK_DURATION_S} sec, stacking up '
    f'to {MAX_STACKS} times.'
)
DEEPENING_TEXT = f'Each stack of Pure Shadow also increases your Shadow damage by {DAMAGE_PCT_PER_STACK}%.'
PIERCING_TEXT = (
    "Each stack of Pure Shadow also increases your Shadow spells' and Shadowburn's critical strike chance by "
    f'{CRIT_PCT_PER_STACK}%.'
)
FURY_TEXT = f'Damaging an enemy with Shadowburn reduces the cooldown of Shadowfury by {FURY_REDUCTION_S} sec.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_PURE_SHADOW, name='Pure Shadow', item=ITEM_SCROLL_PURE_SHADOW,
        aura=SPELL_PURE_SHADOW_AURA, icon=TEXTURE_PURE_SHADOW,
        clauses=(
            Clause(f'{BUILDER_TEXT} Casting Shadowfury at {MAX_STACKS} stacks spends them all and drops Shadow Crash '
                   'on the area, dealing heavy Shadow damage split between the enemies hit. Shadow Crash also hits '
                   'enemies that cannot be stunned.',
                   all_of(SHADOWFURY, any_of(*BUILDERS))),
        ),
    ),
    Enchant(
        id=ENCHANT_DEEPENING_SHADOW, name='Deepening Shadow', item=ITEM_SCROLL_DEEPENING_SHADOW,
        aura=SPELL_DEEPENING_SHADOW_AURA, icon=TEXTURE_DEEPENING_SHADOW,
        clauses=(
            Clause(DEEPENING_TEXT, all_of(enchant_on(ENCHANT_PURE_SHADOW))),
        ),
    ),
    Enchant(
        id=ENCHANT_PIERCING_SHADOW, name='Piercing Shadow', item=ITEM_SCROLL_PIERCING_SHADOW,
        aura=SPELL_PIERCING_SHADOW_AURA, icon=TEXTURE_PIERCING_SHADOW,
        clauses=(
            Clause(PIERCING_TEXT, all_of(enchant_on(ENCHANT_PURE_SHADOW))),
        ),
    ),
    Enchant(
        id=ENCHANT_QUICKENED_FURY, name='Quickened Fury', item=ITEM_SCROLL_QUICKENED_FURY,
        aura=SPELL_QUICKENED_FURY_AURA, icon=TEXTURE_QUICKENED_FURY,
        clauses=(
            # Stage W1 (user 2026-12-25): a spell amplifier of Shadowburn, it no longer needs Pure Shadow.
            Clause(FURY_TEXT, all_of(SHADOWBURN, SHADOWFURY)),
        ),
    ),
)

# The Mystic tab shows each clause's requirements on their own line, so the texts do not repeat them.

# The enchants add no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
