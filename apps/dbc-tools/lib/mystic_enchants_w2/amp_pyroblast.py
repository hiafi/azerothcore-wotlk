"""
Classless enchants W2, Spreading Flame (the Pyroblast amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3b (Pyroblast)). The spells are
`source/world/mystic_enchants_amp_pyroblast.py`, the server side `src/server/game/Entities/Player/EnchantAmpPyroblast.h`
and `src/server/scripts/Custom/custom_enchant_amp_pyroblast.cpp`.

Spells 226990-226999 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_PYROBLAST = 37
SPELL_AMP_PYROBLAST_AURA = 226990
ITEM_SCROLL_AMP_PYROBLAST = 79243

# The player spells the enchant names (first ranks).
PYROBLAST = 11366               # Pyroblast

SPREAD_TARGETS = 2              # [start]
SPREAD_RADIUS = 8               # [start] yards around Pyroblast's target

ICON, TEXTURE = 136, 'Interface\\Icons\\Spell_Fire_Flare'   # Pyroblast's own icon is Consumed by Fire's

SPREADING_FLAME_TEXT = (
    f'When your Pyroblast hits, its damage over time also spreads to the {SPREAD_TARGETS} nearest other enemies within '
    f'{SPREAD_RADIUS} yards of the target, at the same strength. The spread burns do not count toward Hot Streak.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_PYROBLAST, name='Spreading Flame', item=ITEM_SCROLL_AMP_PYROBLAST,
        aura=SPELL_AMP_PYROBLAST_AURA, icon=TEXTURE,
        clauses=(
            Clause(SPREADING_FLAME_TEXT, all_of(PYROBLAST)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# None: the spread is Pyroblast's own aura (AddAura), never a helper of Pyroblast.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
