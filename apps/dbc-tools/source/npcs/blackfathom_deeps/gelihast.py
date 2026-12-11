"""
Blackfathom Deeps build D4, Gelihast (6243) (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
s3.5 D4, s3.6; build spec docs/dungeons/blackfathom-deeps-rework.md). WP-D4 owns this file: its spells sit in
221180-221239, its creatures in 301934-301939 (Oracle, Muckdweller, net, Puffer Carrier, marcher)
(modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h); GelihastLogic.h names the same ids at the
same offsets.

- 6243 Gelihast: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 24 base
  651 x 49.16 = 32,004; the stock DamageModifier 1.7 and faction 18 stay. The instance writes the shrine (data 0) at
  his slot's DONE. One creature_template_columns call per entry (never declare it twice): a WP adds its columns to
  this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

GELIHAST = 6243

gelihast_6243 = creature_template_columns(GELIHAST, **boss_binding(GELIHAST))
