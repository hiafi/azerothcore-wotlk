"""
Classless enchants P1, Pure Shadow and its three amplifiers: the spells
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). Ids, numbers and definitions:
`lib/mystic_enchants_p1/pure_shadow.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_pure_shadow.cpp`.

- 226220, 226240, 226260, 226280: the hidden auras of the four slotted enchants. The scripts check them through
  `MysticEnchants::IsClauseActive`.
- 226221 Pure Shadow: the visible stack (10, 15 sec). A dummy: the damage and crit are the amplifiers' own buffs, so no
  tooltip shows a 0% line.
- 226241 Deepening Shadow, 226261 Piercing Shadow: the amplifiers' visible buffs. The core keeps their stacks and time
  equal to 226221's (`PureShadow::SyncAmplifiers`).
- 226222 Shadow Crash: the burst on Shadowfury's area. No stun, so a stun-immune boss takes it. The script splits the
  damage.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_p1 import pure_shadow as P

FAMILY_WARLOCK = 5
SCHOOL_MASK_SHADOW = 32
SPELLMOD_CRITICAL_CHANCE = 7
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_FLAG_DEST_LOCATION = 64

# Shadow Crash 62659's stock visual: a Shadow Nova on the ground and a Shadow hit on each target.
VISUAL_SHADOW_CRASH = 13255

shadow_crash_226222 = spell(
    id=P.SPELL_SHADOW_CRASH, name='Shadow Crash', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=60.0,       # cast on the spot Shadowfury just hit, which its own range check allowed
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SHADOW_CRASH_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_DEST_AREA_ENEMY, radius_yards=P.SHADOW_CRASH_RADIUS_YD)],
    spell_icon_id=P.ICON_SHADOW_CRASH,
    notes='Classless enchants P1, Pure Shadow: cast by spell_custom_pure_shadow_spender on Shadowfury\'s area at 10 '
          'stacks. 200% Shadow [start], split between the enemies hit by spell_custom_shadow_crash (SHARE_DAMAGE does '
          'not work for spell damage). Warlock family with no class bit, so no talent mask names it.',
    raw_overrides=kit_raw('Deals {pot1} Shadow damage, split between all enemies within $a1 yards.', instant=True,
                          SpellClassSet=FAMILY_WARLOCK, DefenseType=1, SpellLevel=40, Targets=TARGET_FLAG_DEST_LOCATION,
                          SpellVisualID_1=VISUAL_SHADOW_CRASH),
)
scripted_by(shadow_crash_226222, 'spell_custom_shadow_crash')

pure_shadow_226220 = kit.enchant_aura(
    P.SPELL_PURE_SHADOW_AURA, 'Pure Shadow',
    f'{P.BUILDER_TEXT} Casting Shadowfury at {P.MAX_STACKS} stacks spends them all and drops Shadow Crash on the area, '
    f'dealing {pot_text(shadow_crash_226222)} Shadow damage split between the enemies hit.',
    icon=P.ICON_PURE_SHADOW,
    notes='Classless enchants P1, Pure Shadow: the slotted enchant aura (hidden, never saved). Its removal takes the '
          'stacks away.',
)
scripted_by(pure_shadow_226220, 'spell_custom_pure_shadow_enchant')

deepening_shadow_226240 = kit.enchant_aura(
    P.SPELL_DEEPENING_SHADOW_AURA, 'Deepening Shadow', P.DEEPENING_TEXT, icon=P.ICON_DEEPENING_SHADOW,
    notes='Classless enchants P1, Deepening Shadow: the slotted enchant aura (hidden, never saved).',
)

piercing_shadow_226260 = kit.enchant_aura(
    P.SPELL_PIERCING_SHADOW_AURA, 'Piercing Shadow', P.PIERCING_TEXT, icon=P.ICON_PIERCING_SHADOW,
    notes='Classless enchants P1, Piercing Shadow: the slotted enchant aura (hidden, never saved).',
)

for _amplifier in (deepening_shadow_226240, piercing_shadow_226260):
    scripted_by(_amplifier, 'spell_custom_pure_shadow_amplifier')

quickened_fury_226280 = kit.enchant_aura(
    P.SPELL_QUICKENED_FURY_AURA, 'Quickened Fury', P.FURY_TEXT, icon=P.ICON_QUICKENED_FURY,
    notes='Classless enchants P1, Quickened Fury: the slotted enchant aura (hidden, never saved). The effect is '
          'spell_custom_quickened_fury on Shadowburn 17877.',
)


def _stack_buff(spell_id: int, name: str, effects: list[Effect], icon: int, text: str, note: str, **raw):
    buff = spell(
        id=spell_id, name=name, school=School.SHADOW, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.STACK_DURATION_S * 1000, effects=effects,
        spell_icon_id=icon,
        notes=f'Classless enchants P1: {note} Visible, {P.MAX_STACKS} stacks, never saved, gone on death.',
        raw_overrides=kit_raw(text, text, instant=True, CumulativeAura=P.MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
                              AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **raw),
    )
    custom_attr(buff, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return buff


pure_shadow_stacks_226221 = _stack_buff(
    P.SPELL_PURE_SHADOW_STACKS, 'Pure Shadow', [kit.self_aura(AuraType.DUMMY, 0)], P.ICON_PURE_SHADOW,
    f'Casting Shadowfury at {P.MAX_STACKS} stacks drops Shadow Crash on the area.',
    'Pure Shadow\'s stack, one per cast of a builder, spent by Shadowfury at 10.',
)
scripted_by(pure_shadow_stacks_226221, 'spell_custom_pure_shadow_stacks')

deepening_shadow_stacks_226241 = _stack_buff(
    P.SPELL_DEEPENING_SHADOW_STACKS, 'Deepening Shadow',
    [kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.DAMAGE_PCT_PER_STACK, misc_value=SCHOOL_MASK_SHADOW)],
    P.ICON_DEEPENING_SHADOW, 'Shadow damage increased by $s1% per stack.',
    'Deepening Shadow, +2% Shadow damage done per stack (Shadowflame spells included: the engine matches any school).',
)

piercing_shadow_stacks_226261 = _stack_buff(
    P.SPELL_PIERCING_SHADOW_STACKS, 'Piercing Shadow',
    [kit.self_aura(AuraType.MOD_SPELL_CRIT_CHANCE_SCHOOL, P.CRIT_PCT_PER_STACK, misc_value=SCHOOL_MASK_SHADOW),
     kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.CRIT_PCT_PER_STACK, misc_value=SPELLMOD_CRITICAL_CHANCE)],
    P.ICON_PIERCING_SHADOW, 'Critical strike chance of Shadow spells and Shadowburn increased by $s1% per stack.',
    'Piercing Shadow, +1% Shadow spell critical strike chance per stack. Shadowburn is Shadowflame and the crit code '
    'reads Fire for it (decision D1), so EFFECT_1 gives it the same through a crit modifier on its own class bit. No '
    'other spell carries that bit, so nothing counts twice.',
    SpellClassSet=FAMILY_WARLOCK, EffectSpellClassMaskB_1=P.SHADOWBURN_CLASS_MASK,
)

for _builder in P.BUILDERS:
    scripted_by(_builder, 'spell_custom_pure_shadow_builder')
scripted_by(P.SHADOWFURY, 'spell_custom_pure_shadow_spender')
scripted_by(P.SHADOWBURN, 'spell_custom_quickened_fury')
