"""
Classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Pyroblast)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_pyroblast.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp`.

- 226990: the hidden aura of the slotted enchant. Its `spell_proc` row is every landed harmful spell hit (family 0,
  phase HIT, normal or crit; after the hit's OnHit scripts, so Hot Streak's Mastery is already in the burn). The script
  takes Pyroblast and any spell that counts as it (`MysticEnchants::OriginalOf`), reads the burn the hit just put on
  its target and puts the same aura on the 2 nearest other enemies within 8 yards that are in combat with the caster
  (AddAura: no cast, no direct hit, no SpellScript, no proc), then sets their per-tick amount to the original's.
  Triggered casts never proc, and a spread is no cast at all, so a spread never spreads.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w2 import amp_pyroblast as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG = 0x10000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2

amp_pyroblast_226990 = kit.enchant_aura(
    P.SPELL_AMP_PYROBLAST_AURA, 'Spreading Flame',
    f'When your Pyroblast hits, its damage over time also spreads to the {P.SPREAD_TARGETS} nearest other enemies '
    f'within {P.SPREAD_RADIUS} yards of the target, at the same strength.',
    icon=P.ICON, school=School.FIRE,
    notes='Classless enchants W2, Spreading Flame: the slotted enchant aura (hidden, never saved). Procs on every '
          'landed harmful spell hit; the script keeps Pyroblast (OriginalOf 11366).',
    ProcTypeMask=PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, ProcChance=100,
)
# Family 0: a spell that counts as Pyroblast may be of any family; the script checks OriginalOf. Triggered casts never
# proc (AttributesMask 0).
procs_on(amp_pyroblast_226990, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_NEG, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL, chance=100)
scripted_by(amp_pyroblast_226990, 'spell_custom_amp_pyroblast_enchant')
