"""
Razorfen Downs build D3, Mordresh Fire Eye (7357) (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md
s3.5 D3, s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D3 owns this file: its spells sit in
221760-221819, its creatures in 301979-301981 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7357 Mordresh Fire Eye: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): mage 37
  base 970 x 90.722 = 88,001; the stock DamageModifier, level and faction 152 stay. One creature_template_columns call
  per entry (never declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

MORDRESH = 7357

mordresh_fire_eye_7357 = creature_template_columns(MORDRESH, **boss_binding(MORDRESH))
