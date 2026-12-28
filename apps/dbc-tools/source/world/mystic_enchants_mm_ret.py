"""
Classless enchants W5, Marked for Judgement (epic, Marksmanship x Retribution): the spells
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Marksmanship x Retribution). Ids,
numbers and definitions: `lib/mystic_enchants_w5/mm_ret.py`. Shared pieces: `lib/mystic_enchants_kit.py`. Scripts:
`src/server/scripts/Custom/custom_enchant_mm_ret.cpp`.

- 227330: the hidden aura of the slotted enchant. Nothing to clean up on unslot: the enchant stores nothing; the seal
  and mark stacks it gives are the paladin's and hunter's own state and expire with the seal and the mark.
- No binding on a stock spell: clause 1 is one call from `spell_hun_aimed_shot_mm` after its mark spend, clause 2 a
  PlayerScript cast hook for Judgement 201060 (and its twins through MysticEnchants::OriginalOf). Both are gated by
  MysticEnchants::IsClauseActive.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import School
from lib.mystic_enchants_w5 import mm_ret as P

mm_ret_227330 = kit.enchant_aura(
    P.SPELL_MM_RET_AURA, 'Marked for Judgement',
    'When Aimed Shot spends your Marksmanship marks on its target, you gain 1 stack of your active seal for every '
    f'{P.MARK_STACKS_PER_SEAL_STACK} mark stacks it spends. Judgement is a favored action for every Marksmanship '
    f'mark: on a target with your mark, it adds {P.JUDGEMENT_MARK_GAIN} stacks to each of your marks there.',
    icon=P.ICON, school=School.HOLY,
    notes='Classless enchants W5, Marked for Judgement: the slotted enchant aura (hidden, never saved). No script: '
          'the enchant keeps no state of its own.',
)
