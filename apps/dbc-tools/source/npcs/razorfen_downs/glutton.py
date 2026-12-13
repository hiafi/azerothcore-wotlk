"""
Razorfen Downs build D4, Glutton (8567) (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D4,
s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D4 owns this file: its spells sit in 221820-221879, its
creatures in 301982-301987 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 8567 Glutton: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows), the
  s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 37 base 1,336
  x 92.815 = 124,001; the stock DamageModifier, level and faction 152 stay. One creature_template_columns call per entry
  (never declare it twice): a WP adds its columns to this call.

The S0 rev removes his stock patrol path (s7 #19: he stands at his spawn).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

GLUTTON = 8567

glutton_8567 = creature_template_columns(GLUTTON, **boss_binding(GLUTTON))
