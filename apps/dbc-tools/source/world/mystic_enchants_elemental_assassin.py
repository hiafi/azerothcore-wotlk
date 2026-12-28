"""
Classless enchants W6, Elemental Assassin: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Elemental Assassin). Ids,
numbers and definitions: `lib/mystic_enchants_w6/elemental_assassin.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_elemental_assassin.cpp`.

- 227370: the hidden aura of the slotted enchant. Its removal takes the blades and Elemental Assassin away.
- 227371-227373 Elemental Blade (Nature, Fire, Frost): clause 1's visible buffs, 20 sec [start], one per shock element;
  a non-triggered Earth, Flame or Frost Shock cast (spell_custom_elemental_assassin_shock) grants its own, so all three
  can be up. Each is SPELLMOD_DAMAGE +10% [start] on family 11 d2 0x1400: Stormstrike's two strikes 32175 / 32176 and
  the Ascendance cleave strikes 202413 / 202415 (the only spells with that bit). Damage modifiers multiply, so three
  blades give 1.1^3.
- 227374-227376: each blade's Backstab half, hidden. One aura cannot mask two families (`SpellInfo::IsAffected`), so
  the Backstab +10% [start] (family 8 d0 0x4, Backstab's own bit) is a second aura that the blade puts on with itself
  and takes off with itself (spell_custom_elemental_blade).
- 227377 Elemental Assassin: clause 2's visible buff, from a landed Backstab (spell_custom_elemental_assassin_backstab).
  The next non-triggered shock cast spends it: 30% more direct damage, and its aura on the target lasts 3 sec longer
  [start]. Dummy effects the script reads; no spell modifier and no charges, so a triggered shock (Earthen Ascendance's
  copies, Elemental Weapons' spread) neither spends nor reads it.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w6 import elemental_assassin as P

BLADE_LOOKS = {
    P.SPELL_BLADE_NATURE: ('Nature', School.NATURE, P.ICON_BLADE_NATURE, 'Earth Shock'),
    P.SPELL_BLADE_FIRE: ('Fire', School.FIRE, P.ICON_BLADE_FIRE, 'Flame Shock'),
    P.SPELL_BLADE_FROST: ('Frost', School.FROST, P.ICON_BLADE_FROST, 'Frost Shock'),
}


def _blade(blade_id: int):
    element, school, icon, shock = BLADE_LOOKS[blade_id]
    return spell(
        id=blade_id, name='Elemental Blade', school=school, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=P.BLADE_DURATION_S * 1000,
        effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.BLADE_DAMAGE_PCT, misc_value=int(SpellModOp.DAMAGE))],
        spell_icon_id=icon,
        notes=f'Classless enchants W6, Elemental Assassin: the {element} Elemental Blade, granted by a non-triggered '
              f'{shock} cast while clause 1 is usable. SPELLMOD_DAMAGE +{P.BLADE_DAMAGE_PCT}% on family 11 d2 '
              '0x1400 (Stormstrike 32175 / 32176 and the Ascendance cleaves 202413 / 202415). Its Backstab half is a '
              'second, hidden aura (spell_custom_elemental_blade). Never saved; gone on death and with the enchant.',
        raw_overrides=kit_raw(
            'Increases the damage of your Backstab and Stormstrike by $s1%.',
            f'{element} Elemental Blade: Backstab and Stormstrike damage increased by $s1%.', instant=True,
            AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS,
            SpellClassSet=P.FAMILY_SHAMAN, EffectSpellClassMaskA_3=P.STORMSTRIKE_STRIKES_D2),
    )


def _backstab_half(half_id: int, blade_id: int):
    element = BLADE_LOOKS[blade_id][0]
    return kit.enchant_aura(
        half_id, 'Elemental Blade', f'Backstab damage increased by $s1% ({element} Elemental Blade).',
        effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.BLADE_DAMAGE_PCT, misc_value=int(SpellModOp.DAMAGE))],
        icon=BLADE_LOOKS[blade_id][2], school=BLADE_LOOKS[blade_id][1],
        notes=f'Classless enchants W6, Elemental Assassin: the {element} Elemental Blade\'s Backstab half (hidden). '
              f'SPELLMOD_DAMAGE +{P.BLADE_DAMAGE_PCT}% on family 8 d0 0x4 (Backstab only). Put on and taken off '
              f'with {blade_id} (spell_custom_elemental_blade); never saved.',
        SpellClassSet=P.FAMILY_ROGUE, EffectSpellClassMaskA_1=P.BACKSTAB_D0,
    )


elemental_blade_nature_227371 = _blade(P.SPELL_BLADE_NATURE)
elemental_blade_fire_227372 = _blade(P.SPELL_BLADE_FIRE)
elemental_blade_frost_227373 = _blade(P.SPELL_BLADE_FROST)
for _blade_spell in (elemental_blade_nature_227371, elemental_blade_fire_227372, elemental_blade_frost_227373):
    custom_attr(_blade_spell, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    scripted_by(_blade_spell, 'spell_custom_elemental_blade')

elemental_blade_nature_backstab_227374 = _backstab_half(P.SPELL_BLADE_NATURE_BACKSTAB, P.SPELL_BLADE_NATURE)
elemental_blade_fire_backstab_227375 = _backstab_half(P.SPELL_BLADE_FIRE_BACKSTAB, P.SPELL_BLADE_FIRE)
elemental_blade_frost_backstab_227376 = _backstab_half(P.SPELL_BLADE_FROST_BACKSTAB, P.SPELL_BLADE_FROST)

elemental_assassin_buff_227377 = spell(
    id=P.SPELL_ELEMENTAL_ASSASSIN_BUFF, name='Elemental Assassin', school=School.NATURE, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.ASSASSIN_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, P.ASSASSIN_DAMAGE_PCT), kit.self_aura(AuraType.DUMMY, P.ASSASSIN_EXTRA_S)],
    spell_icon_id=P.ICON_ASSASSIN,
    notes='Classless enchants W6, Elemental Assassin: clause 2\'s buff, from a landed Backstab. The next non-triggered '
          'Earth, Flame or Frost Shock cast spends it (spell_custom_elemental_assassin_shock): EFFECT_0 is the percent '
          'more direct damage, EFFECT_1 the seconds its aura on the target lasts longer [start]. Dummies, no charges '
          'and no spell modifier, so a triggered shock never spends or reads it. Never saved; gone on death and with '
          'the enchant.',
    raw_overrides=kit_raw(
        'Your next Earth Shock, Flame Shock or Frost Shock deals $s1% more direct damage and lasts $s2 sec longer.',
        'Your next Earth Shock, Flame Shock or Frost Shock deals $s1% more direct damage and lasts $s2 sec longer.',
        instant=True, AttributesEx=kit.ATTR1_NO_THREAT, AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(elemental_assassin_buff_227377, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

elemental_assassin_227370 = kit.enchant_aura(
    P.SPELL_ELEMENTAL_ASSASSIN_AURA, 'Elemental Assassin',
    f'Your Earth Shock, Flame Shock and Frost Shock grant an Elemental Blade of their element for '
    f'{P.BLADE_DURATION_S} sec; all three can be active at once. Each Elemental Blade increases the damage of your '
    f'Backstab and Stormstrike by ${P.SPELL_BLADE_NATURE}s1%. Your Backstab grants Elemental Assassin: your next shock '
    f'deals ${P.SPELL_ELEMENTAL_ASSASSIN_BUFF}s1% more direct damage and lasts ${P.SPELL_ELEMENTAL_ASSASSIN_BUFF}s2 '
    'sec longer.',
    icon=P.ICON_ENCHANT, school=School.NATURE,
    notes='Classless enchants W6, Elemental Assassin: the slotted enchant aura (hidden, never saved). Its removal '
          'takes the blades, their Backstab halves and Elemental Assassin away.',
)
scripted_by(elemental_assassin_227370, 'spell_custom_elemental_assassin_enchant')

# Bindings beside the stock scripts (spell_sha_ele_spell_hooks, spell_sha_earth_shock_rockbiter,
# spell_sha_stoneskin_grant and spell_rog_backstab_subtlety stay). No shock or Backstab twin exists; the scripts map an
# id through OriginalOf, so a later twin bound here counts as its original.
for _shock in (P.EARTH_SHOCK, P.FLAME_SHOCK, P.FROST_SHOCK):
    scripted_by(_shock, 'spell_custom_elemental_assassin_shock')
scripted_by(P.BACKSTAB, 'spell_custom_elemental_assassin_backstab')
