"""
Classless enchants W1, Frost Bomb: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). The spells are
`source/world/mystic_enchants_frost_bomb.py`, the server side `src/server/game/Entities/Player/EnchantFrostBomb.h` and
`src/server/scripts/Custom/custom_enchant_frost_bomb.cpp`.

Spells 226540-226559 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_FROST_BOMB = 18
SPELL_FROST_BOMB_AURA = 226540      # the slotted enchant
SPELL_FROST_BOMB = 226541           # taught: the bomb on the target. EFFECT_0 counts the Water Elemental cuts it made
SPELL_FROST_BOMB_WAVE = 226542      # the wave Frostbolt, Cone of Cold and Deep Freeze send from the bomb's target
SPELL_FROST_BOMB_BLAST = 226543     # the end blast. EFFECT_1 carries the Water Elemental cuts the bomb has left
SPELL_FROST_BOMB_HASTE = 226544     # the visible haste buff
ITEM_SCROLL_FROST_BOMB = 79216

# The player spells the enchant names (one rank each in this fork).
FROSTBOLT = 116
CONE_OF_COLD = 120
DEEP_FREEZE = 44572
SUMMON_WATER_ELEMENTAL = 31687
WAVE_SPELLS = (FROSTBOLT, CONE_OF_COLD, DEEP_FREEZE)
MAGE = 8

# The numbers (CASTER-MAPPING section 5 and the orchestrator's rulings; [start]).
BOMB_DURATION_S = 6
BOMB_COOLDOWN_S = 10
BOMB_MANA_PCT = 12                  # of base mana
BOMB_RANGE_YARDS = 40.0
WAVE_POTENCY = 25.0                 # [start]
WAVE_RADIUS = 8.0
BLAST_POTENCY = 100.0               # [start]
BLAST_RADIUS = 10.0
HASTE_PCT_PER_STACK = 1
HASTE_MAX_STACKS = 10
HASTE_DURATION_S = 15
WATER_ELEMENTAL_CUT_S = 1           # per enemy hit
WATER_ELEMENTAL_CUT_MAX_S = 10      # per bomb

# SpellIcon.dbc id and its texture path: Spell_Frost_ChillingBlast, the icon of Sindragosa's Frost Bomb 69845. Not
# icon 186 (Ice Lance's triple damage is keyed on it).
ICON_FROST_BOMB, TEXTURE_FROST_BOMB = 187, 'Interface\\Icons\\Spell_Frost_ChillingBlast'

BOMB_TEXT = (
    f'Teaches you Frost Bomb: an instant bomb on the enemy for {BOMB_DURATION_S} sec, {BOMB_COOLDOWN_S} sec '
    'cooldown. When it expires, is dispelled, is replaced by your next Frost Bomb or the target dies, it explodes for '
    f'Frost damage to enemies within {BLAST_RADIUS:g} yards.'
)
WAVE_TEXT = (
    'Your Frostbolt, Cone of Cold and Deep Freeze hitting your Frost Bomb\'s target send a wave of Frost damage to '
    f'enemies within {WAVE_RADIUS:g} yards of it. Deep Freeze does so even when the target is immune to its stun.'
)
HASTE_TEXT = (
    f'Each enemy hit by a Frost Bomb wave or explosion gives you {HASTE_PCT_PER_STACK}% haste for '
    f'{HASTE_DURATION_S} sec, stacking up to {HASTE_MAX_STACKS} times.'
)
WATER_ELEMENTAL_TEXT = (
    'Each enemy hit by a Frost Bomb wave or explosion cuts the cooldown of your Summon Water Elemental by '
    f'{WATER_ELEMENTAL_CUT_S} sec, up to {WATER_ELEMENTAL_CUT_MAX_S} sec per bomb.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FROST_BOMB, name='Frost Bomb', item=ITEM_SCROLL_FROST_BOMB,
        aura=SPELL_FROST_BOMB_AURA, icon=TEXTURE_FROST_BOMB,
        clauses=(
            Clause(BOMB_TEXT),
            Clause(WAVE_TEXT, all_of(any_of(*WAVE_SPELLS))),
            Clause(HASTE_TEXT),
            Clause(WATER_ELEMENTAL_TEXT, all_of(SUMMON_WATER_ELEMENTAL)),
        ),
    ),
)

# Frost Bomb is a new spell: it counts as no other.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_FROST_BOMB, SPELL_FROST_BOMB, MAGE),
)
