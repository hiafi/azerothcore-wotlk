"""
Classless enchants W5, Locust Ranger: the spells (`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md`
section 4 batch 5, Locust Ranger). Ids, numbers and definitions: `lib/mystic_enchants_w5/locust_ranger.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_locust_ranger.cpp`.

- 227270: the hidden aura of the slotted enchant.
- 227271 Locust Shot (taught, hunter tab Marksmanship): clause 1. Steady Shot's shot frame (ranged slot, 1.5 sec cast,
  ranged weapon, GCD, Auto Shot resumes) without the movement interrupt flag, so it is cast while moving. 8 sec
  cooldown, no category. 120% ranged weapon damage as Nature [start] (decision 2: a new shot in another school is
  ranged weapon damage). A hunter shot: family 9 on its own bit d1 b2 (`_masks.LOCUST_SHOT`, in HUNTER_SHOTS: Mortal
  Shots, Ranged Weapon Specialization, Sniper Training, Point of No Escape), never Steady Shot's d2 b29. Cast only
  while clause 1 is usable; on a landed hit on a target with the caster's Serpent Sting 1978 it cuts Chimera Shot's
  cooldown by 2 sec while clause 2 is usable (spell_custom_locust_shot).
- 227272: clause 1's hidden aura (on while the enchant is on). Three spell modifiers on d1 b2 only (Locust Shot is the
  one spell with that bit): Steady Shot damage (Precise Shots, Ferocious Inspiration's Steady Shot half), critical
  strike chance (Survival Instincts) and pushback (Focused Aim). The amounts are the player's own ranks
  (spell_custom_locust_shot_talents, recomputed at each Locust Shot cast); 0 without them.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell
from lib.mystic_enchants_w5 import locust_ranger as P

FAMILY_HUNTER = 9
TARGET_UNIT_TARGET_ENEMY = 6
DEFENSE_RANGED = 3
RANGED_WEAPONS = 262156                 # bow, gun, crossbow (Steady Shot's EquippedItemSubclass)
# Steady Shot 56641's Attributes 0x410012: USES_RANGED_SLOT | IS_ABILITY | 0x10000 | TRACK_TARGET_IN_CAST_PLAYER_ONLY.
ATTR0_STEADY_SHOT = 0x410012
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR4_FORCE_DISPLAY_CASTBAR = 0x08000000   # the client hides a ranged-slot shot's cast bar without it
CASTING_TIME_INDEX_1S = 4               # 1000 ms; SpellInfo::CalcCastTime adds 500 for a ranged-slot shot
# Steady Shot's InterruptFlags 15 without SPELL_INTERRUPT_FLAG_MOVEMENT (0x1): the cast is neither refused nor
# cancelled while moving (Spell.cpp prepare and update).
INTERRUPT_FLAGS_NO_MOVEMENT = 14
RANGE_INDEX_RANGED = 114                # SPELL_RANGE_RANGED, Steady Shot's
GCD_CATEGORY = 133
GCD_MS = 1500
AUTO_SHOT = 75


def _talent_mod(aura: AuraType, op: SpellModOp) -> Effect:
    """One spell modifier on Locust Shot's bit, amount 0 (the script sets it from the player's ranks)."""
    return kit.self_aura(aura, 0, misc_value=int(op))


locust_shot_227271 = spell(
    id=P.SPELL_LOCUST_SHOT, name='Locust Shot', school=School.NATURE, attributes=ATTR0_STEADY_SHOT,
    category=0, cast_time_ms=P.CAST_MS, cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=P.MANA_COST_PCT, range_yards=35.0,
    effects=[
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1, implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.WEAPON_PCT),
               implicit_target_a=TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_LOCUST_SHOT,
    notes='Classless enchants W5, Locust Ranger: taught while the enchant is on; cast only while clause 1 is usable '
          '(spell_custom_locust_shot). Steady Shot 56641\'s shot frame (Attributes 0x410012, CastingTimeIndex 4 = 1.5 '
          'sec live, ranged weapon, RangeIndex 114, GCD 1500/133, ModalNextSpell 75, FORCE_DISPLAY_CASTBAR) with '
          'InterruptFlags 14 (no movement interrupt: castable while moving). 8 sec, no category. Viper\'s Mark\'s '
          'weapon pair: NORMALIZED_WEAPON_DMG -1 then WEAPON_PERCENT_DAMAGE 120 [start], school Nature. Family 9 on '
          'd1 b2 only (LOCUST_SHOT, W5 WP1), never Steady Shot\'s d2 b29. A landed hit on a target with the caster\'s '
          'Serpent Sting cuts Chimera Shot\'s cooldown by 2 sec (clause 2).',
    raw_overrides=kit_raw(
        'A swarming shot that deals $s2% ranged weapon damage as Nature. Can be cast while moving.\n\n'
        'Needs a bow, gun or crossbow.',
        CastingTimeIndex=CASTING_TIME_INDEX_1S, InterruptFlags=INTERRUPT_FLAGS_NO_MOVEMENT,
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, AttributesEx4=ATTR4_FORCE_DISPLAY_CASTBAR,
        BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL, DefenseType=DEFENSE_RANGED, PreventionType=2,
        FacingCasterFlags=1, RangeIndex=RANGE_INDEX_RANGED, Speed=40.0, ModalNextSpell=AUTO_SHOT,
        EquippedItemClass=2, EquippedItemSubclass=RANGED_WEAPONS, SpellClassSet=FAMILY_HUNTER,
        SpellClassMask_2=P.LOCUST_SHOT_MASK_D1, SpellVisualID_1=P.VISUAL_LOCUST_SHOT,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(locust_shot_227271, 'spell_custom_locust_shot')

kit.taught_spell_rows(P.ADDED_SPELLS[0], P.LINE_HUNTER_MARKSMANSHIP)

locust_shot_talents_227272 = kit.enchant_aura(
    P.SPELL_LOCUST_SHOT_TALENTS, 'Locust Shot',
    'Your Locust Shot takes your Steady Shot damage, critical strike and pushback talents.',
    effects=[_talent_mod(AuraType.ADD_PCT_MODIFIER, SpellModOp.DAMAGE),
             _talent_mod(AuraType.ADD_FLAT_MODIFIER, SpellModOp.CRITICAL_CHANCE),
             _talent_mod(AuraType.ADD_PCT_MODIFIER, SpellModOp.NOT_LOSE_CASTING_TIME)],
    icon=P.ICON_LOCUST_SHOT, school=School.NATURE,
    notes='Classless enchants W5, Locust Ranger: clause 1\'s hidden aura, on while the enchant is on. Three spell '
          'modifiers on family 9 d1 b2 (Locust Shot only): SPELLMOD_DAMAGE % = Precise Shots + Ferocious '
          'Inspiration\'s Steady Shot effect, SPELLMOD_CRITICAL_CHANCE flat = Survival Instincts\' shot crit, '
          'SPELLMOD_NOT_LOSE_CASTING_TIME % = Focused Aim. The amounts are the player\'s own talent rank amounts '
          '(spell_custom_locust_shot_talents; recomputed at each Locust Shot cast), 0 without them. The other Steady '
          'Shot readers are not copied (EnchantLocustRanger.h).',
    SpellClassSet=FAMILY_HUNTER,
    EffectSpellClassMaskA_2=P.LOCUST_SHOT_MASK_D1, EffectSpellClassMaskB_2=P.LOCUST_SHOT_MASK_D1,
    EffectSpellClassMaskC_2=P.LOCUST_SHOT_MASK_D1,
)
scripted_by(locust_shot_talents_227272, 'spell_custom_locust_shot_talents')

locust_ranger_227270 = kit.enchant_aura(
    P.SPELL_LOCUST_RANGER_AURA, 'Locust Ranger',
    'Teaches you Locust Shot: a 1.5 sec cast you can make while moving, 8 sec cooldown, that deals $227271s2% ranged '
    'weapon damage as Nature and takes your Steady Shot damage, critical strike and pushback talents. Your Locust Shot '
    'hits on a target with your Serpent Sting reduce the remaining cooldown of your Chimera Shot by 2 sec.',
    icon=P.ICON_ENCHANT, school=School.NATURE,
    notes='Classless enchants W5, Locust Ranger: the slotted enchant aura (hidden, never saved).',
)
