"""
The types of the enchant definitions (`lib/mystic_enchants_data.py`, which re-exports them, and one file per pilot under
`lib/mystic_enchants_p1/`). They live apart from the data so the pilot files and the aggregator do not import each
other.

A clause's requirement is an AND of groups, a group an OR of requirements, a requirement a (kind, value) pair. Written
with `all_of` / `any_of`, where a bare int is the first rank of a spell:

    Clause('...', all_of(HAUNT))                                # Haunt
    Clause('...', all_of(any_of(MISSILE_BARRAGE, BRAIN_FREEZE)))    # either talent
    Clause('...', all_of(SHADOWFURY, any_of(SHADOW_BOLT, SHADOWBURN)))  # Shadowfury and one builder
    Clause('...', all_of(OFFHAND_WEAPON))                       # a weapon in the off hand
    Clause('...', all_of(SHIELD, SHIELD_SLAM))                  # a shield equipped, and Shield Slam
    Clause('...', all_of(BATTLE_STANCE, POLEARM, SHIELD))       # Battle Stance, a polearm in the main hand, a shield
    Clause('...', all_of(ICE_BARRIER, CLOTH_CHEST))             # Ice Barrier, and a cloth chest piece worn
    Clause('...', all_of(SPIRIT_FOCUS), aura=...)               # the Hero has Spirit Focus; its aura follows the focus
    Clause('...', all_of(enchant_on(ENCHANT_PURE_SHADOW)))      # that enchant is on too
    Clause('...')                                               # always usable
"""

from __future__ import annotations

from dataclasses import dataclass

# mystic_enchant_clause.kind (MysticEnchants.h RequirementKind).
KIND_SPELL = 0      # any rank of the spell is owned; value = its first rank
KIND_OFFHAND = 1    # a weapon in the off hand; value 0
KIND_ENCHANT = 2    # that enchant is on; value = its id
KIND_SHIELD = 3     # a shield in the off hand; value 0
KIND_FOCUS = 4      # the Hero has that stat focus; value = its aura (FOCUS_AURAS)
KIND_POLEARM = 5    # a polearm in the main hand; value 0
KIND_CLOTH_CHEST = 6    # a cloth chest piece worn; value 0
KINDS = (KIND_SPELL, KIND_OFFHAND, KIND_ENCHANT, KIND_SHIELD, KIND_FOCUS, KIND_POLEARM, KIND_CLOTH_CHEST)
KINDS_WITHOUT_VALUE = (KIND_OFFHAND, KIND_SHIELD, KIND_POLEARM, KIND_CLOTH_CHEST)


@dataclass(frozen=True, order=True)
class Requirement:
    kind: int
    value: int = 0


Group = tuple[Requirement, ...]

OFFHAND_WEAPON = Requirement(KIND_OFFHAND)
SHIELD = Requirement(KIND_SHIELD)
POLEARM = Requirement(KIND_POLEARM)
CLOTH_CHEST = Requirement(KIND_CLOTH_CHEST)

# The stat focus auras (HeroMechanics.h FOCUS_AURAS, source/world/hero_focus.py) and the one an enchant needs.
FOCUS_AURAS = (222200, 222201, 222202, 222203, 222204)
SPIRIT_FOCUS = Requirement(KIND_FOCUS, 222203)


def enchant_on(enchant_id: int) -> Requirement:
    return Requirement(KIND_ENCHANT, enchant_id)


def _requirement(need: Requirement | int) -> Requirement:
    return need if isinstance(need, Requirement) else Requirement(KIND_SPELL, need)


def any_of(*needs: Requirement | int) -> Group:
    """One group: any one of `needs` is enough."""
    return tuple(_requirement(need) for need in needs)


def all_of(*groups: Group | Requirement | int) -> tuple[Group, ...]:
    """A clause's `requires`: every one of `groups` (a bare requirement is a group of its own)."""
    return tuple(group if isinstance(group, tuple) else any_of(group) for group in groups)


@dataclass(frozen=True)
class Clause:
    text: str
    requires: tuple[Group, ...] = ()    # empty: always usable
    # An optional hidden aura (`mystic_enchants_kit.enchant_aura`) on the player while the enchant is on, whether or not
    # the clause is usable, for a clause that is plain spell_proc data. 0: none. A clause that needs a stat focus has
    # its aura only while that focus is on (MysticEnchants::ClauseAuraOn), and may then need nothing else.
    aura: int = 0


@dataclass(frozen=True)
class Enchant:
    id: int
    name: str
    item: int
    aura: int
    icon: str                           # the client's texture path
    clauses: tuple[Clause, ...]


@dataclass(frozen=True)
class AddedSpell:
    """A `mystic_enchant_spell` row: a spell enchant `enchant` adds. `original` is the spell it counts as
    (`MysticEnchants::OriginalOf`), 0 for none. `taught`: the player knows it while the enchant is on, and `class_id` is
    the class tab it sorts under."""
    enchant: int
    spell: int
    original: int = 0
    taught: bool = False
    class_id: int = 0


def taught_spell(enchant: int, spell: int, class_id: int, original: int = 0) -> AddedSpell:
    """A spell the player knows while the enchant is on. Its spellbook rows: `mystic_enchants_kit.taught_spell_rows`."""
    return AddedSpell(enchant, spell, original, True, class_id)


def helper_spell(enchant: int, spell: int, original: int) -> AddedSpell:
    """A spell that is never known (a missile's damage spell) but counts as `original`."""
    return AddedSpell(enchant, spell, original)
