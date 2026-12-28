"""
Classless enchants W6, Storm Crusader (Retribution x Enhancement) (epic): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md` section 5, Retribution x Enhancement (epic)). The
spells are `source/world/mystic_enchants_ret_enh.py`, the server side `src/server/game/Entities/Player/EnchantRetEnh.h`
and `src/server/scripts/Custom/custom_enchant_ret_enh.cpp`.

Spells 227530-227549 (`reservations.mystic_enchants_2`); only the enchant aura is used.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_RET_ENH = 74
SPELL_RET_ENH_AURA = 227530
ITEM_SCROLL_RET_ENH = 79272

# The player spells the enchant names (first ranks).
STORMSTRIKE = 17364         # Stormstrike
THE_ART_OF_WAR = 53486      # The Art of War, the talent (rank 1)
MAELSTROM_WEAPON = 51528    # Maelstrom Weapon, the talent (rank 1); the buff is 53817
MAELSTROM_WEAPON_BUFF = 53817
SEAL_OF_RIGHTEOUSNESS = 21084
SEAL_OF_COMMAND = 20375
SEAL_OF_VENGEANCE = 31801   # Retribution talent
SEAL_OF_JUSTICE = 20164
SEAL_OF_LIGHT = 20165
SEAL_OF_WISDOM = 20166
SEALS = (SEAL_OF_RIGHTEOUSNESS, SEAL_OF_COMMAND, SEAL_OF_VENGEANCE, SEAL_OF_JUSTICE, SEAL_OF_LIGHT, SEAL_OF_WISDOM)

# The numbers (MELEE-MAPPING section 5).
SEAL_STACKS_PER_STORMSTRIKE = 1
MAELSTROM_PER_ART_OF_WAR = 2

ICON, TEXTURE = 3034, 'Interface\\Icons\\Ability_Paladin_ArtofWar'

SEAL_TEXT = f'Stormstrike adds {SEAL_STACKS_PER_STORMSTRIKE} stack to your active seal.'
ART_OF_WAR_TEXT = f'Each time The Art of War triggers, you gain {MAELSTROM_PER_ART_OF_WAR} stacks of Maelstrom Weapon.'

CLAUSE_SEAL = 1
CLAUSE_ART_OF_WAR = 2

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_RET_ENH, name='Storm Crusader', item=ITEM_SCROLL_RET_ENH,
        aura=SPELL_RET_ENH_AURA, icon=TEXTURE,
        clauses=(
            Clause(SEAL_TEXT, all_of(STORMSTRIKE, any_of(*SEALS))),
            Clause(ART_OF_WAR_TEXT, all_of(THE_ART_OF_WAR, MAELSTROM_WEAPON)),
        ),
    ),
)

# The spells the enchant adds: none (the Stormstrike hook and one call from The Art of War's script).
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
