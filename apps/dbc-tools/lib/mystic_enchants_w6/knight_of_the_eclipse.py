"""
Classless enchants W6, Knight of the Eclipse: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Knight of the Eclipse). The
spells are `source/world/mystic_enchants_knight_of_the_eclipse.py`, the server side
`src/server/game/Entities/Player/EnchantKnightOfTheEclipse.h` and
`src/server/scripts/Custom/custom_enchant_knight_of_the_eclipse.cpp`.

Spells 227390-227409 (`reservations.mystic_enchants_2`).

Eclipse Strike is Sinister Strike 1752 as Arcane and Nature (Astral, SchoolMask 72): the rogue family and Sinister
Strike's class bits (d0 0x800002, d2 0x80000), its cost, combo point, weapons, GCD and potency layout, so every Sinister
Strike talent, glyph and proc row reaches it, and it counts as Sinister Strike (`taught_spell(..., original=1752)`). It
is bound to Sinister Strike's talent scripts too (the Blood Arrow ruling). A MELEE-class spell: it rolls melee hit and
crit; its school is not Physical, so armor and Physical-only modifiers skip it.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_KNIGHT_OF_THE_ECLIPSE = 67
SPELL_KNIGHT_OF_THE_ECLIPSE_AURA = 227390   # the enchant
SPELL_ECLIPSE_STRIKE = 227391               # taught: counts as Sinister Strike (clause 1)
SPELL_SOLAR_KNIGHT = 227392                 # clause 3: the next Wrath deals more, up to 2 stacks
SPELL_LUNAR_KNIGHT = 227393                 # clause 3: the next Starfire deals more, up to 2 stacks
ITEM_SCROLL_KNIGHT_OF_THE_ECLIPSE = 79265

# The player spells the enchant names (first ranks).
SINISTER_STRIKE = 1752  # Sinister Strike
ECLIPSE = 48516         # Eclipse, the talent (Balance row 8; the trigger)
WRATH = 5176            # Wrath (the Solar Knight payoff)
STARFIRE = 2912         # Starfire (the Lunar Knight payoff)
ASTRAL_FLARE = 226601   # Astral Bomber's Starfire twin: spends Lunar Knight as Starfire does
ROGUE = 4

# Sinister Strike's talent scripts (spell_script_names on 1752): Eclipse Strike is bound to each (the Blood Arrow
# ruling; same effect layout, and none reads an effect index: CENSUS-W6-D section 11).
SINISTER_STRIKE_SCRIPTS = (
    'spell_rog_sinister_strike_blindside',
    'spell_rog_sinister_strike_combat',
    'spell_custom_master_of_shadows_hit',
)

# The spec's numbers ([start] where marked). Eclipse Strike copies Sinister Strike 1752 (rogue_spells.py; a test keeps
# them equal).
STRIKE_WEAPON_PCT = 185                 # Sinister Strike's weapon percent
STRIKE_FLAT_POTENCY = 7.4256            # Sinister Strike's flat part (NORMALIZED_WEAPON_DMG, direct, T 1500)
STRIKE_ENERGY = 40                      # Sinister Strike's cost
KNIGHT_PCT_PER_STACK = 50               # [start] the next Wrath / Starfire, per stack
KNIGHT_MAX_STACKS = 2
KNIGHT_DURATION_S = 15                  # default (the spec gives none): Eclipse's own 15 sec

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2248, 'Interface\\Icons\\Ability_Druid_TwilightsWrath'
ICON_ECLIPSE_STRIKE = 1485              # Spell_Arcane_StarFire
ICON_SOLAR_KNIGHT = 3449                # Ability_Druid_EclipseOrange (Solar Eclipse's)
ICON_LUNAR_KNIGHT = 2856                # Ability_Druid_Eclipse (Lunar Eclipse's)

WEAPONS_TEXT = 'Works with any melee weapon, as Sinister Strike does.'

STRIKE_TEXT = (
    'Teaches you Eclipse Strike: Sinister Strike as Arcane and Nature damage, with the same cost, damage and combo '
    'point. It rolls melee hit and crit and ignores armor; Physical-only effects do not raise it. Counts as Sinister '
    'Strike, so your Sinister Strike talents affect it. ' + WEAPONS_TEXT
)
ECLIPSE_TEXT = (
    "Eclipse Strike hits trigger whichever Eclipse is ready, on your Eclipse talent's rules: one side at a time, each "
    'once per 30 sec (shared with your Starfire and Wrath). When both are ready, it enters the side you were not in '
    'last.'
)
KNIGHT_TEXT = (
    f'Eclipse Strike hits during Solar Eclipse give Solar Knight: your next Wrath deals {KNIGHT_PCT_PER_STACK}% more '
    f'damage per stack. During Lunar Eclipse they give Lunar Knight: your next Starfire deals {KNIGHT_PCT_PER_STACK}% '
    f'more per stack. Each stacks up to {KNIGHT_MAX_STACKS} times and lasts {KNIGHT_DURATION_S} sec; the next Wrath or '
    'Starfire you cast spends all of its stacks.'
)

# The key ability goes first in `all_of`. Each clause works alone: the strike needs Sinister Strike; the trigger the
# Eclipse talent; the Knights a Wrath or Starfire to spend them on (an Eclipse from any source gives them).
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_KNIGHT_OF_THE_ECLIPSE, name='Knight of the Eclipse', item=ITEM_SCROLL_KNIGHT_OF_THE_ECLIPSE,
        aura=SPELL_KNIGHT_OF_THE_ECLIPSE_AURA, icon=TEXTURE,
        clauses=(
            Clause(STRIKE_TEXT, all_of(SINISTER_STRIKE)),
            Clause(ECLIPSE_TEXT, all_of(SINISTER_STRIKE, ECLIPSE)),
            Clause(KNIGHT_TEXT, all_of(SINISTER_STRIKE, any_of(WRATH, STARFIRE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_KNIGHT_OF_THE_ECLIPSE, SPELL_ECLIPSE_STRIKE, ROGUE, original=SINISTER_STRIKE),
)
