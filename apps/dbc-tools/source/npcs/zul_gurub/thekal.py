"""
Zul'Gurub build WP-D4: High Priest Thekal (14509) with Zealot Lor'Khan (11347) and Zealot Zath (11348)
(.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.4, s3.5 rules 1-40, s7 #16 A; build spec
docs/dungeons/zul-gurub-rework.md "## High Priest Thekal", TK1-TK21, rulings 81-98). WP-D4 owns this file: the spells
215700-215769 (215740-215769 spare) and the creatures 301435-301439 (301440-301444 are D4H's). The numbers and ids
are modules/mod-dungeon-bosses src/ZulGurub/ThekalLogic.h (lib/test_zul_gurub_thekal.py pins both sides); the texts
are the D4 rev (data/sql/updates/pending_db_world/rev_1796342918839805060.sql).

- 14509 High Priest Thekal: boss_thekal_rework (bound by S0's line, kept). Health is the raid frame's (80,000 a player,
  H 92,000; the tiger 135,000, H 155,000), so his HealthModifier stays stock; INSTANCE_BIND stays (s7 #1 B).
- 11347 Zealot Lor'Khan, 11348 Zealot Zath: their own AIs (npc_zealot_lorkhan_rework, npc_zealot_zath_rework), raised
  to boss rank (rank 3, level 63; SPEC "Implementation": boss rank for health and loot credit) with their health set
  by Thekal's frame at the pull (65,000 and 75,000 a player, H 75,000 and 86,000). Both take the immunity set -225
  (Zath's stock set: stun and silence not immune, ruling: "can be stunned and silenced"); Lor'Khan's stock -224 is
  silence immune. No loot (lootid 0, stock).
- 301435-301437 the troll spirits (TK17): attackable for kicks only (the AI takes no damage), never swing.
- 301438 Zath's shadows (TK6 heroic) and 301439 the tiger spirit over the blessed one (TK3): helpers.

Spells. Percent hits are the kit's spell_dungeon_refflat_damage / spell_dungeon_refflat_periodic (the percent in
hundredths in the effect, heroic in EffectMiscValueB; RefFlatOn takes the tank row on the tank; the 60h row through
BM's MapTiers pin). Registry hits are resolve copies (the registry sets the damage). Heals and the shield are set by
the script (CastCustomSpell). The kick table (rule 20): Great Heal and Prayer of Healing are the must-kicks, Holy;
Smite is Holy too and on the bots' do-not-kick list (a kick on it would lock the next Great Heal out of reach);
Shadowstrike's and Force Punch's bars must land (InterruptFlags 0). Dispels: Silence (Magic). Purge: the Blessing.

  215700  Broken Oath             TK1 +10% damage done a stack (CumulativeAura 20), the rest of the fight
  215701  Oathbound Fury          TK2 +50% damage done (H the script grows it), 30% melee and cast haste
  215702  Blessing of Shirvallah  TK3 30% melee and cast haste, 8 s, Magic (purge)
  215703  Shirvallah's Roar       TK3 the tiger spirit's roar (look)
  215704  Bladestorm              TK4 the spin on Thekal, 8 s (look)
  215705  Bladestorm              TK4 the zone's hit (resolve copy, Physical)
  215706  Bladestorm              TK4 healing taken -50%, 2 s (the zone's rider)
  215707  Rend                    TK4 H 5% a second, 10 s, CumulativeAura 99
  215708  Prayer of Healing       TK5 the 8 s cast (Holy, kick, silence)
  215709  Prayer of Healing       TK5 the heal (script amount)
  215710  Prayer of Healing       TK5 the shield (absorb, script amount)
  215711  Lightning Shield        TK5 H the shield (absorb, script amount)
  215712  Lightning Discharge     TK5 H 15% to everyone fighting
  215713  Smite                   TK7 2 s cast, 25%, Holy
  215714  Smite                   TK7 H the Prayer's instant volley, 25%
  215715  Great Heal              TK8 4 s cast (Holy, kick, silence; script amount)
  215716  Mortal Cleave           TK9 40% (the tank row on the tank), healing -50% 5 s
  215717  Silence                 TK9 6 s, Magic
  215718  Gouge                   Zath, 2 s stun on his tank
  215719  Blind                   Zath, 2 s confuse
  215720  Shadowstrike            TK6 the cone's hit (resolve copy, Shadow)
  215721  Shadowstep              TK6 (look)
  215722  Shadowstrike            TK6 the 1.5 s bar (must land)
  215723  Shadowstrike            TK6 the struck player's tell, 2 s
  215724  Shadow Form             TK6 H the shadows' look
  215725  Pounce                  TK11 the marked player's tell, 2.5 s
  215726  Pounce                  TK11 the marked player's 40%
  215727  Pounce                  TK11 the others within 8 yd (resolve copy, Physical)
  215728  Pounce                  TK11 2 s knockdown
  215729  Force Punch             TK12 the 1.5 s bar (must land)
  215730  Force Punch             TK12 the circle's hit (resolve copy, Physical)
  215731  Force Punch             TK12 the 20 yd knockback
  215732  Roar of Shirvallah      TK13 15% (H 20%)
  215733  Lacerate                TK14 H 2% a 3 s a stack, CumulativeAura 99, the rest of the fight
  215734  Maul                    TK16 H the tank's hit (look)
  215735  Guardian Leap           TK15 H the circle's hit (resolve copy, Physical)
  215736  Frenzy                  +50% attack speed 10 s, Enrage (soothe)
  215737  Enrage                  +50% damage done at 20%
  215738  Lost to the Tiger       TK21 +300% damage done
  215739  The Oath Calls          TK17 a spirit rising (look)
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ICON_GENERIC,
    cast_bar,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, custom_attr, scripted_by, \
    spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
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
    DISPLAY_SPIRIT_LORKHAN,
    DISPLAY_SPIRIT_THEKAL,
    DISPLAY_SPIRIT_ZATH,
    DISPLAY_TIGER_SPIRIT,
    TK_BLADESTORM,
    TK_BLOODLUST,
    TK_CLEAVE,
    TK_GREAT_HEAL,
    TK_LACERATE,
    TK_LEAP,
    TK_MAUL,
    TK_POUNCE,
    TK_PRAYER,
    TK_PUNCH,
    TK_REVIVE,
    TK_ROAR,
    TK_SCENT,
    TK_SHADOWS,
    TK_SHADOWSTEP,
    TK_SHIELD,
    TK_SHIELD_HEROIC,
    TK_SILENCE,
    TK_SMITE,
)

_D4 = "Zul'Gurub build WP-D4 (Thekal)"

# --- ids (ThekalLogic.h; lib/test_zul_gurub_thekal.py pins each against the header) --------------------------------

THEKAL = 14509
ZEALOT_LORKHAN = 11347
ZEALOT_ZATH = 11348
SPIRIT_THEKAL = 301435                  # NPC_SPIRIT_THEKAL (D4H uses it)
SPIRIT_LORKHAN = 301436                 # NPC_SPIRIT_LORKHAN
SPIRIT_ZATH = 301437                    # NPC_SPIRIT_ZATH
ZATH_SHADOW = 301438                    # NPC_ZATH_SHADOW
SHIRVALLAH_SPIRIT = 301439              # NPC_SHIRVALLAH_SPIRIT

SPELL_BROKEN_OATH = 215700
SPELL_OATHBOUND_FURY = 215701
SPELL_BLESSING = 215702
SPELL_SPIRIT_ROAR = 215703
SPELL_BLADESTORM_STATE = 215704
SPELL_BLADESTORM_HIT = 215705
SPELL_BLADESTORM_WOUND = 215706
SPELL_REND = 215707
SPELL_PRAYER_OF_HEALING = 215708
SPELL_PRAYER_HEAL = 215709
SPELL_PRAYER_SHIELD = 215710
SPELL_LIGHTNING_SHIELD = 215711
SPELL_LIGHTNING_DISCHARGE = 215712
SPELL_SMITE = 215713
SPELL_SMITE_VOLLEY = 215714
SPELL_GREAT_HEAL = 215715
SPELL_MORTAL_CLEAVE = 215716
SPELL_SILENCE = 215717
SPELL_GOUGE = 215718
SPELL_BLIND = 215719
SPELL_SHADOWSTRIKE_HIT = 215720
SPELL_SHADOWSTEP = 215721
SPELL_SHADOWSTRIKE_CAST = 215722
SPELL_SHADOWSTRIKE_MARK = 215723
SPELL_SHADOW_FORM = 215724
SPELL_POUNCE_MARK = 215725
SPELL_POUNCE_HIT = 215726
SPELL_POUNCE_SPLASH = 215727
SPELL_POUNCE_KNOCKDOWN = 215728
SPELL_FORCE_PUNCH_CAST = 215729
SPELL_FORCE_PUNCH_HIT = 215730
SPELL_FORCE_PUNCH_KNOCKBACK = 215731
SPELL_ROAR = 215732
SPELL_LACERATE = 215733
SPELL_MAUL = 215734
SPELL_GUARDIAN_LEAP_HIT = 215735
SPELL_FRENZY = 215736
SPELL_ENRAGE = 215737
SPELL_LOST_TO_THE_TIGER = 215738
SPELL_SPIRIT_RISE = 215739

# --- numbers (ThekalLogic.h Tune; hundredths for the kit's percent spells) ------------------------------------------

BROKEN_OATH_PCT = 10                    # Tune::kBrokenOathPct
BROKEN_OATH_MAX_STACKS = 20             # far past the four a 7:30 fight leaves room for (SPEC "Tuning")
FURY_DAMAGE_PCT = 50                    # Tune::kFuryDamagePct (the heroic growth is the script's)
FURY_HASTE_PCT = 30                     # Tune::kFuryHastePct
BLESSING_MS = 8000                      # Tune::kBlessingMs
BLESSING_HASTE_PCT = 30                 # Tune::kBlessingHastePct
WOUND_MS = 2000                         # the Bladestorm's rider, refreshed every tick
WOUND_HEALING_PCT = -50
REND_HUNDREDTHS = 500                   # Tune::kRendPct 5 (a second)
REND_MS = 10000
PRAYER_CAST_MS = 8000                   # Tune::kPrayerCastMs
SHIELD_MS = 9000                        # the 8 s cast + 1 s (rule 31)
DISCHARGE_HUNDREDTHS = 1500             # Tune::kDischargePct 15
SMITE_HUNDREDTHS = 2500                 # Tune::kSmitePct 25
SMITE_CAST_MS = 2000
GREAT_HEAL_CAST_MS = 4000
CLEAVE_TANK_HUNDREDTHS = 4000           # Tune::kCleaveTankPct 40 (RefFlatOn: the tank row on the tank)
CLEAVE_HEALING_PCT = -50
CLEAVE_MS = 5000
SILENCE_MS = 6000
GOUGE_MS = 2000                         # ruling 15
BLIND_MS = 2000                         # ruling 15
SHADOWSTRIKE_CAST_MS = 1500             # Tune::kShadowstrikeWarnMs
MARK_MS = 2000
POUNCE_MARK_MS = 2500                   # the 2 s warning + 0.5 s
POUNCE_HUNDREDTHS = 4000                # Tune::kPouncePct 40
KNOCKDOWN_MS = 2000
PUNCH_CAST_MS = 1500                    # Tune::kPunchCastMs
# A 20 yd knockback (SPEC): KnockbackFrom speedXY = MiscValue / 10, speedZ = value / 10; the arc's time is
# 2 x 7 / 19.29 = 0.73 s, so 27.5 yd/s carries 20 yd.
KNOCKBACK_SPEED_Z = 70
KNOCKBACK_SPEED_XY_TENTHS = 275
ROAR_HUNDREDTHS = 1500                  # Tune::kRoarPct 15
ROAR_HEROIC_HUNDREDTHS = 2000           # Tune::kRoarPctHeroic 20
LACERATE_HUNDREDTHS = 200               # 2% a tick a stack
LACERATE_TICK_MS = 3000
FRENZY_MS = 10000
FRENZY_ATTACK_SPEED_PCT = 50            # designer question 6 (the stock 8269 is a flat +124 damage, 2 min)
ENRAGE_DAMAGE_PCT = 50                  # designer question 6
HARD_ENRAGE_PCT = 300                   # TK21

# --- the creature_template columns ------------------------------------------------------------------------------------

_DISPEL_MAGIC = 1
_DISPEL_ENRAGE = 9
_MECHANIC_STUN = 12
_MECHANIC_SILENCE = 9
_MECHANIC_DISORIENTED = 2
_SCHOOL_MASK_ALL = 127
_DEFENSE_MAGIC = 1
_DEFENSE_MELEE = 2
_INTERRUPT_KICK = 15                    # SpellInterruptFlags: movement, pushback, interrupt, auto attack
_PREVENTION_SILENCE = 1
_FLAGS_EXTRA_NO_XP = 0x40
_CU_IGNORE_ARMOR = 0x00008000           # SPELL_ATTR0_CU_IGNORE_ARMOR: Unit::IsDamageReducedByArmor skips it
_IMMUNITY_STUN_SILENCE_OPEN = -225      # Zath's stock set: stun and silence not immune, sleep immune
_ICON_FRENZY = 169

_SCRIPT_REFFLAT = f"{_D4}: a percent of the reference row (the kit's spell_dungeon_refflat_damage / _periodic)"
_SCRIPT_AMOUNT = f"{_D4}: the amount is set by the script (CastCustomSpell base point 0)"
_SCRIPT_PCT = f"{_D4}: a flat percent modifier, not a damage or heal value"

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)

high_priest_thekal_14509 = creature_template_columns(THEKAL, **boss_columns('boss_thekal_rework'))

_ZEALOT_COLUMNS = dict(AIName='', rank=3, minlevel=63, maxlevel=63, CreatureImmunitiesId=_IMMUNITY_STUN_SILENCE_OPEN)
zealot_lorkhan_11347 = creature_template_columns(ZEALOT_LORKHAN, ScriptName='npc_zealot_lorkhan_rework',
                                                 **_ZEALOT_COLUMNS)
zealot_zath_11348 = creature_template_columns(ZEALOT_ZATH, ScriptName='npc_zealot_zath_rework', **_ZEALOT_COLUMNS)


def _spirit(entry: int, name: str, display: int) -> dict:
    """TK17: a troll spirit. Selectable and attackable (a kick reaches its Prayer), the AI takes no damage and never
    swings (npc_thekal_spirit_rework); level 63 elite, no loot, no XP."""
    row = creature_template(
        entry, name, **{**KIT_CREATURE, 'minlevel': 63, 'maxlevel': 63, 'rank': 1, 'unit_class': 2,
                        'HealthModifier': 10.0, 'DamageModifier': 0.0, 'flags_extra': _FLAGS_EXTRA_NO_XP,
                        'ScriptName': 'npc_thekal_spirit_rework'},
    )
    creature_model(entry, display_id=display)
    return row


spirit_thekal_301435 = _spirit(SPIRIT_THEKAL, 'Spirit of Thekal', DISPLAY_SPIRIT_THEKAL)
spirit_lorkhan_301436 = _spirit(SPIRIT_LORKHAN, "Spirit of Lor'Khan", DISPLAY_SPIRIT_LORKHAN)
spirit_zath_301437 = _spirit(SPIRIT_ZATH, 'Spirit of Zath', DISPLAY_SPIRIT_ZATH)

zath_shadow_301438 = creature_template(
    ZATH_SHADOW, 'Shadow of Zath', **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1,
                                      'ScriptName': 'npc_thekal_helper_rework'},
)
creature_model(ZATH_SHADOW, display_id=DISPLAY_SPIRIT_ZATH)

shirvallah_spirit_301439 = creature_template(
    SHIRVALLAH_SPIRIT, 'Spirit of Shirvallah', **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0,
                                                  'unit_class': 1, 'ScriptName': 'npc_thekal_helper_rework'},
)
creature_model(SHIRVALLAH_SPIRIT, display_id=DISPLAY_TIGER_SPIRIT)


# --- builders --------------------------------------------------------------------------------------------------------

def _aura_self(spell_id: int, name: str, effects: list, duration_ms: int, desc: str, aura_desc: str, notes: str, *,
               visual: int = 0, icon: int = ICON_GENERIC, dispel: int = 0, stacks: int = 0,
               school: School = School.NORMAL):
    """A buff the caster puts on itself (triggered). Dispel Magic only when named (the Blessing); stacks set
    CumulativeAura."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0,
        attributes=0 if dispel else ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=duration_ms, effects=effects,
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _self_aura_effect(aura: int, value: int, misc: int = 0) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=value - 1, die_sides=1, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)


