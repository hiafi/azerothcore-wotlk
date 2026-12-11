"""
Razorfen Kraul build D6, Agathelos the Raging (4422): the S0 stub (handoff s3.2 item 7). WP-D6 owns this file and fills
it: its spells sit in the kSpells slice 220670-220709 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in none; AgathelosLogic.h names the same ids at the same
offsets.

- 4422 Agathelos the Raging: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice): the WP extends
  this call, it never adds a second.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

AGATHELOS_THE_RAGING = 4422

agathelos_the_raging_4422 = creature_template_columns(AGATHELOS_THE_RAGING, **boss_binding(AGATHELOS_THE_RAGING))
