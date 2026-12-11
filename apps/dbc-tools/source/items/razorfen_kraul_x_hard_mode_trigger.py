"""
Razorfen Kraul build WP-D8H: the hard mode's TRIGGER item, the Vial of Tainted Blood that arms Our New Allies
(Charlga Razorflank's heroic hard mode; .agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md s3.5 D8H
digest, s3.7, s7 #13 A, #36). WP-D8H owns this file. In the `razorfen_kraul` scope by its name (source/scopes.yaml
convention items/N_*.py); the `_x_` keeps it after the dungeon's gear files in the loader's order.

Two items share the name (gear HANDOFF risk 7), and nothing here is the other:

  70920        the TRIGGER vial (this file): a use item, green (the group rolls on it), not equippable, unique, no
               bind; used on Charlga on heroic it arms the hard mode and is spent. The Tainted Blood drops one per
               heroic kill (s7 #36, the loot WP).
  76385-76388  the GEAR trinket (not this file): the hard mode's epic trinket on the `vanilla_hard_mode` ladder
               (source/items/razorfen_kraul_hard_mode.py, key `rfk_hm_vial_of_tainted_blood`); it drops from the
               hard mode kill and arms nothing.

Why a hand-picked id and not a minted key: the item pipeline (lib/dsl/items.py `item(...)`) mints only gear on a loot
ladder (a stat budget, an item level ladder); a non-equippable use item has neither, so it follows the hand-picked
70000-70999 pattern of the other dungeons' event items (Cinder of the Firelord 70621, Delusions of Jin'do 70990). The
handoff's key `rfkt_vial_of_tainted_blood` names the row in TRIGGER_VIAL below (`key`), so a later minted form can keep
it; no write run mints or changes anything here (the DT test passes before and after one, RB-109). Where the rows
live (memory dbc-tools-item-support: a custom item above 56806 needs both a server item_dbc row and a client Item.dbc
row, or it shows a blank icon and cannot be used):
  - the client Item.dbc and the server item_dbc row: source/items.csv 70920 (a shared file: STAGE-D8H-REPORT.md
    shared-file request; the server's DBC.EnforceItemAttributes resets item_template to it);
  - the item_template row: data/sql/updates/pending_db_world/rev_charlga_hard_mode_razorfen_kraul.sql (an upsert);
  - the id: the `razorfen_kraul` reservation's `item` slice 70920-70929 (source/ids.yaml, a shared-file request).

The use spell 220790 and its SpellScript spell_rfk_vial_of_tainted_blood are source/npcs/razorfen_kraul/
charlga_hard_mode.py and modules/mod-dungeon-bosses src/RazorfenKraul/charlga_hard_mode.cpp. This file declares
nothing: it holds TRIGGER_VIAL, the one table the SQL rev, source/items.csv and the spell are checked against
(lib/test_razorfen_kraul_charlga_hard_mode.py).
"""

# The trigger vial's columns. `display` is the client display id (Item.dbc DisplayInfoID): Vial of Innocent Blood
# 5620's (display 7206, live SELECT 2026-12-10), a small red vial; the gear trinket wears 16452, so the two never look
# alike in a bag. Unverified in game.
TRIGGER_VIAL = {
    'key': 'rfkt_vial_of_tainted_blood',
    'entry': 70920,             # CharlgaHardModeLogic.h ITEM_TRIGGER_VIAL
    'name': 'Vial of Tainted Blood',
    'class': 15,                # Miscellaneous
    'subclass': 4,              # Other
    'sound_override_subclass': -1,
    'material': -1,             # the Cinder's (a consumable look)
    'display': 7206,            # Vial of Innocent Blood 5620's look
    'look': 'Vial of Innocent Blood 5620',
    'inventory_type': 0,        # INVTYPE_NON_EQUIP: used from the bags
    'sheath': 0,
    'quality': 2,               # green: the group rolls on it
    'flags': 0,
    'bonding': 0,               # no bind: a group may hand it to whoever gives it to her
    'maxcount': 1,              # unique
    'stackable': 1,
    'item_level': 60,
    'required_level': 0,
    'sell_price': 0,
    'map': 0,                   # not map-limited: a group may keep it for a later heroic run (the Cinder's ruling)
    'spell': 220790,            # charlga_hard_mode.py SPELL_VIAL_USE
    'spell_trigger': 0,         # ITEM_SPELLTRIGGER_ON_USE
    'charges': -1,              # spent on a successful cast; a refused cast (CheckCast) keeps it
    'description': 'Tainted blood from the Kraul\'s depths. Give it to Charlga Razorflank and her new allies will '
                   'come.',
}

GEAR_TRINKET_ENTRIES = (76385, 76386, 76387, 76388)    # the other Vial of Tainted Blood (gear), never this one
