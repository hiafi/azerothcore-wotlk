"""
Classless enchants W1, Frost Bomb: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 5). Ids, numbers and definitions: `lib/mystic_enchants_w1/frost_bomb.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_frost_bomb.cpp`.

- 226540: the hidden aura of the slotted enchant. Its removal takes the haste stacks away.
- 226541 Frost Bomb (taught, Mage Frost tab): the bomb on the enemy, one per caster. Mage class set with no class bit,
  so no Mage spell modifier reaches it; icon 187, not Ice Lance's 186.
- 226542 the wave and 226543 the explosion: class set 0, so only school modifiers apply.
- 226544 the haste stacks.

Frostbolt 116, Cone of Cold 120 and Deep Freeze 44572 carry `spell_enchant_frost_bomb_wave`.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w1 import frost_bomb as P

TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_TARGET_ENEMY = 53
TARGET_DEST_DEST = 87

FAMILY_MAGE = 3
ATTR0_NOT_SHAPESHIFTED = 0x10000    # Frostbolt's
ATTR3_DOT_STACKING_RULE = 0x80      # one bomb per caster (this fork's value)
RANGE_ANY = 50000.0                 # script-cast: a spell without a range gets almost none
SPELL_LEVEL = 4                     # Frostbolt's: the potency of the wave and the explosion scales from there

VISUAL_BOMB = 14790                 # Sindragosa's Frost Bomb Targeting Visual 70022: a frosty circle
VISUAL_WAVE = 13693                 # Hodir's Frost Bomb Explosion 64626
VISUAL_BLAST = 14773                # Sindragosa's Frost Bomb 69845 impact

frost_bomb_wave_226542 = spell(
    id=P.SPELL_FROST_BOMB_WAVE, name='Frost Bomb', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.WAVE_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_TARGET_ENEMY, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.WAVE_RADIUS),
    ],
    spell_icon_id=P.ICON_FROST_BOMB,
    notes='Classless enchants W1, Frost Bomb: the wave, cast on the bomb\'s target by spell_enchant_frost_bomb_wave '
          'when the caster\'s Frostbolt, Cone of Cold or Deep Freeze hits it. Hits the target and the enemies within '
          '8 yards that are splash targets (Engagement); spell_enchant_frost_bomb_damage gives the haste and the Water '
          'Elemental cut per enemy hit. Class set 0: only school modifiers apply.',
    raw_overrides=kit_raw(
        f'A wave of frost deals {{pot1}} Frost damage to enemies within {P.WAVE_RADIUS:g} yards.', instant=True,
        DefenseType=1, ProcChance=101, SpellLevel=SPELL_LEVEL, SpellVisualID_1=VISUAL_WAVE),
)
scripted_by(frost_bomb_wave_226542, 'spell_enchant_frost_bomb_damage')

frost_bomb_blast_226543 = spell(
    id=P.SPELL_FROST_BOMB_BLAST, name='Frost Bomb', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[
        Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.BLAST_POTENCY, potency_kind='direct',
               implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
               radius_yards=P.BLAST_RADIUS),
        Effect(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=TARGET_DEST_DEST),
    ],
    spell_icon_id=P.ICON_FROST_BOMB,
    notes='Classless enchants W1, Frost Bomb: the explosion, cast at the bomb\'s place when it expires, is dispelled, '
          'is replaced or its target dies (spell_enchant_frost_bomb_aura, and spell_enchant_frost_bomb for a recast). '
          'EFFECT_1 carries the Water Elemental cuts the bomb has left (a cast value). Hits the enemies within 10 '
          'yards that are splash targets (Engagement). Class set 0: only school modifiers apply.',
    raw_overrides=kit_raw(
        f'The bomb explodes, dealing {{pot1}} Frost damage to enemies within {P.BLAST_RADIUS:g} yards.',
        instant=True, DefenseType=1, ProcChance=101, SpellLevel=SPELL_LEVEL, SpellVisualID_1=VISUAL_BLAST),
)
scripted_by(frost_bomb_blast_226543, 'spell_enchant_frost_bomb_damage')

_WAVE = pot_text(frost_bomb_wave_226542)
_BLAST = pot_text(frost_bomb_blast_226543)

frost_bomb_226541 = spell(
    id=P.SPELL_FROST_BOMB, name='Frost Bomb', school=School.FROST, dispel=DispelType.MAGIC,
    attributes=ATTR0_NOT_SHAPESHIFTED, cast_time_ms=0, cooldown_ms=P.BOMB_COOLDOWN_S * 1000, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=P.BOMB_MANA_PCT, range_yards=P.BOMB_RANGE_YARDS, duration_ms=P.BOMB_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA, base_points=0, die_sides=0, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    apply_aura=AuraType.DUMMY)],
    spell_icon_id=P.ICON_FROST_BOMB,
    notes='Classless enchants W1, Frost Bomb: taught while the enchant is on (Mage Frost tab). A new spell that counts '
          'as no other. Mage class set with no class bit: Cold Snap resets it, no Mage spell modifier reaches it. '
          'EFFECT_0 counts the Water Elemental cuts the bomb made (spell_enchant_frost_bomb_damage). One bomb per '
          'caster on a target (DOT_STACKING_RULE); a recast explodes the old one first (spell_enchant_frost_bomb).',
    raw_overrides=kit_raw(
        f'Places a Frost Bomb on the enemy for $d. While it lasts, your Frostbolt, Cone of Cold and Deep Freeze '
        f'hitting the target send a wave of {_WAVE} Frost damage to enemies within {P.WAVE_RADIUS:g} yards of it. '
        f'When it ends, it explodes for {_BLAST} Frost damage to enemies within {P.BLAST_RADIUS:g} yards.',
        f'Explodes for {_BLAST} Frost damage when this effect ends.', instant=True,
        AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=1, FacingCasterFlags=1, InterruptFlags=8,
        PreventionType=1, ProcChance=101, SpellClassSet=FAMILY_MAGE, SpellLevel=SPELL_LEVEL,
        SpellVisualID_1=VISUAL_BOMB, StartRecoveryCategory=133, StartRecoveryTime=1500),
)
custom_attr(frost_bomb_226541, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(frost_bomb_226541, 'spell_enchant_frost_bomb', 'spell_enchant_frost_bomb_aura')

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_MAGE_FROST)

frost_bomb_haste_226544 = spell(
    id=P.SPELL_FROST_BOMB_HASTE, name='Frost Bomb', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.HASTE_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.MOD_CASTING_SPEED_NOT_STACK, P.HASTE_PCT_PER_STACK)],
    spell_icon_id=P.ICON_FROST_BOMB,
    notes='Classless enchants W1, Frost Bomb: the haste stacks, one per enemy a wave or the explosion hits. Aura 65 '
          '(spell haste, in no exclusive group). Not saved, and removed with the enchant aura.',
    raw_overrides=kit_raw(
        'Haste increased.', 'Haste increased by $s1% per stack.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
        CumulativeAura=P.HASTE_MAX_STACKS),
)
custom_attr(frost_bomb_haste_226544, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

_WAVE_AVG = pot_text(frost_bomb_wave_226542, variant='avg')
_BLAST_AVG = pot_text(frost_bomb_blast_226543, variant='avg')

frost_bomb_226540 = kit.enchant_aura(
    P.SPELL_FROST_BOMB_AURA, 'Frost Bomb', ' '.join((
        f'Teaches you Frost Bomb: a bomb on the enemy that explodes for {_BLAST_AVG} Frost damage within '
        f'{P.BLAST_RADIUS:g} yards when it ends.',
        f'Your Frostbolt, Cone of Cold and Deep Freeze on its target send a wave of {_WAVE_AVG} Frost damage within '
        f'{P.WAVE_RADIUS:g} yards.',
        f'Each enemy hit gives {P.HASTE_PCT_PER_STACK}% haste, up to {P.HASTE_MAX_STACKS} stacks, and cuts your '
        f'Water Elemental\'s cooldown by {P.WATER_ELEMENTAL_CUT_S} sec, up to {P.WATER_ELEMENTAL_CUT_MAX_S} sec '
        'per bomb.')),
    icon=P.ICON_FROST_BOMB, school=School.FROST,
    notes='Classless enchants W1, Frost Bomb: the slotted enchant aura (hidden, never saved). Its removal takes the '
          'haste stacks away (spell_enchant_frost_bomb_enchant).',
)
scripted_by(frost_bomb_226540, 'spell_enchant_frost_bomb_enchant')

for _wave_spell in P.WAVE_SPELLS:
    scripted_by(_wave_spell, 'spell_enchant_frost_bomb_wave')
