"""
Dire Maul build WP-D1: Zevrim Thornhoof (11490), "The Altar Drinks", normal and heroic
(.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.5 D1 digest, s3.6, s3.8; build spec
docs/dungeons/dire-maul-1-east.md "Zevrim Thornhoof", ZT1-ZT7; hub rulings 14-16). WP-D1 owns this file: its spells
sit in kSpellsZevrim 217250-217309 (modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h); ZevrimLogic.h names the
same ids at the same offsets (lib/test_dire_maul_zevrim.py pins both sides).

- 11490 Zevrim Thornhoof: boss_zevrim_thornhoof_rework (boss_columns: SmartAI off, this WP's rev drops his three
  SmartAI rows; HealthModifier for 175,000 on the level 57 elite base 2,784; heroic 250,000 is WP-H's; immunity set
  -251 kept (s3.5 D1 digest); INSTANCE_BIND with both assist flags; detection 12). DamageModifier stays the stock 6.5
  (ZT7: his stock melee).
- 301630 Thorn Bindings: the Sacrifice's kill target on the victim (npc_dm_thorn_bindings): 4,000 / 4,800 (R1 B; the
  script sets both, so the heroic row needs no health of its own), rooted, no melee, the Ulduar Iron Roots look.
- 301631 Blood on the Stone: the pool's look (a kit helper), the minted bloodsplat quad scaled radius / 6.5.

Spells. His hits are a percent of the reference row (the tank row on the tank): the pools, lanes and walls through the
registry (resolve copies), the leech and the knife through the kit's spell_dungeon_refflat_damage, the heroic knife
through spell_dungeon_lethal_strike, Intense Pain through its own AuraScript (the heroic ramp). Every damage spell
ignores caster modifiers (rule 2). The kick table (s3.5): nothing of his is kickable; the Sacrifice's bar must land.

  217250  Sacrifice               ZT1 the 2 s bar beside the stone (Shadow, InterruptFlags 0)
  217251  Sacrifice               ZT1 the pull onto the stone (look on the victim)
  217252  Thorn Bindings          ZT1 the victim's root while bound (cast by the bindings)
  217253  Sacrifice               ZT1 the leech: 5% a second to the victim (refflat, Shadow)
  217254  Sacrifice               ZT1 the same amount healed on him (script amount)
  217255  Thorn Bindings          ZT1 the bindings' drain look on him
  217256  The Knife Falls         ZT1 normal: 40% to the victim at 8 s (refflat, Physical)
  217257  The Knife Falls         ZT1 heroic: the knife kills (lethal strike)
  217258  Blood on the Stone      ZT2 the pool's tick: 5% (heroic 25%) a second (resolve copy, Shadow)
  217259  Bloodfed                ZT2 on him while he stands in a pool (look and buff bar)
  217260  Bloodfed                ZT2 1% of his health a second (script amount)
  217261  Ironbark's Roots        ZT3 the lane's hit: 50% (heroic 60%) (resolve copy, Nature)
  217262  Ironbark's Roots        ZT3 the 3 s root rider
  217263  Stolen Bark             ZT4 5% less damage taken a stack (cap by script)
  217264  Bloodroot               ZT5 heroic: the wall's tick, 30% a second (resolve copy, Nature)
  217265  Intense Pain            ZT6 Magic, 8% each 3 s for 15 s (heroic +50% a tick)
  217266  Sacrifice               ZT1 his leap's landing look
  217267-217309 spare.

Visual ids are WP-V's (._visuals; every look is unconfirmed until seen in game).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import (
    ATTR0_NO_ACTIVE_DEFENSE,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR2_CANT_CRIT,
    ATTR2_IGNORE_LINE_OF_SIGHT,
    ATTR3_ALWAYS_HIT,
    ATTR3_NOT_A_PROC,
    IMMUNITY_BOSS_STUN,
    TARGET_UNIT_TARGET_ENEMY,
    self_visual,
)
from lib.dsl.registry import creature_model, creature_template, creature_template_columns, scripted_by, spell
from lib.heroic_templates import health_modifier

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR3_IGNORE_CASTER_MODIFIERS,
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
    DISPLAY_BLOOD_POOL,
    DISPLAY_THORN_BINDINGS,
    ZT_BARK,
    ZT_BLOODFED,
    ZT_CAST,
    ZT_KNIFE,
    ZT_LANE,
    ZT_LEECH,
    ZT_PAIN,
    ZT_PULL,
    ZT_PULL_ALT,
    ZT_ROOT,
)

_D1 = 'Dire Maul build WP-D1 (Zevrim Thornhoof)'

# --- ids (ZevrimLogic.h ZevrimSpells, ZevrimCreatures: the same names at the same offsets) ---------------------------

ZEVRIM = 11490
NPC_THORN_BINDINGS = 301630
NPC_BLOOD_POOL = 301631

SPELL_SACRIFICE_CAST = 217250
SPELL_SACRIFICE_PULL = 217251
SPELL_THORN_BINDINGS = 217252
SPELL_LEECH = 217253
SPELL_LEECH_HEAL = 217254
SPELL_LEECH_BEAM = 217255
SPELL_KNIFE = 217256
SPELL_KNIFE_LETHAL = 217257
SPELL_BLOOD_HIT = 217258
SPELL_BLOODFED = 217259
SPELL_BLOODFED_HEAL = 217260
SPELL_ROOTS_HIT = 217261
SPELL_ROOTS_ROOT = 217262
SPELL_STOLEN_BARK = 217263
SPELL_BLOODROOT_HIT = 217264
SPELL_INTENSE_PAIN = 217265
SPELL_LEAP_LOOK = 217266
SPELLS_USED = 17

# --- numbers (ZevrimLogic.h Tune; the test pins them) ----------------------------------------------------------------

BASE_HP_57_ELITE = 2784             # creature_classlevelstats level 57, class 1, basehp0 (his and the bindings' row)
BOSS_HEALTH = 175000
BINDINGS_HEALTH = 4000              # heroic 4,800: the script sets it (Tune::kBindingsHealth; R1 B)
SACRIFICE_CAST_MS = 2000
BOUND_MS = 8000
LEECH_HUNDREDTHS = 500              # 5% a second
KNIFE_HUNDREDTHS = 4000             # 40%
ROOTS_ROOT_MS = 3000                # ruling 15
BARK_PCT_PER_STACK = 5
BARK_STACK_LIMIT = 19               # Tune::kBarkTechnicalCeiling (heroic; normal capped at 10 by script)
PAIN_TICK_MS = 3000
PAIN_DURATION_MS = 15000

# --- engine values (SharedDefines.h, SpellAuraDefines.h) --------------------------------------------------------------

_EFFECT_INSTAKILL = 1               # SPELL_EFFECT_INSTAKILL (not in lib/dsl's EffectType subset)
_DISPEL_MAGIC = 1
_DEFENSE_MAGIC = 1
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000     # leaving Dire Maul drops it
_FLAGS_EXTRA_NO_XP = 0x40

_REFFLAT = 'spell_dungeon_refflat_damage'
_LETHAL_STRIKE = 'spell_dungeon_lethal_strike'
_INTENSE_PAIN_SCRIPT = 'spell_dm_zevrim_intense_pain'
_SCRIPT_REFFLAT = f'{_D1}: a percent of the reference row (the kit\'s spell_dungeon_refflat_damage, hundredths)'
_SCRIPT_AMOUNT = f'{_D1}: the amount is set by the script (CastCustomSpell base point 0)'
_SCRIPT_PAIN = (f'{_D1}: a percent of the reference row set at the apply by spell_dm_zevrim_intense_pain '
                '(DungeonKit::RefFlatOn), heroic +50% a tick')
_SCRIPT_PCT = f'{_D1}: a flat percent modifier, not a damage value'

# Icons of the stock spells each one stands in for (stock Spell.dbc SpellIconID).
_ICON_SACRIFICE = 99            # Sacrifice 22651
_ICON_INTENSE_PAIN = 234        # Intense Pain 22478
_ICON_ROOTS = 20                # Entangling Roots 339
_ICON_BARKSKIN = 689            # Barkskin 22812
_ICON_DRAIN_LIFE = 546          # Drain Life 689

_RAW_HIT = dict(
    AttributesEx=ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION | ATTR1_NO_THREAT,
    AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT | ATTR2_CANT_CRIT,
    AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
    AttributesEx4=ATTR4_NO_CAST_LOG,
    DefenseType=_DEFENSE_MAGIC,
)

# --- the creatures ----------------------------------------------------------------------------------------------------

zevrim_11490 = creature_template_columns(
    ZEVRIM, **boss_columns('boss_zevrim_thornhoof_rework', health_modifier(BASE_HP_57_ELITE, BOSS_HEALTH),
                           CreatureImmunitiesId=-251),
)

thorn_bindings_301630 = creature_template(
    NPC_THORN_BINDINGS, 'Thorn Bindings',
    **{**KIT_CREATURE, 'type': TYPE_ELEMENTAL, 'minlevel': 57, 'maxlevel': 57, 'rank': 1, 'unit_class': 1,
       'HealthModifier': health_modifier(BASE_HP_57_ELITE, BINDINGS_HEALTH), 'DamageModifier': 0.0,
       'detection_range': 0.0, 'CreatureImmunitiesId': IMMUNITY_BOSS_STUN, 'flags_extra': _FLAGS_EXTRA_NO_XP,
       'lootid': 0, 'ScriptName': 'npc_dm_thorn_bindings', 'difficulty_entry_1': heroic_entry(NPC_THORN_BINDINGS)},
)
creature_model(NPC_THORN_BINDINGS, display_id=DISPLAY_THORN_BINDINGS)

blood_pool_301631 = creature_template(
    NPC_BLOOD_POOL, 'Blood on the Stone',
    **{**KIT_HELPER, 'minlevel': 57, 'maxlevel': 57, 'rank': 0, 'unit_class': 1, 'ScriptName': ''},
)
creature_model(NPC_BLOOD_POOL, display_id=DISPLAY_BLOOD_POOL)


def _look_on(spell_id: int, name: str, visual: int, notes: str, *, icon: int):
    """Visual only: an instant DUMMY he casts (triggered) on a player for the look."""
    return spell(
        id=spell_id, name=name, school=School.NORMAL, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _refflat_hit(spell_id: int, name: str, school: School, hundredths: int, desc: str, notes: str, *, icon: int,
                 visual: int = 0):
    """A percent of the reference row on one target (spell_dungeon_refflat_damage; heroic as normal)."""
    raw = kit_raw(desc, instant=True, **_RAW_HIT)
    if visual:
        raw['SpellVisualID_1'] = visual
    s = spell(
        id=spell_id, name=name, school=school, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0,
        duration_ms=0,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=hundredths - 1, die_sides=1,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY, potency_excluded=_SCRIPT_REFFLAT)],
        spell_icon_id=icon, notes=notes, raw_overrides=raw,
    )
    scripted_by(s, _REFFLAT)
    return s


def _script_heal(spell_id: int, name: str, notes: str, *, icon: int):
    """A heal on the caster whose amount the script sets (CastCustomSpell base point 0)."""
    return spell(
        id=spell_id, name=name, school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=0,
        effects=[Effect(type=EffectType.HEAL, base_points=0, die_sides=1, implicit_target_a=TARGET_UNIT_CASTER,
                        potency_excluded=_SCRIPT_AMOUNT)],
        spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_CANT_CRIT,
                              AttributesEx3=ATTR3_NOT_A_PROC | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG),
    )


def _root(spell_id: int, name: str, duration_ms: int, desc: str, notes: str):
    """A root debuff (no mechanic, so no freedom or immunity breaks it: rule 27), not dispellable."""
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=duration_ms,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_ROOT, base_points=0,
                        implicit_target_a=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_ROOTS, notes=notes,
        raw_overrides=kit_raw(desc, 'Rooted.', instant=True, SpellVisualID_1=ZT_ROOT, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- ZT1 Sacrifice ----------------------------------------------------------------------------------------------------

sacrifice_cast_217250 = cast_bar(
    SPELL_SACRIFICE_CAST, 'Sacrifice', SACRIFICE_CAST_MS, 'Calls a victim to the altar.',
    f'{_D1}, ZT1: the 2 s bar beside the stone at 10 s, then every 25 s (heroic 12.5 s, ruling 16), after his leap. '
    'Shadow, not interruptible (it must land; rule 15: a refused bar retries each second, gives up after 3 s). The '
    'pool (ZT2) and Intense Pain (ZT6) go with the bar\'s start; at its end a random non-tank player is pulled onto '
    'the stone. The cast look (V ZT_CAST, SV 6519).',
    icon=_ICON_SACRIFICE, visual=ZT_CAST, school=School.SHADOW,
)

sacrifice_pull_217251 = _look_on(
    SPELL_SACRIFICE_PULL, 'Sacrifice', ZT_PULL,
    f'{_D1}, ZT1: the pull\'s look on the victim as the script teleports them onto the stone (the top, z -36.0; s7 '
    '#33 (a)). V ZT_PULL (SV 263). Visual only.',
    icon=_ICON_SACRIFICE,
)

thorn_bindings_217252 = _root(
    SPELL_THORN_BINDINGS, 'Thorn Bindings', BOUND_MS + 2000, 'Bound to the altar.',
    f'{_D1}, ZT1: the victim\'s root, cast by the bindings (301630) as they rise. A root only (the victim keeps '
    'casting). The script removes it as the bindings die or the knife falls; the 10 s duration is a safety net past '
    'the 8 s bind. Entangling Roots\' ground State (V ZT_ROOT, SV 38).',
)

leech_217253 = _refflat_hit(
    SPELL_LEECH, 'Sacrifice', School.SHADOW, LEECH_HUNDREDTHS, 'The altar drinks.',
    f'{_D1}, ZT1: each second the victim is bound, 5% of the reference row (heroic the same: EffectMiscValueB 0); the '
    'script heals him the same nominal amount (217254).',
    icon=_ICON_DRAIN_LIFE,
)

leech_heal_217254 = _script_heal(
    SPELL_LEECH_HEAL, 'Sacrifice',
    f'{_D1}, ZT1: the leech\'s heal on him, the nominal amount of 217253 (DungeonKit::RefFlatOn) set by the script; '
    'designer question 6: an absorbed leech still heals him in full.',
    icon=_ICON_DRAIN_LIFE,
)

leech_beam_217255 = spell(
    id=SPELL_LEECH_BEAM, name='Thorn Bindings', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=BOUND_MS + 2000,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_DRAIN_LIFE,
    notes=f'{_D1}, ZT1: the bindings\' drain look on him while the victim is bound (V ZT_LEECH, SV 12655). A DUMMY '
          'aura; the script removes it with the bindings. Visual only.',
    raw_overrides=kit_raw('Drinking from the altar.', 'Drinking from the altar.', instant=True,
                          SpellVisualID_1=ZT_LEECH, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

knife_217256 = _refflat_hit(
    SPELL_KNIFE, 'The Knife Falls', School.SHADOW, KNIFE_HUNDREDTHS, 'The knife falls.',
    f'{_D1}, ZT1 normal: 8 s after the bind, unless the bindings died, 40% of the reference row to the victim; he '
    'gains 3 Stolen Bark (ZT4). Shadow like the heroic knife, so armor never cuts the 40% (R-1-E MINOR-2: Physical '
    'took 22-53% off on plate). The blood burst (V ZT_KNIFE, SV 121).',
    icon=_ICON_SACRIFICE, visual=ZT_KNIFE,
)

knife_lethal_217257 = spell(
    id=SPELL_KNIFE_LETHAL, name='The Knife Falls', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_NO_ACTIVE_DEFENSE | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=200.0, duration_ms=0,
    effects=[Effect(type=_EFFECT_INSTAKILL, implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=_ICON_SACRIFICE,
    notes=f'{_D1}, ZT1 heroic: the knife kills the victim (SPELL_EFFECT_INSTAKILL; spell_dungeon_lethal_strike '
          'finishes a survivor). The blood burst (V ZT_KNIFE, SV 121).',
    raw_overrides=kit_raw('The knife falls.', instant=True, SpellVisualID_1=ZT_KNIFE, **_RAW_HIT),
)
scripted_by(knife_lethal_217257, _LETHAL_STRIKE)

leap_look_217266 = self_visual(
    SPELL_LEAP_LOOK, 'Sacrifice', ZT_PULL_ALT,
    f'{_D1}, ZT1: his leap\'s landing beside the stone (V ZT_PULL_ALT, SV 12500). Visual only.',
    icon=_ICON_SACRIFICE,
)

# --- ZT2 Blood on the Stone -------------------------------------------------------------------------------------------

blood_hit_217258 = resolve_copy(
    SPELL_BLOOD_HIT, 'Blood on the Stone', School.SHADOW, 'Standing in the altar\'s blood.',
    f'{_D1}, ZT2: the pool\'s tick on every player inside, the tank included: 5% (heroic 25%) of the reference row a '
    'second, through the registry\'s growing persistent circle (tag 480). The pools stay all fight. Copy of the '
    'resolve spell (Shadow).',
    icon=_ICON_SACRIFICE,
)

bloodfed_217259 = spell(
    id=SPELL_BLOODFED, name='Bloodfed', school=School.SHADOW, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SACRIFICE,
    notes=f'{_D1}, ZT2: on him while he stands in a pool (the script adds and removes it each second): the buff bar '
          'and the shipped red State (V ZT_BLOODFED, SV 90554). The heal is 217260; the Roots cannot strip his bark '
          'while it holds. Not dispellable.',
    raw_overrides=kit_raw('Fed by the altar\'s blood.', 'Healing in the blood.', instant=True,
                          SpellVisualID_1=ZT_BLOODFED, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

bloodfed_heal_217260 = _script_heal(
    SPELL_BLOODFED_HEAL, 'Bloodfed',
    f'{_D1}, ZT2: 1% of his maximum health each second he stands in a pool (the script\'s amount).',
    icon=_ICON_SACRIFICE,
)

# --- ZT3 Ironbark's Roots, ZT5 Bloodroot ------------------------------------------------------------------------------

roots_hit_217261 = resolve_copy(
    SPELL_ROOTS_HIT, 'Ironbark\'s Roots', School.NATURE, 'Torn by roots from the altar.',
    f'{_D1}, ZT3: the lane\'s hit, 3 yd wide from the stone through 2 random players (the tank included) to the wall, '
    'ledge or prop, a 2 s marker: 50% (heroic 60%) of the reference row and a 3 s root (217262, ruling 15). A lane '
    'through him outside every pool and older wall strips all his Stolen Bark. Registry Line (tag 481). Copy of the '
    'resolve spell (Nature); the burst on each player hit (V ZT_LANE, SV 11766).',
    icon=_ICON_ROOTS, visual=ZT_LANE,
)

roots_root_217262 = _root(
    SPELL_ROOTS_ROOT, 'Ironbark\'s Roots', ROOTS_ROOT_MS, 'Rooted by the altar\'s roots.',
    f'{_D1}, ZT3: the lane\'s 3 s root rider (ruling 15: over the 2 s limit). Entangling Roots\' ground State '
    '(V ZT_ROOT, SV 38).',
)

bloodroot_hit_217264 = resolve_copy(
    SPELL_BLOODROOT_HIT, 'Bloodroot', School.NATURE, 'Crossing the bloodroots.',
    f'{_D1}, ZT5 heroic: every lane stays all fight as a wall, 30% of the reference row a second to anyone in it, hot '
    '1 s after its lane lands. Registry persistent Line (tag 482), no park (F-1 QUEUE [BM-D1 -> D1]). Copy of the '
    'resolve spell (Nature).',
    icon=_ICON_ROOTS,
)

# --- ZT4 Stolen Bark --------------------------------------------------------------------------------------------------

stolen_bark_217263 = spell(
    id=SPELL_STOLEN_BARK, name='Stolen Bark', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN,
                    base_points=-BARK_PCT_PER_STACK - 1, die_sides=1, misc_value=_SCHOOL_MASK_ALL,
                    implicit_target_a=TARGET_UNIT_CASTER, potency_excluded=_SCRIPT_PCT)],
    spell_icon_id=_ICON_BARKSKIN,
    notes=f'{_D1}, ZT4: Old Ironbark\'s bark on him: 5% less damage taken a stack. A stack every 8 s and 3 per '
          'completed Sacrifice; capped at 10 by the script on normal, none on heroic (held at 19, 95%: the technical '
          'ceiling, logged; 20 would make him immune). An Ironbark\'s Roots lane through him outside every pool and '
          'older wall strips them all. Stacks set by DungeonKit::AddStacks and reasserted every second (rule 25). '
          'Not dispellable. Barkskin\'s look (V ZT_BARK, SV 6662).',
    raw_overrides=kit_raw('Bark stolen from Old Ironbark.', 'Damage taken reduced.', instant=True,
                          SpellVisualID_1=ZT_BARK, CumulativeAura=BARK_STACK_LIMIT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

# --- ZT6 Intense Pain -------------------------------------------------------------------------------------------------

intense_pain_217265 = spell(
    id=SPELL_INTENSE_PAIN, name='Intense Pain', school=School.SHADOW, dispel=_DISPEL_MAGIC, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=100.0, duration_ms=PAIN_DURATION_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.PERIODIC_DAMAGE, base_points=0, die_sides=1,
                    amplitude=PAIN_TICK_MS, implicit_target_a=TARGET_UNIT_TARGET_ANY,
                    potency_excluded=_SCRIPT_PAIN)],
    spell_icon_id=_ICON_INTENSE_PAIN,
    notes=f'{_D1}, ZT6: as he lands at the stone (each Sacrifice; heroic every other one), 2 random players (the '
          'tank included): Magic, 8% of the reference row each 3 s for 15 s (40% in all); on heroic each tick 50% '
          'larger than the last until dispelled (8, 12, 18, 27, 40.5%). spell_dm_zevrim_intense_pain sets the amount '
          '(boss_zevrim_thornhoof_rework.cpp). The descriptor\'s dispel list, priority 1. Ignores caster modifiers. '
          'Never grounded or reflected (rule 2; R-1-E MINOR-1). The stock Intense Pain look (V ZT_PAIN, SV 6519).',
    raw_overrides=kit_raw('Searing pain.', 'Taking Shadow damage every $t1 sec.', instant=True,
                          DefenseType=_DEFENSE_MAGIC, SpellVisualID_1=ZT_PAIN,
                          AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                          AttributesEx3=ATTR3_IGNORE_CASTER_MODIFIERS, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(intense_pain_217265, _INTENSE_PAIN_SCRIPT)
