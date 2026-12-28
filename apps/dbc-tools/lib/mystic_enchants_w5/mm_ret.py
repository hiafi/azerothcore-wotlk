"""
Classless enchants W5, Marked for Judgement (epic, Marksmanship x Retribution): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Marksmanship x Retribution, and
decision 9 in section 1). The spells are `source/world/mystic_enchants_mm_ret.py`, the server side
`src/server/game/Entities/Player/EnchantMmRet.h` and `src/server/scripts/Custom/custom_enchant_mm_ret.cpp`.

Spells 227330-227349 (`reservations.mystic_enchants_2`).

No new spell besides the enchant aura. Clause 1 is one call from Aimed Shot's mark spend (`spell_hun_aimed_shot_mm`):
1 seal stack per 2 mark stacks spent on the primary target (Ricochet targets do not count), through
`Paladin::AddSealStacks`, so it needs an active seal. Clause 2 is a cast hook: Judgement on a target with your
Marksmanship mark adds 2 stacks to each of your marks on it (`Hunter::AddMarkStacks`), the favored part of a hunter's
favored action (a family 10 cast gets no base stack).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MM_RET = 64
SPELL_MM_RET_AURA = 227330
ITEM_SCROLL_MM_RET = 79262

# The player spells the enchant names (first ranks).
AIMED_SHOT = 19434              # Aimed Shot
JUDGEMENT = 201060              # Judgement (the fork's Judgement, census W4-C 1.2)
SNIPERS_MARK = 201920           # Sniper's Mark (Marksmanship talent)
VIPERS_MARK = 201921            # Viper's Mark (Marksmanship talent)
FALCONS_MARK = 201922           # Falcon's Mark (Marksmanship talent)
SEAL_OF_RIGHTEOUSNESS = 21084
SEAL_OF_COMMAND = 20375
SEAL_OF_VENGEANCE = 31801       # Retribution talent
SEAL_OF_JUSTICE = 20164
SEAL_OF_LIGHT = 20165
SEAL_OF_WISDOM = 20166
SEALS = (SEAL_OF_RIGHTEOUSNESS, SEAL_OF_COMMAND, SEAL_OF_VENGEANCE, SEAL_OF_JUSTICE, SEAL_OF_LIGHT, SEAL_OF_WISDOM)
MARKS = (SNIPERS_MARK, VIPERS_MARK, FALCONS_MARK)

MARK_STACKS_PER_SEAL_STACK = 2  # mark stacks Aimed Shot spends per seal stack gained [start]
JUDGEMENT_MARK_GAIN = 2         # stacks Judgement adds to each of your marks on the target (decision 9)

ICON = 3410                     # Ability_Hunter_MarkedForDeath
TEXTURE = 'Interface\\Icons\\Ability_Hunter_MarkedForDeath'

SEAL_TEXT = ('When Aimed Shot spends your Marksmanship marks on its target, you gain 1 stack of your active seal for '
             f'every {MARK_STACKS_PER_SEAL_STACK} mark stacks it spends.')
JUDGEMENT_TEXT = ('Judgement is a favored action for every Marksmanship mark: on a target with your mark, it adds '
                  f'{JUDGEMENT_MARK_GAIN} stacks to each of your marks there.')

CLAUSE_SEALS = 1
CLAUSE_JUDGEMENT = 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MM_RET, name='Marked for Judgement', item=ITEM_SCROLL_MM_RET,
        aura=SPELL_MM_RET_AURA, icon=TEXTURE,
        clauses=(
            Clause(SEAL_TEXT, all_of(AIMED_SHOT, any_of(*SEALS))),
            Clause(JUDGEMENT_TEXT, all_of(JUDGEMENT, any_of(*MARKS))),
        ),
    ),
)

# The spells the enchant adds: none (a hook in Aimed Shot's script and a cast hook for Judgement).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
