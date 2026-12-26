"""
Classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name): the spells
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Holy Fire)). Ids, numbers and
definitions: `lib/mystic_enchants_w2/amp_holy_fire.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp`.

- 227000: the hidden aura of the slotted enchant. Its `spell_proc` row is every damage-over-time tick the player deals
  (family 0, ProcFlags DONE_PERIODIC, phase HIT, 5%; Proc Chance scales it as it scales Kindled Faith). A tick's proc
  event carries no Spell, so the script goes by id: Holy Fire, or a spell that counts as it
  (`MysticEnchants::OriginalOf`), resets that spell's own cooldown through Kindled Faith's helper
  (`CooldownMechanics::ResetSpellCooldown`), after the GCD when one is running (as Stoked Fire's cut waits).
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.registry import procs_on, scripted_by
from lib.mystic_enchants_w2 import amp_holy_fire as P

PROC_FLAG_DONE_PERIODIC = 0x40000
PROC_SPELL_TYPE_DAMAGE = 0x1
PROC_SPELL_PHASE_HIT = 0x2
PROC_HIT_NORMAL = 0x1
PROC_HIT_CRITICAL = 0x2

amp_holy_fire_227000 = kit.enchant_aura(
    P.SPELL_AMP_HOLY_FIRE_AURA, 'Sacred Embers',
    'Each damage-over-time tick of your Holy Fire has a $h% chance to reset the cooldown of Holy Fire.',
    effects=[kit.self_aura(AuraType.DUMMY, 0)], icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W2, Sacred Embers: the slotted enchant aura (hidden, never saved). Procs on the '
          'player\'s damage-over-time ticks at 5%; the script keeps Holy Fire (OriginalOf 14914) and resets it.',
    ProcTypeMask=PROC_FLAG_DONE_PERIODIC, ProcChance=P.RESET_CHANCE_PCT,
)
# Family 0: a spell that counts as Holy Fire may be of any family; the script checks OriginalOf. The chance is the
# row's.
procs_on(amp_holy_fire_227000, PROC_FLAG_DONE_PERIODIC, spell_type_mask=PROC_SPELL_TYPE_DAMAGE,
         spell_phase_mask=PROC_SPELL_PHASE_HIT, hit_mask=PROC_HIT_NORMAL | PROC_HIT_CRITICAL,
         chance=P.RESET_CHANCE_PCT)
scripted_by(amp_holy_fire_227000, 'spell_custom_amp_holy_fire_enchant')
