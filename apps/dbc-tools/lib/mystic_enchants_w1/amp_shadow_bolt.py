"""
Classless enchants W1, Relentless Shadow (the Shadow Bolt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 1). The spells are
`source/world/mystic_enchants_amp_shadow_bolt.py`, the server side
`src/server/game/Entities/Player/EnchantAmpShadowBolt.h` and
`src/server/scripts/Custom/custom_enchant_amp_shadow_bolt.cpp`.

Spells 226900-226909 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_SHADOW_BOLT = 21
SPELL_AMP_SHADOW_BOLT_AURA = 226900
SPELL_AMP_SHADOW_BOLT_BUFF = 226901     # the visible stacks: Shadow Bolts in a row on one target
ITEM_SCROLL_AMP_SHADOW_BOLT = 79234

# The player spell the enchant names (one rank in this fork).
SHADOW_BOLT = 686               # Shadow Bolt

# The numbers (AMPLIFIERS.md section 3; [start]).
PCT_PER_STACK = 5
MAX_STACKS = 5                  # 5 x 5% = 25%
BUFF_DURATION_S = 30            # default: the row ends 30 sec after the last Shadow Bolt

# SpellIcon.dbc id and its texture path (Shadow Bolt's own).
ICON, TEXTURE = 213, 'Interface\\Icons\\Spell_Shadow_ShadowBolt'

TEXT = (
    f'Each Shadow Bolt that hits the same target as your last one deals {PCT_PER_STACK}% more damage than the one '
    f'before, up to {PCT_PER_STACK * MAX_STACKS}% more. Hitting another target with Shadow Bolt starts the row over, '
    f'and the row ends {BUFF_DURATION_S} sec after your last Shadow Bolt.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_SHADOW_BOLT, name='Relentless Shadow', item=ITEM_SCROLL_AMP_SHADOW_BOLT,
        aura=SPELL_AMP_SHADOW_BOLT_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(SHADOW_BOLT)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
