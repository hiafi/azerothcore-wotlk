"""
Molten Core build T2: trash kit B's data (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.13; the
Approach tables of docs/dungeons/molten-core-magmadar-rework.md, molten-core-gehennas-rework.md and
molten-core-shazzrah-rework.md). Spells 225960-226039 (`._common` SPELL_SLICES); no creature of its own. The C++ twin
is modules/mod-dungeon-bosses src/MoltenCore/TrashKitsB.cpp (the scripts) and TrashKitsBLogic.h (ids and numbers);
lib/test_mcore_trash_b.py pins both sides. The retired SmartAI rows are rev_trash_b_molten_core.sql.

  225960  Surge             Lava Surger: the 3 s mark on the farthest player (purple ring)
  225961  Surge             Lava Surger: the 3 s windup of the charge
  225962  Surge             Lava Surger: 30% of the reference row on the lane (Physical)
  225963  Surge             Lava Surger: the throw aside, no damage
  225964  Massive Tremor    Molten Destroyer: the 3 s windup
  225965  Massive Tremor    Molten Destroyer: 50% of the reference row in 13 yd, the tank too (Physical)
  225966  Massive Tremor    Molten Destroyer: a 4 s silence on everyone hit
  225967  Fire Blossom      Firewalker: the 6 s channel on one player, rooted
  225968  Fire Blossom      Firewalker: one second's hit, harder each second (Fire)
  225969  Fire Blossom      Firewalker: the sixth hit, 12% (Fire)
  225970  Cone of Fire      Flameguard: the 2 s windup
  225971  Cone of Fire      Flameguard: 50% of the reference row in the cone (Fire)
  225972  Pyroclast Barrage Lava Elemental: the 2 s windup
  225973  Pyroclast Barrage Lava Elemental: 40% of the reference row in a 5 yd circle (Fire)
  225974  Reave            Lava Reaver: the 2 s windup
  225975  Reave            Lava Reaver: 50% (heroic 60%) of the reference row in the half circle (Physical)
  225976  Molten Strike    Lava Reaver: 1% of the tank row a second a stack, 5 stacks at most (Fire)

The six kinds are stock creatures: 12101, 11659, 11666, 11667, 12076 and 12100 only get their script (a ScriptName and
an empty AIName). Their heroic twins and their Fire resistance are the heroic stage's.
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT, RESOLVE_RAW
from lib.dsl.registry import creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    BRAND_SV_MARKER_PURPLE,
    MAG_SV_BREATH,
    TRK_SV_FIRE_BLOSSOM,
    TRK_SV_SURGE,
    TRK_SV_TREMOR_SHAKE,
)

_T2 = 'Molten Core T2'

# --- ids (TrashKitsBLogic.h: the same names; the test pins them) ------------------------------------------------------

SPELL_SURGE_MARK = 225960
SPELL_SURGE_BAR = 225961
SPELL_SURGE_HIT = 225962
SPELL_SURGE_KNOCK = 225963
SPELL_TREMOR_BAR = 225964
SPELL_TREMOR_HIT = 225965
SPELL_TREMOR_LOCK = 225966
SPELL_BLOSSOM_CHANNEL = 225967
SPELL_BLOSSOM_TICK = 225968
SPELL_BLOSSOM_END = 225969
SPELL_CONE_BAR = 225970
SPELL_CONE_HIT = 225971
SPELL_BARRAGE_BAR = 225972
SPELL_BARRAGE_HIT = 225973
SPELL_REAVE_BAR = 225974
SPELL_REAVE_HIT = 225975
SPELL_MOLTEN_STRIKE = 225976

# --- numbers (TrashKitsBLogic.h where it has the name) ----------------------------------------------------------------

SURGE_WARN_MS = 3000
KNOCK_XY = 75                           # as T1's Knock Away (stock 18945): 7.5 yd a second out
KNOCK_Z = 125                           # ... and the middle of its 11 to 14 up
TREMOR_WARN_MS = 3000
TREMOR_LOCK_MS = 4000
BLOSSOM_MS = 6000
CONE_WARN_MS = 2000
BARRAGE_WARN_MS = 2000
REAVE_WARN_MS = 2000
STRIKE_MS = 15000
STRIKE_MAX_STACKS = 5
STRIKE_HUNDREDTHS = 100                 # 1% of the tank row a second a stack

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_MECHANIC_SILENCE = 9
_ATTR1_IS_CHANNELED = 0x00000004
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (client Spell.dbc).
_ICON_SURGE = 457                       # Surge 19196
_ICON_TREMOR = 102                      # Massive Tremor 19129
_ICON_BLOSSOM = 937                     # Fire Blossom 19635
_ICON_CONE = 1197                       # Cone of Fire 19630
_ICON_BARRAGE = 184                     # Pyroclast Barrage 19641
_ICON_REAVE = 277                       # Cleave
_ICON_STRIKE = 856                      # Strike

_SCRIPT_PERIODIC = 'spell_dungeon_refflat_periodic'
_PERCENT = f'{_T2}: a percent of the reference row in hundredths, set by the kit\'s spell_dungeon_refflat_* scripts'
_SCRIPTED = f'{_T2}: the script sets the amount from the reference row (CastCustomSpell)'
_FIXED_PCT = f'{_T2}: a flat percent of the stock spell, not a damage or healing value'


# --- builders (T1's, kept here: a sibling's file is never imported, it would register its rows twice) -----------

def _hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0):
    """One hit on one target with the resolve spell's attribute set; the script passes the amount."""
    row = kit_raw(desc, instant=True, **{**RESOLVE_RAW, 'InterruptFlags': 0, 'PreventionType': 0})
    if visual:
        row['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPTED)],
        spell_icon_id=icon, notes=notes, raw_overrides=row,
    )


