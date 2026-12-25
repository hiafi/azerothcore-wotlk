"""
Classless enchants W1, Swarming Wrath (the Wrath amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 6). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_wrath.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_wrath.cpp`.

- 226950: the hidden aura of the slotted enchant. Its `spell_proc` row fires on each Nature direct damage crit at the
  hit; the script keeps Wrath (OriginalOf) and lengthens the caster's Insect Swarm or Plague on the target.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w1 import amp_wrath as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_CRITICAL = 0x2
SCHOOL_MASK_NATURE = 8

amp_wrath_226950 = kit.enchant_aura(
    P.SPELL_AMP_WRATH_AURA, 'Swarming Wrath', P.TEXT, icon=P.ICON, school=School.NATURE,
    notes='Classless enchants W1, Swarming Wrath: the slotted enchant aura (hidden, never saved), which also procs '
          'on a Wrath crit (spell_enchant_amp_wrath_aura).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0 (a twin of Wrath may carry another family): any Nature direct damage crit at the hit, Wrath is a missile.
# The script accepts OriginalOf == Wrath; the engine drops triggered casts.
procs_on(amp_wrath_226950, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, school_mask=SCHOOL_MASK_NATURE,
         spell_type_mask=PROC_SPELL_TYPE_DAMAGE, spell_phase_mask=PROC_SPELL_PHASE_HIT,
         hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_wrath_226950, 'spell_enchant_amp_wrath_aura')
