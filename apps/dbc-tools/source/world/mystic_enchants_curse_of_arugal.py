"""
Classless enchants W11, Curse of Arugal: the spells
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Curse of Arugal (Cat x Shadow
priest)). Ids, numbers and definitions: `lib/mystic_enchants_w11/curse_of_arugal.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp`.

- 228280: the hidden aura of the slotted enchant.
- 228281: Worgen Form, taught: Cat Form with the look of a worgen (`kit.cat_form`).
- 228282: hidden, on only in Worgen Form (`MysticEnchants::FormGate`): Mind Blast, Mind Flay, Mind Sear, Shadow Word:
  Pain and Devouring Plague can be cast in it (aura 275). Vampiric Touch needs nothing: it has no form rule, so every
  cat can cast it.
- 228283: hidden, on only in Worgen Form while Shadowform is known: Shadowform's +5% Shadow damage. Its number is in the
  tooltip of Worgen Form.
- 228284 Goldrinn's Guile: visible, 12 sec, from finishers in Worgen Form. The next Mind Blast or Vampiric Touch is
  instant and free by its two modifiers; the damage, the combo points and the spend are script.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell
from lib.mystic_enchants_w11 import curse_of_arugal as P

FAMILY_PRIEST = 6
AURA_IGNORE_SHAPESHIFT = 275
# Hidden, and never PASSIVE (0x40): a passive aura is not sent, and the client then leaves the form to cast (the lesson
# of Dark Apotheosis 200836, whose attributes these are).
ATTR0_HIDDEN = 0x190
# Shadow Word: Pain 0x8000, Mind Blast 0x2000 and Devouring Plague 0x2000000; Mind Sear; Mind Flay. Never dword 2 0x400,
# which Pain and Flay hold too: Power Word: Shield and Power Infusion have it.
OPENED_MASKS = (0x200A000, 0x100000, 0x40)
# Mind Blast, and Vampiric Touch (dword 1: held by it alone).
GUILE_MASKS = (0x2000, 0x400)
ALL_FREE = -100

curse_of_arugal_228280 = kit.enchant_aura(
    P.SPELL_CURSE_OF_ARUGAL_AURA, 'Curse of Arugal',
    'Teaches you Worgen Form, in which you can cast your Shadow spells. In it, your finishing moves can grant '
    "Goldrinn's Guile, which empowers your next Mind Blast or Vampiric Touch.", icon=P.ICON,
    notes='Classless enchants W11, Curse of Arugal: the slotted enchant aura.',
)
scripted_by(curse_of_arugal_228280, 'spell_custom_curse_of_arugal_enchant')
kit.form_gate(curse_of_arugal_228280)

worgen_form_228281 = kit.cat_form(
    P.SPELL_WORGEN_FORM, 'Worgen Form', kit.NPC_WORGEN_LOOK, icon=P.ICON,
    text='Shapeshift into Worgen Form, increasing melee attack power by $3025s1 plus Agility. Also protects you from '
         'Polymorph effects and frees you from movement impairing effects.\n\nAll Cat Form abilities can be used in '
         'it, and so can Mind Blast, Mind Flay, Mind Sear, Shadow Word: Pain and Devouring Plague. If you know '
         f'Shadowform, your Shadow damage is increased by {P.SHADOW_DAMAGE_PCT}% in it.\n\nCounts as Cat Form.',
    aura_text='Immune to Polymorph effects. Melee attack power increased by $3025s1 plus Agility. Shadow spells can be '
              f'cast. If you know Shadowform, Shadow damage increased by {P.SHADOW_DAMAGE_PCT}%.',
    notes='Classless enchants W11, Curse of Arugal: taught while the enchant is on, cast only while its clause is '
          'usable.',
)

for _added in P.ADDED_SPELLS:
    if _added.taught:
        kit.taught_spell_rows(_added, kit.LINE_DRUID_FERAL)

worgen_spells_228282 = spell(
    id=P.SPELL_WORGEN_SPELLS, name='Worgen Form', school=School.SHADOW, attributes=ATTR0_HIDDEN, cast_time_ms=0,
    cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[kit.self_aura(AURA_IGNORE_SHAPESHIFT, 0)], spell_icon_id=P.ICON,
    notes='Classless enchants W11, Curse of Arugal: opens the priest spells in Worgen Form. Family 6: aura 275 of '
          'family 0 would open every spell. Put on and taken off by the form gate, never saved.',
    raw_overrides=kit_raw(
        'Shadow spells can be cast in Worgen Form.', instant=True, DurationIndex=kit.DURATION_INFINITE,
        AttributesEx=kit.ATTR1_NO_THREAT, SpellClassSet=FAMILY_PRIEST, EffectSpellClassMaskA_1=OPENED_MASKS[0],
        EffectSpellClassMaskA_2=OPENED_MASKS[1], EffectSpellClassMaskA_3=OPENED_MASKS[2]),
)
custom_attr(worgen_spells_228282, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

worgen_shadow_228283 = kit.enchant_aura(
    P.SPELL_WORGEN_SHADOW, 'Worgen Form', 'Shadow damage increased by $s1% in Worgen Form.', icon=P.ICON,
    effects=[kit.self_aura(AuraType.MOD_DAMAGE_PERCENT_DONE, P.SHADOW_DAMAGE_PCT, misc_value=int(School.SHADOW))],
    notes='Classless enchants W11, Curse of Arugal: Shadowform 15473\'s Shadow damage, in Worgen Form, for a player '
          'who knows it (user ruling 3 A). Not its damage reduction. Put on and taken off by the form gate; the two '
          'forms exclude each other, so the two bonuses never add up.',
)

GUILE_TEXT = (f'Your next Mind Blast or Vampiric Touch is instant, costs no mana, deals {P.GUILE_DAMAGE_PCT}% more '
              f'damage and awards {P.GUILE_COMBO_POINTS} combo points when it hits.')
goldrinns_guile_228284 = spell(
    id=P.SPELL_GOLDRINNS_GUILE, name="Goldrinn's Guile", school=School.SHADOW, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.GUILE_DURATION_S * 1000,
    effects=[
        kit.self_aura(AuraType.ADD_PCT_MODIFIER, ALL_FREE, misc_value=int(SpellModOp.CASTING_TIME)),
        kit.self_aura(AuraType.ADD_PCT_MODIFIER, ALL_FREE, misc_value=int(SpellModOp.COST)),
    ],
    spell_icon_id=P.ICON_GUILE,
    notes='Classless enchants W11, Curse of Arugal: the buff. No charges and no proc row: '
          'spell_custom_curse_of_arugal_guile decides the spend when the cast starts and removes it when the cast goes '
          'off, whichever modifier was the one applied. Never saved, gone on death and with the enchant.',
    raw_overrides=kit_raw(
        GUILE_TEXT, GUILE_TEXT, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
        AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_PRIEST,
        EffectSpellClassMaskA_1=GUILE_MASKS[0], EffectSpellClassMaskA_2=GUILE_MASKS[1],
        EffectSpellClassMaskB_1=GUILE_MASKS[0], EffectSpellClassMaskB_2=GUILE_MASKS[1]),
)
custom_attr(goldrinns_guile_228284, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

# Beside the stock and enchant scripts of both spells.
scripted_by(P.MIND_BLAST, 'spell_custom_curse_of_arugal_guile')
scripted_by(P.VAMPIRIC_TOUCH, 'spell_custom_curse_of_arugal_guile')
scripted_by(P.VAMPIRIC_TOUCH, 'spell_custom_curse_of_arugal_vampiric_touch')
