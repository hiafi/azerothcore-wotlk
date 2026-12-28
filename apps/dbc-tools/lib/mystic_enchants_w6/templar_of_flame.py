"""
Classless enchants W6, Templar of Flame: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Templar of Flame). The spells
are `source/world/mystic_enchants_templar_of_flame.py`, the server side
`src/server/game/Entities/Player/EnchantTemplarOfFlame.h` and
`src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp`.

Spells 227350-227369 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_TEMPLAR_OF_FLAME = 65
SPELL_TEMPLAR_OF_FLAME_AURA = 227350
ITEM_SCROLL_TEMPLAR_OF_FLAME = 79263

# The player spells the enchant names (first ranks).
SEAL_OF_RIGHTEOUSNESS = 21084 # Seal of Righteousness
JUDGEMENT = 201060            # Judgement (the fork's Judgement, census W4-C 1.2)
FLAMESTRIKE = 2120            # Flamestrike (Mage; the burn spread)

# The seventh seal type, Paladin::SealType::Fervor (W6 WP1; census-w6/WP1-REPORT.md "Shared pieces"). The C++ names the
# same ids in EnchantTemplarOfFlame.h; the paladin seal tables in PaladinMechanics.cpp and Blade of Justice's echo
# table read them, so every one stays a real spell row.
SPELL_SEAL_OF_FERVOR = 227351                 # taught; counts as Seal of Righteousness (one seal at a time)
SPELL_SEAL_OF_FERVOR_HIT = 227352             # the passive, auto-attack form
SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED = 227353  # the passive, ability form
SPELL_PRIMED_FERVOR = 227354                  # Primed: Fervor
SPELL_UNLEASH_FERVOR = 227355                 # Judgement of Fervor (direct)
SPELL_UNLEASH_FERVOR_AOE = 227356             # Deliverance of Fervor (per target)
SPELL_FERVOR_BURN = 227357                    # the burn, cast with each unleash
SPELL_FERVOR_ECHO = 227358                    # Blade of Justice's echo

# Numbers [start] (MELEE-MAPPING section 4 batch 6); stub values from WP1, WP2 owns them. Potencies follow the stock
# unleash convention (`ap_potency` = `sp_potency`, paladin_seal_spells.py B4.1: "Hybrid potency").
SEAL_COOLDOWN_MS = 30000                      # its own 30 s, kept out of Cooldown Haste (Player.cpp deny list)
PASSIVE_WEAPON_PCT = 20.0                     # Fire weapon damage per melee hit
UNLEASH_POTENCY = 80.0                        # the direct unleash
STOCK_AOE_RATIO = 30.0 / 81.2175              # Deliverance of Righteousness 201075 / Judgement of Righteousness 201069
UNLEASH_AOE_POTENCY = round(UNLEASH_POTENCY * STOCK_AOE_RATIO, 4)
BURN_DURATION_MS = 3000
BURN_AMPLITUDE_MS = 1000
BURN_POTENCY_PER_TICK = 30.0 / 3              # 30% over 3 s
ECHO_WEAPON_PCT = 60.0                        # Righteousness Echo 201401's

TEXTURE_PLACEHOLDER = 'Interface\\Icons\\INV_Misc_QuestionMark'

# Stub (W6 WP1): the clause is a placeholder. The key ability goes first in `all_of`.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TEMPLAR_OF_FLAME, name='Templar of Flame', item=ITEM_SCROLL_TEMPLAR_OF_FLAME,
        aura=SPELL_TEMPLAR_OF_FLAME_AURA, icon=TEXTURE_PLACEHOLDER,
        clauses=(
            Clause('Templar of Flame placeholder.',
                   all_of(SEAL_OF_RIGHTEOUSNESS)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
