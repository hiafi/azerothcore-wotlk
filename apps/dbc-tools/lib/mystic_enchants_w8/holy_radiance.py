"""
Classless enchants W8, Holy Radiance (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Holy Radiance (priest epic)).
The spells are `source/world/mystic_enchants_holy_radiance.py`, the server side
`src/server/game/Entities/Player/EnchantHolyRadiance.h` and
`src/server/scripts/Custom/custom_enchant_holy_radiance.cpp`.

Spells 227880-227899 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_HOLY_RADIANCE = 84
SPELL_HOLY_RADIANCE_AURA = 227880    # EFFECT_0 Greater Heal's percent, EFFECT_1 Flash Heal's
SPELL_HOLY_RADIANCE_HEAL = 227881    # names the heal in the combat log, never cast
SPELL_HOLY_RADIANCE_COST = 227882    # clause 2's own aura: Renew costs less
ITEM_SCROLL_HOLY_RADIANCE = 79297

# The player spells the enchant names (first ranks).
RENEW = 139  # Renew
GREATER_HEAL = 2060  # Greater Heal
FLASH_HEAL = 2061  # Flash Heal
PENANCE = 47540  # Penance, the talent's button

# The numbers (TANK-HEALER-MAPPING section 5; [start] where marked).
GREATER_HEAL_PCT = 15               # [start] of the heal, to every other ally with your Renew
FLASH_HEAL_PCT = 10                 # [start]
RENEW_COST_CUT_PCT = 30
RANGE_YARDS = 40                    # default: Renew's own range

ICON, TEXTURE = 321, 'Interface\\Icons\\Spell_Holy_Renew'


def spread_text(greater_heal: object, flash_heal: object) -> str:
    return (f'Greater Heal also heals every other ally with your Renew within {RANGE_YARDS} yards for {greater_heal}% '
            f'of the amount healed, and Flash Heal for {flash_heal}%.')


COST_TEXT = f'Renew costs {RENEW_COST_CUT_PCT}% less mana.'
PENANCE_TEXT = ('The first heal of each Penance on an ally with your Renew consumes the Renew and instantly heals for '
                'the healing it had left.')

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOLY_RADIANCE, name='Holy Radiance', item=ITEM_SCROLL_HOLY_RADIANCE,
        aura=SPELL_HOLY_RADIANCE_AURA, icon=TEXTURE,
        clauses=(
            Clause(spread_text(GREATER_HEAL_PCT, FLASH_HEAL_PCT), all_of(RENEW, any_of(GREATER_HEAL, FLASH_HEAL))),
            Clause(COST_TEXT, all_of(RENEW), aura=SPELL_HOLY_RADIANCE_COST),
            Clause(PENANCE_TEXT, all_of(PENANCE, RENEW)),
        ),
    ),
)

# The spells the enchant adds: none.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
