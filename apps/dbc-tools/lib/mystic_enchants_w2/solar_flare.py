"""
Classless enchants W2, Solar Flare (Fire Mage x Balance; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Fire Mage x Balance). The spells are
`source/world/mystic_enchants_solar_flare.py`, the server side `src/server/game/Entities/Player/EnchantSolarFlare.h` and
`src/server/scripts/Custom/custom_enchant_solar_flare.cpp`.

Spells 226700-226719 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_SOLAR_FLARE = 34
SPELL_SOLAR_FLARE_AURA = 226700
ITEM_SCROLL_SOLAR_FLARE = 79224

# The player spells the enchant names (first ranks).
WRATH = 5176                    # Wrath
HOT_STREAK = 44445              # Hot Streak, the talent (Fire row 8)

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W2 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_SOLAR_FLARE, name='Solar Flare', item=ITEM_SCROLL_SOLAR_FLARE,
        aura=SPELL_SOLAR_FLARE_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Solar Flare placeholder.',
                   all_of(WRATH, HOT_STREAK)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
