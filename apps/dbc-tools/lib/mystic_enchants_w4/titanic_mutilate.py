"""
Classless enchants W4, Titanic Mutilate (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Titanic Mutilate (epic)). The spells
are `source/world/mystic_enchants_titanic_mutilate.py`, the server side
`src/server/game/Entities/Player/EnchantTitanicMutilate.h` and
`src/server/scripts/Custom/custom_enchant_titanic_mutilate.cpp`.

Spells 227170-227189 (`reservations.mystic_enchants_2`).

Titanic Mutilate is a twin of Mutilate 1329 (it counts as Mutilate) whose one strike 227172 is a twin of Mutilate's
main-hand hand 203827 (it counts as that hand). Both keep Mutilate's family, class bits, cost, combo points and stock
scripts, so Mutilate's talents, its poison bonus and its once-per-cast talents (Seal Fate, Doomblade, Blindside, Cold
Blood) reach it. Its weapons are Sinister Strike's (any melee weapon, two-handers included), and it needs no off-hand
weapon.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, helper_spell, taught_spell

ENCHANT_TITANIC_MUTILATE = 56
SPELL_TITANIC_MUTILATE_AURA = 227170
SPELL_TITANIC_MUTILATE = 227171         # taught: counts as Mutilate 1329
SPELL_TITANIC_MUTILATE_STRIKE = 227172  # its one strike: counts as Mutilate's main-hand hand 203827
ITEM_SCROLL_TITANIC_MUTILATE = 79254

# The player spells the enchant names (first ranks).
MUTILATE = 1329         # Mutilate (the parent)
MUTILATE_MH = 203827    # Mutilate's main-hand hand
ROGUE = 4

# Copied from Mutilate's hands (source/classes/rogue/rogue_assassination.py). test_mystic_enchants_titanic_mutilate.py
# fails if the hands are retuned without this file.
HAND_WEAPON_PCT = 90
HAND_FLAT_POTENCY = 6.1072
HAND_SCALE_PCT = 150            # one strike at 1.5 times a hand [start]
STRIKE_WEAPON_PCT = HAND_WEAPON_PCT * HAND_SCALE_PCT // 100                # 135
STRIKE_FLAT_POTENCY = round(HAND_FLAT_POTENCY * HAND_SCALE_PCT / 100, 4)   # 9.1608
BLEED_BONUS_PCT = 20            # more against a target with any bleed you applied [start]

ICON = 2750                     # Ability_Warrior_TitansGrip
TEXTURE = 'Interface\\Icons\\Ability_Warrior_TitansGrip'

TEXT = ('Teaches you Titanic Mutilate: one strike with your main-hand weapon, any melee weapon including two-handers, '
        f'for 1.5 times the damage of a Mutilate hand, and {BLEED_BONUS_PCT}% more against a target bleeding from '
        'your effects. Counts as Mutilate: the same cost and combo points, its talents and its poison bonus.')

CLAUSE_TITANIC_MUTILATE = 1

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TITANIC_MUTILATE, name='Titanic Mutilate', item=ITEM_SCROLL_TITANIC_MUTILATE,
        aura=SPELL_TITANIC_MUTILATE_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(MUTILATE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_TITANIC_MUTILATE, SPELL_TITANIC_MUTILATE, ROGUE, original=MUTILATE),
    helper_spell(ENCHANT_TITANIC_MUTILATE, SPELL_TITANIC_MUTILATE_STRIKE, MUTILATE_MH),
)
