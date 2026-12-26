"""
Classless enchants W3, Surging Echoes (Smite Priest x Elemental; the stem keeps the working name Echoing Light, which
is also a live Ret paladin spell, 201408): ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 5, Smite Priest x Elemental). The spells
are `source/world/mystic_enchants_echoing_light.py`, the server side
`src/server/game/Entities/Player/EnchantEchoingLight.h` and
`src/server/scripts/Custom/custom_enchant_echoing_light.cpp`.

Spells 226840-226859 (`reservations.mystic_enchants_2`).

- Clause 1: each Lightning Overload copy that crits rolls the player's own Surge of Light chance (the talent rank's
  spell_proc chance times Proc Chance) for a stack of Surge of Light, as the talent's own rows proc only on spell crits
  (W3 review ruling B). The copies are triggered casts, so the talent's own row never sees them; the enchant aura has
  its own HIT-phase row on critical hits that triggered casts may proc.
- Clause 2: a Smite cast with Surge of Light (the stock consume's test) grants 2 Echo, as the Booming Echoes capstone
  grants Echo per copy.
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_ECHOING_LIGHT = 44
SPELL_ECHOING_LIGHT_AURA = 226840
ITEM_SCROLL_ECHOING_LIGHT = 79231

NAME = 'Surging Echoes'

# The player spells the enchant names (first ranks).
LIGHTNING_OVERLOAD = 30675      # Lightning Overload (Elemental row 7), rank 1
SURGE_OF_LIGHT = 33150          # Surge of Light (Holy row 5), rank 1 (rank 2 is 33154)
SMITE = 585                     # Smite
BOOMING_ECHOES_R3 = 202535      # Booming Echoes rank 3, the Elemental capstone that makes Echo: ranks 1-2 do not count

# Stock spells the scripts use.
SURGE_OF_LIGHT_BUFF = 33151     # Surge of Light, the buff (2 stacks)

ECHO_PER_SURGE_SMITE = 2        # [start]

ICON = 2176                     # Spell_Holy_SurgeOfLight
TEXTURE = 'Interface\\Icons\\Spell_Holy_SurgeOfLight'

CLAUSE_SURGE_TEXT = ('Your Lightning Overload copies can trigger Surge of Light: each copy that crits has your Surge '
                     'of Light chance to grant it.')
CLAUSE_ECHO_TEXT = f'Smite cast with Surge of Light grants {ECHO_PER_SURGE_SMITE} Echo.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ECHOING_LIGHT, name=NAME, item=ITEM_SCROLL_ECHOING_LIGHT,
        aura=SPELL_ECHOING_LIGHT_AURA, icon=TEXTURE,
        clauses=(
            Clause(CLAUSE_SURGE_TEXT, all_of(LIGHTNING_OVERLOAD, SURGE_OF_LIGHT)),
            Clause(CLAUSE_ECHO_TEXT, all_of(SMITE, SURGE_OF_LIGHT, BOOMING_ECHOES_R3)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
