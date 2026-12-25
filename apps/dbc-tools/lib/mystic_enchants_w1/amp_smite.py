"""
Classless enchants W1, Stoked Fire (the Smite amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Smite)). The spells are
`source/world/mystic_enchants_amp_smite.py`, the server side `src/server/game/Entities/Player/EnchantAmpSmite.h` and
`src/server/scripts/Custom/custom_enchant_amp_smite.cpp`.

Spells 226970-226979 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_SMITE = 28
SPELL_AMP_SMITE_AURA = 226970       # EFFECT_0: the seconds each Smite takes off Holy Fire's cooldown
ITEM_SCROLL_AMP_SMITE = 79241

# The player spells the enchant names (first ranks).
SMITE = 585                     # Smite
HOLY_FIRE = 14914               # Holy Fire: cut, not required (the amplifier needs only its spell)

COOLDOWN_CUT_S = 1              # [start]

ICON, TEXTURE = 237, 'Interface\\Icons\\Spell_Holy_HolySmite'      # Smite's own icon

STOKED_FIRE_TEXT = f'Each Smite you cast cuts the remaining cooldown of your Holy Fire by {COOLDOWN_CUT_S} sec.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_SMITE, name='Stoked Fire', item=ITEM_SCROLL_AMP_SMITE,
        aura=SPELL_AMP_SMITE_AURA, icon=TEXTURE,
        clauses=(
            Clause(STOKED_FIRE_TEXT, all_of(SMITE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
