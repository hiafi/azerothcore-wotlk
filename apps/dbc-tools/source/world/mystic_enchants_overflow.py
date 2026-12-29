"""
Classless enchants W9, Overflow: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md`
section 4, Overflow (Restoration Druid x Restoration Shaman)). Ids, numbers and definitions:
`lib/mystic_enchants_w9/overflow.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_overflow.cpp`.

- 227980: the hidden aura of the slotted enchant. Its proc row is one event per finished Healing Touch cast.
- 227981 Flowing: the casts counted so far. The third cast removes it and gives Overflow.
- 227982 Overflow: Chain Heal heals 50% more, one charge. Its own proc row spends it (the shape of Rainfall 202668);
  Nature's Grace and the Living Seeds are a second script on Chain Heal.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import overflow as P

FAMILY_DRUID, FAMILY_SHAMAN = 7, 11
HEALING_TOUCH_MASK = 0x20           # SpellClassMask_1: Healing Touch ranks only
CHAIN_HEAL_MASK = 0x100             # SpellClassMask_1: Chain Heal ranks only, not the Undulating Currents chain 202663
PROC_FLAG_DONE_MAGIC_POS = 0x4000
PROC_SPELL_TYPE_ALL = 7
PROC_SPELL_PHASE_CAST = 1
PROC_ATTR_REQ_SPELLMOD = 0x8        # only a cast that used the bonus spends it

overflow_227980 = kit.enchant_aura(
    P.SPELL_OVERFLOW_AURA, 'Overflow', P.overflow_text(f'${P.SPELL_OVERFLOW_BUFF}s1'), icon=P.ICON,
    school=School.NATURE, ProcTypeMask=PROC_FLAG_DONE_MAGIC_POS, ProcChance=100,
    notes='Classless enchants W9, Overflow: the slotted enchant aura (hidden, never saved). It counts Healing Touch '
          'casts (spell_custom_overflow).',
)
procs_on(overflow_227980, PROC_FLAG_DONE_MAGIC_POS, family_name=FAMILY_DRUID, family_mask=(HEALING_TOUCH_MASK, 0, 0),
         spell_type_mask=PROC_SPELL_TYPE_ALL, spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=100)
scripted_by(overflow_227980, 'spell_custom_overflow')

flowing_227981 = spell(
    id=P.SPELL_FLOWING, name='Flowing', school=School.NATURE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_SELF, duration_ms=P.FLOWING_S * 1000,
    effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=P.ICON_FLOWING,
    notes='Classless enchants W9, Overflow: one stack per Healing Touch cast. The third cast removes it and casts '
          '227982 (MysticEnchants::Overflow::CountHealingTouch), so at most two stacks show.',
    raw_overrides=kit_raw(
        'Your third Healing Touch turns Flowing into Overflow.',
        'Your third Healing Touch turns this into Overflow, which strengthens your next Chain Heal.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, CumulativeAura=P.CASTS_PER_OVERFLOW),
)
custom_attr(flowing_227981, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)

overflow_buff_227982 = spell(
    id=P.SPELL_OVERFLOW_BUFF, name='Overflow', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=kit.RANGE_SELF,
    duration_ms=P.OVERFLOW_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_PCT_MODIFIER, P.CHAIN_HEAL_PCT, misc_value=int(SpellModOp.DAMAGE))],
    spell_icon_id=P.ICON_OVERFLOW_BUFF,
    notes='Classless enchants W9, Overflow: SPELLMOD_DAMAGE +50% on Chain Heal (family 11, d0 0x100), read at launch '
          'for every jump. One charge, spent once per cast by the row below, after the launch and before the hits: '
          'spell_custom_overflow_chain_heal notes it in OnCast. The aura has no class bits of its own.',
    raw_overrides=kit_raw(
        'Your next Chain Heal heals $s1% more.', 'Your next Chain Heal heals $s1% more.', instant=True,
        AttributesEx=kit.ATTR1_NO_THREAT, SpellClassSet=FAMILY_SHAMAN, EffectSpellClassMaskA_1=CHAIN_HEAL_MASK,
        ProcCharges=1, ProcChance=100),
)
custom_attr(overflow_buff_227982, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
procs_on(overflow_buff_227982, PROC_FLAG_DONE_MAGIC_POS, family_name=FAMILY_SHAMAN,
         family_mask=(CHAIN_HEAL_MASK, 0, 0), spell_type_mask=PROC_SPELL_TYPE_ALL,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, attributes_mask=PROC_ATTR_REQ_SPELLMOD, chance=100, charges=1)

scripted_by(P.CHAIN_HEAL, 'spell_custom_overflow_chain_heal')
