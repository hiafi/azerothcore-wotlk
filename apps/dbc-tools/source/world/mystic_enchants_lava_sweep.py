"""
Classless enchants W6, Lava Sweep (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Lava Sweep (epic)). Ids, numbers and
definitions: `lib/mystic_enchants_w6/lava_sweep.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_lava_sweep.cpp`.

- 227470: the hidden aura of the slotted enchant. EFFECT_0 is the percent the other enemies take of the target's hit,
  EFFECT_1 the Flametongue bonus, EFFECT_2 the one-hander bonus; spell_custom_lava_sweep reads them.
- 227471 Lava Sweep (taught, shaman tab Enhancement, counts as Lava Lash 60103): Lava Lash's frame (family 11, cost,
  GCD, melee range, 6 sec, Fire, melee class) with the main hand in place of the off hand: no REQUIRES_OFF_HAND, no
  off-hand InvTypes, REQUIRES_MAIN_HAND and any melee weapon (173555), two-handers included. One weapon effect on a
  104 degree, 8 yd cone in front of the caster at 200% [start]; an explicit enemy target (Targets 0x80), so range and
  facing are checked on it, and the script adds it to the cone when the cone missed it. Each target rolls its own hit.
  It carries Lava Lash's own bit (d2 b2), so everything keyed on Lava Lash reaches it, but not d2 b7, which only
  Flametongue's +40% names: its +50% under Flametongue is the script's. Its cooldown is mirrored onto Lava Lash and back
  (Player::ApplyCustomCooldownRules, MysticEnchants::LavaSweep::OnCooldownStarted); no category, so Lava Lash's row is
  untouched. Bound to Lava Lash's talent script spell_sha_stoneskin_grant (the Blood Arrow ruling) and to
  spell_custom_fire_watch_lash through Fire Watch's LAVA_LASH_SPELLS.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell
from lib.mystic_enchants_w6 import lava_sweep as P

FAMILY_SHAMAN = 11
LAVA_LASH_MASK = 0x4                # SpellClassMask_3 (d2 b2): Lava Lash 60103's own bit
TARGET_UNIT_CONE_ENEMY_104 = 104
TARGET_FLAG_UNIT_ENEMY = 0x80       # Targets: the cast needs an enemy target (range, facing, the main target)
ATTR0_LAVA_LASH = 327696            # Lava Lash 60103's Attributes
ATTR1_LAVA_LASH = 134218240         # Lava Lash 60103's AttributesEx
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x20000
ATTR3_REQUIRES_MAIN_HAND = 0x400
ITEM_CLASS_WEAPON = 2
ANY_MELEE_WEAPON = 173555           # Lava Lash's subclass mask: 1H and 2H axes, maces, swords, polearm, staff, fist, dagger
VISUAL_LAVA_LASH = 12759            # Lava Lash 60103's own
GCD_CATEGORY = 133
GCD_MS = 1500

lava_sweep_227471 = spell(
    id=P.SPELL_LAVA_SWEEP, name='Lava Sweep', school=School.FIRE, attributes=ATTR0_LAVA_LASH, cast_time_ms=0,
    cooldown_ms=P.COOLDOWN_MS, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=4, range_yards=5.0,
    effects=[Effect(type=EffectType.WEAPON_PERCENT_DAMAGE, weapon_potency=P.MAIN_TARGET_WEAPON_PCT,
                    implicit_target_a=TARGET_UNIT_CONE_ENEMY_104, radius_yards=P.CONE_RADIUS_YARDS)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W6, Lava Sweep: taught while the enchant is on; cast only while its clause is usable '
          '(spell_custom_lava_sweep). Lava Lash 60103 with the main hand: same family, class bit d2 b2 (not d2 b7), '
          'cost, GCD, range, cooldown length and frame, less REQUIRES_OFF_HAND and the off-hand InvTypes, plus '
          'REQUIRES_MAIN_HAND and DO_NOT_RESET_COMBAT_TIMERS. 200% main-hand weapon damage as Fire to the target and '
          '100% to the other enemies in a 104 degree, 8 yd cone [start]; +50% under Flametongue, +25% with a '
          'one-hander (the script, from the enchant aura). Shares Lava Lash\'s cooldown through the core, no category.',
    raw_overrides=kit_raw(
        'You charge your main-hand weapon with lava and sweep it before you, dealing $s1% weapon damage as Fire '
        f'damage to the target and ${P.SPELL_LAVA_SWEEP_AURA}s1% weapon damage to other enemies in a cone in front of '
        f'you. Deals ${P.SPELL_LAVA_SWEEP_AURA}s2% more damage while Flametongue is active and '
        f'${P.SPELL_LAVA_SWEEP_AURA}s3% more with a one-handed weapon. Works with any melee weapon and needs no '
        'off-hand weapon. 6 sec cooldown, shared with Lava Lash.\n\nCounts as Lava Lash.',
        instant=True, AttributesEx=ATTR1_LAVA_LASH, AttributesEx2=ATTR2_DO_NOT_RESET_COMBAT_TIMERS,
        AttributesEx3=ATTR3_REQUIRES_MAIN_HAND, BaseLevel=P.SPELL_LEVEL, DefenseType=2, PreventionType=2,
        EquippedItemClass=ITEM_CLASS_WEAPON, EquippedItemSubclass=ANY_MELEE_WEAPON, FacingCasterFlags=1,
        RangeIndex=2, ProcChance=101, SpellClassSet=FAMILY_SHAMAN, SpellClassMask_3=LAVA_LASH_MASK,
        SpellLevel=P.SPELL_LEVEL, SpellPriority=50, SpellVisualID_1=VISUAL_LAVA_LASH,
        StartRecoveryCategory=GCD_CATEGORY, StartRecoveryTime=GCD_MS, Targets=TARGET_FLAG_UNIT_ENEMY),
)
scripted_by(lava_sweep_227471, 'spell_sha_stoneskin_grant', 'spell_custom_lava_sweep')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_SHAMAN_ENHANCEMENT)

lava_sweep_227470 = kit.enchant_aura(
    P.SPELL_LAVA_SWEEP_AURA, 'Lava Sweep',
    f'Teaches you Lava Sweep: a main-hand strike that deals ${P.SPELL_LAVA_SWEEP}s1% weapon damage as Fire to the '
    'target and $s1% to other enemies in a cone in front of you, $s2% more while Flametongue is active and $s3% more '
    'with a one-handed weapon. Works with any melee weapon and needs no off-hand weapon. Counts as Lava Lash and '
    'shares its cooldown.',
    effects=[kit.self_aura(AuraType.DUMMY, P.OTHERS_WEAPON_PCT), kit.self_aura(AuraType.DUMMY, P.FLAMETONGUE_BONUS_PCT),
             kit.self_aura(AuraType.DUMMY, P.ONE_HANDER_BONUS_PCT)],
    icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W6, Lava Sweep: the slotted enchant aura (hidden, never saved). EFFECT_0 is the percent '
          'weapon damage the other enemies take, EFFECT_1 the percent more under Flametongue, EFFECT_2 the percent '
          'more with a one-hander (spell_custom_lava_sweep).',
)
