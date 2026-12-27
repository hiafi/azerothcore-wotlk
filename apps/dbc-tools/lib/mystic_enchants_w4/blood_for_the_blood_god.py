"""
Classless enchants W4, Blood for the Blood God: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 4, Blood for the Blood God). The
spells are `source/world/mystic_enchants_blood_for_the_blood_god.py`, the server side
`src/server/game/Entities/Player/EnchantBloodForTheBloodGod.h` and
`src/server/scripts/Custom/custom_enchant_blood_for_the_blood_god.cpp`.

Spells 227150-227169 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_BLOOD_FOR_THE_BLOOD_GOD = 55
SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA = 227150
ITEM_SCROLL_BLOOD_FOR_THE_BLOOD_GOD = 79253

# The player spells the enchant names (first ranks).
HUNGER_FOR_BLOOD = 51662   # Hunger for Blood
EVISCERATE = 2098          # Eviscerate
ENVENOM = 32645            # Envenom
DEADLY_THROW = 26679       # Deadly Throw

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W4 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_BLOOD_FOR_THE_BLOOD_GOD, name='Blood for the Blood God', item=ITEM_SCROLL_BLOOD_FOR_THE_BLOOD_GOD,
        aura=SPELL_BLOOD_FOR_THE_BLOOD_GOD_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Blood for the Blood God placeholder.',
                   all_of(HUNGER_FOR_BLOOD, any_of(EVISCERATE, ENVENOM, DEADLY_THROW))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
