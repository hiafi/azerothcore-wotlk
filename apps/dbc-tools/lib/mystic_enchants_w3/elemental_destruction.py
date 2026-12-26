"""
Classless enchants W3, Elemental Destruction: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Elemental Destruction). The spells are
`source/world/mystic_enchants_elemental_destruction.py`, the server side
`src/server/game/Entities/Player/EnchantElementalDestruction.h` and
`src/server/scripts/Custom/custom_enchant_elemental_destruction.cpp`.

Spells 226780-226799 (`reservations.mystic_enchants_2`).

Energy Bolt counts as Lightning Bolt: the shaman family and Lightning Bolt's class bit, so Lightning Overload (its
copy scaled to Energy Bolt's hit, census-w3 WP1) and every Lightning Bolt talent reach it, and it awards 1 real combo
point (ruling 4A: the core's ADD_COMBO_POINTS, class-blind). Elemental Immolation counts as Immolate and shares its
place on the target (stock spell group 1099, Immolate and Unstable Affliction, one per caster): the warlock family and
Immolate's class bit, its DoT the first effect, as Conflagrate reads it. It is an instant finisher; potency is one
combo point's worth and the script multiplies by the points spent (the DSL's cp_sp_potency has no spell power term).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_ELEMENTAL_DESTRUCTION = 41
SPELL_ELEMENTAL_DESTRUCTION_AURA = 226780     # the enchant
SPELL_ENERGY_BOLT = 226781                    # taught: counts as Lightning Bolt
SPELL_ELEMENTAL_IMMOLATION = 226782           # taught: counts as Immolate
ITEM_SCROLL_ELEMENTAL_DESTRUCTION = 79228

# The player spells the enchant names (first ranks).
LIGHTNING_BOLT = 403            # Lightning Bolt
IMMOLATE = 348                  # Immolate
SHAMAN = 7
WARLOCK = 9

# Immolate's place: the stock spell group of Immolate and Unstable Affliction, rule 2 (exclusive from the same caster).
GROUP_IMMOLATE = 1099

# The spec's numbers [start]. Potency is percent of spell power.
ENERGY_BOLT_POTENCY = 60.0              # 2 s, 60% Nature
IMMOLATION_DIRECT_PER_POINT = 20.0      # 20% per point now
IMMOLATION_DOT_PER_POINT = 20.0         # and 20% per point over 15 s
IMMOLATION_DURATION_MS = 15000          # Immolate's
IMMOLATION_TICK_MS = 3000               # Immolate's: 5 ticks
IMMOLATION_TICKS = IMMOLATION_DURATION_MS // IMMOLATION_TICK_MS
IMMOLATION_TICK_PER_POINT = IMMOLATION_DOT_PER_POINT / IMMOLATION_TICKS
MAX_COMBO_POINTS = 5

ICON_ENERGY_BOLT = 320                  # Spell_Lightning_LightningBolt01 (Lightning Bolt has 62)
ICON_ELEMENTAL_IMMOLATION = 1137        # Spell_Fire_Volcano (Immolate has 31)
ICON_ENCHANT = 1930                     # Spell_Fire_ElementalDevastation
TEXTURE = 'Interface\\Icons\\Spell_Fire_ElementalDevastation'

ENERGY_BOLT_TEXT = ('Teaches you Energy Bolt: a 2 sec cast that deals Nature damage and awards 1 combo point. Counts '
                    'as Lightning Bolt, so it overloads and your Lightning Bolt talents raise it.')
IMMOLATION_TEXT = ('Teaches you Elemental Immolation: an instant finishing move that deals Fire and Nature damage for '
                   'each combo point, now and over 15 sec. Counts as Immolate and takes its place on the target, so '
                   'Conflagrate consumes it.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ELEMENTAL_DESTRUCTION, name='Elemental Destruction', item=ITEM_SCROLL_ELEMENTAL_DESTRUCTION,
        aura=SPELL_ELEMENTAL_DESTRUCTION_AURA, icon=TEXTURE,
        clauses=(
            Clause(ENERGY_BOLT_TEXT, all_of(LIGHTNING_BOLT)),
            Clause(IMMOLATION_TEXT, all_of(IMMOLATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_ELEMENTAL_DESTRUCTION, SPELL_ENERGY_BOLT, SHAMAN, original=LIGHTNING_BOLT),
    taught_spell(ENCHANT_ELEMENTAL_DESTRUCTION, SPELL_ELEMENTAL_IMMOLATION, WARLOCK, original=IMMOLATE),
)
