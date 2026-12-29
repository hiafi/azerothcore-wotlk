"""
Classless enchants W8, Cryotherapist: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Cryotherapist (Frost Mage x
Holy Priest)). Ids, numbers and definitions: `lib/mystic_enchants_w8/cryotherapist.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_cryotherapist.cpp`.

- 227800: the hidden aura of the slotted enchant. EFFECT_0 DUMMY = the heal percent, EFFECT_1 DUMMY = the allies healed,
  EFFECT_2 DUMMY = the cap percent. Its `spell_proc` row is every direct Frost hit; the script keeps Frostbolt and Ice
  Lance (`MysticEnchants::OriginalOf`, so Water Bolt too) and Icy Penance's bolt.
- 227801 Icy Penance (taught, Priest Holy tab): the channel, in Arcane Missiles 5143's shape. Three bolts, at 1, 2 and 3
  sec: AttributesEx5 leaves out Penance's 0x200, which would add one at once.
- 227802 Icy Penance: one bolt. Family 0 and no class mask, so nothing keyed on Penance, Atonement or Grace sees it.
- 227803 Cryotherapy: the heal over 2 sec on an ally (`MysticEnchants::AllyHeal::HealOverTime`, rolled over).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, procs_on, scripted_by, spell
from lib.mystic_enchants_w8 import cryotherapist as P

HOLY_FROST = School.HOLY | School.FROST
SCHOOL_MASK_FROST = 16
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2
PROC_ATTR_TRIGGERED_CAN_PROC = 0x2      # White Walker's Ice Lance is a triggered cast

# Arcane Missiles 5143's and Penance 47666's flags.
ATTR0_CHANNEL = 536936704
ATTR1_CHANNEL = 335561860
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_NOT_A_PROC = 0x200
ATTR3_SUPPRESS_TARGET_PROCS = 0x20000   # 5143 gets it by id in SpellInfoCorrections.cpp
ATTR4_CHANNEL = 134217728
ATTR5_SPELL_HASTE_AFFECTS_PERIODIC = 0x2000
CHANNEL_INTERRUPT_FLAGS = 31756
TARGET_UNIT_CHANNEL_TARGET = 77
GCD_CATEGORY, GCD_MS = 133, 1500
MAX_LEVEL = 80
BOLT_SPEED = 40.0                       # Penance's bolt

VISUAL_CHANNEL = 10980                  # Penance: holy hands while channeling
VISUAL_BOLT = 7906                      # Ice Lance's shard

icy_penance_bolt_227802 = spell(
    id=P.SPELL_ICY_PENANCE_BOLT, name='Icy Penance', school=HOLY_FROST, attributes=65536, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=P.PENANCE_RANGE_YARDS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, sp_potency=P.PENANCE_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_CHANNEL_TARGET)],
    spell_icon_id=P.ICON_PENANCE,
    notes='Classless enchants W8, Cryotherapist: one bolt of Icy Penance 227801, 40% spell power [start]. Class set 0: '
          'only school modifiers apply. Its hit feeds Cryotherapy (spell_custom_cryotherapist).',
    raw_overrides=kit_raw(
        'Launches a bolt of frozen light at the enemy, causing {pot1} Holy and Frost damage.', instant=True,
        AttributesEx2=kit.ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_NOT_A_PROC, DefenseType=kit.DEFENSE_MAGIC,
        PreventionType=1, ProcChance=101, Speed=BOLT_SPEED, SpellLevel=P.SPELL_LEVEL_FLASH_HEAL,
        SpellVisualID_1=VISUAL_BOLT),
)

icy_penance_227801 = spell(
    id=P.SPELL_ICY_PENANCE, name='Icy Penance', school=HOLY_FROST, attributes=ATTR0_CHANNEL, cast_time_ms=0,
    cooldown_ms=P.PENANCE_COOLDOWN_S * 1000, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=P.PENANCE_MANA_PCT,
    range_yards=P.PENANCE_RANGE_YARDS, duration_ms=P.PENANCE_CHANNEL_S * 1000,
    effects=[
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY,
               apply_aura=AuraType.DUMMY),
        Effect(type=EffectType.APPLY_AURA, die_sides=0, implicit_target_a=kit.TARGET_UNIT_CASTER,
               apply_aura=AuraType.PERIODIC_TRIGGER_SPELL, amplitude=P.PENANCE_TICK_S * 1000,
               trigger_spell=icy_penance_bolt_227802.id),
    ],
    spell_icon_id=P.ICON_PENANCE,
    notes='Classless enchants W8, Cryotherapist: taught while the enchant is on; cast only while clause 2 is usable '
          '(spell_custom_cryotherapist_icy_penance). Arcane Missiles 5143\'s channel and flags, hasted, without the '
          'bolt at once Penance has. Class set 0 and no original: not a Penance.',
    raw_overrides=kit_raw(
        f'Launches a volley of frozen light at the enemy, causing {pot_text(icy_penance_bolt_227802)} Holy and Frost '
        f'damage every $t2 sec for $d. The damage heals up to {P.HEAL_ALLIES} injured allies within '
        f'{P.HEAL_RADIUS_YARDS} yards of the enemy as Cryotherapy.', instant=True,
        AttributesEx=ATTR1_CHANNEL, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=ATTR3_SUPPRESS_TARGET_PROCS, AttributesEx4=ATTR4_CHANNEL,
        AttributesEx5=ATTR5_SPELL_HASTE_AFFECTS_PERIODIC, BaseLevel=P.SPELL_LEVEL_FLASH_HEAL,
        SpellLevel=P.SPELL_LEVEL_FLASH_HEAL, MaxLevel=MAX_LEVEL, ChannelInterruptFlags=CHANNEL_INTERRUPT_FLAGS,
        InterruptFlags=15, FacingCasterFlags=1, PreventionType=1, ProcChance=101, SpellPriority=50,
        SpellVisualID_1=VISUAL_CHANNEL, StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(icy_penance_227801, 'spell_custom_cryotherapist_icy_penance')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_PRIEST_HOLY)

cryotherapy_227803 = kit.ally_hot(
    P.SPELL_CRYOTHERAPY, 'Cryotherapy', 'Heals an ally for a part of the damage you deal.',
    duration_ms=P.HEAL_DURATION_S * 1000, aura_text='Healed every $t1 sec.', icon=P.ICON,
    notes='Classless enchants W8, Cryotherapist: the heal over time of Frostbolt, Ice Lance and Icy Penance damage. A '
          'new one adds what the running one still owes. The amount is a share of the damage, not a potency.',
)

cryotherapist_227800 = kit.enchant_aura(
    P.SPELL_CRYOTHERAPIST_AURA, 'Cryotherapist',
    P.HEAL_TEXT.replace(f'{P.HEAL_PCT}% of', '$s1% of').replace(f'up to {P.HEAL_ALLIES} ', 'up to $s2 ')
    .replace(f'{P.HEAL_CAP_PCT}%', '$s3%') + ' ' + P.PENANCE_TEXT,
    effects=[kit.self_aura(AuraType.DUMMY, P.HEAL_PCT), kit.self_aura(AuraType.DUMMY, P.HEAL_ALLIES),
             kit.self_aura(AuraType.DUMMY, P.HEAL_CAP_PCT)],
    icon=P.ICON, school=School.FROST,
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
    notes='Classless enchants W8, Cryotherapist: the slotted enchant aura (hidden, never saved). EFFECT_0 = heal '
          'percent, EFFECT_1 = allies, EFFECT_2 = cap in percent of maximum health, all read by '
          'spell_custom_cryotherapist.',
)
# Family 0 and school Frost: Icy Penance's bolt has no class mask, and the mage bits are shared with creature spells.
# Any shared school bit matches, so Holy + Frost passes. Direct hits only, at the impact.
procs_on(cryotherapist_227800, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_FROST,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         attributes_mask=PROC_ATTR_TRIGGERED_CAN_PROC, chance=100)
scripted_by(cryotherapist_227800, 'spell_custom_cryotherapist')
