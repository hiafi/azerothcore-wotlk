"""
Sunken Temple build D8, the six statue Defenders (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md
s3.5 D8, s3.6; build spec docs/dungeons/sunken-temple-rework.md). WP-D8 owns this file: its spells sit in
224310-224369, its creatures in 302210-302219 (modules/mod-dungeon-bosses src/SunkenTemple/SunkenTempleRework.h).

- 5713 Gasher, 5716 Zul'Lor, 5712 Zolo, 5714 Loro, 5715 Hukku, 5717 Mijan (statues 1 to 6): WP-S0's binding below
  (boss_binding: the one script boss_atalai_defender_rework, SmartAI off, the s3.6 normal HealthModifier on the class
  and level base (38,000: warrior 49 x 17.774, paladin 49 x 22.223, mage 49 x 25.385), immunity 1982 (-93 plus STUN,
  the S0 rev's row), INSTANCE_BIND with both assist flags, detection 12); the stock DamageModifier, level, rank and
  faction stay. source/world/dungeons/sunken_temple.py gives them the boss role.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to this call. The S0 rev
moves their spawns to kDefenderSpots (their statues' ledges); their stock SmartAI rows that set data 11 are D8's to drop
(rule 151). KT-ST's DefenderPowers (SunkenTempleKit.h) carries their powers.
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

GASHER = 5713
ZULLOR = 5716
ZOLO = 5712
LORO = 5714
HUKKU = 5715
MIJAN = 5717

gasher_5713 = creature_template_columns(GASHER, **boss_binding(GASHER))
zullor_5716 = creature_template_columns(ZULLOR, **boss_binding(ZULLOR))
zolo_5712 = creature_template_columns(ZOLO, **boss_binding(ZOLO))
loro_5714 = creature_template_columns(LORO, **boss_binding(LORO))
hukku_5715 = creature_template_columns(HUKKU, **boss_binding(HUKKU))
mijan_5717 = creature_template_columns(MIJAN, **boss_binding(MIJAN))
