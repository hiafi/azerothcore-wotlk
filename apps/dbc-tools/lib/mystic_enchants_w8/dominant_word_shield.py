"""
Classless enchants W8, Dominant Word: Shield: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 5, Dominant Word: Shield (priest
epic)). The spells are `source/world/mystic_enchants_dominant_word_shield.py`, the server side
`src/server/game/Entities/Player/EnchantDominantWordShield.h` and
`src/server/scripts/Custom/custom_enchant_dominant_word_shield.cpp`.

Spells 227900-227919 (`reservations.mystic_enchants_3`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_DOMINANT_WORD_SHIELD = 85
SPELL_DOMINANT_WORD_SHIELD_AURA = 227900    # EFFECT_0 the absorb, EFFECT_1 the health line, EFFECT_2 Rapture's mana
ITEM_SCROLL_DOMINANT_WORD_SHIELD = 79298

# The player spells the enchant names (first ranks).
POWER_WORD_SHIELD = 17  # Power Word: Shield
RAPTURE = 47535  # Rapture, the talent (rank 1)

# The numbers (TANK-HEALER-MAPPING section 5).
ABSORB_PCT = 250                    # of the normal absorb, after every other modifier
BELOW_HEALTH_PCT = 75
DURATION_S = 5                      # instead of 30
COOLDOWN_CUT_S = 1                  # only a cast of the large shield
RAPTURE_MANA_PCT = 200

ICON, TEXTURE = 566, 'Interface\\Icons\\Spell_Holy_PowerWordShield'


def shield_text(absorb: object, below: object) -> str:
    return (f'Power Word: Shield on a target below {below}% health absorbs {absorb}% of the normal amount but lasts '
            f'{DURATION_S} sec, and its cooldown is {COOLDOWN_CUT_S} sec shorter. Greater Power Word: Shield is not '
            'affected.')


RAPTURE_TEXT = 'Rapture restores twice as much mana to you and to the shielded target.'

ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_DOMINANT_WORD_SHIELD, name='Dominant Word: Shield', item=ITEM_SCROLL_DOMINANT_WORD_SHIELD,
        aura=SPELL_DOMINANT_WORD_SHIELD_AURA, icon=TEXTURE,
        clauses=(
            Clause(shield_text(ABSORB_PCT, BELOW_HEALTH_PCT), all_of(POWER_WORD_SHIELD)),
            Clause(RAPTURE_TEXT, all_of(RAPTURE, POWER_WORD_SHIELD)),
        ),
    ),
)

# The spells the enchant adds: none.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
