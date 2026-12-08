"""
Dire Maul build WP-D13: Guard Slip'kik (14323), "The Trapper", normal and heroic, plus his Da Court move
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D13 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-3-north.md "Guard Slip'kik", GS1-GS13, and Da Court HM11; hub rulings 80-84, 105, 108, 112,
119). WP-D13 owns this file: its spells sit in kSpellsSlipkik 218140-218199 (modules/mod-dungeon-bosses
src/DireMaul/DireMaulRework.h); SlipkikLogic.h names the same ids at the same offsets (lib/test_dire_maul_slipkik.py
pins both sides).

- 14323 Guard Slip'kik: boss_guard_slipkik_rework (boss_columns: SmartAI off, this WP's rev drops his fifteen SmartAI
  rows and the Broken Trap's freeze; HealthModifier for 160,000 on the level 59 elite base 2,961; heroic 260,000 is
  WP-H's). Immunity set -251, the stock -248 plus stun (Mol'dar's): stun immunity added (the spec); the catch holds him
  by SetControlled (rule 8). DamageModifier stays the stock 7.
- 301705 Burning Patch: the heroic Fire trap's patch stalker (KIT_HELPER, the invisible stalker; rule 31: the lasting
  fire outlives him).
- Game objects 301517-301519 (the Ice, Fire and Spring traps, GODI 3073 / 3074 / 7121): hand SQL in this WP's rev
  (gameobject_template, ScriptName go_dm_dwell_object: the disarm is the kit's job object).

Spells. Every shaped hit is a resolve copy the registry fires; a trap sprung by the script (a wire, a throw, a drag)
and the Yank are script hits (exact amount). Every damage spell ignores caster modifiers (rule 2). No kickable cast
(InterruptFlags 0): the Yank and the Gotcha must land.

  218140  Trap Throw              GS1 the toss on him (look)
  218141  Ice Trap                GS1 the Ice Trap's hit, 30% (heroic 40%) (resolve copy, Frost)
  218142  Frozen                  GS1 frozen in place 6 s (root, Magic: the dispel list)
  218143  Fire Trap               GS2 H the Fire trap's hit, 40% (resolve copy, Fire)
  218144  Burning Patch           GS2 H the 6 yd patch's tick, 20% a second (resolve copy, Fire)
  218145  Burning Patch           GS2 H the patch's fire on its stalker, 20 s
  218146  Spring Trap             GS2 H the Spring trap's hit, 30% (resolve copy, Physical)
  218147  Ice Trap                a trap sprung by a wire, a Yank or a throw (script hit, Frost)
  218148  Fire Trap               the same for a Fire trap (script hit, Fire)
  218149  Spring Trap             the same for a Spring trap (script hit, Physical)
  218150  Shield Charge           GS4 the 2 s mark over the marked player
  218151  Shield Charge           GS4 the 6 yd lane's hit, 50% (heroic 70%) (resolve copy, Physical)
  218152  Shield Charge           GS4 the charge on him (SV 4259)
  218153  Yank                    GS5 the 1.5 s bar at the farthest player (the hook and chain)
  218154  Yank                    GS5 the drag's hit, 20% (heroic 30%) (script hit, Physical)
  218155  Gotcha                  GS6 the 3 s wind-up at the frozen player (must land)
  218156  Gotcha                  GS6 the 4 yd circle's hit, 60% (heroic 90%) (resolve copy, Physical)
  218157  Trap Parts              GS7 on a player (stacks, not dispellable, lost on death)
  218158  Disarm Trap             GS7 the player's 3 s use of an armed trap
  218159  Disarmed                GS7 the hidden marker a finished disarm leaves
  218160  Caught                  GS9 frozen in his own trap 6 s (look; the hold is the script's)
  218161  Frenzy                  GS10 normal: +50% attack speed, +30% damage
  218162  Frenzy                  GS10 heroic: +75% attack speed, +40% damage
  218163  Ice Trap                HM11 Da Court: a web trap's hit, 90% (resolve copy, Frost)
  218164  Sprung                  HM11 the last beat: 8 yd round each trap, 90% (resolve copy, Frost)
  218165  Tripwire                HM11 a web wire crossed, 90% (script hit, Frost)
  218166-218199 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, Mechanic, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    GS_CAUGHT,
    GS_CHARGE,
    GS_DISARM,
    GS_FIRE_PATCH,
    GS_FRENZY,
    GS_GOTCHA,
    GS_ICE,
    GS_PARTS,
    GS_YANK,
)

_D13 = 'Dire Maul build WP-D13 (Guard Slip\'kik)'

# --- ids (SlipkikLogic.h SlipkikSpells, SlipkikCreatures: the same names at the same offsets) -------------------------

SLIPKIK = 14323
BURNING_PATCH = 301705              # NPC_FIRE_PATCH

SPELL_TRAP_THROW_LOOK = 218140
SPELL_ICE_TRAP_HIT = 218141
SPELL_ICE_ROOT = 218142
SPELL_FIRE_TRAP_HIT = 218143
SPELL_FIRE_PATCH_HIT = 218144
SPELL_FIRE_PATCH_LOOK = 218145
SPELL_SPRING_TRAP_HIT = 218146
SPELL_ICE_SCRIPT_HIT = 218147
SPELL_FIRE_SCRIPT_HIT = 218148
SPELL_SPRING_SCRIPT_HIT = 218149
SPELL_CHARGE_MARK = 218150
SPELL_CHARGE_HIT = 218151
SPELL_CHARGE_LOOK = 218152
SPELL_YANK_CAST = 218153
SPELL_YANK_HIT = 218154
SPELL_GOTCHA_CAST = 218155
SPELL_GOTCHA_HIT = 218156
SPELL_TRAP_PARTS = 218157
SPELL_DISARM = 218158
SPELL_DISARMED = 218159
SPELL_CAUGHT = 218160
SPELL_FRENZY = 218161
SPELL_FRENZY_HEROIC = 218162
SPELL_COURT_TRAP_HIT = 218163
SPELL_COURT_SPRUNG_HIT = 218164
SPELL_COURT_WIRE_HIT = 218165
SPELLS_USED = 26

# --- numbers (SlipkikLogic.h Tune; the test pins them) ----------------------------------------------------------------

BASE_HP_59_ELITE = 2961             # creature_classlevelstats level 59, class 1, basehp0 (his row)
BOSS_HEALTH = 160000
IMMUNITY_STOCK_PLUS_STUN = -251     # the stock -248 plus stun (Mol'dar's set)
ROOT_MS = 6000                      # ruling 112
FIRE_PATCH_MS = 20000
CHARGE_MARK_MS = 2000
YANK_CAST_MS = 1500
GOTCHA_CAST_MS = 3000
DISARM_CAST_MS = 3000
DISARMED_MARKER_MS = 2000
PARTS_STACK_CEILING = 9             # Tune::kPartsCeiling
CAUGHT_MS = 6000
FRENZY_HASTE_PCT = (50, 75)         # normal, heroic
FRENZY_DAMAGE_PCT = (30, 40)

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_DISPEL_MAGIC = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_INTERRUPT_MOVE_PUSHBACK_INTERRUPT = 15     # InterruptFlags: movement, pushback, the interrupt, the auto attack
_SV_SPRING_BURST = 12200                    # the stock dust kick (WP-V's Spring trap burst)

_SCRIPT_EXACT = f'{_D13}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_PCT = f'{_D13}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_FROST_TRAP = 1393         # Frost Trap (a hunter trap icon)
_ICON_FIRE = 18                 # Fire Nova (generic fire)
_ICON_SHIELD_CHARGE = 1584      # Shield Charge 15749
_ICON_CHAIN = 1                 # generic: no stock hook icon checked (cosmetic)
_ICON_STRIKE = 34               # Strike 15580
_ICON_PARTS = 1                 # generic (cosmetic)
_ICON_FRENZY = 2091             # Frenzy 8269
_ICON_FROST = 1                 # generic (cosmetic)


# --- helpers ----------------------------------------------------------------------------------------------------------

def _script_hit(*, spell_id: int, name: str, school: School, desc: str, notes: str, icon: int):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank), single target, with the resolve attribute set: no threat, always hits, cannot crit,
    ignores his modifiers and line of sight (the Hydrospawn D2 pattern)."""
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=kit_raw(desc, **RESOLVE_RAW),
    )


