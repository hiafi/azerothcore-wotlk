"""
Set tokens the player uses (.agents/plans/set-tokens/set-tokens.PLAN.md, user rulings 2026-12-31): right-click a set
token anywhere out of combat, pick one of its family's sets in a window, and the token becomes that set's piece for the
token's slot at the token's tier. Used by haunted_set.py, molten_set.py and zealot_set.py; the Tier 1 tokens
(zul_gurub_tokens.py, molten_core_tokens.py) join when their sets exist and stay inert until then.

**The spell**, 229000 Choose a Set (ids.yaml reservation `set_tokens`), is only what makes the client let a token be
clicked and what prints the "Use:" line. The item script `item_set_token` (src/server/scripts/Custom/
custom_set_tokens.cpp) answers the click by opening the window and never lets the cast start; if the script were missing
the spell is a DUMMY on self and does nothing. Not in combat (the client refuses with its own message); allowed while
mounted and while sitting ("anywhere", ruling 1).

**The order.** Every family lists its sets by archetype in ARCHETYPE_ORDER, cloth to plate, so the ten rows of the
window sit in the same place in every family.
"""

from lib.dsl import RANGE_SELF, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import spell

SPELL_CHOOSE_A_SET = 229000

ARCHETYPE_ORDER = (
    "Cloth Intellect", "Cloth Spirit", "Leather Agility", "Leather Tank", "Leather Spirit", "Mail Agility",
    "Mail Intellect", "Plate Strength", "Plate Tank", "Plate Intellect",
)

_TARGET_UNIT_CASTER = 1
_ATTR0_ALLOW_WHILE_MOUNTED = 0x01000000
_ATTR0_ALLOW_WHILE_SITTING = 0x08000000
_ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL = 0x10000000


def display_order(archetypes: dict[int, str]) -> tuple[int, ...]:
    """The set ids of `{set id: archetype}` in ARCHETYPE_ORDER; each archetype once."""
    if sorted(archetypes.values()) != sorted(ARCHETYPE_ORDER):
        raise ValueError(f"a token family needs each of {ARCHETYPE_ORDER} once, got {sorted(archetypes.values())}")
    return tuple(sorted(archetypes, key=lambda set_id: ARCHETYPE_ORDER.index(archetypes[set_id])))


choose_a_set = spell(
    id=SPELL_CHOOSE_A_SET, name='Choose a Set', school=School.NORMAL,
    attributes=_ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL | _ATTR0_ALLOW_WHILE_MOUNTED | _ATTR0_ALLOW_WHILE_SITTING,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=0, effects=[Effect(type=EffectType.DUMMY, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=1,  # never shown: nobody learns it and it leaves no aura
    notes="Set tokens: the Use of every token with sets= (item spelltrigger 0, no charges). item_set_token opens the "
          "set window instead of casting it.",
    raw_overrides=kit_raw("Choose a set and receive its piece for this slot.", instant=True),
)
