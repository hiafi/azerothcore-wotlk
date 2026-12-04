"""
Zul'Gurub build WP-D1: High Priestess Jeklik (14517) (.agents/plans/zul-gurub-build/zul-gurub-build.HANDOFF.md s3.7.1,
s3.5 rules 1-40, s3.6, s7 #3 A, #24 A, #27 A; build spec docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik",
JK1-JK13, rulings 15-30). WP-D1 owns this file: its spells are kSpellsJeklik 215400-215469 of modules/mod-dungeon-bosses
src/ZulGurub/ZulGurubRework.h (JeklikLogic.h names the same ids and holds every number); its creatures 301400-301403
(D1H takes 301404-301409); her new texts and the flyers' movement rows are the core SQL rev of D1
(data/sql/updates/pending_db_world, "Zul'Gurub build WP-D1").

- 14517 High Priestess Jeklik: bound to boss_jeklik_rework (S0's edit, kept: no flags_extra, no HealthModifier; the raid
  frame sets health per player x the held count).
- 301400 Gurubashi Bat Rider: her bombing run (not attackable, not selectable); flies the stock loop 147500 over the
  bowl (npc_zg_jeklik_rider). A kit copy: the bowl's stock riders 14750 stay trash with npc_batrider.
- 301401 Bloodseeker Bat: the pack (30,000 flat by script); npc_zg_jeklik_bat. A kit copy of 11368's look and melee: the
  bowl's stock bats keep their SmartAI.
- 301402 Hir'eek's Shade (heroic, hard mode): flies the crossing lane (CDI 90928, the bat at alpha 128); not attackable.
- 301403 Liquid Fire: an invisible stalker wearing a fire's look (the 6 yd patch SV 90900 or the wake's SV 90508).

Spells. Registry hits are copies of the mod-boss-mechanics resolve spell (the registry sets each target's number: a
percent of the reference row, the tank row on a tank). Her own hits (the Shriek, the Sonic Boom, Blood Leech, the
fire's burn on a bat) are bound to spell_zg_jeklik_percent_hit, her heals to spell_zg_jeklik_percent_heal and her ticks
(Pain, Mind Flay, the Snatch) to spell_zg_jeklik_periodic: each sets its number from the boss's live percent (the
frenzy x4). Every damage spell ignores the caster's modifiers and cannot be redirected or reflected (rule 2). The kick
table (rule 20): Great Heal (Holy) and Mind Flay (Shadow) are her only kickable casts; the Shriek and Scream bars have
InterruptFlags 0 and are cast with a trigger flag that skips a kicked school's lockout.

  215400  Deafening Shriek    JK2 the 2.5 s bar (SV 875, the burst at its end)
  215401  Deafening Shriek    JK2 30% (H 40%) to everyone fighting her, Nature (percent hit)
  215402  Deafened            JK2 6 s silence on whoever was casting or channeling when it ended
  215403  Dive                JK3 the lane's 60% (H 90%): resolve copy, Physical
  215404  Dive                JK3 the 2 s knockdown rider (stun)
  215405  Sonic Boom          JK4 10% (H 20%) to everyone fighting her, Nature (percent hit; SV 90753)
  215406  Liquid Fire         JK5 the bomb's 30% where it lands: resolve copy, Fire
  215407  Liquid Fire         JK5 the fire's 20% a second (the ZoneSet): resolve copy, Fire
  215408  Throw Liquid Fire   JK5 the rider's torch at the spot (a missile look, SV 7139)
  215409  Liquid Fire         JK5 the lasting 6 yd fire on a stalker (SV 90900; never GO 180125, VR flag 1)
  215410  Blood Feast         her percent heals: Blood Leech 1%, an eaten bat 1%, the Snatch 0.5% a second
  215411  Great Heal          JK7 4 s, 5% of her health, Holy, kickable (SV 7261)
  215412  Mind Flay           JK8 6 s channel, 15% a second and -50% speed, Shadow, kickable (SV 277)
  215413  Shadow Word: Pain   JK9 Magic, 5% every 3 s for 18 s (SV 71)
  215414  Psychic Scream      JK10 the 2 s bar (SV 247)
  215415  Psychic Scream      JK10 4 s fear, Magic (the Circle's rider)
  215416  Blood Leech         JK11 40% of tank health, Shadow (percent hit; SV 2376)
  215417  Drained             JK11 healing taken -25% a stack, 30 s, 3 stacks at most
  215418  Frenzy              JK1 the hard enrage: +300% damage done (SV 870)
  215419  Snatch              JK13 (H) rooted under her, 12% a second, Shadow (11 s: the script ends it)
  215420  Snatch              JK13 (H) the blood chain she channels on the held player (SV 7270, look only)
  215421  Burning Wake        JK12 (H) the lane's 20% a second (the wake ZoneSet): resolve copy, Fire
  215422  Burning Wake        JK12 (H) the 15 s lane fire on a stalker (SV 90508)
  215423  Liquid Fire         JK5 the fire burns a bat: 25% of its health a second, Fire (percent hit)
  215424  Dive                JK3 the dive's trail on her and the shade (SV 3783, look only)
  215425  Blood Feast         JK6 an eaten bat's blood on her (SV 2376, look only)
  215426-215469 spare.

Looks (V, s3.10, _visuals.py): the markers are the registry's (red Dive lanes, orange fire and wake rings, the purple
Scream circle); her bat form is CDI 15191 by display (no object scale: the row is x2).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_DO_NOT_DISPLAY,
    ATTR0_DO_NOT_LOG,
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    FACTION_GURUBASHI,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    boss_columns,
    cast_bar,
    kit_creature,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_BAT,
    DISPLAY_BAT_FORM,
    DISPLAY_BAT_RIDER,
    DISPLAY_HIREEK_SHADE,
    DISPLAY_JEKLIK_TROLL,
    JK_BLOOD_LEECH,
    JK_DIVE,
    JK_ENRAGE,
    JK_GREAT_HEAL,
    JK_LIQUID_FIRE_PATCH,
    JK_LIQUID_FIRE_THROW,
    JK_MIND_FLAY,
    JK_PAIN,
    JK_SCREAM,
    JK_SHRIEK,
    JK_SNATCH,
    JK_SONIC_BOOM,
    SHIPPED_FLAME_ZONE_8,
)

_D1 = "Zul'Gurub build WP-D1 (Jeklik)"

# --- ids (JeklikLogic.h Spells / Creatures: the same names at the same values; lib/test_zul_gurub_jeklik.py pins
# them) ----------------------------------------------------------------------------------------------------------------

JEKLIK = 14517

SPELL_SHRIEK_BAR = 215400
SPELL_SHRIEK_HIT = 215401
SPELL_DEAFENED = 215402
SPELL_DIVE_HIT = 215403
SPELL_DIVE_KNOCKDOWN = 215404
SPELL_SONIC_BOOM = 215405
SPELL_BOMB_IMPACT = 215406
SPELL_FIRE_BURN = 215407
SPELL_THROW_FIRE = 215408
SPELL_FIRE_LOOK = 215409
SPELL_BLOOD_FEAST = 215410
SPELL_GREAT_HEAL = 215411
SPELL_MIND_FLAY = 215412
SPELL_SHADOW_WORD_PAIN = 215413
SPELL_SCREAM_BAR = 215414
SPELL_SCREAM_FEAR = 215415
SPELL_BLOOD_LEECH = 215416
SPELL_DRAINED = 215417
SPELL_FRENZY = 215418
SPELL_SNATCH_HOLD = 215419
SPELL_SNATCH_CHAIN = 215420
SPELL_WAKE_BURN = 215421
SPELL_WAKE_LOOK = 215422
SPELL_BAT_BURN = 215423
SPELL_DIVE_TRAIL = 215424
SPELL_BAT_EATEN = 215425

NPC_JEKLIK_RIDER = 301400
NPC_JEKLIK_BAT = 301401
NPC_HIREEK_SHADE = 301402
NPC_LIQUID_FIRE = 301403

SCRIPT_BOSS = 'boss_jeklik_rework'
SCRIPT_RIDER = 'npc_zg_jeklik_rider'
SCRIPT_BAT = 'npc_zg_jeklik_bat'
SCRIPT_PERCENT_HIT = 'spell_zg_jeklik_percent_hit'
SCRIPT_PERCENT_HEAL = 'spell_zg_jeklik_percent_heal'
SCRIPT_PERIODIC = 'spell_zg_jeklik_periodic'

# The invisible stalker skin every kit helper wears (CDI 11686; scarlet_monastery/_visuals.py DISPLAY_INVISIBLE_STALKER,
# the BRD / BRS / Strat precedent). Not in zul_gurub/_visuals.py yet: a shared-file request of the D1 report.
DISPLAY_INVISIBLE_STALKER = 11686

# Her two shapes (the test pins them against JeklikLogic.h kDisplayTroll / kDisplayBatForm / kDisplayShade).
JEKLIK_DISPLAYS = (DISPLAY_JEKLIK_TROLL, DISPLAY_BAT_FORM, DISPLAY_HIREEK_SHADE)

# --- numbers (JeklikLogic.h Tune: the test pins each pair) ------------------------------------------------------------

SHRIEK_CAST_MS = 2500
DEAFENED_MS = 6000
KNOCKDOWN_MS = 2000
GREAT_HEAL_CAST_MS = 4000
FLAY_MS = 6000
FLAY_SLOW_PCT = 50
PAIN_MS = 18000
PAIN_TICK_MS = 3000
SCREAM_CAST_MS = 2000
FEAR_MS = 4000
DRAINED_MS = 30000
DRAINED_PCT_PER_STACK = 25
DRAINED_MAX_STACKS = 3
FRENZY_PCT = 300
SNATCH_HOLD_MS = 11000              # 10 s + 1 (rule 31): the script ends it
SNATCH_TICK_MS = 1000
THROW_SPEED = 20.0

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_MECHANIC_FEAR = 5
_MECHANIC_SILENCE = 9
_MECHANIC_SNARE = 11
_MECHANIC_STUN = 12
_SCHOOL_MASK_ALL = 127
_INTERRUPT_FLAG_INTERRUPT = 0x8         # SPELL_INTERRUPT_FLAG_INTERRUPT: a kick stops the cast
_CHANNEL_INTERRUPT_KICK = 0x08          # CHANNEL_INTERRUPT_FLAG_INTERRUPT: a kick stops the channel
_PREVENTION_TYPE_SILENCE = 1
_ATTR1_IS_CHANNELED = 0x00000004
_ATTR5_ALLOW_ACTION_DURING_CHANNEL = 0x00000001
_TARGET_DEST_DEST = 87
_TARGET_FLAG_DEST_LOCATION = 0x40
_DEFENSE_MAGIC = 1
_FLAGS_EXTRA_NO_XP = 0x40

# Stock icons (client Spell.dbc, read 2026-12-03).
_ICON_SONIC_BURST = 87              # Sonic Burst 23918
_ICON_CHARGE = 457                  # Charge 22911
_ICON_LIQUID_FIRE = 45              # Throw Liquid Fire 23970
_ICON_GREAT_HEAL = 104              # Great Heal 23954
_ICON_MIND_FLAY = 548               # Mind Flay 23953
_ICON_PAIN = 234                    # Shadow Word: Pain 23952
_ICON_SCREAM = 1488                 # Psychic Scream 22884
_ICON_BLOOD_LEECH = 146             # Blood Leech 22644
_ICON_BAT_FORM = 497                # Jeklik Transform 23966
_ICON_FRENZY = 95                   # Frenzy 8269

_SCRIPT_EXCLUDED = (f'{_D1}: the script sets the number from the reference row and the boss\'s live percent (the '
                    'frenzy x4), not a potency value')
_HEAL_EXCLUDED = f'{_D1}: a percent of her own maximum health set by spell_zg_jeklik_percent_heal'

# --- the creatures ----------------------------------------------------------------------------------------------------

# S0's binding, kept (s3.2.5): the C++ script, SmartAI off; INSTANCE_BIND and the template health stay stock.
creature_template_columns(JEKLIK, **boss_columns(SCRIPT_BOSS))

rider_301400 = creature_template(
    NPC_JEKLIK_RIDER, 'Gurubashi Bat Rider',
    **{**KIT_HELPER, 'minlevel': 61, 'maxlevel': 61, 'rank': 1, 'unit_class': 1, 'speed_walk': 2.0,
       'speed_run': 2.14286, 'speed_flight': 2.0, 'ScriptName': SCRIPT_RIDER},
)
creature_model(NPC_JEKLIK_RIDER, display_id=DISPLAY_BAT_RIDER)

# The pack bat: a melee beast of her faction with the stock bat's numbers (11368: level 60, HealthModifier 1.75,
# DamageModifier 2.5); its health is the script's (30,000 x the test scale).
bat_301401 = creature_template(
    NPC_JEKLIK_BAT, 'Bloodseeker Bat',
    **kit_creature(faction=FACTION_GURUBASHI, type=1, minlevel=60, maxlevel=60, rank=0, unit_class=1,
                   HealthModifier=1.75, DamageModifier=2.5, BaseAttackTime=2000, speed_walk=2.0, speed_run=2.14286,
                   speed_flight=2.0, flags_extra=_FLAGS_EXTRA_NO_XP, lootid=0, ScriptName=SCRIPT_BAT),
)
creature_model(NPC_JEKLIK_BAT, display_id=DISPLAY_BAT)

shade_301402 = creature_template(
    NPC_HIREEK_SHADE, "Hir'eek's Shade",
    **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1, 'speed_flight': 2.0},
)
creature_model(NPC_HIREEK_SHADE, display_id=DISPLAY_HIREEK_SHADE)

liquid_fire_301403 = creature_template(
    NPC_LIQUID_FIRE, 'Liquid Fire', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_LIQUID_FIRE, display_id=DISPLAY_INVISIBLE_STALKER)


# --- builders ---------------------------------------------------------------------------------------------------------

def _hit_raw(desc: str, **more) -> dict:
    """Her own hits' attribute set (rule 2): no active defense, never redirected or reflected, no threat, ignores LoS,
    cannot crit, always hits, ignores caster modifiers, DmgClass magic, instant, not interruptible."""
    return kit_raw(
        desc, instant=True, Attributes=ATTR0_NO_ACTIVE_DEFENSE,
        AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
        AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
        AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
        AttributesEx4=ATTR4_NO_CAST_LOG, DefenseType=_DEFENSE_MAGIC, InterruptFlags=0, PreventionType=0, **more,
    )


def _percent_hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0,
                 target: int = TARGET_UNIT_TARGET_ENEMY):
    """A hit of hers: SCHOOL_DAMAGE on one unit, the damage set at launch by spell_zg_jeklik_percent_hit."""
    raw = _hit_raw(desc)
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, implicit_target_a=target, potency_excluded=_SCRIPT_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, SCRIPT_PERCENT_HIT)
    return s


def _debuff(spell_id: int, name: str, school: School, desc: str, aura_desc: str, notes: str, *, icon: int,
            duration_ms: int, effects: list, visual: int = 0, dispel: int = 0, mechanic: int = 0,
            no_immunities: bool = False, stacks: int = 0):
    """A debuff she puts on a player (a triggered cast or AddAura): TARGET_UNIT_TARGET_ANY effects."""
    raw = {'AttributesEx': ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
           'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT, 'AttributesEx3': ATTR3_IGNORE_CASTER_MODIFIERS,
           'AttributesEx4': ATTR4_NO_CAST_LOG}
    if visual:
        raw['SpellVisualID_1'] = visual
    if stacks:
        raw['CumulativeAura'] = stacks
    return spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic,
        attributes=ATTR0_AURA_IS_DEBUFF | (ATTR0_NO_IMMUNITIES if no_immunities else 0), cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_desc, instant=True, **raw),
    )


def _periodic(school: School, amplitude: int) -> Effect:
    """A tick whose amount spell_zg_jeklik_periodic sets when the aura is made (`school` is the spell's)."""
    del school
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0,
                  amplitude=amplitude, implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_EXCLUDED)


