"""
Classless enchants W5, Beast and Blade: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Beast and Blade; section 6:
Ambush stands in for Dispatch). The spells are `source/world/mystic_enchants_beast_and_blade.py`, the server side
`src/server/game/Entities/Player/EnchantBeastAndBlade.h` and
`src/server/scripts/Custom/custom_enchant_beast_and_blade.cpp`.

Spells 227290-227309 (`reservations.mystic_enchants_2`).

Clause 1: every combo point builder the player casts (a spell with an ADD_COMBO_POINTS effect: rogue and cat builders,
W3 Energy Bolt; or a W4 warrior builder while its builder clause is active) gives the player's hunter pet a Blade
Beast stack, also at 5 points. While the pet has Blade Beast, each of its special attacks (the W5 pet special hook,
`MysticEnchants::PetSpecials`; Kill Command is the hunter's own hit) gives the player 5 energy, when the player has
energy at all. Clause 2: a finisher that spends N points rolls 20% x N (Proc Chance applies) for a Plan of Attack
stack; an Ambush cast spends every stack for Double Team, 15% more pet special attack damage per stack spent. Nothing
grants or spends pet focus (pinned at maximum).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_BEAST_AND_BLADE = 62
SPELL_BEAST_AND_BLADE_AURA = 227290     # the slotted enchant
SPELL_BLADE_BEAST = 227291              # clause 1: the pet's stacks
SPELL_PLAN_OF_ATTACK = 227292           # clause 2: the player's stacks, from finishers
SPELL_DOUBLE_TEAM = 227293              # clause 2: the player's buff, from Ambush
ITEM_SCROLL_BEAST_AND_BLADE = 79260

# The player spells the enchant names (first ranks).
AMBUSH = 8676    # Ambush (spends Plan of Attack; it is also a builder)

# The spec's numbers [start].
BLADE_BEAST_MAX_STACKS = 5
BLADE_BEAST_DURATION_S = 10
BLADE_BEAST_DAMAGE_PCT = 4              # more damage done per stack
BLADE_BEAST_TAKEN_PCT = 2               # less damage taken per stack
ENERGY_PER_SPECIAL = 5
PLAN_OF_ATTACK_CHANCE_PER_POINT = 20
PLAN_OF_ATTACK_MAX_STACKS = 3
PLAN_OF_ATTACK_DURATION_S = 60          # default: the spec gives none; Ambush needs stealth, so it must last
DOUBLE_TEAM_PCT_PER_STACK = 15
DOUBLE_TEAM_DURATION_S = 5

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2229, 'Interface\\Icons\\Ability_Hunter_BeastWithin'
ICON_BLADE_BEAST = 2538                 # Ability_Hunter_Pet_Ravager
ICON_PLAN_OF_ATTACK = 2578              # INV_Misc_Map_01
ICON_DOUBLE_TEAM = 1511                 # Ability_Hunter_BeastCall02

BLADE_BEAST_TEXT = (
    'Your combo point builders give your pet Blade Beast for '
    f'{BLADE_BEAST_DURATION_S} sec, stacking up to {BLADE_BEAST_MAX_STACKS} times: each stack increases its damage '
    f'done by {BLADE_BEAST_DAMAGE_PCT}% and reduces its damage taken by {BLADE_BEAST_TAKEN_PCT}%. While your pet has '
    f'Blade Beast, each of its special attacks gives you {ENERGY_PER_SPECIAL} energy.'
)
PLAN_OF_ATTACK_TEXT = (
    f'Your finishing moves have a {PLAN_OF_ATTACK_CHANCE_PER_POINT}% chance per combo point spent to give you Plan of '
    f'Attack, stacking up to {PLAN_OF_ATTACK_MAX_STACKS} times. Ambush spends every stack for Double Team: your pet\'s '
    f'special attacks deal {DOUBLE_TEAM_PCT_PER_STACK}% more damage per stack spent for {DOUBLE_TEAM_DURATION_S} sec.'
)

# Clause 1 Blade Beast (no requirement: no kind covers "a pet" or "combo points"; the C++ needs a hunter pet and a
# builder), clause 2 Plan of Attack and Double Team (Ambush, the spend) (EnchantBeastAndBlade.h CLAUSE_BLADE_BEAST,
# CLAUSE_PLAN_OF_ATTACK).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BEAST_AND_BLADE, name='Beast and Blade', item=ITEM_SCROLL_BEAST_AND_BLADE,
        aura=SPELL_BEAST_AND_BLADE_AURA, icon=TEXTURE,
        clauses=(
            Clause(BLADE_BEAST_TEXT),
            Clause(PLAN_OF_ATTACK_TEXT, all_of(AMBUSH)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
