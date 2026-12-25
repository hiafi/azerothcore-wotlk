"""
Classless enchants P1, Ice Lash: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_ice_lash.py`, the server side `src/server/game/Entities/Player/EnchantIceLash.h` and
`src/server/scripts/Custom/custom_enchant_ice_lash.cpp`.

Spells 226360-226379 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import OFFHAND_WEAPON, AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_ICE_LASH = 9
SPELL_ICE_LASH_AURA = 226360        # EFFECT_0: the percent Ice Lash gains while Frostbrand is active
SPELL_ICE_LASH = 226361
ITEM_SCROLL_ICE_LASH = 79207

LAVA_LASH = 60103
SHAMAN = 7
# What can give a Fingers of Frost charge: the talent, Frozen Orb, and Summon Water Elemental.
FINGERS_OF_FROST_TALENT = 44543
FROZEN_ORB = 200007
SUMMON_WATER_ELEMENTAL = 31687

WEAPON_POTENCY = 150                # [start]: percent of off-hand weapon damage
FROSTBRAND_BONUS_PCT = 40           # Lava Lash's Flametongue bonus

ICON, TEXTURE = 172, 'Interface\\Icons\\Spell_Ice_MagicDamage'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ICE_LASH, name='Ice Lash', item=ITEM_SCROLL_ICE_LASH,
        aura=SPELL_ICE_LASH_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Teaches you Ice Lash: an instant off-hand strike for {WEAPON_POTENCY}% weapon damage as Frost '
                   f'damage. Deals {FROSTBRAND_BONUS_PCT}% more damage while Frostbrand is active. Counts as Lava '
                   'Lash, with its own cooldown.', all_of(OFFHAND_WEAPON)),
            Clause('Ice Lash used while you have a Fingers of Frost charge always critically strikes and refills '
                   'Fingers of Frost to 2 charges, spending none.',
                   all_of(OFFHAND_WEAPON, any_of(FINGERS_OF_FROST_TALENT, FROZEN_ORB, SUMMON_WATER_ELEMENTAL))),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_ICE_LASH, SPELL_ICE_LASH, SHAMAN, original=LAVA_LASH),
)
