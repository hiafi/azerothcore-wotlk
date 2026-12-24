"""
Molten Core build D10H: the seven runes (Ragnaros, hard mode)'s data (docs/dungeons/molten-core-ragnaros-rework.md
"Hard mode"; molten-core-build.HANDOFF.md s3.7). Spells 225800-225879, creatures 302375-302384, gameobjects
301680-301684 (`._common` SPELL_SLICES). The C++ twin is modules/mod-dungeon-bosses src/MoltenCore/SevenRunesLogic.h;
lib/test_mcore_ragnaros_hard_mode.py pins both sides. The texts and the runes' flame (gameobject 301680) are D10H's rev
(data/sql/updates/pending_db_world/rev_seven_runes_molten_core.sql). He is bound in ragnaros.py, the brands are
brands.py's, and no creature is new.

  225800  Living Flame   15% to everyone, 5% more a pulse
  225801  Living Flame   on him: a stack a pulse
  225802  Broken Rune    on him: +15% damage taken a stack, one stack a rune
  225803  Broken Rune    a rune's flame goes out
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.registry import spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_THREAT,
    ATTR4_NO_CAST_LOG,
    TARGET_UNIT_CASTER,
    aura_text,
    kit_raw,
    resolve_copy,
    self_visual,
)
from ._visuals import RAG_SV_LIVING_FLAME, RAG_SV_RUNE_BROKEN, RAG_SV_TRAP_BURST

_D10H = 'Molten Core D10H'

# --- ids (SevenRunesLogic.h: the same names; the test pins them) ------------------------------------------------------

SPELL_LIVING_FLAME_HIT = 225800
SPELL_LIVING_FLAME_STATE = 225801
SPELL_BROKEN_RUNE = 225802
SPELL_RUNE_BURST = 225803

# --- numbers (SevenRunesLogic.h Tune, BrandsLogic.h TurnTune: the test pins each pair) --------------------------------

FLAME_STACK_CAP = 38                # the pulse that reaches the script's ceiling
RUNE_TAKEN_PCT = 15
RUNE_STACK_CAP = 7                  # one a rune

# --- engine values ----------------------------------------------------------------------------------------------------

_SCHOOL_MASK_ALL = 127

# Stock icons (client Spell.dbc) already used by this package: Conflagration 23023, Magma Splash 13880.
_ICON_FIRE = 937
_ICON_MAGMA = 31

_FIXED_PCT = f'{_D10H}: a flat percent the design fixes, not a damage or healing value'


def _stacks(spell_id: int, name: str, visual: int, cap: int, effect: Effect, text: str, notes: str, *, icon: int):
    """An aura he wears until the script takes it off: it stacks, nothing dispels it, and it never runs out."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1, effects=[effect], spell_icon_id=icon, notes=f'{_D10H}, {notes}',
        raw_overrides=kit_raw(text, aura_text(text), instant=True, CumulativeAura=cap, SpellVisualID_1=visual,
                              InterruptFlags=0, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


living_flame_hit_225800 = resolve_copy(
    SPELL_LIVING_FLAME_HIT, 'Living Flame', School.FIRE, 'Burns everyone.',
    f'{_D10H}: 15% of the reference row to everyone every 10 s of the phase, 5% more a pulse, no Weakened. A copy of '
    'the resolve spell (Fire).', icon=_ICON_FIRE, visual=RAG_SV_LIVING_FLAME,
)
living_flame_state_225801 = _stacks(
    SPELL_LIVING_FLAME_STATE, 'Living Flame', 0, FLAME_STACK_CAP,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0, implicit_target_a=TARGET_UNIT_CASTER),
    'Burns the world around him, worse with each stack.',
    'on him: a stack a pulse, so the raid reads how far the clock is. It does nothing.', icon=_ICON_FIRE,
)
broken_rune_225802 = _stacks(
    SPELL_BROKEN_RUNE, 'Broken Rune', RAG_SV_RUNE_BROKEN, RUNE_STACK_CAP,
    Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=RUNE_TAKEN_PCT,
           die_sides=0, misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_CASTER,
           potency_excluded=_FIXED_PCT),
    'Damage taken increased for each broken rune.',
    'on him: +15% damage taken from every school a stack, one stack a brand turned on him, to the end of the fight. '
    'The Mark of Flames State.', icon=_ICON_MAGMA,
)
rune_burst_225803 = self_visual(
    SPELL_RUNE_BURST, 'Broken Rune', RAG_SV_TRAP_BURST,
    f'{_D10H}: where a rune\'s flame goes out. Look only.', icon=_ICON_MAGMA, school=School.FIRE,
)
