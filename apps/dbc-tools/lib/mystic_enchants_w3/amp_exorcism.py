"""
Classless enchants W3, Purging Fire (the Exorcism amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3c (Exorcism)). The spells are
`source/world/mystic_enchants_amp_exorcism.py`, the server side `src/server/game/Entities/Player/EnchantAmpExorcism.h`
and `src/server/scripts/Custom/custom_enchant_amp_exorcism.cpp`.

Spells 227020-227029 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_EXORCISM = 48
SPELL_AMP_EXORCISM_AURA = 227020
SPELL_AMP_EXORCISM_BUFF = 227021    # visible: the next Exorcism is instant; spent by the next Exorcism cast
ITEM_SCROLL_AMP_EXORCISM = 79246

# The player spells the enchant names (first ranks).
EXORCISM = 879                  # Exorcism
HOLY_FIRE = 14914               # Holy Fire: the grant (not a requirement: the amplifier needs only its spell)

BUFF_DURATION_S = 15            # default: the spec names none (Exorcism's cooldown)

ICON, TEXTURE = 158, 'Interface\\Icons\\Spell_Holy_Excorcism'     # the older Exorcism icon (879 shows 292)

PURGING_FIRE_TEXT = 'Casting Holy Fire makes your next Exorcism instant.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_EXORCISM, name='Purging Fire', item=ITEM_SCROLL_AMP_EXORCISM,
        aura=SPELL_AMP_EXORCISM_AURA, icon=TEXTURE,
        clauses=(
            Clause(PURGING_FIRE_TEXT, all_of(EXORCISM)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
