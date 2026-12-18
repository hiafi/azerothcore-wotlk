"""
Maraudon build D3, Lord Vyletongue (12236) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D3, s3.6; build
spec docs/dungeons/maraudon-rework.md). WP-D3 owns this file: its spells sit in 222440-222509, its creatures in
302046-302053 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12236 Lord Vyletongue: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1972, INSTANCE_BIND with both assist flags, detection 12): warrior 44 base 1,782 x 87.543 =
  156,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

VYLETONGUE = 12236

lord_vyletongue_12236 = creature_template_columns(VYLETONGUE, **boss_binding(VYLETONGUE))
