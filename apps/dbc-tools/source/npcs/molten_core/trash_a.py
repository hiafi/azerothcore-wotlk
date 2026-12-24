"""
Molten Core build T1: trash kit A's data (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.13; the
Approach tables of docs/dungeons/molten-core-lucifron-rework.md and molten-core-magmadar-rework.md). Spells
225880-225959, creatures 302385-302394 (`._common` SPELL_SLICES, CREATURE_RANGES). The C++ twin is
modules/mod-dungeon-bosses src/MoltenCore/TrashKitsA.cpp (the scripts) and TrashKitsALogic.h (ids and numbers);
lib/test_mcore_trash_a.py pins both sides. The texts and the retired SmartAI rows are rev_trash_a_molten_core.sql.

  225880  Meteor Fists          Molten Giant: the 4 s windup
  225881  Meteor Fists          Molten Giant: a share of the hit (Fire)
  225882  Knock Away            Molten Giant: 20% of the tank row and the throw, no threat cut (Physical)
  225883  Soul Burn             Firelord: 4% a second for 16 s, silence, half Physical damage done; Magic
  225884  Lava Spawn            Firelord: a Spawn, an imp or a hound rises (look)
  225885  Fireball              Lava Spawn: 8% (Fire), a 2 s cast
  225886  Molten Path           Lava Annihilator: on the player it walks at (yellow ring)
  225887  Molten Path           Lava Annihilator: the burning ground, 15% a second (Fire)
  225888  Molten Path           Lava Annihilator: a patch's look, on the kit's stalker
  225889  Fire Nova             Flame Imp: the 1.5 s windup of the chorus
  225890  Fire Nova             Flame Imp: the chorus on everyone, 30% with the whole swarm alive (Fire)
  225891  Serrated Bite         Core Hound: 0.3% of the tank row a second a stack, 10 at most (Physical, a bleed)
  225892  Reignite              Core Hound: the fallen rise (look)
  225893  Kindling              Ancient Core Hound: the 4 s mark (orange ring)
  225894  Kindling              Ancient Core Hound: the pool, 25% a second (Fire)
  225895  Lava Breath           Ancient Core Hound: the 3 s windup and the flames
  225896  Lava Breath           Ancient Core Hound: 60% in the cone (Fire)
  225897  Lava Breath           Ancient Core Hound: 30% of the tank row to its tank (Fire)
  225898  Kindling              Ancient Core Hound: 4% a burnt pool to the whole raid (Fire)
  225899  Kindling              Ancient Core Hound: a pool goes up (look)

  302385  Lava Spawn            the Firelord's (npc_mcore_lava_spawn); stock 12265 is left alone
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT, RESOLVE_RAW
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    cast_bar,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    BRAND_SV_MARKER_ORANGE,
    BRAND_SV_MARKER_YELLOW,
    LUC_SV_KNOCK_AWAY,
    LUC_SV_SOUL_BURN,
    MAG_SV_BREATH,
    MAG_SV_NOVA,
    TRK_SV_ANNIHILATOR_PATH,
    TRK_SV_FIRELORD_SPAWN,
    TRK_SV_GIANT_SMASH_SHAKE,
    TRK_SV_HOUND_DIES,
    TRK_SV_IMP_NOVA,
)

_T1 = 'Molten Core T1'

# --- ids (TrashKitsALogic.h: the same names; the test pins them) ------------------------------------------------------

SPELL_FISTS_BAR = 225880
SPELL_FISTS_SHARE = 225881
SPELL_KNOCK_AWAY = 225882
SPELL_SOUL_BURN = 225883
SPELL_SPAWN_RISE = 225884
SPELL_FIREBALL = 225885
SPELL_PATH_MARK = 225886
SPELL_PATH_BURN = 225887
SPELL_PATH_LOOK = 225888
SPELL_NOVA_BAR = 225889
SPELL_NOVA_HIT = 225890
SPELL_SERRATED_BITE = 225891
SPELL_HOUND_RISE = 225892
SPELL_KINDLING_MARK = 225893
SPELL_KINDLING_BURN = 225894
SPELL_BREATH_BAR = 225895
SPELL_BREATH_HIT = 225896
SPELL_BREATH_TANK = 225897
SPELL_DETONATE_HIT = 225898
SPELL_DETONATE_LOOK = 225899

NPC_LAVA_SPAWN = 302385

# --- numbers (TrashKitsALogic.h where it has the name) ----------------------------------------------------------------

FISTS_WARN_MS = 4000
KNOCK_AWAY_HUNDREDTHS = 2000            # T1's number: 20% of the row (the kit's spell_dungeon_refflat_damage)
KNOCK_AWAY_XY = 75                      # stock Knock Away 18945: 7.5 yd a second out
KNOCK_AWAY_Z = 125                      # ... and the middle of its 11 to 14 up
SOUL_BURN_HUNDREDTHS = 400              # T1's number, a second (stock: 250 a second)
SOUL_BURN_MS = 16000                    # stock 19393
SOUL_BURN_PHYSICAL_PCT = -50            # stock 19393
FIREBALL_HUNDREDTHS = 800               # T1's number
FIREBALL_CAST_MS = 2000                 # stock 19391
FIREBALL_SPEED = 24.0                   # stock 19391
PATH_MS = 8000
CHORUS_CAST_MS = 1500
BITE_HUNDREDTHS = 30                    # T1's number, a second a stack (stock: 50 a second)
BITE_MS = 30000                         # stock 19771
BITE_MAX_STACKS = 10                    # stock 19771
KINDLING_MARK_MS = 4000
BREATH_WARN_MS = 3000
BREATH_TANK_HUNDREDTHS = 3000           # T1's number: half the cone's 60%

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_DISPEL_MAGIC = 1
_MECHANIC_SILENCE = 9
_MECHANIC_BLEED = 15
_SCHOOL_MASK_PHYSICAL = 1
_INTERRUPT_KICK = 15                    # movement, pushback, the interrupt, the auto attack
_PREVENTION_SILENCE = 1
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_FLAGS_EXTRA_NO_XP = 0x40
_FLAGS_EXTRA_NO_ASSIST = 0x02000000 | 0x04000000

_CDI_LAVA_SPAWN = 2172                  # the display of stock Lava Spawn 12265

# Stock icons (client Spell.dbc).
_ICON_FISTS = 1137                      # Eruption 19497
_ICON_KNOCK_AWAY = 314                  # Knock Away 18945
_ICON_SOUL_BURN = 816                   # Soul Burn 19393
_ICON_LAVA_SPAWN = 140                  # Summon Lava Spawn 19392
_ICON_FIREBALL = 185                    # Fireball 19391
_ICON_PATH = 937                        # Conflagration 23023
_ICON_FIRE_NOVA = 33                    # Fire Nova 20602
_ICON_SERRATED_BITE = 245               # Serrated Bite 19771
_ICON_KINDLING = 37                     # Lava Bomb 19411
_ICON_BREATH = 1197                     # Lava Breath 19272

_SCRIPT_DAMAGE = 'spell_dungeon_refflat_damage'
_SCRIPT_PERIODIC = 'spell_dungeon_refflat_periodic'
_PERCENT = f'{_T1}: a percent of the reference row in hundredths, set by the kit\'s spell_dungeon_refflat_* scripts'
_SCRIPTED = f'{_T1}: the script sets the amount from the reference row (CastCustomSpell)'
_FIXED_PCT = f'{_T1}: a flat percent of the stock spell, not a damage or healing value'


# --- builders ---------------------------------------------------------------------------------------------------------

def _hit(spell_id: int, name: str, school: School, desc: str, notes: str, *, icon: int, visual: int = 0,
         hundredths: int = 0, more_effects: tuple = (), cast_ms: int = 0, **raw):
    """One hit on one target with the resolve spell's attribute set. `hundredths` of a percent of the reference row
    (the tank row on the tank); 0: the script passes the amount."""
    row = kit_raw(desc, instant=not cast_ms, **{**RESOLVE_RAW, 'InterruptFlags': 0, 'PreventionType': 0, **raw})
    if cast_ms:
        row.pop('CastingTimeIndex', None)
    if visual:
        row['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, cast_time_ms=cast_ms, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths, die_sides=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_PERCENT if hundredths else _SCRIPTED),
                 *more_effects],
        spell_icon_id=icon, notes=notes, raw_overrides=row,
    )
    if hundredths:
        scripted_by(s, _SCRIPT_DAMAGE)
    return s


def _mark(spell_id: int, name: str, duration_ms: int, visual: int, text: str, notes: str, *, icon: int):
    """A mark on a player: a DUMMY debuff, no dispel, not dodged by an immunity (the mechanic is the registry's)."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


def _dot(spell_id: int, name: str, school: School, hundredths: int, duration_ms: int, desc: str, text: str,
         notes: str, *, icon: int, visual: int, dispel: int = 0, mechanic: int = 0, more_effects: tuple = (), **raw):
    """A debuff that ticks every second for `hundredths` of a percent of the reference row (the tank row on the tank),
    a stack."""
    s = spell(
        id=spell_id, name=name, school=school, dispel=dispel, mechanic=mechanic, attributes=ATTR0_AURA_IS_DEBUFF,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=hundredths,
                        die_sides=0, amplitude=1000, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                        potency_excluded=_PERCENT),
                 *more_effects],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(desc, aura_text(text), instant=True, **{
            'SpellVisualID_1': visual, 'DefenseType': 1, 'InterruptFlags': 0, 'PreventionType': 0,
            'AttributesEx': ATTR1_NO_THREAT, 'AttributesEx2': ATTR2_IGNORE_LINE_OF_SIGHT,
            'AttributesEx3': ATTR3_IGNORE_CASTER_MODIFIERS, 'AttributesEx4': ATTR4_NO_CAST_LOG,
            'AuraInterruptFlags': _AURA_INTERRUPT_CHANGE_MAP, **raw}),
    )
    scripted_by(s, _SCRIPT_PERIODIC)
    return s


