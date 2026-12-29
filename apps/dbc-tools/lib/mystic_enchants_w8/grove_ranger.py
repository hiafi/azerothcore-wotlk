"""
Classless enchants W8, Grove Ranger: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Grove Ranger (Hunter x
Restoration Druid)). The spells are `source/world/mystic_enchants_grove_ranger.py`, the server side
`src/server/game/Entities/Player/EnchantGroveRanger.h` and
`src/server/scripts/Custom/custom_enchant_grove_ranger.cpp`.

Spells 227840-227859 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import SPIRIT_FOCUS, AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_GROVE_RANGER = 82
SPELL_GROVE_RANGER_AURA = 227840
SPELL_RANGED_POWER = 227841         # clause 1's aura: ranged attack power from Agility
SPELL_HEALING_POWER = 227842        # clause 2's aura: healing power from Agility, on with Spirit Focus
SPELL_BLOOMING_SHOT = 227843        # taught: the shot and its damage
SPELL_BLOOMING_SHOT_HEAL = 227844   # its heal, cast by its script where it lands
SPELL_MEDICINAL_STING = 227845      # taught: the damage over time
SPELL_MEDICINAL_STING_HEAL = 227846     # names the sting's heal in the combat log, never cast
SPELL_GROVE_MEDICINE = 227847       # the heal over time the sting's ticks give
ITEM_SCROLL_GROVE_RANGER = 79295

HUNTER = 3                          # the class tab of both shots
LINE_HUNTER_MARKSMANSHIP = 163      # write_class_advancement.SPEC_SKILL_LINES: talent tab 363

# The player spells the enchant names (first ranks).
HEALING_TOUCH = 5185  # Healing Touch
REGROWTH = 8936  # Regrowth

# The numbers ([start]: TANK-HEALER-MAPPING section 4). STING_HEAL_PCT, GROVE_MEDICINE_PCT and BLOOMING_BONUS_PCT are
# the enchant aura's EFFECT_0 to EFFECT_2.
RANGED_POWER_PCT = 10               # percent of Agility
HEALING_POWER_PCT = 50              # percent of Agility
BLOOMING_AP_POTENCY = 30            # percent of ranged attack power
BLOOMING_SP_POTENCY = 40            # percent of spell power
BLOOMING_BONUS_PCT = 30
BLOOMING_BONUS_AFTER_S = 5          # seconds since the last Blooming Shot
BLOOMING_RADIUS_YARDS = 8
BLOOMING_COOLDOWN_MS = 10000
STING_AP_POTENCY = 10               # percent of ranged attack power per tick
STING_DURATION_MS = 15000
STING_TICK_MS = 3000
STING_HEAL_PCT = 30                 # percent of a tick each ally is healed for
STING_ALLIES = 5
STING_RANGE_YARDS = 15              # EnchantAllyHeal.h RANGE_NEAR_TARGET
GROVE_MEDICINE_PCT = 10             # percent of a tick, each second
GROVE_MEDICINE_DURATION_MS = 6000
SHOT_RANGE_YARDS = 35
BLOOMING_MANA_PCT = 9               # Multi-Shot's (default)
STING_MANA_PCT = 9                  # Serpent Sting's (default)
BLOOMING_SPELL_LEVEL = 6            # Arcane Shot's
STING_SPELL_LEVEL = 4               # Serpent Sting's

ICON, TEXTURE = 2249, 'Interface\\Icons\\Ability_Druid_EmpoweredRejuvination'
ICON_BLOOMING_SHOT = 1626           # INV_Misc_Flower_01
ICON_MEDICINAL_STING = 1630         # Ability_PoisonArrow
ICON_GROVE_MEDICINE = 10

WEAPONS = 'a bow, gun or crossbow'


def bonus_text(percent: str) -> str:
    return f'both {percent}% stronger if {BLOOMING_BONUS_AFTER_S} sec have passed since your last one'


def sting_text(heal: str, medicine: str) -> str:
    return (f'each tick heals up to {STING_ALLIES} injured allies within {STING_RANGE_YARDS} yards of the enemy for '
            f'{heal}% of the damage and gives them Grove Medicine, which heals for {medicine}% of the damage every '
            f'second for {GROVE_MEDICINE_DURATION_MS // 1000} sec')


# Every clause works alone and needs Healing Touch or Regrowth. The healing power's definition names only Spirit Focus:
# a clause aura that follows a stat focus can need nothing else (mystic_enchants_types.Clause.aura). Its script asks for
# the druid heal, and its text says so.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_GROVE_RANGER, name='Grove Ranger', item=ITEM_SCROLL_GROVE_RANGER,
        aura=SPELL_GROVE_RANGER_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Your ranged attack power is increased by {RANGED_POWER_PCT}% of your Agility.',
                   all_of(any_of(HEALING_TOUCH, REGROWTH)), aura=SPELL_RANGED_POWER),
            Clause(f'Your healing power is increased by {HEALING_POWER_PCT}% of your Agility. Also needs '
                   f'Healing Touch or Regrowth.',
                   all_of(SPIRIT_FOCUS), aura=SPELL_HEALING_POWER),
            Clause(f'Teaches you Blooming Shot: damages enemies and heals allies within {BLOOMING_RADIUS_YARDS} yards '
                   f'of a spot you choose, {bonus_text(str(BLOOMING_BONUS_PCT))}. Can be cast while moving.',
                   all_of(any_of(HEALING_TOUCH, REGROWTH))),
            Clause(f'Teaches you Medicinal Sting: Nature damage over time on one enemy; '
                   f'{sting_text(str(STING_HEAL_PCT), str(GROVE_MEDICINE_PCT))}.',
                   all_of(any_of(HEALING_TOUCH, REGROWTH))),
        ),
    ),
)

# Neither counts as a hunter spell that exists: Medicinal Sting is no Serpent Sting.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_GROVE_RANGER, SPELL_BLOOMING_SHOT, HUNTER),
    taught_spell(ENCHANT_GROVE_RANGER, SPELL_MEDICINAL_STING, HUNTER),
)
