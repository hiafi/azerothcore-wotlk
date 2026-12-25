"""
Classless enchants W1, Snowblind: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Snowblind). The spells are
`source/world/mystic_enchants_snowblind.py`, the server side `src/server/game/Entities/Player/EnchantSnowblind.h` and
`src/server/scripts/Custom/custom_enchant_snowblind.cpp`.

Spells 226460-226479 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_SNOWBLIND = 14
SPELL_SNOWBLIND_AURA = 226460           # clause 1: its proc row puts the prism on
SPELL_SNOWBLIND_SHATTER_AURA = 226461   # clause 2's hidden aura: its proc row is a Holy critical strike
SPELL_ICE_PRISM = 226462                # the damage over time on the enemy, one per caster
SPELL_ICE_PRISM_SHATTER = 226463        # the shatter: Frost damage to every enemy near the prism
ITEM_SCROLL_SNOWBLIND = 79212

# The player spells the enchant names (first ranks).
FROSTBOLT = 116                 # Frostbolt
CONE_OF_COLD = 120              # Cone of Cold
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire
PENANCE = 47540                 # Penance
EXORCISM = 879                  # Exorcism
HOLY_SHOCK = 20473              # Holy Shock
HOLY_WORD_CHASTISE = 200223     # Holy Word: Chastise
SHATTER_NEEDS = (SMITE, HOLY_FIRE, PENANCE, EXORCISM, HOLY_SHOCK, HOLY_WORD_CHASTISE)

# The spells whose direct critical strike shatters (EnchantSnowblind.h IsShatterSpell): the cast itself, or the damage
# bolt it fires for Penance (47666, from the channel 47758) and Holy Shock (25912, cast by 20473).
PENANCE_DAMAGE = 47666
HOLY_SHOCK_DAMAGE = 25912
SHATTER_SPELLS = (SMITE, HOLY_FIRE, PENANCE_DAMAGE, EXORCISM, HOLY_SHOCK_DAMAGE, HOLY_WORD_CHASTISE)

PRISM_POTENCY = 40.0                # [start] in total
PRISM_DURATION_S = 8
PRISM_TICK_S = 2
SHATTER_POTENCY = 80.0              # [start]
SHATTER_RADIUS = 8

ICON_PRISM = 1515                   # INV_Misc_Gem_Crystal_02
TEXTURE = 'Interface\\Icons\\INV_Misc_Gem_Crystal_02'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SNOWBLIND, name='Snowblind', item=ITEM_SCROLL_SNOWBLIND,
        aura=SPELL_SNOWBLIND_AURA, icon=TEXTURE,
        clauses=(
            Clause('Frostbolt and Cone of Cold put an Ice Prism on each enemy they hit, dealing Frost damage over '
                   f'{PRISM_DURATION_S} sec. A new hit refreshes it.', all_of(any_of(FROSTBOLT, CONE_OF_COLD))),
            Clause('A direct critical strike from your Smite, Holy Fire, Penance, Exorcism, Holy Shock or Holy Word: '
                   'Chastise on an enemy with your Ice Prism shatters the prism, dealing Frost damage to every enemy '
                   f'within {SHATTER_RADIUS} yards of it. Damage over time never shatters a prism.',
                   all_of(any_of(*SHATTER_NEEDS), any_of(FROSTBOLT, CONE_OF_COLD)),
                   aura=SPELL_SNOWBLIND_SHATTER_AURA),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
