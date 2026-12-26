"""
Classless enchants W3, Holy Ascension: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Holy Ascension). The spells are
`source/world/mystic_enchants_holy_ascension.py`, the server side
`src/server/game/Entities/Player/EnchantHolyAscension.h` and
`src/server/scripts/Custom/custom_enchant_holy_ascension.cpp`.

Spells 226820-226839 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_HOLY_ASCENSION = 43
SPELL_HOLY_ASCENSION_AURA = 226820      # the slotted enchant; its proc row is every finished Holy spell cast
SPELL_HOLY_ASCENSION_BUFF = 226821      # the visible buff: an Exorcism half and a Holy Shock half
SPELL_ASCENDED_WAVE = 226822            # the Exorcism half's Holy wave
SPELL_LIGHT_OF_THE_ASCENDED = 226823    # clause 3: the next Smite deals more
ITEM_SCROLL_HOLY_ASCENSION = 79230

# The player spells the enchant names (first ranks).
HOLY_FIRE = 14914               # Holy Fire
EXORCISM = 879                  # Exorcism
HOLY_SHOCK = 20473              # Holy Shock (Holy row 4); its damage is 25912, its heal 25914
SMITE = 585                     # Smite

# Stock spells the scripts hook.
HOLY_SHOCK_DAMAGE = 25912

# The numbers (CASTER-MAPPING section 4; [start] where marked).
DURATION_S = 15
EXORCISM_BONUS_PCT = 30
WAVE_PCT = 50                   # of the Exorcism's hit (with the 30%, before its crit)
WAVE_TARGETS = 5                # other enemies near the Exorcism's target
WAVE_RADIUS = 8                 # default: the spec names no radius
HOLY_SHOCK_CRIT_PCT = 100       # [start] the damaging Holy Shock only (STAGE-W3)
LIGHT_BONUS_PCT = 40            # [start]
LIGHT_DURATION_S = 15           # default: the spec names no duration

# Exorcism 879's potency (a hybrid): the wave's own potency, only its fallback and tooltip number, is half of it.
EXORCISM_SP_POTENCY = 55.7019
EXORCISM_AP_POTENCY = 55.7019
SPELL_LEVEL_EXORCISM = 20

# SpellIcon.dbc ids and texture paths (stock icons).
ICON, TEXTURE = 2173, 'Interface\\Icons\\Spell_Holy_PurifyingPower'
ICON_EXORCISM = 292             # Spell_Holy_Excorcism, Exorcism's own
ICON_LIGHT = 2141               # Spell_Holy_LightsGrace

EXORCISM_TEXT = (
    f'Your Holy Fire grants Holy Ascension for {DURATION_S} sec: your next Exorcism deals {EXORCISM_BONUS_PCT}% more '
    f'damage and sends a Holy wave for {WAVE_PCT}% of its damage to up to {WAVE_TARGETS} other enemies within '
    f'{WAVE_RADIUS} yards of its target. Holy Fire cannot be cast in Shadowform.'
)
HOLY_SHOCK_TEXT = (
    'Holy Ascension also makes your next Holy Shock on an enemy a critical strike.'
)
LIGHT_TEXT = (
    f'Each part of Holy Ascension you spend grants Light of the Ascended for {LIGHT_DURATION_S} sec: your next Smite '
    f'deals {LIGHT_BONUS_PCT}% more damage.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOLY_ASCENSION, name='Holy Ascension', item=ITEM_SCROLL_HOLY_ASCENSION,
        aura=SPELL_HOLY_ASCENSION_AURA, icon=TEXTURE,
        clauses=(
            Clause(EXORCISM_TEXT, all_of(HOLY_FIRE, EXORCISM)),
            Clause(HOLY_SHOCK_TEXT, all_of(HOLY_FIRE, HOLY_SHOCK)),
            # Light comes only from a part the first two clauses spend, so it needs one of them too.
            Clause(LIGHT_TEXT, all_of(SMITE, HOLY_FIRE, any_of(EXORCISM, HOLY_SHOCK))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
