"""
Classless enchants W1, Molten Lash (the Lava Lash amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Lava Lash)). Ids, numbers and definitions:
`lib/mystic_enchants_w1/amp_lava_lash.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_lava_lash.cpp`.

- 226960: the hidden aura of the slotted enchant. EFFECT_0 is the seconds a crit takes off the cooldown. Its
  `spell_proc` row fires once per melee ability cast (phase CAST, after the cooldown started) that crit; the script
  accepts Lava Lash and Ice Lash (`MysticEnchants::OriginalOf`) and cuts the cast spell's own cooldown, after the GCD
  when one is running (a cooldown change re-sends the cooldown and would wipe the client's GCD sweep).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w1 import amp_lava_lash as P

PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS = 0x10
PROC_SPELL_PHASE_CAST = 0x1
PROC_HIT_CRITICAL = 0x2

amp_lava_lash_226960 = kit.enchant_aura(
    P.SPELL_AMP_LAVA_LASH_AURA, 'Molten Lash', P.MOLTEN_LASH_TEXT.replace(f'{P.COOLDOWN_CUT_S} sec', '$s1 sec'),
    effects=[kit.self_aura(AuraType.DUMMY, P.COOLDOWN_CUT_S)], icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W1, Molten Lash: the slotted enchant aura (hidden, never saved). EFFECT_0 is the seconds '
          'a Lava Lash crit takes off its cooldown.',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, ProcChance=100,
)
# Family 0: Ice Lash is a Shaman spell too, but the script's OriginalOf check is what names them. Triggered casts never
# proc.
procs_on(amp_lava_lash_226960, PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS, spell_phase_mask=PROC_SPELL_PHASE_CAST,
         hit_mask=PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_lava_lash_226960, 'spell_custom_amp_lava_lash_enchant')
