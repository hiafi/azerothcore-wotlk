"""
Molten Core build D8: Golemagg's data (docs/dungeons/molten-core-golemagg-rework.md; molten-core-build.HANDOFF.md
s3.7). Spells 225480-225559, creatures 302335-302339 (`._common` SPELL_SLICES); no creature is minted: the fight is the
stock Golemagg (11988) and his two stock Core Ragers (11672), bound here to their scripts. Health is the scripts'
(per player, at the pull). The C++ twin is modules/mod-dungeon-bosses src/MoltenCore/GolemaggLogic.h;
lib/test_mcore_golemagg.py pins both sides. The texts and the two addon rows are D8's rev
(data/sql/updates/pending_db_world/rev_golemagg_molten_core.sql).

Kept as stock and cast by the scripts: Pyroblast 20228, Golemagg's Trust 20556 / 20553, Mangle 19820, Full Heal 17683.
The chain itself is the kit's channel (brands.py): 224844 while it is slack, 224843 from its 2 s warning on.

  225480  Molten              the state's look
  225481  Crusted             the state: half damage taken
  225482  Overheated          heroic: +20% damage taken a stack
  225483  Magma Splash        30% within 3 yd (Fire)
  225484  Earthquake          30% round him (Physical)
  225485  Earthquake          the shake, as it lands
  225486  Burning Chain       40% to whoever crosses a taut chain (Fire)
  225487  Refuses to Die      the heal's look on the dog (Full Heal has none)
  225488  Wound               the look of the wound on him
  225489  Cracked Crust       the crust bursts
  225490  Sic                 on the player a dog hunts
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    add_binding,
    aura_text,
    boss_binding,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import (
    GOL_SV_CRUST_BREAK,
    GOL_SV_CRUSTED,
    GOL_SV_EARTHQUAKE_SHAKE,
    GOL_SV_MOLTEN,
    GOL_SV_OVERHEATED,
    GOL_SV_REFUSE_DOG,
    GOL_SV_REFUSE_WOUND,
    GOL_SV_SIC,
    GOL_SV_SPLASH,
)

_D8 = 'Molten Core D8'

# --- ids (GolemaggLogic.h: the same names; the test pins them) --------------------------------------------------------

SPELL_MOLTEN = 225480
SPELL_CRUSTED = 225481
SPELL_OVERHEATED = 225482
SPELL_SPLASH_HIT = 225483
SPELL_QUAKE_HIT = 225484
SPELL_QUAKE_LOOK = 225485
SPELL_CHAIN_HIT = 225486
SPELL_REFUSE_LOOK = 225487
SPELL_WOUND_LOOK = 225488
SPELL_CRACK_LOOK = 225489
SPELL_SIC_MARK = 225490

SCRIPT_RAGER = 'npc_core_rager_rework'

# --- numbers (GolemaggLogic.h Tune: the test pins each pair) ----------------------------------------------------------

CRUSTED_TAKEN_PCT = -50
HEAT_TAKEN_PCT = 20                 # a stack
HEAT_CEILING = 10                   # the script's ceiling; the fight has no cap of its own
SIC_MS = 10000
REFUSE_LOOK_MS = 2000

# --- engine values ----------------------------------------------------------------------------------------------------

_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (client Spell.dbc): Magma Splash 13880, Earthquake 19798, Skin of Rock's stone, Hunter's Mark 1130.
_ICON_SPLASH = 31
_ICON_QUAKE = 66
_ICON_CHAIN = 174                   # Magma Shackles 19496
_ICON_STONE = 690                   # Stoneskin 8072
_ICON_FIRE = 937                    # Conflagration 23023
_ICON_SIC = 538

_FIXED_PCT = f'{_D8}: a flat percent the design fixes, not a damage or healing value'

# --- the stock creatures ----------------------------------------------------------------------------------------------

golemagg_11988 = creature_template_columns(11988, **boss_binding(11988))
core_rager_11672 = creature_template_columns(11672, **add_binding(SCRIPT_RAGER))


# --- builders ---------------------------------------------------------------------------------------------------------

def _state(spell_id: int, name: str, visual: int, effect: Effect, text: str, notes: str, *, icon: int,
           duration_ms: int = -1, **raw):
    """An aura the unit wears on itself: not dispellable, not stopped by an immunity, taken off by the script."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=[effect], spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual, InterruptFlags=0,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, **raw),
    )


def _dummy(target: int = TARGET_UNIT_CASTER) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=target)


def _taken(amount: int) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=amount,
                  die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
                  potency_excluded=_FIXED_PCT)


