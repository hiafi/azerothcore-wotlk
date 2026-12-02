"""
Uldaman build WP-S0: the instance's own ids (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md s3.2, s3.3,
s7 #5 A). The shared slice 214720-214739 (kSpellsShared of modules/mod-dungeon-bosses src/Uldaman/UldamanRework.h) is
S0's, then the orchestrator's:

  214720         reserved: a script-applied Weakened copy (s3.5 rule 22), if a WP needs one beyond the registry's own
  214721         Stoned: the reworked Stone Keepers' and Archaedas's stone (UldamanRework.h SPELL_STONED_COPY; F-2e
                 moved it here from D8's 215031 so both share it). A copy of the stock Stoned 10255 (a DUMMY aura, SV
                 1845, the dark gray tint) with mechanic 0 and NO_IMMUNITIES, bound to the same stock AuraScript
                 spell_uldaman_stoned_aura (apply: passive and immune to all; remove: aggressive). 10255's
                 EffectMechanic is FREEZE (13), which the stun-immune set 1972 holds (RB-5): AddAura refused it, so a
                 reworked Keeper would sleep awake and Archaedas was never stone before the altar (R-2-S3). The earthen
                 walkers keep 10255 (their addon aura; their sets let it through).
  214722-214739  spare

The Stone Keepers' encounter credit (1115 / 1123, creditType 1: the four Keepers share
entry 4857, so a kill credit would land on the first death) is spell 215030, the first of D8's slice: D8 declares it
(a server-side DUMMY never cast, the Zul'Farrak 213840 shape) and the instance credits it at slot 8 DONE
(DungeonKit::CreditEncounterBySpell); WP-H names it on the rows. Every other encounter is a kill credit on its boss:
547 Revelosh, 548 Baelog (the Lost Dwarves), 549 Ironaya, 1114 the Obsidian Sentinel (new), 551, 552, 553, 554.
Slot 9 (the Makers' Lights kill) has no DBC row: the instance writes it inside Archaedas's DONE.

The skeleton's other data (the S0 rev, data/sql/updates/pending_db_world/rev_skeleton_uldaman.sql): the section 1
bosses' SmartAI dropped, the Keystone's walk row dropped (Ironaya stays in her chamber, s7 #13 B), the Ambusher and
Steward patrols stopped (s7 #19 A). The checkpoint rows are mod-dungeon-checkpoint's
(u_dungeon_checkpoint_2026_11_27_00.sql, applied by hand).
"""

from lib.dsl import RANGE_SELF, AuraType, Effect, EffectType, School
from lib.dsl.dungeon_kit import ATTR1_NO_THREAT
from lib.dsl.registry import scripted_by, spell

from ._common import ATTR0_NO_IMMUNITIES, ATTR4_NO_CAST_LOG, TARGET_UNIT_CASTER, kit_raw
from ._visuals import SK_DORMANT

_S0 = 'Uldaman build, the shared slice (F-2e)'
_STONED_SCRIPT = 'spell_uldaman_stoned_aura'    # the stock AuraScript of instance_uldaman.cpp (kept: rule 41)
_ICON_STONED = 220                              # Stoned 10255 (Spell.dbc SpellIconID, stock DBC 2026-11-27)
_ATTR0_NO_AURA_CANCEL = 0x80000000
_ATTR5_DO_NOT_DISPLAY_DURATION = 0x00000400
_AURA_INTERRUPT_CHANGE_MAP = 0x00080000

stoned_214721 = spell(
    id=214721, name='Stoned', school=School.NORMAL, dispel=0, mechanic=0,
    attributes=ATTR0_NO_IMMUNITIES | _ATTR0_NO_AURA_CANCEL, cast_time_ms=0, cooldown_ms=0, category_cooldown_ms=0,
    mana_cost=0, mana_cost_pct=0, range_yards=RANGE_SELF, duration_ms=-1,
    effects=[Effect(type=EffectType.APPLY_AURA, apply_aura=AuraType.DUMMY, base_points=0,
                    implicit_target_a=TARGET_UNIT_CASTER)],
    spell_icon_id=_ICON_STONED,
    notes=f'{_S0}: the dormant stone of the reworked Stone Keepers (a sleeper, cast on itself at its reset and kept '
          'every second while it sleeps; removed when its core arrives) and of Archaedas (AddAura at his reset; '
          'removed 4 s after the altar\'s pull), rule 41. A copy of Stoned 10255 (DUMMY, SV 1845, the dark gray tint), '
          'bound to the same stock AuraScript spell_uldaman_stoned_aura (apply: passive and immune to all; remove: '
          'aggressive). The stock row\'s EffectMechanic is FREEZE (13), which the stun-immune set 1972 (s7 #10 A) '
          'holds, so both bosses refused it (RB-5, R-2-S3): the copy has mechanic 0 and NO_IMMUNITIES. The earthen '
          'walkers keep 10255. Never on a player; gone on a map change.',
    raw_overrides=kit_raw('Turned to stone until the Makers call.', 'Stone.', instant=True,
                          SpellVisualID_1=SK_DORMANT, AttributesEx=ATTR1_NO_THREAT, AttributesEx4=ATTR4_NO_CAST_LOG,
                          AttributesEx5=_ATTR5_DO_NOT_DISPLAY_DURATION,
                          AuraInterruptFlags=_AURA_INTERRUPT_CHANGE_MAP),
)
scripted_by(stoned_214721, _STONED_SCRIPT)
