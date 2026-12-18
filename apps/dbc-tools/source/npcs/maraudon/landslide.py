"""
Maraudon build D7, Landslide (12203) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D7, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D7 owns this file: its spells sit in 222690-222759, its creatures in 302076-302083
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12203 Landslide: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062 x 82.445 = 170,002; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

LANDSLIDE = 12203

landslide_12203 = creature_template_columns(LANDSLIDE, **boss_binding(LANDSLIDE))