# --- the states -------------------------------------------------------------------------------------------------------

molten_225480 = _state(
    SPELL_MOLTEN, 'Molten', GOL_SV_MOLTEN, _dummy(), 'White-hot.',
    f'{_D8}, N1: worn while he is Molten, no effect: full damage taken, Magma Splash and Sic run. The Immolate State '
    'on his base.',
    icon=_ICON_FIRE,
)

crusted_225481 = _state(
    SPELL_CRUSTED, 'Crusted', GOL_SV_CRUSTED, _taken(CRUSTED_TAKEN_PCT), 'Hardened: damage taken halved.',
    f'{_D8}, N1: worn while he is Crusted, up to 20 s: half damage taken from every school. The wounds his dogs give '
    'him are not halved (the script takes them off his health). Skin of Rock.',
    icon=_ICON_STONE,
)

overheated_225482 = _state(
    SPELL_OVERHEATED, 'Overheated', GOL_SV_OVERHEATED, _taken(HEAT_TAKEN_PCT), 'Damage taken increased.',
    f'{_D8}, H8, heroic: one stack a cracked crust, +20% damage taken each; the script adds the circles and the wider '
    'Earthquake and takes every stack off when a Crusted runs its full time. The design has no cap: the ten stacks '
    'here are a ceiling for the floor and the registry, past what a kill lasts for.',
    icon=_ICON_FIRE, CumulativeAura=HEAT_CEILING,
)

# --- the hits ---------------------------------------------------------------------------------------------------------

splash_225483 = resolve_copy(
    SPELL_SPLASH_HIT, 'Magma Splash', School.FIRE, 'Magma splashes the ground.',
    f'{_D8}, N2: a 3 yd circle, 30% of the reference row, tanks too; Weakened (s7 #21 A). A copy of the resolve spell '
    '(Fire) with Magma Splash\'s own impact.',
    icon=_ICON_SPLASH, visual=GOL_SV_SPLASH,
)

quake_225484 = resolve_copy(
    SPELL_QUAKE_HIT, 'Earthquake', School.NORMAL, 'The ground shakes around him.',
    f'{_D8}, N3: 30% of the reference row within 18 yd (heroic: 3 yd more a stack), his tank included. A copy of the '
    'resolve spell (Physical).',
    icon=_ICON_QUAKE,
)

quake_look_225485 = self_visual(
    SPELL_QUAKE_LOOK, 'Earthquake', GOL_SV_EARTHQUAKE_SHAKE,
    f'{_D8}, N3: his stomp and the shake as it lands (the stock Earthquake\'s). Look only.', icon=_ICON_QUAKE,
)

chain_225486 = resolve_copy(
    SPELL_CHAIN_HIT, 'Burning Chain', School.FIRE, 'A burning chain sears whoever crosses it.',
    f'{_D8}, N4: 40% of the reference row to whoever crosses a taut chain, Weakened as the brand\'s chain is. A copy '
    'of the resolve spell (Fire).',
    icon=_ICON_CHAIN,
)

# --- the dogs ---------------------------------------------------------------------------------------------------------

refuse_look_225487 = _state(
    SPELL_REFUSE_LOOK, 'Refuses to Die', GOL_SV_REFUSE_DOG, _dummy(), 'It refuses to die.',
    f'{_D8}, N5: Full Heal 17683 has no look, so the dog wears this for a moment. Look only.',
    icon=_ICON_SIC, duration_ms=REFUSE_LOOK_MS,
)

wound_look_225488 = self_visual(
    SPELL_WOUND_LOOK, 'Wound', GOL_SV_REFUSE_WOUND,
    f'{_D8}, N5: the wound he takes for a dog, on him. Look only; the script takes the health.', icon=_ICON_SPLASH,
    school=School.FIRE,
)

crack_look_225489 = self_visual(
    SPELL_CRACK_LOOK, 'Cracked Crust', GOL_SV_CRUST_BREAK,
    f'{_D8}, N6: the crust bursts off him. Look only.', icon=_ICON_STONE, school=School.FIRE,
)

sic_225490 = spell(
    id=SPELL_SIC_MARK, name='Sic', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=SIC_MS,
    effects=[_dummy(TARGET_UNIT_TARGET_ANY)], spell_icon_id=_ICON_SIC,
    notes=f'{_D8}, N7: on the player a dog hunts, moved and taken off by the script. Hunter\'s Mark\'s look.',
    raw_overrides=kit_raw('A Core Rager hunts you.', aura_text('A Core Rager hunts you.'), instant=True,
                          SpellVisualID_1=GOL_SV_SIC, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
