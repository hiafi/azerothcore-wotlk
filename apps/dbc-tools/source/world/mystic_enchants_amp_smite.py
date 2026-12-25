"""
Classless enchants W1, Stoked Fire (the Smite amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Smite)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_smite.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_smite.cpp`.

- 226970: the hidden aura of the slotted enchant. EFFECT_0 is the seconds each Smite takes off Holy Fire's cooldown.
  Its `spell_proc` row fires once per harmful spell cast (phase CAST: every finished cast, hit or miss); the script
  accepts Smite and any spell that counts as it (`MysticEnchants::OriginalOf`) and cuts Holy Fire 14914's cooldown,
  after the GCD when one is running (a cooldown change re-sends the cooldown and would wipe the client's GCD sweep).
  Kindled Faith's reset comes at the hit, after it; a reset then simply leaves nothing to cut.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w1 import amp_smite as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2

amp_smite_226970 = kit.enchant_aura(
    P.SPELL_AMP_SMITE_AURA, 'Stoked Fire', P.STOKED_FIRE_TEXT.replace(f'{P.COOLDOWN_CUT_S} sec', '$s1 sec'),
    effects=[kit.self_aura(AuraType.DUMMY, P.COOLDOWN_CUT_S)], icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W1, Stoked Fire: the slotted enchant aura (hidden, never saved). EFFECT_0 is the seconds '
          'each Smite takes off Holy Fire\'s cooldown.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: a spell that counts as Smite may be of any family; the script checks OriginalOf. The CAST phase always
# carries the normal-hit bit (crit added), so the mask takes every finished cast. Triggered casts never proc.
procs_on(amp_smite_226970, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_smite_226970, 'spell_custom_amp_smite_enchant')
