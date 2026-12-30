"""
Classless enchants W11, Hoplite: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Hoplite (warrior with spear and
shield)). The spells are `source/world/mystic_enchants_hoplite.py`, the server side
`src/server/game/Entities/Player/EnchantHoplite.h` and `src/server/scripts/Custom/custom_enchant_hoplite.cpp`.

Spells 228300-228319 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import (
    POLEARM, SHIELD, AddedSpell, Clause, Enchant, all_of, taught_spell,
)

ENCHANT_HOPLITE = 99
SPELL_HOPLITE_AURA = 228300
SPELL_THRUST = 228301  # taught; knowing it allows a shield beside a polearm (EnchantHoplite.h KeepsShield)
SPELL_SHIELD_STRIKE = 228302  # taught
SPELL_PHALANX_STANCE = 228303  # the state's aura
ITEM_SCROLL_HOPLITE = 79312

# The player spells the enchant names (first ranks).
BATTLE_STANCE = 2457  # Battle Stance
SINISTER_STRIKE = 1752
SHIELD_SLAM = 23922
BLOODRAGE = 2687      # the button; its buff is 29131

WARRIOR, ROGUE = 1, 4

# The scripts on Sinister Strike and on Shield Slam, bound to the twins too (a lib test compares them with the bindings
# of the originals). White Walker binds its own to each twin of Sinister Strike.
SINISTER_STRIKE_SCRIPTS = ('spell_rog_sinister_strike_blindside', 'spell_rog_sinister_strike_combat',
                           'spell_custom_master_of_shadows_hit')
SHIELD_SLAM_SCRIPTS = ('spell_warr_shield_slam', 'spell_custom_crimson_champion_spender')

# The numbers ([start] in the mapping where marked).
THRUST_ENERGY = 45
THRUST_WEAPON_PCT = 100             # [start]
SHIELD_STRIKE_RAGE = 20
SHIELD_STRIKE_SHARE_PCT = 30        # [start] of Shield Slam's potency, per combo point
SHIELD_STRIKE_CP_POTENCY = 39.17019     # that share of 130.5673 (a lib test follows a retune of Shield Slam)
BLOODRAGE_CUT_S = 2                 # per combo point

ICON, TEXTURE = 1629, 'Interface\\Icons\\INV_Spear_07'
ICON_THRUST = 1527                  # INV_Spear_06
ICON_SHIELD_STRIKE = 2771           # Ability_Warrior_ShieldBreak
ICON_PHALANX = 1941                 # Ability_Warrior_ShieldGuard

# 1-based, the order of the clauses (EnchantHoplite.h Clauses).
CLAUSE_PHALANX = 1

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOPLITE, name='Hoplite', item=ITEM_SCROLL_HOPLITE,
        aura=SPELL_HOPLITE_AURA, icon=TEXTURE,
        clauses=(
            Clause('You can wear a shield beside a polearm. With both, Battle Stance is a Phalanx Stance, in which you '
                   'can use two new abilities. Thrust costs energy, awards a combo point and counts as Sinister '
                   'Strike. Shield Strike is a finishing move that costs rage and counts as Shield Slam: it also takes '
                   f'{BLOODRAGE_CUT_S} sec off Bloodrage\'s cooldown per combo point.',
                   all_of(BATTLE_STANCE, POLEARM, SHIELD)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_HOPLITE, SPELL_THRUST, ROGUE, original=SINISTER_STRIKE),
    taught_spell(ENCHANT_HOPLITE, SPELL_SHIELD_STRIKE, WARRIOR, original=SHIELD_SLAM),
)