def _look(*, spell_id: int, name: str, visual: int, notes: str, icon: int, aura_ms: int, school: School):
    """A lasting look its owner casts on itself (triggered): a DUMMY aura, DO_NOT_DISPLAY | DO_NOT_LOG."""
    return spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=aura_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _bar_at(*, spell_id: int, name: str, cast_ms: int, desc: str, notes: str, icon: int, visual: int, school: School):
    """A named no-effect bar he casts at a player (the beam or the wind-up points at them) and must finish (the
    registry shape or the script owns the hit): not interruptible (InterruptFlags 0, PreventionType 0), his swing
    timer left alone, line of sight ignored."""
    raw = kit_raw(desc, InterruptFlags=0, PreventionType=0, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | _ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, cast_time_ms=cast_ms, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _pct_effect(aura: int, pct: int, misc: int = 0):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=pct - 1, die_sides=1, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)


def _frenzy(spell_id: int, heroic: bool):
    haste = FRENZY_HASTE_PCT[1 if heroic else 0]
    damage = FRENZY_DAMAGE_PCT[1 if heroic else 0]
    which = 'heroic' if heroic else 'normal'
    return spell(
        id=spell_id, name='Frenzy', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[_pct_effect(AuraType.MOD_MELEE_HASTE, haste),
                 _pct_effect(AuraType.MOD_DAMAGE_PERCENT_DONE, damage, _SCHOOL_MASK_ALL)],
        spell_icon_id=_ICON_FRENZY,
        notes=f'{_D13}, GS10 ({which}): out of his own trap he goes into his Frenzy for the rest of the fight: '
              f'{haste}% more attack speed and {damage}% more damage ("No more clever! SLIP\'KIK SMASH!" and the stock '
              'emote). His own aura (AddAura): not dispellable, not purgeable (rule 8). V GS_FRENZY (SV 870, Frenzy '
              '8269\'s look).',
        raw_overrides=kit_raw('Goes into a frenzy.', 'Attack speed increased by $s1%. Damage increased by $s2%.',
                              instant=True, SpellVisualID_1=GS_FRENZY, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the creatures ----------------------------------------------------------------------------------------------------

guard_slipkik_14323 = creature_template_columns(
    SLIPKIK, **boss_columns('boss_guard_slipkik_rework', health_modifier(BASE_HP_59_ELITE, BOSS_HEALTH),
                            CreatureImmunitiesId=IMMUNITY_STOCK_PLUS_STUN),
)

burning_patch_301705 = creature_template(
    BURNING_PATCH, 'Burning Patch',
    **{**KIT_HELPER, 'minlevel': 59, 'maxlevel': 59, 'rank': 0, 'unit_class': 1},
)
creature_model(BURNING_PATCH, display_id=DISPLAY_INVISIBLE_STALKER)

# --- GS1 Ice Trap, GS2 Three Kinds ------------------------------------------------------------------------------------

trap_throw_look_218140 = self_visual(
    SPELL_TRAP_THROW_LOOK, 'Trap Throw', 0,
    f'{_D13}, GS1: his toss as a trap lands (no throw look found yet, hub gap 20: the trap object and the registry '
    'ring carry it; a WP-V request if one is found). Visual only.',
    icon=_ICON_FROST_TRAP,
)

ice_trap_hit_218141 = resolve_copy(
    SPELL_ICE_TRAP_HIT, 'Ice Trap', School.FROST, 'Snapped shut on a careless foot.',
    f'{_D13}, GS1: a player who touches an armed Ice Trap (4 yd, armed 2 s after the throw; a registry Mine, tag 576): '
    '30% (heroic 40%) of the reference row, the tank row on the tank, and the root 218142 (the registry\'s rider). '
    'Copy of the resolve spell (Frost).',
    icon=_ICON_FROST_TRAP,
)

ice_root_218142 = spell(
    id=SPELL_ICE_ROOT, name='Frozen', school=School.FROST, dispel=_DISPEL_MAGIC, mechanic=Mechanic.ROOT,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=ROOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0, mechanic=Mechanic.ROOT,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_FROST_TRAP,
    notes=f'{_D13}, GS1 (ruling 112): frozen in place 6 s by an Ice Trap (they can still act). Magic: a dispel frees '
          'them and is never needed (the dispel list, priority 1). While it holds he walks over for the Gotcha (GS6); '
          'a dispel or the ice running out before he arrives saves them. Mechanic Root and not NO_IMMUNITIES, so a '
          'root immunity is a reward. Also Da Court\'s web (HM11). V GS_ICE (SV 4499). AuraInterruptFlags CHANGE_MAP.',
    raw_overrides=kit_raw('Frozen in a trap.', 'Rooted.', CastingTimeIndex=1, SpellVisualID_1=GS_ICE,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

fire_trap_hit_218143 = resolve_copy(
    SPELL_FIRE_TRAP_HIT, 'Fire Trap', School.FIRE, 'A trap bursts into flame.',
    f'{_D13}, GS2 heroic: a player who touches an armed Fire trap (red, tag 577): 40% of the reference row, the tank '
    'row on the tank; the trap leaves the burning patch (218144). Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

fire_patch_hit_218144 = resolve_copy(
    SPELL_FIRE_PATCH_HIT, 'Burning Patch', School.FIRE, 'The ground burns.',
    f'{_D13}, GS2 heroic: the 6 yd patch a Fire trap leaves for 20 s, a tick a second: 20% of the reference row, the '
    'tank row on the tank (a lingering Zone on its stalker 301705, tag 578). Copy of the resolve spell (Fire).',
    icon=_ICON_FIRE,
)

fire_patch_look_218145 = _look(
    spell_id=SPELL_FIRE_PATCH_LOOK, name='Burning Patch', visual=GS_FIRE_PATCH, icon=_ICON_FIRE, school=School.FIRE,
    aura_ms=FIRE_PATCH_MS,
    notes=f'{_D13}, GS2 heroic: the patch\'s fire on its Burning Patch 301705 for 20 s (V GS_FIRE_PATCH, SV 90900, '
          'the 6 yd lasting fire), under the registry\'s red circle. Look only.',
)

spring_trap_hit_218146 = resolve_copy(
    SPELL_SPRING_TRAP_HIT, 'Spring Trap', School.NORMAL, 'A trap springs and throws.',
    f'{_D13}, GS2 heroic: a player who touches an armed Spring trap (yellow, tag 579): 30% of the reference row, the '
    'tank row on the tank, then the script throws them 20 yd the way they were moving (shortened at the walls; traps '
    'and wires on the way are sprung on them). Copy of the resolve spell (Physical).',
    icon=_ICON_FROST_TRAP, visual=_SV_SPRING_BURST,
)

ice_script_hit_218147 = _script_hit(
    spell_id=SPELL_ICE_SCRIPT_HIT, name='Ice Trap', school=School.FROST, icon=_ICON_FROST_TRAP,
    desc='Snapped shut on a careless foot.',
    notes=f'{_D13}, GS3 / GS4 / GS5: an Ice Trap sprung on a player by the script (a wire crossed, a Charge or Spring '
          'throw or a Yank drag across it): the Ice Trap\'s 30% (heroic 40%) and the root 218142. No registry shape, '
          'no tag.',
)

fire_script_hit_218148 = _script_hit(
    spell_id=SPELL_FIRE_SCRIPT_HIT, name='Fire Trap', school=School.FIRE, icon=_ICON_FIRE,
    desc='A trap bursts into flame.',
    notes=f'{_D13}, GS3 / GS4 / GS5 heroic: a Fire trap sprung on a player by the script: 40% and the burning patch '
          'at the trap. No registry shape, no tag.',
)

spring_script_hit_218149 = _script_hit(
    spell_id=SPELL_SPRING_SCRIPT_HIT, name='Spring Trap', school=School.NORMAL, icon=_ICON_FROST_TRAP,
    desc='A trap springs and throws.',
    notes=f'{_D13}, GS3 / GS4 / GS5 heroic: a Spring trap sprung on a player by the script: 30%; a wire crossed on '
          'foot also throws them 20 yd the way they were moving (a player already in the air is not thrown again). '
          'No registry shape, no tag.',
)

# --- GS4 Shield Charge ------------------------------------------------------------------------------------------------

charge_mark_218150 = spell(
    id=SPELL_CHARGE_MARK, name='Shield Charge', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CHARGE_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHIELD_CHARGE,
    notes=f'{_D13}, GS4: the 2 s mark on the player he charges at (a random player at least 4 yd from him). The 6 yd '
          'lane to their spot is the registry\'s (tag 581). Not dispellable (rule 27).',
    raw_overrides=kit_raw('Slip\'kik is about to charge you.', 'Slip\'kik is charging at you. Step out of the lane.',
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

charge_hit_218151 = resolve_copy(
    SPELL_CHARGE_HIT, 'Shield Charge', School.NORMAL, 'Run down by a charging ogre.',
    f'{_D13}, GS4: the 6 yd lane from him to the marked player\'s spot: 50% (heroic 70%) of the reference row to every '
    'player in it, the tank included; the script throws each one 15 yd on down the lane (into whatever lies there). '
    'Copy of the resolve spell (Physical).',
    icon=_ICON_SHIELD_CHARGE,
)

charge_look_218152 = self_visual(
    SPELL_CHARGE_LOOK, 'Shield Charge', GS_CHARGE,
    f'{_D13}, GS4: the charge on him (V GS_CHARGE, SV 4259). Visual only.',
    icon=_ICON_SHIELD_CHARGE,
)

# --- GS5 Yank ---------------------------------------------------------------------------------------------------------

yank_cast_218153 = _bar_at(
    spell_id=SPELL_YANK_CAST, name='Yank', cast_ms=YANK_CAST_MS, icon=_ICON_CHAIN, visual=GS_YANK,
    school=School.NORMAL, desc='Swings a ball and chain at the farthest foe.',
    notes=f'{_D13}, GS5: the 1.5 s bar at the farthest player (the hook and chain, V GS_YANK, SV 11055: Scourge '
          'Hook\'s iron chain beam), with the registry\'s line (tag 585, no damage). Not kickable: the drag (218154) '
          'is the script\'s.',
)

yank_hit_218154 = _script_hit(
    spell_id=SPELL_YANK_HIT, name='Yank', school=School.NORMAL, icon=_ICON_CHAIN,
    desc='Dragged in by a ball and chain.',
    notes=f'{_D13}, GS5: the farthest player dragged to 2.5 yd in front of him: 20% (heroic 30%) of the reference row; '
          'every trap and wire on the drag is sprung on them. Not avoidable: the group keeps the line clear (the '
          'bots\' standing clear line, tag 582).',
)

# --- GS6 Gotcha -------------------------------------------------------------------------------------------------------

gotcha_cast_218155 = _bar_at(
    spell_id=SPELL_GOTCHA_CAST, name='Gotcha', cast_ms=GOTCHA_CAST_MS, icon=_ICON_STRIKE, visual=0,
    school=School.NORMAL, desc='Winds up an overhead blow.',
    notes=f'{_D13}, GS6: the 3 s wind-up at a player frozen by his Ice Trap ("Gotcha! Slip\'kik so smart."). Not '
          'kickable: the 4 yd circle (218156) is the registry\'s (tag 584). A taunt does nothing until it lands.',
)

gotcha_hit_218156 = resolve_copy(
    SPELL_GOTCHA_HIT, 'Gotcha', School.NORMAL, 'An overhead blow on a frozen foe.',
    f'{_D13}, GS6: the 4 yd circle on the frozen player\'s spot: 60% (heroic 90%) of the reference row to every player '
    'in it, the tank included. Copy of the resolve spell (Physical). V GS_GOTCHA (SV 8083) on the hit.',
    icon=_ICON_STRIKE, visual=GS_GOTCHA,
)

# --- GS7 Take a trap apart, GS8 Knot's repair -------------------------------------------------------------------------

trap_parts_218157 = spell(
    id=SPELL_TRAP_PARTS, name='Trap Parts', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_PARTS,
    notes=f'{_D13}, GS7 / GS8: a part of his trap on the player who took it apart, a stack a trap (ceiling 9). Lost on '
          'death (a plain aura) and on a wipe (the script). A carrier within 6 yd of Knot hands every stack over; at '
          'three Knot repairs the Broken Trap. Not dispellable, not cancelable. V GS_PARTS (the wrench in the hand).',
    raw_overrides=kit_raw('Holding a part of Slip\'kik\'s trap.', 'Carrying trap parts. Bring them to Knot.',
                          instant=True, SpellVisualID_1=GS_PARTS, CumulativeAura=PARTS_STACK_CEILING,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

disarm_218158 = spell(
    id=SPELL_DISARM, name='Disarm Trap', school=School.NORMAL, dispel=0, mechanic=0, attributes=0,
    cast_time_ms=DISARM_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=SPELL_DISARMED,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FROST_TRAP,
    notes=f'{_D13}, GS7: the human\'s 3 s use of an armed trap (any kind; also Da Court\'s web traps). The trap '
          'object\'s gossip (go_dm_dwell_object, a DungeonKit::JobObjectAI armed by the fight\'s ObjectJobs) makes the '
          'player cast it on themselves, not triggered: the bar shows; moving, a pushback or an interrupt breaks it '
          '(InterruptFlags 15). Finished, it triggers the marker 218159; the job\'s poll finds it on a player within '
          '7 yd of the trap (its 4 yd plus 3 beside it) and takes the trap apart. Bots never do it (ruling 105). '
          'V GS_DISARM (SV 252, Disarm Trap\'s pose). Kit Forge the Chain 217225 is the pattern.',
    raw_overrides=kit_raw('Take the trap apart.', SpellVisualID_1=GS_DISARM,
                          InterruptFlags=_INTERRUPT_MOVE_PUSHBACK_INTERRUPT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

disarmed_218159 = spell(
    id=SPELL_DISARMED, name='Disarmed', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=DISARMED_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FROST_TRAP,
    notes=f'{_D13}, GS7: the hidden 2 s DUMMY marker a finished Disarm Trap 218158 leaves on the player. '
          'DungeonKit::ObjectJobs polls it every 250 ms on the trap\'s users and removes it when it counts the job. '
          'No effect, not shown.',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- GS9 Caught, GS10 Frenzy ------------------------------------------------------------------------------------------

caught_218160 = _look(
    spell_id=SPELL_CAUGHT, name='Caught', visual=GS_CAUGHT, icon=_ICON_FROST, school=School.FROST, aura_ms=CAUGHT_MS,
    notes=f'{_D13}, GS9: frozen in his own trap 6 s ("Doh!"). The look only (V GS_CAUGHT, SV 6663: Ice Lock 22856\'s '
          'frost nova and ice tint); the hold is the script\'s SetControlled stun (rule 8: he is stun immune).',
)

frenzy_218161 = _frenzy(SPELL_FRENZY, heroic=False)
frenzy_heroic_218162 = _frenzy(SPELL_FRENZY_HEROIC, heroic=True)

# --- HM11 Da Court's web ----------------------------------------------------------------------------------------------

court_trap_hit_218163 = resolve_copy(
    SPELL_COURT_TRAP_HIT, 'Ice Trap', School.FROST, 'Snapped shut on a careless foot.',
    f'{_D13}, HM11 (Da Court, MOVE_SLIPKIK_WEB): a web trap touched (4 yd, armed 2 s after the throw; tag 626): 90% of '
    'the reference row, the tank row on the tank, and the root 218142 (a move run with hardMode false: 30% / 40%). '
    'Copy of the resolve spell (Frost).',
    icon=_ICON_FROST_TRAP,
)

court_sprung_hit_218164 = resolve_copy(
    SPELL_COURT_SPRUNG_HIT, 'Sprung', School.FROST, 'Every trap goes off at once.',
    f'{_D13}, HM11: the last beat (after "Watch your feet. Heh."): 8 yd round every web trap still standing, 90% of '
    'the reference row to every player inside, the tank included (tag 628). Copy of the resolve spell (Frost). '
    'V GS_ICE (SV 4499) burst.',
    icon=_ICON_FROST_TRAP, visual=GS_ICE,
)

court_wire_hit_218165 = _script_hit(
    spell_id=SPELL_COURT_WIRE_HIT, name='Tripwire', school=School.FROST, icon=_ICON_FROST_TRAP,
    desc='A tripwire springs two traps at once.',
    notes=f'{_D13}, HM11: a player who crosses a live web wire (on foot, thrown or dragged) springs its two traps on '
          'themselves: one 90% hit and the root 218142; both traps and their wires are gone. No registry shape.',
)
