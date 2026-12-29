"""
Classless enchants W7, Stormhammer: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-
MAPPING.md` section 4, Stormhammer (Protection Warrior x shaman lightning)). Ids, numbers and definitions:
`lib/mystic_enchants_w7/stormhammer.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_stormhammer.cpp`.

- 227700: the hidden aura of the slotted enchant. Its removal takes the window buff away.
- 227701 Charged Air: the window, 8 sec, +100% threat (SPELLMOD_THREAT) on family 11 d0 0x1 (Lightning Bolt, Energy
  Bolt 226781), d0 0x2 (Chain Lightning) and d1 0x10 (the Stormstrike strikes 32175 / 32176). The overload copies carry
  the bits but make no threat at all, so they stay as they are. Threat is read when a hit lands. Cast by
  spell_custom_stormhammer_thunder_clap, a second script on Thunder Clap 6343; the Thunderstruck echo 200065 is another
  spell and gives none.
- 227702 Stormhammer (taught, warrior tab Protection, counts as Concussion Blow 12809): Concussion Blow's family, both
  class bits (its talents reach it, the GCD haste aura 201560 too), rage cost, weapon need and strike frame, thrown
  30 yd as Nature damage. Its 30 sec cooldown is its own: no category, and neither button touches the other's. MAGIC
  class: it uses spell hit and is never dodged, parried or blocked; IS_ABILITY keeps the core from hasting its GCD a
  second time and reflection and grounding off it. No stun, so Concussion Blow's script (only the Concussed fallback
  for a target immune to the stun) is not bound. Its look is Thorim's Stormhammer
  37489: a hammer missile with lightning on the hands and the target.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import Effect, EffectType, PowerType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import pot_text, scripted_by, spell
from lib.mystic_enchants_w7 import stormhammer as P

FAMILY_WARRIOR = 4
FAMILY_SHAMAN = 11
CONCUSSION_BLOW_MASK_1 = 0x4000000      # SpellClassMask_1: Concussion Blow's own bit
CONCUSSION_BLOW_MASK_3 = 0x8            # SpellClassMask_3: the warrior damaging abilities
LIGHTNING_MASKS = (0x1 | 0x2, 0x10, 0)  # Lightning Bolt, Chain Lightning; the Stormstrike strikes
TARGET_UNIT_TARGET_ENEMY = 6
ATTR0_CONCUSSION_BLOW = 0x50010         # Concussion Blow 12809's Attributes, IS_ABILITY among them
ATTR1_CONCUSSION_BLOW = 0x8000200       # Concussion Blow 12809's AttributesEx
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_REQUIRES_MAIN_HAND = 0x400
PREVENTION_PACIFY = 2                   # Concussion Blow's: a silence does not stop it
ITEM_CLASS_WEAPON = 2
ANY_MELEE_WEAPON = 173555               # Concussion Blow's subclass mask
RANGE_INDEX_30 = 4                      # 0-30 yd
MISSILE_SPEED = 20.0
VISUAL_STORMHAMMER = 8706               # Stormhammer 37489's
GCD_CATEGORY = 133
GCD_MS = 1500

stormhammer_227702 = spell(
    id=P.SPELL_STORMHAMMER, name='Stormhammer', school=School.NATURE, attributes=ATTR0_CONCUSSION_BLOW,
    cast_time_ms=0, cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, power_type=PowerType.RAGE,
    mana_cost=P.HAMMER_RAGE * 10, mana_cost_pct=0, range_yards=P.HAMMER_RANGE_YARDS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.HAMMER_AP_POTENCY, sp_potency=P.HAMMER_SP_POTENCY,
                    potency_kind='direct', implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_HAMMER,
    notes='Classless enchants W7, Stormhammer: taught while the enchant is on; cast only while clause 2 is usable '
          '(spell_custom_stormhammer). Concussion Blow 12809\'s family, class bits, cost, GCD, weapon need and '
          'cooldown length, without the stun; 60% attack power plus 15% spell power as Nature [start], 30 yd. Its '
          'cooldown is its own, no category (user ruling 2026-12-28). spell_threat x2 [start].',
    raw_overrides=kit_raw(
        'Throws a hammer of lightning at the enemy, dealing {pot1} Nature damage (based on attack power and spell '
        'power) and causing a high amount of threat. Needs a melee weapon.\n\nCounts as '
        'Concussion Blow but has its own cooldown.',
        instant=True, AttributesEx=ATTR1_CONCUSSION_BLOW, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=ATTR3_REQUIRES_MAIN_HAND, BaseLevel=P.SPELL_LEVEL, DefenseType=kit.DEFENSE_MAGIC,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=ANY_MELEE_WEAPON, FacingCasterFlags=1,
        PreventionType=PREVENTION_PACIFY, ProcChance=101, RangeIndex=RANGE_INDEX_30, Speed=MISSILE_SPEED,
        SpellClassMask_1=CONCUSSION_BLOW_MASK_1, SpellClassMask_3=CONCUSSION_BLOW_MASK_3,
        SpellClassSet=FAMILY_WARRIOR, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_STORMHAMMER,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(stormhammer_227702, 'spell_custom_stormhammer')
kit.threat_row(stormhammer_227702, P.HAMMER_THREAT)

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, P.LINE_WARRIOR_PROTECTION)

charged_air_227701 = kit.threat_window(
    P.SPELL_CHARGED_AIR, 'Charged Air', P.WINDOW_THREAT_PCT, family=FAMILY_SHAMAN, masks=LIGHTNING_MASKS,
    duration_ms=P.WINDOW_MS, icon=P.ICON_WINDOW, school=School.NATURE,
    text='Your Lightning Bolt, Chain Lightning and Stormstrike cause $s1% more threat for $d.',
    aura_text='Lightning Bolt, Chain Lightning and Stormstrike cause $s1% more threat.',
    notes='Classless enchants W7, Stormhammer: the window after Thunder Clap damage (clause 1). Not saved; removed '
          'with the enchant.',
)

stormhammer_227700 = kit.enchant_aura(
    P.SPELL_STORMHAMMER_AURA, 'Stormhammer',
    f'Thunder Clap damage makes your Lightning Bolt, Chain Lightning and Stormstrike cause ${P.SPELL_CHARGED_AIR}s1% '
    f'more threat for ${P.SPELL_CHARGED_AIR}d. Teaches you Stormhammer: a thrown hammer for '
    f'{pot_text(stormhammer_227702)} Nature damage and high threat. Counts as Concussion Blow.',
    icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W7, Stormhammer: the slotted enchant aura (hidden, never saved).',
)
scripted_by(stormhammer_227700, 'spell_custom_stormhammer_enchant')

# A second script on Thunder Clap, beside spell_warr_thunder_clap; it does nothing without clause 1.
scripted_by(P.THUNDER_CLAP, 'spell_custom_stormhammer_thunder_clap')
