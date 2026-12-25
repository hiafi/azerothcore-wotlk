"""
Classless enchants P1, Ice Lash: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/ice_lash.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_ice_lash.cpp`.

- 226360: the hidden aura of the slotted enchant. EFFECT_0 is the Frostbrand bonus the script reads.
- 226361 Ice Lash: Lava Lash 60103 as Frost. It carries Lava Lash's own class bit (d2 b2), so everything keyed on Lava
  Lash reaches it, but not Lava Lash's Flametongue bit (d2 b7), which only Flametongue's +40% names.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell
from lib.mystic_enchants_p1 import ice_lash as P

FAMILY_SHAMAN = 11
LAVA_LASH_MASK = 0x4                # SpellClassMask_3
EFFECT_WEAPON_PERCENT_DAMAGE = 31
TARGET_UNIT_TARGET_ENEMY = 6
VISUAL_FROST_STRIKE = 11612         # Frost Strike 49143: a frost slash and impact

ice_lash_226361 = spell(
    id=P.SPELL_ICE_LASH, name='Ice Lash', school=School.FROST, attributes=327696, cast_time_ms=0, cooldown_ms=6000,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=4, range_yards=5.0,
    effects=[Effect(type=EFFECT_WEAPON_PERCENT_DAMAGE, weapon_potency=P.WEAPON_POTENCY,
                    implicit_target_a=TARGET_UNIT_TARGET_ENEMY)],
    spell_icon_id=P.ICON,
    notes='Classless enchants P1, Ice Lash: taught while the enchant is on. Lava Lash 60103 as Frost at 150% off-hand '
          'weapon damage [start]: same cost, cooldown length, GCD, range, off-hand requirement and class bit, its own '
          'cooldown (no category). The Frostbrand bonus and the Fingers of Frost half are spell_custom_ice_lash and '
          'MysticEnchants::IceLash::ApplyCritChance.',
    raw_overrides=kit_raw(
        'You sheathe your off-hand weapon in ice and instantly strike, dealing $s1% off-hand weapon damage as Frost '
        f'damage. Deals ${P.SPELL_ICE_LASH_AURA}s1% more damage while Frostbrand is active.\n\nIf you have a Fingers '
        'of Frost charge, Ice Lash always critically strikes and refills Fingers of Frost to 2 charges, spending '
        'none.\n\nCounts as Lava Lash.', instant=True, AttributesEx=134218240, AttributesEx3=16777216, DefenseType=2,
        PreventionType=2, EquippedItemClass=2, EquippedItemInvTypes=4194304, EquippedItemSubclass=173555,
        FacingCasterFlags=1, RangeIndex=2, ProcChance=101, SpellClassSet=FAMILY_SHAMAN,
        SpellClassMask_3=LAVA_LASH_MASK, SpellLevel=30, SpellPriority=50, SpellVisualID_1=VISUAL_FROST_STRIKE,
        StartRecoveryCategory=133, StartRecoveryTime=1500),
)
scripted_by(ice_lash_226361, 'spell_sha_stoneskin_grant', 'spell_custom_ice_lash')

for _added in P.ADDED_SPELLS:
    kit.taught_spell_rows(_added, kit.LINE_SHAMAN_ENHANCEMENT)

ice_lash_226360 = kit.enchant_aura(
    P.SPELL_ICE_LASH_AURA, 'Ice Lash',
    f'Teaches you Ice Lash: an instant off-hand strike for ${P.SPELL_ICE_LASH}s1% weapon damage as Frost damage, with '
    '$s1% more damage while Frostbrand is active. If you have a Fingers of Frost charge, Ice Lash always critically '
    'strikes and refills Fingers of Frost to 2 charges, spending none. Counts as Lava Lash.',
    effects=[kit.self_aura(AuraType.DUMMY, P.FROSTBRAND_BONUS_PCT)], icon=P.ICON, school=School.FROST,
    notes='Classless enchants P1, Ice Lash: the slotted enchant aura (hidden, never saved). EFFECT_0 is the percent '
          'Ice Lash gains under Frostbrand.',
)
