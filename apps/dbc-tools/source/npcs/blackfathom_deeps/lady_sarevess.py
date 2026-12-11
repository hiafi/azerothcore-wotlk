"""
Blackfathom Deeps build D3, Lady Sarevess (4831)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D3, s3.6; build spec
docs/dungeons/blackfathom-deeps-rework.md). WP-D3 owns this file: its spells sit in 221120-221179, its creatures in
301930-301933 (rod, tornado) (modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h);
LadySarevessLogic.h names the same ids at the same offsets.

- 4831 Lady Sarevess: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): paladin
  23 base 533 x 82.56 = 44,005; the stock DamageModifier 1.7 and faction 128 stay. The S0 rev moves her spawn (guid
  26129) to the island. One creature_template_columns call per entry (never declare it twice): a WP adds its columns
  to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

LADY_SAREVESS = 4831

lady_sarevess_4831 = creature_template_columns(LADY_SAREVESS, **boss_binding(LADY_SAREVESS))
