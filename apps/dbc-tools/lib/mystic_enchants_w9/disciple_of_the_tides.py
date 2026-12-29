"""
Classless enchants W9, Disciple of the Tides: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Disciple of the Tides
(Restoration Shaman)). The spells are `source/world/mystic_enchants_disciple_of_the_tides.py`, the server side
`src/server/game/Entities/Player/EnchantDiscipleOfTheTides.h` and
`src/server/scripts/Custom/custom_enchant_disciple_of_the_tides.cpp`.

Spells 227940-227959 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_kit import SHAMAN
from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_DISCIPLE_OF_THE_TIDES = 87
SPELL_DISCIPLE_OF_THE_TIDES_AURA = 227940   # the slotted enchant; its proc row sees Tidal Shield's heal
SPELL_BLESSED_WAVES = 227941                # taught: the channel
SPELL_BLESSED_WAVES_BOLT = 227942           # one bolt, with its jumps
SPELL_TIDAL_SHIELD = 227943                 # taught: counts as Lesser Healing Wave 8004
SPELL_TIDAL_SHIELD_ABSORB = 227944          # the absorb it leaves
SPELL_TIDAL_SWELL = 227945                  # the stacks Tidal Shield needs
ITEM_SCROLL_DISCIPLE_OF_THE_TIDES = 79300

# The player spells the enchant names (first ranks).
LESSER_HEALING_WAVE = 8004  # Lesser Healing Wave

# The numbers (mapping section 4; [start] where marked).
WAVES_CHANNEL_S = 2
WAVES_BOLTS = 3                 # at once, after 1 sec and after 2 sec
WAVES_TICK_S = 1
WAVES_COOLDOWN_S = 20           # [start]
WAVES_POTENCY = 40.0            # [start]
WAVES_JUMPS = 2                 # [start]
WAVES_JUMP_LOSS_PCT = 30        # [start]
WAVES_MANA_PCT = 24             # default: Penance's, whose channel it is
SHIELD_PCT = 50                 # [start]
SHIELD_OVERHEAL_PCT = 10        # [start]: when the whole heal was overhealing
SHIELD_DURATION_S = 15          # [start]
SWELL_MAX = 5
SWELL_DURATION_S = 30           # default: the spec names no duration; Transfusion's
RANGE_YARDS = 40                # Lesser Healing Wave's and Penance's on an ally
SPELL_LEVEL = 20                # Lesser Healing Wave's, the potency anchor of both spells

ICON, TEXTURE = 3057, 'Interface\\Icons\\Spell_Shaman_TidalWaves'
ICON_BLESSED_WAVES = 1929       # Spell_Nature_HealingWay
ICON_TIDAL_SHIELD = 2379        # INV_Elemental_Primal_Water
ICON_TIDAL_SWELL = 2833         # INV_Elemental_Mote_Water01

WAVES_TEXT = (
    f'You learn Blessed Waves: a {WAVES_CHANNEL_S} sec channel that sends {WAVES_BOLTS} waves of healing to an ally. '
    f'Each wave jumps to {WAVES_JUMPS} more injured allies, healing {WAVES_JUMP_LOSS_PCT}% less with each jump, and '
    f'grants you a stack of Tidal Swell, up to {SWELL_MAX}. It does not consume Riptide.'
)
SHIELD_TEXT = (
    f'You learn Tidal Shield, which counts as Lesser Healing Wave: it heals an ally and shields it for {SHIELD_PCT}% '
    f'of the heal for {SHIELD_DURATION_S} sec, or for {SHIELD_OVERHEAL_PCT}% if all of the heal was overhealing. It '
    'spends a stack of Tidal Swell, granted by Blessed Waves.'
)

# 1-based, the order of the clauses.
CLAUSE_BLESSED_WAVES, CLAUSE_TIDAL_SHIELD = 1, 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DISCIPLE_OF_THE_TIDES, name='Disciple of the Tides', item=ITEM_SCROLL_DISCIPLE_OF_THE_TIDES,
        aura=SPELL_DISCIPLE_OF_THE_TIDES_AURA, icon=TEXTURE,
        clauses=(
            Clause(WAVES_TEXT, all_of(LESSER_HEALING_WAVE)),
            Clause(SHIELD_TEXT, all_of(LESSER_HEALING_WAVE)),
        ),
    ),
)

# Blessed Waves has no original: it is no Chain Heal, on purpose.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_DISCIPLE_OF_THE_TIDES, SPELL_BLESSED_WAVES, SHAMAN),
    taught_spell(ENCHANT_DISCIPLE_OF_THE_TIDES, SPELL_TIDAL_SHIELD, SHAMAN, original=LESSER_HEALING_WAVE),
)
