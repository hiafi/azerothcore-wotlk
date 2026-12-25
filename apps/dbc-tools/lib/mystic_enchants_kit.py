"""
Shared spell pieces of the classless enchants (`source/world/mystic_enchants*.py`):

- `enchant_aura(...)`: the hidden aura of a slotted enchant, and of a clause (`Clause.aura`);
- `self_aura(...)`: one APPLY_AURA effect on the caster;
- `taught_spell_rows(...)`: the SkillLineAbility rows that put a taught spell on its class tab.
"""

from __future__ import annotations

from lib import hero_abilities
from lib import mystic_enchants_types as T
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, skill_line_ability, spell

TARGET_UNIT_CASTER = 1
DURATION_INFINITE = 21

ATTR0_PASSIVE = 0x00000040
ATTR0_DO_NOT_DISPLAY = 0x00000080
ATTR0_NO_AURA_CANCEL = 0x80000000
ATTR1_NO_THREAT = 0x400
ATTR2_ALLOW_DEAD_TARGET = 0x1
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
ATTR4_ALLOW_ENTERING_ARENA = 0x200000
ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000

ICON_PLACEHOLDER = 1

# source/ids.yaml reservations.mystic_enchants_2: the spell block and the two SkillLineAbility ids per spell of it.
SPELL_BLOCK_START = 226200
SPELL_BLOCK_END = 227699
SLA_BLOCK_START = 33000

# The stock class spellbook lines (write_class_advancement.SPEC_SKILL_LINES), for `taught_spell_rows`.
LINE_PRIEST_DISCIPLINE, LINE_PRIEST_HOLY, LINE_PRIEST_SHADOW = 613, 56, 78
LINE_SHAMAN_ELEMENTAL, LINE_SHAMAN_ENHANCEMENT, LINE_SHAMAN_RESTORATION = 375, 373, 374
LINE_MAGE_ARCANE, LINE_MAGE_FIRE, LINE_MAGE_FROST = 237, 8, 6
LINE_WARLOCK_AFFLICTION, LINE_WARLOCK_DEMONOLOGY, LINE_WARLOCK_DESTRUCTION = 355, 354, 593
LINE_DRUID_BALANCE, LINE_DRUID_FERAL, LINE_DRUID_RESTORATION = 574, 134, 573
PRIEST, SHAMAN, MAGE, WARLOCK, DRUID = 5, 7, 8, 9, 11


def self_aura(aura: int, amount: int, **more) -> Effect:
    """An APPLY_AURA effect on the caster. `amount` is the effect's value (base_points is the raw DBC column, one lower:
    DieSides 1). `more` goes to `Effect` (misc_value, trigger_spell, class masks, ...)."""
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1,
                  implicit_target_a=TARGET_UNIT_CASTER, **more)


def enchant_aura(spell_id: int, name: str, text: str, *, effects: list[Effect] | None = None,
                 icon: int = ICON_PLACEHOLDER, school: School = School.SHADOW, notes: str = '', **raw):
    """The aura of a slotted enchant (`Enchant.aura`) or of a clause (`Clause.aura`): on the player while the enchant is
    on, put there by the server. Hidden (PASSIVE: never sent to the client), not cancelable, kept through death and
    entering an arena, never saved (the slots put it back at login). `effects` defaults to one DUMMY 0; the enchant's
    aura may hold a number a script reads. `text` is the tooltip the Mystic tab reads through Spell.dbc. `raw` adds or
    replaces raw Spell.dbc columns (ProcTypeMask, ...); an aura with a spell modifier or any class mask must pass its
    `SpellClassSet`, since the default 0 makes a modifier match every spell."""
    columns = dict(DurationIndex=DURATION_INFINITE, AttributesEx=ATTR1_NO_THREAT, AttributesEx2=ATTR2_ALLOW_DEAD_TARGET,
                   AttributesEx3=ATTR3_ALLOW_AURA_WHILE_DEAD, AttributesEx4=ATTR4_ALLOW_ENTERING_ARENA)
    aura = spell(
        id=spell_id, name=name, school=school, attributes=ATTR0_PASSIVE | ATTR0_NO_AURA_CANCEL,
        cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
        duration_ms=-1, effects=effects if effects is not None else [self_aura(AuraType.DUMMY, 0)], spell_icon_id=icon,
        notes=notes, raw_overrides=kit_raw(text, text, instant=True, **{**columns, **raw}),
    )
    custom_attr(aura, ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return aura


def taught_spell_rows(added: T.AddedSpell, stock_line: int) -> None:
    """Puts a taught spell on its class tab: one SkillLineAbility row on the class's stock spec line (`stock_line`, a
    LINE_* above) for the class itself, one on the class's Hero line for a Hero, as `source/world/hero_abilities.py`
    does. AcquireMethod 0: holding the line never teaches the spell. The ids follow from the spell id."""
    if not added.taught:
        raise ValueError(f'spell {added.spell} is not a taught spell')
    if not SPELL_BLOCK_START <= added.spell <= SPELL_BLOCK_END:
        raise ValueError(f'spell {added.spell} is outside the enchant block {SPELL_BLOCK_START}-{SPELL_BLOCK_END}')
    row_id = SLA_BLOCK_START + 2 * (added.spell - SPELL_BLOCK_START)
    rows = ((stock_line, 1 << (added.class_id - 1)),
            (hero_abilities.skill_line_id(added.class_id), hero_abilities.HERO_CLASS_MASK))
    for offset, (line, class_mask) in enumerate(rows):
        skill_line_ability(id=row_id + offset, skill_line=line, spell_id=added.spell, class_mask=class_mask,
                           race_mask=0, min_skill_line_rank=1, acquire_method=0)
