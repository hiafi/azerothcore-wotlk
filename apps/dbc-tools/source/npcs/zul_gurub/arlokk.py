"""
Zul'Gurub build WP-D5: High Priestess Arlokk (14515), The Marked and the Unseen (.agents/plans/zul-gurub-build/
zul-gurub-build.HANDOFF.md s3.7.5, s3.5 rules 1-40, s7 #8 A, #18 A, Df-13, Df-26; build spec
docs/dungeons/zul-gurub-rework.md "## High Priestess Arlokk", AR1-AR12 and AR18). WP-D5 owns this file: its spells are
kSpellsArlokk 215800-215869 of modules/mod-dungeon-bosses src/ZulGurub/ZulGurubRework.h (ArlokkLogic.h names the same
ids at the same offsets and holds every number; lib/test_zul_gurub_arlokk.py pins both sides), its creatures
301445-301447 (D5H takes 301452-301456). Her texts, the floor gong 301425 (template and spawn, s7 #18 A), the stock
gong's ScriptName and the prowler's walking chase are the D5 rev (data/sql/updates/pending_db_world/
rev_arlokk_zul_gurub.sql).

- 14515 High Priestess Arlokk: bound here to boss_arlokk_rework, SmartAI off (S0's boss_columns). Health comes from the
  raid frame (per player x the held count), so HealthModifier stays stock; immunities stay stock (Df-12). Her troll
  form is the minted copy of CDI 15218 with its own model info 0.43 / 2.1 (Df-26: CDI 90929, _visuals DISPLAY_ARLOKK);
  the copy reaches her heroic template through the run's side-table copy.
- 301445 Zulian Prowler: the stock prowler 15101's look, level and melee (DamageModifier 2.25, BaseAttackTime 1600) on a
  script of its own (npc_zg_arlokk_prowler: no threat list, it walks to the Mark; 8,000 flat, set by script). The
  stock 15101 and its stock script stay as they are.
- 301446 Shadow of Arlokk: the heroic clone (AR10), the panther in shadow (CDI 90926, alpha 128); never attacked.
- 301447 Shadow Burst: a dead prowler's burst (AR12), a passive helper on the invisible stalker skin wearing a look.

Spells. Her percent hits are the kit's generic spells (spell_dungeon_refflat_damage / _periodic: the percent in
hundredths in the effect's value, the heroic one in EffectMiscValueB); the Ravage's split is a custom value the boss
sets; registry hits (the Leap, the Burst) are copies of the mod-boss-mechanics resolve spell; every damage spell ignores
the caster's modifiers and cannot be redirected or reflected (rule 2), and the Physical ones ignore armor
(SPELL_ATTR0_CU_IGNORE_ARMOR, the Scarlet Monastery Ironspine precedent: the percent is exact on cloth and plate). Kept
stock spells the spec rescales are copies here (rule 22, Df-13): the Mark, the transform, Ravage, Gouge. Shadow Word:
Pain 24212 is used as it is (the spec keeps it, "Stock"). Nothing of hers is kickable.

  215800  Mark of Arlokk        AR1 the cycle's Mark (46 s, CatMark SV 7262)
  215801  Arlokk Transform      AR2 the panther (stock 24190's transform to creature 14968, CDI 15013)
  215802  Vanish                AR2 the vanish puff (SV 255, look only)
  215803  Found                 AR2 / AR6 the reveal flare on her, a clone or a seen prowler (SV 192, look only)
  215804  Ravage                AR3 her pose while readying it (SV 7244, look only)
  215805  Scatter the Herd      AR4 her pose (SV 2377, look only)
  215806  Pounce                AR5 her pose (SV 3783, look only)
  215807  Ravage                AR3 a share of 15% a player (a custom value), Physical
  215808  Scatter the Herd      AR4 60% (heroic 100%) to everyone in it but the Marks
  215809  Pounce                AR5 70% (heroic 100%) to everyone in her lane but the Marks
  215810  Arlokk's Strike       AR4 / AR5 the Mark's 30%
  215811  Gouge                 AR7 a 2 s stun on her tank (stock 12540, 4 s; SV 256)
  215812  Exposed               AR7 armor -50% for 30 s (SV 3441)
  215813  Ambush                AR6 an unseen prowler on the Mark: 50% (heroic 100%)
  215814  Bite                  AR6 a seen prowler: 10%
  215815  Laid Bare             AR8 the gong's reveal flare (SV 841, look only)
  215816  Bethekk's Impatience  AR18 the hard enrage: +300% damage done
  215817  Shadow Pounce         AR10 (heroic) a clone's lane: 100% Shadow
  215818  Shadow of Arlokk      AR10 (heroic) the clone's shadow state (SV 3619, look only)
  215819  Leap to the Mark      AR11 (heroic) the landing: resolve copy, Physical (70%)
  215820  Torn                  AR11 (heroic) the bleed: 3% a second for 6 s
  215821  Leap                  AR11 and the strikes: her leap (SV 29, look only)
  215822  Swelling Shadow       AR12 (heroic) the dead prowler swells (SV 3619, look only)
  215823  Shadow Burst          AR12 (heroic) the burst: resolve copy, Shadow (40%; the hard mode's hook 50%)
  215824  Shadow Burst          AR12 (heroic) the burst's look (SV 7951, look only)
  215825-215869 spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR0_NO_ACTIVE_DEFENSE, ATTR2_CANT_CRIT, \
    ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_NOT_A_PROC, self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, custom_attr, scripted_by, \
    spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AR_BURST,
    AR_BURST_SWELL,
    AR_EXPOSED,
    AR_FOUND,
    AR_GONG,
    AR_GOUGE,
    AR_LEAP,
    AR_MARK,
    AR_PANTHER_FORM,
    AR_POUNCE,
    AR_RAVAGE,
    AR_REND,
    AR_SCATTER,
    AR_VANISH,
    DISPLAY_ARLOKK,
    DISPLAY_CLONE,
    DISPLAY_INVISIBLE_STALKER,
    DISPLAY_PROWLER,
)

_D5 = "Zul'Gurub WP-D5 (Arlokk)"

# --- ids (ArlokkLogic.h Spells and Creatures: the same names at the same offsets; the test pins them) -----------------

SPELL_MARK = 215800
SPELL_PANTHER_FORM = 215801
SPELL_VANISH_LOOK = 215802
SPELL_FOUND_LOOK = 215803
SPELL_POSE_RAVAGE = 215804
SPELL_POSE_SCATTER = 215805
SPELL_POSE_POUNCE = 215806
SPELL_RAVAGE_HIT = 215807
SPELL_SCATTER_HIT = 215808
SPELL_POUNCE_HIT = 215809
SPELL_STRIKE_MARK_HIT = 215810
SPELL_GOUGE = 215811
SPELL_EXPOSED = 215812
SPELL_AMBUSH = 215813
SPELL_BITE = 215814
SPELL_GONG_REVEAL = 215815
SPELL_HARD_ENRAGE = 215816
SPELL_SHADOW_POUNCE_HIT = 215817
SPELL_CLONE_LOOK = 215818
SPELL_LEAP_HIT = 215819
SPELL_LEAP_BLEED = 215820
SPELL_LEAP_LOOK = 215821
SPELL_BURST_SWELL = 215822
SPELL_BURST_HIT = 215823
SPELL_BURST_LOOK = 215824

ARLOKK = 14515
NPC_PROWLER = 301445
NPC_CLONE = 301446
NPC_BURST = 301447
SCRIPT_PROWLER = 'npc_zg_arlokk_prowler'

# --- numbers (ArlokkLogic.h Tune: the test pins each pair) ------------------------------------------------------------

MARK_MS = 46000                     # the 45 s cycle + 1 s (rule 31)
SCATTER_HUNDREDTHS = 6000           # 60%
SCATTER_HEROIC_HUNDREDTHS = 10000   # 100%
POUNCE_HUNDREDTHS = 7000            # 70%
POUNCE_HEROIC_HUNDREDTHS = 10000    # 100%
STRIKE_MARK_HUNDREDTHS = 3000       # the Mark's 30%
AMBUSH_HUNDREDTHS = 5000            # 50%
AMBUSH_HEROIC_HUNDREDTHS = 10000    # 100%
BITE_HUNDREDTHS = 1000              # 10%
SHADOW_POUNCE_HUNDREDTHS = 10000    # 100% (heroic only)
LEAP_BLEED_TICK_HUNDREDTHS = 300    # 3% a second
LEAP_BLEED_TICK_MS = 1000
LEAP_BLEED_MS = 6000
GOUGE_MS = 2000
EXPOSED_MS = 30000
EXPOSED_ARMOR_PCT = 50
ENRAGE_PCT = 300
PROWLER_DAMAGE_MODIFIER = 2.25      # the stock prowler 15101's
PROWLER_ATTACK_TIME = 1600

# --- engine values (SharedDefines.h, SpellAuraDefines.h, SpellInfo.h) -------------------------------------------------

_TARGET_UNIT_TARGET_ENEMY = 6
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_SCHOOL_MASK_NORMAL = 1                     # the armor "resistance" of MOD_RESISTANCE_PCT
_MECHANIC_KNOCKOUT = 14                     # stock Gouge 12540's
_MECHANIC_BLEED = 15
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Zul'Gurub drops it
_STOCK_PANTHER_CREATURE = 14968             # stock 24190's transform target (CDI 15013, TigonFemale x2)
_STOCK_SHADOW_WORD_PAIN = 24212             # kept as it is (rule 22)
_CU_IGNORE_ARMOR = 0x00008000               # SPELL_ATTR0_CU_IGNORE_ARMOR: Unit::IsDamageReducedByArmor skips it
_FLAGS_EXTRA_NO_XP = 0x40
_TYPE_BEAST = 1
_TYPE_NOT_SPECIFIED = 10

_ICON_MARK = 538                    # Mark of Arlokk 24210
_ICON_TRANSFORM = 90                # Arlokk Transform 24190
_ICON_VANISH = 252                  # Vanish 24223
_ICON_RAVAGE = 108                  # Ravage 24213
_ICON_GOUGE = 245                   # Gouge 12540
_ICON_FOUND = 109                   # Faerie Fire 770
_ICON_GONG = 244                    # Sapta Sight 8202
_ICON_SHADOW = 234                  # Shadow Word: Pain 24212
_ICON_LEAP = 3149                   # Heroic Leap 6544
_ICON_FRENZY = 95                   # Frenzy 8269

_SCRIPT_EXCLUDED = ('Zul\'Gurub WP-D5: a percent of the reference row (hundredths in the value, the heroic one in '
                    'EffectMiscValueB) through the kit\'s spell_dungeon_refflat_damage / _periodic')
_SPLIT_EXCLUDED = 'Zul\'Gurub WP-D5: a custom value the boss script sets (the Ravage\'s share of 15% a player)'
_DONE_EXCLUDED = 'Zul\'Gurub WP-D5: the hard enrage is a flat +300% damage done, not a damage value'
_REFFLAT_DAMAGE = 'spell_dungeon_refflat_damage'
_REFFLAT_PERIODIC = 'spell_dungeon_refflat_periodic'

# --- the creatures ----------------------------------------------------------------------------------------------------

arlokk_14515 = creature_template_columns(ARLOKK, **boss_columns('boss_arlokk_rework'))
# Df-26: her troll form on the minted copy of CDI 15218 (model info 0.43 / 2.1, not the panther's 2 / 5).
creature_model(ARLOKK, display_id=DISPLAY_ARLOKK)

prowler_301445 = creature_template(
    NPC_PROWLER, 'Zulian Prowler',
    **{**KIT_CREATURE, 'type': _TYPE_BEAST, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': 1.0, 'DamageModifier': PROWLER_DAMAGE_MODIFIER, 'BaseAttackTime': PROWLER_ATTACK_TIME,
       'detection_range': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'ScriptName': SCRIPT_PROWLER},
)
creature_model(NPC_PROWLER, display_id=DISPLAY_PROWLER)

clone_301446 = creature_template(
    NPC_CLONE, 'Shadow of Arlokk',
    **{**KIT_HELPER, 'type': _TYPE_BEAST, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_CLONE, display_id=DISPLAY_CLONE)

burst_301447 = creature_template(
    NPC_BURST, 'Shadow Burst',
    **{**KIT_HELPER, 'type': _TYPE_NOT_SPECIFIED, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_BURST, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _raw(desc: str, aura_desc: str = '', **more) -> dict:
    """Her spells' common columns (rule 2): ignores caster modifiers, not redirected or reflected, no threat, cannot
    crit, ignores line of sight, instant, no cast log."""
    columns = dict(AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
                   AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
                   AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                   AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC)
    columns.update(more)
    return kit_raw(desc, aura_desc, instant=True, **columns)


def _hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int,
         visual: int = 0, heroic_hundredths: int = 0):
    """A percent hit of hers (or a prowler's) on one enemy (SCHOOL_DAMAGE), set at launch by
    spell_dungeon_refflat_damage (the tank row on the tank). A Physical one ignores armor."""
    more = {'SpellVisualID_1': visual} if visual else {}
    if heroic_hundredths:
        more['EffectMiscValueB_1'] = heroic_hundredths
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=_raw(desc, AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                                                            | ATTR3_IGNORE_CASTER_MODIFIERS, **more),
    )
    scripted_by(s, _REFFLAT_DAMAGE)
    if school == School.NORMAL:
        custom_attr(s, _CU_IGNORE_ARMOR)
    return s


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """A look a unit wears on itself (a State visual), forever, until it despawns. No dispel, positive."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- AR1 the Mark -----------------------------------------------------------------------------------------------------

mark_215800 = spell(
    id=SPELL_MARK, name='Mark of Arlokk', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_MARK,
    notes=f'{_D5}, AR1: at every 45 s cycle\'s start 1 player per 20 (never her tank), with "Feast on $n, my '
          'pretties!" (group 4). It lasts the cycle (taken off at the next one; 46 s, rule 31): the pack hunts the '
          'Mark and the hunt\'s strike lands on them. The bots read it as an eligibility set (the search, the screen '
          'and the lanes leave the Marks out). No dispel. A copy of Mark of Arlokk 24210 without its periodic threat '
          'pull (24211): SV 7262, the CatMark paw. Leaving Zul\'Gurub drops it.',
    raw_overrides=kit_raw('Arlokk\'s pack hunts you.', 'Arlokk\'s pack hunts you, and her strike will find you.',
                          instant=True, SpellVisualID_1=AR_MARK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- AR2 the hunt -----------------------------------------------------------------------------------------------------

panther_form_215801 = spell(
    id=SPELL_PANTHER_FORM, name='Arlokk Transform', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.TRANSFORM, misc_value=_STOCK_PANTHER_CREATURE,
                    base_points=0, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_TRANSFORM,
    notes=f'{_D5}, AR2: at 30 s into every cycle she turns panther (stock 24190\'s transform to creature 14968, CDI '
          '15013, TigonFemale x2, model info 1.3 / 2.6) and vanishes; taken off at the strike (she is the troll again) '
          'and at any end of the fight. No threat reset (ruling 16). The look is the stock transform\'s SV 7059 '
          '(AR_PANTHER_FORM, SF-2).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=AR_PANTHER_FORM, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

vanish_look_215802 = self_visual(
    SPELL_VANISH_LOOK, 'Vanish', AR_VANISH,
    f'{_D5}, AR2: the puff where she stands as she vanishes (stock Vanish Visual 24222\'s SV 255). Look only.',
    icon=_ICON_VANISH,
)

found_look_215803 = self_visual(
    SPELL_FOUND_LOOK, 'Found', AR_FOUND,
    f'{_D5}, AR2 / AR6 / AR10: the flare on her, a clone or a prowler the moment it is seen (Faerie Fire\'s SV 192, '
    'VR\'s pick). Look only.',
    icon=_ICON_FOUND,
)

pose_ravage_215804 = self_visual(
    SPELL_POSE_RAVAGE, 'Ravage', AR_RAVAGE,
    f'{_D5}, AR3: her pose while she readies Ravage once found, played every 2 s (stock Ravage 24213\'s SV 7244, anim '
    '174). Look only.',
    icon=_ICON_RAVAGE,
)

pose_scatter_215805 = self_visual(
    SPELL_POSE_SCATTER, 'Scatter the Herd', AR_SCATTER,
    f'{_D5}, AR4: her pose while she readies Scatter the Herd once found, played every 2 s (SV 2377, anim 55). Look '
    'only.',
    icon=_ICON_RAVAGE,
)

pose_pounce_215806 = self_visual(
    SPELL_POSE_POUNCE, 'Pounce', AR_POUNCE,
    f'{_D5}, AR5: her pose while she readies the Pounce once found, played every 2 s (SV 3783). Look only.',
    icon=_ICON_RAVAGE,
)

# --- AR3-AR5 the strikes ----------------------------------------------------------------------------------------------

ravage_hit_215807 = spell(
    id=SPELL_RAVAGE_HIT, name='Ravage', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_ACTIVE_DEFENSE,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=0,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=1,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SPLIT_EXCLUDED)],
    spell_icon_id=_ICON_RAVAGE,
    notes=f'{_D5}, AR3: the strike on the Mark 15 s after she vanished, found or not: 15% of the reference row for '
          'every player in the raid (the clamped held count; 300% at 20) split among the players within 8 yd of the '
          'Mark, the Mark included (the boss sets each share: CastCustomSpell, RefFlatOn, the tank row on a tank). '
          'With two Marks (30 and 40 players) each carries half the raid\'s total (STAGE-D5 question 1). Physical, '
          'ignores armor. A copy of Ravage 24213\'s name and SV 7244 (its stun is not kept).',
    raw_overrides=_raw('Arlokk ravages her mark and everyone beside them.', AttributesEx3=ATTR3_NOT_A_PROC
                       | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS, SpellVisualID_1=AR_RAVAGE),
)
custom_attr(ravage_hit_215807, _CU_IGNORE_ARMOR)

scatter_hit_215808 = _hit(
    SPELL_SCATTER_HIT, 'Scatter the Herd', School.NORMAL, SCATTER_HUNDREDTHS,
    'Arlokk scatters the herd round her mark.',
    f'{_D5}, AR4: the strike: everyone within 10 yd of the Mark but the Marks: 60% of the reference row (heroic 100%: '
    'EffectMiscValueB 10000). Physical, ignores armor. SV 2377.',
    icon=_ICON_RAVAGE, visual=AR_SCATTER, heroic_hundredths=SCATTER_HEROIC_HUNDREDTHS,
)

pounce_hit_215809 = _hit(
    SPELL_POUNCE_HIT, 'Pounce', School.NORMAL, POUNCE_HUNDREDTHS, 'Arlokk pounces through everyone in her way.',
    f'{_D5}, AR5: the strike: everyone in her lane, 8 yd wide from her hiding spot through the Mark and 10 yd past '
    '(locked 2 s before), but the Marks: 70% of the reference row (heroic 100%). Physical, ignores armor. SV 3783.',
    icon=_ICON_RAVAGE, visual=AR_POUNCE, heroic_hundredths=POUNCE_HEROIC_HUNDREDTHS,
)

strike_mark_hit_215810 = _hit(
    SPELL_STRIKE_MARK_HIT, 'Arlokk\'s Strike', School.NORMAL, STRIKE_MARK_HUNDREDTHS, 'Arlokk strikes her mark.',
    f'{_D5}, AR4 / AR5: the Mark\'s share of Scatter the Herd and the Pounce: 30% of the reference row (the same on '
    'heroic). Physical, ignores armor.',
    icon=_ICON_RAVAGE,
)

# --- AR7 Gouge and Exposed --------------------------------------------------------------------------------------------

gouge_215811 = spell(
    id=SPELL_GOUGE, name='Gouge', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_KNOCKOUT,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=GOUGE_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_KNOCKOUT, implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_GOUGE,
    notes=f'{_D5}, AR7: 15 s into every cycle on her tank: 2 s stunned (stock Gouge 12540: 4 s, its 20 damage gone), '
          'with Exposed; the other tank takes her (the bots\' taunt swap event, Mechanic::TauntSwapNow). No threat '
          'drop (ruling 16). Always hits. SV 256.',
    raw_overrides=_raw('Gouges the target, stunning it.', 'Stunned.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS, SpellVisualID_1=AR_GOUGE,
                       AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

exposed_215812 = spell(
    id=SPELL_EXPOSED, name='Exposed', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=EXPOSED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_RESISTANCE_PCT,
                    base_points=-EXPOSED_ARMOR_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_NORMAL,
                    implicit_target_a=_TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_GOUGE,
    notes=f'{_D5}, AR7: with the Gouge, her tank\'s armor -50% for 30 s (the swap\'s reason). The bots\' taunt swap '
          'entry names it (events only). No dispel. SV 3441.',
    raw_overrides=_raw('Armor reduced.', 'Armor reduced by $s1%.', AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT
                       | ATTR3_IGNORE_CASTER_MODIFIERS, SpellVisualID_1=AR_EXPOSED,
                       AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- AR6 the pack -----------------------------------------------------------------------------------------------------

ambush_215813 = _hit(
    SPELL_AMBUSH, 'Ambush', School.NORMAL, AMBUSH_HUNDREDTHS, 'An unseen prowler ambushes its prey.',
    f'{_D5}, AR6: a Zulian Prowler that reaches its Mark unseen: 50% of the reference row (heroic 100%); it is seen '
    'from then on. Physical, ignores armor.',
    icon=_ICON_RAVAGE, heroic_hundredths=AMBUSH_HEROIC_HUNDREDTHS,
)

bite_215814 = _hit(
    SPELL_BITE, 'Bite', School.NORMAL, BITE_HUNDREDTHS, 'A prowler bites its prey.',
    f'{_D5}, AR6: a seen Zulian Prowler on its Mark, every 2 s in reach (STAGE-D5 question 4): 10% of the reference '
    'row. Physical, ignores armor.',
    icon=_ICON_RAVAGE,
)

# --- AR8 the gongs ----------------------------------------------------------------------------------------------------

gong_reveal_215815 = self_visual(
    SPELL_GONG_REVEAL, 'Laid Bare', AR_GONG,
    f'{_D5}, AR8: a gong rung in the fight lays the shadows bare for 5 s: every unit it shows (her hidden, a clone, a '
    'prowler) flares (Sapta Sight\'s SV 841). Look only.',
    icon=_ICON_GONG,
)

# --- AR18 the hard enrage ---------------------------------------------------------------------------------------------

hard_enrage_215816 = spell(
    id=SPELL_HARD_ENRAGE, name='Bethekk\'s Impatience', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
                    base_points=ENRAGE_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_DONE_EXCLUDED)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D5}, AR18: the hard enrage at 6:30 (D5H\'s hook moves it to 8:00): +300% damage done, with the raid '
          'emote (group 12). Her percent hits ignore caster modifiers, so it doubles her melee and the stock Pain on '
          'the tank. No dispel type.',
    raw_overrides=kit_raw('Arlokk will wait no longer.', 'Damage done increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- AR10 the clones (heroic) -----------------------------------------------------------------------------------------

shadow_pounce_hit_215817 = _hit(
    SPELL_SHADOW_POUNCE_HIT, 'Shadow Pounce', School.SHADOW, SHADOW_POUNCE_HUNDREDTHS,
    'A shadow of Arlokk pounces across the room.',
    f'{_D5}, AR10 (heroic): every clone\'s lane, 6 yd wide from the clone through its Mark to the far wall (95 yd), '
    'locked 2 s before the strike, found or not: 100% of the reference row to everyone in it but the Marks (immune). '
    'Shadow.',
    icon=_ICON_SHADOW,
)

clone_look_215818 = _look(
    SPELL_CLONE_LOOK, 'Shadow of Arlokk', AR_BURST_SWELL,
    f'{_D5}, AR10 (heroic): the clone wears the shadow state (SV 3619) over its alpha-128 panther (CDI 90926), VR\'s '
    'pick. Look only.',
    icon=_ICON_SHADOW,
)

# --- AR11 Leap to the Mark (heroic) -----------------------------------------------------------------------------------

leap_hit_215819 = resolve_copy(
    SPELL_LEAP_HIT, 'Leap to the Mark', School.NORMAL, 'Arlokk leaps onto her mark.',
    f'{_D5}, AR11 (heroic): 10 and 25 s into every cycle she leaves her tank: 1.5 s on a registry Circle of 8 yd that '
    'follows the Mark (tag 300), then 70% of the reference row (the tank row on the tank) to everyone in it but the '
    'Mark, and the bleed (rider 215820). A copy of the resolve spell (Physical), ignores armor.',
    icon=_ICON_LEAP,
)
custom_attr(leap_hit_215819, _CU_IGNORE_ARMOR)

leap_bleed_215820 = spell(
    id=SPELL_LEAP_BLEED, name='Torn', school=School.NORMAL, dispel=0, mechanic=_MECHANIC_BLEED,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=LEAP_BLEED_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE,
                    base_points=LEAP_BLEED_TICK_HUNDREDTHS - 1, die_sides=1, amplitude=LEAP_BLEED_TICK_MS,
                    mechanic=_MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_EXCLUDED)],
    spell_icon_id=_ICON_LEAP,
    notes=f'{_D5}, AR11 (heroic): the Leap\'s bleed on everyone it hits: 3% of the reference row a second for 6 s '
          '(STAGE-D5 question 5) through spell_dungeon_refflat_periodic. A bleed (not reduced by armor), no dispel. '
          'SV 802.',
    raw_overrides=_raw('Torn open.', 'Bleeding for $o1 over $d.', SpellVisualID_1=AR_REND,
                       AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(leap_bleed_215820, _REFFLAT_PERIODIC)

leap_look_215821 = self_visual(
    SPELL_LEAP_LOOK, 'Leap', AR_LEAP,
    f'{_D5}, AR11 and every strike: her leap (Heroic Leap\'s SV 29) as she jumps to the Mark or out of hiding. Look '
    'only.',
    icon=_ICON_LEAP,
)

# --- AR12 Shadow Burst (heroic) ---------------------------------------------------------------------------------------

burst_swell_215822 = _look(
    SPELL_BURST_SWELL, 'Swelling Shadow', AR_BURST_SWELL,
    f'{_D5}, AR12 (heroic): a dead prowler\'s spot swells with shadow for the 2 s before it bursts (the stalker 301447 '
    'wears SV 3619). Look only.',
    icon=_ICON_SHADOW,
)

burst_hit_215823 = resolve_copy(
    SPELL_BURST_HIT, 'Shadow Burst', School.SHADOW, 'A dead prowler bursts with shadow.',
    f'{_D5}, AR12 (heroic): 2 s after a prowler dies, a registry Circle of 6 yd round where it died (tag 301): 40% of '
    'the reference row (D5H\'s hook 50%), the tank row on the tank. A copy of the resolve spell (Shadow).',
    icon=_ICON_SHADOW,
)

burst_look_215824 = self_visual(
    SPELL_BURST_LOOK, 'Shadow Burst', AR_BURST,
    f'{_D5}, AR12 (heroic): the burst itself (SV 7951) on the stalker. Look only.',
    icon=_ICON_SHADOW, school=School.SHADOW,
)

# Kept as it is (rule 22: the spec keeps Shadow Word: Pain unchanged, AR9).
STOCK_SHADOW_WORD_PAIN = _STOCK_SHADOW_WORD_PAIN