# --- Molten Giant 11658 -----------------------------------------------------------------------------------------------

molten_giant_11658 = creature_template_columns(11658, **add_binding('npc_mcore_molten_giant'))

fists_bar_225880 = cast_bar(
    SPELL_FISTS_BAR, 'Meteor Fists', FISTS_WARN_MS, 'Both fists come down on one target.',
    f'{_T1}, Molten Giant: the 4 s windup; the registry\'s Soak (10 yd on his tank) owns the hit. Must land. Smash\'s '
    'shake (SV 5559).',
    icon=_ICON_FISTS, visual=TRK_SV_GIANT_SMASH_SHAKE, school=School.FIRE,
)

fists_share_225881 = _hit(
    SPELL_FISTS_SHARE, 'Meteor Fists', School.FIRE, 'A blow meant to be shared.',
    f'{_T1}, Molten Giant: one share of the hit on everyone within 10 yd of his tank: 10% of the reference row per '
    'player of the raid in all (200% at 20), split evenly (DungeonKit::SplitShares). The share is the script\'s base '
    'points. No Weakened (a shared hit).',
    icon=_ICON_FISTS,
)

knock_away_225882 = _hit(
    SPELL_KNOCK_AWAY, 'Knock Away', School.NORMAL, 'Knocks the target away.',
    f'{_T1}, Molten Giant: stock Knock Away 18945 without its threat cut (spell_gen_knock_away is not bound): 20% of '
    'the tank row and the stock throw, about 10 yd. The script holds it while the landing is lava.',
    icon=_ICON_KNOCK_AWAY, visual=LUC_SV_KNOCK_AWAY, hundredths=KNOCK_AWAY_HUNDREDTHS,
    more_effects=(Effect(type=EffectType.KNOCK_BACK, base_points=KNOCK_AWAY_Z, die_sides=0,
                         misc_value=KNOCK_AWAY_XY, implicit_target_a=TARGET_UNIT_TARGET_ANY),),
)

