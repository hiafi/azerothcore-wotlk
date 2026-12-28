"""
Classless enchants W6, Molten Earth (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Molten Earth (epic)). The spells are
`source/world/mystic_enchants_molten_earth.py`, the server side `src/server/game/Entities/Player/EnchantMoltenEarth.h`
and `src/server/scripts/Custom/custom_enchant_molten_earth.cpp`.

Spells 227510-227529 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_MOLTEN_EARTH = 73
SPELL_MOLTEN_EARTH_AURA = 227510    # its spell_proc row: Fire spell crits (Super Hot)
SPELL_MOLTEN_EARTH_PATCH = 227511   # the burning patch a Lava Lash leaves
SPELL_SUPER_HOT = 227512            # EFFECT_0: the percent the next Lava Lash gains
SPELL_SUPER_HEATED = 227513         # visible: the mage Fire spells (family 3), one charge
SPELL_SUPER_HEATED_SHAMAN = 227514  # hidden companion: the shaman Fire spells (family 11), one charge
ITEM_SCROLL_MOLTEN_EARTH = 79271

# The player spells the enchant names (first ranks).
LAVA_LASH = 60103           # Lava Lash (Ice Lash 226361 and Lava Sweep 227471 count as it)
FLAME_SHOCK = 8050
LAVA_BURST = 51505
FIRE_NOVA = 1535
FIREBALL = 133
FIRE_BLAST = 2136
SCORCH = 2948
PYROBLAST = 11366
FIRE_SPELLS = (FLAME_SHOCK, LAVA_BURST, FIRE_NOVA, FIREBALL, FIRE_BLAST, SCORCH, PYROBLAST)

# The numbers (MELEE-MAPPING section 5; [start] where marked).
PATCH_AP_POTENCY = 30.0             # [start] now, on melee attack power (decision 2)
PATCH_DOT_AP_POTENCY = 30.0         # [start] over the 4 sec, in all
PATCH_SP_SHARE = 0.25               # decision 2: a quarter of the potency on spell power
PATCH_DURATION_MS = 4000
PATCH_TICK_MS = 1000
PATCH_TICKS = PATCH_DURATION_MS // PATCH_TICK_MS
PATCH_RADIUS_YARDS = 8.0            # default (the spec gives none; Fire Watch's charge and the Hydromancer pool)
SUPER_HOT_PCT = 30                  # [start] the next Lava Lash
SUPER_HEATED_PCT = 30               # [start] the next direct Mage or Shaman Fire spell
BUFF_DURATION_S = 15                # default for both buffs (the spec gives none)
SPELL_LEVEL = 30                    # Lava Lash 60103's: the patch's potency anchor

ICON, TEXTURE = 1137, 'Interface\\Icons\\Spell_Fire_Volcano'
ICON_PATCH = 2129                   # Spell_Fire_MoltenBlood
ICON_SUPER_HOT = 2127               # Spell_Fire_BurningSpeed
ICON_SUPER_HEATED = 2307            # Ability_Mage_MoltenArmor

PATCH_TEXT = (
    'Your Lava Lash leaves a patch of Molten Earth on the ground under the target, dealing Fire damage to enemies '
    f'within {PATCH_RADIUS_YARDS:g} yards and burning enemies standing in it for more Fire damage over '
    f'{PATCH_DURATION_MS // 1000} sec. Your Fire Nova talents affect it. Ice Lash and Lava Sweep count '
    'as Lava Lash.'
)
SUPER_HOT_TEXT = (
    f'Your Fire spell critical strikes grant Super Hot: your next Lava Lash deals {SUPER_HOT_PCT}% more damage. '
    f'Spending Super Hot grants Super Heated: your next direct Mage or Shaman Fire spell deals '
    f'{SUPER_HEATED_PCT}% more damage. Flametongue Attack does not grant Super Hot. Ice Lash and Lava Sweep count as '
    'Lava Lash.'
)

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_MOLTEN_EARTH, name='Molten Earth', item=ITEM_SCROLL_MOLTEN_EARTH,
        aura=SPELL_MOLTEN_EARTH_AURA, icon=TEXTURE,
        clauses=(
            Clause(PATCH_TEXT, all_of(LAVA_LASH)),
            Clause(SUPER_HOT_TEXT, all_of(LAVA_LASH, any_of(*FIRE_SPELLS))),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another (the patch takes Fire Nova's talents
# through its class bit, not through OriginalOf).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
