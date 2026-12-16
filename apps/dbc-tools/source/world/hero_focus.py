"""
The Classless Hero's stat focus auras (Classless Hero HC12,
`.agents/plans/classless-hero/classless-hero.STAGE-HC12-REPORT.md` section 3; rulings 95, 96B, 98, 99C, 100A, 101A,
102A, 103A, 104A, 105B, 106A).

A Hero picks one of five foci in the Class Advancement window (the CABL "FOCUS;<id>" message); each talent group keeps
its own, and a group with no pick has Strength. The server applies the focus's aura from the stored choice at login, on
a spec swap and on a change (`Hero::ApplyFocus`, `src/server/game/Entities/Unit/HeroMechanics.cpp`): the player never
learns or casts these. One at a time, hidden from the buff bar (PASSIVE: the server never sends a passive aura to the
client, `Aura::CanBeSentToClient`; user, H1 playtest 2026-12-16), not cancelable (NO_AURA_CANCEL), kept
through death (ALLOW_AURA_WHILE_DEAD, and ALLOW_DEAD_TARGET so a ghost logging in gets it), kept entering an arena,
never saved to character_aura (spell_custom_attr SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED: the stored focus re-applies it).

The tooltip states each focus's rules with round numbers (no hidden tuning passives): the Stat Focus window's cards
show the same text, so hiding the aura hides no number. What the aura itself does:
- Strength, Agility: text only (DUMMY). The server reads the stored focus for the attack power chain and the crit and
  dodge rows (`Hero::MeleeAttackPowerFocusChainBonus`, `Hero::GtRowClassForFocus`).
- Intellect: +10% maximum mana (MOD_INCREASE_ENERGY_PERCENT on mana), and +50% of Intellect as spell DAMAGE power
  (MOD_SPELL_DAMAGE_OF_STAT_PERCENT, every magic school) on top of the 0.5 per Intellect every player has.
- Spirit: 30% of Spirit regen continues while casting (MOD_MANA_REGEN_INTERRUPT), and +50% of Spirit as HEALING power
  (MOD_SPELL_HEALING_OF_STAT_PERCENT) on top of the 0.5.
- Hybrid: two DUMMY effects whose amounts are the conversion percents the server reads: effect 1 = attack power to
  spell power, effect 2 = spell power to attack power (`Hero::HybridSpellPowerFromAttackPower`,
  `Hero::ApplyHybridAttackPower`).

Ids: `reservations.hero_focus` in ids.yaml, 222200-222204 (spare to 222209); the core names them in
`HeroMechanics.h` (`HeroFocusSpells`).
"""

from lib.dsl import AuraType, Effect, EffectType, RANGE_SELF, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, spell

_TARGET_UNIT_CASTER = 1
_POWER_MANA = 0
_SCHOOL_MASK_MAGIC = 126     # Holy, Fire, Nature, Frost, Shadow, Arcane
_STAT_INTELLECT = 3
_STAT_SPIRIT = 4
_DURATION_INFINITE = 21

_ATTR0_PASSIVE = 0x00000040
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR1_NO_THREAT = 0x400
_ATTR2_ALLOW_DEAD_TARGET = 0x1
_ATTR3_ALLOW_AURA_WHILE_DEAD = 0x100000
_ATTR4_ALLOW_ENTERING_ARENA = 0x200000
_ATTR0_CU_AURA_CANNOT_BE_SAVED = 0x01000000

_ICON_STRENGTH = 239         # Spell_Holy_BlessingOfStrength (the Strength scroll)
_ICON_AGILITY = 240          # Spell_Holy_BlessingOfAgility (the Agility scroll)
_ICON_INTELLECT = 125        # Spell_Holy_MagicalSentry (Arcane Intellect)
_ICON_SPIRIT = 1879          # Spell_Holy_DivineSpirit
_ICON_HYBRID = 2022          # Spell_Nature_MentalQuickness (the Enhancement attack power to spell power talent)

INTELLECT_MAX_MANA_PCT = 10
INTELLECT_DAMAGE_POWER_PCT = 50
SPIRIT_REGEN_WHILE_CASTING_PCT = 30
SPIRIT_HEALING_POWER_PCT = 50
HYBRID_AP_TO_SP_PCT = 50
HYBRID_SP_TO_AP_PCT = 50

_FORMS = ' In Cat, Bear and Dire Bear Form the Druid\'s attack power and rates apply.'
_CASTER_AP = 'Melee attack power: 1 per Strength, minus 10.'


def _aura(aura: int, amount: int, misc: int = 0) -> Effect:
    # base_points is the raw DBC column: the effect's value is base_points + 1 (DieSides 1)
    return Effect(type=EffectType.APPLY_AURA, apply_aura=aura, misc_value=misc, base_points=amount - 1,
                  implicit_target_a=_TARGET_UNIT_CASTER)


