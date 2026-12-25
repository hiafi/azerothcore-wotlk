"""
Classless enchants W1, Fingers of Death: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Fingers of Death). The spells are
`source/world/mystic_enchants_fingers_of_death.py`, the server side
`src/server/game/Entities/Player/EnchantFingersOfDeath.h` and
`src/server/scripts/Custom/custom_enchant_fingers_of_death.cpp`.

Spells 226480-226499 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_FINGERS_OF_DEATH = 15
SPELL_FINGERS_OF_DEATH_AURA = 226480        # the slotted enchant; its removal takes the two buffs away
SPELL_FINGERS_OF_DEATH_CHARGES = 226481     # the visible charges (stacks)
SPELL_SHADOW_LANCE = 226482                 # what an Ice Lance launches for a charge
SPELL_HUNGERING_TOUCH = 226483              # the visible Vampiric Touch bonus (stacks)
ITEM_SCROLL_FINGERS_OF_DEATH = 79213

# The player spells the enchant names (first ranks).
ICE_LANCE = 30455               # Ice Lance
FINGERS_OF_FROST = 44543        # Fingers of Frost, the talent (Frost row 2)
VAMPIRIC_TOUCH = 34914          # Vampiric Touch

# Stock spells the scripts hook.
FINGERS_OF_FROST_CHARGES = 74396        # the charges, however they are gained
FINGERS_OF_FROST_AURASTATE = 44544      # the talent's proc; it refreshes 74396 without any aura hook

GRANTED_CHARGES = 2
CHARGE_DURATION_S = 15
SHADOW_LANCE_POTENCY = 50.0     # [start]
TOUCH_BONUS_PCT = 25            # [start] per stack
TOUCH_MAX_STACKS = 2
TOUCH_DURATION_S = 30

ICON_CHARGES = 55               # Spell_Shadow_ChillTouch
ICON_SHADOW_LANCE = 213         # Shadow Lance 71405's
ICON_TOUCH = 2213               # Vampiric Touch's
TEXTURE = 'Interface\\Icons\\Spell_Shadow_ChillTouch'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FINGERS_OF_DEATH, name='Fingers of Death', item=ITEM_SCROLL_FINGERS_OF_DEATH,
        aura=SPELL_FINGERS_OF_DEATH_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Gaining Fingers of Frost also grants {GRANTED_CHARGES} charges of Fingers of Death for '
                   f'{CHARGE_DURATION_S} sec. Each Ice Lance spends one to launch a Shadow Lance at its target, '
                   'dealing Shadow damage. Your Fingers of Frost charges are not changed by it.',
                   all_of(FINGERS_OF_FROST, ICE_LANCE)),
            Clause(f'Each Shadow Lance also makes your next Vampiric Touch deal {TOUCH_BONUS_PCT}% more damage, '
                   f'stacking up to {TOUCH_MAX_STACKS} times.', all_of(VAMPIRIC_TOUCH, FINGERS_OF_FROST, ICE_LANCE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
