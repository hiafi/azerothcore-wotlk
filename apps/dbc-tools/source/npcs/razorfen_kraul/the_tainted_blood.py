"""
Razorfen Kraul build D9, The Tainted Blood (301898, new): the S0 stub (handoff s3.2 item 7, s3.5 D9). WP-D9 owns this
file and fills it: its spells sit in the kSpells slice 220850-220879 (modules/mod-dungeon-bosses
src/RazorfenKraul/RazorfenKraulRework.h), its creatures in 301898-301900 (301899 the Clot, 301900 the tainted puddle
stalker); TaintedBloodLogic.h names the same ids at the same offsets.

- 301898 The Tainted Blood: a full new row declared by S0 so the boss script is bound from the start: level 27 elite
  warrior, faction 16 and creature type 10 (the stock Blood of Agamaggan 4541 it replaces in kind), the boss columns
  (boss_columns: boss_the_tainted_blood_rework, the s3.6 normal HealthModifier 50.00 for 40,000 on the warrior base
  800, immunity 1977, INSTANCE_BIND with both assist flags, detection 12), display 11140 (V's DISPLAY_TAINTED_BLOOD).
  No loot yet (L's list group), no heroic entry yet (WP-H predicts it; WP-D9 then adds `difficulty_entry_1` =
  heroic_entry(301898) to this row). Its spawn (guid 3018980 at (2038.2, 1740.6, 60.4) o -1.31, kTaintedBloodSpawnGuid)
  is WP-D9's rev; the instance already vetoes its respawn while slot 8 is DONE.

Visual ids are WP-V's (._visuals).
"""

from lib.dsl.registry import creature_model, creature_template

from ._common import (
    HEALTH_MODIFIER,
    KIT_CREATURE,
    SCRIPT_NAMES,
    TYPE_NOT_SPECIFIED,
    boss_columns,
)
from ._visuals import DISPLAY_TAINTED_BLOOD

THE_TAINTED_BLOOD = 301898
LEVEL = 27

the_tainted_blood_301898 = creature_template(
    THE_TAINTED_BLOOD, 'The Tainted Blood',
    **{**KIT_CREATURE, 'faction': 16, 'type': TYPE_NOT_SPECIFIED, 'minlevel': LEVEL, 'maxlevel': LEVEL, 'rank': 1,
       'unit_class': 1, 'DamageModifier': 1.7, 'lootid': 0, 'pickpocketloot': 0, 'skinloot': 0, 'mingold': 0,
       'maxgold': 0,
       **boss_columns(SCRIPT_NAMES[THE_TAINTED_BLOOD], HEALTH_MODIFIER[THE_TAINTED_BLOOD])},
)
creature_model(THE_TAINTED_BLOOD, display_id=DISPLAY_TAINTED_BLOOD)