# --- Firelord 11668 and its Lava Spawns -------------------------------------------------------------------------------

firelord_11668 = creature_template_columns(11668, **add_binding('npc_mcore_firelord'))

lava_spawn_302385 = creature_template(
    NPC_LAVA_SPAWN, 'Lava Spawn',
    **{**KIT_CREATURE, 'unit_flags': 0, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
       'speed_run': 1.71429, 'dmgschool': 2, 'BaseAttackTime': 1500, 'HealthModifier': 5.0, 'DamageModifier': 5.0,
       'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0, 'maxgold': 0,
       'flags_extra': _FLAGS_EXTRA_NO_XP | _FLAGS_EXTRA_NO_ASSIST, 'ScriptName': 'npc_mcore_lava_spawn',
       # its raid heroic body (WP H): the id molten_core.py `_HEROIC_ID` predicts, reconciled with the lock at CHECK
       'difficulty_entry_2': 311013},
)
creature_model(NPC_LAVA_SPAWN, display_id=_CDI_LAVA_SPAWN)

soul_burn_225883 = _dot(
    SPELL_SOUL_BURN, 'Soul Burn', School.FIRE, SOUL_BURN_HUNDREDTHS, SOUL_BURN_MS,
    'Burns an enemy, silences it and reduces the Physical damage it deals by $s3%.',
    'Burning. Silenced, Physical damage dealt reduced.',
    f'{_T1}, Firelord: stock Soul Burn 19393 at 4% of the reference row a second for its 16 s, with the silence and '
    'the -50% Physical damage; one every 10 s on anyone. Magic: a dispel is the answer (the descriptor\'s list).',
    icon=_ICON_SOUL_BURN, visual=LUC_SV_SOUL_BURN, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_SILENCE,
    more_effects=(
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_SILENCE, base_points=0,
               implicit_target_a=TARGET_UNIT_TARGET_ANY),
        Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_DONE,
               base_points=SOUL_BURN_PHYSICAL_PCT, die_sides=0, misc_value=_SCHOOL_MASK_PHYSICAL,
               implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_FIXED_PCT),
    ),
)

