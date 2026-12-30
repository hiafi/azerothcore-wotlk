"""
Classless enchants W10, Champion of Justice: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Champion of Justice (Retribution
healer)). Ids, numbers and definitions: `lib/mystic_enchants_w10/champion_of_justice.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_champion_of_justice.cpp`.

- 228220: the hidden aura of the slotted enchant. Its removal takes Justice and the bond away.
- 228221: clause 1's hidden aura, on only under Spirit Focus: healing power +50% of attack power.
- 228222 Crusader's Justice (taught, paladin tab Retribution): one button with two halves, as Holy Shock. A dummy on any
  unit, 5 yd for an enemy and 30 yd for an ally, that needs and spends a stack of Justice. No damage class, no family:
  the button is no strike, so it fires no seal and no Crusader Strike talent.
- 228223: its strike (counts as Crusader Strike 35395): Crusader Strike's frame and family bit at 60%, so its talents
  and seals apply. NOT_A_PROC, as Holy Shock's halves: a triggered cast is otherwise refused by most proc rows. EFFECT_2
  carries the mana the button cost.
- 228224: its heal. Family 0: Beacon of Light does not copy it and no paladin talent reads it.
- 228225 Justice: the charges, up to 3, 15 sec, from Crusader Strike's hits.
- 228226 Crusader's Bond: a dummy aura on one ally (LIMIT_N). Family 0, no Beacon id or bit.
- 228227: the bond's heal in the combat log.
- 228228 Divine Justice: the heal over time of Divine Storm.
- 228229: the potency of one of its ticks. Never cast: the script reads its amount.

Bindings beside the stock scripts: Crusader Strike 35395 (grants Justice) and Divine Storm 53385 (Divine Justice).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w10 import champion_of_justice as P

FAMILY_PALADIN = 10
CRUSADER_STRIKE_D1 = 0x8000             # source/classes/paladin/_masks.py CRUSADER_STRIKE
MELEE_WEAPONS = 173555                  # Crusader Strike's EquippedItemSubclass
ATTR0_CRUSADER_STRIKE = 0x00050000      # NOT_SHAPESHIFTED and DO_NOT_SHEATH
ATTR1_CRUSADER_STRIKE = 0x10000200
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
ATTR3_NOT_A_PROC = 0x200
ATTR5_LIMIT_N = 0x20                    # one target per caster
ATTR6_CRUSADER_STRIKE = 0x400
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
DEFENSE_MAGIC, DEFENSE_MELEE = 1, 2
PREVENTION_PACIFY = 2
GCD_CATEGORY, GCD_MS = 133, 1500
TARGET_UNIT_TARGET_ANY = 25
HEAL_LEVEL, DIVINE_STORM_LEVEL = 20, 40     # the potency anchors
VISUAL_CRUSADER_STRIKE, VISUAL_HOLY_SHOCK_HEAL, VISUAL_HAND_OF_SACRIFICE = 8316, 135, 299

champion_of_justice_228220 = kit.enchant_aura(
    P.SPELL_CHAMPION_OF_JUSTICE_AURA, 'Champion of Justice',
    f'With Spirit Focus, your healing power is increased by {P.HEALING_OF_AP_PCT}% of your attack power. Your Divine '
    f'Storm hits heal the {P.DIVINE_JUSTICE_ALLIES} most injured allies near you over {P.DIVINE_JUSTICE_DURATION_S} '
    f'sec. You know Crusader\'s Justice, which spends the Justice your Crusader Strike hits grant.',
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W10, Champion of Justice: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Justice and the bond away (spell_custom_champion_of_justice).',
)
scripted_by(champion_of_justice_228220, 'spell_custom_champion_of_justice')

justice_conversion_228221 = kit.enchant_aura(
    P.SPELL_JUSTICE_CONVERSION, 'Champion of Justice', P.CONVERSION_TEXT, icon=P.ICON, school=School.HOLY,
    effects=[kit.healing_from_attack_power(P.HEALING_OF_AP_PCT)],
    notes='Classless enchants W10, Champion of Justice: clause 1\'s hidden aura, on only while the Hero has Spirit '
          'Focus.',
)

justice_strike_228223 = spell(
    id=P.SPELL_CRUSADERS_JUSTICE_STRIKE, name='Crusader\'s Justice', school=School.NORMAL,
    attributes=ATTR0_CRUSADER_STRIKE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=kit.RANGE_ANY, duration_ms=0,
    effects=[
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.STRIKE_WEAPON_PCT),
               implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
        # The mana to give back, passed by the button.
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_CRUSADERS_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: the strike half of Crusader\'s Justice, cast triggered by the '
          'button\'s script. Counts as Crusader Strike 35395: its frame, family bit and effects 1 and 2 at 60%. '
          'NOT_A_PROC lets seals and talents answer a triggered cast. The button checks range, facing and weapon.',
    raw_overrides=kit_raw(
        'Deals $s2% weapon damage.', instant=True, AttributesEx=ATTR1_CRUSADER_STRIKE,
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx3=ATTR3_NOT_A_PROC,
        AttributesEx6=ATTR6_CRUSADER_STRIKE, DefenseType=DEFENSE_MELEE, PreventionType=PREVENTION_PACIFY,
        EquippedItemClass=2, EquippedItemSubclass=MELEE_WEAPONS, ProcChance=101, SpellClassSet=FAMILY_PALADIN,
        SpellClassMask_2=CRUSADER_STRIKE_D1, SpellLevel=1, BaseLevel=1, SpellVisualID_1=VISUAL_CRUSADER_STRIKE),
)
# Crusader Strike's own scripts: a seal stack, the two-hander capstone, One With The Light.
scripted_by(justice_strike_228223, 'spell_pal_seal_builder')
scripted_by(justice_strike_228223, 'spell_pal_crusader_strike_ret')
scripted_by(justice_strike_228223, 'spell_custom_one_with_the_light_strike')
scripted_by(justice_strike_228223, 'spell_custom_crusaders_justice_strike')

justice_heal_228224 = spell(
    id=P.SPELL_CRUSADERS_JUSTICE_HEAL, name='Crusader\'s Justice', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.ALLY_HEAL_SP_POTENCY, potency_kind='heal',
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_CRUSADERS_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: the heal half of Crusader\'s Justice, cast triggered by the '
          'button\'s script. Family 0, so Beacon of Light does not copy it.',
    raw_overrides=kit_raw('Heals an ally for {pot1}.', instant=True, DefenseType=DEFENSE_MAGIC, ProcChance=101,
                          SpellLevel=HEAL_LEVEL, SpellVisualID_1=VISUAL_HOLY_SHOCK_HEAL),
)

justice_228225 = spell(
    id=P.SPELL_JUSTICE, name='Justice', school=School.HOLY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.JUSTICE_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: the charges Crusader\'s Justice needs (its CasterAuraSpell) '
          'and spends. Up to 3 (CumulativeAura), refreshed by every Crusader Strike hit. Goes with the enchant aura.',
    raw_overrides=kit_raw('Allows a Crusader\'s Justice.',
                          'Crusader\'s Justice can be used. Each use spends a charge.', instant=True,
                          AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
                          CumulativeAura=P.JUSTICE_MAX),
)
custom_attr(justice_228225, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

crusaders_bond_228226 = spell(
    id=P.SPELL_CRUSADERS_BOND, name='Crusader\'s Bond', school=School.HOLY, dispel=DispelType.MAGIC, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    duration_ms=P.BOND_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_CRUSADERS_BOND,
    notes='Classless enchants W10, Champion of Justice: marks the bonded ally, the player included. One per caster '
          '(LIMIT_N); the strike\'s script reads it through the caster\'s single-target auras. Not a Beacon of Light: '
          'family 0, no periodic, no Beacon id.',
    raw_overrides=kit_raw(
        f'Your Crusader\'s Justice strikes heal the bonded ally for {P.BOND_HEAL_PCT}% of their damage.',
        'Healed by the caster\'s Crusader\'s Justice strikes.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, AttributesEx5=ATTR5_LIMIT_N,
        AuraInterruptFlags=AURA_INTERRUPT_CHANGE_MAP, ProcChance=101, SpellVisualID_1=VISUAL_HAND_OF_SACRIFICE),
)
custom_attr(crusaders_bond_228226, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

crusaders_bond_heal_228227 = kit.ally_heal(
    P.SPELL_CRUSADERS_BOND_HEAL, 'Crusader\'s Bond', 'Healed by Crusader\'s Justice.', icon=P.ICON_CRUSADERS_BOND,
    notes='Classless enchants W10, Champion of Justice: the bond\'s heal in the combat log. Never cast (AllyHeal).',
)

divine_justice_amount_228229 = spell(
    id=P.SPELL_DIVINE_JUSTICE_AMOUNT, name='Divine Justice', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY, duration_ms=0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.DIVINE_JUSTICE_SP_POTENCY, potency_kind='heal',
                    implicit_target_a=kit.TARGET_UNIT_TARGET_ALLY)],
    spell_icon_id=P.ICON_DIVINE_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: the potency of one tick of Divine Justice. Never cast: the '
          'script reads its amount and hands three of them to AllyHeal::HealOverTime.',
    raw_overrides=kit_raw('Heals for {pot1}.', instant=True, DefenseType=DEFENSE_MAGIC, ProcChance=101,
                          SpellLevel=DIVINE_STORM_LEVEL),
)

divine_justice_228228 = kit.ally_hot(
    P.SPELL_DIVINE_JUSTICE, 'Divine Justice',
    'Heals for ' + pot_text(divine_justice_amount_228229) + f' every {P.DIVINE_JUSTICE_TICK_S} sec for $d.',
    duration_ms=P.DIVINE_JUSTICE_DURATION_S * 1000, tick_ms=P.DIVINE_JUSTICE_TICK_S * 1000,
    aura_text=f'Healed every {P.DIVINE_JUSTICE_TICK_S} sec.', icon=P.ICON_DIVINE_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: Divine Storm\'s heal over time (AllyHeal::HealOverTime, '
          'Replace: a new one overwrites the running one).',
)

crusaders_justice_228222 = spell(
    id=P.SPELL_CRUSADERS_JUSTICE, name='Crusader\'s Justice', school=School.HOLY, attributes=ATTR0_CRUSADER_STRIKE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.MANA_COST_PCT,
    range_yards=(float(P.STRIKE_RANGE), float(P.ALLY_RANGE)), duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=P.ICON_CRUSADERS_JUSTICE,
    notes='Classless enchants W10, Champion of Justice: taught while the enchant is on. Holy Shock\'s shape: a dummy '
          'on any unit, from which spell_custom_crusaders_justice casts the strike or the heal and the bond. '
          'DefenseType none and family 0, so the button itself is no strike. The script asks for the clause, and for melee '
          'range, facing and a melee weapon against an enemy, before any cost.',
    raw_overrides=kit_raw(
        f'Strikes an enemy in melee range for ${P.SPELL_CRUSADERS_JUSTICE_STRIKE}s2% weapon damage. If it hits, it '
        f'heals your bonded ally within {P.BOND_HEAL_RANGE} yards for {P.BOND_HEAL_PCT}% of the damage dealt and '
        'returns its mana cost. Requires a melee weapon. Counts as Crusader Strike.\n\nOn an ally, it heals for '
        + pot_text(justice_heal_228224) + f' instead and makes them your bonded ally for {P.BOND_DURATION_S} sec. You '
        'can have one bonded ally, and it can be you.\n\nSpends a charge of Justice, granted by your Crusader Strike '
        'hits.',
        instant=True, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS | kit.ATTR3_SUPPRESS_TARGET_PROCS,
        CasterAuraSpell=P.SPELL_JUSTICE, PreventionType=PREVENTION_PACIFY, ProcChance=101,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(crusaders_justice_228222, 'spell_custom_crusaders_justice')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, P.LINE_PALADIN_RETRIBUTION)

# Bindings beside the stock scripts.
scripted_by(P.CRUSADER_STRIKE, 'spell_custom_champion_of_justice_builder')
scripted_by(P.DIVINE_STORM, 'spell_custom_champion_of_justice_divine_storm')
