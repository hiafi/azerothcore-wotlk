"""
Classless enchants W5, Flashpoint Operative: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Flashpoint Operative). Ids,
numbers and definitions: `lib/mystic_enchants_w5/flashpoint_operative.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_flashpoint_operative.cpp`.

- 227230: the hidden aura of the slotted enchant. Its removal takes 227232, 227233 and 227234 away.
- 227231 Burst Shot: clause 1's Fire shot, 50% ranged weapon damage [start] (decision 2: a new shot in another school
  is ranged weapon damage). A third binding on Explosive Shot 53301 and Aimed Shot 19434 (AfterCast of a cast that is
  not triggered, never a tick) fires it at the cast's target. A hunter shot: family 9 with its own bit d0 b31
  (`_masks.BURST_SHOT`, WP1), which is in HUNTER_SHOTS, so Mortal Shots, Ranged Weapon Specialization, Sniper
  Training and Point of No Escape reach it and nothing else does (no Wild Quiver, Thrill of the Hunt, Hunting Party,
  Lock and Load, Cobra Strikes). The ranged weapon class and the ranged-slot attribute, so it reads the ranged weapon
  and ranged attack power. Triggered and proc-free like the Wild Quiver shot 53254; it builds no mark stack.
- 227232 Powder Burn: clause 2's visible stacks, 5, 20 sec, one per landed Burst Shot.
- 227233 / 227234 Flashpoint Operative: clause 2's buff, 10 sec, +10% damage (direct and over time) and +5% crit
  [start]. A spell modifier takes its family from its own spell, so the buff is two auras: 227233 (family 9, the
  visible one) on the ranged hunter abilities, 227234 (family 3, hidden) on Living Bomb 44457 and its explosion 44461.
  A Pyroblast that spends Powder Burn grants both fresh; 227233's removal takes 227234 with it.

Pyroblast 11366 gets a fourth binding (spell_custom_flashpoint_operative_pyroblast) beside spell_mage_pyroblast,
spell_custom_consumed_by_fire_pyroblast and spell_custom_midnight_flames_pyroblast: it spends the stacks at its cast and
raises its own hit and burn.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w5 import flashpoint_operative as P
from source.classes.hunter import _masks as m

FAMILY_MAGE = 3
FAMILY_HUNTER = 9
TARGET_UNIT_TARGET_ENEMY = 6
RANGE_ANY = 50000.0             # script-cast at the trigger's target: a spell without a range gets none
DEFENSE_RANGED = 3
RANGED_WEAPONS = 262156         # bow, gun, crossbow (Explosive Shot's and Aimed Shot's EquippedItemSubclass)
ATTR0_SHOT = 65538              # 0x10002: USES_RANGED_SLOT | 0x10000, the hunter shots' attributes
ATTR0_DO_NOT_DISPLAY = 0x80
USES_RANGED_SLOT_INSTANT = 18   # CastingTimeIndex the instant shots use (hunter_mm_spells._USES_RANGED_SLOT_INSTANT)
VISUAL_INCENDIARY_SHOT = 7756   # stock Incendiary Shot 30481's fiery shot

# The ranged hunter abilities the buff reaches: Mortal Shots' set (every hunter shot, Burst Shot included, plus the
# Volley ticks, Explosive Shot and its blasts, Glaive Toss, Chimera Shot - Serpent, half Volley and the mark burns),
# plus Auto Shot (with the Wild Quiver shot that shares its bit) and Serpent Sting. No trap, strike, bomb or pet bit.
FLASHPOINT_HUNTER_MASK = (
    m.MORTAL_SHOTS_MASK[0] | m.AUTO_SHOT | m.SERPENT_STING,
    m.MORTAL_SHOTS_MASK[1],
    m.MORTAL_SHOTS_MASK[2],
)                                                                   # (0xA0067801, 0x80800014, 0x78040A41)
LIVING_BOMB_MASK = (0, 0x30000, 0)                                  # 44457 d1 0x20000, 44461 d1 0x10000


def _mask_keys(triple):
    """The three effects' EffectSpellClassMask columns, each effect on `triple`."""
    return {f'EffectSpellClassMask{effect}_{dword}': value
            for effect in 'ABC' for dword, value in enumerate(triple, start=1) if value}


def _buff_effects():
    """+damage (direct), +damage (over time), +crit: SPELLMOD_DAMAGE skips periodic damage (Unit.cpp: DOT reads
    SPELLMOD_DOT), so both are needed."""
    return [kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.FLASHPOINT_DAMAGE_PCT, misc_value=int(SpellModOp.DAMAGE)),
            kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.FLASHPOINT_DAMAGE_PCT, misc_value=int(SpellModOp.DOT)),
            kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.FLASHPOINT_CRIT_PCT,
                          misc_value=int(SpellModOp.CRITICAL_CHANCE))]


burst_shot_227231 = spell(
    id=P.SPELL_BURST_SHOT, name='Burst Shot', school=School.FIRE, attributes=ATTR0_SHOT, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_ANY,
    effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.BURST_SHOT_WEAPON_PCT,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON_BURST_SHOT,
    notes='Classless enchants W5, Flashpoint Operative: the Fire shot an Explosive Shot or Aimed Shot cast fires at '
          'its target (clause 1). 50% ranged weapon damage as Fire [start]. Family 9 on d0 b31 (BURST_SHOT, in '
          'HUNTER_SHOTS: Mortal Shots, RWS, Sniper Training, PoNE); EquippedItemClass 2 and USES_RANGED_SLOT, so it '
          'reads the ranged weapon and ranged attack power. Triggered; suppresses the caster\'s procs (the Wild Quiver '
          'shot 53254\'s shape). spell_custom_burst_shot grants Powder Burn on a landed hit.',
    raw_overrides=kit_raw(
        'Deals $s1% ranged weapon damage as Fire.', instant=True, CastingTimeIndex=USES_RANGED_SLOT_INSTANT,
        SpellClassSet=FAMILY_HUNTER, SpellClassMask_1=m.BURST_SHOT, DefenseType=DEFENSE_RANGED, EquippedItemClass=2,
        EquippedItemSubclass=RANGED_WEAPONS, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, PreventionType=2,
        Speed=40.0, SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_INCENDIARY_SHOT),
)
scripted_by(burst_shot_227231, 'spell_custom_burst_shot')

