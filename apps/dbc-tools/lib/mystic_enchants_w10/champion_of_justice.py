"""
Classless enchants W10, Champion of Justice: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md` section 4, Champion of Justice (Retribution
healer)). The spells are `source/world/mystic_enchants_champion_of_justice.py`, the server side
`src/server/game/Entities/Player/EnchantChampionOfJustice.h` and
`src/server/scripts/Custom/custom_enchant_champion_of_justice.cpp`.

Spells 228220-228239 (`reservations.mystic_enchants_4`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import (
    SPIRIT_FOCUS, AddedSpell, Clause, Enchant, all_of, helper_spell, taught_spell,
)

PALADIN = 2
LINE_PALADIN_RETRIBUTION = 184      # write_class_advancement.SPEC_SKILL_LINES[381]

ENCHANT_CHAMPION_OF_JUSTICE = 95
SPELL_CHAMPION_OF_JUSTICE_AURA = 228220     # the slotted enchant
SPELL_JUSTICE_CONVERSION = 228221           # clause 1's hidden aura: on while the Hero has Spirit Focus
SPELL_CRUSADERS_JUSTICE = 228222            # taught: strikes an enemy or heals an ally
SPELL_CRUSADERS_JUSTICE_STRIKE = 228223     # its strike: counts as Crusader Strike
SPELL_CRUSADERS_JUSTICE_HEAL = 228224       # its heal
SPELL_JUSTICE = 228225                      # the charges Crusader's Justice needs
SPELL_CRUSADERS_BOND = 228226               # the bond: a dummy aura on one ally
SPELL_CRUSADERS_BOND_HEAL = 228227          # names the bond's heal in the combat log, never cast
SPELL_DIVINE_JUSTICE = 228228               # the heal over time of Divine Storm
SPELL_DIVINE_JUSTICE_AMOUNT = 228229        # holds one tick's potency, never cast
ITEM_SCROLL_CHAMPION_OF_JUSTICE = 79308

# The player spells the enchant names (first ranks).
DIVINE_STORM = 53385  # Divine Storm
CRUSADER_STRIKE = 35395  # Crusader Strike

# The numbers (mapping section 4; [start] where marked).
HEALING_OF_AP_PCT = 50              # [start]
DIVINE_JUSTICE_SP_POTENCY = 20.0    # [start] per tick
DIVINE_JUSTICE_TICK_S = 2
DIVINE_JUSTICE_DURATION_S = 6
DIVINE_JUSTICE_ALLIES = 2
DIVINE_JUSTICE_RANGE = 30
MANA_COST_PCT = 5                   # Crusader Strike's
STRIKE_WEAPON_PCT = 60              # [start]
STRIKE_RANGE = 5                    # the script checks real melee range
ALLY_RANGE = 30
ALLY_HEAL_SP_POTENCY = 60.0         # [start]
BOND_HEAL_PCT = 200                 # [start] of the strike's damage
BOND_DURATION_S = 30
BOND_HEAL_RANGE = 60                # default: Beacon of Light's
JUSTICE_MAX = 3
JUSTICE_DURATION_S = 15

ICON, TEXTURE = 3027, 'Interface\\Icons\\Ability_Paladin_DivineStorm'
ICON_CRUSADERS_JUSTICE = 1951       # Spell_Holy_ProclaimChampion
ICON_JUSTICE = 3013                 # Ability_Paladin_JudgementRed
ICON_CRUSADERS_BOND = 1947          # Spell_Holy_ChampionsBond
ICON_DIVINE_JUSTICE = 1946          # Spell_Holy_ChampionsGrace

CONVERSION_TEXT = f'Your healing power is increased by {HEALING_OF_AP_PCT}% of your attack power.'
DIVINE_JUSTICE_TEXT = (
    f'When your Divine Storm hits an enemy, the {DIVINE_JUSTICE_ALLIES} most injured allies within '
    f'{DIVINE_JUSTICE_RANGE} yards of you gain Divine Justice, which heals them every {DIVINE_JUSTICE_TICK_S} sec for '
    f'{DIVINE_JUSTICE_DURATION_S} sec.'
)
CRUSADERS_JUSTICE_TEXT = (
    f'Teaches you Crusader\'s Justice. It strikes an enemy for {STRIKE_WEAPON_PCT}% weapon damage and heals your '
    f'bonded ally for {BOND_HEAL_PCT}% of the damage, or heals an ally and bonds you to them for '
    f'{BOND_DURATION_S} sec. It spends a charge of Justice: each Crusader Strike hit grants one for '
    f'{JUSTICE_DURATION_S} sec, up to {JUSTICE_MAX}.'
)

# 1-based, the order of the clauses (EnchantChampionOfJustice.h Clauses).
CLAUSE_CONVERSION, CLAUSE_DIVINE_JUSTICE, CLAUSE_CRUSADERS_JUSTICE = 1, 2, 3

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_CHAMPION_OF_JUSTICE, name='Champion of Justice', item=ITEM_SCROLL_CHAMPION_OF_JUSTICE,
        aura=SPELL_CHAMPION_OF_JUSTICE_AURA, icon=TEXTURE,
        clauses=(
            Clause(CONVERSION_TEXT, all_of(SPIRIT_FOCUS), aura=SPELL_JUSTICE_CONVERSION),
            Clause(DIVINE_JUSTICE_TEXT, all_of(DIVINE_STORM)),
            Clause(CRUSADERS_JUSTICE_TEXT, all_of(CRUSADER_STRIKE)),
        ),
    ),
)

# The button counts as nothing: only its strike half is a Crusader Strike.
ADDED_SPELLS: tuple[AddedSpell, ...] = (
    taught_spell(ENCHANT_CHAMPION_OF_JUSTICE, SPELL_CRUSADERS_JUSTICE, PALADIN),
    helper_spell(ENCHANT_CHAMPION_OF_JUSTICE, SPELL_CRUSADERS_JUSTICE_STRIKE, original=CRUSADER_STRIKE),
)
