"""
Maraudon build D6, Rotgrip (13596) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D6, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D6 owns this file: its spells sit in 222620-222689, its creatures in 302070-302075
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 13596 Rotgrip: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062 x 121.242 = 250,001; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): a WP adds its columns to this call.

The S0 rev moves his spawn to ruling 3's point (MovementType 0, path 890020 out).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

ROTGRIP = 13596

rotgrip_13596 = creature_template_columns(ROTGRIP, **boss_binding(ROTGRIP))
