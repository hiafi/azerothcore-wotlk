"""
Dire Maul build WP-D6: Illyanna Ravenoak (11488) with Ferra (14308), West, normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D6 digest, s3.6; build spec
docs/dungeons/dire-maul-2-west.md "Illyanna Ravenoak", IR1-IR11). WP-D6 owns this file: its spells sit in
kSpellsIllyanna 217660-217719 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); IllyannaLogic.h names the same
ids. The fight is boss_illyanna_ravenoak_rework.cpp; the rev data/sql/updates/pending_db_world/
rev_illyanna_ravenoak_dire_maul.sql drops both stock SmartAI scripts, her patrol and Ferra's follower row (s7 #12),
adds the three trap objects (301503-301505) and writes their lines.

- 11488 Illyanna Ravenoak: boss_illyanna_ravenoak_rework (boss_columns: SmartAI off, INSTANCE_BIND with both assist
  flags, detection 12); HealthModifier 40.951 = 100,001 on the level 60 class 2 base 2,442 (s3.6; heroic 180,000 is
  WP-H's); her stock immunity set -251 kept (stun immune, interrupts work: her bar is not kickable anyway).
- 14308 Ferra: npc_ferra_rework (SmartAI off); HealthModifier 36.042 = 110,001 on the level 60 class 1 base 3,052
  (heroic 190,000 is WP-H's); the boss immunity set -251 too (she fights as Illyanna's half, s7 #33 c).
- 301665 Gallery Stalker: a kit helper summoned where an Explosive Trap goes off and under a Volley's rain.

Spells. Her hits are a percent of the reference row (the tank row on the tank) through the registry (resolve copies;
the trap bursts through the kit's two-ring mines, the lanes through LineStrike, Multi-Shot through registry hits). The
stock Shoot (16100) and Maul (17156) are cast unchanged.

  217660  Throw Trap            IR1 the throw's pose (SV 3302), visual only
  217661  Immolation Trap       IR2 the 5 yd burst: 50% / 70% (resolve copy, Fire), SV 4500
  217662  Immolation            IR2 the burn: 5% / 8% a 3 s tick for 15 s (Magic, script amount)
  217663  Freezing Trap         IR3 the 5 yd burst: 30% / 50% (resolve copy, Frost), SV 4499
  217664  Freezing Trap         IR3 the 2 s freeze (a stun)
  217665  Freezing Trap         IR3 the 50% slow for 8 s
  217666  Explosive Trap        IR4 heroic: the 8 yd burst: 70% (resolve copy, Fire)
  217667  Explosive Trap        IR4 the explosion on the stalker (SV 1463), visual only
  217668  Concussive Shot       IR5 the mark: -50% speed for 4 s (Magic), SV 94010
  217669  Sic 'Em               IR5 the lane's hit: 60% / 90% (resolve copy, Physical)
  217670  Knockdown             IR5 / IR10 the 1 s knockdown in a lane (a stun)
  217671  Charge                IR5 / IR10 Ferra's charge (SV 867), visual only
  217672  Volley                IR7 the 2 s bar (not kickable)
  217673  Volley                IR7 a second of the rain: 20% / 30% (resolve copy, Arcane)
  217674  Volley                IR7 the arrows on the stalker (SV 10384), visual only
  217675  Multi-Shot            IR8 / IR9 an arrow: 15% / 20%, Grief's rising (resolve copy, Arcane), SV 567
  217676  Grief                 IR9 her rage (SV 7278), a look
  217677  Unleashed             IR10 Ferra: + damage done, + attack speed (script amounts)
  217678  Raise                 IR11 heroic: the raise (SV 344), visual only
  217679  Frozen                IR6 a Freezing Trap holds Ferra 4 s (SV 4499), a look (the script roots her)
  217680  Burning               IR6 an Immolation or Explosive Trap burns Ferra (SV 4500), visual only
  217681  Charge                IR10 the Unleashed charge's hit: 50% / 70% (resolve copy, Physical)
  217682-217719 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_IGNORE_CASTER_MODIFIERS
from lib.dsl.dungeon_kit import TARGET_UNIT_TARGET_ENEMY, self_visual
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    IR_CHARGE,
    IR_EXPLOSION,
    IR_FIRE_BURST,
    IR_GRIEF,
    IR_ICE_BURST,
    IR_MULTI,
    IR_RAISE,
    IR_SHOT,
    IR_THROW,
    IR_VOLLEY,
)

ILLYANNA = 11488
FERRA = 14308
NPC_GALLERY_STALKER = 301665

# s3.6: 100,000 on the class 2 level 60 base 2,442; Ferra 110,000 on the class 1 level 60 base 3,052. Heroic (180,000
# and 190,000) is WP-H's override.
HEALTH_MODIFIER_ILLYANNA = 40.951
HEALTH_MODIFIER_FERRA = 36.042
# Her stock immunity set (-251: charm, fear, root, silence, sleep, stun, ... not interrupt), kept; Ferra takes the same.
IMMUNITY_BOSS = -251

illyanna_11488 = creature_template_columns(
    ILLYANNA, **boss_columns('boss_illyanna_ravenoak_rework', HEALTH_MODIFIER_ILLYANNA,
                             CreatureImmunitiesId=IMMUNITY_BOSS))

ferra_14308 = creature_template_columns(
    FERRA, ScriptName='npc_ferra_rework', AIName='', HealthModifier=HEALTH_MODIFIER_FERRA,
    CreatureImmunitiesId=IMMUNITY_BOSS)

gallery_stalker_301665 = creature_template(
    NPC_GALLERY_STALKER, 'Gallery Stalker', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0,
                                                'unit_class': 1},
)
creature_model(NPC_GALLERY_STALKER, display_id=DISPLAY_INVISIBLE_STALKER)

_D6 = 'Dire Maul build WP-D6 (Illyanna Ravenoak with Ferra)'

# The spell ids (IllyannaLogic.h IllyannaSpells: kSpellsIllyanna.first + n).
THROW_TRAP = 217660
IMMOLATION_HIT = 217661
IMMOLATION_DOT = 217662
FREEZING_HIT = 217663
FREEZE = 217664
FREEZE_SLOW = 217665
EXPLOSIVE_HIT = 217666
EXPLOSION_LOOK = 217667
CONCUSSIVE = 217668
SIC_EM_HIT = 217669
KNOCKDOWN = 217670
CHARGE_LOOK = 217671
VOLLEY = 217672
VOLLEY_HIT = 217673
VOLLEY_LOOK = 217674
MULTI_SHOT_HIT = 217675
GRIEF = 217676
UNLEASHED = 217677
RAISE_LOOK = 217678
FERRA_FROZEN = 217679
FERRA_BURN = 217680
UNLEASHED_HIT = 217681

# IllyannaLogic.h Tune
IMMOLATION_DOT_TICK_MS = 3000
IMMOLATION_DOT_MS = 15000
FREEZE_MS = 2000
FREEZE_SLOW_PCT = 50
FREEZE_SLOW_MS = 8000
MARK_SLOW_PCT = 50
MARK_MS = 4000
KNOCKDOWN_MS = 1000
VOLLEY_CAST_MS = 2000
SPRING_HOLD_MS = 4000

_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_MECHANIC_SNARE = 11
_MECHANIC_STUN = 12
_MECHANIC_FREEZE = 13
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00020000
_SCRIPT_AMOUNT = f'{_D6}: the amount is set by the script (CastCustomSpell base point 0)'
_SCRIPT_PCT = f'{_D6}: a flat percent modifier set by the script, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID, read 2026-12-07).
_ICON_IMMOLATION_TRAP = 678     # Immolation Trap 13795
_ICON_FREEZING_TRAP = 180       # Freezing Trap 1499
_ICON_FROST_TRAP = 56           # Frost Trap 13809
_ICON_EXPLOSIVE_TRAP = 37       # Explosive Trap 13813
_ICON_CONCUSSIVE = 15           # Concussive Shot 5116
_ICON_CHARGE = 457              # Charge 100
_ICON_VOLLEY = 126              # Volley 1510
_ICON_MULTI = 85                # Multi-Shot 2643
_ICON_FRENZY = 1562             # Frenzy 19615
_ICON_REVIVE = 454              # Revive Pet 982
_ICON_KNOCKDOWN = 473           # Bash 5211


def _visual_on_target(spell_id: int, name: str, visual: int, notes: str, *, icon: int, school: School):
    """Visual only: an instant DUMMY on any unit (cast triggered by the script), no log, no threat."""
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(name, instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _stun(spell_id: int, name: str, duration_ms: int, mechanic: int, desc: str, notes: str, *, icon: int,
          school: School, visual: int = 0):
    """A loss of control on a player (MOD_STUN), cast triggered by the script a tick after the hit (K21)."""
    raw = kit_raw(desc, 'Stunned.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                  AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP)
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=mechanic, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0, mechanic=mechanic,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


def _slow(spell_id: int, name: str, pct: int, duration_ms: int, dispel: int, desc: str, notes: str, *, icon: int,
          school: School, visual: int = 0):
    """A movement slow on a player (-pct%: BasePoints -(pct + 1), DieSides 1), snare mechanic."""
    raw = kit_raw(desc, 'Movement speed reduced by $s1%.', instant=True, AttributesEx=ATTR1_NO_THREAT,
                  AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG)
    if dispel:
        raw['DefenseType'] = _DEFENSE_MAGIC
    if visual:
        raw['SpellVisualID_1'] = visual
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=_MECHANIC_SNARE,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                        base_points=-(pct + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )


# --- IR1-IR4 the traps ------------------------------------------------------------------------------------------------

throw_trap_217660 = self_visual(
    THROW_TRAP, 'Throw Trap', IR_THROW,
    f'{_D6}, IR1: her throw pose as each trap lands (V IR_THROW, SV 3302, anim 75). The trap itself is the kit\'s '
    'two-ring mine (the 3 yd trigger, arms in 2 s) and a summoned trap object (301503-301505). Visual only.',
    icon=_ICON_IMMOLATION_TRAP,
)

immolation_hit_217661 = resolve_copy(
    IMMOLATION_HIT, 'Immolation Trap', School.FIRE, 'Caught in an immolation trap.',
    f'{_D6}, IR2: a sprung Immolation Trap\'s 5 yd burst on every player inside (the tank row on the tank): 50% '
    '(heroic 70%), Weakened; then the burn 217662. Copy of the resolve spell 205003 (Fire). The fire burst (V '
    'IR_FIRE_BURST, SV 4500).',
    icon=_ICON_IMMOLATION_TRAP, visual=IR_FIRE_BURST,
)

immolation_dot_217662 = spell(
    id=IMMOLATION_DOT, name='Immolation', school=School.FIRE, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=IMMOLATION_DOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=1,
                    amplitude=IMMOLATION_DOT_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_AMOUNT)],
    spell_icon_id=_ICON_IMMOLATION_TRAP,
    notes=f'{_D6}, IR2: on every player an Immolation Trap\'s burst hits: Magic, 5% (heroic 8%) of the reference row '
          'each 3 s for 15 s (the script sets the tick: CastCustomSpell base point 0 = RefFlatOn). The descriptor\'s '
          'dispel list, priority 1. Ignores caster modifiers.',
    raw_overrides=kit_raw('Burning.', 'Taking Fire damage every $t1 sec.', instant=True, DefenseType=_DEFENSE_MAGIC,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

freezing_hit_217663 = resolve_copy(
    FREEZING_HIT, 'Freezing Trap', School.FROST, 'Caught in a freezing trap.',
    f'{_D6}, IR3: a sprung Freezing Trap\'s 5 yd burst on every player inside (the tank row on the tank): 30% '
    '(heroic 50%), Weakened; a tick later the freeze 217664 and the slow 217665. Copy of the resolve spell 205004 '
    '(Frost). The ice burst (V IR_ICE_BURST, SV 4499).',
    icon=_ICON_FREEZING_TRAP, visual=IR_ICE_BURST,
)

freeze_217664 = _stun(
    FREEZE, 'Freezing Trap', FREEZE_MS, _MECHANIC_FREEZE, 'Frozen solid.',
    f'{_D6}, IR3: 2 s frozen in place (a stun, the 2 s loss-of-control limit), 300 ms after the burst (K21). Freeze '
    'mechanic: trinkets and immunities answer it. Not dispellable (it is short).',
    icon=_ICON_FREEZING_TRAP, school=School.FROST, visual=IR_ICE_BURST,
)

freeze_slow_217665 = _slow(
    FREEZE_SLOW, 'Freezing Trap', FREEZE_SLOW_PCT, FREEZE_SLOW_MS, 0, 'Chilled.',
    f'{_D6}, IR3: -50% movement speed for 8 s from the same moment as the freeze (the freeze, then 6 s). Snare '
    'mechanic; not dispellable (the kick table lists the Concussive Shot and the burn only).',
    icon=_ICON_FROST_TRAP, school=School.FROST,
)

explosive_hit_217666 = resolve_copy(
    EXPLOSIVE_HIT, 'Explosive Trap', School.FIRE, 'Caught in an explosive trap.',
    f'{_D6}, IR4 (heroic): a sprung Explosive Trap\'s 8 yd burst on every player inside (the tank row on the tank): '
    '70%, Weakened; the script throws each 12 yd away from the trap (a landing on the floor, shortened at a wall). '
    'Copy of the resolve spell 205003 (Fire). The explosion is 217667 on the stalker.',
    icon=_ICON_EXPLOSIVE_TRAP,
)

explosion_look_217667 = self_visual(
    EXPLOSION_LOOK, 'Explosive Trap', IR_EXPLOSION,
    f'{_D6}, IR4: the explosion on the Gallery Stalker (301665) summoned where the trap went off, or on Ferra when '
    'she springs one (V IR_EXPLOSION, SV 1463). Visual only.',
    icon=_ICON_EXPLOSIVE_TRAP, school=School.FIRE,
)

# --- IR5 Sic 'Em, IR10 the Unleashed charge ---------------------------------------------------------------------------

concussive_217668 = _slow(
    CONCUSSIVE, 'Concussive Shot', MARK_SLOW_PCT, MARK_MS, _DISPEL_MAGIC, 'Dazed by a concussive shot.',
    f'{_D6}, IR5: Sic \'Em\'s mark: she shoots a random player (the tank included, rule 46), yell line 1; -50% '
    'movement speed for 4 s (Magic). The descriptor\'s dispel list, priority 1. Ferra\'s lane runs to the spot the '
    'mark stood on when shot (V IR_SHOT, SV 94010: Concussive Shot\'s missile and impact without the Sap head).',
    icon=_ICON_CONCUSSIVE, school=School.ARCANE, visual=IR_SHOT,
)

sic_em_hit_217669 = resolve_copy(
    SIC_EM_HIT, 'Sic \'Em', School.NORMAL, 'Run down by the bear.',
    f'{_D6}, IR5: Ferra\'s 4 yd lane to the marked spot and 5 yd past it (clipped a yard short of the wall), warned '
    '2.5 s: 60% (heroic 90%) on every player in it (the tank row on the tank), Weakened, then the knockdown 217670 a '
    'tick later. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_CHARGE,
)

knockdown_217670 = _stun(
    KNOCKDOWN, 'Knockdown', KNOCKDOWN_MS, _MECHANIC_STUN, 'Knocked down.',
    f'{_D6}, IR5 / IR10: 1 s knocked down for every player a lane hit, 300 ms after the hit (K21). Stun mechanic. Not '
    'dispellable.',
    icon=_ICON_KNOCKDOWN, school=School.NORMAL,
)

charge_look_217671 = self_visual(
    CHARGE_LOOK, 'Charge', IR_CHARGE,
    f'{_D6}, IR5 / IR10: Ferra\'s charge as she sets off down the lane (V IR_CHARGE, SV 867). Visual only; the move is '
    'the script\'s MoveCharge.',
    icon=_ICON_CHARGE,
)

unleashed_hit_217681 = resolve_copy(
    UNLEASHED_HIT, 'Charge', School.NORMAL, 'Run down by the unleashed bear.',
    f'{_D6}, IR10: the Unleashed charge every 8 s at a random player, warned 1.5 s: 50% (heroic 70%) on every player '
    'in the 4 yd lane (s7 #31 a), Weakened, and the knockdown 217670. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_CHARGE,
)

# --- IR7 Volley, IR8 Multi-Shot ---------------------------------------------------------------------------------------

volley_217672 = cast_bar(
    VOLLEY, 'Volley', VOLLEY_CAST_MS, 'Readies a volley of arrows.',
    f'{_D6}, IR7: every 20 s a 2 s bar at a random player; the registry circle (8 yd at the spot the player stood on, '
    'drawn with the bar) owns the 6 s rain (217673). Not interruptible (InterruptFlags 0, PreventionType 0: the kick '
    'table lists nothing for her).',
    icon=_ICON_VOLLEY, school=School.ARCANE,
)

volley_hit_217673 = resolve_copy(
    VOLLEY_HIT, 'Volley', School.ARCANE, 'Struck by a rain of arrows.',
    f'{_D6}, IR7: a second of the rain on every player inside the 8 yd circle (the tank row on the tank): 20% (heroic '
    '30%), for 6 s. Copy of the resolve spell 205007 (Arcane).',
    icon=_ICON_VOLLEY,
)

volley_look_217674 = self_visual(
    VOLLEY_LOOK, 'Volley', IR_VOLLEY,
    f'{_D6}, IR7: the arrows on the Gallery Stalker under the rain, recast every second for 6 s (V IR_VOLLEY, SV '
    '10384). Visual only.',
    icon=_ICON_VOLLEY, school=School.ARCANE,
)

multi_shot_hit_217675 = resolve_copy(
    MULTI_SHOT_HIT, 'Multi-Shot', School.ARCANE, 'Struck by an arrow.',
    f'{_D6}, IR8: every 8 s her target and 2 more players, 15% (heroic 20%); IR9 Grief: every player every 3 s, the '
    'base plus 10% (heroic 15%) of it for each barrage before (a technical ceiling of 1,000%, logged). Registry hits '
    '(the tank row on the tank). Copy of the resolve spell 205007 (Arcane). Multi-Shot\'s arrows (V IR_MULTI, SV 567).',
    icon=_ICON_MULTI, visual=IR_MULTI,
)

# --- IR9 Grief, IR10 Unleashed, IR11 the raise ------------------------------------------------------------------------

grief_217676 = spell(
    id=GRIEF, name='Grief', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D6}, IR9: while Ferra is down she wears it (yell line 2): her traps come twice as fast and the Grief '
          'barrage runs (217675). Removed when Ferra stands again (heroic). A DUMMY aura for the look (V IR_GRIEF, SV '
          '7278). Not dispellable.',
    raw_overrides=kit_raw('Grief.', 'Grieving: traps twice as fast, arrows on everyone.', instant=True,
                          SpellVisualID_1=IR_GRIEF, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

unleashed_217677 = spell(
    id=UNLEASHED, name='Unleashed', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=0,
                    die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                    potency_excluded=_SCRIPT_PCT),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_MELEE_HASTE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D6}, IR10: while Illyanna is down Ferra wears it (emote line 1): +50% (heroic +75%) damage done and +30% '
          'attack speed (the script sets both: base points 0 and 1; DieSides 0, so the amounts are exact, R-1-W n3), '
          'reasserted every second (rule 25). Removed when '
          'Illyanna stands again (heroic). Not dispellable. Frenzy\'s look is not set (Ferra\'s model shows it badly; '
          'the emote and the charges carry it).',
    raw_overrides=kit_raw('Unleashed.', 'Damage dealt increased by $s1%. Attack speed increased by $s2%.',
                          instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

raise_look_217678 = _visual_on_target(
    RAISE_LOOK, 'Up, Old Friend', IR_RAISE,
    f'{_D6}, IR11 (heroic): the survivor still up 18 s after the first fell raises the other at 50% (yell line 3); '
    'cast by the survivor on the risen one (V IR_RAISE, SV 344). Visual only.',
    icon=_ICON_REVIVE, school=School.NATURE,
)

ferra_frozen_217679 = spell(
    id=FERRA_FROZEN, name='Frozen', school=School.FROST, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=SPRING_HOLD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FREEZING_TRAP,
    notes=f'{_D6}, IR6: a Freezing Trap Ferra walks or charges over holds her 4 s (emote line 0): the script roots her '
          'and keeps her passive; this DUMMY aura is the look (V IR_ICE_BURST, SV 4499). Her boss immunity set blocks '
          'a real stun, so the hold is the script\'s.',
    raw_overrides=kit_raw('Frozen.', 'Held by a freezing trap.', instant=True, SpellVisualID_1=IR_ICE_BURST,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

ferra_burn_217680 = self_visual(
    FERRA_BURN, 'Burning', IR_FIRE_BURST,
    f'{_D6}, IR6: an Immolation or Explosive Trap Ferra walks or charges over burns her: 4% of her health (the '
    'script\'s DealDamage, never lethal) and this burst (V IR_FIRE_BURST, SV 4500; emote line 0). Visual only.',
    icon=_ICON_IMMOLATION_TRAP, school=School.FIRE,
)