spawn_rise_225884 = self_visual(
    SPELL_SPAWN_RISE, 'Lava Spawn', TRK_SV_FIRELORD_SPAWN,
    f'{_T1}: one more of a pack rises: a Lava Spawn, the imps and hounds a bigger raid adds (SV 33). Look only.',
    icon=_ICON_LAVA_SPAWN, school=School.FIRE,
)

fireball_225885 = _hit(
    SPELL_FIREBALL, 'Fireball', School.FIRE, 'Hurls a ball of fire.',
    f'{_T1}, Lava Spawn: stock Fireball 19391 (2 s, 24 yd a second) at 8% of the reference row, at a random player '
    'every 6 s. A kick or a silence stops it.',
    icon=_ICON_FIREBALL, visual=516, hundredths=FIREBALL_HUNDREDTHS, cast_ms=FIREBALL_CAST_MS,
    InterruptFlags=_INTERRUPT_KICK, PreventionType=_PREVENTION_SILENCE, Speed=FIREBALL_SPEED,
)

# --- Lava Annihilator 11665 -------------------------------------------------------------------------------------------

lava_annihilator_11665 = creature_template_columns(11665, **add_binding('npc_mcore_lava_annihilator'))

path_mark_225886 = _mark(
    SPELL_PATH_MARK, 'Molten Path', PATH_MS, BRAND_SV_MARKER_YELLOW, 'It walks at you. Lead it along the edge.',
    f'{_T1}, Lava Annihilator: on the player it walks at for 8 s; the script moves it and takes it off. The yellow '
    'ring.',
    icon=_ICON_PATH,
)

path_burn_225887 = resolve_copy(
    SPELL_PATH_BURN, 'Molten Path', School.FIRE, 'The ground burns behind it.',
    f'{_T1}, Lava Annihilator: a 3 yd patch every 3 yd it walks, 15% of the reference row a second for 12 s (one '
    'ZoneSet). A copy of the resolve spell (Fire).',
    icon=_ICON_PATH,
)

path_look_225888 = spell(
    id=SPELL_PATH_LOOK, name='Molten Path', school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_PATH,
    notes=f'{_T1}, Lava Annihilator: a patch of its path, worn by the kit\'s stalker until the patch goes (SV 10483). '
          'Look only; the registry\'s ring is the exact edge.',
    raw_overrides=kit_raw(instant=True, SpellVisualID_1=TRK_SV_ANNIHILATOR_PATH, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, InterruptFlags=0),
)

# --- Flame Imp 11669 --------------------------------------------------------------------------------------------------

flame_imp_11669 = creature_template_columns(11669, **add_binding('npc_mcore_flame_imp'))

nova_bar_225889 = cast_bar(
    SPELL_NOVA_BAR, 'Fire Nova', CHORUS_CAST_MS, 'The whole swarm draws breath.',
    f'{_T1}, Flame Imp: the windup every living imp casts together, 1.5 s before each beat. Must land. Fire Nova\'s '
    'SV 963.',
    icon=_ICON_FIRE_NOVA, visual=TRK_SV_IMP_NOVA, school=School.FIRE,
)

