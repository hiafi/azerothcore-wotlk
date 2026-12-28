"""
Classless enchants W6, Stormborn (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Stormborn (epic), decision 8 A). Ids,
numbers and definitions: `lib/mystic_enchants_w6/stormborn.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_stormborn.cpp`.

- 227490: the hidden aura of the slotted enchant. Its removal takes the haste buff 227492 away.
- 227491: clause 1's hidden aura. SPELLMOD_COOLDOWN -3000 ms on family 11 d1 0x1000000, Stormstrike 17364's own bit
  (no other stock or live spell carries it; the strikes' d1 0x10 is not in the mask).
- 227492 Stormborn: the buff Shamanistic Rage gives while clause 2 is active, 15% melee haste, gone with the rage.
- 227493 Raging Gale: the Nature cone a landed Stormstrike sends during Shamanistic Rage (clause 3). Family 0, no class
  mask, magic: each enemy in the cone rolls its own spell hit and crit; attack power only (decision 2).
- Second bindings: Shamanistic Rage 30823 (the haste buff), the Lightning Shield orb 26364 (clause 4's cut), Lightning
  Bolt 403, Chain Lightning 421 and Energy Bolt 226781 (clauses 5 and 6: Maelstrom Weapon read in BeforeCast, before
  the cast spends it).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, Effect, EffectType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w6 import stormborn as P

TARGET_UNIT_CONE_ENEMY_104 = 104
DEFENSE_MAGIC = 1
VISUAL_LIGHTNING_BOLT = 173         # Lightning Bolt 403's: a bolt to each enemy the cone hits

raging_gale_227493 = spell(
    id=P.SPELL_RAGING_GALE, name='Raging Gale', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=P.CONE_RADIUS_YARDS,
    effects=[Effect(type=EffectType.SCHOOL_DAMAGE, ap_potency=P.CONE_AP_POTENCY, potency_kind='direct',
                    implicit_target_a=TARGET_UNIT_CONE_ENEMY_104, radius_yards=P.CONE_RADIUS_YARDS)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W6, Stormborn: the cone a landed Stormstrike sends while Shamanistic Rage is active '
          f'(clause 3). {P.CONE_AP_POTENCY:g} attack power potency as Nature [start], no spell power (decision 2), to '
          f'enemies in combat with the shaman in an {P.CONE_RADIUS_YARDS:g} yd cone in front. Past '
          f'{P.CONE_FULL_TARGETS} targets each takes {P.CONE_FULL_TARGETS}/N (spell_custom_stormborn_gale). Family 0 '
          'with no class mask: no shaman talent or proc row reads it; magic, so each target rolls its own hit and '
          'crit. Suppresses the caster\'s procs, no GCD. SpellLevel is Stormstrike\'s (the potency anchor).',
    raw_overrides=kit_raw(
        'Deals {pot1} Nature damage to enemies in a cone in front of you.', instant=True,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, DefenseType=DEFENSE_MAGIC, ProcChance=101,
        SpellLevel=P.SPELL_LEVEL, SpellVisualID_1=VISUAL_LIGHTNING_BOLT),
)
scripted_by(raging_gale_227493, 'spell_custom_stormborn_gale')

_GALE = pot_text(raging_gale_227493, variant='avg')

stormborn_haste_227492 = spell(
    id=P.SPELL_STORMBORN_HASTE, name='Stormborn', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=0.0, duration_ms=P.RAGE_DURATION_MS,
    effects=[kit.self_aura(AuraType.MOD_MELEE_HASTE, P.RAGE_HASTE_PCT)],
    spell_icon_id=P.ICON,
    notes='Classless enchants W6, Stormborn: the buff Shamanistic Rage gives while clause 2 is active '
          '(spell_custom_stormborn_rage: put up fresh with the rage\'s time left, removed with the rage and with the '
          'enchant aura). 15% melee haste; no class mask. Visible, never saved, gone on death.',
    raw_overrides=kit_raw(
        'Increases your melee haste.', 'Melee haste increased by $s1%.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(stormborn_haste_227492, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

stormborn_cooldown_227491 = kit.enchant_aura(
    P.SPELL_STORMBORN_COOLDOWN, 'Stormborn', P.COOLDOWN_TEXT,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, -P.STORMSTRIKE_COOLDOWN_CUT_MS,
                           misc_value=int(SpellModOp.COOLDOWN))],
    icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W6, Stormborn: clause 1\'s hidden aura. SPELLMOD_COOLDOWN -3000 ms on family 11 '
          'EffectSpellClassMaskA_2 0x1000000, Stormstrike 17364\'s own bit: 8 sec to 5 sec. Cooldown Haste divides '
          'the shortened cooldown.',
    SpellClassSet=P.FAMILY_SHAMAN, EffectSpellClassMaskA_2=P.STORMSTRIKE_COOLDOWN_MASK_D1,
)

stormborn_227490 = kit.enchant_aura(
    P.SPELL_STORMBORN_AURA, 'Stormborn',
    P.AURA_TEXT.replace('deals Nature damage', f'deals {_GALE} Nature damage', 1),
    icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W6, Stormborn: the slotted enchant aura (hidden, never saved). Its removal takes the '
          'haste buff 227492 away (spell_custom_stormborn_enchant).',
)
scripted_by(stormborn_227490, 'spell_custom_stormborn_enchant')

# Second bindings beside the stock scripts: spell_sha_enh_shamanistic_rage and spell_sha_shamanistic_rage on 30823,
# spell_sha_enh_storm_orb on 26364, spell_sha_ele_spell_hooks (and others) on the bolts.
scripted_by(P.SHAMANISTIC_RAGE, 'spell_custom_stormborn_rage')
scripted_by(P.LIGHTNING_SHIELD_ORB, 'spell_custom_stormborn_orb')
for _bolt in P.BOLT_SPELLS:
    scripted_by(_bolt, 'spell_custom_stormborn_bolt')
