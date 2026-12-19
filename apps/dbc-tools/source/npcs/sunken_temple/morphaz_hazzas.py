"""
Sunken Temple build D3, Morphaz (5719) and Hazzas (5722)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D3, s3.6; build spec
docs/dungeons/sunken-temple-rework.md). WP-D3 owns this file: its spells sit in 223760-223859, its creatures in
302135-302144 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5719 Morphaz: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base 2,215 x 153.499 =
  340,001 (the pool); the stock DamageModifier, level, rank and faction stay.
- 5722 Hazzas: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base 2,215 x 153.499 =
  340,001 (the pool); the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The S0 rev
moves spawns 33657 and 33658 to the ring (kPairSpot, phase 1, no path, no formation); a phase change is D3's. KT-ST's
dreamer stand-in is 302124 (instance.py; StandInSpec::entry).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

MORPHAZ = 5719
HAZZAS = 5722

morphaz_5719 = creature_template_columns(MORPHAZ, **boss_binding(MORPHAZ))
hazzas_5722 = creature_template_columns(HAZZAS, **boss_binding(HAZZAS))
