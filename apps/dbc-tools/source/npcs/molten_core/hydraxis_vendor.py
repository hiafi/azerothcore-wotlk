"""
Duke Hydraxis (13278) becomes a vendor (the gear stage of the Molten Core build; designer rulings 27 and 109, gear
ruling G4 A): the Hydraxian Waterlords' quartermaster sells the ten hard mode pieces for Hydraxian Embers
(source/items/molten_core_vendor.py: the `item_vendor()` rows and the two ember costs).

Live read (2026-12-22): creature_template 13278, npcflag 3 (gossip 1 + questgiver 2), gossip menu 5065, SmartAI whose
events 62 (gossip select) answer only options 0 and 1 (the two quintessence options, gated by Honored and Revered
reputation and the quest Hand of the Enemy), no npc_vendor rows. This file adds the vendor bit: `npcflag` 131 = 3 + 128.
Only that column is owned (`creature_template_columns()`), so his name, model, faction, quests and SmartAI stay as
they are. A vendor flag alone does not open a list on a gossip NPC: the engine lists a gossip option only when its
`OptionNpcFlag` matches the creature's flags and a vendor list is non-empty (`PlayerGossip.cpp` `PrepareGossipMenu`),
so the option "I want to browse your goods." (OptionType 3, option 2 of menu 5065) is hand SQL in
data/sql/updates/pending_db_world/rev_molten_core_gear_hydraxis.sql. Choosing it opens the list
(`PlayerGossip.cpp` `OnGossipSelect`, `SendListInventory`); his SmartAI has no event on option 2, so the select falls
through to the engine.

The stock creature itself is not claimed by the vendor declaration (lib/scope.py: an item vendor owns its npc_vendor
rows only); this file is the one that owns the flag column.
"""

from lib.dsl.registry import creature_template_columns

HYDRAXIS = 13278
NPCFLAG_GOSSIP = 1
NPCFLAG_QUESTGIVER = 2
NPCFLAG_VENDOR = 128

creature_template_columns(HYDRAXIS, npcflag=NPCFLAG_GOSSIP | NPCFLAG_QUESTGIVER | NPCFLAG_VENDOR)
