"""
Blackfathom Deeps build D8, Aku'mai (4829) (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md
s3.5 D8, s3.6; build spec docs/dungeons/blackfathom-deeps-rework.md). WP-D8 owns this file: its spells sit in
221420-221479, its creatures in 301950-301956 (with D8H: pool stalker, globules, Voidspawn)
(modules/mod-dungeon-bosses src/BlackfathomDeeps/BlackfathomDeepsRework.h); AkumaiLogic.h names the same ids at the
same offsets.

- 4829 Aku'mai: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the stock rows),
  the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist flags, detection 12): warrior 24 base
  651 x 67.59 = 44,002; the stock DamageModifier 4.5 and faction 128 stay. The instance writes slot 6 and data 5 at
  her slot's DONE. One creature_template_columns call per entry (never declare it twice): a WP adds its columns to
  this call.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

AKUMAI = 4829

akumai_4829 = creature_template_columns(AKUMAI, **boss_binding(AKUMAI))
