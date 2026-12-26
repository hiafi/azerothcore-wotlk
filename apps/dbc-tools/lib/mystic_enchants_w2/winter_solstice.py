"""
Classless enchants W2, Winter Solstice: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Winter Solstice). The spells are
`source/world/mystic_enchants_winter_solstice.py`, the server side
`src/server/game/Entities/Player/EnchantWinterSolstice.h` and
`src/server/scripts/Custom/custom_enchant_winter_solstice.cpp`.

Spells 226640-226659 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_WINTER_SOLSTICE = 31
SPELL_WINTER_SOLSTICE_AURA = 226640     # the slotted enchant; its proc row sees every direct spell hit
SPELL_WINTER_SKY = 226641               # the visible stacks: Frostbolt and Ice Lance hits, up to 5
SPELL_COMET = 226642                    # what a Starsurge hit calls down for the stacks it spends
ITEM_SCROLL_WINTER_SOLSTICE = 79221

# The player spells the enchant names (first ranks).
STARSURGE = 200333              # Starsurge (Astral Plasma counts as it, through OriginalOf)
FROSTBOLT = 116                 # Frostbolt
ICE_LANCE = 30455               # Ice Lance
FINGERS_OF_FROST = 44543        # Fingers of Frost, the talent (Frost row 2)

# Stock spells the scripts use.
FINGERS_OF_FROST_CHARGES = 74396    # the charges; a cast of it is a Fingers of Frost gain (Fingers of Death reacts)

MAX_STACKS = 5                  # [start]
STACK_DURATION_S = 15           # [start]
COMET_POTENCY_PER_STACK = 30.0  # [start] to the target
SPLASH_POTENCY_PER_STACK = 15.0     # half of it, to the other enemies near the target
SPLASH_RADIUS = 8
STACKS_PER_CHARGE = 2
MAX_FINGERS_CHARGES = 2         # Fingers of Frost's own cap

ICON_WINTER_SKY = 2131          # Spell_Frost_ArcticWinds
ICON_COMET = 2854               # Ability_Druid_Starfall (Starfall 48505's)
TEXTURE = 'Interface\\Icons\\Ability_Druid_Starfall'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_WINTER_SOLSTICE, name='Winter Solstice', item=ITEM_SCROLL_WINTER_SOLSTICE,
        aura=SPELL_WINTER_SOLSTICE_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Frostbolt and Ice Lance hits grant Winter Sky for {STACK_DURATION_S} sec, stacking up to '
                   f'{MAX_STACKS} times. Starsurge consumes every stack when it hits to call down a Comet, dealing '
                   'Frost and Arcane damage per stack to the target and half as much to other enemies within '
                   f'{SPLASH_RADIUS} yards.', all_of(STARSURGE, any_of(FROSTBOLT, ICE_LANCE))),
            Clause(f'The Comet also grants a charge of Fingers of Frost for every {STACKS_PER_CHARGE} stacks it '
                   f'consumes, up to {MAX_FINGERS_CHARGES} charges.',
                   all_of(FINGERS_OF_FROST, STARSURGE, any_of(FROSTBOLT, ICE_LANCE))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
# The Comet is not one: registered with an original it would count as that spell for every OriginalOf site.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
