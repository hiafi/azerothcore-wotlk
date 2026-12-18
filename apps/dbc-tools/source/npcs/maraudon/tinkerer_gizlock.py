"""
Maraudon build D8, Tinkerer Gizlock (13601) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D8, s3.6; build
spec docs/dungeons/maraudon-rework.md). WP-D8 owns this file: its spells sit in 222760-222829, its creatures in
302084-302091 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 13601 Tinkerer Gizlock: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -65 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062
  x 111.543 = 230,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per
  entry (never declare it twice): a WP adds its columns to this call.

The S0 rev moves his spawn to ruling 6's point and hides the four Diemetradons there (spawnMask 0).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

GIZLOCK = 13601

tinkerer_gizlock_13601 = creature_template_columns(GIZLOCK, **boss_binding(GIZLOCK))