def _refflat_hit(spell_id: int, name: str, school: School, hundredths: int, visual: int, desc: str, notes: str, *,
                 heroic_hundredths: int = 0, cast_ms: int = 0, interruptible: bool = False,
                 icon: int = ICON_GENERIC, more_effects: tuple = (), duration_ms: int = 0, aura_desc: str = '',
                 dispel: int = 0):
    """One hit at a percent of the reference row on one target (the kit's spell_dungeon_refflat_damage; heroic in
    EffectMiscValueB, 0 = as normal). An interruptible cast takes a kick and a silence; any other bar must land."""
    raw = kit_raw(desc, aura_desc, instant=not cast_ms, SpellVisualID_1=visual, **_RAW_HIT)
    if heroic_hundredths:
        raw['EffectMiscValueB_1'] = heroic_hundredths
    if interruptible:
        raw.update(InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE)
    else:
        raw.update(InterruptFlags=0, PreventionType=0)
    s = spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF if more_effects else 0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT),
                 *more_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, 'spell_dungeon_refflat_damage')
    return s


def _refflat_dot(spell_id: int, name: str, school: School, hundredths: int, tick_ms: int, duration_ms: int,
                 stacks: int, visual: int, desc: str, aura_desc: str, notes: str):
    """A stacking bleed at a percent of the reference row a tick a stack (the kit's spell_dungeon_refflat_periodic);
    no dispel, lands through a bubble (the spec: nothing removes it)."""
    return _scripted_periodic(spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths,
                        die_sides=0, amplitude=tick_ms, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_REFFLAT)],
        spell_icon_id=ICON_GENERIC, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, SpellVisualID_1=visual, CumulativeAura=stacks,
                              DefenseType=_DEFENSE_MELEE, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG),
    ))


