"""
Classless enchants W5, Flashpoint Operative: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 5, Flashpoint Operative). The
spells are `source/world/mystic_enchants_flashpoint_operative.py`, the server side
`src/server/game/Entities/Player/EnchantFlashpointOperative.h` and
`src/server/scripts/Custom/custom_enchant_flashpoint_operative.cpp`.

Spells 227230-227249 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_FLASHPOINT_OPERATIVE = 59
SPELL_FLASHPOINT_OPERATIVE_AURA = 227230    # the slotted enchant
SPELL_BURST_SHOT = 227231                   # clause 1: the Fire shot an Explosive Shot or Aimed Shot cast fires
SPELL_POWDER_BURN = 227232                  # clause 2: the stacks, one per Burst Shot hit
SPELL_FLASHPOINT_HUNTER = 227233            # clause 2: the buff, its hunter half (family 9, the visible aura)
SPELL_FLASHPOINT_MAGE = 227234              # clause 2: the buff, its Living Bomb half (family 3, hidden)
ITEM_SCROLL_FLASHPOINT_OPERATIVE = 79257

# The player spells the enchant names (first ranks; one rank each in this fork).
EXPLOSIVE_SHOT = 53301    # Explosive Shot
AIMED_SHOT = 19434        # Aimed Shot
PYROBLAST = 11366         # Pyroblast (the Powder Burn spend)

# The numbers (MELEE-MAPPING section 4 batch 5 and decision 2; [start] where marked).
BURST_SHOT_WEAPON_PCT = 50                  # [start] ranged weapon damage as Fire
POWDER_BURN_MAX_STACKS = 5                  # [start]
POWDER_BURN_DURATION_S = 20                 # [start]
POWDER_BURN_PYROBLAST_PCT = 10              # [start] more Pyroblast damage per stack spent
FLASHPOINT_DAMAGE_PCT = 10                  # [start]
FLASHPOINT_CRIT_PCT = 5                     # [start]
FLASHPOINT_DURATION_S = 10                  # [start]
SPELL_LEVEL = 20                            # Aimed Shot's

# SpellIcon.dbc ids and texture paths (stock icons).
ICON_ENCHANT, TEXTURE = 3262, 'Interface\\Icons\\Ability_Mage_FireStarter'
ICON_BURST_SHOT = 105                       # Ability_SearingArrow
ICON_POWDER_BURN = 351                      # INV_Misc_Ammo_Gunpowder_02
ICON_FLASHPOINT = 1506                      # INV_Ammo_FireTar

BURST_SHOT_TEXT = (
    'Your Explosive Shot and Aimed Shot also fire a Burst Shot at the target, dealing '
    f'{BURST_SHOT_WEAPON_PCT}% ranged weapon damage as Fire. Burst Shot is a hunter shot, so your shot talents such '
    'as Mortal Shots apply to it. Needs a bow, gun or crossbow.'
)
POWDER_BURN_TEXT = (
    f'Burst Shot hits grant Powder Burn for {POWDER_BURN_DURATION_S} sec, stacking up to {POWDER_BURN_MAX_STACKS} '
    f'times: each stack increases the damage of your next Pyroblast by {POWDER_BURN_PYROBLAST_PCT}%. The Pyroblast '
    f'that spends them grants Flashpoint Operative for {FLASHPOINT_DURATION_S} sec: your ranged hunter abilities and '
    f'Living Bomb deal {FLASHPOINT_DAMAGE_PCT}% more damage and have {FLASHPOINT_CRIT_PCT}% more critical strike '
    'chance.'
)

# The key ability goes first in `all_of`. Each clause works alone: Burst Shot needs only one of its two triggers (the
# spec's "Needs"); Powder Burn needs a trigger for its Burst Shots and Pyroblast for the spend.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_FLASHPOINT_OPERATIVE, name='Flashpoint Operative', item=ITEM_SCROLL_FLASHPOINT_OPERATIVE,
        aura=SPELL_FLASHPOINT_OPERATIVE_AURA, icon=TEXTURE,
        clauses=(
            Clause(BURST_SHOT_TEXT, all_of(any_of(EXPLOSIVE_SHOT, AIMED_SHOT))),
            Clause(POWDER_BURN_TEXT, all_of(any_of(EXPLOSIVE_SHOT, AIMED_SHOT), PYROBLAST)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another (Burst Shot counts as nothing).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
