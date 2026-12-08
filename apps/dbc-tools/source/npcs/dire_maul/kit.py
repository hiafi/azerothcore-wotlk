"""
Dire Maul build WP-KT-DM: the kit's ids (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md s3.11; F36, F52).
The kit slice 217220-217249 (kSpellsKit of modules/mod-dungeon-bosses src/DireMaul/DireMaulRework.h; the C++ names
are DireMaulKitLogic.h's) is KT-DM's, then the orchestrator's:

  217220         Turned: the Nightmare Grove's mind control (AZ14, rule 59, s7 #29 A). D4H's Alzzin casts it at 100
                 Corruption through DireMaulRework::TurnedTemplate (DungeonKit::TurnedSet): charmed until the group
                 beats the player down to half health (the kit's poll and floor hook), 90% less damage taken, the
                 Wildspawn Satyr's look (TRANSFORM to creature 11451, display 11345: hub gap 12, F37, V's
                 CREATURE_TURNED). The bots read it as a turned teammate (the descriptor's hostilePlayerAuras).
  217221-217224  spare
  217225         Forge the Chain: the human's 5 s use of a dark pylon (IM9, F52), cast on themselves from the pylon's
                 gossip (go_dm_dwell_object, DungeonKit::JobObjectAI). Not triggered: the bar shows, moving or an
                 interrupt breaks it. Its completion triggers 217226.
  217226         Forged: the hidden 2 s marker a completed Forge leaves on the player; the job's poll reads it
                 (DungeonKit::ObjectJobs) and calls D9H's onDone.
  217227-217249  spare

Creature 301621 is the Dwell Point, the invisible anchor of the bots' held Soak on a named pylon (the shared range
301620-301629 is S0's and KT-DM's; S0 took 301620).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR0_DO_NOT_DISPLAY, ATTR1_NO_THREAT, ATTR2_IGNORE_LINE_OF_SIGHT, ATTR3_ALWAYS_HIT
from lib.dsl.registry import creature_model, creature_template, spell

from ._common import (
    ATTR0_AURA_IS_DEBUFF,
    ATTR0_NO_IMMUNITIES,
    ATTR4_NO_CAST_LOG,
    DISPLAY_INVISIBLE_STALKER,
    KIT_HELPER,
    TARGET_UNIT_CASTER,
    TARGET_UNIT_TARGET_ANY,
    kit_raw,
)
from ._visuals import CREATURE_TURNED

_KT = 'Dire Maul build, the kit slice (WP-KT-DM)'

SPELL_KIT_TURNED = 217220
SPELL_KIT_FORGE = 217225
SPELL_KIT_FORGED = 217226
NPC_KIT_DWELL_POINT = 301621

FORGE_CAST_MS = 5000                    # DireMaulKitLogic.h kForgeDwellMs (the bots' hold matches the human's cast)
FORGED_MARKER_MS = 2000

_AURA_MOD_CHARM = 6                     # SPELL_AURA_MOD_CHARM (SpellAuraDefines.h)
_SCHOOL_MASK_ALL = 127
_ATTR0_NO_AURA_CANCEL = 0x80000000
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000
_INTERRUPT_MOVE_INTERRUPT = 13     # InterruptFlags: movement, the interrupt, the auto attack (no pushback: 5 s flat)

_ICON_BRAIN_WASH = 99                   # Brain Wash 24261 (Jin'do's charm, the precedent)
_ICON_ARCANE_CHANNEL = 81              # Arcane Bubble 9438 (the arcane look; an existing icon)
_SV_MIND_CONTROL = 3699                 # Mind Control 15690's visual (Jin'do's JD_CHARM, the precedent)

turned_217220 = spell(
    id=SPELL_KIT_TURNED, name='Turned', school=School.SHADOW, dispel=0, mechanic=0,
    attributes=ATTR0_AURA_IS_DEBUFF | ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0,
    category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0, range_yards=100.0, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=_AURA_MOD_CHARM, base_points=99,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.MOD_DAMAGE_PERCENT_TAKEN, base_points=-91,
                    misc_value=_SCHOOL_MASK_ALL, implicit_target_a=TARGET_UNIT_TARGET_ANY),
             Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.TRANSFORM, misc_value=CREATURE_TURNED,
                    implicit_target_a=TARGET_UNIT_TARGET_ANY)],
    spell_icon_id=_ICON_BRAIN_WASH,
    notes=f'{_KT}, F36, AZ14 (rule 59, s7 #29 A): a player at 100 Corruption is Alzzin\'s until the group beats them '
          'down to half health: MOD_CHARM (BasePoints 99 + DieSides 1: up to level 100), cast by Alzzin so the core\'s '
          'charm AI fights for him; 90% less damage taken (MOD_DAMAGE_PERCENT_TAKEN -90, all schools); the Wildspawn '
          'Satyr\'s look (TRANSFORM to creature 11451, display 11345). One aura for all three, so they last exactly as '
          'long as the charm. Released by the kit (DungeonKit::TurnedSet): at half health (a 250 ms poll and a unit '
          'hook that stops any hit at the line), or at the fight\'s end; all players Turned ends the attempt. Not '
          'channeled (one caster holds many: Jin\'do\'s Brain Wash precedent). Mechanic none, Dispel none, '
          'NO_IMMUNITIES: no trinket, Freedom or dispel breaks it. Arugal 206069 and Brain Wash 216140 are the '
          'precedents (this repository). Mind Control 15690\'s SV 3699.',
    raw_overrides=kit_raw('Turned by the Nightmare Grove: fights for Alzzin until beaten down to half health.',
                          'Turned: fighting for Alzzin. Damage taken reduced by 90%.', CastingTimeIndex=1,
                          SpellVisualID_1=_SV_MIND_CONTROL, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx2=ATTR2_IGNORE_LINE_OF_SIGHT, AttributesEx3=ATTR3_ALWAYS_HIT,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)

forge_the_chain_217225 = spell(
    id=SPELL_KIT_FORGE, name='Forge the Chain', school=School.ARCANE, dispel=0, mechanic=0, attributes=0,
    cast_time_ms=FORGE_CAST_MS, cooldown_ms=0, category_cooldown_ms=0, mana_cost=0, mana_cost_pct=0,
    range_yards=RANGE_SELF, duration_ms=0,
    effects=[Effect(type=EffectType.TRIGGER_SPELL, trigger_spell=SPELL_KIT_FORGED,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE_CHANNEL,
    notes=f'{_KT}, F52, IM9 (Chain Him Yourselves): the human\'s 5 s use of a dark pylon. The pylon\'s gossip '
          '(go_dm_dwell_object, a DungeonKit::JobObjectAI armed by D9H\'s DungeonKit::ObjectJobs) makes the player '
          'cast it on themselves, not triggered: the bar shows; moving or an interrupt breaks it, damage never pushes it '
          'back (InterruptFlags 13). Finished, it triggers the marker 217226; the job\'s poll finds the marker on a player '
          'who used that pylon and is within 8 yd of it and forges the chain (D9H\'s onDone). Bots do the same job as '
          'a held 5 s Soak at the pylon (anchor 301621). The Scarlet Monastery gravestones\' Disturb the Grave 212487 '
          'is the pattern (this repository).',
    raw_overrides=kit_raw('Forge a chain of arcane force at the pylon.',
                          InterruptFlags=_INTERRUPT_MOVE_INTERRUPT, AttributesEx=ATTR1_NO_THREAT,
                          AttributesEx4=ATTR4_NO_CAST_LOG),
)

forged_217226 = spell(
    id=SPELL_KIT_FORGED, name='Forged', school=School.ARCANE, dispel=0, mechanic=0,
    attributes=ATTR0_DO_NOT_DISPLAY | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=FORGED_MARKER_MS,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_ARCANE_CHANNEL,
    notes=f'{_KT}, F52: the hidden 2 s DUMMY marker a finished Forge the Chain 217225 leaves on the player. '
          'DungeonKit::ObjectJobs polls it every 250 ms on the pylon\'s users and removes it when it counts the job. '
          'No effect, not shown.',
    raw_overrides=kit_raw(instant=True, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG),
)

dwell_point_301621 = creature_template(
    NPC_KIT_DWELL_POINT, 'Dwell Point', **{**KIT_HELPER, 'minlevel': 60, 'maxlevel': 60, 'rank': 0, 'unit_class': 1},
)
creature_model(NPC_KIT_DWELL_POINT, display_id=DISPLAY_INVISIBLE_STALKER)
