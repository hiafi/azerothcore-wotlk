"""
Classless enchants W6, Lava Sweep (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Lava Sweep (epic)). The spells are
`source/world/mystic_enchants_lava_sweep.py`, the server side `src/server/game/Entities/Player/EnchantLavaSweep.h` and
`src/server/scripts/Custom/custom_enchant_lava_sweep.cpp`.

Spells 227470-227489 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, taught_spell

ENCHANT_LAVA_SWEEP = 71
SPELL_LAVA_SWEEP_AURA = 227470      # EFFECT_0 others' percent, EFFECT_1 Flametongue, EFFECT_2 one-hander
SPELL_LAVA_SWEEP = 227471           # taught: counts as Lava Lash, shares its cooldown
ITEM_SCROLL_LAVA_SWEEP = 79269

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103 # Lava Lash
SHAMAN = 7

# The numbers (MELEE-MAPPING section 5; [start] where marked).
MAIN_TARGET_WEAPON_PCT = 200        # [start] main-hand weapon damage as Fire to the target
OTHERS_WEAPON_PCT = 100             # [start] to the other enemies in the cone
FLAMETONGUE_BONUS_PCT = 50          # in place of Flametongue's +40% on Lava Lash
ONE_HANDER_BONUS_PCT = 25
CONE_RADIUS_YARDS = 8.0             # default: a melee cleave's reach
COOLDOWN_MS = 6000                  # Lava Lash's
SPELL_LEVEL = 30                    # Lava Lash's

ICON, TEXTURE = 876, 'Interface\\Icons\\Spell_Fire_LavaSpawn'

LAVA_SWEEP_TEXT = (
    f'Teaches you Lava Sweep: a main-hand strike that deals {MAIN_TARGET_WEAPON_PCT}% weapon damage as Fire to the '
    f'target and {OTHERS_WEAPON_PCT}% to other enemies in a cone in front of you. Deals {FLAMETONGUE_BONUS_PCT}% more '
    f'damage while Flametongue is active and {ONE_HANDER_BONUS_PCT}% more with a one-handed weapon. Works with any '
    'melee weapon and needs no off-hand weapon. Counts as Lava Lash and shares its cooldown.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_LAVA_SWEEP, name='Lava Sweep', item=ITEM_SCROLL_LAVA_SWEEP,
        aura=SPELL_LAVA_SWEEP_AURA, icon=TEXTURE,
        clauses=(
            Clause(LAVA_SWEEP_TEXT, all_of(LAVA_LASH)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_LAVA_SWEEP, SPELL_LAVA_SWEEP, SHAMAN, original=LAVA_LASH),
)
