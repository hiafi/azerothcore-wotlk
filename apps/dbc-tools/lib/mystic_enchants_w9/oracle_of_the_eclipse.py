"""
Classless enchants W9, Oracle of the Eclipse: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Oracle of the Eclipse (Holy
Paladin x Restoration Shaman)). The spells are `source/world/mystic_enchants_oracle_of_the_eclipse.py`, the server side
`src/server/game/Entities/Player/EnchantOracleOfTheEclipse.h` and
`src/server/scripts/Custom/custom_enchant_oracle_of_the_eclipse.cpp`.

Spells 227920-227939 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ORACLE_OF_THE_ECLIPSE = 86
SPELL_ORACLE_OF_THE_ECLIPSE_AURA = 227920
SPELL_LUNAR_ORACLE = 227921     # entered by Holy Light
SPELL_SOLAR_ORACLE = 227922     # entered by Healing Wave
ITEM_SCROLL_ORACLE_OF_THE_ECLIPSE = 79299

# The player spells the enchant names (first ranks).
HOLY_LIGHT = 635  # Holy Light
HEALING_WAVE = 331  # Healing Wave

SIDE_DURATION_S = 15
SIDE_LIMIT_S = 30               # MysticEnchants::Eclipse::SIDE_LIMIT_MS
TIDAL_WAVES_CHARGES = 3         # [start] Lunar Oracle: the cap of Tidal Waves 202669
TIDAL_WAVES_PCT = 10            # per charge, the buff's own two values (text only)
LIGHTS_GRACE_HOLY_LIGHT_PCT = 15    # [start] Solar Oracle: Light's Grace rank 3, 201226
LIGHTS_GRACE_FLASH_PCT = 30         # [start] Solar Oracle: Light's Grace rank 3, 201223

ICON, TEXTURE = 2856, 'Interface\\Icons\\Ability_Druid_Eclipse'
ICON_LUNAR, ICON_SOLAR = 2856, 3449         # Lunar Eclipse 48518, Solar Eclipse 48517
VISUAL_LUNAR, VISUAL_SOLAR = 11567, 12705   # theirs too

# One clause: each spell starts what the other one spends, so both are needed (spec: "Needs: Holy Light and Healing
# Wave"). The key ability goes first.
ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ORACLE_OF_THE_ECLIPSE, name='Oracle of the Eclipse', item=ITEM_SCROLL_ORACLE_OF_THE_ECLIPSE,
        aura=SPELL_ORACLE_OF_THE_ECLIPSE_AURA, icon=TEXTURE,
        clauses=(
            Clause(f'Casting Holy Light starts Lunar Oracle: you gain {TIDAL_WAVES_CHARGES} charges of Tidal Waves. '
                   f'Each makes Healing Wave cast {TIDAL_WAVES_PCT}% faster and Lesser Healing Wave '
                   f'{TIDAL_WAVES_PCT}% more likely to critically hit. Casting Healing Wave starts Solar Oracle: you '
                   f"gain Light's Grace. Your next Holy Light heals for {LIGHTS_GRACE_HOLY_LIGHT_PCT}% more and your "
                   f'next Flash of Light for {LIGHTS_GRACE_FLASH_PCT}% more. Each Oracle lasts {SIDE_DURATION_S} sec '
                   f'and can start once every {SIDE_LIMIT_S} sec. While one is active, casting the other spell does '
                   'not start its Oracle.',
                   all_of(HOLY_LIGHT, HEALING_WAVE)),
        ),
    ),
)

# Nothing is taught, and no helper counts as another spell.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
