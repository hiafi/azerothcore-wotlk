"""
Razorfen Kraul build D8, Charlga Razorflank (4421): the S0 stub (handoff s3.2 item 7). WP-D8 owns this file and fills
it: its spells sit in the kSpells slice 220730-220789 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301891-301893; CharlgaLogic.h names the same ids at the same
offsets.

- 4421 Charlga Razorflank: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1978 (slows work on her, s7 #8), INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice): the WP extends
  this call, it never adds a second.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

CHARLGA_RAZORFLANK = 4421

charlga_razorflank_4421 = creature_template_columns(CHARLGA_RAZORFLANK, **boss_binding(CHARLGA_RAZORFLANK))
