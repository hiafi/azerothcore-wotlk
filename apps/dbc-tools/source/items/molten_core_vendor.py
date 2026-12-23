"""
The Hydraxian Ember prices and Duke Hydraxis's stock (the gear stage of the Molten Core build; designer source
docs/dungeons/molten-core-rework.md rulings 27 and 109, "Hard mode: Hydraxian Waterlords"; gear rulings G2, G3, G4):
two extended costs and one vendor.

    cost 3119   20 Hydraxian Embers (70660)   a hard mode piece
    cost 3120   30 Hydraxian Embers (70660)   a hard mode T1 token (declared and kept; no vendor row yet, ruling Q3 A)

The ember is a plain bag item (class 15, subclass 4, Bind on Pickup, stack 200): its `item_template` row is the hand
SQL data/sql/updates/pending_db_world/rev_molten_core_gear_hydraxis.sql and its Item.dbc row is source/items.csv (both
LIST-C). A currency tab is not built (the server's CurrencyTypes table is empty). Nothing grants embers yet: the raid
build wires the grants to the brands carried at a boss kill.

**Duke Hydraxis (13278)** sells the ten Hydraxian hard mode pieces for 20 embers each (cost 3119), the order of the
designer's "Hard mode: Hydraxian Waterlords" table: Mantle of the Seven Brands, Purging Flame Signet, Tidecarver,
Frozen Ember, Waterlord's Scepter, Mantle of the Rising Tide, Pearl of Quenched Embers, Bracers of the Seven Embers,
Wrath of the Firelord, Cauterizing Ember (the keys are source/items/molten_core_hard_mode.py's). The five Ragnaros
trinkets are not sold: they drop (1 per 10 players on a hard mode kill). The four hard mode tokens (70647, 70650, 70653,
70656) cost 30 embers (cost 3120) but have no vendor row until the T1 sets exist (Q3 A). No reputation gate (G4): the
Duke's reputation group stays as it is, and his two quest gossip options keep their conditions.

The vendor flag (npcflag 131 = gossip 1, questgiver 2, vendor 128) is source/npcs/molten_core/hydraxis_vendor.py's
`creature_template_columns()`; the gossip option that opens the list (menu 5065, option 2) is hand SQL.
"""

from lib.dsl.sets import item_cost, item_vendor

EMBER = 70660  # Hydraxian Ember (source/items.csv, rev_molten_core_gear_hydraxis.sql)
HYDRAXIS = 13278  # Duke Hydraxis, Azshara
PIECE_COST = 3119  # 20 embers
TOKEN_COST = 3120  # 30 embers: the hard mode tokens, no vendor row until the sets exist
PIECE_EMBERS = 20
TOKEN_EMBERS = 30
TIER = "heroic_hm"  # RAID_T1_HARD_MODE's one tier

# The ten Hydraxian pieces, in the designer's table order (HANDOFF section 19.3).
HYDRAXIAN_KEYS = (
    "mchm_mantle_of_the_seven_brands",
    "mchm_purging_flame_signet",
    "mchm_tidecarver",
    "mchm_frozen_ember",
    "mchm_waterlords_scepter",
    "mchm_mantle_of_the_rising_tide",
    "mchm_pearl_of_quenched_embers",
    "mchm_bracers_of_the_seven_embers",
    "mchm_wrath_of_the_firelord",
    "mchm_cauterizing_ember",
)

item_cost(PIECE_COST, item=EMBER, count=PIECE_EMBERS)
item_cost(TOKEN_COST, item=EMBER, count=TOKEN_EMBERS)

item_vendor(HYDRAXIS, items=[(key, TIER, PIECE_COST) for key in HYDRAXIAN_KEYS])
