"""
Classless enchants W9, Oracle of the Eclipse: the spells
(`.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md` section 4, Oracle of the Eclipse (Holy
Paladin x Restoration Shaman)). Ids, numbers and definitions: `lib/mystic_enchants_w9/oracle_of_the_eclipse.py`. Shared
pieces: `lib/mystic_enchants_kit.py`. Scripts: `src/server/scripts/Custom/custom_enchant_oracle_of_the_eclipse.cpp`.

- 227920: the hidden aura of the slotted enchant. Its spell_proc row is every beneficial magic spell the player casts
  (family 0, since Holy Light and Healing Wave are two families); the script keeps Holy Light 635, Healing Wave 331 and
  their taught twins. Its removal takes the active side and what it gave away.
- 227921 Lunar Oracle: entered by Holy Light, 15 sec; the script gives 3 charges of Tidal Waves 202669.
- 227922 Solar Oracle: entered by Healing Wave, 15 sec; the script gives Light's Grace 201223 and 201226.
  The rules (one side at a time, each once per 30 sec) are `MysticEnchants::Eclipse`'s with their own limits, so a druid's
  Eclipse and these never block each other.
"""

from lib import mystic_enchants_kit as kit
from lib.dsl import AuraType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import custom_attr, procs_on, scripted_by, spell
from lib.mystic_enchants_w9 import oracle_of_the_eclipse as P

PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS = 0x4000
PROC_SPELL_PHASE_CAST = 0x1


def _side(spell_id: int, name: str, school: School, icon: int, visual: int, starter: str, gift: str, other: str):
    """A side: a visible marker the scripts read. Not cancelable: ending one early would open the other sooner."""
    text = f'{starter} gave you {gift}. {other} cannot start while this is active.'
    side = spell(
        id=spell_id, name=name, school=school, attributes=kit.ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=0.0, duration_ms=P.SIDE_DURATION_S * 1000,
        effects=[kit.self_aura(AuraType.DUMMY, 0)], spell_icon_id=icon,
        notes=f'Classless enchants W9, Oracle of the Eclipse: {name}, entered by {starter} at the cast '
              '(MysticEnchants::OracleOfTheEclipse::TryEnter). A marker with no effect of its own; the script gives '
              f'{gift}. Family 0, no class mask, not cancelable, not saved, gone on death and with the enchant aura.',
        raw_overrides=kit_raw(
            text, text, instant=True, AttributesEx=kit.ATTR1_NO_THREAT,
            AttributesEx3=kit.ATTR3_SUPPRESS_CASTER_PROCS, ProcChance=101, SpellVisualID_1=visual),
    )
    custom_attr(side, kit.ATTR0_CU_AURA_CANNOT_BE_SAVED)
    return side


lunar_oracle_227921 = _side(
    P.SPELL_LUNAR_ORACLE, 'Lunar Oracle', School.ARCANE, P.ICON_LUNAR, P.VISUAL_LUNAR, 'Holy Light',
    f'{P.TIDAL_WAVES_CHARGES} charges of Tidal Waves', 'Solar Oracle')
solar_oracle_227922 = _side(
    P.SPELL_SOLAR_ORACLE, 'Solar Oracle', School.NATURE, P.ICON_SOLAR, P.VISUAL_SOLAR, 'Healing Wave',
    "Light's Grace", 'Lunar Oracle')

oracle_of_the_eclipse_227920 = kit.enchant_aura(
    P.SPELL_ORACLE_OF_THE_ECLIPSE_AURA, 'Oracle of the Eclipse', P.ENCHANTS[0].clauses[0].text, icon=P.ICON,
    school=School.HOLY | School.NATURE,
    notes='Classless enchants W9, Oracle of the Eclipse: the slotted enchant aura (hidden, never saved).',
)
scripted_by(oracle_of_the_eclipse_227920, 'spell_custom_oracle_of_the_eclipse')
# The CAST phase: one event per cast, none for a refused one. No attribute for triggered casts: they enter nothing.
procs_on(oracle_of_the_eclipse_227920, PROC_FLAG_DONE_SPELL_MAGIC_DMG_CLASS_POS,
         spell_phase_mask=PROC_SPELL_PHASE_CAST, chance=100)
