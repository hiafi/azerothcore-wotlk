"""
Classless enchants W1, Hot Hands: the spells (`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md`
section 4, Hot Hands). Ids, numbers and definitions: `lib/mystic_enchants_w1/hot_hands.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_hot_hands.cpp`.

- 226420: the hidden aura of the slotted enchant. EFFECT_0 is the percent of Hot Streak's Mastery bonus to Pyroblast
  the enchant takes away (spell_mage_pyroblast reads it). Its `spell_proc` row is every direct Pyroblast hit (not the
  DoT ticks, which are periodic); the script counts it toward Hot Streak through `MysticEnchants::HotStreak::CountHit`.
- 226421: hidden, Pyroblast costs no mana. Cast on the mage when Hot Streak 48108 is gained with the enchant on, and
  removed with 48108, so the Pyroblast that spends Hot Streak is the free one. 48108 itself has no cost effect and is
  shared with the Classic realm, so it stays stock.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School, SpellModOp
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w1 import hot_hands as P

FAMILY_MAGE = 3
PYROBLAST_MASK = 0x400000           # SpellClassMask_1 (dword 0): Pyroblast ranks only (Spell.dbc and spell_dbc scan)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000     # direct hits only; DoT ticks are 0x40000
PROC_SPELL_TYPE_DAMAGE = 1
PROC_SPELL_PHASE_HIT = 2

hot_hands_226420 = kit.enchant_aura(
    P.SPELL_HOT_HANDS_AURA, 'Hot Hands', P.hot_hands_text('$s1'),
    effects=[kit.self_aura(AuraType.DUMMY, P.MASTERY_CUT_PCT)], icon=P.ICON_HOT_STREAK, school=School.FIRE,
    notes='Classless enchants W1, Hot Hands: the slotted enchant aura (hidden, never saved). EFFECT_0 is the percent '
          'of Hot Streak\'s Mastery bonus to Pyroblast it takes away. Its proc counts a direct Pyroblast hit toward '
          'Hot Streak.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Crit and non-crit hits both count (a non-crit clears Heating Up, as for the talent's own spells). HitMask 0; the
# script reads the crit bit. Triggered casts never proc.
procs_on(hot_hands_226420, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, family_name=FAMILY_MAGE,
         family_mask=(PYROBLAST_MASK, 0, 0), spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(hot_hands_226420, 'spell_custom_hot_hands_enchant')

hot_hands_free_pyroblast_226421 = kit.enchant_aura(
    P.SPELL_HOT_HANDS_FREE_PYROBLAST, 'Hot Hands', 'Pyroblast costs no mana.',
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, -100, misc_value=int(SpellModOp.COST))],
    icon=P.ICON_HOT_STREAK, school=School.FIRE,
    notes='Classless enchants W1, Hot Hands: the free Pyroblast. Hidden and never saved; it has no charges and no '
          'proc row: spell_custom_hot_hands_hot_streak casts it when Hot Streak 48108 is gained with the enchant on '
          'and removes it when 48108 goes (spent, expired, death), so the 48108 Pyroblast is the free one. '
          'SPELLMOD_COST -100% on Pyroblast (family 3, EffectSpellClassMaskA_1 0x400000).',
    SpellClassSet=FAMILY_MAGE, EffectSpellClassMaskA_1=PYROBLAST_MASK,
)

scripted_by(P.HOT_STREAK_PROC, 'spell_custom_hot_hands_hot_streak')
