"""
Classless enchants W1, Hot Hands: ids, numbers and definitions
(`.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md` section 4, Hot Hands). The spells are
`source/world/mystic_enchants_hot_hands.py`, the server side `src/server/game/Entities/Player/EnchantHotHands.h` and
`src/server/scripts/Custom/custom_enchant_hot_hands.cpp`.

Spells 226420-226439 (`reservations.mystic_enchants_2`).
"""

from __future__ import annotations

from lib.mystic_enchants_types import AddedSpell, Clause, Enchant, all_of

ENCHANT_HOT_HANDS = 12
SPELL_HOT_HANDS_AURA = 226420       # EFFECT_0: the percent of Hot Streak's Mastery bonus the enchant takes away
SPELL_HOT_HANDS_FREE_PYROBLAST = 226421     # hidden: Pyroblast costs no mana while Hot Streak 48108 is up
ITEM_SCROLL_HOT_HANDS = 79210

# The player spells the enchant names (first ranks).
HOT_STREAK = 44445              # Hot Streak, the talent (Fire row 8)
PYROBLAST = 11366               # Pyroblast
HOT_STREAK_PROC = 48108         # the instant, always-critical Pyroblast buff

# The numbers (CASTER-MAPPING section 4, Hot Hands; [start]).
MASTERY_CUT_PCT = 50            # "Its Mastery bonus is halved"

# SpellIcon.dbc id and its texture path (Hot Streak's own).
ICON_HOT_STREAK, TEXTURE_HOT_STREAK = 2999, 'Interface\\Icons\\Ability_Mage_HotStreak'

# Warden of Demonreach blocks Heating Up and Hot Streak while slotted (STAGE-W1-HANDOFF WP4), so this says so.
WARDEN_TEXT = 'While Warden of Demonreach is slotted, Hot Streak cannot be gained and this does nothing.'


def hot_hands_text(cut: str) -> str:
    """The effect text; `cut` is the Mastery cut as the reader sees it (`$s1` in the tooltip, a number in the tab)."""
    return ('Pyroblast counts toward Hot Streak: a crit counts, and one that does not crit clears Heating Up. A '
            'Pyroblast made instant by Hot Streak costs no '
            f'mana. Hot Streak\'s Mastery bonus to Pyroblast is {cut}% lower. {WARDEN_TEXT}')


ENCHANTS: tuple[Enchant, ...] = (
    Enchant(
        id=ENCHANT_HOT_HANDS, name='Hot Hands', item=ITEM_SCROLL_HOT_HANDS,
        aura=SPELL_HOT_HANDS_AURA, icon=TEXTURE_HOT_STREAK,
        clauses=(
            Clause(hot_hands_text(str(MASTERY_CUT_PCT)), all_of(HOT_STREAK, PYROBLAST)),
        ),
    ),
)

# The enchant adds no spell the player learns, and none that counts as another.
ADDED_SPELLS: tuple[AddedSpell, ...] = ()
