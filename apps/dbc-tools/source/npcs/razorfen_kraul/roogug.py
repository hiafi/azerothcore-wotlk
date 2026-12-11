"""
Razorfen Kraul build D1, Roogug (6168): the S0 stub (handoff s3.2 item 7). WP-D1 owns this file and fills
it: its spells sit in the kSpells slice 220440-220489 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301880-301881; RoogugLogic.h names the same ids at the same
offsets.

- 6168 Roogug: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice): the WP extends
  this call, it never adds a second.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_template_columns

from ._common import boss_binding

ROOGUG = 6168

roogug_6168 = creature_template_columns(ROOGUG, **boss_binding(ROOGUG))
