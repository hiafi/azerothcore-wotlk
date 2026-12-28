"""
Classless enchants W6, One With The Light: the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, One With The Light). Ids,
numbers and definitions: `lib/mystic_enchants_w6/one_with_the_light.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_one_with_the_light.cpp`.

- 227450: the hidden aura of the slotted enchant. Its removal takes Empowered Light away.
- 227451 One With The Light: clause 1's Holy hit on each target a Crusader Strike or Divine Storm landed on, 40%
  attack power plus 10% spell power [start] (`kit.strike_hit`: family 0, no class bit, MAGIC, always hits,
  suppresses the caster's procs; the crit is the strike's on that target).
- 227452 Empowered Light: clause 2's stacks, one per Crusader Strike or Divine Storm cast that lands, up to 4, 30 sec
  (default). SPELLMOD_CASTING_TIME -25% per stack on Holy Fire's bit (family 6, dword 1 0x100000, Holy Fire's ranks
  only). No charges: a Holy Fire cast removes them in C++ (OnCast), unless Kindled Faith's buff 200190 was up at the
  cast's start (it already makes the cast instant; a -100% stops later percent modifiers, `Player::ApplySpellMod`).
  The state is read at the start, so a Kindled Faith proc during a shortened cast does not keep the stacks.

Bindings beside the stock scripts: spell_custom_one_with_the_light_strike on Crusader Strike 35395 and Divine Storm
53385 (spell_pal_crusader_strike_ret and spell_pal_divine_storm_ret stay), spell_custom_one_with_the_light_holy_fire
on Holy Fire 14914 (spell_pri_holy_word_engine stays).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, pot_text, scripted_by, spell
from lib.mystic_enchants_w6 import one_with_the_light as P

holy_hit_227451 = kit.strike_hit(
    P.SPELL_HOLY_HIT, 'One With The Light', School.HOLY, P.HOLY_HIT_AP_POTENCY, spell_level=P.SPELL_LEVEL,
    text='Deals {pot1} Holy damage.', icon=P.ICON_HOLY_HIT, SpellVisualID_1=P.VISUAL_HOLY_HIT,
    notes='Classless enchants W6, One With The Light: the Holy hit a landed Crusader Strike or Divine Storm adds on '
          'each target it hit. 40% attack power plus 10% spell power [start]; the crit is the strike\'s on that '
          'target. Family 0, no class bit: no Ret talent, Art of War or Divine Storm heal reads it.',
)

empowered_light_227452 = spell(
    id=P.SPELL_EMPOWERED_LIGHT, name='Empowered Light', school=School.HOLY, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.EMPOWERED_LIGHT_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, -P.EMPOWERED_LIGHT_PCT,
                           misc_value=int(SpellModOp.CASTING_TIME))],
    spell_icon_id=P.ICON_EMPOWERED_LIGHT,
    notes='Classless enchants W6, One With The Light: clause 2\'s stacks, one per Crusader Strike or Divine Storm cast '
          'that lands, up to 4, 30 sec (default). SPELLMOD_CASTING_TIME -25% per stack on the Holy Fire bit (family '
          '6, EffectSpellClassMaskA_1 0x100000). No charges and no spell_proc row: '
          'spell_custom_one_with_the_light_holy_fire removes them on a Holy Fire cast, unless Kindled Faith is up. '
          'Never saved, gone on death and with the enchant aura.',
    raw_overrides=kit_raw(
        'Reduces the cast time of your next Holy Fire by $s1%.',
        'Reduces the cast time of your next Holy Fire by $s1% per stack.',
        instant=True, CumulativeAura=P.EMPOWERED_LIGHT_MAX_STACKS, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=P.FAMILY_PRIEST,
        EffectSpellClassMaskA_1=P.HOLY_FIRE_MASK_D1),
)
custom_attr(empowered_light_227452, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

one_with_the_light_227450 = kit.enchant_aura(
    P.SPELL_ONE_WITH_THE_LIGHT_AURA, 'One With The Light',
    f'Your Crusader Strike and Divine Storm also deal {pot_text(holy_hit_227451, variant="avg")} Holy damage to each '
    f'target they hit, and grant Empowered Light, stacking up to {P.EMPOWERED_LIGHT_MAX_STACKS} times: your Holy '
    f'Fire\'s cast time is ${P.SPELL_EMPOWERED_LIGHT}s1% shorter per stack. Holy Fire spends them, unless Kindled '
    f'Faith already makes it instant.',
    icon=P.ICON_ENCHANT, school=School.HOLY,
    notes='Classless enchants W6, One With The Light: the slotted enchant aura (hidden, never saved). Its removal '
          'takes Empowered Light away.',
)
scripted_by(one_with_the_light_227450, 'spell_custom_one_with_the_light_enchant')

# Bindings beside the stock scripts.
scripted_by(P.CRUSADER_STRIKE, 'spell_custom_one_with_the_light_strike')
scripted_by(P.DIVINE_STORM, 'spell_custom_one_with_the_light_strike')
scripted_by(P.HOLY_FIRE, 'spell_custom_one_with_the_light_holy_fire')
