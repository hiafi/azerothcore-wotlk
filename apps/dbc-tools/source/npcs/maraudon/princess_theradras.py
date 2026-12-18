"""
Maraudon build D9, Princess Theradras (12201) (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md s3.5 D9, s3.6;
build spec docs/dungeons/maraudon-rework.md). WP-D9 owns this file: its spells sit in 222830-222909, its creatures in
302092-302099 (modules/mod-dungeon-bosses src/Maraudon/MaraudonRework.h).

- 12201 Princess Theradras: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -326 (stock until D9 writes row 1980 and passes immunity=IMMUNITY_THERADRAS here),
  INSTANCE_BIND with both assist flags, detection 12): warrior 48 base 2,062 x 126.092 = 260,002; the stock
  DamageModifier, level, rank and faction stay. One creature_template_columns call per entry (never declare it twice): a
  WP adds its columns to this call.

Her stock spawn is kept (s7 #24 B; the S0 rev drops path 553420). Zaetar's Spirit 12238 is the instance's summon at her
DONE; Zaetar's Remains GO 301600 is D9's hand SQL.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

THERADRAS = 12201

princess_theradras_12201 = creature_template_columns(THERADRAS, **boss_binding(THERADRAS))
