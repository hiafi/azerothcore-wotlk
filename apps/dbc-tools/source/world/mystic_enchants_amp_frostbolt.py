"""
Classless enchants W1, Quickening Frost (the Frostbolt amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Frostbolt)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_frostbolt.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_frostbolt.cpp`.

- 226920: the hidden aura of the slotted enchant. Its `spell_proc` row fires once per cast (phase CAST) that crit any
  target; the script accepts Frostbolt and any spell that counts as it (`MysticEnchants::OriginalOf`) and casts 226921.
  The CAST phase comes after the crit is rolled (at launch) and after the cast time was read, so the Frostbolt that
  crit is never sped up by its own buff.
- 226921 Quickening Frost: visible, one charge, 15 s. SPELLMOD_CASTING_TIME -25% on the Frostbolt bit (family 3,
  dword 0 0x20). The engine spends the charge when a Frostbolt that used it is cast (Player::RemoveSpellMods) and gives
  it back when that cast is cancelled, as for Presence of Mind.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w1 import amp_frostbolt as P

FAMILY_MAGE = 3
# SpellClassMask_1 (dword 0): every Frostbolt rank and nothing a player casts besides (Spell.dbc and spell_dbc scan: the
# ranks 116 ... 42842, plus Frostbolt of Ages 11, Frostbolt, Improved 21229 and two TEST spells). Mirror Image's
# Frostbolt 59638 is family 0 and stays out.
FROSTBOLT_MASK = 0x20
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_CRITICAL = 0x2
BUFF_TEXT = f'Your next Frostbolt casts {P.CAST_TIME_CUT_PCT}% faster.'

amp_frostbolt_226920 = kit.enchant_aura(
    P.SPELL_AMP_FROSTBOLT_AURA, 'Quickening Frost', P.QUICKENING_FROST_TEXT, icon=P.ICON, school=School.FROST,
    notes='Classless enchants W1, Quickening Frost: the slotted enchant aura (hidden, never saved), which also grants '
          'the buff.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 and no school: a spell that counts as Frostbolt may be of any family; the script checks OriginalOf. The
# phase and the crit bit make it once per cast that crit any target; triggered casts never proc.
procs_on(amp_frostbolt_226920, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_frostbolt_226920, 'spell_custom_amp_frostbolt_enchant')

amp_frostbolt_buff_226921 = spell(
    id=P.SPELL_AMP_FROSTBOLT_BUFF, name='Quickening Frost', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.BUFF_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, -P.CAST_TIME_CUT_PCT, misc_value=int(SpellModOp.CASTING_TIME))],
    spell_icon_id=P.ICON,
    notes='Classless enchants W1, Quickening Frost: the buff. One charge (ProcCharges 1, no spell_proc row, so '
          'Player::RemoveSpellMods spends it), 15 s, visible, never saved, gone on death. SPELLMOD_CASTING_TIME -25% '
          'on the Frostbolt bit (family 3, EffectSpellClassMaskA_1 0x20).',
    raw_overrides=kit_raw(BUFF_TEXT, BUFF_TEXT, instant=True, ProcCharges=1, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, SpellClassSet=FAMILY_MAGE,
                          EffectSpellClassMaskA_1=FROSTBOLT_MASK),
)
custom_attr(amp_frostbolt_buff_226921, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
