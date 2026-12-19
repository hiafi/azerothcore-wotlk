"""
Sunken Temple build D6, the Shade of Eranikus (5709)
(.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md s3.5 D6, s3.6; build spec
docs/dungeons/sunken-temple-rework.md). WP-D6 owns this file: its spells sit in 224060-224159, its creatures in
302160-302174 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5709 the Shade of Eranikus: WP-S0's binding below (boss_binding: the boss script, SmartAI off, the s3.6 normal
  HealthModifier, immunity 1981 (-325 less INTERRUPT and SILENCE, the S0 rev's row), INSTANCE_BIND with both assist
  flags, detection 12): warrior 50 base 2,215 x 135.441 = 300,002; the stock DamageModifier, level, rank and faction
  stay.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The
instance keeps him NOT_SELECTABLE until Jammal'an and Ogom are dead (rule 144).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

SHADE_OF_ERANIKUS = 5709

shade_of_eranikus_5709 = creature_template_columns(SHADE_OF_ERANIKUS, **boss_binding(SHADE_OF_ERANIKUS))
