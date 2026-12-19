"""
Sunken Temple build D2, Weaver (5720) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D2,
s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D2 owns this file: its spells sit in 223680-223759, its
creatures in 302130-302134 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5720 Weaver: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base 2,215 x 126.411 =
  280,001; the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The S0 rev
moves his spawn 239021 to the ring (kWeaverSpot, phase 1, no formation).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

WEAVER = 5720

weaver_5720 = creature_template_columns(WEAVER, **boss_binding(WEAVER))
