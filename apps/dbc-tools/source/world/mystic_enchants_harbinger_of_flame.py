"""
Classless enchants W1, Harbinger of Flame: the spells
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5). Ids, numbers and definitions:
`lib/mystic_enchants_w1/harbinger_of_flame.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_harbinger_of_flame.cpp`.

- 226580: the hidden aura of the slotted enchant, and the proc: a family-0 spell_proc row on every damaging hit
  (melee and ranged attacks, melee, ranged, magic and no-class spells; no periodic ticks), 15%, checked by
  spell_enchant_harbinger_of_flame (the clause, its own fire, the target limit).
- 226581 the ignite: a Fire hit and a 4 sec Fire DoT, hybrid potency (spell power and attack power), one per caster.
- 226582 the visible buff: 5% more Fire damage for 4 sec.
- 226583 the hidden mark on the target, one per caster, 4 sec: while it is on, that target cannot be ignited again by
  that caster.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import harbinger_of_flame as P

TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
ATTR3_DOT_STACKING_RULE = 0x80      # one per caster (census-w1 CENSUS-W1-A section 0)
ATTR3_SUPPRESS_TARGET_PROCS = 0x20000
DEFENSE_MAGIC = 1
SCHOOL_MASK_FIRE = 0x4
IGNITE_TIME_BASIS_MS = 1500         # the hit: an off-GCD payout
DOT_TICKS = P.IGNITE_DOT_DURATION_S // P.IGNITE_DOT_TICK_S
# A tick's potency is at its own 2 sec time basis (and the tooltip counts ticks by it), so the ticks together equal the
# hit's 1.5 sec potency of IGNITE_DOT_POTENCY: 2 ticks of 7.5.
DOT_TICK_POTENCY = P.IGNITE_DOT_POTENCY * IGNITE_TIME_BASIS_MS / (DOT_TICKS * P.IGNITE_DOT_TICK_S * 1000)

PROC_FLAG_DONE_MELEE_AUTO_ATTACK = 0x4
PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x10
PROC_FLAG_DONE_RANGED_AUTO_ATTACK = 0x40
PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS = 0x100
PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG = 0x1000
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_FLAGS = (PROC_FLAG_DONE_MELEE_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS
              | PROC_FLAG_DONE_RANGED_AUTO_ATTACK | PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS
              | PROC_FLAG_DONE_SPELL_NONE_DMG_CLASS_NEG | PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG)
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2

ICON_IGNITE = 937                   # Spell_Fire_Incinerate (Ignite's)
ICON_KINDLE = 33                    # Spell_Fire_SealOfFire (P.TEXTURE)
VISUAL_FIRE_BLAST = 143             # Fire Blast 2136: the burst on the target


def _hybrid(potency: float, **more) -> dict:
    """The same potency of spell power and of attack power, and a base of that one potency, not of their sum."""
    return dict(sp_potency=potency, ap_potency=potency, base_potency=potency,
                implicit_target_a=TARGET_UNIT_TARGET_ENEMY, **more)


ignite_226581 = spell(
    id=P.SPELL_HARBINGER_IGNITE, name='Harbinger of Flame', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.IGNITE_DOT_DURATION_S * 1000,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, potency_kind='direct', time_basis_ms=IGNITE_TIME_BASIS_MS,
               **_hybrid(P.IGNITE_POTENCY)),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, potency_kind='periodic',
               amplitude=P.IGNITE_DOT_TICK_S * 1000, **_hybrid(DOT_TICK_POTENCY)),
    ],
    spell_icon_id=ICON_IGNITE,
    notes='Classless enchants W1, Harbinger of Flame: the ignite, cast by spell_enchant_harbinger_of_flame on the hit '
          f'target. {P.IGNITE_POTENCY:g} potency at once and {P.IGNITE_DOT_POTENCY:g} over '
          f'{P.IGNITE_DOT_DURATION_S} sec [start]. Hybrid potency (the Powder Keg Fuse precedent): the same potency '
          'of spell power and of attack power with a base of one potency, so a caster and a warrior both get an '
          'ignite of that potency. The hit at a 1.5 sec time basis, the ticks at their own 2 sec (2 of 7.5), so '
          'the two ticks total the hit. Family 0, '
          'triggered, and it suppresses caster procs: it never feeds Harbinger or another proc. One DoT per caster.',
    raw_overrides=kit_raw(
        'Ignites the target for {pot1} Fire damage and an additional {pot2.total} Fire damage over $d.',
        '{pot2} Fire damage every $t2 sec.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=ATTR3_DOT_STACKING_RULE | kit.ATTR3_SUPPRESS_CASTER_PROCS,
        DefenseType=DEFENSE_MAGIC, ProcChance=101, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_FIRE_BLAST),
)

kindle_226582 = spell(
    id=P.SPELL_HARBINGER_KINDLE, name='Harbinger of Flame', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_SELF,
    duration_ms=P.KINDLE_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.KINDLE_FIRE_PCT, misc_value=SCHOOL_MASK_FIRE)],
    spell_icon_id=ICON_KINDLE,
    notes='Classless enchants W1, Harbinger of Flame: the visible buff each ignite gives its caster, refreshed by the '
          f'next: {P.KINDLE_FIRE_PCT}% more Fire damage for {P.KINDLE_DURATION_S} sec [start]. Not saved; the '
          'enchant aura\'s removal takes it away.',
    raw_overrides=kit_raw(
        'Increases your Fire damage by $s1%.', 'Fire damage increased by $s1%.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(kindle_226582, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

mark_226583 = spell(
    id=P.SPELL_HARBINGER_MARK, name='Harbinger of Flame', school=School.NORMAL, attributes=kit.ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.TARGET_LIMIT_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=ICON_IGNITE,
    notes='Classless enchants W1, Harbinger of Flame: the hidden mark on an ignited target, one per caster (DoT '
          f'stacking rule), {P.TARGET_LIMIT_S} sec. spell_enchant_harbinger_of_flame does not ignite a target that '
          'holds the caster\'s mark. Physical, so a Fire immunity does not stop it; it goes with the target\'s death '
          'or despawn.',
    raw_overrides=kit_raw(
        'Recently ignited by Harbinger of Flame.', instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=ATTR3_DOT_STACKING_RULE | kit.ATTR3_SUPPRESS_CASTER_PROCS | ATTR3_SUPPRESS_TARGET_PROCS,
        DefenseType=DEFENSE_MAGIC, ProcChance=101),
)

harbinger_of_flame_226580 = kit.enchant_aura(
    P.SPELL_HARBINGER_OF_FLAME_AURA, 'Harbinger of Flame',
    'Your damaging spells and attacks have a $h% chance to ignite the target for '
    f'{pot_text(ignite_226581, variant="avg")} '
    f'Fire damage and {pot_text(ignite_226581, effect=2, variant="total")} more over ${P.SPELL_HARBINGER_IGNITE}d, '
    f'and to raise your Fire damage by ${P.SPELL_HARBINGER_KINDLE}s1% for ${P.SPELL_HARBINGER_KINDLE}d. Once every '
    f'${P.SPELL_HARBINGER_MARK}d per target.',
    icon=ICON_KINDLE, school=School.FIRE, ProcChance=P.PROC_CHANCE_PCT,
    notes='Classless enchants W1, Harbinger of Flame: the slotted enchant aura (hidden, never saved) and the proc. '
          'Family-0 spell_proc row: melee and ranged auto attacks, melee, ranged, no-class and magic damage spells '
          '(no periodic ticks), damage only, hit phase, normal hits, crits and absorbs, 15% (Proc Chance raises it). '
          'Triggered spells do not proc it. spell_enchant_harbinger_of_flame checks the clause, its own spells and '
          'the target\'s mark, then casts the ignite, the mark and the buff; the aura\'s removal takes the buff away.',
)
procs_on(harbinger_of_flame_226580, PROC_FLAGS, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=P.PROC_CHANCE_PCT)
scripted_by(harbinger_of_flame_226580, 'spell_enchant_harbinger_of_flame')
