"""
Classless enchants W1, Focused Barrage (the Arcane Missiles amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3 (Arcane Missiles)). The spells are
`source/world/mystic_enchants_amp_arcane_missiles.py`, the server side
`src/server/game/Entities/Player/EnchantAmpArcaneMissiles.h` and
`src/server/scripts/Custom/custom_enchant_amp_arcane_missiles.cpp`.

Spells 226910-226919 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_ARCANE_MISSILES = 22
SPELL_AMP_ARCANE_MISSILES_AURA = 226910
SPELL_AMP_ARCANE_MISSILES_BUFF = 226911     # the visible stacks: crit chance of the channel's later missiles
ITEM_SCROLL_AMP_ARCANE_MISSILES = 79235

# The player spells the enchant names (first ranks).
ARCANE_MISSILES = 5143          # Arcane Missiles, the channel (its missile is 7268)
SHADOW_MISSILES = 226321        # Disciple of Arugal's Arcane Missiles (its missile is 226322)
CHANNELS = (ARCANE_MISSILES, SHADOW_MISSILES)

CRIT_PCT_PER_MISSILE = 10       # [start]
MISSILES_PER_CHANNEL = 5        # 5 s / 1 s, and 2.5 s / 0.5 s under Missile Barrage
MAX_STACKS = MISSILES_PER_CHANNEL - 1   # the last missile has four before it
BUFF_DURATION_S = 6             # outlasts the 5 s channel; the channel's end removes it

ICON, TEXTURE = 225, 'Interface\\Icons\\Spell_Nature_StarFall'     # Arcane Missiles' own icon


def focused_barrage_text(pct: str) -> str:
    return (f'Each missile your Arcane Missiles fires raises the critical strike chance of the later missiles in the '
            f'same channel by {pct}%, up to {MAX_STACKS} times. A new channel starts over. Shadow Missiles counts as '
            'Arcane Missiles.')


ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_ARCANE_MISSILES, name='Focused Barrage', item=ITEM_SCROLL_AMP_ARCANE_MISSILES,
        aura=SPELL_AMP_ARCANE_MISSILES_AURA, icon=TEXTURE,
        clauses=(
            Clause(focused_barrage_text(str(CRIT_PCT_PER_MISSILE)), all_of(ARCANE_MISSILES)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
