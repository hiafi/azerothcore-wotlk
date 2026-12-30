"""
Classless enchants W6, White Walker: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, White Walker). The spells are
`source/world/mystic_enchants_white_walker.py`, the server side `src/server/game/Entities/Player/EnchantWhiteWalker.h`
and `src/server/scripts/Custom/custom_enchant_white_walker.cpp`.

Spells 227410-227429 (`reservations.mystic_enchants_2`).

Slice and Ice is Slice and Dice 5171 with its haste swapped for melee crit rating from Intellect (aura 220,
MOD_RATING_FROM_STAT): the rogue family and Slice and Dice's class bits (d0 0x40000, d2 0x40000), its cost, finisher
duration (6 sec plus 3 per combo point, DurationIndex 185 with FINISHING_MOVE_DURATION) and frame, so Slice and Dice's
duration talents reach it, and it counts as Slice and Dice (`taught_spell(..., original=5171)`). It shares Slice and
Dice's place through spell_group 1322 (rule 2: one per caster; Slice and Dice has no spell specific). It needs one
two-handed weapon: its EquippedItemClass and subclass mask (two-handed axe, mace, sword, polearm, staff), and the cast
check refuses a second weapon in the off hand (Titan's Grip). The buff also ends when the two-hander comes off (the
core removes an aura whose item requirement no longer fits).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_WHITE_WALKER = 68
SPELL_WHITE_WALKER_AURA = 227410    # the enchant
SPELL_SLICE_AND_ICE = 227411        # taught: counts as Slice and Dice (clause 1)
ITEM_SCROLL_WHITE_WALKER = 79266

# The player spells the enchant names (first ranks).
SLICE_AND_DICE = 5171   # Slice and Dice
ICE_LANCE = 30455       # Ice Lance (launched by clause 2)
SINISTER_STRIKE = 1752  # Sinister Strike
EVISCERATE = 2098       # Eviscerate
ENVENOM = 32645         # Envenom (gives Slice and Dice; refreshes Slice and Ice instead)
FINGERS_OF_FROST = 74396    # the charges (2, 15 s), as Ice Lash and Glacial Fury grant them
ECLIPSE_STRIKE = 227391     # Knight of the Eclipse's Sinister Strike twin (its crits launch an Ice Lance too)
THRUST = 228301             # Hoplite's Sinister Strike twin
ROGUE = 4

# Slice and Dice's place: one per caster (the P1 ruling "twins share one place"). Every Slice and Dice rank of the
# stock Spell.dbc (this fork trains only 5171) and every Slice and Dice twin (a test checks every enchant's added
# spells with original 5171). Orchestrator default 4: group 1322, rule 2.
GROUP_SLICE_AND_DICE = 1322
SLICE_AND_DICE_RANKS = (5171, 6774)

# The spec's numbers ([start] where marked).
INTELLECT_TO_CRIT_PCT = 20          # [start] of Intellect as melee crit rating
FINGERS_PCT_PER_POINT = 20          # Eviscerate: 20% per combo point spent to give Fingers of Frost
SLICE_AND_DICE_ENERGY = 25          # Slice and Dice's cost

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2131, 'Interface\\Icons\\Spell_Frost_ArcticWinds'
ICON_SLICE_AND_ICE = 17             # Spell_Frost_IceShock

WEAPONS_TEXT = 'Needs one two-handed weapon and nothing in the off hand.'

SLICE_TEXT = (
    f'Teaches you Slice and Ice: a finishing move that turns {INTELLECT_TO_CRIT_PCT}% of your Intellect into melee '
    'critical strike rating for as long as Slice and Dice would last. It gives no haste. ' + WEAPONS_TEXT + ' Counts '
    'as Slice and Dice and takes its place, so your Slice and Dice talents affect it, and Envenom refreshes it '
    'instead of giving you Slice and Dice.'
)
LANCE_TEXT = (
    'While Slice and Ice is on you, your Sinister Strike and Eviscerate critical strikes launch an Ice Lance at the '
    'target. A launched Ice Lance never spends Fingers of Frost and does not count it.'
)
FINGERS_TEXT = (
    f'While Slice and Ice is on you, Eviscerate has a {FINGERS_PCT_PER_POINT}% chance per combo point to give you '
    'Fingers of Frost.'
)

# The key ability goes first in `all_of`. Each clause works alone: Slice and Ice needs Slice and Dice; the lances need
# Ice Lance; the Fingers of Frost roll needs Eviscerate. Clauses 2 and 3 work while Slice and Ice is up, which needs
# clause 1 (the spec: "while it is up"); the two-hander is the cast's own check (no requirement kind covers it).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WHITE_WALKER, name='White Walker', item=ITEM_SCROLL_WHITE_WALKER,
        aura=SPELL_WHITE_WALKER_AURA, icon=TEXTURE,
        clauses=(
            Clause(SLICE_TEXT, all_of(SLICE_AND_DICE)),
            Clause(LANCE_TEXT, all_of(SLICE_AND_DICE, ICE_LANCE)),
            Clause(FINGERS_TEXT, all_of(SLICE_AND_DICE, EVISCERATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_WHITE_WALKER, SPELL_SLICE_AND_ICE, ROGUE, original=SLICE_AND_DICE),
)
