"""
Classless enchants W4, Wind Rager: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Wind Rager). The spells are
`source/world/mystic_enchants_wind_rager.py`, the server side `src/server/game/Entities/Player/EnchantWindRager.h` and
`src/server/scripts/Custom/custom_enchant_wind_rager.cpp`.

Spells 227130-227149 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_WIND_RAGER = 54
SPELL_WIND_RAGER_AURA = 227130              # the slotted enchant; its proc row grants Calm Before the Storm
SPELL_WIND_STRIKE = 227131                  # taught: the main-hand strike (the button)
SPELL_WIND_STRIKE_OFF_HAND = 227132         # the off-hand strike Wind Strike casts
SPELL_HURRICANE_STRIKE = 227133             # taught: the main-hand strike (the button); needs a Calm charge
SPELL_HURRICANE_STRIKE_OFF_HAND = 227134    # the off-hand strike Hurricane Strike casts
SPELL_CALM_BEFORE_THE_STORM = 227135        # the charges, up to 2
SPELL_RISING_WINDS = 227136                 # the stacks, up to 10
SPELL_RAMPANT_TORNADO = 227137              # the 6 sec aura on the warrior: a tick every second
SPELL_RAMPANT_TORNADO_DAMAGE = 227138       # the tick: Physical within 8 yd
ITEM_SCROLL_WIND_RAGER = 79252

# The player spells the enchant names (first ranks).
WHIRLWIND = 1680    # Whirlwind (its off-hand 44949 is a separate triggered spell and does not count)

WARRIOR = 1
LINE_WARRIOR_FURY = 256         # write_class_advancement.SPEC_SKILL_LINES: talent tab 164

# Fresh warrior family bits (d2, SpellClassMask_3; census W4-D section 7: d2 b9-b30 are free, live and in the source).
# Carried by the two hands of each strike, read by nothing yet (the later amplifiers' handle).
WIND_STRIKE_D2 = 1 << 30
HURRICANE_STRIKE_D2 = 1 << 29

# The numbers (MELEE-MAPPING section 4; [start] where marked).
WIND_STRIKE_RAGE = 20
WIND_STRIKE_COOLDOWN_S = 6      # [start]
WIND_STRIKE_PCT = 60            # each weapon
HURRICANE_STRIKE_PCT = 90       # [start] each weapon
CALM_CHANCE_PCT = 10            # [start] on a direct Physical hit
CALM_COOLDOWN_S = 6             # [start]
CALM_MAX = 2                    # [start]
CALM_DURATION_S = 30            # default: the spec names no duration
RISING_WINDS_PER_WHIRLWIND = 2
RISING_WINDS_PER_STRIKE_HIT = 1
RISING_WINDS_AT = 10
RISING_WINDS_DURATION_S = 20    # default: the spec names no duration
TORNADO_AP_POTENCY = 20.0       # [start] per second, attack power only (decision 2)
TORNADO_DURATION_S = 6
TORNADO_TICK_S = 1
TORNADO_RADIUS = 8
SPELL_LEVEL_WHIRLWIND = 36      # Whirlwind 1680's level: the potency anchor of the tornado

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 220, 'Interface\\Icons\\Spell_Nature_Cyclone'
ICON_WIND_STRIKE = 1397         # Spell_Nature_Windfury
ICON_HURRICANE_STRIKE = 2010    # Spell_Nature_UnrelentingStorm
ICON_CALM = 1931                # Spell_Nature_EyeOfTheStorm
ICON_RISING_WINDS = 101         # Spell_Frost_WindWalkOn
ICON_TORNADO = 2836             # Ability_Druid_Cyclone

WEAPONS_TEXT = 'Needs a melee weapon; the second strike needs a weapon in your off hand (dual wield or Titan\'s Grip).'

WIND_STRIKE_TEXT = (
    f'You learn Wind Strike: strike with each weapon for {WIND_STRIKE_PCT}% weapon damage as Nature. '
    f'{WEAPONS_TEXT}'
)
HURRICANE_TEXT = (
    f'You learn Hurricane Strike: strike with each weapon for {HURRICANE_STRIKE_PCT}% weapon damage as Nature. It '
    f'spends a charge of Calm Before the Storm: your direct Physical hits have a {CALM_CHANCE_PCT}% chance to grant '
    f'one (once every {CALM_COOLDOWN_S} sec, up to {CALM_MAX}). {WEAPONS_TEXT}'
)
RISING_WINDS_TEXT = (
    f'Each Whirlwind you cast grants {RISING_WINDS_PER_WHIRLWIND} Rising Winds, and each Wind Strike and Hurricane '
    f'Strike hit grants {RISING_WINDS_PER_STRIKE_HIT}. At {RISING_WINDS_AT} they unleash a Rampant Tornado around you, '
    f'dealing Physical damage to enemies within {TORNADO_RADIUS} yards every second for {TORNADO_DURATION_S} sec.'
)

# 1-based, the order of the clauses.
CLAUSE_WIND_STRIKE, CLAUSE_HURRICANE_STRIKE, CLAUSE_RISING_WINDS = 1, 2, 3

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WIND_RAGER, name='Wind Rager', item=ITEM_SCROLL_WIND_RAGER,
        aura=SPELL_WIND_RAGER_AURA, icon=TEXTURE,
        clauses=(
            # The taught strikes need nothing but the enchant; Rising Winds keys on Whirlwind.
            Clause(WIND_STRIKE_TEXT),
            Clause(HURRICANE_TEXT),
            Clause(RISING_WINDS_TEXT, all_of(WHIRLWIND)),
        ),
    ),
)

# The two buttons are learned while the enchant is on; neither counts as another spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_WIND_RAGER, SPELL_WIND_STRIKE, WARRIOR),
    taught_spell(ENCHANT_WIND_RAGER, SPELL_HURRICANE_STRIKE, WARRIOR),
)
