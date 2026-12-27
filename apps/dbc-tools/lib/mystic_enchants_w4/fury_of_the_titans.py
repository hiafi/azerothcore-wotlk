"""
Classless enchants W4, Fury of the Titans: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Fury of the Titans). The spells
are `source/world/mystic_enchants_fury_of_the_titans.py`, the server side
`src/server/game/Entities/Player/EnchantFuryOfTheTitans.h` and
`src/server/scripts/Custom/custom_enchant_fury_of_the_titans.cpp`.

Spells 227070-227089 (`reservations.mystic_enchants_2`).

Titanic Strike is a new warrior finisher (family 4, AttributesEx FINISHING_MOVE_DAMAGE): it needs 1 combo point on
its target and the core spends them (decision 4 B). It strikes with the main hand, and with the off hand when one is
wielded (the Rampage shape: a hidden off-hand strike cast by the script). Each strike's weapon percent is one base
(80%) and the script raises it by 20% per point. A Titanic Strike cast sets Titanic Momentum to 3 stacks, hit or miss;
each other direct warrior ability (family 4, not triggered, `Warrior::IsStrikeCast`) spends one: 15% more damage for
that press and 1 combo point (`WarriorPoints::AwardPoints`). On a Heroic Strike, Mortal Strike or Slam that point
replaces the builder point (ruling A: 1 in all). Clause 2, the builder, is WP1's (EnchantWarriorPoints.h).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, taught_spell

ENCHANT_FURY_OF_THE_TITANS = 51
SPELL_FURY_OF_THE_TITANS_AURA = 227070
SPELL_TITANIC_STRIKE = 227071           # taught: the finisher, main hand
SPELL_TITANIC_STRIKE_OFF_HAND = 227072  # the off-hand strike, cast by the script
SPELL_TITANIC_MOMENTUM = 227073         # the visible buff, 3 stacks
SPELL_TITANIC_MOMENTUM_PRESS = 227074   # hidden: the press that spent a stack (its spell id in the amount)
ITEM_SCROLL_FURY_OF_THE_TITANS = 79249

WARRIOR = 1
LINE_WARRIOR_FURY = 256                 # write_class_advancement.SPEC_SKILL_LINES[164]

# The player spells the enchant names (first ranks).
HEROIC_STRIKE = 78      # Heroic Strike
MORTAL_STRIKE = 12294   # Mortal Strike
SLAM = 1464             # Slam

# Titanic Strike's own warrior class bit, d2 b20: no live spell carries it and no family-4 reader or spell_proc row
# masks it (checked 2026-12-27). Not d2 b3 (the damaging-ability group: Recklessness and the group's talents).
TITANIC_STRIKE_MASK_D2 = 0x100000         # source/classes/warrior/_masks.py TITANIC_STRIKE

# The spec's numbers [start].
RAGE = 30
COOLDOWN_MS = 6000
WEAPON_PCT = 80                 # each strike's base, the points add to it
PER_POINT_PCT = 20              # per combo point spent
MAX_COMBO_POINTS = 5
MOMENTUM_PCT = 15               # the next other direct warrior ability
MOMENTUM_STACKS = 3             # a Titanic Strike cast sets the buff to 3
MOMENTUM_DURATION_S = 15        # default: the spec gives none
PRESS_WINDOW_MS = 2000          # the press marker: Rampage's last strike is 1 s after the cast

ICON_TITANIC_STRIKE = 2776      # Ability_Warrior_StrengthOfArms (Slam has 559)
ICON_MOMENTUM = 2729            # Ability_Warrior_IntensifyRage
ICON_ENCHANT = 2775             # Ability_Warrior_UnrelentingAssault
TEXTURE = 'Interface\\Icons\\Ability_Warrior_UnrelentingAssault'

# The builder clause (W4 WP1, decision 4a / 4b): the hits award the point in C++, once per hit with both 51 and
# 52 slotted (src/server/game/Entities/Player/EnchantWarriorPoints.h). The same text for both enchants.
BUILDER_TEXT = ("Your Heroic Strike, Mortal Strike and Slam hits award 1 combo point, and your combo "
                "points follow you to a new target. With Fury of the Titans and Warrior's Edge both "
                "slotted, a hit still awards 1.")

TITANIC_STRIKE_TEXT = (f'Teaches you Titanic Strike: a finishing move for {RAGE} rage, {COOLDOWN_MS // 1000} sec '
                       f'cooldown, that strikes with both weapons for {WEAPON_PCT}% weapon damage plus '
                       f'{PER_POINT_PCT}% per combo point each. The off-hand strike needs dual wield or Titan\'s '
                       f'Grip. Afterward your next {MOMENTUM_STACKS} other direct Warrior abilities each deal '
                       f'{MOMENTUM_PCT}% more damage and award 1 combo point.')

# Clause 1 Titanic Strike (no requirement: a new spell), clause 2 the builder, no requirement
# (`EnchantFuryOfTheTitans.h` CLAUSE_TITANIC_STRIKE, CLAUSE_BUILDER).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FURY_OF_THE_TITANS, name='Fury of the Titans', item=ITEM_SCROLL_FURY_OF_THE_TITANS,
        aura=SPELL_FURY_OF_THE_TITANS_AURA, icon=TEXTURE,
        clauses=(
            Clause(TITANIC_STRIKE_TEXT),
            Clause(BUILDER_TEXT),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Titanic Strike counts as nothing (a new spell), so it is never one of the three builders.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_FURY_OF_THE_TITANS, SPELL_TITANIC_STRIKE, WARRIOR),
)
