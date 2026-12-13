"""
Razorfen Downs build D2, Tuten'kash (7355) (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D2,
s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D2 owns this file: its spells sit in 221700-221759, its
creatures in 301976-301978 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7355 Tuten'kash: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 37 base
  1,336 x 74.851 = 100,001; the stock DamageModifier, level and faction 152 stay. One creature_template_columns call per
  entry (never declare it twice): a WP adds its columns to this call.

He is a summon: the gong's one ring (the S0 rev's summon group 1 of GO 148917) brings him to the web cavern's fight spot
with its Fiends and Reavers.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

TUTENKASH = 7355

tutenkash_7355 = creature_template_columns(TUTENKASH, **boss_binding(TUTENKASH))
