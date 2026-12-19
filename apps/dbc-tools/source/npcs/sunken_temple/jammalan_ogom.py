"""
Sunken Temple build D4, Jammal'an the Prophet (5710) and Ogom the Wretched (5711)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D4, s3.6; build spec
docs/dungeons/sunken-temple-rework.md). WP-D4 owns this file: its spells sit in 223860-223959, its creatures in
302145-302149 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5710 Jammal'an the Prophet: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (-325 less INTERRUPT and SILENCE, the S0 rev's row), INSTANCE_BIND with both assist
  flags, detection 12): paladin 50 base 1,772 x 84.651 = 150,002; the stock DamageModifier, level, rank and faction
  stay.
- 5711 Ogom the Wretched: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (stock -127; the S0 rev's row), INSTANCE_BIND with both assist flags, detection 12):
  paladin 49 base 1,710 x 87.720 = 150,002; the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. Encounter
488 is credited by spell 224500 (instance.py) when the second of the two dies; the instance clears their stock
IMMUNE_TO_PC (FS flag 11).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

JAMMALAN = 5710
OGOM = 5711

jammalan_5710 = creature_template_columns(JAMMALAN, **boss_binding(JAMMALAN))
ogom_5711 = creature_template_columns(OGOM, **boss_binding(OGOM))
