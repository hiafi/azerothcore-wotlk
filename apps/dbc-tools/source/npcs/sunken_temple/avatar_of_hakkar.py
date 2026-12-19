"""
Sunken Temple build D5, the Avatar of Hakkar (8443) (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
s3.5 D5, s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D5 owns this file: its spells sit in
223960-224059, its creatures in 302150-302159; GOs 301620-301622 (modules/mod-dungeon-bosses
src/SunkenTemple/SunkenTempleRework.h).

- 8443 the Avatar of Hakkar: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity -325 (stock, kept), INSTANCE_BIND with both assist flags, detection 12): warrior 50 base
  2,215 x 126.411 = 280,001 (stock level 49-50: 270,267 at 49, a designer question); the stock DamageModifier, level,
  rank and faction stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. Summoned,
never spawned: D5's start object replaces the stock egg path (the stock Awaken the Soulflayer spell script is inert,
S0).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

AVATAR_OF_HAKKAR = 8443

avatar_of_hakkar_8443 = creature_template_columns(AVATAR_OF_HAKKAR, **boss_binding(AVATAR_OF_HAKKAR))
