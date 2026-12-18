"""
Maraudon build D4, Meshlok the Harvester, the rare (12237) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5
D4, s3.6; build spec docs/dungeons/maraudon-rework.md). WP-D4 owns this file: its spells sit in 222510-222549, its
creatures in 302054-302059 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12237 Meshlok the Harvester: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -231 (stock until D4 writes row 1979 and passes immunity=IMMUNITY_MESHLOK here),
  INSTANCE_BIND with both assist flags, detection 12): warrior 46 base 1,919 x 67.744 = 130,001; the stock
  DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it twice): a
  WP adds its columns to this call.

His 15% roll is the instance's (s7 #13 A, saved once per instance), not this file's. The S0 rev moves his spawn to
ruling 5's point and deletes his stock 85% despawn row.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

MESHLOK = 12237

meshlok_12237 = creature_template_columns(MESHLOK, **boss_binding(MESHLOK))
