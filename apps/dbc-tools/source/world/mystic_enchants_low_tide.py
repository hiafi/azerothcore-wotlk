"""
Classless enchants W9, Low Tide: the spells (`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md`
section 5, Low Tide (shaman epic)). Ids, numbers and definitions: `lib/mystic_enchants_w9/low_tide.py`. Shared pieces:
`lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_low_tide.cpp`.

- 228000: the hidden aura of the slotted enchant. Its `spell_proc` row sees the player's Healing Wave and Riptide
  criticals, a hit or a tick; `spell_custom_low_tide` keeps Healing Wave's hits and Riptide's ticks. The critical chance
  itself is C++ (`EnchantLowTide.h` ApplyCritTaken): an aura 308 would raise Holy heals too.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w9 import low_tide as P

FAMILY_SHAMAN = 11
HEALING_WAVE_D0 = 0x40              # Healing Wave and its old ranks, nothing else
RIPTIDE_D2 = 0x10                   # Riptide, nothing else
PROC_FLAG_DONE_MAGIC_POS = 0x4000
PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_FLAGS = PROC_FLAG_DONE_MAGIC_POS | PROC_FLAG_DONE_PERIODIC
PROC_SPELL_TYPE_HEAL = 0x2
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_CRITICAL = 0x2

low_tide_228000 = kit.enchant_aura(
    P.SPELL_LOW_TIDE_AURA, 'Low Tide', f'{P.CRIT_TEXT} {P.SPREAD_TEXT} {P.EXTENSION_TEXT}', icon=P.ICON,
    ProcTypeMask=PROC_FLAGS, ProcChance=100,
    notes='Classless enchants W9, Low Tide: the slotted enchant aura (hidden, never saved). Healing Wave criticals '
          'spread Riptide, Riptide tick criticals lengthen it (spell_custom_low_tide); the critical chance is read by '
          'Unit::SpellTakenCritChance.',
)
# Triggered casts stay out (attributes 0). A tick has no cast, so a spread Riptide's ticks count.
procs_on(low_tide_228000, proc_flags=PROC_FLAGS, family_name=FAMILY_SHAMAN,
         family_mask=(HEALING_WAVE_D0, 0, RIPTIDE_D2), spell_type_mask=PROC_SPELL_TYPE_HEAL,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(low_tide_228000, 'spell_custom_low_tide')