def _debuff(spell_id: int, name: str, duration_ms: int, visual: int, text: str, notes: str, *, icon: int,
            more_effects: tuple = (), mechanic: int = 0, **raw):
    """A state on a player: a DUMMY debuff (plus `more_effects`), no dispel, not dodged by an immunity. The mechanic
    that causes it is the registry's or the script's."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY), *more_effects],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, **{
            'SpellVisualID_1': visual, 'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx4': ATTR4_NO_CAST_LOG,
            'AuraInterruptFlags': _AURA_INTERRUPT_CHANGE_MAP, **raw}),
    )


def _dot(spell_id: int, name: str, school: School, hundredths: int, duration_ms: int, desc: str, text: str,
         notes: str, *, icon: int, visual: int, **raw):
    """A debuff that ticks every second for `hundredths` of a percent of the reference row (the tank row on the tank),
    a stack."""
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths,
                        die_sides=0, amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_PERCENT)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(text), instant=True, **{
            'SpellVisualID_1': visual, 'DefenseType': 1, 'InterruptFlags': 0, 'PreventionType': 0,
            'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT,
            'AttributesEx3': ATTR3_IGNORE_CASTER_MODIFIERS, 'AttributesEx4': ATTR4_NO_CAST_LOG,
            'AuraInterruptFlags': _AURA_INTERRUPT_CHANGE_MAP, **raw}),
    )
    scripted_by(s, _SCRIPT_PERIODIC)
    return s


# --- Lava Surger 12101 ------------------------------------------------------------------------------------------------

lava_surger_12101 = creature_template_columns(12101, **add_binding('npc_mcore_lava_surger'))

surge_mark_225960 = _debuff(
    SPELL_SURGE_MARK, 'Surge', SURGE_WARN_MS, BRAND_SV_MARKER_PURPLE, 'It charges at you. Get out of the way.',
    f'{_T2}, Lava Surger: 3 s on the farthest player (8 yd or more); the lane through them is drawn at the same '
    'moment and the charge runs it when the mark ends. The script takes it off. The purple ring.',
    icon=_ICON_SURGE,
)

surge_bar_225961 = cast_bar(
    SPELL_SURGE_BAR, 'Surge', SURGE_WARN_MS, 'Charges in a straight line.',
    f'{_T2}, Lava Surger: the 3 s windup of the charge (the registry\'s lane owns the hit). Must land. Surge\'s '
    'SV 3783.',
    icon=_ICON_SURGE, visual=TRK_SV_SURGE, school=School.NORMAL,
)

surge_hit_225962 = resolve_copy(
    SPELL_SURGE_HIT, 'Surge', School.NORMAL, 'Charges in a straight line.',
    f'{_T2}, Lava Surger: 30% of the reference row on everyone in the 6 yd lane, its own tank too (a lane is not a '
    'frontal). A copy of the resolve spell (Physical).',
    icon=_ICON_SURGE,
)

surge_knock_225963 = spell(
    id=SPELL_SURGE_KNOCK, name='Surge', school=School.NORMAL, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
    effects=[Effect(type=EffectType.KNOCK_BACK, base_points=KNOCK_Z, die_sides=0, misc_value=KNOCK_XY,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT)],
    spell_icon_id=_ICON_SURGE,
    notes=f'{_T2}, Lava Surger: everyone on the lane is thrown about 10 yd (stock Knock Away\'s numbers), no damage '
          'of its own. The script holds it while the landing is lava.',
    raw_overrides=kit_raw('Throws the target aside.', instant=True,
                          **{**RESOLVE_RAW, 'InterruptFlags': 0, 'PreventionType': 0}),
)

# --- Molten Destroyer 11659 -------------------------------------------------------------------------------------------

molten_destroyer_11659 = creature_template_columns(11659, **add_binding('npc_mcore_molten_destroyer'))

tremor_bar_225964 = cast_bar(
    SPELL_TREMOR_BAR, 'Massive Tremor', TREMOR_WARN_MS, 'The ground shakes around it.',
    f'{_T2}, Molten Destroyer: the 3 s windup of the 13 yd circle on it (the registry owns the hit). Must land. '
    'The shake (SV 2643).',
    icon=_ICON_TREMOR, visual=TRK_SV_TREMOR_SHAKE, school=School.NORMAL,
)

tremor_hit_225965 = resolve_copy(
    SPELL_TREMOR_HIT, 'Massive Tremor', School.NORMAL, 'The ground shakes around it.',
    f'{_T2}, Molten Destroyer: 50% of the reference row on everyone within 13 yd of it, its own tank too (he cannot '
    'step out), and the silence of 225966. A copy of the resolve spell (Physical).',
    icon=_ICON_TREMOR,
)

tremor_lock_225966 = _debuff(
    SPELL_TREMOR_LOCK, 'Massive Tremor', TREMOR_LOCK_MS, 0, 'Silenced.',
    f'{_T2}, Molten Destroyer: 4 s of silence on everyone the tremor hit (the registry casts it as the circle\'s '
    'rider). No dispel.',
    icon=_ICON_TREMOR, mechanic=_MECHANIC_SILENCE,
    more_effects=(Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SILENCE, base_points=0,
                         implicit_target_a=TARGET_UNIT_TARGET_ANY),),
)

# --- Firewalker 11666 -------------------------------------------------------------------------------------------------

firewalker_11666 = creature_template_columns(11666, **add_binding('npc_mcore_firewalker'))

blossom_channel_225967 = _debuff(
    SPELL_BLOSSOM_CHANNEL, 'Fire Blossom', BLOSSOM_MS, TRK_SV_FIRE_BLOSSOM, 'Burned by a blossom of fire.',
    f'{_T2}, Firewalker: the 6 s channel on one player, the Firewalker rooted for it (a channel: a kill or the break '
    'ends it). The script lands one hit a second (225968) and the registry\'s circle on it lands the sixth (225969); '
    'the target breaks it by getting 30 yd from the Firewalker. Not interruptible. SV 5360.',
    icon=_ICON_BLOSSOM, InterruptFlags=0, ChannelInterruptFlags=0, PreventionType=0,
    AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
)

blossom_tick_225968 = _hit(
    SPELL_BLOSSOM_TICK, 'Fire Blossom', School.FIRE, 'The blossom burns.',
    f'{_T2}, Firewalker: one second of the channel on its target: 2% of the reference row for the first, then 4, 6, '
    '8 and 10%. The amount is the script\'s.',
    icon=_ICON_BLOSSOM,
)

blossom_end_225969 = resolve_copy(
    SPELL_BLOSSOM_END, 'Fire Blossom', School.FIRE, 'The blossom burns.',
    f'{_T2}, Firewalker: the sixth hit (12% of the reference row), the registry\'s 30 yd circle on the Firewalker '
    'with its target alone eligible: out of the 30 yd it hits nobody, which is what breaking the channel means. A '
    'copy of the resolve spell (Fire).',
    icon=_ICON_BLOSSOM,
)

# --- Flameguard 11667 -------------------------------------------------------------------------------------------------

flameguard_11667 = creature_template_columns(11667, **add_binding('npc_mcore_flameguard'))

cone_bar_225970 = cast_bar(
    SPELL_CONE_BAR, 'Cone of Fire', CONE_WARN_MS, 'Breathes fire in front of it.',
    f'{_T2}, Flameguard: the 2 s windup of the 60 degree, 20 yd cone it turns to a random player for (the registry '
    'owns the hit). Must land. Cone of Fire\'s SV 4062.',
    icon=_ICON_CONE, visual=MAG_SV_BREATH, school=School.FIRE,
)

cone_hit_225971 = resolve_copy(
    SPELL_CONE_HIT, 'Cone of Fire', School.FIRE, 'Breathes fire in front of it.',
    f'{_T2}, Flameguard: 50% of the reference row in the cone, its own tank spared. A copy of the resolve spell '
    '(Fire).',
    icon=_ICON_CONE,
)

# --- Lava Elemental 12076 ---------------------------------------------------------------------------------------------

lava_elemental_12076 = creature_template_columns(12076, **add_binding('npc_mcore_lava_elemental'))

barrage_bar_225972 = cast_bar(
    SPELL_BARRAGE_BAR, 'Pyroclast Barrage', BARRAGE_WARN_MS, 'Hurls rocks of molten stone.',
    f'{_T2}, Lava Elemental: the 2 s windup of the rocks, one on the place of 1 player in 5 (the registry owns the '
    'hits). Must land. No visual of its own: the circles are the read.',
    icon=_ICON_BARRAGE, school=School.FIRE,
)

barrage_hit_225973 = resolve_copy(
    SPELL_BARRAGE_HIT, 'Pyroclast Barrage', School.FIRE, 'Hurls rocks of molten stone.',
    f'{_T2}, Lava Elemental: 40% of the reference row in a 5 yd circle (Weakened), the tank among those it can fall '
    'on. A copy of the resolve spell (Fire).',
    icon=_ICON_BARRAGE,
)

# --- Lava Reaver 12100 ------------------------------------------------------------------------------------------------

lava_reaver_12100 = creature_template_columns(12100, **add_binding('npc_mcore_lava_reaver'))

reave_bar_225974 = cast_bar(
    SPELL_REAVE_BAR, 'Reave', REAVE_WARN_MS, 'Cuts in a half circle in front of it.',
    f'{_T2}, Lava Reaver: the 2 s windup of the half circle (the registry owns the hit). Must land. No visual of '
    'its own.',
    icon=_ICON_REAVE, school=School.NORMAL,
)

reave_hit_225975 = resolve_copy(
    SPELL_REAVE_HIT, 'Reave', School.NORMAL, 'Cuts in a half circle in front of it.',
    f'{_T2}, Lava Reaver: 50% of the reference row in the 180 degree, 10 yd cone (60% on heroic, section 7 #20 A), '
    'its own tank spared and paid with Molten Strike. A copy of the resolve spell (Physical).',
    icon=_ICON_REAVE,
)

molten_strike_225976 = _dot(
    SPELL_MOLTEN_STRIKE, 'Molten Strike', School.FIRE, STRIKE_HUNDREDTHS, STRIKE_MS,
    'Burns for a time. Stacks.', 'Burning. Stacks.',
    f'{_T2}, Lava Reaver: one stack on its tank after every Reave, 1% of the tank row a second a stack for 15 s, 5 '
    'stacks at most; the tanks trade at 3 (the descriptor\'s taunt swap).',
    icon=_ICON_STRIKE, visual=0, CumulativeAura=STRIKE_MAX_STACKS,
)
