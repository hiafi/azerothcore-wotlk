"""
Blackfathom Deeps build D5, Lorgus Jett (12902)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D5, s3.6; build spec
docs/dungeons/blackfathom-deeps-rework.md). WP-D5 owns this file: its spells sit in 221240-221299, its creatures in
301940-301942 (Stormcall and Grounding totems) (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); LorgusJettLogic.h names the same ids at the same offsets.

- 12902 Lorgus Jett: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock
  rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): paladin
  24 base 571 x 60.25 = 34,403; the stock DamageModifier 1.7 and faction 128 stay. One creature_template_columns call
  per entry (never declare it twice): a WP adds its columns to this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

LORGUS_JETT = 12902

lorgus_jett_12902 = creature_template_columns(LORGUS_JETT, **boss_binding(LORGUS_JETT))
