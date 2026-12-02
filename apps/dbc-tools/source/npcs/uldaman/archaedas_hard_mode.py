"""
Uldaman build WP-D9H: The Makers' Lights, Archaedas's heroic hard mode (.agents/plans/uldaman-build/
uldaman-build.HANDOFF.md s3.5 row D9H, s3.7; build spec docs/dungeons/uldaman-rework.md "Hard mode: The Makers'
Lights", HM1-HM4, rulings 32, 33, 37). WP-D9H owns this file (its spells: kSpellsHardMode 215120-215159 of
modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h only; ArchaedasHardModeLogic.h names the same ids and holds
every number; Archaedas's texts 7-10 are the core SQL rev rev_archaedas_hard_mode_uldaman.sql). The C++ is
archaedas_hard_mode.cpp, the package D9's ArchaedasFight.h builds at an armed heroic pull. It reuses, as they are, D3's
Makers' Lights spells (ironaya.py: the Infusion auras 214820 / 214821 and the hammer's hits and looks 214830-214835,
the same for every owner) and D9's lane hit 215071 (the colored lanes are D9's lanes with an eligibility).

- 301256 the wall stalker (no script: the kit's FrontDirector summons it and moves it by spline): one earthen of the
  Wall of Stone (HM4), a passive helper (KIT_HELPER: not selectable, not attackable, no loot, no XP) wearing the
  Custodian's stone dwarf (display 6025, V's DISPLAY_CUSTODIAN) and the ring of its segment's color (215122 / 215123).
  Summoned on heroic only (the hard mode): level 60, no heroic template (WP-H: do not list it in `extra=`).

Spells (every player hit ignores the caster's modifiers and is never reflected or redirected: rule 2; percents are of
the reference row, the tank row on the tank: rule 17). The kick table (s7 #9 A): nothing of the hard mode can be
kicked; its hammers have no bar (ruling 33: on top of Tremor). The dispel table (s7 #10 A): nothing of the hard mode is
dispellable.

  215120  Light of the Makers      HM2 a Holy marcher's glow (AddAura on the statue; SV 90803, V's AR_GLOW_HOLY)
  215121  Light of the Makers      HM2 an Arcane marcher's glow (SV 90804, AR_GLOW_ARCANE)
  215122  Light of the Makers      HM2 / HM4 the Holy ring on a marcher and on a Holy segment's earthen (SV 90614)
  215123  Light of the Makers      HM2 / HM4 the Arcane ring (SV 90657)
  215124  Wall of Stone            HM4 the wall's hit on the other color's segments (resolve copy, Physical)
  215125-215159 spare.

Looks (V, s3.10, _visuals.py): the Infusion pair (the tint and the Odyn rings) on the walkers, as V lists for the
hard mode; never a WRONG look (SV 5600, 13069, 10942).
"""

from lib.dsl import AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    kit_raw,
    resolve_copy,
)
from ._visuals import (
    AR_GLOW_ARCANE,
    AR_GLOW_HOLY,
    AR_RING_ARCANE,
    AR_RING_HOLY,
    DISPLAY_CUSTODIAN,
)

_D9H = 'Uldaman build WP-D9H (The Makers\' Lights)'

# --- constants (ArchaedasHardModeLogic.h; lib/test_uldaman_hard_mode.py pins each against the header) -----------------

WALL_STALKER = 301256               # UldamanRework.h NPC_WALL_STALKER
WALL_HIT_PCT = 80                   # Tune::kWallHitPct (H)

_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

# Stock icons (Spell.dbc SpellIconID of the named spell, read from the stock DBC; ironaya.py's and archaedas.py's)
_ICON_BLESSING_OF_WISDOM = 306      # Blessing of Wisdom 19742 (Holy, the Infusion's icon)
_ICON_ARCANE_INTELLECT = 125        # Arcane Intellect 1459 (Arcane)
_ICON_TRAMPLE = 168                 # Trample 5568

# --- the creature ----------------------------------------------------------------------------------------------------

wall_stalker_301256 = creature_template(
    WALL_STALKER, 'Wall of Stone', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(WALL_STALKER, display_id=DISPLAY_CUSTODIAN)


# --- helpers ---------------------------------------------------------------------------------------------------------

def _light(spell_id: int, color: str, visual: int, what: str, icon: int, school: School):
    """A lasting look: a DUMMY aura on a walker (AddAura by Archaedas on a marcher; a wall earthen casts it on itself),
    its visual's state plays while it lasts (until removed: the package strips it when the marcher leaves its lane or
    the encounter ends; the wall's earthen despawns). NO_IMMUNITIES (a woken statue is immune to everything else), not
    dispellable, gone on a map change."""
    return spell(
        id=spell_id, name='Light of the Makers', school=school, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
        mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=icon,
        notes=f'{_D9H}: {what}. A look only: the registry reads the players\' Infusion auras (214820 / 214821), never '
              f'this one. {color}.',
        raw_overrides=kit_raw('', '', instant=True, SpellVisualID_1=visual, AttributesEx=ATTR1_NO_THREAT,
                              AttributesEx4=ATTR4_NO_CAST_LOG, AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


# --- HM2 colored marchers (and HM4's segments) ------------------------------------------------------------------------

marcher_glow_holy_215120 = _light(
    215120, 'Holy', AR_GLOW_HOLY,
    'HM2, a Holy marcher\'s glow (the hands and a gold body tint, SV 90803) beside its ring 215122: a Holy player '
    'walks through its lane safely and stops it at a touch; it crushes everyone else',
    _ICON_BLESSING_OF_WISDOM, School.HOLY,
)
marcher_glow_arcane_215121 = _light(
    215121, 'Arcane', AR_GLOW_ARCANE,
    'HM2, an Arcane marcher\'s glow (a violet body tint, SV 90804) beside its ring 215123',
    _ICON_ARCANE_INTELLECT, School.ARCANE,
)
makers_ring_holy_215122 = _light(
    215122, 'Holy', AR_RING_HOLY,
    'HM2 / HM4, the Holy ring (the Odyn yellow ring, SV 90614, the players\' Holy Infusion mark): on a Holy marcher, '
    'and on each earthen of a Wall of Stone\'s Holy segment (the wall stalker 301256, the kit\'s colored carriers)',
    _ICON_BLESSING_OF_WISDOM, School.HOLY,
)
makers_ring_arcane_215123 = _light(
    215123, 'Arcane', AR_RING_ARCANE,
    'HM2 / HM4, the Arcane ring (the Odyn purple ring, SV 90657): an Arcane marcher, an Arcane segment\'s earthen',
    _ICON_ARCANE_INTELLECT, School.ARCANE,
)

# --- HM4 the Wall of Stone -------------------------------------------------------------------------------------------

wall_hit_215124 = resolve_copy(
    215124, 'Wall of Stone', School.NORMAL, 'The earthen wall crushes you.',
    f'{_D9H}, HM4: from 25%, every 8 s a wall of earthen sweeps the chamber from one side, then the other, made of 4 '
    'yd Holy and Arcane segments drawn on the start line 3 s ahead (two registry line fronts, one per color, each '
    'gapped at its own color\'s segments): a player in a segment of the other color takes 80% of the reference row '
    '(the tank row on the tank) and is knocked forward, never off the floor (the script). No Weakened (SP Penalty: the '
    'knockback). Registry tag 123. Copy of the resolve spell 205001 (Physical).',
    icon=_ICON_TRAMPLE,
)
