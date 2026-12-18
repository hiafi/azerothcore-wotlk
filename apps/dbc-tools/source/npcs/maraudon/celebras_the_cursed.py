"""
Maraudon build D5, Celebras the Cursed (12225) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D5, s3.6;
build spec docs/dungeons/maraudon-rework.md). WP-D5 owns this file: its spells sit in 222550-222619, its creatures in
302060-302069 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12225 Celebras the Cursed: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1972, INSTANCE_BIND with both assist flags, detection 12): paladin 46 base 1,535 x 162.867 =
  250,001; the stock DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never
  declare it twice): a WP adds its columns to this call.

Celebras the Redeemed 13716 is the instance's summon at his DONE (his stock SmartAI row is inert once he is C++).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

CELEBRAS = 12225

celebras_the_cursed_12225 = creature_template_columns(CELEBRAS, **boss_binding(CELEBRAS))
