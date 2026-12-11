"""
Razorfen Kraul build D4, Overlord Ramtusk (4420): the S0 stub (handoff s3.2 item 7). WP-D4 owns this file and fills
it: its spells sit in the kSpells slice 220590-220649 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301885-301888; RamtuskLogic.h names the same ids at the same
offsets.

- 4420 Overlord Ramtusk: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice): the WP extends
  this call, it never adds a second.
- 4438 the Razorfen Spearhides: S0 binds the stub's second AI in place (add_binding: the script, SmartAI off);
  WP-D4 adds its numbers to this call.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_template_columns

from ._common import add_binding, boss_binding

OVERLORD_RAMTUSK = 4420
SPEARHIDE = 4438

overlord_ramtusk_4420 = creature_template_columns(OVERLORD_RAMTUSK, **boss_binding(OVERLORD_RAMTUSK))
spearhide_4438 = creature_template_columns(SPEARHIDE, **add_binding(SPEARHIDE))
