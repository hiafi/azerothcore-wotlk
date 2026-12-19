"""
Sunken Temple build D7, Atal'alarion (8580) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5
D7, s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D7 owns this file: its spells sit in 224240-224309,
its creatures in 302190-302194; GOs 301623-301628 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 8580 Atal'alarion: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1982 (-93 plus STUN, the S0 rev's row), INSTANCE_BIND with both assist flags, detection
  12): warrior 49 base 2,138 x 173.059 = 370,001; the stock DamageModifier, level, rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The S0 rev
keeps his spawn 34521 at kAtalalarionSpawn and makes it phase 1, still, no path; the instance summons the Idol of
Hakkar where he falls (rule 161).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

ATALALARION = 8580

atalalarion_8580 = creature_template_columns(ATALALARION, **boss_binding(ATALALARION))
