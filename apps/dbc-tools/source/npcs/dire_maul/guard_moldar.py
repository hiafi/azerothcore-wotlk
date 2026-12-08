"""
Dire Maul build WP-D10: Guard Mol'dar (14326), "The Door and Moxie", normal and heroic, plus his Da Court moves
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D10 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-3-north.md "Guard Mol'dar", GM1-GM8, and Da Court HM8 / HM10; hub rulings 61-68). WP-D10 owns
this file: its spells sit in kSpellsMoldar 217960-218019 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h);
MoldarLogic.h names the same ids at the same offsets (lib/test_dire_maul_moldar.py pins both sides).

- 14326 Guard Mol'dar: boss_guard_moldar_rework (boss_columns: SmartAI off, this WP's rev drops his eight SmartAI rows;
  HealthModifier for 100,000 on the level 59 elite base 2,961; heroic 150,000 is WP-H's; his stock immunity set -248
  with stun added, which is set -251: the pillar stun and the knee are his own script state). DamageModifier stays the
  stock 7 (GM8: his stock melee and Strike).
- Game objects 301510 (the pillar) and 301511 (its rubble): hand SQL in this WP's rev (gameobject_template); the script
  places the six pillars on section 7 #20 A's ring and turns a crumbled one to rubble.

Spells. His hits are a percent of the reference row (the tank row on the tank). Every damage spell ignores caster
modifiers (rule 2). The kick table (s3.5): none kickable; Shield Charge and Shield Bash must land (InterruptFlags 0).

  217960  Shield Charge           GM2 the 2 s mark over the marked player (not dispellable)
  217961  Shield Charge           GM2 the lane's hit, 50% (heroic 80%): a script hit (exact amount, single target)
  217962  Shield Charge           GM2 the charge's look on him (SV 4259)
  217963  Into the Pillar         GM3 the crash (SV 8083)
  217964  Dazed                   GM3 the 4 s stun shown on him (DUMMY; the stun is script state, rule 8)
  217965  Shield Bash             GM4 his 2 s bar (Physical, not kickable)
  217966  Shield Bash             GM4 the 8 yd half circle's hit, 50% (heroic 70%) (resolve copy, Physical)
  217967  Shield Bash             GM4 normal: a cast stopped, its school locked 4 s (INTERRUPT_CAST, the rider)
  217968  Shield Bash             GM4 heroic: 6 s
  217969  Moxie                   GM5 normal: +20% damage and attack speed a stack (3 stacks at most)
  217970  Moxie                   GM5 heroic: +25% a stack
  217971  On a Knee               GM5 the 3 s knee shown on him (DUMMY; SV 6859)
  217972  The Door                GM1 the tooltip on him (DUMMY; the cut is the script's)
  217973  Da Door Is Broken       GM6 normal frenzy: +50% attack speed, +30% damage
  217974  Da Door Is Broken       GM6 heroic frenzy: +75% attack speed, +40% damage
  217975  Not Done Yet            GM6 the break heal past full health (MOD_INCREASE_HEALTH, amount from the script)
  217976  The Door Cracks         GM1 / GM6 the crack and the break (SV 32)
  217977  Shield Charge           HM8 Da Court: the 8 yd lane's hit, 90% (resolve copy, Physical)
  217978  Stomp                   HM10 Da Court: the full Stomp's hit, 90% (resolve copy, Physical)
  217979  Da Door                 HM10 Da Court: the Door planted (SV 8097)
  217980-218019 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    RESOLVE_RAW,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    GM_BASH,
    GM_BREAK,
    GM_BREAK_2,
    GM_CHARGE,
    GM_KNEE,
    GM_MARK,
    GM_MOXIE,
    GM_PILLAR_HIT,
    GM_PILLAR_HIT_2,
)

_D10 = 'Dire Maul build WP-D10 (Guard Mol\'dar)'

# --- ids (MoldarLogic.h MoldarSpells, MoldarGameObjects: the same names at the same offsets) --------------------------

MOLDAR = 14326
GO_PILLAR = 301510
GO_RUBBLE = 301511

SPELL_CHARGE_MARK = 217960
SPELL_CHARGE_HIT = 217961
SPELL_CHARGE_LOOK = 217962
SPELL_PILLAR_HIT_LOOK = 217963
SPELL_DAZED = 217964
SPELL_BASH_CAST = 217965
SPELL_BASH_HIT = 217966
SPELL_BASH_LOCK = 217967
SPELL_BASH_LOCK_HEROIC = 217968
SPELL_MOXIE = 217969
SPELL_MOXIE_HEROIC = 217970
SPELL_KNEE = 217971
SPELL_THE_DOOR = 217972
SPELL_DOOR_FRENZY = 217973
SPELL_DOOR_FRENZY_HEROIC = 217974
SPELL_DOOR_OVERHEAL = 217975
SPELL_DOOR_CRACK_LOOK = 217976
SPELL_COURT_LANE_HIT = 217977
SPELL_COURT_STOMP_HIT = 217978
SPELL_COURT_DOOR_LOOK = 217979
SPELLS_USED = 20

# --- numbers (MoldarLogic.h Tune; the test pins them) -----------------------------------------------------------------

BASE_HP_59_ELITE = 2961             # creature_classlevelstats level 59, class 1, basehp0 (his row)
# His stock set -248 with STUN added is the stock set -251 (mechanics 0x248B375B | 0x800 = 0x248B3F5B; the D1 Zevrim
# set): the spec adds stun immunity and keeps the rest (silence and distract included), so the kit's 1972 is not used.
IMMUNITY_STOCK_PLUS_STUN = -251
BOSS_HEALTH = 100000
CHARGE_MARK_MS = 2000
DAZED_MS = 4000
BASH_CAST_MS = 2000
BASH_LOCK_MS = 4000
BASH_LOCK_HEROIC_MS = 6000
MOXIE_PCT = 20
MOXIE_HEROIC_PCT = 25
MOXIE_STACKS = 3                    # heroic rises three times (normal twice)
KNEE_MS = 3000
FRENZY_HASTE_PCT = 50
FRENZY_DAMAGE_PCT = 30
FRENZY_HASTE_HEROIC_PCT = 75
FRENZY_DAMAGE_HEROIC_PCT = 40

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_FLAGS_EXTRA_NO_XP = 0x40

_SCRIPT_PCT = f'{_D10}: a flat percent modifier, not a damage value'
_SCRIPT_EXACT = f'{_D10}: an exact amount from the script (CastCustomSpell base point 0, RefFlatOn)'
_SCRIPT_AMOUNT = f'{_D10}: an amount the script sets (the heal past full health)'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_SHIELD_CHARGE = 457       # Shield Charge 15749
_ICON_SHIELD_BASH = 280         # Shield Bash 11972
_ICON_FRENZY = 95               # Frenzy 8269
_ICON_STUN = 25                 # Concussion Blow 12809 (a stun)
_ICON_STOMP = 129               # War Stomp 20549
_ICON_MOXIE = 1690              # Mol'dar's Moxie 22818


def _script_hit(*, spell_id: int, name: str, desc: str, notes: str, icon: int, visual: int = 0):
    """A hit whose amount the script sets (CastCustomSpell base point 0, DieSides 0: exact; RefFlatOn of the reference
    row, the tank row on the tank), single target, with the resolve attribute set: no threat, always hits, cannot crit,
    ignores his modifiers and line of sight (the Hydrospawn D2 pattern)."""
    raw = kit_raw(desc, **RESOLVE_RAW)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=School.NORMAL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ENEMY, potency_excluded=_SCRIPT_EXACT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _self_aura(*, spell_id: int, name: str, duration_ms: int, desc: str, aura_desc: str, notes: str, icon: int,
               effects: list, visual: int = 0, stacks: int = 0):
    """An aura he casts on himself (triggered): no immunity strips it (rule 8: NO_IMMUNITIES, Dispel none, not
    purgeable)."""
    raw = kit_raw(desc, aura_desc, instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _pct_aura(aura: int, pct: int, misc: int = 0):
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=pct - 1, die_sides=1, misc_value=misc,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)


def _lock(spell_id: int, lock_ms: int, which: str):
    """GM4's rider: the engine's SPELL_EFFECT_INTERRUPT_CAST stops a spell being cast and locks its school for the
    spell's duration (no script cooldown call: the upstream SpellHistory sync leaves it alone)."""
    return spell(
        id=spell_id, name='Shield Bash', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=lock_ms,
        effects=[Effect(type=EffectType.INTERRUPT_CAST, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_SHIELD_BASH,
        notes=f'{_D10}, GM4 {which}: cast on every player the Bash\'s half circle hits (the registry rider); a spell '
              f'being cast is stopped and its school locked {lock_ms // 1000} s (the spell\'s duration). Nothing for '
              'a player not casting.',
        raw_overrides=kit_raw('Interrupts spellcasting.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- the boss ---------------------------------------------------------------------------------------------------------

guard_moldar_14326 = creature_template_columns(
    MOLDAR, **boss_columns('boss_guard_moldar_rework', health_modifier(BASE_HP_59_ELITE, BOSS_HEALTH),
                           CreatureImmunitiesId=IMMUNITY_STOCK_PLUS_STUN),
)

# --- GM2 Shield Charge ------------------------------------------------------------------------------------------------

charge_mark_217960 = spell(
    id=SPELL_CHARGE_MARK, name='Shield Charge', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=CHARGE_MARK_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SHIELD_CHARGE,
    notes=f'{_D10}, GM2: the 2 s mark over the player he charges (heroic Battering Ram: 1.5 s on each chained one; the '
          'script sets the duration). The lane follows the marked player until the charge; a standing pillar between '
          'them stops him (GM3). Not dispellable (rule 27). The bots\' lane excludes the bearer (it baits instead). '
          'V GM_MARK (the shipped blue cat mark).',
    raw_overrides=kit_raw('Marked for a Shield Charge.', 'Mol\'dar charges here. Put a pillar between you.',
                          instant=True, SpellVisualID_1=GM_MARK, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

charge_hit_217961 = _script_hit(
    spell_id=SPELL_CHARGE_HIT, name='Shield Charge', icon=_ICON_SHIELD_CHARGE,
    desc='Run down by a charging ogre.',
    notes=f'{_D10}, GM2: everyone in the 6 yd lane from him to where he stops (the marked player\'s spot, or short of '
          'the pillar he hits): 50% (heroic 80%) of the reference row, the tank row on the tank, and an 8 yd '
          'knockback out of the lane (s7 #31 d; shortened to the floor, the script). A script hit (the lane is judged '
          'where he stops, past the registry line: tag 551, heroic chain 552).',
)

charge_look_217962 = self_visual(
    SPELL_CHARGE_LOOK, 'Shield Charge', GM_CHARGE,
    f'{_D10}, GM2 / HM8: the charge on him (V GM_CHARGE, SV 4259). Visual only.',
    icon=_ICON_SHIELD_CHARGE,
)

# --- GM3 Into the pillar ----------------------------------------------------------------------------------------------

pillar_hit_look_217963 = self_visual(
    SPELL_PILLAR_HIT_LOOK, 'Into the Pillar', GM_PILLAR_HIT,
    f'{_D10}, GM3: he crashes into a pillar, which crumbles to rubble (V GM_PILLAR_HIT, SV 8083). Visual only.',
    icon=_ICON_STUN,
)

dazed_217964 = _self_aura(
    spell_id=SPELL_DAZED, name='Dazed', duration_ms=DAZED_MS, icon=_ICON_STUN,
    desc='Stunned by a pillar.', aura_desc='Stunned. The Door is down: nothing is cut.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    notes=f'{_D10}, GM3: shown on him for the 4 s after a pillar (a DUMMY: the stun itself is SetControlled script '
          'state, rule 8, so his stun immunity never strips it). While it lasts the Door cuts nothing.',
)

# --- GM4 Shield Bash --------------------------------------------------------------------------------------------------

bash_cast_217965 = cast_bar(
    SPELL_BASH_CAST, 'Shield Bash', BASH_CAST_MS, 'Bashes everything in front of him.',
    f'{_D10}, GM4: his 2 s bar at 6 s, then every 12 s. Physical, not kickable (it must land). The 8 yd half circle '
    '(217966) is the registry\'s, registered with the bar (tag 554); the tank is in it too.',
    icon=_ICON_SHIELD_BASH, visual=GM_BASH,
)

bash_hit_217966 = resolve_copy(
    SPELL_BASH_HIT, 'Shield Bash', School.NORMAL, 'Bashed by a door-sized shield.',
    f'{_D10}, GM4: the 8 yd half circle in front of him, 50% (heroic 70%) of the reference row to every player in it, '
    'the tank included; rider 217967 / 217968 (a spell being cast stopped, its school locked). Copy of the resolve '
    'spell (Physical).',
    icon=_ICON_SHIELD_BASH,
)

bash_lock_217967 = _lock(SPELL_BASH_LOCK, BASH_LOCK_MS, 'normal')
bash_lock_heroic_217968 = _lock(SPELL_BASH_LOCK_HEROIC, BASH_LOCK_HEROIC_MS, 'heroic')

# --- GM5 Moxie --------------------------------------------------------------------------------------------------------

moxie_217969 = _self_aura(
    spell_id=SPELL_MOXIE, name='Moxie', duration_ms=-1, icon=_ICON_MOXIE, visual=GM_MOXIE, stacks=MOXIE_STACKS,
    desc='He will not stay down.', aura_desc='Damage and attack speed increased by $s1%.',
    effects=[_pct_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, MOXIE_PCT, _SCHOOL_MASK_ALL),
             _pct_aura(AuraType.MOD_MELEE_HASTE, MOXIE_PCT)],
    notes=f'{_D10}, GM5 normal: a stack each time he gets up (twice): +20% damage and attack speed a stack. His '
          'Shield Charge comes 3 s sooner a stack (the script). His registry hits ignore it (rule 2): his melee and '
          'Strike only. V GM_MOXIE (SV 6682).',
)

moxie_heroic_217970 = _self_aura(
    spell_id=SPELL_MOXIE_HEROIC, name='Moxie', duration_ms=-1, icon=_ICON_MOXIE, visual=GM_MOXIE,
    stacks=MOXIE_STACKS,
    desc='He will not stay down.', aura_desc='Damage and attack speed increased by $s1%.',
    effects=[_pct_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, MOXIE_HEROIC_PCT, _SCHOOL_MASK_ALL),
             _pct_aura(AuraType.MOD_MELEE_HASTE, MOXIE_HEROIC_PCT)],
    notes=f'{_D10}, GM5 heroic: a stack each time he gets up (three times): +25% damage and attack speed a stack, and '
          'each stack adds a charge to his Battering Ram chain (the script).',
)

knee_217971 = _self_aura(
    spell_id=SPELL_KNEE, name='On a Knee', duration_ms=KNEE_MS, icon=_ICON_STUN, visual=GM_KNEE,
    desc='Down, but not done.', aura_desc='On a knee. The Door lies open: all damage goes to it.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    notes=f'{_D10}, GM5: shown for the 3 s on a knee (the hold is script state; his stand state kneels). All damage '
          'goes to the Door; he gets up at 30% with a Moxie stack. V GM_KNEE (SV 6859).',
)

# --- GM1 The Door, GM6 the break --------------------------------------------------------------------------------------

the_door_217972 = _self_aura(
    spell_id=SPELL_THE_DOOR, name='The Door', duration_ms=-1, icon=_ICON_SHIELD_BASH,
    desc='Nothing gets past the Door.',
    aura_desc='Attacks from in front of him deal 90% less damage. The Door takes the rest; it is shown on his power '
              'bar.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    notes=f'{_D10}, GM1: on him while the Door is whole (a DUMMY: the 90% cut from his front half and its transfer '
          'to the Door are DamageTaken in the script). The Door\'s pool (90,000 / 150,000) is his power bar '
          '(s7 #33 f).',
)

door_frenzy_217973 = _self_aura(
    spell_id=SPELL_DOOR_FRENZY, name='Da Door Is Broken', duration_ms=-1, icon=_ICON_FRENZY, visual=GM_BREAK,
    desc='MOL\'DAR SMASH!', aura_desc='Attack speed increased by $s1%. Damage increased by $s2%.',
    effects=[_pct_aura(AuraType.MOD_MELEE_HASTE, FRENZY_HASTE_PCT),
             _pct_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, FRENZY_DAMAGE_PCT, _SCHOOL_MASK_ALL)],
    notes=f'{_D10}, GM6 normal: the rest of the fight once the Door breaks: +50% attack speed, +30% damage, on top of '
          'his Moxie (the stock Frenzy 8269 folded in, hub ruling 64). V GM_BREAK (SV 870).',
)

door_frenzy_heroic_217974 = _self_aura(
    spell_id=SPELL_DOOR_FRENZY_HEROIC, name='Da Door Is Broken', duration_ms=-1, icon=_ICON_FRENZY, visual=GM_BREAK,
    desc='MOL\'DAR SMASH!', aura_desc='Attack speed increased by $s1%. Damage increased by $s2%.',
    effects=[_pct_aura(AuraType.MOD_MELEE_HASTE, FRENZY_HASTE_HEROIC_PCT),
             _pct_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, FRENZY_DAMAGE_HEROIC_PCT, _SCHOOL_MASK_ALL)],
    notes=f'{_D10}, GM6 heroic: +75% attack speed, +40% damage (hub ruling 68).',
)

door_overheal_217975 = _self_aura(
    spell_id=SPELL_DOOR_OVERHEAL, name='Not Done Yet', duration_ms=-1, icon=_ICON_FRENZY,
    desc='Healed past his full health.', aura_desc='Maximum health increased by $s1.',
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_INCREASE_HEALTH, base_points=0,
                    die_sides=0, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_AMOUNT)],
    notes=f'{_D10}, GM6: the part of the break heal (30% of his health a rise not used yet, hub ruling 67) that goes '
          'past full health: the script casts it with that amount (CastCustomSpell), which raises his maximum and his '
          'health together; the rest of the heal is SetHealth. Removed on reset, evade, death and yield.',
)

door_crack_look_217976 = self_visual(
    SPELL_DOOR_CRACK_LOOK, 'The Door Cracks', GM_BREAK_2,
    f'{_D10}, GM1 / GM6: the Door cracks (two thirds, one third) and breaks (V GM_BREAK_2, SV 32). Visual only.',
    icon=_ICON_SHIELD_BASH,
)

# --- Da Court (HM8, HM10): his moves through HenchmanMoves.h ----------------------------------------------------------

court_lane_hit_217977 = resolve_copy(
    SPELL_COURT_LANE_HIT, 'Shield Charge', School.NORMAL, 'Run down by a charging ogre.',
    f'{_D10}, Da Court HM8 (MOVE_MOLDAR_LANE): the 8 yd lane from the owner through the farthest player to the far '
    'side of the challenge circle, 2 s warning, 90% of the reference row (tag 622). Copy of the resolve spell '
    '(Physical). The owner D15H passes must be hostile to the players (the resolve hits enemies only).',
    icon=_ICON_SHIELD_CHARGE,
)

court_stomp_hit_217978 = resolve_copy(
    SPELL_COURT_STOMP_HIT, 'Stomp', School.NORMAL, 'The Stomp fills the circle. Only behind the Door is safe.',
    f'{_D10}, Da Court HM10 (MOVE_MOLDAR_DOOR): the whole circle but the 30 degree, 10 yd cone behind the planted '
    'Door, one beat (2.5 s) after the plant: a 330 degree cone of 10 yd and a donut 10 to 40 yd, 90% (tag 624). '
    'Copy of the resolve spell (Physical).',
    icon=_ICON_STOMP,
)

court_door_look_217979 = self_visual(
    SPELL_COURT_DOOR_LOOK, 'Da Door', GM_PILLAR_HIT_2,
    f'{_D10}, Da Court HM10: the Door planted in the middle (V GM_PILLAR_HIT_2, SV 8097). Visual only.',
    icon=_ICON_SHIELD_BASH,
)
