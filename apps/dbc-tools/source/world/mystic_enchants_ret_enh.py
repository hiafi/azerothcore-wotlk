"""
Classless enchants W6, Storm Crusader (Retribution x Enhancement) (epic): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Retribution x Enhancement (epic)). Ids,
numbers and definitions: `lib/mystic_enchants_w6/ret_enh.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_ret_enh.cpp`.

- 227530: the hidden aura of the slotted enchant. Nothing to clean up on unslot: the seal stacks and Maelstrom Weapon
  stacks it gives are the paladin's and shaman's own state and expire with the seal and the buff.
- No binding on a stock spell: clause 1 is a listener of the shared Stormstrike hook (MysticEnchants::Stormstrike),
  clause 2 one call from spell_pal_art_of_war's AfterProc. Both are gated by MysticEnchants::IsClauseActive.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.mystic_enchants_w6 import ret_enh as P

ret_enh_227530 = kit.enchant_aura(
    P.SPELL_RET_ENH_AURA, 'Storm Crusader', f'{P.SEAL_TEXT} {P.ART_OF_WAR_TEXT}',
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W6, Storm Crusader: the slotted enchant aura (hidden, never saved). No script: the '
          'enchant keeps no state of its own.',
)
