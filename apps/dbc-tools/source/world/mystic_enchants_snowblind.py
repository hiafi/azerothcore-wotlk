"""
Classless enchants W1, Snowblind: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Snowblind). Ids, numbers and definitions: `lib/mystic_enchants_w1/snowblind.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_snowblind.cpp`.

- 226460: the hidden aura of the slotted enchant (clause 1). Its `spell_proc` row is every Frostbolt and Cone of Cold
  hit (Mage class bits); the script checks the spell through `MysticEnchants::OriginalOf` and puts the prism on.
- 226461: clause 2's hidden aura. Its `spell_proc` row is every direct Holy critical strike (family 0, so Priest and
  Paladin spells both reach it); the script keeps the six named spells and shatters the caster's prism.
- 226462 Ice Prism: 40% Frost over 8 sec on the enemy, one per caster; its removal by a death is remembered, so the
  crit that killed the enemy still shatters it. Family 0: no Mage modifier, Fingers of Frost charge or Frozen Chaos id
  sees it.
- 226463 Ice Prism: the shatter, 80% Frost to every enemy within 8 yards of the prism. It suppresses the caster's
  procs, so it never sets anything of the caster's off.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, DispelType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import snowblind as P

FAMILY_MAGE = 3
FROSTBOLT_MASK = 0x20               # SpellClassMask_1: Frostbolt (116, the NPC ranks, 21229)
CONE_OF_COLD_MASK = 0x200           # SpellClassMask_1: Cone of Cold (120, the NPC ranks, Shard Spray)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
PROC_HIT_CRITICAL = 0x2
SCHOOL_MASK_HOLY = 2
ATTR3_DOT_STACKING_RULE = 0x80      # one prism per caster
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_DEST_DEST = 87
RANGE_ANY = 50000.0                 # script-cast on a unit: a spell without a range gets almost none
SPELL_LEVEL_FROSTBOLT = 4           # Frostbolt's

VISUAL_PRISM = 14734                # Ice Prison 69708: an ice shell on the target
VISUAL_SHATTER = 13693              # Explosion 64626 (Hodir's Frost Bomb): frost impact and a frost nova ring

ice_prism_226462 = spell(
    id=P.SPELL_ICE_PRISM, name='Ice Prism', school=School.FROST, dispel=DispelType.MAGIC, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    duration_ms=P.PRISM_DURATION_S * 1000,
    effects=[Effect(type=EffectType.APPLY_AURA,
                    sp_potency=P.PRISM_POTENCY / (P.PRISM_DURATION_S // P.PRISM_TICK_S), potency_kind='periodic',
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY, apply_aura=AuraType.PERIODIC_DAMAGE,
                    amplitude=P.PRISM_TICK_S * 1000)],
    spell_icon_id=P.ICON_PRISM,
    notes='Classless enchants W1, Snowblind: the prism Frostbolt and Cone of Cold put on what they hit '
          '(spell_custom_snowblind_enchant). Its potency is per tick: 4 ticks of 10 are the mapping\'s 40 over 8 '
          'sec. One per caster; a new hit refreshes it. Class set 0.',
    raw_overrides=kit_raw(
        'Causes {pot1.total} Frost damage over $d.',
        '{pot1} Frost damage every $t1 sec. A critical strike from a Holy spell of the caster shatters it.',
        instant=True, AttributesEx3=ATTR3_DOT_STACKING_RULE, DefenseType=1, ProcChance=101,
        SpellLevel=SPELL_LEVEL_FROSTBOLT, SpellVisualID_1=VISUAL_PRISM),
)
# Its removal by a death is remembered, so the crit that killed the enemy still shatters it.
scripted_by(ice_prism_226462, 'spell_custom_snowblind_prism')

ice_prism_shatter_226463 = spell(
    id=P.SPELL_ICE_PRISM_SHATTER, name='Ice Prism', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.SHATTER_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_DEST_DEST, implicit_target_b=TARGET_UNIT_DEST_AREA_ENEMY,
                    radius_yards=float(P.SHATTER_RADIUS))],
    spell_icon_id=P.ICON_PRISM,
    notes='Classless enchants W1, Snowblind: the shatter, cast at the prism\'s enemy\'s place (where it died, for '
          'a crit that killed it) by spell_custom_snowblind_shatter. Every enemy within 8 yards that is in combat '
          'with the caster (spell_custom_snowblind_shatter_damage). Class set 0, and it suppresses the caster\'s '
          'procs.',
    raw_overrides=kit_raw(
        f'The Ice Prism shatters, dealing {{pot1}} Frost damage to every enemy within {P.SHATTER_RADIUS} yards.',
        instant=True, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=1, ProcChance=101,
        SpellLevel=SPELL_LEVEL_FROSTBOLT, SpellVisualID_1=VISUAL_SHATTER),
)
scripted_by(ice_prism_shatter_226463, 'spell_custom_snowblind_shatter_damage')

snowblind_226460 = kit.enchant_aura(
    P.SPELL_SNOWBLIND_AURA, 'Snowblind',
    'Frostbolt and Cone of Cold put an Ice Prism on each enemy they hit, dealing '
    f'{pot_text(ice_prism_226462, variant="total")} Frost damage over ${P.SPELL_ICE_PRISM}d. A direct critical '
    'strike from your Smite, Holy Fire, Penance, Exorcism, Holy Shock or Holy Word: Chastise on an enemy with your Ice '
    f'Prism shatters it for {pot_text(ice_prism_shatter_226463, variant="avg")} Frost damage to every enemy within '
    f'{P.SHATTER_RADIUS} yards.',
    icon=P.ICON_PRISM, school=School.FROST,
    notes='Classless enchants W1, Snowblind: the slotted enchant aura (hidden, never saved), which also procs the '
          'prism on Frostbolt and Cone of Cold hits.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Mage class bits Frostbolt and Cone of Cold; the script keeps OriginalOf 116 and 120 (the NPC ranks share the bits).
# Phase HIT: each enemy hit gets its prism. Triggered casts never proc.
procs_on(snowblind_226460, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_MAGE,
         family_mask=(FROSTBOLT_MASK | CONE_OF_COLD_MASK, 0, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(snowblind_226460, 'spell_custom_snowblind_enchant')

snowblind_shatter_226461 = kit.enchant_aura(
    P.SPELL_SNOWBLIND_SHATTER_AURA, 'Snowblind',
    'A direct Holy critical strike on an enemy with your Ice Prism shatters it.',
    icon=P.ICON_PRISM, school=School.FROST,
    notes='Classless enchants W1, Snowblind: clause 2\'s hidden aura. Its proc row is every direct Holy critical '
          'strike, family 0 (Priest and Paladin); spell_custom_snowblind_shatter keeps the six named spells.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 school Holy: Smite, Holy Fire, Penance's bolt (Priest) and Exorcism, Holy Shock's damage (Paladin). Phase
# HIT with the crit bit: one proc per enemy crit. Penance's bolt 47666 and Holy Shock's damage 25912 are triggered but
# carry SPELL_ATTR3_NOT_A_PROC, which lets them through (AttributesMask stays 0, so no other triggered spell does).
procs_on(snowblind_shatter_226461, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_HOLY,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL,
         chance=100)
scripted_by(snowblind_shatter_226461, 'spell_custom_snowblind_shatter')
