"""
Classless enchants W9, Blooming Growth: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Blooming Growth (druid epic)).
Ids, numbers and definitions: `lib/mystic_enchants_w9/blooming_growth.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_blooming_growth.cpp`.

- 228020: the hidden aura of the slotted enchant. Its `spell_proc` row is every landed Swiftmend and Regrowth of the
  player; the script tells them apart and keeps Regrowth's critical strikes.
- 228021 Blooming Growth: the next Regrowth's direct heal is a critical strike, one charge. Its row spends the charge in
  the CAST phase: after the direct heal's critical strike was rolled, before the heal over time takes its own chance.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School, SpellModOp
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import blooming_growth as P

FAMILY_DRUID = 7
REGROWTH_D0 = 0x40                  # SpellClassMask_1: Regrowth's ranks only
SWIFTMEND_D1 = 0x2                  # SpellClassMask_2: Swiftmend 18562 only (source/classes/druid/_masks.py)
PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_SPELL_TYPE_ALL = 7
PROC_SPELL_PHASE_CAST, PROC_SPELL_PHASE_HIT = 1, 2
PROC_ATTR_REQ_SPELLMOD = 8

blooming_growth_228020 = kit.enchant_aura(
    P.SPELL_BLOOMING_GROWTH_AURA, 'Blooming Growth', f'{P.SWIFTMEND_TEXT} {P.SPREAD_TEXT}', icon=P.ICON,
    school=School.NATURE,
    notes='Classless enchants W9, Blooming Growth: the slotted enchant aura (hidden, never saved). Procs on the hit '
          'of a Swiftmend (clause 1) and of a Regrowth that critically struck (clause 2); '
          'spell_custom_blooming_growth. Its removal takes 228021 away.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, ProcChance=100,
)
# Hit mask 0 (normal and critical): Swiftmend counts either way. Triggered casts never proc, and the copies of
# Regrowth's heal over time (this enchant's, Nature's Bounty's) are no casts at all.
procs_on(blooming_growth_228020, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=FAMILY_DRUID,
         family_mask=(REGROWTH_D0, SWIFTMEND_D1, 0), spell_phase_mask=PROC_SPELL_PHASE_HIT, chance=100)
scripted_by(blooming_growth_228020, 'spell_custom_blooming_growth')

_CRIT_TEXT = 'The direct heal of your next Regrowth is a critical strike.'
blooming_growth_crit_228021 = spell(
    id=P.SPELL_BLOOMING_GROWTH_CRIT, name='Blooming Growth', school=School.NATURE, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.CRIT_DURATION_S * 1000,
    effects=[kit.self_aura(AuraType.ADD_FLAT_MODIFIER, P.REGROWTH_CRIT_PCT,
                           misc_value=int(SpellModOp.CRITICAL_CHANCE))],
    spell_icon_id=P.ICON,
    notes='Classless enchants W9, Blooming Growth: granted by Swiftmend. SPELLMOD_CRITICAL_CHANCE flat +100 on '
          'Regrowth (family 7, EffectSpellClassMaskA_1 0x40), one charge, refreshed by the next Swiftmend. A '
          'refused or cancelled cast keeps it. Goes with the enchant aura.',
    raw_overrides=kit_raw(_CRIT_TEXT, _CRIT_TEXT, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, ProcCharges=1, SpellClassSet=FAMILY_DRUID,
                          EffectSpellClassMaskA_1=REGROWTH_D0),
)
custom_attr(blooming_growth_crit_228021, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
procs_on(blooming_growth_crit_228021, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS, family_name=FAMILY_DRUID,
         family_mask=(REGROWTH_D0, 0, 0), spell_type_mask=PROC_SPELL_TYPE_ALL, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         attributes_mask=PROC_ATTR_REQ_SPELLMOD, chance=100, charges=1)
