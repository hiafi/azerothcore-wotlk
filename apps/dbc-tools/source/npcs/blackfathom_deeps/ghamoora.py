"""
Blackfathom Deeps build D2, Ghamoo-ra (4887) (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
s3.5 D2, s3.6; build spec docs/dungeons/blackfathom-deeps-rework.md). WP-D2 owns this file: its spells sit in
221060-221119, its creatures in 301926-301929 (jet stalker, orb, geyser) (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); GhamooraLogic.h names the same ids at the same offsets.

- 4887 Ghamoo-ra: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 23 base
  605 x 66.12 = 40,003; the stock DamageModifier 1.7 and faction 128 stay. One creature_template_columns call per
  entry (never declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

GHAMOORA = 4887

ghamoora_4887 = creature_template_columns(GHAMOORA, **boss_binding(GHAMOORA))
