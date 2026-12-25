"""
Classless enchants W1, Gathering Dread (the Haunt amplifier; working name): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md` section 3, row 5). The spells are
`source/world/mystic_enchants_amp_haunt.py`, the server side `src/server/game/Entities/Player/EnchantAmpHaunt.h` and
`src/server/scripts/Custom/custom_enchant_amp_haunt.cpp`.

Spells 226940-226949 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_AMP_HAUNT = 25
SPELL_AMP_HAUNT_AURA = 226940
SPELL_AMP_HAUNT_STORE = 226941      # hidden, on the caster: the periodic damage dealt to the haunted target
SPELL_AMP_HAUNT_RELEASE = 226942    # the Shadow damage the store releases
ITEM_SCROLL_AMP_HAUNT = 79238

# The player spell the enchant names (one rank in this fork).
HAUNT = 48181                   # Haunt

# The numbers (AMPLIFIERS.md section 3; [start]).
STORE_PCT = 15

# SpellIcon.dbc id and its texture path (Haunt's own).
ICON, TEXTURE = 3172, 'Interface\\Icons\\Ability_Warlock_Haunt'
VISUAL_RELEASE = 8069           # Shadow Word: Death 32379: a shadow burst on the target

TEXT = (
    f'While your Haunt is on a target, {STORE_PCT}% of the periodic damage you deal to it is stored. When that Haunt '
    'expires, is dispelled or is cast again, the stored damage is released as Shadow damage to the target. Nothing '
    'is released if the target dies. The release cannot critically strike, and no damage bonus applies to it again.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_AMP_HAUNT, name='Gathering Dread', item=ITEM_SCROLL_AMP_HAUNT,
        aura=SPELL_AMP_HAUNT_AURA, icon=TEXTURE,
        clauses=(
            Clause(TEXT, all_of(HAUNT)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
