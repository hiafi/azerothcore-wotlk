"""
Classless enchants P1, Atonement: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md`). The spells are
`source/world/mystic_enchants_atonement.py`, the server side `src/server/game/Entities/Player/EnchantAtonement.h` and
`src/server/scripts/Custom/custom_enchant_atonement.cpp`.

Spells 226380-226399 (`reservations.mystic_enchants_2`; 226200-226219 are shared pieces).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of, any_of

ENCHANT_ATONEMENT = 10
SPELL_ATONEMENT_AURA = 226380
SPELL_ATONEMENT_HEAL = 226381       # names the heal in the combat log; never cast, so it is not an added spell
ITEM_SCROLL_ATONEMENT = 79208

# The priest spells the clauses need and the scripts read (first ranks; one id each).
GRACE = 47516
SMITE = 585
HOLY_FIRE = 14914
PENANCE = 47540
RENEW = 139
PRAYER_OF_HEALING = 596
CIRCLE_OF_HEALING = 34861

HEAL_PCT = 50                       # [start] percent of the damage each ally is healed for
FULL_ALLIES = 5                     # past this many allies, they share the total for this many
HEAL_RANGE_YARDS = 40

ICON_ATONEMENT = 1868               # Spell_Holy_SearingLightPriest
TEXTURE_ATONEMENT = 'Interface\\Icons\\Spell_Holy_SearingLightPriest'

GRACE_TEXT = 'Your Grace has no target limit. Renew, Prayer of Healing and Circle of Healing also apply it.'


def heal_text(percent: str, allies: str) -> str:
    return (f'Damage from Smite, Holy Fire and Penance heals every party or raid member with your Grace, '
            f'you included, within {HEAL_RANGE_YARDS} yards for {percent}% of the damage. With more than {allies} allies, the total for '
            f'{allies} is shared evenly.')


ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_ATONEMENT, name='Atonement', item=ITEM_SCROLL_ATONEMENT,
        aura=SPELL_ATONEMENT_AURA, icon=TEXTURE_ATONEMENT,
        clauses=(
            Clause(GRACE_TEXT, all_of(GRACE)),
            Clause(heal_text(str(HEAL_PCT), str(FULL_ALLIES)), all_of(GRACE, any_of(SMITE, HOLY_FIRE, PENANCE))),
        ),
    ),
)

# No taught spell and no helper that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
