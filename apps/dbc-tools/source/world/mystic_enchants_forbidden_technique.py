"""
Classless enchants W10, Forbidden Technique: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Forbidden Technique (Subtlety x
hunter shots)). Ids, numbers and definitions: `lib/mystic_enchants_w10/forbidden_technique.py`. Shared pieces:
`lib/mystic_enchants_kit.py`; the Shadow and its throw: `source/world/mystic_enchants_shared.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp`.

- 228200: the hidden aura of the slotted enchant. Its removal ends Forbidden Dance.
- 228201 Forbidden Technique (taught, hunter tab Marksmanship): instant shot, 25 yd, 45 sec [start], 250% ranged weapon
  damage as Shadow [start], no cost. Range row 34 has no ranged flag, so there is no minimum range. A hunter shot:
  family 9 on its own bit d2 b18 (`_masks.FORBIDDEN_TECHNIQUE`, in HUNTER_SHOTS: Mortal Shots, Ranged Weapon Specialization,
  Sniper Training, Point of No Escape, Rapid Killing's execute clause, Dark Ranger's Shells; 201562 hastes its GCD). On
  a landed hit on a living enemy the script leaves the Shadow, casts 203726 (appear behind), Shadow Dance 51713 and
  228202.
- 228202 Forbidden Dance: 10 sec, visible, cancelable. EFFECT_0 Ambush -25 energy (family 8, d0 0x200). Every rule of
  the enchant hangs on this aura, never on 51713; its end, whatever ends it, brings the player back if that is safe.
- 228203 Dusk Dagger: the player's own hit per landed Ambush, 60% main hand weapon damage as Shadow [start], a critical
  strike when the Ambush was one (`spell_custom_enchant_strike_hit`). Not `kit.strike_hit`: that one is attack power.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w10 import forbidden_technique as P
from source.classes.hunter import _masks as m

FAMILY_ROGUE, FAMILY_HUNTER = 8, 9
ATTR0_SHOT = 0x10002                # USES_RANGED_SLOT | NOT_SHAPESHIFTED (the hunter shots' attributes)
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
USES_RANGED_SLOT_INSTANT = 18       # CastingTimeIndex: instant despite the ranged slot's +500 ms
RANGE_INDEX_25_NO_FLAG = 34         # 0-25 yd without the ranged flag, so no minimum range
ITEM_CLASS_WEAPON = 2
RANGED_WEAPONS = 262156             # bow, gun, crossbow
DEFENSE_MELEE, DEFENSE_RANGED = 2, 3
PREVENTION_PACIFY = 2
GCD_CATEGORY, GCD_MS = 133, 1500
SPEED_SHOT = 40.0
VISUAL_BLACK_ARROW = 3222           # Black Arrow 3674's arrow (retired spell, stock visual)

forbidden_technique_228200 = kit.enchant_aura(
    P.SPELL_FORBIDDEN_TECHNIQUE_AURA, 'Forbidden Technique',
    'Teaches you Forbidden Technique, a Shadow shot that leaves your Shadow behind, takes you behind the enemy and '
    f'starts Shadow Dance and Forbidden Dance. {P.DANCE_TEXT} {P.RETURN_TEXT}',
    icon=P.ICON,
    notes='Classless enchants W10, Forbidden Technique: the slotted enchant aura (hidden, never saved). Its removal '
          'ends Forbidden Dance.',
)
scripted_by(forbidden_technique_228200, 'spell_custom_forbidden_technique_enchant')

shot_228201 = spell(
    id=P.SPELL_FORBIDDEN_TECHNIQUE, name='Forbidden Technique', school=School.SHADOW, attributes=ATTR0_SHOT,
    cast_time_ms=0, cooldown_ms=P.SHOT_COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=float(P.SHOT_RANGE_YARDS),
    effects=[
        Effect(type=EffectType.NORMALIZED_WEAPON_DMG, base_points=-1,
               implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.SHOT_WEAPON_PCT),
               implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
    ],
    spell_icon_id=P.ICON_SHOT,
    notes='Classless enchants W10, Forbidden Technique: taught while the enchant is on; cast only while clause 1 is '
          'usable, with a bow, gun or crossbow, off vehicles and transports and not during Forbidden Dance '
          '(spell_custom_forbidden_technique_shot). 25 yd by range row 34 (no ranged flag: no minimum range), 45 sec '
          '[start], no cost, 250% ranged weapon damage as Shadow [start]. Family 9 on d2 b18 only (W10). A landed '
          'hit on a living enemy starts the teleport and the Dance. Its look is Black Arrow\'s.',
    raw_overrides=kit_raw(
        'Shoots the enemy for $s2% ranged weapon damage as Shadow. If the enemy survives, you leave your Shadow '
        'behind, appear behind the enemy and enter Shadow Dance with Forbidden Dance for $228202d.\n\n'
        f'Forbidden Dance: {P.DANCE_TEXT} {P.RETURN_TEXT}\n\n'
        f'Needs {P.WEAPONS}. Can\'t be used on a boat or in a vehicle.',
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS, CastingTimeIndex=USES_RANGED_SLOT_INSTANT,
        BaseLevel=P.SPELL_LEVEL, SpellLevel=P.SPELL_LEVEL, DefenseType=DEFENSE_RANGED,
        PreventionType=PREVENTION_PACIFY, FacingCasterFlags=1, RangeIndex=RANGE_INDEX_25_NO_FLAG, Speed=SPEED_SHOT,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=RANGED_WEAPONS, SpellClassSet=FAMILY_HUNTER,
        SpellClassMask_3=m.FORBIDDEN_TECHNIQUE, SpellVisualID_1=VISUAL_BLACK_ARROW,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS),
)
scripted_by(shot_228201, 'spell_custom_forbidden_technique_shot')
kit.taught_spell_rows(P.ADDED_SPELLS[0], P.LINE_HUNTER_MARKSMANSHIP)

forbidden_dance_228202 = spell(
    id=P.SPELL_FORBIDDEN_DANCE, name='Forbidden Dance', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.DANCE_MS,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, -P.AMBUSH_ENERGY, misc_value=int(SpellModOp.COST))],
    spell_icon_id=P.ICON_DANCE,
    notes='Classless enchants W10, Forbidden Technique: cast on the player by the script after the teleport, beside a '
          'triggered Shadow Dance 51713. EFFECT_0 25 less energy on Ambush [start] (family 8, d0 0x200). Its removal '
          'by anything but death brings the player back to its Shadow if that is safe. Visible, cancelable, never '
          'saved.',
    raw_overrides=kit_raw(
        f'{P.DANCE_TEXT} {P.RETURN_TEXT}', f'{P.DANCE_TEXT} {P.RETURN_TEXT}', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_ROGUE,
        EffectSpellClassMaskA_1=P.AMBUSH_MASK_D0),
)
custom_attr(forbidden_dance_228202, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(forbidden_dance_228202, 'spell_custom_forbidden_dance')

_carrier = dict(type=EffectType.DUMMY, base_points=0, die_sides=0, implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY)

dusk_dagger_228203 = spell(
    id=P.SPELL_DUSK_DAGGER, name='Dusk Dagger', school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_ANY,
    effects=[
        Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=float(P.DAGGER_WEAPON_PCT),
               implicit_target_a=kit.TARGET_UNIT_TARGET_ENEMY),
        Effect(**_carrier),     # the multiplier, a percent (unused here: 100)
        Effect(**_carrier),     # 1 when the Ambush crit
    ],
    spell_icon_id=P.ICON_DAGGER,
    notes='Classless enchants W10, Forbidden Technique: 60% main hand weapon damage as Shadow [start], cast by the '
          'player through MysticEnchants::StrikeHit when its Ambush lands during Forbidden Dance; the Shadow only acts '
          'the throw (228341). DmgClass MELEE for the melee critical damage. Family 0, no class bit; always hits; '
          'suppresses the caster\'s procs, so no poison, weapon enchant or proc reads it and it cannot set off itself. '
          'No visual of its own: the Shadow\'s missile has the impact.',
    raw_overrides=kit_raw(
        'Deals $s1% weapon damage as Shadow.', instant=True,
        AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS | kit.ATTR2_IGNORE_LINE_OF_SIGHT,
        AttributesEx3=kit.ATTR3_ALWAYS_HIT | kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DEFENSE_MELEE,
        ProcChance=101, SpellLevel=P.SPELL_LEVEL),
)
scripted_by(dusk_dagger_228203, kit.STRIKE_HIT_SCRIPT)

# "An Ambush": the player's own cast that lands (a shared spell, gated on Forbidden Dance in the script).
scripted_by(P.AMBUSH, 'spell_custom_forbidden_technique_ambush')
