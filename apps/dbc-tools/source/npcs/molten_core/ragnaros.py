"""
Molten Core build D10: Ragnaros's data (docs/dungeons/molten-core-ragnaros-rework.md; molten-core-build.HANDOFF.md
s3.7). Spells 225680-225799, creatures 302355-302374, gameobjects 301670-301679 (`._common` SPELL_SLICES). The C++ twin
is modules/mod-dungeon-bosses src/MoltenCore/RagnarosLogic.h; lib/test_mcore_ragnaros.py pins both sides. The texts,
his addon row and the buried hammer (gameobject 301670) are D10's rev
(data/sql/updates/pending_db_world/rev_ragnaros_molten_core.sql). Health is the script's (per player, at the pull).

Every hit is Fire, a percent of the reference row, resolved by the registry; none of them applies Weakened (s7 #21 A).
The seven runes hard mode has its own file (ragnaros_hard_mode.py).

  225680  Sulfuras Smash      his 3 s cast bar
  225681  Sulfuras Smash      on the player he marks
  225682  Sulfuras Smash      60% / 70% within 10 yd
  225683  Sulfuras Smash      the impact
  225684  Lava Wave           50% and a throw
  225685  Lava Wave           the embers a wave rolls with
  225686  Hammer in the Floor on him: +20% damage taken for 8 s
  225687  Hammer in the Floor the glow where it stands
  225688  Magma Trap          an armed trap
  225689  Magma Trap          it goes off
  225690  Magma Trap          25% to everyone
  225691  Wrath of Ragnaros   on a marked player
  225692  Wrath of Ragnaros   40% within 6 yd
  225693  Wrath of Ragnaros   the impact
  225694  Hand of Ragnaros    30% within 25 yd and a throw
  225695  Hand of Ragnaros    his blow
  225696  Lava                15% to whoever lands in it after a throw
  225697  Burning Wound       2% every 2 s a stack, on his tank
  225698  Splitting Blow      his 4 s cast bar
  225699  Splitting Blow      80% within 10 yd
  225700  Sons of Flame       a Son rises
  225701  Supernova           35% / 50% to everyone
  225702  Supernova           the look
  225703  Engulfing Flames    60% in the burning band
  225704  Engulfing Flames    the near band burns
  225705  Engulfing Flames    the middle band burns
  225706  Engulfing Flames    the far band burns
  225707  Magma Blast         60% when nobody is in his melee
  225708  Molten Seed         heroic: on every player while the seeds grow
  225709  Molten Seed         60% within 12 yd
  225710  Molten Seed         a seed on the floor
  225711  Molten Seed         it bursts
  225712  Molten Seed         a Molten Elemental is left behind
  225713  Living Meteor       heroic: the fall
  225714  Living Meteor       worn by a rolling meteor
  225715  Living Meteor       80% within 8 yd
  225716  Living Meteor       the touch's burst
  225717  Living Meteor       on the player it rolls after
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    boss_binding,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    RAG_CDI_METEOR,
    RAG_SV_BURNING_WOUND,
    RAG_SV_HAMMER_GLOW,
    RAG_SV_HAND,
    RAG_SV_MAGMA_BLAST,
    RAG_SV_METEOR_FALL,
    RAG_SV_METEOR_TOUCH,
    RAG_SV_METEOR_TRAIL,
    RAG_SV_MOLTEN_ELEMENTAL,
    RAG_SV_SEED,
    RAG_SV_SEED_BURST,
    RAG_SV_SMASH_IMPACT,
    RAG_SV_SMASH_MARK,
    RAG_SV_SONS_RISE,
    RAG_SV_SUPERNOVA,
    RAG_SV_TRAP,
    RAG_SV_TRAP_BURST,
    RAG_SV_WALL,
    RAG_SV_WAVE_EMBERS,
    RAG_SV_WRATH,
)

_D10 = 'Molten Core D10'

# --- ids (RagnarosLogic.h: the same names; the test pins them) --------------------------------------------------------

SPELL_SMASH_BAR = 225680
SPELL_SMASH_MARK = 225681
SPELL_SMASH_HIT = 225682
SPELL_SMASH_LOOK = 225683
SPELL_WAVE_HIT = 225684
SPELL_WAVE_LOOK = 225685
SPELL_HAMMER_IN_FLOOR = 225686
SPELL_HAMMER_GLOW = 225687
SPELL_TRAP_LOOK = 225688
SPELL_TRAP_BURST = 225689
SPELL_TRAP_HIT = 225690
SPELL_WRATH_MARK = 225691
SPELL_WRATH_HIT = 225692
SPELL_WRATH_LOOK = 225693
SPELL_HAND_HIT = 225694
SPELL_HAND_LOOK = 225695
SPELL_LAVA_LANDING = 225696
SPELL_BURNING_WOUND = 225697
SPELL_SPLIT_BAR = 225698
SPELL_SPLIT_HIT = 225699
SPELL_SONS_RISE = 225700
SPELL_SUPERNOVA_HIT = 225701
SPELL_SUPERNOVA_LOOK = 225702
SPELL_FLAMES_HIT = 225703
SPELL_FLAMES_NEAR = 225704
SPELL_FLAMES_MIDDLE = 225705
SPELL_FLAMES_FAR = 225706
SPELL_MAGMA_BLAST = 225707
SPELL_SEED_MARK = 225708
SPELL_SEED_HIT = 225709
SPELL_SEED_LOOK = 225710
SPELL_SEED_BURST = 225711
SPELL_ELEMENTAL_RISE = 225712
SPELL_METEOR_FALL = 225713
SPELL_METEOR_TRAIL = 225714
SPELL_METEOR_HIT = 225715
SPELL_METEOR_TOUCH = 225716
SPELL_METEOR_MARK = 225717

NPC_LIVING_METEOR = 302355
NPC_MOLTEN_ELEMENTAL = 302356

SCRIPT_ADD = 'npc_mcore_ragnaros_add'               # the Sons and the meteors, driven by him
SCRIPT_ELEMENTAL = 'npc_mcore_molten_elemental'
SCRIPT_REFFLAT = 'spell_dungeon_refflat_periodic'   # hundredths of a percent of the reference row a tick a stack

# --- numbers (RagnarosLogic.h Tune: the test pins each pair) ----------------------------------------------------------

SMASH_CAST_MS = 3000                # the follow and the lock
HAMMER_MS = 8000
HAMMER_TAKEN_PCT = 20
WRATH_MS = 2000
WOUND_HUNDREDTHS = 200
WOUND_TICK_MS = 2000
WOUND_MS = 20000
WOUND_CEILING = 50                  # the script's ceiling; the design has no cap
SPLIT_CAST_MS = 4000
SEEDS_MS = 8000

# --- engine values ----------------------------------------------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000    # neither calls for help nor answers a call
_CDI_MOLTEN_ELEMENTAL = 2075                        # stock Molten Elemental 11321, reach 1.5

# Stock icons (client Spell.dbc) already used by this package: Magma Splash 13880, Earthquake 19798, Conflagration
# 23023, Hunter's Mark 1130.
_ICON_MAGMA = 31
_ICON_QUAKE = 66
_ICON_FIRE = 937
_ICON_MARK = 538

_FIXED_PCT = f'{_D10}: a flat percent the design fixes, not a damage or healing value'
_REFFLAT = (f'{_D10}: hundredths of a percent of the dungeon reference row a tick a stack '
            '(spell_dungeon_refflat_periodic), not a scaled value')

# --- the creatures ----------------------------------------------------------------------------------------------------

ragnaros_11502 = creature_template_columns(11502, **boss_binding(11502))
son_of_flame_12143 = creature_template_columns(12143, **add_binding(SCRIPT_ADD))

living_meteor_302355 = creature_template(
    NPC_LIVING_METEOR, 'Living Meteor',
    **{**KIT_HELPER, 'minlevel': 63, 'maxlevel': 63, 'rank': 0, 'unit_class': 1, 'ScriptName': SCRIPT_ADD},
)
creature_model(NPC_LIVING_METEOR, display_id=RAG_CDI_METEOR)

molten_elemental_302356 = creature_template(
    NPC_MOLTEN_ELEMENTAL, 'Molten Elemental',
    **{**KIT_CREATURE, 'unit_flags': 0, 'minlevel': 62, 'maxlevel': 62, 'rank': 1, 'unit_class': 1,
       'HealthModifier': 10.0, 'DamageModifier': 5.0, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
       'maxgold': 0, 'detection_range': 0.0, 'RegenHealth': 0,
       'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': SCRIPT_ELEMENTAL},
)
creature_model(NPC_MOLTEN_ELEMENTAL, display_id=_CDI_MOLTEN_ELEMENTAL)


# --- builders ---------------------------------------------------------------------------------------------------------

def _dummy(target: int = TARGET_UNIT_CASTER) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=target)


def _state(spell_id: int, name: str, visual: int, text: str, notes: str, *, icon: int, duration_ms: int = -1,
           effect: Effect | None = None):
    """An aura a unit wears on itself: not dispellable, not stopped by an immunity. A look lasts as long as the body
    that wears it."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=[effect or _dummy()], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual, InterruptFlags=0,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _mark(spell_id: int, name: str, visual: int, duration_ms: int, text: str, notes: str, *, icon: int = _ICON_MARK):
    """On a player: a debuff that does nothing, says what comes, and goes with the script's own cleanup."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[_dummy(TARGET_UNIT_TARGET_ANY)], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _hit(spell_id: int, name: str, text: str, notes: str, *, icon: int = _ICON_FIRE, visual: int = 0):
    return resolve_copy(spell_id, name, School.FIRE, text, f'{_D10}, {notes} A copy of the resolve spell (Fire).',
                        icon=icon, visual=visual)


def _look(spell_id: int, name: str, visual: int, notes: str, *, icon: int = _ICON_FIRE):
    return self_visual(spell_id, name, visual, f'{_D10}, {notes} Look only.', icon=icon, school=School.FIRE)


# --- N1 Sulfuras Smash ------------------------------------------------------------------------------------------------

smash_bar_225680 = cast_bar(
    SPELL_SMASH_BAR, 'Sulfuras Smash', SMASH_CAST_MS, 'Raises Sulfuras over a player.',
    f'{_D10}, N1: the bar of the Smash; the circle and the waves are the registry\'s.', icon=_ICON_QUAKE,
    school=School.FIRE,
)
smash_mark_225681 = _mark(
    SPELL_SMASH_MARK, 'Sulfuras Smash', RAG_SV_SMASH_MARK, SMASH_CAST_MS, 'Sulfuras falls where you stand.',
    f'{_D10}, N1: on the player he marks, while the bar runs. Hunter\'s Mark\'s look.',
)
smash_hit_225682 = _hit(SPELL_SMASH_HIT, 'Sulfuras Smash', 'Sulfuras strikes the floor.',
                        'N1: 60% of the reference row within 10 yd, 70% on heroic (s7 #20 A).', icon=_ICON_QUAKE)
smash_look_225683 = _look(SPELL_SMASH_LOOK, 'Sulfuras Smash', RAG_SV_SMASH_IMPACT, 'N1: the hammer lands.',
                          icon=_ICON_QUAKE)
wave_hit_225684 = _hit(SPELL_WAVE_HIT, 'Lava Wave', 'Lava rolls over the floor.',
                       'N1: 50% of the reference row; the script throws whoever it catches 10 yd along.',
                       icon=_ICON_MAGMA)
wave_look_225685 = _state(SPELL_WAVE_LOOK, 'Lava Wave', RAG_SV_WAVE_EMBERS, 'Lava rolls over the floor.',
                          f'{_D10}, N1: the embers on the stalker that rolls with a wave.', icon=_ICON_MAGMA)
hammer_in_floor_225686 = _state(
    SPELL_HAMMER_IN_FLOOR, 'Hammer in the Floor', 0, 'Sulfuras is stuck: damage taken increased.',
    f'{_D10}, N1: +20% damage taken from every school for the 8 s Sulfuras is in the floor.', icon=_ICON_QUAKE,
    duration_ms=HAMMER_MS,
    effect=Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                  base_points=HAMMER_TAKEN_PCT, die_sides=0, misc_value=_SCHOOL_MASK_ALL,
                  implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_FIXED_PCT),
)
hammer_glow_225687 = _state(SPELL_HAMMER_GLOW, 'Hammer in the Floor', RAG_SV_HAMMER_GLOW, 'The floor glows.',
                            f'{_D10}, N1: the glow where Sulfuras stands.', icon=_ICON_QUAKE, duration_ms=HAMMER_MS)

# --- N2 Magma Trap ----------------------------------------------------------------------------------------------------

trap_look_225688 = _state(SPELL_TRAP_LOOK, 'Magma Trap', RAG_SV_TRAP, 'Magma waits under the floor.',
                          f'{_D10}, N2: an armed trap, until something sets it off.', icon=_ICON_MAGMA)
trap_burst_225689 = _look(SPELL_TRAP_BURST, 'Magma Trap', RAG_SV_TRAP_BURST, 'N2: a trap goes off.', icon=_ICON_MAGMA)
trap_hit_225690 = _hit(SPELL_TRAP_HIT, 'Magma Trap', 'Magma bursts from the floor.',
                       'N2: 25% of the reference row to everyone, once a trap.', icon=_ICON_MAGMA)

# --- N3 Wrath and Hand ------------------------------------------------------------------------------------------------

wrath_mark_225691 = _mark(SPELL_WRATH_MARK, 'Wrath of Ragnaros', 0, WRATH_MS, 'Wrath falls on you.',
                          f'{_D10}, N3: on a marked player for the 2 s of the circle; the circle is the look.',
                          icon=_ICON_FIRE)
wrath_hit_225692 = _hit(SPELL_WRATH_HIT, 'Wrath of Ragnaros', 'Fire falls on the marked players.',
                        'N3: 40% of the reference row within 6 yd and a 20 yd throw, no Weakened (s7 #21 A).')
wrath_look_225693 = _look(SPELL_WRATH_LOOK, 'Wrath of Ragnaros', RAG_SV_WRATH, 'N3: where a circle lands.')
hand_hit_225694 = _hit(SPELL_HAND_HIT, 'Hand of Ragnaros', 'Knocks everyone near him back.',
                       'N3: 30% of the reference row within 25 yd (s7 #17 A) and a 20 yd throw, no Weakened.')
hand_look_225695 = _look(SPELL_HAND_LOOK, 'Hand of Ragnaros', RAG_SV_HAND, 'N3: his blow.')
lava_landing_225696 = _hit(SPELL_LAVA_LANDING, 'Lava', 'Lands in the lava.',
                           'N3: 15% of the reference row, once, to a player a throw put into the lava. The lava\'s own '
                           'damage is the map\'s.', icon=_ICON_MAGMA)

# --- N4 Burning Wound -------------------------------------------------------------------------------------------------

burning_wound_225697 = spell(
    id=SPELL_BURNING_WOUND, name='Burning Wound', school=School.FIRE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=WOUND_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=WOUND_HUNDREDTHS - 1,
                    die_sides=1, amplitude=WOUND_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_REFFLAT)],
    spell_icon_id=_ICON_FIRE,
    notes=f'{_D10}, N4: a stack a melee hit of his, 2% of the reference row every 2 s each (200 hundredths), 20 s, a '
          'new stack puts the 20 s back. No cap in the design: 50 is a ceiling. No dispel. The Immolate State.',
    raw_overrides=kit_raw('Burns the target.', 'Taking Fire damage every $t1 sec for each stack.', instant=True,
                          CumulativeAura=WOUND_CEILING, EffectMiscValueB_1=WOUND_HUNDREDTHS,
                          SpellVisualID_1=RAG_SV_BURNING_WOUND, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(burning_wound_225697, SCRIPT_REFFLAT)

# --- N5 Splitting Blow ------------------------------------------------------------------------------------------------

split_bar_225698 = cast_bar(
    SPELL_SPLIT_BAR, 'Splitting Blow', SPLIT_CAST_MS, 'Buries Sulfuras and sinks into the lava.',
    f'{_D10}, N5: the bar of the Splitting Blow; the circle is the registry\'s.', icon=_ICON_QUAKE, school=School.FIRE,
)
split_hit_225699 = _hit(SPELL_SPLIT_HIT, 'Splitting Blow', 'Sulfuras is buried in the floor.',
                        'N5: 80% of the reference row within 10 yd.', icon=_ICON_QUAKE)
sons_rise_225700 = _look(SPELL_SONS_RISE, 'Sons of Flame', RAG_SV_SONS_RISE, 'N5: a Son rises.')
supernova_hit_225701 = _hit(SPELL_SUPERNOVA_HIT, 'Supernova', 'A Son of Flame reached the hammer.',
                            'N5: 35% of the reference row to everyone, 50% on heroic, once a Son.')
supernova_look_225702 = _look(SPELL_SUPERNOVA_LOOK, 'Supernova', RAG_SV_SUPERNOVA, 'N5: the Son bursts.')

# --- N6 Engulfing Flames ----------------------------------------------------------------------------------------------

flames_hit_225703 = _hit(SPELL_FLAMES_HIT, 'Engulfing Flames', 'Part of the floor burns.',
                         'N6: 60% of the reference row in the burning band.')
flames_near_225704 = _look(SPELL_FLAMES_NEAR, 'Engulfing Flames', RAG_SV_WALL[0], 'N6: the near band burns.')
flames_middle_225705 = _look(SPELL_FLAMES_MIDDLE, 'Engulfing Flames', RAG_SV_WALL[1], 'N6: the middle band burns.')
flames_far_225706 = _look(SPELL_FLAMES_FAR, 'Engulfing Flames', RAG_SV_WALL[2], 'N6: the far band burns.')

# --- Magma Blast ------------------------------------------------------------------------------------------------------

magma_blast_225707 = _hit(SPELL_MAGMA_BLAST, 'Magma Blast', 'Fires magma at a player out of his reach.',
                          'stock 20565 as a percent: 60% of the reference row to one player every 4 s while nobody is '
                          'in his melee.', icon=_ICON_MAGMA, visual=RAG_SV_MAGMA_BLAST)

# --- H7 Molten Seeds --------------------------------------------------------------------------------------------------

seed_mark_225708 = _mark(SPELL_SEED_MARK, 'Molten Seed', 0, SEEDS_MS, 'A seed grows where you stood.',
                         f'{_D10}, H7, heroic: on every player while the seeds grow; the seeds are the look.',
                         icon=_ICON_FIRE)
seed_hit_225709 = _hit(SPELL_SEED_HIT, 'Molten Seed', 'The seeds burst.',
                       'H7, heroic: 60% of the reference row within 12 yd of a seed.')
seed_look_225710 = _state(SPELL_SEED_LOOK, 'Molten Seed', RAG_SV_SEED, 'It grows.',
                          f'{_D10}, H7, heroic: a seed on the floor. The Living Bomb State.', icon=_ICON_FIRE,
                          duration_ms=SEEDS_MS)
seed_burst_225711 = _look(SPELL_SEED_BURST, 'Molten Seed', RAG_SV_SEED_BURST, 'H7, heroic: a seed bursts.')
elemental_rise_225712 = _look(SPELL_ELEMENTAL_RISE, 'Molten Seed', RAG_SV_MOLTEN_ELEMENTAL,
                              'H7, heroic: a Molten Elemental is left behind.')

# --- H8 Living Meteors ------------------------------------------------------------------------------------------------

meteor_fall_225713 = _look(SPELL_METEOR_FALL, 'Living Meteor', RAG_SV_METEOR_FALL, 'H8, heroic: the fall.')
meteor_trail_225714 = _state(SPELL_METEOR_TRAIL, 'Living Meteor', RAG_SV_METEOR_TRAIL, 'It rolls.',
                             f'{_D10}, H8, heroic: the embers a rolling meteor leaves.', icon=_ICON_FIRE)
meteor_hit_225715 = _hit(SPELL_METEOR_HIT, 'Living Meteor', 'The meteor bursts.',
                         'H8, heroic: 80% of the reference row within 8 yd when it reaches a player.')
meteor_touch_225716 = _look(SPELL_METEOR_TOUCH, 'Living Meteor', RAG_SV_METEOR_TOUCH, 'H8, heroic: the touch.')
meteor_mark_225717 = _mark(SPELL_METEOR_MARK, 'Living Meteor', RAG_SV_SMASH_MARK, -1, 'A Living Meteor hunts you.',
                           f'{_D10}, H8, heroic: on the player it rolls after, until the script takes it off.')
