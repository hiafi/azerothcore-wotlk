"""
Classless enchants W1, Molten Lash (the Lava Lash amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Lava Lash)). The spells are
`source/world/mystic_enchants_amp_lava_lash.py`, the server side `src/server/game/Entities/Player/EnchantAmpLavaLash.h`
and `src/server/scripts/Custom/custom_enchant_amp_lava_lash.cpp`.

Spells 226960-226969 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_LAVA_LASH = 27
SPELL_AMP_LAVA_LASH_AURA = 226960   # EFFECT_0: the seconds a crit takes off the cooldown
ITEM_SCROLL_AMP_LAVA_LASH = 79240

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103               # Lava Lash
ICE_LASH = 226361               # Ice Lash's Lava Lash (counts as Lava Lash, its own cooldown)

COOLDOWN_CUT_S = 2              # [start]

ICON, TEXTURE = 3741, 'Interface\\Icons\\Ability_Shaman_Lavalash'   # Lava Lash's own icon

MOLTEN_LASH_TEXT = (f'Your Lava Lash critical strikes cut its cooldown by {COOLDOWN_CUT_S} sec. Ice Lash counts as '
                    'Lava Lash and cuts its own cooldown.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_LAVA_LASH, name='Molten Lash', item=ITEM_SCROLL_AMP_LAVA_LASH,
        aura=SPELL_AMP_LAVA_LASH_AURA, icon=TEXTURE,
        clauses=(
            Clause(MOLTEN_LASH_TEXT, all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
