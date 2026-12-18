"""
Maraudon build D2, Razorlash (12258) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D2, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D2 owns this file: its spells sit in 222370-222439, its creatures in 302038-302045
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12258 Razorlash: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 46 base 1,919 x 104.221 = 200,001; the
  stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it
  twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

RAZORLASH = 12258

razorlash_12258 = creature_template_columns(RAZORLASH, **boss_binding(RAZORLASH))