nova_hit_225890 = _hit(
    SPELL_NOVA_HIT, 'Fire Nova', School.FIRE, 'The swarm burns as one.',
    f'{_T1}, Flame Imp: every 8 s on every player within 60 yd: 30% of the reference row with the whole swarm alive, '
    'less by the share that is dead. One hit for the swarm; the amount is the script\'s.',
    icon=_ICON_FIRE_NOVA,
)

# --- Core Hound 11671 -------------------------------------------------------------------------------------------------

core_hound_11671 = creature_template_columns(11671, **add_binding('npc_mcore_core_hound'))

serrated_bite_225891 = _dot(
    SPELL_SERRATED_BITE, 'Serrated Bite', School.NORMAL, BITE_HUNDREDTHS, BITE_MS, 'Tears the flesh. Stacks.',
    'Bleeding.',
    f'{_T1}, Core Hound: stock Serrated Bite 19771 (30 s, 10 stacks shared by the pack) at 0.3% of the tank row a '
    'second a stack.',
    icon=_ICON_SERRATED_BITE, visual=372, mechanic=_MECHANIC_BLEED, CumulativeAura=BITE_MAX_STACKS,
)

hound_rise_225892 = self_visual(
    SPELL_HOUND_RISE, 'Reignite', TRK_SV_HOUND_DIES,
    f'{_T1}, Core Hound: a fallen hound stands up (the nova, SV 5442). Look only.',
    icon=_ICON_FIRE_NOVA, school=School.FIRE,
)

# --- Ancient Core Hound 11673 -----------------------------------------------------------------------------------------

ancient_core_hound_11673 = creature_template_columns(11673, **add_binding('npc_mcore_ancient_core_hound'))

kindling_mark_225893 = _mark(
    SPELL_KINDLING_MARK, 'Kindling', KINDLING_MARK_MS, BRAND_SV_MARKER_ORANGE, 'Fire gathers under you.',
    f'{_T1}, Ancient Core Hound: 4 s on one player; the pool lands where they stand then. The orange ring.',
    icon=_ICON_KINDLING,
)

kindling_burn_225894 = resolve_copy(
    SPELL_KINDLING_BURN, 'Kindling', School.FIRE, 'The ground burns.',
    f'{_T1}, Ancient Core Hound: a 4 yd pool, 25% of the reference row a second, until its breath takes it or it dies. '
    'A copy of the resolve spell (Fire).',
    icon=_ICON_KINDLING,
)

breath_bar_225895 = cast_bar(
    SPELL_BREATH_BAR, 'Lava Breath', BREATH_WARN_MS, 'Breathes fire in front of it.',
    f'{_T1}, Ancient Core Hound: the 3 s windup of the 54 degree, 35 yd cone (the registry owns the hit). Must land. '
    'Lava Breath\'s SV 4062.',
    icon=_ICON_BREATH, visual=MAG_SV_BREATH, school=School.FIRE,
)

breath_hit_225896 = resolve_copy(
    SPELL_BREATH_HIT, 'Lava Breath', School.FIRE, 'Breathes fire in front of it.',
    f'{_T1}, Ancient Core Hound: 60% of the reference row in the cone, its own tank spared (225897). A copy of the '
    'resolve spell (Fire).',
    icon=_ICON_BREATH,
)

breath_tank_225897 = _hit(
    SPELL_BREATH_TANK, 'Lava Breath', School.FIRE, 'Breathes fire in front of it.',
    f'{_T1}, Ancient Core Hound: 30% of the tank row to the tank it breathes at, who has to stand there.',
    icon=_ICON_BREATH, hundredths=BREATH_TANK_HUNDREDTHS,
)

detonate_hit_225898 = _hit(
    SPELL_DETONATE_HIT, 'Kindling', School.FIRE, 'The pool goes up.',
    f'{_T1}, Ancient Core Hound: 4% of the reference row to the whole raid for every pool a breath burnt, one hit for '
    'all of them; the amount is the script\'s.',
    icon=_ICON_KINDLING,
)

detonate_look_225899 = self_visual(
    SPELL_DETONATE_LOOK, 'Kindling', MAG_SV_NOVA,
    f'{_T1}, Ancient Core Hound: a pool goes up, on a stalker at its place (the nova, SV 5442). Look only.',
    icon=_ICON_KINDLING, school=School.FIRE,
)
