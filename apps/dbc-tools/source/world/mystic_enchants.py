"""
Class Advancement UI H4: the enchants' spells, with Evoker as the only pilot
(`.agents/plans/classless-ui/h4-census/H4-BUILD-SPEC.md`; rulings 180B-197A, open decisions built as option A).

The table of enchants (`ENCHANTS`, re-exported here) and the scrolls are `lib/mystic_enchants_data.py`, the one source
`write_mystic_enchants.py` writes the client `MysticEnchantData.lua` and the world tables `mystic_enchant` /
`mystic_enchant_clause` from. This file declares the spells:

- 222220 Evoker, the enchant aura: on the player while the enchant is slotted in an open slot of the build on
  (`custom_mystic_enchants.cpp` AddAura's it at login, after a build load, at a level up and at a slot change). Hidden
  like the HC12 stat focus auras (PASSIVE: never sent to the client), not cancelable, kept through death and entering
  an arena, never saved (spell_custom_attr AURA_CANNOT_BE_SAVED: the slots re-apply it). Its EFFECT_0 DUMMY amount
  (15) is the first clause's proc chance bonus percent, read by `MysticEnchants::ProcChanceBonusMultiplier` in
  `Aura::CalcProcChance` (it multiplies like Proc Chance: 186A, H4 ruling 198B ruled 15%). Its tooltip is the enchant's
  text, read by the Mystic tab through Spell.dbc.
- 222221 Evoker's Precision: +2% critical strike chance (aura 290, melee, ranged and spell: H4 ruling 200A) for 15 sec,
  5 stacks; a Fireball that spent Brain Freeze (Fireball! 57761) adds a stack and refreshes it (clause 2, H4 ruling
  199A: Fireball only; `spell_mage_fireball::CheckBrainFreeze`).
- 222222 Evoker's Celerity: +2% haste (aura 193: spell, melee and ranged, 188A) for 15 sec, 5 stacks; Arcane
  Missiles that spent Missile Barrage (44401) adds a stack (clause 3; `spell_mage_missile_barrage_proc::CheckProc`).
  Both buffs are visible, cast on self by the scripts only when the caster has 222220 and owns the clause's talent.
- 222223 the scroll's use (194A): SCRIPT_EFFECT on self, `spell_custom_mystic_scroll` teaches the account the
  scroll's enchant or refuses (not Classless, or already known: the scroll stays and sells to a vendor).

Ids: `reservations.mystic_enchants` in ids.yaml (spell 222220-222239, item 70930-70939); the core names them in
`MysticEnchants.h` (`MysticEnchantSpells`).
"""

from lib import mystic_enchants_data as M
from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, scripted_by, spell

ENCHANTS = M.ENCHANTS

SCROLL_SCRIPT_NAME = 'spell_custom_mystic_scroll'

_TARGET_UNIT_CASTER = 1
_DURATION_INFINITE = 21

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_THREAT = 0x400
_ATTR2_ALLOW_DEAD_TARGET = 0x1
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
_ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
_ATTR4_ALLOW_ENTERING_ARENA = 0x200000
_ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000

_ICON_SCROLL = 1                # the use spell is never shown


def _aura(aura: int, amount: int) -> Effect:
    # base_points is the raw DBC column: the effect's value is base_points + 1 (DieSides 1)
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER)


_EVOKER_TEXT = (
    'Increases the chance to trigger Missile Barrage and Brain Freeze by $s1%. Fireball cast with Brain Freeze grants '
    f'$222221s1% critical strike chance for $222221d, stacking up to {M.EVOKER_MAX_STACKS} times. Arcane Missiles '
    f'cast with Missile Barrage grants $222222s1% haste for $222222d, stacking up to {M.EVOKER_MAX_STACKS} times.'
)

