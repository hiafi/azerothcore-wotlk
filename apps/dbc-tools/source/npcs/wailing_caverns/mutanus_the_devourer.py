"""
Wailing Caverns build D9, Mutanus the Devourer (3654) with the reworked Naralex awakening: the boss WP's declarations
(spells 219830-219889, creatures 301810-301824; modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h,
NaralexAwakening.h, MutanusFight.h). WP-S0 wrote the bindings below; D9 adds its spells, adds and texts in this file and
extends these calls (one creature_template_columns call per entry: never declare an entry twice):

- 3654 Mutanus: boss_columns (boss_mutanus_the_devourer_rework, SmartAI off, the s3.6 normal HealthModifier, the stun
  immunity set 1972, INSTANCE_BIND with both assist flags, detection 12). D9's scene summons him beside the bed.
- 3678 the Disciple of Naralex: npc_disciple_of_naralex_rework, SmartAI off, the Waiting menu 5300061 as his template
  menu (D9's AI shows the menu of the awakening's state: 5300061 Waiting, 5300062 Idle, 5300063 Done). Faction 35 and
  his flags stay. The instance flies him (Owl Form, 219402) and places him by the state.
- 3679 Naralex: npc_naralex_rework, SmartAI off (faction 35, civilian, immune: stock). The instance restores him after a
  restart (asleep; awake at his bed on normal once Mutanus is DONE; absent on heroic).
- 5763 Nightmare Ectoplasm: SmartAI off (its stock death counter fed the old escort); D9 adds its ScriptName and its
  s3.6 HealthModifier (600 normal) to this call.

The S0 rev drops the stock SmartAI rows of all four and the action lists 367800 and 367900, the gossip condition rows
(15, 201, 0) and (22, 26, 3678) and the Disciple's two summon groups; the stock waypoints 3678 and 3679 stay unused.
"""

from lib.dsl.registry import creature_template_columns

from ._common import GOSSIP_MENU_WAITING, SCRIPT_NAMES, boss_binding

MUTANUS = 3654
DISCIPLE = 3678
NARALEX = 3679
NIGHTMARE_ECTOPLASM = 5763

mutanus_the_devourer_3654 = creature_template_columns(MUTANUS, **boss_binding(MUTANUS))
disciple_of_naralex_3678 = creature_template_columns(
    DISCIPLE, ScriptName=SCRIPT_NAMES[DISCIPLE], AIName='', gossip_menu_id=GOSSIP_MENU_WAITING,
)
naralex_3679 = creature_template_columns(NARALEX, ScriptName=SCRIPT_NAMES[NARALEX], AIName='')
nightmare_ectoplasm_5763 = creature_template_columns(NIGHTMARE_ECTOPLASM, AIName='')
