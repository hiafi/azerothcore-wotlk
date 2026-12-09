"""
Wailing Caverns build WP-KT-WC: the Shared Dream kit's spells (.agents/plans/wailing-caverns-build/
wailing-caverns-build.HANDOFF.md s3.11, s3.10 "Dream", s3.5 rules 77-79; F14-F17, F35; s10 #8 A, #25 A). The slice
219440-219469 (kSpellsKit of modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h; the C++ names are
src/WailingCaverns/FangLordDream.h's KitDreamSpells, pinned both sides by tests/kit_dream_test.cpp and
lib/test_wailing_caverns_kit.py) is KT-WC's, then the orchestrator's:

  219440         Dreaming: the dream's phase (SPELL_AURA_PHASE 261, misc 2; Fitful Dream 57413's phase, never its sleep
                 look SV 12437) and the ghost (Dream State 70766's SV 14991, never its fly aura). The only way into the
                 dream (rule 77): DungeonKit::DreamWorld::Enter has the player cast it on itself, triggered; every end
                 path removes it (the kit's poll, the release sweep, the login / logout / map change / death sweeps).
                 Rule 78's DREAMING: a dream-only shape is eligible `auraSpell 219440 minStacks 1`.
  219441-219443  Dream Overlay: the screen effect worn with Dreaming, one per look (s10 #25 A; the instance's
                 DATA_DREAM_LOOK, `.dbtest wailing dream look <n>`): 282 (the 80% green default), 382 (about 45%),
                 123 (a dark 52%). Hidden; removed with Dreaming.
  219444         Wake: the clean wake's look (SV 58, Restoration_Impact_Base) when a dreamer's job is done.
  219445         Enter the Dream: a human's use of a Dream Portal (go_wc_dwell_object, a DungeonKit::JobObjectAI
                 armed by the kit's DreamPortal): instant, cast on themselves, not triggered; its own hidden 2 s aura
                 is the job's marker (the kit's 250 ms poll counts it and enters them). Bots take a place by a held
                 Soak instead.
  219446         Soothe the Beast: the click job's cast (s10 #8 A): a human clicks a pet's dream twin
                 (npc_spellclick_spells, D7's rows: the twin's entry, this spell, cast_flags 1, user_type 0) and casts
                 it at the twin, 2 s, not triggered (the bar shows; moving or an interrupt breaks it; Druid's Slumber
                 rule 83 does not apply: this is the players' cast). Its hidden 2 s aura on the twin, with the player as
                 caster, is the DungeonKit::ClickJobs marker. SV 6439, Soothe Animal's.
  219447         Step into the Light: the Waking Light's use (Cobrahn heroic, F35: the door back from the dream; the
                 kit's DreamCrossing), like 219445.
  219448-219469  spare

Creatures: none of KT-WC's own; the kit uses S0's 301750 (the bots' Soak anchor) and 301754 (the Fragment of Nightmare,
ScriptName npc_dungeon_kit_carried_unit: the kit's passive, non-regenerating AI). 301755-301759 stay spare.
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR1_NO_THREAT, self_visual
from lib.dsl.registry import spell

from ._common import (
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    PHASE_DREAM,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
)
from ._visuals import (
    DW_GHOST,
    DW_WAKE_CLEAN,
    LS_SOOTHE,
    SCREEN_EFFECT_DREAM,
    SCREEN_EFFECT_DREAM_DARK,
    SCREEN_EFFECT_DREAM_SOFT,
    SCREEN_EFFECTS,
)

_KT = 'Wailing Caverns build, the kit slice (WP-KT-WC)'

SPELL_DREAMING = 219440
SPELL_DREAM_OVERLAY_GREEN = 219441
SPELL_DREAM_OVERLAY_SOFT = 219442
SPELL_DREAM_OVERLAY_DARK = 219443
SPELL_DREAM_WAKE = 219444
SPELL_ENTER_THE_DREAM = 219445
SPELL_SOOTHE_THE_BEAST = 219446
SPELL_STEP_INTO_THE_LIGHT = 219447

KIT_SPELLS = (219440, 219469)                   # WailingCavernsRework.h kSpellsKit
DREAM_OVERLAYS = (SPELL_DREAM_OVERLAY_GREEN, SPELL_DREAM_OVERLAY_SOFT, SPELL_DREAM_OVERLAY_DARK)   # by look 0, 1, 2

USE_MARKER_MS = 2000                    # the portal and light uses' hidden marker (the job polls every 250 ms)
SOOTHE_CAST_MS = 2000                   # s10 #8 A; the bots' held Soak matches (FangLordDream.h SootheJob)
SOOTHE_RANGE_YD = 10.0                  # the kit counts a completion within 10 yd (ClickJobSpec.useRangeYd)

_AURA_SCREEN_EFFECT = 260               # SPELL_AURA_SCREEN_EFFECT (misc = a ScreenEffect.dbc id)
_AURA_PHASE = 261                       # SPELL_AURA_PHASE (misc = the phase mask)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_INTERRUPT_MOVE_INTERRUPT = 13          # InterruptFlags: movement, the interrupt, the auto attack (no pushback)

# Stock icons (Spell.dbc, read 2026-12-08): Dream State 70766 / Dream Portal Visual 70763 carry 2174, Soothe Animal
# 2908 carries 454.
_ICON_DREAM = 2174
_ICON_SOOTHE = 454

_SCREEN_EFFECT_OF = {
    SPELL_DREAM_OVERLAY_GREEN: (SCREEN_EFFECT_DREAM, 'green', 'the default, an 80% green overlay'),
    SPELL_DREAM_OVERLAY_SOFT: (SCREEN_EFFECT_DREAM_SOFT, 'soft', 'about 45%'),
    SPELL_DREAM_OVERLAY_DARK: (SCREEN_EFFECT_DREAM_DARK, 'dark', 'a dark 52%'),
}
assert tuple(_SCREEN_EFFECT_OF[s][0] for s in DREAM_OVERLAYS) == tuple(SCREEN_EFFECTS)

dreaming_219440 = spell(
    id=SPELL_DREAMING, name='Dreaming', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_PHASE, misc_value=PHASE_DREAM,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_DREAM,
    notes=f'{_KT}, F14, rules 77 and 78, ruling 32: the Shared Dream. SPELL_AURA_PHASE (261) with misc {PHASE_DREAM}: '
          'the player\'s phase becomes the dream\'s only (the core ORs a player\'s phase auras, not with 1), a pet '
          'follows its owner, heals and attacks never cross (SpellInfo::CheckTarget). Fitful Dream 57413\'s phase, '
          'never its sleep look (SV 12437, WRONG); the ghost is Dream State 70766\'s SV 14991 (DW_GHOST), never '
          'its fly aura. Cast by the player on itself, triggered, only by DungeonKit::DreamWorld::Enter; removed by '
          'the kit on every end path (the job, the timer, the fight\'s end, evade, reset, the boss\'s death) and swept '
          'at login, logout, map change and death (CHANGE_MAP too); the core drops it at death with the other auras. '
          'Buff, Dispel none, NO_AURA_CANCEL (no early exit), NO_IMMUNITIES. The screen effect is a separate overlay '
          '(219441-219443) so every shape keys on this one id.',
    raw_overrides=kit_raw('Enter the dream.', 'Dreaming: you walk the dream. Only other dreamers can see, heal or help '
                          'you.', instant=True, SpellVisualID_1=DW_GHOST, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG, AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)


def _overlay(spell_id: int):
    screen_effect, key, what = _SCREEN_EFFECT_OF[spell_id]
    return spell(
        id=spell_id, name='Dream Overlay', school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_NO_IMMUNITIES | ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_SCREEN_EFFECT, misc_value=screen_effect,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_DREAM,
        notes=f'{_KT}, s10 #25 A: the Dreaming look "{key}", ScreenEffect {screen_effect} ({what}) through aura 260, '
              'worn with Dreaming 219440 and removed with it (DungeonKit::DreamWorld; the sweeps remove every '
              'variant). The instance\'s look index picks the variant (DATA_DREAM_LOOK; `.dbtest wailing dream look '
              '<n>` swaps it live on the dreamers). Hidden, NO_AURA_CANCEL, CHANGE_MAP.',
        raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                              AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
    )


dream_overlay_green_219441 = _overlay(SPELL_DREAM_OVERLAY_GREEN)
dream_overlay_soft_219442 = _overlay(SPELL_DREAM_OVERLAY_SOFT)
dream_overlay_dark_219443 = _overlay(SPELL_DREAM_OVERLAY_DARK)

dream_wake_219444 = self_visual(
    SPELL_DREAM_WAKE, 'Wake', DW_WAKE_CLEAN,
    f'{_KT}, rule 77: the clean wake\'s look (SV 58, Restoration_Impact_Base, DW_WAKE_CLEAN) the dreamer casts on '
    'itself when the dream\'s job is done or it steps back through a door (DungeonKit::CleanWake); a timer, death or '
    'the fight\'s end wakes without it.',
    icon=_ICON_DREAM, school=School.NATURE,
)


def _use(spell_id: int, name: str, notes: str):
    return spell(
        id=spell_id, name=name, school=School.NATURE, dispel=0, mechanic=0,
        attributes=ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
        category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=USE_MARKER_MS,
        effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                        implicit_target_a=TARGET_UNIT_CASTER)],
        spell_icon_id=_ICON_DREAM, notes=notes,
        raw_overrides=kit_raw(instant=True, StartRecoveryCategory=0, StartRecoveryTime=0, InterruptFlags=0,
                              AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
    )


enter_the_dream_219445 = _use(
    SPELL_ENTER_THE_DREAM, 'Enter the Dream',
    f'{_KT}, F16, rule 77, s10 #8 A: a human\'s use of a Dream Portal (GO 301540 / 301541, go_wc_dwell_object, a '
    'DungeonKit::JobObjectAI armed by the kit\'s DreamPortal): instant, cast on themselves, not triggered, no global '
    'cooldown. Its own hidden 2 s DUMMY aura is the job\'s marker: the kit\'s 250 ms poll finds it on a player within '
    '8 yd of the portal, removes it and enters them (Dreaming 219440) while places are left. Humans alone for the '
    'first 3 s; bots take a place by a held Soak on anchor 301750 (ranged DPS first, never the tank or the only '
    'healer).',
)

soothe_the_beast_219446 = spell(
    id=SPELL_SOOTHE_THE_BEAST, name='Soothe the Beast', school=School.NATURE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY, cast_time_ms=SOOTHE_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0,
    mana_cost_pct=0, range_yards=SOOTHE_RANGE_YD, duration_ms=USE_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_SOOTHE,
    notes=f'{_KT}, F17, s10 #8 A: the creature-click job (DungeonKit::ClickJobs). A dreaming human clicks a pet\'s '
          'dream twin (D7\'s npc_spellclick_spells rows: the twin, this spell, cast_flags 1 = the clicker casts at '
          'the twin, user_type 0; the kit sets UNIT_NPC_FLAG_SPELLCLICK on the twin while the job is open) and casts '
          'this at it: 2 s, not triggered, the bar shows, moving or an interrupt breaks it (InterruptFlags 13, no '
          'pushback). Its hidden 2 s DUMMY aura on the twin, the player as caster, is the marker the kit polls; the '
          'kit counts it within 10 yd and calls D7\'s onDone (the pet\'s sleep is D7\'s spell). Dreaming bots hold a '
          '2 s Soak on the twin instead. TARGET_UNIT_TARGET_ANY (no friend or foe check: the twin only needs to be '
          'selectable). Soothe Animal 2908\'s visual SV 6439 (LS_SOOTHE) and icon.',
    raw_overrides=kit_raw('Soothe a beast of the dream.', InterruptFlags=_INTERRUPT_MOVE_INTERRUPT,
                          SpellVisualID_1=LS_SOOTHE, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

step_into_the_light_219447 = _use(
    SPELL_STEP_INTO_THE_LIGHT, 'Step into the Light',
    f'{_KT}, F35 (Lord Cobrahn heroic, D3): a dreaming human\'s use of the Waking Light (a phase 2 job object on the '
    'portal\'s spot, the kit\'s DreamCrossing): instant, cast on themselves, not triggered, no global cooldown; its '
    'own hidden 2 s DUMMY aura is the marker; the kit wakes them (a clean wake) and D3\'s onCross cleanses Deep '
    'Terrors and sends the Shudder.',
)
