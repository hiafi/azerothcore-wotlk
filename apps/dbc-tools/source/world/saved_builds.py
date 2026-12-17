"""
The saved builds swap cast (Class Advancement UI H5, `.agents/plans/classless-ui/h5-census/H5-BUILD-SPEC.md` "The
spell"; rulings 152A, 154A, 160B, open decision 164).

A player swaps saved builds from the Class Advancement window (the CBLD "LOAD;<id>" message). The server casts
"Change Build" on the player (`src/server/scripts/Custom/custom_saved_builds.cpp`); the player never learns it. Its
SpellScript (`spell_custom_change_build`) checks the swap rules again in OnCheckCast and loads the build on hit; the
build to load lives in memory on the server, so a cast without one does nothing.

A copy of stock Activate Secondary Spec 63644 for its look and rules, through this pipeline so the client's Spell.dbc
knows it and the stock cast bar shows (a server-only spell_dbc row gets no bar): SpellVisual 12369, icon 2970, a 5 s
cast (CastingTimeIndex 6; H5 ruling 164A), InterruptFlags 0xF (moving cancels, damage pushes back), not in combat
(SPELL_ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL: entering combat fails it at the end), hidden from the spellbook and aura bar
(DO_NOT_DISPLAY), on self. Its effect is SCRIPT_EFFECT, never 162 (TALENT_SPEC_SELECT), so Player::ActivateSpec can
never run from it. Left out of the copy: 63644's IS_CHANNELED bit (a plain cast) and NOT_IN_ARENA_OR_RATED_BATTLEGROUND
(H5 ruling 167A: the arena waiting room allows a swap, a running match refuses it in the script).

Id: `reservations.saved_builds` in ids.yaml, 222210 (222211-222219 spare); the core names it in custom_saved_builds.cpp
(SPELL_CHANGE_BUILD).
"""

from lib.dsl import RANGE_SELF, Effect, EffectType, School
from lib.dsl.dungeon_kit import kit_raw
from lib.dsl.registry import scripted_by, spell

SPELL_CHANGE_BUILD = 222210
SCRIPT_NAME = 'spell_custom_change_build'

_TARGET_UNIT_CASTER = 1
_CAST_INDEX_5S = 6           # SpellCastTimes.dbc: 5,000 ms (stock Activate Spec)
_VISUAL_ACTIVATE_SPEC = 12369
_ICON_ACTIVATE_SPEC = 2970

_ATTR0_DO_NOT_DISPLAY = 0x00000080
_ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL = 0x10000000
_ATTR1_NO_REDIRECTION = 0x00000008
_ATTR1_NO_REFLECTION = 0x00000080
_ATTR1_NO_AUTOCAST_AI = 0x00020000
_ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
_INTERRUPT_MOVEMENT_PUSHBACK_KICK = 0xF

_DESCRIPTION = 'Load another of your saved builds: its talents, abilities, stat focus, glyphs and action bars.'

change_build = spell(
    id=SPELL_CHANGE_BUILD, name='Change Build', school=School.NORMAL,
    attributes=_ATTR0_DO_NOT_DISPLAY | _ATTR0_NOT_IN_COMBAT_ONLY_PEACEFUL, cast_time_ms=5000, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.SCRIPT_EFFECT, implicit_target_a=_TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ACTIVATE_SPEC,
    notes='Classless UI H5 saved builds: the swap cast; custom_saved_builds.cpp casts it and its SpellScript loads '
          'the pending build (a copy of 63644 without effect 162).',
    raw_overrides=kit_raw(_DESCRIPTION, CastingTimeIndex=_CAST_INDEX_5S,
                          InterruptFlags=_INTERRUPT_MOVEMENT_PUSHBACK_KICK,
                          AttributesEx=_ATTR1_NO_REDIRECTION | _ATTR1_NO_REFLECTION | _ATTR1_NO_AUTOCAST_AI,
                          AttributesEx3=_ATTR3_IGNORE_CASTER_MODIFIERS,
                          SpellVisualID_1=_VISUAL_ACTIVATE_SPEC),
)
scripted_by(change_build, SCRIPT_NAME)