powder_burn_227232 = spell(
    id=P.SPELL_POWDER_BURN, name='Powder Burn', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.POWDER_BURN_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, P.POWDER_BURN_PYROBLAST_PCT)],
    spell_icon_id=P.ICON_POWDER_BURN,
    notes='Classless enchants W5, Flashpoint Operative: one stack per landed Burst Shot (clause 2), up to 5, 20 sec. '
          'EFFECT_0\'s value is the Pyroblast percent per stack (10 [start]; the C++ constant matches it). A Pyroblast '
          'cast spends them for 227233 / 227234. A dummy; never saved, gone on death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Your next Pyroblast deals $s1% more damage per stack.',
        'Your next Pyroblast deals $s1% more damage per stack.',
        instant=True, CumulativeAura=P.POWDER_BURN_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(powder_burn_227232, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

flashpoint_hunter_227233 = spell(
    id=P.SPELL_FLASHPOINT_HUNTER, name='Flashpoint Operative', school=School.FIRE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.FLASHPOINT_DURATION_S * 1000, effects=_buff_effects(), spell_icon_id=P.ICON_FLASHPOINT,
    notes='Classless enchants W5, Flashpoint Operative: the buff a Pyroblast that spends Powder Burn grants, its '
          'hunter half (the visible aura). +10% damage (SPELLMOD_DAMAGE and SPELLMOD_DOT) and +5% crit '
          '(SPELLMOD_CRITICAL_CHANCE), 10 sec [start], on FLASHPOINT_HUNTER_MASK (family 9). Granted fresh (the old '
          'one removed first); its removal takes 227234; never saved, gone on death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Your ranged hunter abilities and Living Bomb deal $s1% more damage and have $s3% more critical strike '
        'chance.',
        'Ranged hunter abilities and Living Bomb deal $s1% more damage and have $s3% more critical strike chance.',
        instant=True, SpellClassSet=FAMILY_HUNTER, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **_mask_keys(FLASHPOINT_HUNTER_MASK)),
)
custom_attr(flashpoint_hunter_227233, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(flashpoint_hunter_227233, 'spell_custom_flashpoint_operative_buff')

flashpoint_mage_227234 = spell(
    id=P.SPELL_FLASHPOINT_MAGE, name='Flashpoint Operative', school=School.FIRE,
    attributes=ATTR0_DO_NOT_DISPLAY | kit.ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.FLASHPOINT_DURATION_S * 1000, effects=_buff_effects(), spell_icon_id=P.ICON_FLASHPOINT,
    notes='Classless enchants W5, Flashpoint Operative: the buff\'s Living Bomb half (hidden, not cancelable). The '
          'same three modifiers as 227233 on Living Bomb 44457 and its explosion 44461 (family 3, d1 0x30000; the '
          'only other carrier is the NPC spell 61429 Copy of Living Bomb, which a player never casts). Cast and '
          'removed with 227233; never saved.',
    raw_overrides=kit_raw(
        'Living Bomb deals $s1% more damage and has $s3% more critical strike chance.',
        'Living Bomb deals $s1% more damage and has $s3% more critical strike chance.',
        instant=True, SpellClassSet=FAMILY_MAGE, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, **_mask_keys(LIVING_BOMB_MASK)),
)
custom_attr(flashpoint_mage_227234, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

flashpoint_operative_227230 = kit.enchant_aura(
    P.SPELL_FLASHPOINT_OPERATIVE_AURA, 'Flashpoint Operative',
    'Your Explosive Shot and Aimed Shot also fire a Burst Shot, dealing $227231s1% ranged weapon damage as Fire. Burst '
    f'Shot hits grant Powder Burn, up to {P.POWDER_BURN_MAX_STACKS} times: each raises your next Pyroblast\'s damage '
    'by $227232s1%. The Pyroblast that spends them grants Flashpoint Operative: your ranged hunter abilities and '
    f'Living Bomb deal $227233s1% more damage and have $227233s3% more critical strike chance for '
    f'{P.FLASHPOINT_DURATION_S} sec.',
    icon=P.ICON_ENCHANT, school=School.FIRE,
    notes='Classless enchants W5, Flashpoint Operative: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Powder Burn and both Flashpoint Operative auras away.',
)
scripted_by(flashpoint_operative_227230, 'spell_custom_flashpoint_operative_enchant')

# Third bindings beside the stock scripts (spell_hun_explosive_shot_rework and its aura half on 53301,
# spell_hun_aimed_shot_mm on 19434 stay), and the fourth on Pyroblast 11366.
scripted_by(P.EXPLOSIVE_SHOT, 'spell_custom_flashpoint_operative_trigger')
scripted_by(P.AIMED_SHOT, 'spell_custom_flashpoint_operative_trigger')
scripted_by(P.PYROBLAST, 'spell_custom_flashpoint_operative_pyroblast')
