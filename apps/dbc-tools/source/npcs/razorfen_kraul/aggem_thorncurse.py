"""
Razorfen Kraul build D3, Aggem Thorncurse (4424): the S0 stub (handoff s3.2 item 7). WP-D3 owns this file and fills
it: its spells sit in the kSpells slice 220550-220589 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301884; AggemLogic.h names the same ids at the same
offsets.

- 4424 Aggem Thorncurse: WP-S0's binding below (boss_binding: the boss script, SmartAI off (the S0 rev drops the
  stock rows), the s3.6 normal HealthModifier, immunity 1977, INSTANCE_BIND with both assist
  flags, detection 12). One creature_template_columns call per entry (never declare it twice): the WP extends
  this call, it never adds a second.
- 6021 the Boar Spirit: S0 binds the stub's second AI in place (add_binding: the script, SmartAI off);
  WP-D3 adds its numbers to this call.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_template_columns

from ._common import add_binding, boss_binding

AGGEM_THORNCURSE = 4424
BOAR_SPIRIT = 6021

aggem_thorncurse_4424 = creature_template_columns(AGGEM_THORNCURSE, **boss_binding(AGGEM_THORNCURSE))
boar_spirit_6021 = creature_template_columns(BOAR_SPIRIT, **add_binding(BOAR_SPIRIT))
