"""
Razorfen Downs build D6, Amnennar the Coldbringer (7358)
(.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md s3.5 D6, s3.6; build spec
docs/dungeons/razorfen-downs-rework.md). WP-D6 owns this file: its spells sit in 221900-221979, its creatures in
301989-301991 (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7358 Amnennar the Coldbringer: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12):
  paladin 37 base 1,093 x 131.748 = 144,001; the stock DamageModifier, level and faction 152 stay. One
  creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

AMNENNAR = 7358

amnennar_the_coldbringer_7358 = creature_template_columns(AMNENNAR, **boss_binding(AMNENNAR))
