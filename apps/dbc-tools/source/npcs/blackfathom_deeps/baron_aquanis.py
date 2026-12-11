"""
Blackfathom Deeps build D1, Baron Aquanis (12876)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D1, s3.6; build spec
docs/dungeons/blackfathom-deeps-rework.md). WP-D1 owns this file: its spells sit in 221000-221059, its creatures in
301922-301925 (the rock stalkers) (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h);
BaronAquanisLogic.h names the same ids at the same offsets.

- 12876 Baron Aquanis: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): level 23
  elite (stock 24 rare elite), paladin 23 base 533 x 67.55 = 36,005; the stock DamageModifier 7.5 and faction 91 stay
  (D1 sets his melee). His spawn (guid 3019580) is the S0 rev's. One creature_template_columns call per entry (never
  declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

BARON_AQUANIS = 12876

baron_aquanis_12876 = creature_template_columns(BARON_AQUANIS, **boss_binding(BARON_AQUANIS))
