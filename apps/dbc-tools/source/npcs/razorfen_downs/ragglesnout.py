"""
Razorfen Downs build D5, Ragglesnout, the rare (7354)
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D5, s3.6; build spec
docs/dungeons/razorfen-downs-rework.md). WP-D5 owns this file: its spells sit in 221880-221899, its creatures in 301988
(modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7354 Ragglesnout, the rare: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): mage
  37 base 970 x 82.475 = 80,001; the stock DamageModifier, level, rare elite rank and faction 152 stay. One
  creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call.

His 30% roll is the instance's (s7 #17 A, saved once per instance), not this file's.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

RAGGLESNOUT = 7354

ragglesnout_7354 = creature_template_columns(RAGGLESNOUT, **boss_binding(RAGGLESNOUT))
