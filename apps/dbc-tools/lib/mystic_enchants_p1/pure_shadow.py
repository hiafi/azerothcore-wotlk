"""
Classless enchants P1, Pure Shadow and its three amplifiers: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_pure_shadow.py`, the server side `src/server/game/Entities/Player/EnchantPureShadow.h` and
`src/server/scripts/Custom/custom_enchant_pure_shadow.cpp`.

Spells 226220-226299 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, enchant_on

ENCHANT_PURE_SHADOW = 2
SPELL_PURE_SHADOW_AURA = 226220
ITEM_SCROLL_PURE_SHADOW = 79200

ENCHANT_DEEPENING_SHADOW = 3
SPELL_DEEPENING_SHADOW_AURA = 226240
ITEM_SCROLL_DEEPENING_SHADOW = 79201

ENCHANT_PIERCING_SHADOW = 4
SPELL_PIERCING_SHADOW_AURA = 226260
ITEM_SCROLL_PIERCING_SHADOW = 79202

ENCHANT_QUICKENED_FURY = 5
SPELL_QUICKENED_FURY_AURA = 226280
ITEM_SCROLL_QUICKENED_FURY = 79203

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_PURE_SHADOW, name='Pure Shadow', item=ITEM_SCROLL_PURE_SHADOW,
        aura=SPELL_PURE_SHADOW_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Pure Shadow placeholder.'),
        ),
    ),
    Enchant(
        id=ENCHANT_DEEPENING_SHADOW, name='Deepening Shadow', item=ITEM_SCROLL_DEEPENING_SHADOW,
        aura=SPELL_DEEPENING_SHADOW_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Deepening Shadow placeholder.', all_of(enchant_on(ENCHANT_PURE_SHADOW))),
        ),
    ),
    Enchant(
        id=ENCHANT_PIERCING_SHADOW, name='Piercing Shadow', item=ITEM_SCROLL_PIERCING_SHADOW,
        aura=SPELL_PIERCING_SHADOW_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Piercing Shadow placeholder.', all_of(enchant_on(ENCHANT_PURE_SHADOW))),
        ),
    ),
    Enchant(
        id=ENCHANT_QUICKENED_FURY, name='Quickened Fury', item=ITEM_SCROLL_QUICKENED_FURY,
        aura=SPELL_QUICKENED_FURY_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Quickened Fury placeholder.', all_of(enchant_on(ENCHANT_PURE_SHADOW))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
