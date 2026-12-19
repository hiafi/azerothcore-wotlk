"""
Sunken Temple build D1, Dreamscythe (5721) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D1,
s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D1 owns this file: its spells sit in 223600-223679, its
creatures in 302125-302129 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5721 Dreamscythe: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base
  2,215 x 126.411 = 280,001; the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The S0 rev
moves his spawn 239020 to the ring (kDreamscytheSpot, phase 1, no path, no formation).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

DREAMSCYTHE = 5721

dreamscythe_5721 = creature_template_columns(DREAMSCYTHE, **boss_binding(DREAMSCYTHE))
