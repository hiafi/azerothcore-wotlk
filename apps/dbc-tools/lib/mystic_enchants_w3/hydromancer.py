"""
Classless enchants W3, Hydromancer: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Hydromancer). The spells are
`source/world/mystic_enchants_hydromancer.py`, the server side `src/server/game/Entities/Player/EnchantHydromancer.h`
and `src/server/scripts/Custom/custom_enchant_hydromancer.cpp`.

Spells 226760-226779 (`reservations.mystic_enchants_2`).

Water Bolt is Frostbolt as a bolt of water: same school (Frost), cast, cost, damage, slow, mage family and class bit
(the Shadow Missiles pattern), and it counts as Frostbolt (`taught_spell(..., original=116)`), so every Frost talent,
proc row and enchant keyed on Frostbolt reaches it. Water Nova is a new spell: it counts as no other. Douse is a
per-caster debuff; the caster's next Lightning Bolt or Chain Lightning hit on a Doused enemy (a taught twin of either
counts; a triggered copy does not) spends it for an Electrocute.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_HYDROMANCER = 40
SPELL_HYDROMANCER_AURA = 226760     # the enchant; its spell_proc row is clause 3's lightning hit
SPELL_WATER_BOLT = 226761           # taught: counts as Frostbolt
SPELL_WATER_NOVA = 226762           # taught: the nova, its pool and the pool's 1 sec pulse
SPELL_DOUSE = 226763                # the debuff, one per caster
SPELL_ELECTROCUTE = 226764          # the hit of a lightning spell that spends a Douse
ITEM_SCROLL_HYDROMANCER = 79227

# The player spells the enchant names (first ranks; one rank each in this fork).
FROSTBOLT = 116                 # Frostbolt
LIGHTNING_BOLT = 403            # Lightning Bolt
CHAIN_LIGHTNING = 421           # Chain Lightning
MAGE = 8

# Copied from Frostbolt 116 (source/classes/mage/mage_spells.py): test_mystic_enchants_hydromancer.py fails when
# Frostbolt is retuned alone.
FROSTBOLT_POTENCY = 60.4137     # effect 2 (EFFECT_1), its only damage
FROSTBOLT_CAST_MS = 2000
FROSTBOLT_MANA_PCT = 8
FROSTBOLT_DURATION_MS = 5000

# The numbers (CASTER-MAPPING section 4, Hydromancer; [start]).
NOVA_POTENCY = 60.0             # [start]
NOVA_RADIUS = 8.0
NOVA_COOLDOWN_S = 20
NOVA_MANA_PCT = 8               # default: Frostbolt's cost
NOVA_RANGE_YARDS = 30.0
POOL_DURATION_S = 6             # [start]
POOL_PULSE_MS = 1000            # "douses again each second"
DOUSE_DURATION_S = 10
ELECTROCUTE_POTENCY = 40.0      # [start]

# SpellIcon.dbc ids. Not icon 186 (Ice Lance's triple damage is keyed on it).
ICON_WATER_BOLT = 176           # Spell_Frost_Frostbolt (stock Water Bolt 31012's)
ICON_WATER_NOVA = 2379          # INV_Elemental_Primal_Water
ICON_DOUSE = 2833               # INV_Elemental_Mote_Water01
ICON_ELECTROCUTE = 320          # Spell_Lightning_LightningBolt01
ICON_ENCHANT, TEXTURE = 2134, 'Interface\\Icons\\Spell_Frost_SummonWaterElemental_2'

WATER_BOLT_TEXT = ('Teaches you Water Bolt: Frostbolt as a bolt of water, with the same cast, damage and slow. Counts '
                   'as Frostbolt, so your Frost talents and enchants work on it.')
WATER_NOVA_TEXT = (f'Teaches you Water Nova: instant, {NOVA_COOLDOWN_S} sec cooldown. Deals Frost damage to enemies '
                   f'within {NOVA_RADIUS:g} yards of the target and leaves a pool of water there for '
                   f'{POOL_DURATION_S} sec.')
DOUSE_TEXT = (f'Water Bolt and Water Nova Douse the enemies they hit for {DOUSE_DURATION_S} sec, and the pool Douses '
              'enemies inside it again each second. Your Lightning Bolt or Chain Lightning hitting a Doused enemy '
              'uses up the Douse and Electrocutes it for Nature damage.')

CLAUSE_WATER_BOLT, CLAUSE_WATER_NOVA, CLAUSE_DOUSE = 1, 2, 3

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HYDROMANCER, name='Hydromancer', item=ITEM_SCROLL_HYDROMANCER,
        aura=SPELL_HYDROMANCER_AURA, icon=TEXTURE,
        clauses=(
            Clause(WATER_BOLT_TEXT, all_of(FROSTBOLT)),
            Clause(WATER_NOVA_TEXT),
            Clause(DOUSE_TEXT, all_of(any_of(LIGHTNING_BOLT, CHAIN_LIGHTNING))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# Douse and Electrocute count as no other spell, so they are not added spells.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_HYDROMANCER, SPELL_WATER_BOLT, MAGE, original=FROSTBOLT),
    taught_spell(ENCHANT_HYDROMANCER, SPELL_WATER_NOVA, MAGE),
)
