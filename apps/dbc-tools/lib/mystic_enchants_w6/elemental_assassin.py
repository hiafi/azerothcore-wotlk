"""
Classless enchants W6, Elemental Assassin: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Elemental Assassin). The spells
are `source/world/mystic_enchants_elemental_assassin.py`, the server side
`src/server/game/Entities/Player/EnchantElementalAssassin.h` and
`src/server/scripts/Custom/custom_enchant_elemental_assassin.cpp`.

Spells 227370-227389 (`reservations.mystic_enchants_2`). Not built (decision 6 A and the spec's later amplifiers):
Reverberation, Booming Echoes, Ice Shock, a shared shock cooldown, the Stormstrike cut, the three-blade splash and
Backstab without its position.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ELEMENTAL_ASSASSIN = 66
SPELL_ELEMENTAL_ASSASSIN_AURA = 227370      # the slotted enchant
SPELL_BLADE_NATURE = 227371                 # clause 1: Elemental Blade (Nature), from Earth Shock; the Stormstrike half
SPELL_BLADE_FIRE = 227372                   # clause 1: Elemental Blade (Fire), from Flame Shock
SPELL_BLADE_FROST = 227373                  # clause 1: Elemental Blade (Frost), from Frost Shock
SPELL_BLADE_NATURE_BACKSTAB = 227374        # hidden: each blade's Backstab half (another family), lives with its blade
SPELL_BLADE_FIRE_BACKSTAB = 227375
SPELL_BLADE_FROST_BACKSTAB = 227376
SPELL_ELEMENTAL_ASSASSIN_BUFF = 227377      # clause 2: from Backstab, spent by the next shock cast
ITEM_SCROLL_ELEMENTAL_ASSASSIN = 79264

# The player spells the enchant names (first ranks; one rank each in this fork).
BACKSTAB = 53       # Backstab
STORMSTRIKE = 17364 # Stormstrike
EARTH_SHOCK = 8042  # Earth Shock
FLAME_SHOCK = 8050  # Flame Shock
FROST_SHOCK = 8056  # Frost Shock

# (shock, its blade, the blade's Backstab half)
BLADES = (
    (EARTH_SHOCK, SPELL_BLADE_NATURE, SPELL_BLADE_NATURE_BACKSTAB),
    (FLAME_SHOCK, SPELL_BLADE_FIRE, SPELL_BLADE_FIRE_BACKSTAB),
    (FROST_SHOCK, SPELL_BLADE_FROST, SPELL_BLADE_FROST_BACKSTAB),
)

# The numbers (MELEE-MAPPING section 4 batch 6; [start] where marked).
BLADE_DURATION_S = 20           # [start]
BLADE_DAMAGE_PCT = 10           # [start] Backstab and Stormstrike damage per blade
ASSASSIN_DAMAGE_PCT = 30        # [start] the next shock's direct damage
ASSASSIN_EXTRA_S = 3            # [start] the next shock lasts this much longer
ASSASSIN_DURATION_S = 20        # default (the spec gives none): as long as a blade

# Class masks. Stormstrike's strikes 32175 / 32176 and the Ascendance cleaves 202413 / 202415 carry d2 0x1400 (no other
# family 11 spell, stock DBC and live spell_dbc); Backstab's d0 0x4 is Backstab's own (its ranks only).
FAMILY_ROGUE = 8
FAMILY_SHAMAN = 11
STORMSTRIKE_STRIKES_D2 = 0x1400
BACKSTAB_D0 = 0x4

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2017, 'Interface\\Icons\\Spell_Nature_ElementalPrecision_1'
ICON_BLADE_NATURE = 2301        # INV_Elemental_Mote_Earth01
ICON_BLADE_FIRE = 2302          # INV_Elemental_Mote_Fire01
ICON_BLADE_FROST = 2833         # INV_Elemental_Mote_Water01
ICON_ASSASSIN = 2112            # Ability_Rogue_FindWeakness

BLADE_TEXT = (
    'Your Earth Shock, Flame Shock and Frost Shock grant an Elemental Blade of their element (Nature, Fire, Frost) '
    f'for {BLADE_DURATION_S} sec. All three can be active at once. Each Elemental Blade increases the damage of your '
    f'Backstab and Stormstrike by {BLADE_DAMAGE_PCT}%.'
)
ASSASSIN_TEXT = (
    f'Your Backstab grants Elemental Assassin for {ASSASSIN_DURATION_S} sec: your next Earth Shock, Flame Shock or '
    f'Frost Shock deals {ASSASSIN_DAMAGE_PCT}% more direct damage and lasts {ASSASSIN_EXTRA_S} sec longer.'
)

# The key ability goes first in `all_of`. Each clause works alone: the blades need a shock to gain them and Backstab
# or Stormstrike to use them; the empowered shock needs Backstab to gain it and a shock to spend it.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ELEMENTAL_ASSASSIN, name='Elemental Assassin', item=ITEM_SCROLL_ELEMENTAL_ASSASSIN,
        aura=SPELL_ELEMENTAL_ASSASSIN_AURA, icon=TEXTURE,
        clauses=(
            Clause(BLADE_TEXT, all_of(any_of(BACKSTAB, STORMSTRIKE), any_of(EARTH_SHOCK, FLAME_SHOCK, FROST_SHOCK))),
            Clause(ASSASSIN_TEXT, all_of(BACKSTAB, any_of(EARTH_SHOCK, FLAME_SHOCK, FROST_SHOCK))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
