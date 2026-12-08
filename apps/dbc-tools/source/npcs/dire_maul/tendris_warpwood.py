"""
Dire Maul build WP-D5: Tendris Warpwood (11489), "The Ancients Rise", normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D5 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-2-west.md "Tendris Warpwood", TW1-TW7; hub rulings 35-39). WP-D5 owns this file: its spells
sit in kSpellsTendris 217600-217659 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); TendrisLogic.h names
the same ids at the same offsets (lib/test_dire_maul_tendris.py pins both sides).

- 11489 Tendris Warpwood: boss_tendris_warpwood_rework (boss_columns: SmartAI off, this WP's rev drops his four
  SmartAI rows and his formation; HealthModifier for 180,000 on the level 60 elite base 3,052; heroic 300,000 is
  WP-H's; immunity set -251 kept). DamageModifier stays the stock 8 (TW7: his stock melee).
- 301655 Warpwood Sapling: TW1's add (npc_dm_warpwood_sapling): 3,000 / 5,000 (R1 B; the script sets both), rooted, the
  Sapling look grown by scale 0.4 to 1.0. Heroic Saplings take 90% less damage (217609, No Other Tool).
- 301656 Ironbark Protector: a grown Sapling (npc_dm_warpwood_protector): 25,000 / 45,000 (the script sets both),
  elite melee at the stock 11459's DamageModifier 6 (designer question 5), its own Trample (TW6). Not the stock 11459.
- 301657 Windblown Seed: TW5 heroic, the seed's look under its one-seat Soak (a kit helper, the Sapling look at scale
  0.15; designer question 4: a GO seed needs a new GO template id).

Spells. His hits are a percent of the reference row (the tank row on the tank), all through the registry (resolve
copies). Every damage spell ignores caster modifiers (rule 2). The kick table (s3.5): Grasping Vines is kickable
(Nature); the Tramples must land (InterruptFlags 0).

  217600  Trample                 TW2 his 3 s bar (Physical, not kickable)
  217601  Trample                 TW2 the 12 yd hit, 60% (heroic 90%) (resolve copy, Physical)
  217602  Trample                 TW2 / TW6 the stomp ring as it lands (SV 8083)
  217603  Grasping Vines          TW3 the 2 s kickable bar (Nature)
  217604  Grasping Vines          TW3 the 15 yd hit, 30% (heroic 50%) (resolve copy, Nature)
  217605  Grasping Vines          TW3 the 3 s root rider (ruling 37; SV 838)
  217606  Entangle                TW4 the 4 yd eruption, 50% (heroic 70%) (resolve copy, Nature; SV 38)
  217607  Ancients, Rise          TW1 a Sapling breaking out or hardening (SV 90344)
  217608  Sapling Growth          TW1 the growth clock on a Sapling (the bar players read; the script times it)
  217609  Ironbark Sapling        TW5 heroic: a Sapling takes 90% less damage
  217610  Trample                 TW6 the Protector's 2 s bar (Physical, not kickable)
  217611  Trample                 TW6 the Protector's 8 yd hit, 40% (heroic 60%) (resolve copy, Physical)
  217612  Seed Burst              TW5 heroic: a stamped seed bursts, 15% to the stamper (resolve copy, Nature)
  217613-217659 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR1_NO_THREAT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    IMMUNITY_BOSS_STUN,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_CREATURE,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    TYPE_ELEMENTAL,
    boss_columns,
    heroic_entry,
    cast_bar,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    DISPLAY_PROTECTOR,
    DISPLAY_SAPLING,
    TW_BED,
    TW_ENTANGLE,
    TW_TRAMPLE,
    TW_VINES,
)

_D5 = 'Dire Maul build WP-D5 (Tendris Warpwood)'

# --- ids (TendrisLogic.h TendrisSpells, TendrisCreatures: the same names at the same offsets) -------------------------

TENDRIS = 11489
NPC_SAPLING = 301655
NPC_PROTECTOR = 301656
NPC_SEED = 301657

SPELL_TRAMPLE_CAST = 217600
SPELL_TRAMPLE_HIT = 217601
SPELL_TRAMPLE_LOOK = 217602
SPELL_VINES_CAST = 217603
SPELL_VINES_HIT = 217604
SPELL_VINES_ROOT = 217605
SPELL_ENTANGLE_HIT = 217606
SPELL_BED_LOOK = 217607
SPELL_SAPLING_GROWTH = 217608
SPELL_SAPLING_BARK = 217609
SPELL_PROT_TRAMPLE_CAST = 217610
SPELL_PROT_TRAMPLE_HIT = 217611
SPELL_SEED_BURST = 217612
SPELLS_USED = 13

# --- numbers (TendrisLogic.h Tune; the test pins them) ----------------------------------------------------------------

BASE_HP_60_ELITE = 3052             # creature_classlevelstats level 60, class 1, basehp0 (his and the adds' row)
BOSS_HEALTH = 180000
SAPLING_HEALTH = 3000               # heroic 5,000: the script sets it (Tune::kSaplingHealth; R1 B)
PROTECTOR_HEALTH = 25000            # heroic 45,000: the script sets it (Tune::kProtectorHealth)
PROTECTOR_DAMAGE_MODIFIER = 6.0     # the stock Ironbark Protector 11459's (designer question 5)
TRAMPLE_CAST_MS = 3000
VINES_CAST_MS = 2000
VINES_ROOT_MS = 3000                # ruling 37
GROW_MS = 15000                     # heroic 12,000: the script sets the aura's duration
HEROIC_DAMAGE_TAKEN_PCT = 90
PROT_TRAMPLE_CAST_MS = 2000

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_INTERRUPT_FLAGS_KICKABLE = 15              # the project's kickable casts (movement, pushback, interrupt, ...)
_PREVENTION_SILENCE = 1
_DEFENSE_MAGIC = 1
_FLAGS_EXTRA_NO_XP = 0x40

_SCRIPT_PCT = f'{_D5}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_TRAMPLE = 168             # Trample 5568
_ICON_ROOTS = 20                # Grasping Vines 22924, Entangle 22994
_ICON_BARKSKIN = 689            # Barkskin 22812

# --- the creatures ----------------------------------------------------------------------------------------------------

tendris_11489 = creature_template_columns(
    TENDRIS, **boss_columns('boss_tendris_warpwood_rework', health_modifier(BASE_HP_60_ELITE, BOSS_HEALTH),
                            CreatureImmunitiesId=-251),
)

warpwood_sapling_301655 = creature_template(
    NPC_SAPLING, 'Warpwood Sapling',
    **{**KIT_CREATURE, 'type': TYPE_ELEMENTAL, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1,
       'HealthModifier': health_modifier(BASE_HP_60_ELITE, SAPLING_HEALTH), 'DamageModifier': 0.0,
       'detection_range': 0.0, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'lootid': 0, 'ScriptName': 'npc_dm_warpwood_sapling', 'difficulty_entry_1': heroic_entry(NPC_SAPLING)},
)
creature_model(NPC_SAPLING, display_id=DISPLAY_SAPLING)

ironbark_protector_301656 = creature_template(
    NPC_PROTECTOR, 'Ironbark Protector',
    **{**KIT_CREATURE, 'type': TYPE_ELEMENTAL, 'minlevel': 60, 'maxlevel': 60, 'rank': 1, 'unit_class': 1,
       'HealthModifier': health_modifier(BASE_HP_60_ELITE, PROTECTOR_HEALTH),
       'DamageModifier': PROTECTOR_DAMAGE_MODIFIER, 'detection_range': 20.0,
       'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP, 'lootid': 0,
       'ScriptName': 'npc_dm_warpwood_protector', 'difficulty_entry_1': heroic_entry(NPC_PROTECTOR)},
)
creature_model(NPC_PROTECTOR, display_id=DISPLAY_PROTECTOR)

windblown_seed_301657 = creature_template(
    NPC_SEED, 'Windblown Seed',
    **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_SEED, display_id=DISPLAY_SAPLING)


# --- TW2 Trample, TW6 the Protector's Trample -------------------------------------------------------------------------

trample_cast_217600 = cast_bar(
    SPELL_TRAMPLE_CAST, 'Trample', TRAMPLE_CAST_MS, 'Tramples everything around him.',
    f'{_D5}, TW2: his 3 s bar at 8 s, then every 12 s (a landed Grasping Vines starts it at once). He stands still; '
    'Physical, not kickable (it must land; rule 15: a refused bar retries each second). The 12 yd circle (217601) is '
    'the registry\'s, registered with the bar (tag 511).',
    icon=_ICON_TRAMPLE,
)

trample_hit_217601 = resolve_copy(
    SPELL_TRAMPLE_HIT, 'Trample', School.NORMAL, 'Trampled.',
    f'{_D5}, TW2: 12 yd round him, 60% (heroic 90%) of the reference row to every player inside, the tank included. '
    'Every Sapling inside dies at once (the script); heroic Protectors inside lose half their health. Copy of the '
    'resolve spell (Physical).',
    icon=_ICON_TRAMPLE,
)

trample_look_217602 = self_visual(
    SPELL_TRAMPLE_LOOK, 'Trample', TW_TRAMPLE,
    f'{_D5}, TW2 / TW6: the stomp ring as a Trample lands, on him or a Protector (V TW_TRAMPLE, SV 8083; never SV 672, '
    'the stock Trample\'s taunt glyph). Visual only.',
    icon=_ICON_TRAMPLE,
)

prot_trample_cast_217610 = cast_bar(
    SPELL_PROT_TRAMPLE_CAST, 'Trample', PROT_TRAMPLE_CAST_MS, 'Tramples everything around it.',
    f'{_D5}, TW6: an Ironbark Protector\'s 2 s bar, 10 s after it hardens, then every 10 s. Physical, not kickable. '
    'The 8 yd circle (217611) is the registry\'s, owned by Tendris and anchored on the Protector (tag 513).',
    icon=_ICON_TRAMPLE,
)

prot_trample_hit_217611 = resolve_copy(
    SPELL_PROT_TRAMPLE_HIT, 'Trample', School.NORMAL, 'Trampled by an Ironbark Protector.',
    f'{_D5}, TW6: 8 yd round the Protector, 40% (heroic 60%) of the reference row, the tank included. Copy of the '
    'resolve spell (Physical).',
    icon=_ICON_TRAMPLE,
)

# --- TW3 Grasping Vines -----------------------------------------------------------------------------------------------

vines_cast_217603 = spell(
    id=SPELL_VINES_CAST, name='Grasping Vines', school=School.NATURE, cast_time_ms=VINES_CAST_MS, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D5}, TW3: the 2 s bar before every second Trample, with the yell. Nature, kickable (the interrupt '
          'list): a kick ends it and the Trample keeps its own time. Landed (the script, at the cast\'s end): '
          'everyone within 15 yd takes 217604 and the 3 s root 217605, and his Trample starts at once. The Grasping '
          'Vines look (V TW_VINES, SV 838).',
    raw_overrides=kit_raw('Calls the garden\'s roots.', InterruptFlags=_INTERRUPT_FLAGS_KICKABLE,
                          PreventionType=_PREVENTION_SILENCE, DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=TW_VINES,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

vines_hit_217604 = resolve_copy(
    SPELL_VINES_HIT, 'Grasping Vines', School.NATURE, 'Seized by the garden\'s roots.',
    f'{_D5}, TW3: the landed Vines on everyone within 15 yd of him, the tank included: 30% (heroic 50%) of the '
    'reference row, rider the 3 s root 217605 (DungeonKit::RegistryHit, tag 515, no Weakened). Copy of the resolve '
    'spell (Nature).',
    icon=_ICON_ROOTS,
)

vines_root_217605 = spell(
    id=SPELL_VINES_ROOT, name='Grasping Vines', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=VINES_ROOT_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_ROOTS,
    notes=f'{_D5}, TW3: the landed Vines\' 3 s root (ruling 37: over the 2 s limit, the root into the Trample). No '
          'mechanic and no dispel type: no freedom or immunity breaks it (rule 27). V TW_VINES (SV 838).',
    raw_overrides=kit_raw('Rooted by the garden.', 'Rooted.', instant=True, SpellVisualID_1=TW_VINES,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

# --- TW4 Entangle -----------------------------------------------------------------------------------------------------

entangle_hit_217606 = resolve_copy(
    SPELL_ENTANGLE_HIT, 'Entangle', School.NATURE, 'Caught in erupting roots.',
    f'{_D5}, TW4: a 4 yd eruption under each of two random players (the tank included), 2 s marker, 50% (heroic 70%) '
    'of the reference row (tag 512); anyone caught is pulled to his feet by the script. No root. Copy of the resolve '
    'spell (Nature); the Entangle look on each player hit (V TW_ENTANGLE, SV 38).',
    icon=_ICON_ROOTS, visual=TW_ENTANGLE,
)

# --- TW1 Ancients, Rise -----------------------------------------------------------------------------------------------

bed_look_217607 = self_visual(
    SPELL_BED_LOOK, 'Ancients, Rise', TW_BED,
    f'{_D5}, TW1: a Sapling breaking out of the floor, a Protector hardening, a seed sprouting (V TW_BED, the shipped '
    'splinter burst). Visual only.',
    icon=_ICON_ROOTS,
)

sapling_growth_217608 = spell(
    id=SPELL_SAPLING_GROWTH, name='Sapling Growth', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=GROW_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_BARKSKIN,
    notes=f'{_D5}, TW1: on every Sapling, the clock players read: it hardens into an Ironbark Protector when this runs '
          'out (15 s; heroic 12 s, the script sets the duration). A DUMMY aura with no handler; the script times the '
          'growth. Not dispellable.',
    raw_overrides=kit_raw('Growing.', 'Hardens into an Ironbark Protector when this ends.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

sapling_bark_217609 = spell(
    id=SPELL_SAPLING_BARK, name='Ironbark Sapling', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-HEROIC_DAMAGE_TAKEN_PCT - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_BARKSKIN,
    notes=f'{_D5}, TW5 heroic (No Other Tool): every heroic Sapling takes 90% less damage, so only his Trample clears '
          'a bed. His Trample kills it outright (Unit::Kill), past this aura. Not dispellable.',
    raw_overrides=kit_raw('Hard as ironbark.', 'Damage taken reduced by $s1%.', instant=True,
                          AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- TW5 heroic Seeds on the Wind -------------------------------------------------------------------------------------

seed_burst_217612 = resolve_copy(
    SPELL_SEED_BURST, 'Seed Burst', School.NATURE, 'A seed bursts underfoot.',
    f'{_D5}, TW5 heroic: a player (never the tank) who stands on a seed for 2 s stamps it out and takes 15% of the '
    'reference row (DungeonKit::RegistryHit, tag 514). An unstamped seed sprouts into a new Sapling after 10 s. Copy '
    'of the resolve spell (Nature).',
    icon=_ICON_ROOTS,
)
