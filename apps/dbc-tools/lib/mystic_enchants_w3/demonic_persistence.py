"""
Classless enchants W3, Demonic Persistence: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Demonic Persistence). The spells are
`source/world/mystic_enchants_demonic_persistence.py`, the server side
`src/server/game/Entities/Player/EnchantDemonicPersistence.h` and
`src/server/scripts/Custom/custom_enchant_demonic_persistence.cpp`.

Spells 226860-226879 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_DEMONIC_PERSISTENCE = 45
SPELL_DEMONIC_PERSISTENCE_AURA = 226860
ITEM_SCROLL_DEMONIC_PERSISTENCE = 79232

# The player spells the enchant names (first ranks).
HAND_OF_GULDAN = 200820         # Hand of Gul'dan, the Wild Imps' summon
INCINERATE = 29722              # Incinerate
MIND_BLAST = 8092               # Mind Blast

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W3 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DEMONIC_PERSISTENCE, name='Demonic Persistence', item=ITEM_SCROLL_DEMONIC_PERSISTENCE,
        aura=SPELL_DEMONIC_PERSISTENCE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Demonic Persistence placeholder.',
                   all_of(HAND_OF_GULDAN, any_of(INCINERATE, MIND_BLAST))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