def _focus(spell_id: int, name: str, icon: int, effects, text: str, note: str, raw=None) -> None:
    spell(
        id=spell_id, name=name, school=School.NORMAL, attributes=_ATTR0_PASSIVE | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0,
        cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=effects, spell_icon_id=icon, notes=f'Classless Hero HC12 stat focus: {note}',
        raw_overrides=kit_raw(text, text, instant=True, DurationIndex=_DURATION_INFINITE, AttributesEx=_ATTR1_NO_THREAT,
                              AttributesEx2=_ATTR2_ALLOW_DEAD_TARGET, AttributesEx3=_ATTR3_ALLOW_AURA_WHILE_DEAD,
                              AttributesEx4=_ATTR4_ALLOW_ENTERING_ARENA, **(raw or {})),
    )
    custom_attr(spell_id, _ATTR0_CU_AURA_CANNOT_BE_SAVED)


_focus(
    222200, 'Strength Focus', _ICON_STRENGTH, [_aura(AuraType.DUMMY, 0)],
    'Melee attack power: 3 per level, plus 2 per Strength, minus 20 (the Warrior\'s). Melee critical strike and dodge '
    'from Agility follow the Warrior\'s rates.' + _FORMS,
    'text only (ruling 95, 100A, 102A). The server reads the stored focus.',
)

_focus(
    222201, 'Agility Focus', _ICON_AGILITY, [_aura(AuraType.DUMMY, 0)],
    'Melee attack power: 2 per level, plus 1 per Strength and 1 per Agility, minus 20 (the Rogue\'s). Melee critical '
    'strike and dodge from Agility follow the Rogue\'s rates.' + _FORMS,
    'text only (ruling 95, 100A, 102A). The server reads the stored focus.',
)

_focus(
    222202, 'Intellect Focus', _ICON_INTELLECT,
    [_aura(AuraType.MOD_INCREASE_ENERGY_PERCENT, INTELLECT_MAX_MANA_PCT, _POWER_MANA),
     _aura(AuraType.MOD_SPELL_DAMAGE_OF_STAT_PERCENT, INTELLECT_DAMAGE_POWER_PCT, _SCHOOL_MASK_MAGIC)],
    'Maximum mana increased by $s1%. Each point of Intellect gives 1 spell power for damage spells (0.5 for every '
    'character plus $s2% from this focus); healing keeps 0.5 per point. ' + _CASTER_AP + ' Melee critical strike and '
    'dodge from Agility follow the Mage\'s rates.' + _FORMS,
    'ruling 103A plus clarification 1: +10% maximum mana (aura 132 on mana) and +50% of Intellect as damage spell '
    'power (aura 174, misc A the six magic schools, misc B Intellect), so Intellect gives 1 spell damage per point.',
    raw={'EffectMiscValueB_2': _STAT_INTELLECT},
)

_focus(
    222203, 'Spirit Focus', _ICON_SPIRIT,
    [_aura(AuraType.MOD_MANA_REGEN_INTERRUPT, SPIRIT_REGEN_WHILE_CASTING_PCT),
     _aura(AuraType.MOD_SPELL_HEALING_OF_STAT_PERCENT, SPIRIT_HEALING_POWER_PCT, _STAT_SPIRIT)],
    '$s1% of your mana regeneration from Spirit continues while casting. Each point of Spirit gives 1 spell power for '
    'healing spells (0.5 for every character plus $s2% from this focus); damage keeps 0.5 per point. ' + _CASTER_AP +
    ' Melee critical strike and dodge from Agility follow the Priest\'s rates.' + _FORMS,
    'ruling 104A plus clarification 1: 30% of Spirit regen while casting (aura 134, stacks with talents up to the '
    '100% cap) and +50% of Spirit as healing spell power (aura 175, misc A Spirit).',
)

_focus(
    222204, 'Hybrid Focus', _ICON_HYBRID,
    [_aura(AuraType.DUMMY, HYBRID_AP_TO_SP_PCT), _aura(AuraType.DUMMY, HYBRID_SP_TO_AP_PCT)],
    'Melee attack power: 2 per level, plus 1 per Strength and 1 per Agility, minus 20. $s1% of your attack power '
    'becomes spell power for damage and healing, and $s2% of your spell power becomes melee attack power; each counts '
    'the other before its own conversion. Melee critical strike and dodge from Agility follow the Shaman\'s rates.'
    + _FORMS,
    'ruling 105B and clarification 2 = A. Effect 1 (50) is the attack power to spell power percent, effect 2 (50) the '
    'spell power to attack power percent; the server reads both amounts from the aura.',
)
