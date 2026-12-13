"""
Razorfen Downs build D1, The Idol (slot 4, encounter 1179) (.agents/plans/razorfen-downs-build/
razorfen-downs-build.HANDOFF.md s3.5 D1, s3.6; build spec docs/dungeons/razorfen-downs-rework.md). WP-D1 owns this
file: its spells sit in 221600-221699, its creatures in 301970-301975 (Patron, Flamecaller, Captain, Chef, the oven
and mouth triggers) (modules/mod-dungeon-bosses src/RazorfenDowns/RazorfenDownsRework.h).

- 7356 Plaguemaw the Rotting, the event's last unit and the encounter's credit: WP-S0's binding below (boss_binding:
  boss_plaguemaw_rework, SmartAI off (the S0 rev drops the stock row), the s3.6 normal HealthModifier, immunity 1977,
  INSTANCE_BIND with both assist flags, detection 12): warrior 37 base 1,336 x 59.881 = 80,002; the stock
  DamageModifier, level and faction 152 stay.
- 8516 Belnistrasz, the controller: npc_belnistrasz_rework, SmartAI off, npcflag 3 (gossip added to his stock quest
  giver flag) and the gossip menu 5300066 (Q writes its text, D1 its "Begin the ritual" option; Q turns the quest flag
  off). The stock npc_belnistrasz script stays in the core, unbound. The S0 rev moves his spawn to the channel point.

One creature_template_columns call per entry (never declare it twice): a WP adds its columns to these calls.
"""

from lib.dsl.registry import creature_template_columns

from ._common import BELNISTRASZ, belnistrasz_binding, boss_binding

PLAGUEMAW = 7356

plaguemaw_7356 = creature_template_columns(PLAGUEMAW, **boss_binding(PLAGUEMAW))
belnistrasz_8516 = creature_template_columns(BELNISTRASZ, **belnistrasz_binding())
