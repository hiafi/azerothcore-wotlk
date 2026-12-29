"""
Classless enchants W8, Dark Surgeon: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Dark Surgeon (Assassination x
Holy Priest)). Ids, numbers and definitions: `lib/mystic_enchants_w8/dark_surgeon.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_dark_surgeon.cpp`.

- 227860: the hidden aura of the slotted enchant. Its `spell_proc` row is Mutilate's landed hands (Titanic Mutilate's
  strike too).
- 227861: clause 1's hidden aura, on only under Spirit Focus. Losing it takes the Dark Surgeon buff off at once.
- 227862 Dark Surgeon: 20 sec, healing power +25% of attack power.
- 227863 Dark Transfusion (taught, priest tab Holy, counts as Holy Nova 15237): Holy Nova's damage half, its frame and
  family bit, so its talents apply. Needs a stack of Transfusion (CasterAuraSpell) and spends one in its script: a
  `spell_proc` spend on the shared family bit would let Holy Nova spend one.
- 227864: its heal half (counts as 23455), cast by the button's script on the 6 most injured allies.
- 227865 Transfusion: the stacks, up to 3, 30 sec.
- 227866 Transfusion Recharge: 8 sec, visible; no new stack while it is up.

Both halves keep Holy Nova's ShapeshiftExclude (Shadowform) and its zero `spell_threat` rows.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, procs_on, scripted_by, spell, spell_threat
from lib.mystic_enchants_w8 import dark_surgeon as P

FAMILY_PRIEST = 6
HOLY_NOVA_DAMAGE_D0 = 0x00400000    # source/classes/priest/_masks.py HOLY_NOVA_DMG
HOLY_NOVA_HEAL_D0 = 0x08000000      # HOLY_NOVA_HEAL
SHADOWFORM = 0x08000000             # ShapeshiftExclude: form 28
TARGET_SRC_CASTER = 22
TARGET_UNIT_SRC_AREA_ENEMY = 15
TARGET_UNIT_SRC_AREA_ALLY = 30
ATTR0_NOT_SHAPESHIFTED = 0x00010000
ATTR1_HOLY_NOVA = 0x88              # NO_REDIRECTION and NO_REFLECTION
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
DEFENSE_MAGIC, PREVENTION_SILENCE = 1, 1
GCD_CATEGORY, GCD_MS = 133, 1500
SPELL_LEVEL = 20                    # both halves', the potency anchor
VISUAL_HOLY_NOVA, VISUAL_HOLY_NOVA_HEAL = 3643, 6882

FAMILY_ROGUE = 8
MUTILATE_HANDS_D2 = 0x00100000      # 203827, 203828 and Titanic Mutilate's strike 227172, nothing else
PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x10
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2  # the hands are triggered casts

_HOLY_NOVA_FRAME = dict(
    BaseLevel=SPELL_LEVEL, SpellLevel=SPELL_LEVEL, DefenseType=DEFENSE_MAGIC, PreventionType=PREVENTION_SILENCE,
    ProcChance=101, RangeIndex=1, ShapeshiftExclude=SHADOWFORM, SpellClassSet=FAMILY_PRIEST,
)


def _buff(spell_id: int, name: str, effect: Effect, duration_s: int, icon: int, desc: str, aura_desc: str, notes: str,
          *, attributes: int = 0, **raw):
    """A visible buff on the player, never saved."""
    buff = spell(
        id=spell_id, name=name, school=School.SHADOW, attributes=attributes, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_s * 1000,
        effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **raw),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


dark_surgeon_buff_227862 = _buff(
    P.SPELL_DARK_SURGEON_BUFF, 'Dark Surgeon', kit.healing_from_attack_power(P.BUFF_HEALING_OF_AP_PCT),
    P.BUFF_DURATION_S, P.ICON,
    'Increases your healing power by $s1% of your attack power for $d.',
    'Healing power increased by $s1% of your attack power.',
    'Classless enchants W8, Dark Surgeon: granted and refreshed by each landed Mutilate hand while clause 1 is active '
    '(Spirit Focus). Goes with the enchant aura and with the clause aura 227861.',
)

dark_transfusion_heal_227864 = spell(
    id=P.SPELL_DARK_TRANSFUSION_HEAL, name='Dark Transfusion', school=School.HOLY, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=0.0,
    effects=[Effect(type=EffectType.HEAL, sp_potency=P.HEAL_SP_POTENCY, potency_kind='heal',
                    implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ALLY,
                    radius_yards=float(P.HEAL_RADIUS))],
    spell_icon_id=P.ICON_DARK_TRANSFUSION,
    notes='Classless enchants W8, Dark Surgeon: Dark Transfusion\'s heal, cast triggered by the button\'s script. '
          'Counts as Holy Nova\'s heal 23455: its frame and family bit, so its talents apply. '
          'spell_custom_dark_transfusion_heal keeps the 6 most injured allies.',
    raw_overrides=kit_raw(
        f'Heals the {P.HEAL_ALLIES} most injured allies within $a1 yards of you for {{pot1}}.', instant=True,
        SpellClassMask_1=HOLY_NOVA_HEAL_D0, SpellVisualID_1=VISUAL_HOLY_NOVA_HEAL, **_HOLY_NOVA_FRAME),
)
spell_threat(dark_transfusion_heal_227864, flat_mod=0, pct_mod=0.0)
scripted_by(dark_transfusion_heal_227864, 'spell_custom_dark_transfusion_heal')

dark_transfusion_227863 = spell(
    id=P.SPELL_DARK_TRANSFUSION, name='Dark Transfusion', school=School.HOLY, attributes=ATTR0_NOT_SHAPESHIFTED,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.MANA_COST_PCT, range_yards=0.0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.DAMAGE_SP_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_SRC_CASTER, implicit_target_b=TARGET_UNIT_SRC_AREA_ENEMY,
                    radius_yards=float(P.DAMAGE_RADIUS))],
    spell_icon_id=P.ICON_DARK_TRANSFUSION,
    notes='Classless enchants W8, Dark Surgeon: taught while the enchant is on; cast only while clause 2 is usable and '
          'a stack of Transfusion is up (CasterAuraSpell). Holy Nova 15237 (counts as it) with its own numbers: same '
          'frame, cost and family bit, less its spell category 431, which does nothing. '
          'spell_custom_dark_transfusion spends the stack at the cast, then casts the heal 227864 and grants the '
          'energy and the combo point.',
    raw_overrides=kit_raw(
        'Deals {pot1} Holy damage to all enemies within $a1 yards of you and heals the '
        f'{P.HEAL_ALLIES} most injured allies within ${P.SPELL_DARK_TRANSFUSION_HEAL}a1 yards for '
        + pot_text(dark_transfusion_heal_227864) + f'. Grants {P.ENERGY} energy, and 1 combo point if an enemy is '
        f'within {P.COMBO_POINT_RANGE} yards. Causes no threat. Cannot be used in Shadowform.\n\nSpends a stack of '
        'Transfusion, granted by your Mutilate hits.\n\nCounts as Holy Nova.',
        instant=True, AttributesEx=ATTR1_HOLY_NOVA, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        CasterAuraSpell=P.SPELL_TRANSFUSION, InterruptFlags=8, SpellClassMask_1=HOLY_NOVA_DAMAGE_D0,
        SpellVisualID_1=VISUAL_HOLY_NOVA, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS,
        **_HOLY_NOVA_FRAME),
)
spell_threat(dark_transfusion_227863, flat_mod=0, pct_mod=0.0)
scripted_by(dark_transfusion_227863, 'spell_custom_dark_transfusion')

transfusion_227865 = _buff(
    P.SPELL_TRANSFUSION, 'Transfusion', kit.self_aura(AuraType.DUMMY, 0), P.TRANSFUSION_DURATION_S,
    P.ICON_TRANSFUSION, 'Allows a Dark Transfusion.',
    'Dark Transfusion can be used. Each one spends a stack.',
    'Classless enchants W8, Dark Surgeon: the stacks Dark Transfusion needs (its CasterAuraSpell) and spends. Up to 3 '
    '(CumulativeAura), refreshed by every Mutilate hit. Goes with the enchant aura.',
    CumulativeAura=P.TRANSFUSION_MAX,
)

transfusion_timer_227866 = _buff(
    P.SPELL_TRANSFUSION_TIMER, 'Transfusion Recharge', kit.self_aura(AuraType.DUMMY, 0), P.TRANSFUSION_INTERVAL_S,
    P.ICON_TRANSFUSION_TIMER, 'Your Mutilate hits grant no new stack of Transfusion for $d.',
    'Your Mutilate hits grant no new stack of Transfusion.',
    'Classless enchants W8, Dark Surgeon: starts with each new stack of Transfusion; no other is granted while it is '
    'up (so one press of Mutilate grants one). Cannot be cancelled. Goes with the enchant aura.',
    attributes=kit.ATTR0_NO_AURA_CANCEL,
)

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_PRIEST_HOLY)

dark_surgeon_focus_227861 = kit.enchant_aura(
    P.SPELL_DARK_SURGEON_FOCUS, 'Dark Surgeon', P.BUFF_TEXT, icon=P.ICON,
    notes='Classless enchants W8, Dark Surgeon: clause 1\'s hidden aura, on only while the Hero has Spirit Focus. Its '
          'removal takes the Dark Surgeon buff off (spell_custom_dark_surgeon_focus).',
)
scripted_by(dark_surgeon_focus_227861, 'spell_custom_dark_surgeon_focus')

dark_surgeon_227860 = kit.enchant_aura(
    P.SPELL_DARK_SURGEON_AURA, 'Dark Surgeon',
    f'With Spirit Focus, your Mutilate hits increase your healing power by {P.BUFF_HEALING_OF_AP_PCT}% of your attack '
    f'power for {P.BUFF_DURATION_S} sec. ' + P.TRANSFUSION_TEXT,
    icon=P.ICON,
    notes='Classless enchants W8, Dark Surgeon: the slotted enchant aura (hidden, never saved). Its spell_proc row is '
          'Mutilate\'s landed hands; spell_custom_dark_surgeon grants the buff (clause 1) and Transfusion (clause 2). '
          'Its removal takes the buff, the stacks and the recharge away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, ProcChance=100,
)
# hit_mask 0: a normal, critical or fully absorbed hit, never a miss, dodge or parry.
procs_on(dark_surgeon_227860, proc_flags=PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, family_name=FAMILY_ROGUE,
         family_mask=(0, 0, MUTILATE_HANDS_D2), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(dark_surgeon_227860, 'spell_custom_dark_surgeon')
