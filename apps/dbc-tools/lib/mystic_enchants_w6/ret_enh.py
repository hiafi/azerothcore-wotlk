"""
Classless enchants W6, Storm Crusader (Retribution x Enhancement) (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Retribution x Enhancement (epic)). The
spells are `source/world/mystic_enchants_ret_enh.py`, the server side `src/server/game/Entities/Player/EnchantRetEnh.h`
and `src/server/scripts/Custom/custom_enchant_ret_enh.cpp`.

Spells 227530-227549 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_RET_ENH = 74
SPELL_RET_ENH_AURA = 227530
ITEM_SCROLL_RET_ENH = 79272

# The player spells the enchant names (first ranks).
STORMSTRIKE = 17364      # Stormstrike
THE_ART_OF_WAR = 53486   # The Art of War, the talent (rank 1)
MAELSTROM_WEAPON = 51528 # Maelstrom Weapon, the talent (rank 1)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_RET_ENH, name='Storm Crusader', item=ITEM_SCROLL_RET_ENH,
        aura=SPELL_RET_ENH_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Storm Crusader placeholder.',
                   all_of(STORMSTRIKE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
