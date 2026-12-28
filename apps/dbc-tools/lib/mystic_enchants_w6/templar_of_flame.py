"""
Classless enchants W6, Templar of Flame: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 4 batch 6, Templar of Flame). The spells
are `source/world/mystic_enchants_templar_of_flame.py`, the server side
`src/server/game/Entities/Player/EnchantTemplarOfFlame.h` and
`src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp`.

Spells 227350-227369 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of, taught_spell

ENCHANT_TEMPLAR_OF_FLAME = 65
SPELL_TEMPLAR_OF_FLAME_AURA = 227350
ITEM_SCROLL_TEMPLAR_OF_FLAME = 79263

# The player spells the enchant names (first ranks).
SEAL_OF_RIGHTEOUSNESS = 21084 # Seal of Righteousness
JUDGEMENT = 201060            # Judgement (the fork's Judgement, census W4-C 1.2)
DELIVERANCE = 201061          # Deliverance (the AoE Judgement; it unleashes a Primed seal too)
FLAMESTRIKE = 2120            # Flamestrike (Mage; the burn spread)
PALADIN = 2
LINE_PALADIN_RETRIBUTION = 184  # write_class_advancement.SPEC_SKILL_LINES[381]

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

# Numbers [start] (MELEE-MAPPING section 4 batch 6). Potencies follow the stock unleash convention (`ap_potency` =
# `sp_potency`, paladin_seal_spells.py B4.1: "Hybrid potency"; decision 2: half and half like the seal unleashes), so
# "80%" is 80 on spell power plus 80 on attack power, next to Judgement of Righteousness's 81.2175 + 81.2175.
SEAL_COOLDOWN_MS = 30000                      # its own 30 s, kept out of Cooldown Haste (Player.cpp deny list)
SEAL_DURATION_MS = 10000                      # the stock seals' 10 s
SEAL_STACKS = 10                              # the stock seals' 10 stacks
PASSIVE_WEAPON_PCT = 20.0                     # [start] Fire weapon damage per melee hit
UNLEASH_POTENCY = 80.0                        # [start] the direct unleash
STOCK_UNLEASH_POTENCY = 81.2175               # Judgement of Righteousness 201069 (a test keeps them equal)
STOCK_UNLEASH_AOE_POTENCY = 30.0              # Deliverance of Righteousness 201075 (a test keeps them equal)
STOCK_AOE_RATIO = STOCK_UNLEASH_AOE_POTENCY / STOCK_UNLEASH_POTENCY   # default 3: Deliverance's share, per target
UNLEASH_AOE_POTENCY = round(UNLEASH_POTENCY * STOCK_AOE_RATIO, 4)
BURN_POTENCY = 30.0                           # [start] over the burn
BURN_DURATION_MS = 3000                       # [start] 3 s
BURN_AMPLITUDE_MS = 1000
BURN_POTENCY_PER_TICK = BURN_POTENCY / (BURN_DURATION_MS // BURN_AMPLITUDE_MS)
ECHO_WEAPON_PCT = 60.0                        # Righteousness Echo 201401's (default 1: a Fire copy)
SPREAD_RADIUS_YARDS = 8                       # the spread: enemies within 8 yd of the target, in any Flamestrike

# SpellIcon.dbc ids and texture paths (stock icons). Never icon 25 (the SoR passive correction) or 186 (Ice Lance x3).
ICON_ENCHANT, TEXTURE = 292, 'Interface\\Icons\\Spell_Holy_Excorcism_02'
ICON_SEAL = 33                                # Spell_Fire_SealOfFire (seal, passives, Primed, echo)
ICON_UNLEASH = 3013                           # Ability_Paladin_JudgementRed
ICON_BURN = 31                                # Spell_Fire_Immolation
VISUAL_SEAL = 7975                            # Seal of Blood 31892's (a red seal; retired here)
VISUAL_BURN = 46                              # Immolate 348's

SEAL_TEXT = (
    f'Teaches you Seal of Fervor, which counts as Seal of Righteousness and takes its place (one seal at a time): '
    f'each melee hit deals {PASSIVE_WEAPON_PCT:g}% weapon damage as Fire, and it builds stacks like any seal. '
    f'Judgement unleashes it for Fire damage plus a burn over {BURN_DURATION_MS // 1000} sec, and Deliverance on '
    f'every enemy it hits, both based on your spell power and attack power. Its own '
    f'{SEAL_COOLDOWN_MS // 1000} sec cooldown; it does not raise your party\'s haste.'
)
SPREAD_TEXT = (
    f'When Seal of Fervor\'s burn lands on an enemy standing in your Flamestrike, it spreads to every enemy within '
    f'{SPREAD_RADIUS_YARDS} yards standing in any Flamestrike.'
)

# The key ability goes first in `all_of`. The seal needs Seal of Righteousness (it counts as it) and a way to unleash
# it; the spread needs the seal and Flamestrike.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_TEMPLAR_OF_FLAME, name='Templar of Flame', item=ITEM_SCROLL_TEMPLAR_OF_FLAME,
        aura=SPELL_TEMPLAR_OF_FLAME_AURA, icon=TEXTURE,
        clauses=(
            Clause(SEAL_TEXT, all_of(SEAL_OF_RIGHTEOUSNESS, any_of(JUDGEMENT, DELIVERANCE))),
            Clause(SPREAD_TEXT, all_of(SEAL_OF_RIGHTEOUSNESS, any_of(JUDGEMENT, DELIVERANCE), FLAMESTRIKE)),
        ),
    ),
)

# The spells the enchant adds: `taught_spell(enchant, spell, class_id, original)` for one the player learns,
# `helper_spell(enchant, spell, original)` for one only cast by scripts or triggers (lib/mystic_enchants_types.py).
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_TEMPLAR_OF_FLAME, SPELL_SEAL_OF_FERVOR, PALADIN, original=SEAL_OF_RIGHTEOUSNESS),
)