def _percent_heal(spell_id: int, name: str, desc: str, notes: str, *, icon: int, cast_ms: int = 0, visual: int = 0,
                  kickable: bool = False):
    """A heal of hers on herself, the amount set by spell_zg_jeklik_percent_heal (a percent of her maximum health)."""
    raw = kit_raw(desc, AttributesEx=ATTR1_NO_THREAT, AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS,
                  AttributesEx4=ATTR4_NO_CAST_LOG,
                  InterruptFlags=_INTERRUPT_FLAG_INTERRUPT if kickable else 0,
                  PreventionType=_PREVENTION_TYPE_SILENCE if kickable else 0)
    if not cast_ms:
        raw['CastingTimeIndex'] = 1
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=School.HOLY, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_HEAL_EXCLUDED)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, SCRIPT_PERCENT_HEAL)
    return s


def _stalker_look(spell_id: int, name: str, visual: int, notes: str, icon: int):
    """A lasting look: a DUMMY aura (no duration) a fire stalker casts on itself (triggered); it goes with it."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, die_sides=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw('', '', CastingTimeIndex=1, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


# --- JK2 Deafening Shriek ---------------------------------------------------------------------------------------------

shriek_bar_215400 = cast_bar(
    SPELL_SHRIEK_BAR, 'Deafening Shriek', SHRIEK_CAST_MS, 'Jeklik draws breath for a deafening shriek.',
    f'{_D1}, JK2: each takeoff (and the hard mode\'s every 30 s), the 2.5 s bar with the raid emote (group 5, the '
    'stock line 3 raid-wide); the BM Quiet window (tag 211) tells the bots to stop casting. Not interruptible; cast '
    'with TRIGGERED_IGNORE_GCD (a kicked school never blocks it). Sonic Burst 23918\'s SV 875: the burst plays at '
    'its end.',
    icon=_ICON_SONIC_BURST, visual=JK_SHRIEK, school=School.NATURE,
)

shriek_hit_215401 = _percent_hit(
    SPELL_SHRIEK_HIT, 'Deafening Shriek', School.NATURE, 'A deafening shriek.',
    f'{_D1}, JK2: at the bar\'s end, everyone fighting her (in the bowl): 30% (H 40%) of the reference row, the tank '
    'row on her tank, x4 after the frenzy (ruling 23).',
    icon=_ICON_SONIC_BURST,
)

deafened_215402 = _debuff(
    SPELL_DEAFENED, 'Deafened', School.NATURE, 'Silenced. Lasts $d.', 'Silenced.',
    f'{_D1}, JK2: whoever was casting or channeling when the Shriek ended (instants are safe, ruling 15): silenced 6 '
    's; the silence also stops the cast. Not dispellable.',
    icon=_ICON_SONIC_BURST, duration_ms=DEAFENED_MS, mechanic=_MECHANIC_SILENCE,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SILENCE, base_points=0,
                    mechanic=_MECHANIC_SILENCE, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

# --- JK3 Dive, JK4 Sonic Boom -----------------------------------------------------------------------------------------

dive_hit_215403 = resolve_copy(
    SPELL_DIVE_HIT, 'Dive', School.NORMAL, 'Jeklik dives through her foes.',
    f'{_D1}, JK3: the lane (registry Line 10 by 60 yd through a random player, 3 s marker, red, tag 212; heroic two '
    'crossing lanes): 60% (H 90%), the tank row on a tank, Weakened, with the knockdown 215404. A copy of the resolve '
    'spell (Physical).',
    icon=_ICON_CHARGE,
)

dive_knockdown_215404 = _debuff(
    SPELL_DIVE_KNOCKDOWN, 'Dive', School.NORMAL, 'Knocked down. Lasts $d.', 'Knocked down.',
    f'{_D1}, JK3: the Dive\'s rider on everyone in the lane: stunned 2 s (stun immunities apply). Not dispellable.',
    icon=_ICON_CHARGE, duration_ms=KNOCKDOWN_MS, mechanic=_MECHANIC_STUN,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_STUN, base_points=0,
                    mechanic=_MECHANIC_STUN, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

sonic_boom_215405 = _percent_hit(
    SPELL_SONIC_BOOM, 'Sonic Boom', School.NATURE, 'The air cracks behind her.',
    f'{_D1}, JK4: 1 s after each Dive, everyone fighting her: 10% (H 20%), the tank row on a tank, x4 after the '
    'frenzy. V: SV 90753 (the shipped thunder clap ring, JK_SONIC_BOOM).',
    icon=_ICON_SONIC_BURST, visual=JK_SONIC_BOOM,
)

# --- JK5 Liquid Fire --------------------------------------------------------------------------------------------------

bomb_impact_215406 = resolve_copy(
    SPELL_BOMB_IMPACT, 'Liquid Fire', School.FIRE, 'A Bat Rider\'s bomb bursts.',
    f'{_D1}, JK5: each bomb where it lands (registry Circle 6 yd on a random player\'s spot, 2 s, no marker of its '
    'own: the fire set\'s ring is the warning; tag 214): 30%, the tank row on a tank, Weakened. A copy of the resolve '
    'spell (Fire).',
    icon=_ICON_LIQUID_FIRE,
)

fire_burn_215407 = resolve_copy(
    SPELL_FIRE_BURN, 'Liquid Fire', School.FIRE, 'The liquid fire burns.',
    f'{_D1}, JK5: the lasting fire (one BM ZoneSet of 6 yd circles, s7 #3 A, orange rings, tag 214): 20% a second '
    'while a player stands in one (once a tick however many), 45 s each (the hard mode: 5 min, then forever). A copy '
    'of the resolve spell (Fire).',
    icon=_ICON_LIQUID_FIRE,
)

throw_fire_215408 = spell(
    id=SPELL_THROW_FIRE, name='Throw Liquid Fire', school=School.FIRE,
    attributes=ATTR0_DO_NOT_DISPLAY | ATTR0_DO_NOT_LOG, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_DEST_DEST)],
    spell_icon_id=_ICON_LIQUID_FIRE,
    notes=f'{_D1}, JK5: the rider\'s torch thrown at the bomb\'s spot (triggered, aimed at a point): Throw Liquid Fire '
          '23970\'s SV 7139 as a 20 yd/s missile. Look only (the registry owns the hit).',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=JK_LIQUID_FIRE_THROW, Targets=_TARGET_FLAG_DEST_LOCATION,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, Speed=THROW_SPEED),
)

fire_look_215409 = _stalker_look(
    SPELL_FIRE_LOOK, 'Liquid Fire', JK_LIQUID_FIRE_PATCH,
    f'{_D1}, JK5: the lasting fire\'s look on a 301403 stalker at the bomb\'s spot from its landing (SV 90900, the 6 '
    'yd flame zone; the patch object GO 180125 and Blaze 23972 are WRONG, VR flags 1 and 5). Look only.',
    icon=_ICON_LIQUID_FIRE,
)

bat_burn_215423 = _percent_hit(
    SPELL_BAT_BURN, 'Liquid Fire', School.FIRE, 'The liquid fire burns.',
    f'{_D1}, JK5: a bat inside a live fire or wake circle, each second: 25% of the bat\'s own maximum health (dragging '
    'the pack through the fire is a reward). Cast by her on her own pack: TARGET_UNIT_TARGET_ANY.',
    icon=_ICON_LIQUID_FIRE, target=TARGET_UNIT_TARGET_ANY,
)

# --- her heals: JK6, JK7, JK11, JK13 ----------------------------------------------------------------------------------

blood_feast_215410 = _percent_heal(
    SPELL_BLOOD_FEAST, 'Blood Feast', 'Jeklik feeds.',
    f'{_D1}: her small percent heals, cast on herself (triggered): Blood Leech 1% (JK11), 1% for each bat she eats '
    'at a landing (JK6), 0.5% a second while she holds a Snatch (JK13).',
    icon=_ICON_BLOOD_LEECH,
)

great_heal_215411 = _percent_heal(
    SPELL_GREAT_HEAL, 'Great Heal', 'Heals the caster.',
    f'{_D1}, JK7: 12 and 32 s into each ground phase (the second slips behind the second Mind Flay to 33 s): a 4 s '
    'cast with the raid emote (group 6), 5% of her health. Kickable (InterruptFlags 8, PreventionType 1, Holy): the '
    'interrupt list\'s first. Great Heal 23954\'s SV 7261.',
    icon=_ICON_GREAT_HEAL, cast_ms=GREAT_HEAL_CAST_MS, visual=JK_GREAT_HEAL, kickable=True,
)

# --- JK8 Mind Flay, JK9 Shadow Word: Pain -----------------------------------------------------------------------------

mind_flay_215412 = spell(
    id=SPELL_MIND_FLAY, name='Mind Flay', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=45.0, duration_ms=FLAY_MS,
    effects=[_periodic(School.SHADOW, 1000),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DECREASE_SPEED,
                    base_points=-(FLAY_SLOW_PCT + 1), die_sides=1, mechanic=_MECHANIC_SNARE,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_MIND_FLAY,
    notes=f'{_D1}, JK8: 5 and 27 s into each ground phase, a 6 s channel on a random player within 40 yd (not her tank '
          'when another is there): 15% a second of the reference row (spell_zg_jeklik_periodic) and -50% speed. '
          'Kickable: ChannelInterruptFlags 8 and PreventionType 1 (Shadow); the interrupt list\'s second. Mind Flay '
          '23953\'s SV 277.',
    raw_overrides=kit_raw('Assaults the target\'s mind, dealing damage and slowing movement.',
                          'Movement slowed by $s2%. Taking Shadow damage every $t1 sec.', CastingTimeIndex=1,
                          AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          ChannelInterruptFlags=_CHANNEL_INTERRUPT_KICK, InterruptFlags=_INTERRUPT_FLAG_INTERRUPT,
                          PreventionType=_PREVENTION_TYPE_SILENCE, DefenseType=_DEFENSE_MAGIC,
                          SpellVisualID_1=JK_MIND_FLAY),
)
scripted_by(mind_flay_215412, SCRIPT_PERIODIC)

pain_215413 = _debuff(
    SPELL_SHADOW_WORD_PAIN, 'Shadow Word: Pain', School.SHADOW, 'Shadow damage every $t1 sec. Lasts $d.',
    'Shadow damage every $t1 sec.',
    f'{_D1}, JK9: 3, 18 and 33 s into each ground phase on 2 per 5 players (ruling 19; never one already carrying it): '
    'Magic, 5% of the reference row every 3 s for 18 s (30%; spell_zg_jeklik_periodic). The dispel list, low priority. '
    'Shadow Word: Pain 23952\'s SV 71.',
    icon=_ICON_PAIN, duration_ms=PAIN_MS, dispel=_DISPEL_MAGIC, visual=JK_PAIN,
    effects=[_periodic(School.SHADOW, PAIN_TICK_MS)],
)
scripted_by(pain_215413, SCRIPT_PERIODIC)

# --- JK10 Psychic Scream ----------------------------------------------------------------------------------------------

scream_bar_215414 = cast_bar(
    SPELL_SCREAM_BAR, 'Psychic Scream', SCREAM_CAST_MS, 'Jeklik draws breath for a scream.',
    f'{_D1}, JK10: 22 s into each ground phase, the 2 s bar; the registry Circle 10 yd on her (purple, tag 219) owns '
    'the fear 215415. Not interruptible; cast with TRIGGERED_IGNORE_GCD (a kicked Flay\'s Shadow lockout never blocks '
    'it). Psychic Scream 22884\'s SV 247.',
    icon=_ICON_SCREAM, visual=JK_SCREAM, school=School.SHADOW,
)

scream_fear_215415 = _debuff(
    SPELL_SCREAM_FEAR, 'Psychic Scream', School.SHADOW, 'Fleeing in terror. Lasts $d.', 'Feared.',
    f'{_D1}, JK10: the Circle\'s rider on everyone within 10 yd of her at the bar\'s end (the tank too: rule 13): '
    'feared 4 s, Magic (the dispel list, before Pain). Fear immunities apply.',
    icon=_ICON_SCREAM, duration_ms=FEAR_MS, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_FEAR,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_FEAR, base_points=0,
                    mechanic=_MECHANIC_FEAR, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

# --- JK11 Blood Leech, Drained ----------------------------------------------------------------------------------------

blood_leech_215416 = _percent_hit(
    SPELL_BLOOD_LEECH, 'Blood Leech', School.SHADOW, 'Drains the target\'s blood.',
    f'{_D1}, JK11: 8, 23 and 38 s into each ground phase on her tank (triggered, so a kicked Flay\'s lockout never '
    'blocks it): 40% of tank health (the tank row), heals her 1% (215410) and adds a Drained stack. Blood Leech '
    '22644\'s SV 2376.',
    icon=_ICON_BLOOD_LEECH, visual=JK_BLOOD_LEECH,
)

drained_215417 = _debuff(
    SPELL_DRAINED, 'Drained', School.SHADOW, 'Healing taken reduced by $s1%. Lasts $d.', 'Healing taken reduced.',
    f'{_D1}, JK11: each Blood Leech adds a stack (the script sets the count and refreshes the 30 s): healing taken '
    '-25% a stack, 3 at most (-75%, rule 26). The bots swap tanks at 2 (TauntSwapEntry). Not dispellable, '
    'NO_IMMUNITIES.',
    icon=_ICON_BLOOD_LEECH, duration_ms=DRAINED_MS, no_immunities=True, stacks=DRAINED_MAX_STACKS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_HEALING_PCT,
                    base_points=-(DRAINED_PCT_PER_STACK + 1), die_sides=1, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)

# --- JK1 the hard enrage ----------------------------------------------------------------------------------------------

frenzy_215418 = spell(
    id=SPELL_FRENZY, name='Frenzy', school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE, base_points=FRENZY_PCT,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_FRENZY,
    notes=f'{_D1}, JK1: the hard enrage at 6:00 on the cycle\'s clock (10 s into the sixth ground phase, ruling 21), '
          'with the raid emote (group 9): +300% damage done (her melee; her scripted percents x4 by script, since they '
          'ignore caster modifiers). No dispel type, so Purge and Tranquilizing Shot cannot take it. SV 870.',
    raw_overrides=kit_raw('Lost to the frenzy.', 'Damage done increased by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, SpellVisualID_1=JK_ENRAGE),
)

# --- JK13 Snatch (H) --------------------------------------------------------------------------------------------------

snatch_hold_215419 = _debuff(
    SPELL_SNATCH_HOLD, 'Snatch', School.SHADOW, 'Held under Jeklik as she feeds. Lasts $d.',
    'Rooted. Taking Shadow damage every second.',
    f'{_D1}, JK13 (heroic): after her last Dive of a run she holds a random player rooted under her low hover (s7 #27 '
    'A: no vehicle, the held player still attacks and casts): 12% a second of the reference row '
    '(spell_zg_jeklik_periodic), up to 10 s (11 s here: the script ends it when she drops them at 1.5% of her health '
    'taken, at the run\'s end or when they die). Not dispellable, NO_IMMUNITIES (a root immunity must not free them).',
    icon=_ICON_BLOOD_LEECH, duration_ms=SNATCH_HOLD_MS, no_immunities=True,
    effects=[_periodic(School.SHADOW, SNATCH_TICK_MS),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
)
scripted_by(snatch_hold_215419, SCRIPT_PERIODIC)

snatch_chain_215420 = spell(
    id=SPELL_SNATCH_CHAIN, name='Snatch', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
    duration_ms=SNATCH_HOLD_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BLOOD_LEECH,
    notes=f'{_D1}, JK13 (heroic): the blood chain she channels on the held player (s7 #27 A): SV 7270 '
          '(bloodbolt_chest, chain 13; VR RISKY, alternates SV 12655 / 680 in _visuals.py). IS_CHANNELED, no interrupt '
          'flags (a kick must not look like it freed the player). Look only.',
    raw_overrides=kit_raw('Jeklik feeds.', 'Fed upon.', CastingTimeIndex=1, InterruptFlags=0, AuraInterruptFlags=0,
                          ChannelInterruptFlags=0, AttributesEx=_ATTR1_IS_CHANNELED | ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_ALLOW_ACTION_DURING_CHANNEL,
                          SpellVisualID_1=JK_SNATCH),
)

# --- JK12 Burning Wake (H) --------------------------------------------------------------------------------------------

wake_burn_215421 = resolve_copy(
    SPELL_WAKE_BURN, 'Burning Wake', School.FIRE, 'The Dive\'s path burns.',
    f'{_D1}, JK12 (heroic): every Dive lane burns 15 s after she passes (a second BM ZoneSet: 5 yd circles 5 yd apart '
    'along each lane, orange, tag 221): 20% a second, the Liquid Fire rate. A copy of the resolve spell (Fire).',
    icon=_ICON_LIQUID_FIRE,
)

wake_look_215422 = _stalker_look(
    SPELL_WAKE_LOOK, 'Burning Wake', SHIPPED_FLAME_ZONE_8,
    f'{_D1}, JK12 (heroic): the lane\'s fire on 301403 stalkers every 15 yd along it for 15 s (SV 90508, the shipped '
    '8 yd flame zone, VR JK12). Look only.',
    icon=_ICON_LIQUID_FIRE,
)

# --- looks on her -----------------------------------------------------------------------------------------------------

dive_trail_215424 = self_visual(
    SPELL_DIVE_TRAIL, 'Dive', JK_DIVE,
    f'{_D1}, JK3: the dive\'s trail she (and the shade) casts on itself at the strike: Charge 22911\'s SV 3783. Look '
    'only.',
    icon=_ICON_CHARGE,
)

bat_eaten_215425 = self_visual(
    SPELL_BAT_EATEN, 'Blood Feast', JK_BLOOD_LEECH,
    f'{_D1}, JK6: the blood on her as she eats the bats still alive at a landing (SV 2376). Look only.',
    icon=_ICON_BAT_FORM,
)
