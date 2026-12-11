"""
Blackfathom Deeps build D7, Old Serra'kis (4830)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D7, s3.6; build spec
docs/dungeons/blackfathom-deeps-rework.md). WP-D7 owns this file: its spells sit in 221360-221419, its creatures in
301947-301949 (Frenzied Threshfin) (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h);
OldSerrakisLogic.h names the same ids at the same offsets.

- 4830 Old Serra'kis: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior
  24 base 651 x 59.91 = 39,002; the stock DamageModifier 1.7, faction 16 and swim-only movement stay (he had no
  SmartAI). One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

OLD_SERRAKIS = 4830

old_serrakis_4830 = creature_template_columns(OLD_SERRAKIS, **boss_binding(OLD_SERRAKIS))
