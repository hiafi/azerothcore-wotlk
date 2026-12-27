"""
Classless enchants W4, Master of Shadows: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Master of Shadows). The spells
are `source/world/mystic_enchants_master_of_shadows.py`, the server side
`src/server/game/Entities/Player/EnchantMasterOfShadows.h` and
`src/server/scripts/Custom/custom_enchant_master_of_shadows.cpp`.

Spells 227030-227049 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MASTER_OF_SHADOWS = 49
SPELL_MASTER_OF_SHADOWS_AURA = 227030       # the slotted enchant
SPELL_SHADOW_STRIKE = 227031                # clause 1: the Shadow hit
SPELL_APPRENTICE_OF_SHADOWS = 227032        # clause 2: the stacks, one per Sinister Strike crit
SPELL_MASTER_OF_SHADOWS_BUFF = 227033       # clause 2: the buff the stacks are spent for
ITEM_SCROLL_MASTER_OF_SHADOWS = 79247

# The player spells the enchant names (first ranks; one rank each in this fork).
SINISTER_STRIKE = 1752    # Sinister Strike
EVISCERATE = 2098         # Eviscerate
GARROTE = 703             # Garrote
RUPTURE = 1943            # Rupture

# The numbers (MELEE-MAPPING section 4 and decision 2; [start] where marked).
SHADOW_STRIKE_AP_POTENCY = 25.0             # [start] decision 2: the potency on attack power...
SHADOW_STRIKE_SP_POTENCY = 6.25             # ...plus a quarter of it on spell power (the warlock flavor share)
APPRENTICE_MAX_STACKS = 5                   # [start]
APPRENTICE_DURATION_S = 20                  # [start]
MASTER_DAMAGE_PCT = 10                      # [start] more Shadow damage
MASTER_CRIT_PCT = 5                         # [start] Shadow critical strike chance
MASTER_DURATION_S = 12                      # [start]
SPELL_LEVEL = 1                             # Sinister Strike's

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 2117, 'Interface\\Icons\\Ability_Rogue_ShadowStrikes'
ICON_SHADOW_STRIKE = 2117                   # the same texture: the enchant's hit
ICON_APPRENTICE = 22                        # Spell_Shadow_ShadeTrueSight
ICON_MASTER = 1981                          # Spell_Shadow_DemonicTactics

SHADOW_STRIKE_TEXT = (
    'Your Sinister Strike and Eviscerate hits, and each new Garrote or Rupture you apply, also deal Shadow damage '
    '(Shadow Strike), based on your attack power and spell power. Shadow Strike is a critical strike when the hit that '
    'caused it was one, and gains your bonuses to Sinister Strike damage. Garrote and Rupture damage over time does '
    'not cause it.'
)
MASTER_TEXT = (
    f'Critical strikes of your Sinister Strike grant Apprentice of Shadows for {APPRENTICE_DURATION_S} sec, stacking '
    f'up to {APPRENTICE_MAX_STACKS} times. An Eviscerate or Rupture at {APPRENTICE_MAX_STACKS} stacks spends them and '
    f'grants Master of Shadows for {MASTER_DURATION_S} sec: your Shadow damage is increased by {MASTER_DAMAGE_PCT}% '
    f'and the critical strike chance of your Shadow spells by {MASTER_CRIT_PCT}%.'
)

# The key ability goes first in `all_of`. Each clause works alone: the Shadow Strike needs only Sinister Strike (the
# spec's "Needs"); the stacks need a spender too.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MASTER_OF_SHADOWS, name='Master of Shadows', item=ITEM_SCROLL_MASTER_OF_SHADOWS,
        aura=SPELL_MASTER_OF_SHADOWS_AURA, icon=TEXTURE,
        clauses=(
            Clause(SHADOW_STRIKE_TEXT, all_of(SINISTER_STRIKE)),
            Clause(MASTER_TEXT, all_of(SINISTER_STRIKE, any_of(EVISCERATE, RUPTURE))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another (Shadow Strike counts as nothing).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