evoker_222220 = spell(
    id=M.SPELL_EVOKER_AURA, name='Evoker', school=School.ARCANE, attributes=_ATTR0_PASSIVE | _ATTR0_NO_AURA_CANCEL,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=-1, effects=[_aura(AuraType.DUMMY, M.EVOKER_PROC_BONUS_PCT)], spell_icon_id=M.ICON_MISSILE_BARRAGE,
    notes='Classless UI H4 enchant Evoker: the slotted enchant aura (hidden, never saved). EFFECT_0 DUMMY 15 = the '
          'first clause\'s proc chance bonus, read by MysticEnchants::ProcChanceBonusMultiplier; clauses 2 and 3 check '
          'this aura in spell_mage.cpp.',
    raw_overrides=kit_raw(_EVOKER_TEXT, _EVOKER_TEXT, instant=True, DurationIndex=_DURATION_INFINITE,
                          AttributesEx=_ATTR1_NO_THREAT, AttributesEx2=_ATTR2_ALLOW_DEAD_TARGET,
                          AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD, AttributesEx4=_ATTR4_ALLOW_ENTERING_ARENA),
)
custom_attr(evoker_222220, _ATTR0_CU_AURA_CANNOT_BE_SAVED)


def _stack_buff(spell_id: int, name: str, aura: int, icon: int, text: str, note: str):
    return spell(
        id=spell_id, name=name, school=School.ARCANE, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
        mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=M.EVOKER_STACK_DURATION_S * 1000,
        effects=[_aura(aura, M.EVOKER_STACK_PCT)], spell_icon_id=icon,
        notes=f'Classless UI H4 enchant Evoker: {note} A visible buff, {M.EVOKER_MAX_STACKS} stacks (CumulativeAura), '
              'each new stack refreshes the duration (stock stacking). Cast on self, triggered, by the clause\'s '
              'script; in no spell group.',
        raw_overrides=kit_raw(text, text, instant=True, CumulativeAura=M.EVOKER_MAX_STACKS,
                              AttributesEx=_ATTR1_NO_THREAT, AttributesEx3=_ATTR3_SUPPRESS_CASTER_PROCS),
    )


evoker_precision_222221 = _stack_buff(
    M.SPELL_EVOKER_CRIT, "Evoker's Precision", AuraType.MOD_CRIT_PCT, M.ICON_BRAIN_FREEZE,
    'Critical strike chance increased by $s1% per stack.',
    'clause 2, +2% critical strike chance per stack (aura 290: melee, ranged and spell, H4 ruling 200A), from a '
    'Fireball that spent Brain Freeze (H4 ruling 199A: Fireball only).',
)

evoker_celerity_222222 = _stack_buff(
    M.SPELL_EVOKER_HASTE, "Evoker's Celerity", AuraType.HASTE_ALL, M.ICON_MISSILE_BARRAGE,
    'Haste increased by $s1% per stack.',
    'clause 3, +2% haste per stack (aura 193, SPELL_AURA_MELEE_SLOW in the core: casting, melee and ranged speed and '
    'the GCD, 188A), from Arcane Missiles that spent Missile Barrage.',
)

mystic_scroll_222223 = spell(
    id=M.SPELL_MYSTIC_SCROLL, name='Learn Enchant', school=School.NORMAL, attributes=_ATTR0_DO_NOT_DISPLAY,
    cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF,
    duration_ms=0, effects=[Effect(type=EffectType.SCRIPT_EFFECT, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_SCROLL,
    notes='Classless UI H4: every Mystic Scroll\'s use (item spelltrigger 0, charges -1). spell_custom_mystic_scroll '
          'finds the enchant by the cast item (world mystic_enchant.item), refuses off the Classless realm or when '
          'the account already knows it (SPELL_FAILED_DONT_REPORT: the scroll is kept), else teaches it.',
    raw_overrides=kit_raw('Teaches your account this enchant on this realm. Slot it in the Mystic tab of the Class '
                          'Advancement window.', instant=True, AttributesEx=_ATTR1_NO_THREAT),
)
scripted_by(mystic_scroll_222223, SCROLL_SCRIPT_NAME)
