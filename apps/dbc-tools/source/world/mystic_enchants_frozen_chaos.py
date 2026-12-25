"""
Classless enchants P1, Frozen Chaos: the spells (`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`).
Ids, numbers and definitions: `lib/mystic_enchants_p1/frozen_chaos.py`. Shared pieces: `lib/mystic_enchants_kit.py`.
Scripts: `src/server/scripts/Custom/custom_enchant_frozen_chaos.cpp`.

- 226300: the hidden aura of the slotted enchant. Its `spell_proc` row fires once per cast (phase CAST) when any target
  was crit; the script accepts the four Frost spells by exact id.
- 226301 Frozen Chaos: the visible charges (stacks, up to 4, 20 sec, each new one refreshes all).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import RANGE_SELF, AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_p1 import frozen_chaos as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_CRITICAL = 0x2
SCHOOL_MASK_FROST = 16

frozen_chaos_226300 = kit.enchant_aura(
    P.SPELL_FROZEN_CHAOS_AURA, 'Frozen Chaos', P.FROZEN_CHAOS_TEXT, icon=P.ICON_FROZEN_CHAOS, school=School.FROST,
    notes='Classless enchants P1, Frozen Chaos: the slotted enchant aura (hidden, never saved), which also procs the '
          'charge.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: three Mage spells and a Shaman one. The phase and the crit bit make it once per cast that crit any target;
# the engine drops triggered casts.
procs_on(frozen_chaos_226300, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_FROST,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(frozen_chaos_226300, 'spell_custom_frozen_chaos_enchant')

frozen_chaos_charge_226301 = spell(
    id=P.SPELL_FROZEN_CHAOS_CHARGE, name='Frozen Chaos', school=School.FROST, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=P.CHARGE_DURATION_S * 1000, effects=[kit.self_aura(AuraType.DUMMY, 0)],
    spell_icon_id=P.ICON_FROZEN_CHAOS,
    notes='Classless enchants P1, Frozen Chaos: the charges (stacks). Never saved: the script puts Chaos Bolt\'s '
          'remaining cooldown back when the last one goes, at logout too.',
    raw_overrides=kit_raw('Chaos Bolt ignores its cooldown, spends a charge and starts no cooldown.',
                          'Chaos Bolt ignores its cooldown, spends a charge and starts no cooldown.', instant=True,
                          CumulativeAura=P.MAX_CHARGES, AttributesEx=kit.ATTR1_NO_THREAT,
                          AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS),
)
custom_attr(frozen_chaos_charge_226301, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
scripted_by(frozen_chaos_charge_226301, 'spell_custom_frozen_chaos_charge')

scripted_by(P.CHAOS_BOLT, 'spell_custom_frozen_chaos_bolt')
