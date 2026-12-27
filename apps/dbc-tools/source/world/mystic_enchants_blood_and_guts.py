"""
Classless enchants W4, Blood and Guts: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 4, Blood and Guts). Ids, numbers and definitions: `lib/mystic_enchants_w4/blood_and_guts.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_blood_and_guts.cpp`.

- 227050: the hidden aura of the slotted enchant.
- 227051 Disembowel (taught, rogue tab Assassination): a rogue finishing move (AttributesEx FINISHING_MOVE_DAMAGE),
  a bleed (mechanic 15) of 20 attack power potency per combo point over 6 sec (3 ticks of 2 sec). Rupture 1943's
  energy cost type, melee range, weapon, attributes, GCD and look; 25 energy. The rogue family with the finisher group
  bit d2 b18 (Ruthlessness, Find Weakness) and its own d2 b25, which only Hunger for Blood 51662 (faster ticks) and
  Wound Poison 13218 (more bleed damage) read (`_masks.DISEMBOWEL`). Potency is one point's worth;
  spell_custom_disembowel multiplies the tick by the points spent. Cast only while the clause is usable.
- 227052 Blood and Guts: the splash. Execute's damage 20647 (second binding spell_custom_blood_and_guts_execute) on a
  target with the caster's Disembowel spends it and casts this at up to 5 other enemies within 8 yd of the target;
  its value is 50% of the Execute hit (after the caster's bonuses, before armor and the crit, without the main
  target's taken modifiers), and spell_custom_blood_and_guts_splash applies each target's own. Physical, melee crit,
  armor; family 0, no class mask; always hits; suppresses the caster's procs.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell
from lib.mystic_enchants_w4 import blood_and_guts as P
from source.classes.rogue import _masks as m

FAMILY_ROGUE = 8
MECHANIC_BLEED = 15
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0                 # script-cast on a unit up to 8 yd past the target (a spell without a range gets
                                    # none)
LINE_ROGUE_ASSASSINATION = 253      # write_class_advancement.SPEC_SKILL_LINES

# Rupture 1943's columns (source/classes/rogue/rogue_spells.py).
ATTR0_RUPTURE = 327696
ATTR1_RUPTURE = 0x100200            # FINISHING_MOVE_DAMAGE 0x100000 and Rupture's 0x200
ATTR3_RUPTURE = 1024
ATTR4_RUPTURE = 8
ATTR6_RUPTURE = 0x800000
MELEE_WEAPONS = 173555              # EquippedItemSubclass: every melee weapon
RANGE_MELEE = 2
GCD_CATEGORY = 133
GCD_ROGUE_MS = 1000
VISUAL_RUPTURE = 250
SPELL_LEVEL = 20                    # Rupture's

ATTR2_IGNORE_LINE_OF_SIGHT = 0x4    # the script already checked line of sight from the Execute's target
ATTR3_ALWAYS_HIT = 0x00040000
VISUAL_HEMORRHAGE = 5119            # Hemorrhage 16511's bloody strike

disembowel_227051 = spell(
    id=P.SPELL_BLOOD_AND_GUTS_DISEMBOWEL, name='Disembowel', school=School.NORMAL, mechanic=MECHANIC_BLEED,
    attributes=ATTR0_RUPTURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, power_type=PowerType.ENERGY,
    mana_cost=P.DISEMBOWEL_ENERGY, mana_cost_pct=0, range_yards=5.0, duration_ms=P.DISEMBOWEL_DURATION_MS,
    effects=[
        Effect(type=EffectType.APPLY_AURA, mechanic=MECHANIC_BLEED, implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
               apply_aura=AuraType.PERIODIC_DAMAGE, amplitude=P.DISEMBOWEL_TICK_MS,
               ap_potency=P.DISEMBOWEL_TICK_PER_POINT, potency_kind='periodic'),
    ],
    spell_icon_id=P.ICON_DISEMBOWEL,
    notes='Classless enchants W4, Blood and Guts: taught while the enchant is on; cast only while its clause is usable '
          '(spell_custom_disembowel). A rogue finishing move and bleed: 20 attack power potency per combo point over 6 '
          'sec (3 ticks of 2 sec; the tick potency is one point\'s worth and the script multiplies it by the points '
          'spent), 25 energy, Rupture 1943\'s range, weapon, attributes, GCD and look. Family 8 with the finisher '
          'group d2 b18 and its own d2 b25 (Hunger for Blood 51662 and Wound Poison 13218 read it); '
          'Rogue::IsRogueBleed names it. An Execute on its target spends it (spell_custom_blood_and_guts_execute).',
    raw_overrides=kit_raw(
        'Finishing move that disembowels the target, causing {pot1.total} Physical damage over $d for each combo '
        'point.',
        'Bleeding.',
        instant=True, AttributesEx=ATTR1_RUPTURE, AttributesEx3=ATTR3_RUPTURE, AttributesEx4=ATTR4_RUPTURE,
        AttributesEx6=ATTR6_RUPTURE, SpellLevel=SPELL_LEVEL, DefenseType=2, PreventionType=2, FacingCasterFlags=1,
        ProcChance=101, RangeIndex=RANGE_MELEE, EquippedItemClass=2, EquippedItemSubclass=MELEE_WEAPONS,
        SpellClassSet=FAMILY_ROGUE, **m.class_mask_keys(m.DISEMBOWEL_CLASS), SpellVisualID_1=VISUAL_RUPTURE,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_ROGUE_MS),
)
scripted_by(disembowel_227051, 'spell_custom_disembowel')

kit.taught_spell_rows(P.ADDED_SPELLS[0], LINE_ROGUE_ASSASSINATION)

blood_and_guts_splash_227052 = spell(
    id=P.SPELL_BLOOD_AND_GUTS_SPLASH, name='Blood and Guts', school=School.NORMAL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=0, die_sides=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY,
                    potency_excluded='percent-of-other-damage: the script sets the hit to 50% of the Execute hit that '
                    'sent it, which already carries the caster\'s bonuses, times this target\'s taken modifiers.')],
    spell_icon_id=P.ICON_SPLASH,
    notes='Classless enchants W4, Blood and Guts: the Physical splash an Execute on a Disemboweled target sends to up '
          'to 5 other enemies within 8 yd of its target. Base points 0 with die sides 0: the cast value is 50% of the '
          'Execute hit (after the caster\'s bonuses, before armor and the crit, without the main target\'s taken '
          'modifiers), and spell_custom_blood_and_guts_splash sets the hit to it times this target\'s taken '
          'modifiers. Armor and the melee crit apply on each target. Family 0, no class mask, always hits, ignores '
          'line of sight (checked by the script), suppresses the caster\'s procs.',
    raw_overrides=kit_raw(
        'Deals Physical damage equal to half of the Execute that sent it.', instant=True, DefenseType=2,
        ProcChance=101, AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT,
        AttributesEx3=ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellVisualID_1=VISUAL_HEMORRHAGE),
)
scripted_by(blood_and_guts_splash_227052, 'spell_custom_blood_and_guts_splash')

# Second binding beside WP5's Dragon Warrior script (20647 has no stock binding; spell_warr_execute_fury is on 5308).
scripted_by(P.EXECUTE_DAMAGE, 'spell_custom_blood_and_guts_execute')

blood_and_guts_227050 = kit.enchant_aura(
    P.SPELL_BLOOD_AND_GUTS_AURA, 'Blood and Guts', P.TEXT, icon=P.ICON_ENCHANT, school=School.NORMAL,
    notes='Classless enchants W4, Blood and Guts: the slotted enchant aura (hidden, never saved). It holds nothing: '
          'Disembowel is taught by the system, and the Execute binding checks the clause.',
)
