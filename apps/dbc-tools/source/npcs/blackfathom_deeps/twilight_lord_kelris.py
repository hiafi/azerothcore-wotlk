"""
Blackfathom Deeps build D6, Twilight Lord Kelris (4832)
(.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md s3.5 D6, s3.6; build spec
docs/dungeons/blackfathom-deeps-rework.md). WP-D6 owns this file: its spells sit in 221300-221359, its creatures in
301943-301946 (light, nightmare, Waking Nightmare, twin) (modules/mod-dungeon-bosses
src/BlackfathomDeeps/BlackfathomDeepsRework.h); KelrisLogic.h names the same ids at the same offsets.

- 4832 Twilight Lord Kelris: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12):
  paladin 24 base 571 x 70.06 = 40,005; the stock DamageModifier 1.7 and faction 128 stay (his addon's sleep, bytes1
  8, is D6's call). One creature_template_columns call per entry (never declare it twice): a WP adds its columns to
  this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

TWILIGHT_LORD_KELRIS = 4832

twilight_lord_kelris_4832 = creature_template_columns(TWILIGHT_LORD_KELRIS, **boss_binding(TWILIGHT_LORD_KELRIS))
