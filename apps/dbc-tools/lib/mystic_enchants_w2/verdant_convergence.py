"""
Classless enchants W2, Verdant Convergence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Verdant Convergence). The spells are
`source/world/mystic_enchants_verdant_convergence.py`, the server side
`src/server/game/Entities/Player/EnchantVerdantConvergence.h` and
`src/server/scripts/Custom/custom_enchant_verdant_convergence.cpp`.

Spells 226620-226639 (`reservations.mystic_enchants_2`).

Sunburst is a new spell and counts as no other (no `original`). Its spell family is 14, which no stock or live spell
has, with no class bits: no Balance, Elemental or other class modifier or proc row reaches it, only school ones (Solar
Eclipse raises it, as a Nature spell). Dawn's two modifiers are family 14 with no mask, so they reach Sunburst alone,
send no stock modifier packet (they hold no bit), and the client extension mirrors them by family.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_VERDANT_CONVERGENCE = 30
SPELL_VERDANT_CONVERGENCE_AURA = 226620     # the slotted enchant; its removal takes Dawn away
SPELL_VERDANT_CONVERGENCE_SOLAR = 226621    # clause 1's aura: Earth Shock hits trigger Solar Eclipse
SPELL_SUNBURST = 226622                     # taught: the Nature burst and its DoT
SPELL_VERDANT_CONVERGENCE_DAWN = 226623     # clause 3's aura: the clock that grants Dawn during Lunar Eclipse
SPELL_DAWN = 226624                         # the visible charges: each makes one Sunburst instant, no cooldown
ITEM_SCROLL_VERDANT_CONVERGENCE = 79220

# The player spells the enchant names (first ranks; this fork has one rank of each).
EARTH_SHOCK = 8042              # Earth Shock
ECLIPSE = 48516                 # Eclipse, the talent (Balance row 8)
DRUID = 11

# Sunburst (CASTER-MAPPING section 4) [start]: 2 sec cast, 12 sec cooldown, 50 potency to the target and to up to 4
# enemies near it, 60 more over 14 sec on the target. The DoT's potency is at the hit's time basis (the 2 sec cast),
# as W1's Arctis and Fuego.
SUNBURST_CAST_MS = 2000
SUNBURST_COOLDOWN_MS = 12000
SUNBURST_POTENCY = 50.0
SUNBURST_SPLASH_TARGETS = 4
SUNBURST_SPLASH_RADIUS = 8.0    # a default: the spec says "near it"; Frost Bomb's wave and Starfire's cleave use 8
SUNBURST_DOT_POTENCY = 60.0     # in total
SUNBURST_DOT_DURATION_S = 14
SUNBURST_DOT_TICK_S = 2
SUNBURST_MANA_PCT = 10          # of base mana; a default (the spec names none)
SUNBURST_RANGE_YARDS = 30.0     # Wrath's
SPELL_LEVEL = 1                 # usable, and scaled, from level 1: the taught spell needs nothing

# Dawn (CASTER-MAPPING section 4): one every 4 sec of Lunar Eclipse, up to 3.
DAWN_INTERVAL_S = 4
DAWN_MAX = 3
DAWN_DURATION_S = 60            # a default: long enough to carry a Lunar's Dawns into the next Solar
DAWN_TICK_MS = 500              # how often the clause aura looks at Lunar Eclipse

# The family Sunburst and Dawn's modifiers share: 14 is unused by every stock and live spell.
FAMILY_SUNBURST = 14

# SpellIcon.dbc ids and the enchant's texture. Sunburst: Spell_Fire_SunKey (192), held by no stock or live spell.
# Dawn: Spell_Holy_SurgeOfLight (2176), the icon of Surge of Light's "next spell is instant" buff.
ICON_SUNBURST, TEXTURE_SUNBURST = 192, 'Interface\\Icons\\Spell_Fire_SunKey'
ICON_DAWN = 2176

SOLAR_TEXT = (
    'Your Earth Shock hits trigger Solar Eclipse, as Starfire does, under the same limits: one side at a time, each '
    'side once per 30 sec.'
)
SUNBURST_TEXT = (
    f'Teaches you Sunburst: a {SUNBURST_CAST_MS // 1000} sec cast, {SUNBURST_COOLDOWN_MS // 1000} sec cooldown. It '
    f'deals Nature damage to the target and up to {SUNBURST_SPLASH_TARGETS} enemies within '
    f'{SUNBURST_SPLASH_RADIUS:g} yards of it, and more Nature damage to the target over {SUNBURST_DOT_DURATION_S} sec. '
    'It counts as no other spell.'
)
DAWN_TEXT = (
    f'During Lunar Eclipse you gain a Dawn every {DAWN_INTERVAL_S} sec, up to {DAWN_MAX}. Each Dawn makes one '
    'Sunburst instant with no cooldown. Dawn stays after Lunar Eclipse ends, so you can spend it in your next Solar '
    'Eclipse.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_VERDANT_CONVERGENCE, name='Verdant Convergence', item=ITEM_SCROLL_VERDANT_CONVERGENCE,
        aura=SPELL_VERDANT_CONVERGENCE_AURA, icon=TEXTURE_SUNBURST,
        clauses=(
            Clause(SOLAR_TEXT, all_of(EARTH_SHOCK, ECLIPSE), aura=SPELL_VERDANT_CONVERGENCE_SOLAR),
            Clause(SUNBURST_TEXT),
            Clause(DAWN_TEXT, all_of(ECLIPSE), aura=SPELL_VERDANT_CONVERGENCE_DAWN),
        ),
    ),
)

# Sunburst is a new spell: it counts as no other. It sorts under the Druid's Balance tab.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_VERDANT_CONVERGENCE, SPELL_SUNBURST, DRUID),
)
