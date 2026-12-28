"""
Classless enchants W5, Beast and Blade: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Beast and Blade). Ids, numbers and definitions: `lib/mystic_enchants_w5/beast_and_blade.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_beast_and_blade.cpp`.

- 227290: the hidden aura of the slotted enchant. Its removal takes Plan of Attack and Double Team off the player and
  Blade Beast off the player's pet (spell_custom_beast_and_blade_enchant).
- 227291 Blade Beast: the pet's visible buff (clause 1), 5 stacks, 10 sec: +4% damage done and -2% damage taken per
  stack [start] (all schools; the core multiplies each amount by the stacks). Put on the player's hunter pet by the
  player (AddAura) at each combo point builder cast. Never saved, so a dismissed pet comes back without it.
- 227292 Plan of Attack: the player's visible stacks (clause 2), 3, 60 sec (default). A finisher rolls 20% per point
  spent for one. EFFECT_0 holds Double Team's percent per stack, for the tooltip.
- 227293 Double Team: the player's visible buff (clause 2), 5 sec, its stacks are the Plan of Attack stacks an Ambush
  spent. 15% more pet special attack damage per stack [start] (C++, the W5 pet special hook's modifyDamage).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w5 import beast_and_blade as P

ALL_SCHOOLS = 127


def _buff(spell_id, name, duration_s, stacks, icon, effects, desc, aura_desc, notes, school=School.NORMAL):
    """A visible, never saved buff (the W4 Titanic Momentum shape)."""
    row = spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_s * 1000, effects=effects, spell_icon_id=icon,
        notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, CumulativeAura=stacks, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
    )
    custom_attr(row, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return row


blade_beast_227291 = _buff(
    P.SPELL_BLADE_BEAST, 'Blade Beast', P.BLADE_BEAST_DURATION_S, P.BLADE_BEAST_MAX_STACKS, P.ICON_BLADE_BEAST,
    [kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.BLADE_BEAST_DAMAGE_PCT, misc_value=ALL_SCHOOLS),
     kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, -P.BLADE_BEAST_TAKEN_PCT, misc_value=ALL_SCHOOLS)],
    'Increases damage done by $s1% and reduces damage taken by $s2% per stack.',
    'Damage done increased by $s1% and damage taken reduced by $s2%. Special attacks give the owner '
    f'{P.ENERGY_PER_SPECIAL} energy.',
    'Classless enchants W5, Beast and Blade: the pet\'s stacks (clause 1). The player adds one to its hunter pet '
    '(AddAura, the player is the caster) at each combo point builder cast, also at 5 points; 5 stacks, 10 sec '
    '[start]. MOD_DAMAGE_PERCENT_DONE +4 and MOD_DAMAGE_PERCENT_TAKEN -2, all schools, per stack (the core multiplies '
    'by the stacks). While it is on the pet, each pet special attack cast gives the owner 5 energy (C++). Never saved: '
    'a dismissed or dead pet loses it; the enchant aura\'s removal takes it off the current pet.',
)

plan_of_attack_227292 = _buff(
    P.SPELL_PLAN_OF_ATTACK, 'Plan of Attack', P.PLAN_OF_ATTACK_DURATION_S, P.PLAN_OF_ATTACK_MAX_STACKS,
    P.ICON_PLAN_OF_ATTACK, [kit.self_aura(AuraType.DUMMY, P.DOUBLE_TEAM_PCT_PER_STACK)],
    'Your next Ambush grants Double Team: your pet\'s special attacks deal $s1% more damage per stack for '
    f'{P.DOUBLE_TEAM_DURATION_S} sec.',
    'Your next Ambush grants Double Team: your pet\'s special attacks deal $s1% more damage per stack for '
    f'{P.DOUBLE_TEAM_DURATION_S} sec.',
    'Classless enchants W5, Beast and Blade: the player\'s stacks (clause 2). A finisher that spends N combo points '
    'rolls 20% x N (Proc Chance applies) for one; 3 stacks, 60 sec (default). An Ambush cast spends them all for '
    'Double Team 227293. A DUMMY: EFFECT_0 is Double Team\'s percent per stack, for the tooltip. Never saved, gone on '
    'death and with the enchant aura.',
)

double_team_227293 = _buff(
    P.SPELL_DOUBLE_TEAM, 'Double Team', P.DOUBLE_TEAM_DURATION_S, P.PLAN_OF_ATTACK_MAX_STACKS, P.ICON_DOUBLE_TEAM,
    [kit.self_aura(AuraType.DUMMY, P.DOUBLE_TEAM_PCT_PER_STACK)],
    'Your pet\'s special attacks deal $s1% more damage.',
    'Your pet\'s special attacks deal $s1% more damage.',
    'Classless enchants W5, Beast and Blade: the player\'s buff (clause 2), 5 sec [start]. An Ambush cast with Plan of '
    'Attack grants it fresh (the old one removed first) with one stack per Plan of Attack stack spent. The C++ (the '
    'W5 pet special hook\'s modifyDamage) raises each pet special attack hit by 15% per stack. A DUMMY: EFFECT_0\'s '
    'amount (15 per stack, multiplied by the core) is for the tooltip. Never saved, gone on death and with the '
    'enchant aura.',
)

beast_and_blade_227290 = kit.enchant_aura(
    P.SPELL_BEAST_AND_BLADE_AURA, 'Beast and Blade',
    'Your combo point builders give your pet Blade Beast, stacking up to 5 times: each stack increases its damage '
    'done by 4% and reduces its damage taken by 2%. While your pet has Blade Beast, its special attacks give you 5 '
    'energy. Your finishing moves have a 20% chance per combo point spent to give you Plan of Attack, up to 3; Ambush '
    'spends them for Double Team: your pet\'s special attacks deal 15% more damage per stack spent for 5 sec.',
    icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes='Classless enchants W5, Beast and Blade: the slotted enchant aura (hidden, never saved). Its removal takes '
          'Plan of Attack and Double Team off the player and Blade Beast off the player\'s pet '
          '(spell_custom_beast_and_blade_enchant).',
)
scripted_by(beast_and_blade_227290, 'spell_custom_beast_and_blade_enchant')