def _scripted_periodic(s):
    scripted_by(s, 'spell_dungeon_refflat_periodic')
    return s


def _debuff(spell_id: int, name: str, effects: list, duration_ms: int, visual: int, desc: str, aura_desc: str,
            notes: str, *, dispel: int = 0, mechanic: int = 0, school: School = School.NORMAL):
    """A debuff the caster puts on a player (triggered)."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, InterruptFlags=0, PreventionType=0)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms, effects=effects, spell_icon_id=ICON_GENERIC, notes=notes, raw_overrides=raw,
    )


def _target_aura(aura: int, value: int = 0, misc: int = 0) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=value - 1 if value else 0,
                  die_sides=1 if value else 0, misc_value=misc, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                  potency_excluded=_SCRIPT_PCT)


def _custom_heal(spell_id: int, name: str, cast_ms: int, visual: int, desc: str, notes: str, *,
                 interruptible: bool):
    """A heal whose amount the script sets (CastCustomSpell); Holy. The must-kick casts take a kick and a silence."""
    raw = kit_raw(desc, instant=not cast_ms, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG)
    raw.update(InterruptFlags=_INTERRUPT_KICK if interruptible else 0,
               PreventionType=_PREVENTION_SILENCE if interruptible else 0)
    return spell(
        id=spell_id, name=name, school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_SCRIPT_AMOUNT)],
        spell_icon_id=ICON_GENERIC, notes=notes, raw_overrides=raw,
    )


def _shield(spell_id: int, name: str, visual: int, notes: str):
    """TK5's shield: an absorb of every school on the caster, the amount the script's (3,000 a player, H 3,500)."""
    return spell(
        id=spell_id, name=name, school=School.HOLY, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
        range_yards=RANGE_SELF, duration_ms=SHIELD_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.SCHOOL_ABSORB, base_points=0, die_sides=1,
                        misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_SCRIPT_AMOUNT)],
        spell_icon_id=ICON_GENERIC, notes=notes,
        raw_overrides=kit_raw('A shield holds the prayer.', 'Absorbs damage. The prayer cannot be stopped while it '
                              'holds.', instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- TK1, TK2 the Blood Oath -----------------------------------------------------------------------------------------

broken_oath_215700 = _aura_self(
    SPELL_BROKEN_OATH, 'Broken Oath', [_self_aura_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, BROKEN_OATH_PCT,
                                                         _SCHOOL_MASK_ALL)], -1,
    'The oath was broken.', 'Damage done increased by $s1%.',
    f'{_D4}, TK1 (ruling 83): each broken oath puts a stack on all three (each casts it on itself), +10% damage done '
    'a stack for the rest of the fight, the tiger included. CumulativeAura 20. Not purgeable. Resurrection Impact '
    'Visual 24171 is the rise\'s look.', stacks=BROKEN_OATH_MAX_STACKS, icon=_ICON_FRENZY)

oathbound_fury_215701 = _aura_self(
    SPELL_OATHBOUND_FURY,
    'Oathbound Fury', [_self_aura_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, FURY_DAMAGE_PCT, _SCHOOL_MASK_ALL),
                       _self_aura_effect(AuraType.MOD_MELEE_HASTE, FURY_HASTE_PCT),
                       _self_aura_effect(AuraType.MOD_CASTING_SPEED_NOT_STACK, FURY_HASTE_PCT)], -1,
    'A sworn brother lies dead.', 'Damage done increased by $s1%. Attack and casting speed increased by $s2%.',
    f'{_D4}, TK2: on the living while one of the three lies dead (the script adds and removes it; heroic: the script '
    'raises effect 1 by 10% a second, rule 31 reasserted every second). Not purgeable.', visual=TK_BLOODLUST,
    icon=_ICON_FRENZY)

# --- TK3 the Blessing ------------------------------------------------------------------------------------------------

blessing_215702 = _aura_self(
    SPELL_BLESSING, 'Blessing of Shirvallah',
    [_self_aura_effect(AuraType.MOD_MELEE_HASTE, BLESSING_HASTE_PCT),
     _self_aura_effect(AuraType.MOD_CASTING_SPEED_NOT_STACK, BLESSING_HASTE_PCT)], BLESSING_MS,
    'Shirvallah blesses one of the three.', 'Attack and casting speed increased by $s1%.',
    f'{_D4}, TK3 (ruling 84): every 15 s on one of the three in turn, 8 s; Bloodlust 24185\'s place (30% haste). '
    'Magic: a purge takes the haste only (the blessed move is the script\'s). The tiger\'s Blessing (phase 2) is this '
    'aura with three Pounces. SV 6682 (Bloodlust).', visual=TK_BLOODLUST, dispel=_DISPEL_MAGIC, icon=_ICON_FRENZY)

spirit_roar_215703 = self_visual(
    SPELL_SPIRIT_ROAR, "Shirvallah's Roar", TK_ROAR,
    f'{_D4}, TK3: the tiger spirit (301439) roars over the blessed one (SV 3949).')

# --- TK4 Bladestorm --------------------------------------------------------------------------------------------------

bladestorm_215704 = _aura_self(
    SPELL_BLADESTORM_STATE, 'Bladestorm', [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                                                  implicit_target_a=TARGET_UNIT_CASTER)], BLESSING_MS,
    'Thekal spins.', 'Spinning.',
    f'{_D4}, TK4: the spin\'s look on Thekal for the blessing\'s 8 s (the shipped blades State SV 90703, anim 126). '
    'The zone is the registry\'s.', visual=TK_BLADESTORM)

bladestorm_hit_215705 = resolve_copy(
    SPELL_BLADESTORM_HIT, 'Bladestorm', School.NORMAL, 'Thekal\'s blades.',
    f'{_D4}, TK4: the zone\'s hit (10 yd, heroic growing 2 yd a second to 26), 35% a second, the tank row on the '
    'tank; its rider is 215706 (heroic: Rend 215707 by the script).')

bladestorm_wound_215706 = _debuff(
    SPELL_BLADESTORM_WOUND, 'Bladestorm', [_target_aura(AuraType.MOD_HEALING_PCT, WOUND_HEALING_PCT)], WOUND_MS,
    TK_CLEAVE, 'Healing received reduced.', 'Healing received reduced by 50%.',
    f'{_D4}, TK4: healing halved (the zone\'s rider, refreshed by every tick it lands, so it ends 2 s after the '
    'player steps out). Not dispellable.')

rend_215707 = _refflat_dot(
    SPELL_REND, 'Rend', School.NORMAL, REND_HUNDREDTHS, 1000, REND_MS, 99, TK_LACERATE,
    'A deep cut that bleeds.', 'Bleeding for Physical damage every $t1 sec.',
    f'{_D4}, TK4 heroic: each Bladestorm hit leaves a stack (the script casts it from the zone\'s hits), 5% of the '
    'reference row a second a stack for 10 s; CumulativeAura 99 (rule 26: the 8 s storm lands 8 at most).')

# --- TK5 Prayer of Healing, TK7 Smite, TK8 Great Heal -----------------------------------------------------------------

prayer_215708 = spell(
    id=SPELL_PRAYER_OF_HEALING, name='Prayer of Healing', school=School.HOLY, dispel=0, mechanic=0,
    cast_time_ms=PRAYER_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=ICON_GENERIC,
    notes=f'{_D4}, TK5 (ruling 87): Lor\'Khan\'s blessed move, an 8 s cast; at its end the script heals each living '
          'member 25% (215709); the heroic tiger phase\'s spirit heals the tiger. Interruptible (InterruptFlags 15) '
          'and silence-preventable once the shield (215710 / 215711) breaks: the script holds an interrupt, silence '
          'and stun immunity while it holds. Holy (the must-kick school; Smite shares it, rule 20). SV 194.',
    raw_overrides=kit_raw('A long prayer that heals the oathbound.', SpellVisualID_1=TK_PRAYER,
                          InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

prayer_heal_215709 = _custom_heal(
    SPELL_PRAYER_HEAL, 'Prayer of Healing', 0, TK_PRAYER, 'Heals the oathbound.',
    f'{_D4}, TK5: the Prayer\'s heal, 25% of the target\'s max health (the script\'s amount), cast triggered on each '
    'living member.', interruptible=False)

prayer_shield_215710 = _shield(
    SPELL_PRAYER_SHIELD, 'Prayer of Healing', TK_SHIELD,
    f'{_D4}, TK5: the shield over the Prayer, 3,000 (H 3,500) a player of the held count (clamped 10-40, the test '
    'scale), 9 s (the cast + 1 s). While it holds the Prayer cannot be kicked, silenced or stunned. SV 784 (Power '
    'Word: Shield).')

lightning_shield_215711 = _shield(
    SPELL_LIGHTNING_SHIELD, 'Lightning Shield', TK_SHIELD_HEROIC,
    f'{_D4}, TK5 heroic (ruling 91): the shield as a Lightning Shield; the script discharges 215712 at half and when '
    'it breaks. The shipped Lightning Shield 7 yd SV 90707.')

lightning_discharge_215712 = _refflat_hit(
    SPELL_LIGHTNING_DISCHARGE, 'Lightning Discharge', School.NATURE, DISCHARGE_HUNDREDTHS, TK_SHIELD_HEROIC,
    'The shield discharges.',
    f'{_D4}, TK5 heroic (ruling 91): 15% to everyone fighting (the script casts it on each) at half and at the break; '
    'not on every hit (that would kill through procs).')

smite_215713 = _refflat_hit(
    SPELL_SMITE, 'Smite', School.HOLY, SMITE_HUNDREDTHS, TK_SMITE, 'Smites an enemy.',
    f'{_D4}, TK7 (ruling 82): Lor\'Khan has no tank; he stands and casts this at random players without a pause, '
    '2 s, 25%. Interruptible (a reward) but on the bots\' do-not-kick list (rule 20). SV 128.',
    cast_ms=SMITE_CAST_MS, interruptible=True)

smite_volley_215714 = _refflat_hit(
    SPELL_SMITE_VOLLEY, 'Smite', School.HOLY, SMITE_HUNDREDTHS, TK_SMITE, 'Smites an enemy.',
    f'{_D4}, TK7 heroic: while he prays his Smite hits 1 per 5 at once every 2 s (instant, triggered: the Prayer\'s '
    'bar keeps running).')

great_heal_215715 = _custom_heal(
    SPELL_GREAT_HEAL, 'Great Heal', GREAT_HEAL_CAST_MS, TK_GREAT_HEAL, 'Heals a sworn brother.',
    f'{_D4}, TK8: every 20 s, 4 s, 15% of the target\'s max health (the script\'s amount) on the lowest of the three. '
    'Interruptible and silence-preventable: on the bots\' kick list. A copy of 24208\'s role (its 40,000 flat is '
    'gone). SV 7261.', interruptible=True)

# --- TK9 Thekal and Zath ---------------------------------------------------------------------------------------------

mortal_cleave_215716 = _refflat_hit(
    SPELL_MORTAL_CLEAVE, 'Mortal Cleave', School.NORMAL, CLEAVE_TANK_HUNDREDTHS, TK_CLEAVE,
    'A cleave that wounds.',
    f'{_D4}, TK9: every 15 s on his tank, 40% (RefFlatOn: the tank row on the tank) and healing received -50% for 5 s. '
    'A copy of 22859 (its chain and weapon damage gone). Not dispellable. SV 39.',
    more_effects=(_target_aura(AuraType.MOD_HEALING_PCT, CLEAVE_HEALING_PCT),), duration_ms=CLEAVE_MS,
    aura_desc='Healing received reduced by 50%.')

silence_215717 = _debuff(
    SPELL_SILENCE, 'Silence', [_target_aura(AuraType.MOD_SILENCE)], SILENCE_MS, TK_SILENCE,
    'Silenced.', 'Silenced.',
    f'{_D4}, TK9: every 20 s on a random player of the fight, 6 s, Magic: the dispel list (priority 2). A copy of '
    '22666 at 100 yd (the stock is 40 yd on the tank). SV 179.', dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_SILENCE,
    school=School.NATURE)

gouge_215718 = _debuff(
    SPELL_GOUGE, 'Gouge', [_target_aura(AuraType.MOD_STUN)], GOUGE_MS, 0,
    'Gouged.', 'Incapacitated.',
    f'{_D4}, Zath: on his tank, 2 s (ruling 15), no threat drop (ruling 16). A copy of 12540 (4 s and a threat drop).',
    mechanic=_MECHANIC_STUN)

blind_215719 = _debuff(
    SPELL_BLIND, 'Blind', [_target_aura(AuraType.MOD_CONFUSE)], BLIND_MS, 0,
    'Blinded.', 'Disoriented.',
    f'{_D4}, Zath: a random player in melee (not his tank), 2 s (ruling 15). A copy of 21060 (10 s).',
    mechanic=_MECHANIC_DISORIENTED)

# --- TK6 Shadowstrike ------------------------------------------------------------------------------------------------

shadowstrike_hit_215720 = resolve_copy(
    SPELL_SHADOWSTRIKE_HIT, 'Shadowstrike', School.SHADOW, 'A cut that runs on through its target.',
    f'{_D4}, TK6: the cone\'s hit, 25 yd at 60 degrees along the struck player\'s facing (a bot\'s aimed off the '
    'raid), 70% (heroic 90%), the struck player included.')

shadowstep_215721 = self_visual(
    SPELL_SHADOWSTEP, 'Shadowstep', TK_SHADOWSTEP,
    f'{_D4}, TK6: Zath (or a shadow) steps behind the struck player (SV 8262).')

shadowstrike_cast_215722 = cast_bar(
    SPELL_SHADOWSTRIKE_CAST, 'Shadowstrike', SHADOWSTRIKE_CAST_MS, 'Zath cuts through the one before him.',
    f'{_D4}, TK6: the 1.5 s warning bar on the striker; must land (InterruptFlags 0: the registry owns the hit).',
    school=School.SHADOW)

shadowstrike_mark_215723 = _debuff(
    SPELL_SHADOWSTRIKE_MARK, 'Shadowstrike', [_target_aura(AuraType.DUMMY)], MARK_MS, TK_SCENT,
    'Zath stands behind you.', 'Zath stands behind you: the cut runs the way you face. Turn it off the raid.',
    f'{_D4}, TK6: the struck player\'s tell for the 1.5 s warning (the white mark SV 7262).')

shadow_form_215724 = _aura_self(
    SPELL_SHADOW_FORM, 'Shadow Form', [Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY,
                                              implicit_target_a=TARGET_UNIT_CASTER)], -1,
    '', '', f'{_D4}, TK6 heroic: the shadows\' look (Shadowform SV 3619 on the alpha copy of Zath).',
    visual=TK_SHADOWS)

# --- TK11 Pounce, TK12 Force Punch -----------------------------------------------------------------------------------

pounce_mark_215725 = _debuff(
    SPELL_POUNCE_MARK, 'Pounce', [_target_aura(AuraType.DUMMY)], POUNCE_MARK_MS, TK_SCENT,
    'The tiger marks you.', 'The tiger will land on you. Move away from the others.',
    f'{_D4}, TK11: the marked player\'s tell for the 2 s warning (a RunOut).')

pounce_hit_215726 = _refflat_hit(
    SPELL_POUNCE_HIT, 'Pounce', School.NORMAL, POUNCE_HUNDREDTHS, TK_POUNCE, 'The tiger lands on you.',
    f'{_D4}, TK11: the marked player\'s 40% (the RunOut\'s circle takes the others).')

pounce_splash_215727 = resolve_copy(
    SPELL_POUNCE_SPLASH, 'Pounce', School.NORMAL, 'The tiger lands.',
    f'{_D4}, TK11: the others within 8 yd of the marked player, 40%; rider 215728 (heroic: a Lacerate stack by the '
    'script).')

pounce_knockdown_215728 = _debuff(
    SPELL_POUNCE_KNOCKDOWN, 'Pounce', [_target_aura(AuraType.MOD_STUN)], KNOCKDOWN_MS, 0,
    'Knocked down.', 'Knocked down.',
    f'{_D4}, TK11: a 2 s knockdown on everyone the Pounce hits (ruling 15: 2 s at most).', mechanic=_MECHANIC_STUN)

force_punch_cast_215729 = cast_bar(
    SPELL_FORCE_PUNCH_CAST, 'Force Punch', PUNCH_CAST_MS, 'The tiger winds up.',
    f'{_D4}, TK12: the 1.5 s bar; must land (InterruptFlags 0). SV 7240.', visual=TK_PUNCH)

force_punch_hit_215730 = resolve_copy(
    SPELL_FORCE_PUNCH_HIT, 'Force Punch', School.NORMAL, 'A blow that throws.',
    f'{_D4}, TK12: 10 yd around him, 30%, the tank row on the tank; the script casts 215731 on each hit.')

force_punch_knockback_215731 = spell(
    id=SPELL_FORCE_PUNCH_KNOCKBACK, name='Force Punch', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.KNOCK_BACK, base_points=KNOCKBACK_SPEED_Z - 1, die_sides=1,
                    misc_value=KNOCKBACK_SPEED_XY_TENTHS, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=ICON_GENERIC,
    notes=f'{_D4}, TK12: the 20 yd knockback from Thekal (speedXY 27.5, speedZ 7: 0.73 s of arc). NM 4: the hall\'s '
          'walls stop it on every side but the west corridor (no drop anywhere, s7 #16 A).',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_ALWAYS_HIT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- TK13-TK16 the tiger ----------------------------------------------------------------------------------------------

roar_215732 = _refflat_hit(
    SPELL_ROAR, 'Roar of Shirvallah', School.NORMAL, ROAR_HUNDREDTHS, TK_ROAR, 'The tiger roars and every wound opens.',
    f'{_D4}, TK13 (ruling 94): every 20 s, 15% (heroic 20%) to everyone fighting (the script casts it on each). '
    'Healed through. SV 3949.', heroic_hundredths=ROAR_HEROIC_HUNDREDTHS)

lacerate_215733 = _refflat_dot(
    SPELL_LACERATE, 'Lacerate', School.NORMAL, LACERATE_HUNDREDTHS, LACERATE_TICK_MS, -1, 99, TK_LACERATE,
    'A wound that never closes.', 'Bleeding for Physical damage every $t1 sec.',
    f'{_D4}, TK14 heroic (rulings 92, 93): 2% of the reference row every 3 s a stack for the rest of the fight '
    '(stripped at its end); nothing removes it. Stacks from Pounce, the Guardians\' leaps and Maul, all cast by '
    'Thekal so they add up. CumulativeAura 99 (rule 26: about 25 at a 2:00 tiger at 20).')

maul_215734 = self_visual(
    SPELL_MAUL, 'Maul', TK_MAUL,
    f'{_D4}, TK16 heroic: every 20 s the tiger mauls his tank (the look; the script adds a Lacerate stack and, at '
    'every second stack, the taunt swap event).')

guardian_leap_hit_215735 = resolve_copy(
    SPELL_GUARDIAN_LEAP_HIT, 'Guardian Leap', School.NORMAL, 'A Zulian Guardian lands.',
    f'{_D4}, TK15 heroic (ruling 93): each Guardian leaps at a random player\'s spot every 8 s, 6 yd, 20%, a Lacerate '
    'stack by the script. SV 29 is the leap\'s look on the Guardian (MoveJump).')

frenzy_215736 = _aura_self(
    SPELL_FRENZY, 'Frenzy', [_self_aura_effect(AuraType.MOD_ATTACKSPEED, FRENZY_ATTACK_SPEED_PCT)], FRENZY_MS,
    'The tiger goes into a frenzy.', 'Attack speed increased by $s1%.',
    f'{_D4}: every 30 s in the tiger phase, +50% attack speed for 10 s; Enrage (a soothe or Tranquilizing Shot '
    'removes it, a reward). A copy of 8269\'s role (shared with Venoxis and Renataki: never edited, Df-13).',
    dispel=_DISPEL_ENRAGE, icon=_ICON_FRENZY)

enrage_215737 = _aura_self(
    SPELL_ENRAGE, 'Enrage', [_self_aura_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, ENRAGE_DAMAGE_PCT,
                                               _SCHOOL_MASK_ALL)], -1,
    'The tiger enrages.', 'Damage done increased by $s1%.',
    f'{_D4}: the soft enrage at 20%, +50% damage done for the rest of the fight. Not dispellable.', icon=_ICON_FRENZY)

lost_to_the_tiger_215738 = _aura_self(
    SPELL_LOST_TO_THE_TIGER, 'Lost to the Tiger', [_self_aura_effect(AuraType.MOD_DAMAGE_PERCENT_DONE,
                                                                     HARD_ENRAGE_PCT, _SCHOOL_MASK_ALL)], -1,
    'Thekal is lost to the tiger.', 'Damage done increased by $s1%.',
    f'{_D4}, TK21 (ruling 85): the hard enrage at 7:30 from the pull, +300% damage done on every living member.',
    icon=_ICON_FRENZY)

spirit_rise_215739 = self_visual(
    SPELL_SPIRIT_RISE, 'The Oath Calls', TK_REVIVE,
    f'{_D4}, TK17: a troll spirit rising (SV 7220).')

# Every Physical percent hit and bleed ignores armor (SPELL_ATTR0_CU_IGNORE_ARMOR, D5-D7's convention: the percent is
# exact on cloth and plate; without it Mortal Cleave's 40% lands near 17% on a plate tank).
PHYSICAL_PERCENT_SPELLS = (
    bladestorm_hit_215705, rend_215707, mortal_cleave_215716, pounce_hit_215726, pounce_splash_215727,
    force_punch_hit_215730, roar_215732, lacerate_215733, guardian_leap_hit_215735,
)
for _physical in PHYSICAL_PERCENT_SPELLS:
    custom_attr(_physical, _CU_IGNORE_ARMOR)

# The Guardians' leap look (SV 29) is the jump itself; TK_LEAP is listed for the playtest's eye list.
_UNUSED_LOOKS = (TK_LEAP,)
