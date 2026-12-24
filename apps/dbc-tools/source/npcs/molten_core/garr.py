"""
Molten Core build D4: Garr's data (docs/dungeons/molten-core-garr-rework.md; molten-core-build.HANDOFF.md s3.7, s10
#23 A, #25 A, #28 A). Spells 225160-225239, creatures 302285-302294 (`._common` SPELL_SLICES); no creature is minted:
the fight is the stock Garr (12057) and his eight stock Firesworn (12099), bound here to their scripts; the reforged
ones are 12099 too. The Firesworn's health is the script's (per player, at the pull and at a reforge). The C++ twin is
modules/mod-dungeon-bosses src/MoltenCore/GarrLogic.h; lib/test_mcore_garr.py pins both sides. The texts, the addon row
and the moved spawn are D4's rev (data/sql/updates/pending_db_world/rev_garr_molten_core.sql).

Kept as stock and cast by the script: Separation Anxiety 23487. Shared (brands.py): a Firesworn rises 224824, its
channel 224825, its kneel 224826, the beam 224843.

  225160  Called              it swells; no banish holds it
  225161  Quickening          heroic: the look of a march quickened by Frenzy
  225162  Frenzy              +10% melee haste a stack, 10 at most
  225163  Cracked             normal: +50% damage taken for 15 s
  225164  Cracked             heroic: +20% damage taken a stack, until a Massive Eruption
  225165  Magma Shackles      60% slower for 15 s, Magic
  225166  Magma Shackles      the same on his tank or beside the called one: its own id for the bots' urgent dispel
  225167  Eruption            40% within 15 yd (Fire)
  225168  Eruption            the blast, on the Firesworn
  225169  Massive Eruption    60% within 45 yd (Fire)
  225170  Antimagic Pulse     15% on everyone (Arcane)
  225171  Antimagic Pulse     its look, on him
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR2_IGNORE_LINE_OF_SIGHT
from lib.dsl.registry import creature_template_columns, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR1_NO_REDIRECTION,
    ATTR1_NO_REFLECTION,
    ATTR1_NO_THREAT,
    ATTR3_ALWAYS_HIT,
    ATTR3_IGNORE_CASTER_MODIFIERS,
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
    GAR_SV_ANTIMAGIC_PULSE,
    GAR_SV_CRACKED,
    GAR_SV_CRACKED_H,
    GAR_SV_ERUPT,
    GAR_SV_FRENZY,
    GAR_SV_QUICKENING,
    GAR_SV_SHACKLE,
    GAR_SV_SWELL,
)

_D4 = 'Molten Core D4'

# --- ids (GarrLogic.h: the same names; the test pins them) ------------------------------------------------------------

SPELL_CALLED = 225160
SPELL_QUICKENING = 225161
SPELL_FRENZY = 225162
SPELL_CRACKED = 225163
SPELL_CRACKED_HEROIC = 225164
SPELL_SHACKLES = 225165
SPELL_SHACKLES_URGENT = 225166
SPELL_ERUPTION_HIT = 225167
SPELL_ERUPTION_LOOK = 225168
SPELL_MASSIVE_HIT = 225169
SPELL_PULSE_HIT = 225170
SPELL_PULSE_LOOK = 225171

SCRIPT_FIRESWORN = 'npc_garr_firesworn_rework'

# --- numbers (GarrLogic.h Tune: the test pins each pair) --------------------------------------------------------------

SWELL_PCT = 40                      # look only
FRENZY_HASTE_PCT = 10               # a stack
FRENZY_SCALE_PCT = 5                # a stack, as the stock Frenzy 19516
FRENZY_MAX = 10
CRACKED_TAKEN_PCT = 50
CRACKED_MS = 15000
CRACKED_HEROIC_TAKEN_PCT = 20       # a stack
CRACKED_CEILING = 20                # the script's ceiling; the fight has no cap of its own
SHACKLES_SLOW_PCT = 60
SHACKLES_MS = 15000

# Eight on one tank: the stock 18 of the boss divided over the pack (18 / 8 each).
FIRESWORN_DAMAGE = 2.25

# --- engine values ----------------------------------------------------------------------------------------------------

_DISPEL_MAGIC = 1
_MECHANIC_SNARE = 11
_MECHANIC_BANISH = 18
_SCHOOL_MASK_ALL = 127
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (client Spell.dbc): 19497, 19496, 19492, 19516; Stoneskin 8072.
_ICON_ERUPTION = 1137
_ICON_SHACKLES = 174
_ICON_PULSE = 74
_ICON_FRENZY = 456
_ICON_STONE = 690

_FIXED_PCT = f'{_D4}: a flat percent the design fixes, not a damage or healing value'

# --- the stock creatures ----------------------------------------------------------------------------------------------

garr_12057 = creature_template_columns(12057, **boss_binding(12057))
firesworn_12099 = creature_template_columns(12099, **add_binding(SCRIPT_FIRESWORN, DamageModifier=FIRESWORN_DAMAGE))


# --- builders ---------------------------------------------------------------------------------------------------------

def _aura(aura: AuraType, amount: int = 0, *, misc: int = 0, mechanic: int = 0,
          target: int = TARGET_UNIT_CASTER) -> Effect:
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount, die_sides=0, misc_value=misc,
                  mechanic=mechanic, implicit_target_a=target, potency_excluded=_FIXED_PCT)


def _state(spell_id: int, name: str, visual: int, effects: list, text: str, notes: str, *, icon: int,
           duration_ms: int = -1, **raw):
    """An aura the unit wears on itself: not dispellable, not stopped by an immunity, taken off by the script."""
    return spell(
        id=spell_id, name=name, school=School.FIRE, dispel=0, mechanic=0, attributes=ATTR0_NO_IMMUNITIES,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=duration_ms, effects=effects, spell_icon_id=icon, notes=notes,
        raw_overrides=kit_raw(text, aura_text(text), instant=True, SpellVisualID_1=visual, InterruptFlags=0,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG, **raw),
    )


def _shackles(spell_id: int, notes: str):
    return spell(
        id=spell_id, name='Magma Shackles', school=School.FIRE, dispel=_DISPEL_MAGIC, mechanic=_MECHANIC_SNARE,
        attributes=ATTR0_AURA_IS_DEBUFF, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=150.0, duration_ms=SHACKLES_MS,
        effects=[_aura(AuraType.MOD_DECREASE_SPEED, -SHACKLES_SLOW_PCT, mechanic=_MECHANIC_SNARE,
                       target=TARGET_UNIT_TARGET_ANY)],
        spell_icon_id=_ICON_SHACKLES, notes=notes,
        raw_overrides=kit_raw('Movement slowed.', aura_text('Movement slowed.'), instant=True,
                              SpellVisualID_1=GAR_SV_SHACKLE,
                              AttributesEx=ATTR1_NO_THREAT | ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION,
                              AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
                              AttributesEx3=ATTR3_ALWAYS_HIT | ATTR3_IGNORE_CASTER_MODIFIERS,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- the called one ---------------------------------------------------------------------------------------------------

called_225160 = _state(
    SPELL_CALLED, 'Called', GAR_SV_SWELL,
    [_aura(AuraType.MOD_SCALE, SWELL_PCT), _aura(AuraType.MECHANIC_IMMUNITY, misc=_MECHANIC_BANISH)],
    'Called by Garr. It cannot be banished.',
    f'{_D4}, N1: on the called Firesworn until it is gone. It swells, and a banish neither lands nor lasts on it. The '
    'Bloodlust State.',
    icon=_ICON_ERUPTION,
)

quickening_225161 = _state(
    SPELL_QUICKENING, 'Quickening', GAR_SV_QUICKENING, [_aura(AuraType.DUMMY)], 'It marches faster.',
    f'{_D4}, H3, heroic: worn while his Frenzy quickens its march. Look only; the script sets the speed (+10% a '
    'stack).',
    icon=_ICON_FRENZY,
)

# --- Garr's states ----------------------------------------------------------------------------------------------------

frenzy_225162 = _state(
    SPELL_FRENZY, 'Frenzy', GAR_SV_FRENZY,
    [_aura(AuraType.MOD_MELEE_HASTE, FRENZY_HASTE_PCT), _aura(AuraType.MOD_SCALE, FRENZY_SCALE_PCT)],
    'Attack speed increased.',
    f'{_D4}, N8: a stack for every Firesworn that bursts, 10 at most in both modes (s10 #23 A). The stock Frenzy '
    '(19516) with 10% a stack for its 9%.',
    icon=_ICON_FRENZY, CumulativeAura=FRENZY_MAX,
)

cracked_225163 = _state(
    SPELL_CRACKED, 'Cracked', GAR_SV_CRACKED,
    [_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, CRACKED_TAKEN_PCT, misc=_SCHOOL_MASK_ALL)], 'Damage taken increased.',
    f'{_D4}, N5, normal: the called Firesworn was put down within 15 yd of him.',
    icon=_ICON_STONE, duration_ms=CRACKED_MS,
)

cracked_heroic_225164 = _state(
    SPELL_CRACKED_HEROIC, 'Cracked', GAR_SV_CRACKED_H,
    [_aura(AuraType.MOD_DAMAGE_PERCENT_TAKEN, CRACKED_HEROIC_TAKEN_PCT, misc=_SCHOOL_MASK_ALL)],
    'Damage taken increased until a Massive Eruption.',
    f'{_D4}, H1, heroic: one stack a crack; a Massive Eruption takes every stack off (H2). The design has no cap: the '
    'twenty stacks here are a ceiling, past what a kill lasts for.',
    icon=_ICON_STONE, CumulativeAura=CRACKED_CEILING,
)

# --- Magma Shackles ---------------------------------------------------------------------------------------------------

shackles_225165 = _shackles(
    SPELL_SHACKLES, f'{_D4}, N6: 5 players per 20 every 15 s. Magic: a dispel takes it off.')
shackles_urgent_225166 = _shackles(
    SPELL_SHACKLES_URGENT,
    f'{_D4}, N6: 225165 on his tank or on a player beside the called one, under its own id: the bots cure it first.')

# --- the hits ---------------------------------------------------------------------------------------------------------

eruption_225167 = resolve_copy(
    SPELL_ERUPTION_HIT, 'Eruption', School.FIRE, 'The Firesworn erupts.',
    f'{_D4}, N4: 40% of the reference row within 15 yd of a Firesworn put down, his tank too. A copy of the resolve '
    'spell (Fire); the blast is 225168\'s.',
    icon=_ICON_ERUPTION,
)

eruption_look_225168 = self_visual(
    SPELL_ERUPTION_LOOK, 'Eruption', GAR_SV_ERUPT, f'{_D4}, N3, N4: the blast, on the Firesworn. Look only.',
    icon=_ICON_ERUPTION, school=School.FIRE,
)

massive_225169 = resolve_copy(
    SPELL_MASSIVE_HIT, 'Massive Eruption', School.FIRE, 'The Firesworn erupts over the whole room.',
    f'{_D4}, N3: 60% of the reference row within 45 yd of a called Firesworn that ends its Self Destruct. A copy of '
    'the resolve spell (Fire).',
    icon=_ICON_ERUPTION,
)

pulse_225170 = resolve_copy(
    SPELL_PULSE_HIT, 'Antimagic Pulse', School.ARCANE, 'A pulse strikes everyone.',
    f'{_D4}, N7: 15% of the reference row on every player, every 10 s. A copy of the resolve spell (Arcane).',
    icon=_ICON_PULSE,
)

pulse_look_225171 = self_visual(
    SPELL_PULSE_LOOK, 'Antimagic Pulse', GAR_SV_ANTIMAGIC_PULSE,
    f'{_D4}, N7: the stock pulse\'s look, on him. Look only.', icon=_ICON_PULSE, school=School.ARCANE,
)
