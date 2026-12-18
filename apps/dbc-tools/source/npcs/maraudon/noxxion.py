"""
Maraudon build D1, Noxxion (13282) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D1, s3.6; build spec
docs/dungeons/maraudon-rework.md). WP-D1 owns this file: its spells sit in 222300-222369, its creatures in 302030-302037
(modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 13282 Noxxion: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal HealthModifier,
  immunity -66 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 46 base 1,919 x 91.715 =
  176,002; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice): a WP adds its columns to this call.

The S0 rev drops his stock SmartAI rows 2 to 11 (the split, the Spewer write, the instance write); the Corruption Spewer
is the instance's.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

NOXXION = 13282

noxxion_13282 = creature_template_columns(NOXXION, **boss_binding(NOXXION))
