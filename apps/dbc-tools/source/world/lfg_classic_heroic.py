"""
Random Classic Heroic (lfg-classic-heroic, .agents/plans/lfg-classic-heroic/lfg-classic-heroic.PLAN.md): a Dungeon
Finder random queue for levels 60-62 over every vanilla dungeon with a heroic, and a "Classic Heroic" section under
Specific Dungeons listing each of them by name. lib/dsl/lfg.py has the helpers, lib/lfg_dungeons.py builds the rows.

A vanilla dungeon that gains a heroic (`heroic=heroic(...)` in source/world/dungeons/) joins the pool with one more
lfg_heroic() line per finder entry of its map (next free id from ids.yaml's `lfgdungeons` block). generate.py prints a
note for a heroic map whose finder entries have no line here.

The rewards (lfg_dungeon_rewards row, the two quests and the satchel's item_template and loot) are hand-written pending
world SQL; the satchel's Item.dbc row is source/items.csv 70700.

Shared file (no --scope owns it): only a full generate.py run writes these rows. A dungeon scope's heroic final boss
names its finder entry here, so a scoped run of that dungeon stops until a full run has shipped the entry.
"""

from lib.dsl.lfg import lfg_group, lfg_heroic, lfg_override, lfg_random

CLASSIC_HEROIC = 12

# The section lists right above Classic Dungeons: the client lists sections by OrderIndex (stock: Lich King Heroic 1,
# Lich King Normal 2, Burning Crusade Heroic 3, Burning Crusade Normal 4, Classic Dungeons 5, raids 17-21), so Classic
# Dungeons moves down to 6 and Classic Heroic takes 5.
lfg_group(CLASSIC_HEROIC, name="Classic Heroic", order_index=5, type_id=5)
lfg_group(1, order_index=6)  # Classic Dungeons

# Ruling 1: available at 60, gone at 63. Shaped like stock 260 Random Burning Crusade Heroic (Difficulty 1, Flags 3).
lfg_random(300, "Random Classic Heroic", group=CLASSIC_HEROIC, like=260, expansion=0, min_level=60, max_level=62)

# Ruling 2: every vanilla dungeon with a declared heroic. Stratholme (map 329) has two finder entries, one per wing.
lfg_heroic(301, normal=6, group=CLASSIC_HEROIC)  # Deadmines
lfg_heroic(302, normal=8, group=CLASSIC_HEROIC)  # Shadowfang Keep
lfg_heroic(303, normal=2, group=CLASSIC_HEROIC)  # Scholomance
lfg_heroic(304, normal=40, group=CLASSIC_HEROIC)  # Stratholme - Main Gate
lfg_heroic(305, normal=274, group=CLASSIC_HEROIC)  # Stratholme - Service Entrance

# Blackrock Spire (map 229, the Blackrock Spire build, WP-H): two finder entries on one map, and the Upper half is a
# raid-type stock row the Finder cannot queue (LFGDungeons 44 is TypeID 2, Group 6, Flags 0; JoinLfg refuses a raid
# entry while the raid browser is off, DungeonFinder.OptionsMask 5). lfg_override() turns it into a normal dungeon
# entry in Classic Dungeons (TypeID 1, Group 1, Flags 3, levels 55-65 like every Classic dungeon row), so it queues and
# joins Random Classic (normal), and so lfg_heroic() can take it as a stock normal dungeon row. Its Finder start point:
# the stock row has no lfg_dungeon_template row and the map's entrance areatrigger is the Lower Spire's, so the
# declared position puts the group in the lower hall of the Upper Spire path, 19 yd short of the Dragonspire Hall
# trigger 2046 ((102.43, -319.17, 65.46), radius 10), on standable mesh 76 yd of walking from the Lower Spire entrance
# (navmesh report, ubrs_start check): (98.25, -300.75, 63.1), facing the hall. The heroic entry copies it. The spot is
# 0.25 yd inside the rework instance's self-start box (mod-dungeon-bosses BlackrockSpireRework.h kDragonspireHall /
# kUbrsFinderStart), so an arrival starts the rune-room check about 1 s later, by design; test_blackrock_spire_kit
# keeps this position, the checkpoint SQL and the C++ constant equal.
lfg_override(44, type_id=1, group=1, flags=3, min_level=55, max_level=65, position=(98.25, -300.75, 63.1, 4.94))

# Lower Spire (finder entry 32, Wyrmthalak completes the run) and Upper Spire (44, Drakkisath completes it): one heroic
# map with a 10-player row, so two heroic entries, each linked to its own final heroic encounter.
lfg_heroic(306, normal=32, group=CLASSIC_HEROIC)  # Lower Blackrock Spire
lfg_heroic(307, normal=44, group=CLASSIC_HEROIC)  # Upper Blackrock Spire

# Blackrock Depths (map 230, the Blackrock Depths build, WP-H): four sections of one 5-player heroic map, each a heroic
# entry of its normal row (30, 308, 309 and 276 are declared in source/world/lfg_classic_sections.py) that copies the
# normal row's start and completes on the heroic copy of the section's last boss: 1058 the Ring of Law, 1063 Bael'Gar,
# 1065 Argelmach, 1073 the Emperor. One map, one instance, one heroic lock for all four (a player who ran section 1
# heroic today is bound to the same instance for every section).
lfg_heroic(310, normal=30, group=CLASSIC_HEROIC)  # Blackrock Depths - Prison
lfg_heroic(311, normal=308, group=CLASSIC_HEROIC)  # Blackrock Depths - Shadowforge City
lfg_heroic(312, normal=309, group=CLASSIC_HEROIC)  # Blackrock Depths - Manufactory
lfg_heroic(313, normal=276, group=CLASSIC_HEROIC)  # Blackrock Depths - Upper City

# Scarlet Monastery (map 189, the Scarlet Monastery build, WP-H): four sections of one 5-player heroic map. The four
# normal Finder rows are stock and already end on the right bosses (18 Graveyard: Thalnos 445, 165 Library: Doan 447,
# 163 Armory: Herod 448, 164 Cathedral: Whitemane 450), so each heroic entry only copies its normal row's start and
# completes on the heroic copy of the same boss: 1084 Thalnos, 1088 Doan, 1091 Herod, 1094 Whitemane (FD-SM's pairing
# of 14 encounters in OrderIndex order). One map, one instance, one heroic lock for all four (a player who ran any
# section heroic today is bound to the same instance for every section, the BRD ruling).
lfg_heroic(314, normal=18, group=CLASSIC_HEROIC)  # Scarlet Monastery - Graveyard
lfg_heroic(315, normal=165, group=CLASSIC_HEROIC)  # Scarlet Monastery - Library
lfg_heroic(316, normal=163, group=CLASSIC_HEROIC)  # Scarlet Monastery - Armory
lfg_heroic(317, normal=164, group=CLASSIC_HEROIC)  # Scarlet Monastery - Cathedral

# Ragefire Chasm (map 389, the Ragefire Chasm build, WP-H): one section, one 5-player heroic map. The stock normal row 4
# (levels 15-21) has no lfg_dungeon_template row (the Finder falls back to the areatrigger), so the heroic entry copies
# none either. It completes on the heroic copy of Taragaman the Hungerer (1098, the stock final boss 431 of the normal
# entry): one heroic bind for the four bosses.
lfg_heroic(318, normal=4, group=CLASSIC_HEROIC)  # Ragefire Chasm

# Zul'Farrak (map 209, the Zul'Farrak build, WP-H): one section, one 5-player heroic map. The stock normal row 24
# (levels 41 to 51) has no lfg_dungeon_template row (the Finder falls back to the areatrigger 924), so the heroic entry
# copies none either. It completes on the heroic copy of Chief Ukorz Sandscalp (1104, the stock final boss 600 of the
# normal entry; the script credits it once Ruuzlu is dead too): one heroic bind for the eight encounter rows.
lfg_heroic(319, normal=24, group=CLASSIC_HEROIC)  # Zul'Farrak

# Gnomeregan (map 90, the Gnomeregan build, WP-H): two sections of one 5-player heroic map, each a heroic entry of its
# normal row (14 is stock, 320 is declared in source/world/lfg_classic_sections.py) that copies the normal row's start
# and completes on the heroic copy of the section's last boss: 1110 Electrocutioner 6000 (the section 1 end, entry 14
# after `lfg_override(14, last_encounter=380)`) and 1113 Mekgineer Thermaplugg (entry 320). One map, one instance, one
# heroic lock for both (a player who ran section 1 heroic today is bound to the same instance for section 2).
lfg_heroic(321, normal=14, group=CLASSIC_HEROIC)  # Gnomeregan
lfg_heroic(322, normal=320, group=CLASSIC_HEROIC)  # Gnomeregan - The Workshop

# Uldaman (map 70, the Uldaman build, WP-H): three sections of one 5-player heroic map, each a heroic entry of its
# normal row (22 is stock, 323 and 324 are declared in source/world/lfg_classic_sections.py) that copies the normal
# row's start and completes on the heroic copy of the section's last boss: 1118 Ironaya (the section 1 end, entry 22
# after `lfg_override(22, last_encounter=549)`), 1122 Grimlok (entry 323) and 1124 Archaedas (entry 324). One map, one
# instance, one heroic lock for all three (a player who ran section 1 heroic today is bound to the same instance for
# sections 2 and 3).
lfg_heroic(325, normal=22, group=CLASSIC_HEROIC)  # Uldaman
lfg_heroic(326, normal=323, group=CLASSIC_HEROIC)  # Uldaman - Stonevault
lfg_heroic(327, normal=324, group=CLASSIC_HEROIC)  # Uldaman - Temple of the Keepers

# Stormwind Stockade (map 34, the Stormwind Stockade build, WP-H): one section, one 5-player heroic map. The stock
# normal row 12 (levels 20 to 30) is Alliance-only on the client (Faction 1; the server ignores the column,
# DBCStructure.h), so Horde players never see it in the Finder: lfg_override(12, faction=-1) opens it to both factions
# (as Deadmines and Gnomeregan are; handoff 7 #26 A), and the heroic copy takes the edited row's Faction. The stock row
# has no lfg_dungeon_template row (the Finder falls back to the areatrigger 101), so the heroic entry copies none
# either. It completes on the heroic copy of Bazil Thredd (1139, the stock final boss 539 of the normal entry): one
# heroic bind for the five encounter rows.
lfg_override(12, faction=-1)
lfg_heroic(328, normal=12, group=CLASSIC_HEROIC)  # Stormwind Stockade

# Dire Maul (map 429, the Dire Maul build, WP-H): three sections of one 5-player heroic map, each a heroic entry of its
# normal row (34, 36 and 38 are stock; both factions, no lfg_override needed) that copies the normal row's start and
# completes on the heroic copy of the section's last boss: the heroic Alzzin the Wildshaper (the stock final boss 346
# of entry 34), the heroic Immol'thar (entry 36 after FD-DM's `lfg_override(36, last_encounter=349)` in
# source/world/lfg_classic_sections.py, was the Prince 361) and the heroic King Gordok (368, entry 38). One map, one
# instance, one heroic lock for all three (a player who ran East heroic today is bound to the same instance for West
# and North).
lfg_heroic(329, normal=34, group=CLASSIC_HEROIC)  # Dire Maul - East
lfg_heroic(330, normal=36, group=CLASSIC_HEROIC)  # Dire Maul - West
lfg_heroic(331, normal=38, group=CLASSIC_HEROIC)  # Dire Maul - North

# Wailing Caverns (map 43, the Wailing Caverns build, WP-H): two sections of one 5-player heroic map, each a heroic
# entry of its normal row (1 is stock, 332 is declared in source/world/lfg_classic_sections.py) that copies the normal
# row's start and completes on the heroic copy of the section's last boss: 1157 Lord Cobrahn (the section 1 end, entry 1
# after FD-WC's `lfg_override(1, last_encounter=586)`, was Mutanus 592) and 1162 Verdan the Everliving (entry 332). The
# heroic Mutanus (1163) ends neither entry. One map, one instance, one heroic lock for both (a player who ran the Pit of
# Fangs heroic today is bound to the same instance for the Winding Chasm). Entry 1 has no lfg_dungeon_template row (the
# Finder falls back to the areatrigger 228), so 333 copies none; 334 copies 332's start.
lfg_heroic(333, normal=1, group=CLASSIC_HEROIC)  # Wailing Caverns - The Pit of Fangs
lfg_heroic(334, normal=332, group=CLASSIC_HEROIC)  # Wailing Caverns - The Winding Chasm

# Razorfen Kraul (map 47, the Razorfen Kraul build, WP-H): one section, one 5-player heroic map. The stock normal row 16
# (levels 22 to 32) has no lfg_dungeon_template row (the Finder falls back to the areatrigger 244), so the heroic entry
# copies none either. It completes on the heroic copy of Charlga Razorflank (1169, the stock final boss 443 of the
# normal entry; the heroic Agathelos 1168 ends nothing): one heroic bind for the six encounter rows.
lfg_heroic(335, normal=16, group=CLASSIC_HEROIC)  # Razorfen Kraul

# Blackfathom Deeps (map 48, the Blackfathom Deeps build, WP-H): one section, one 5-player heroic map. The stock normal
# row 10 (levels 19 to 29) has no lfg_dungeon_template row (the Finder falls back to the areatrigger 257), so the
# heroic entry copies none either. It completes on the heroic copy of Aku'mai (1178, the stock final boss 226 of the
# normal entry): one heroic bind for the eight encounter rows.
lfg_heroic(336, normal=10, group=CLASSIC_HEROIC)  # Blackfathom Deeps

# Razorfen Downs (map 129, the Razorfen Downs build, WP-H): one section, one 5-player heroic map. The stock normal row
# 20 (levels 32 to 42) has no lfg_dungeon_template row (the Finder falls back to the areatrigger 442), so the heroic
# entry copies none either. It completes on the heroic copy of Amnennar the Coldbringer (1184, the stock final boss 437
# of the normal entry; the heroic Idol 1180 and the three before him end nothing): one heroic bind for the five
# encounter rows.
lfg_heroic(337, normal=20, group=CLASSIC_HEROIC)  # Razorfen Downs

# Maraudon (map 349, the Maraudon build, WP-H): three sections of one 5-player heroic map, each a heroic entry of its
# stock normal row (26, 272 and 273: levels 41-51, 39-49 and 43-53, both factions, each with an lfg_dungeon_template
# start) that copies the normal row's start and completes on the heroic copy of the section's last boss: 1186 Razorlash
# (the Orange Crystals end, the stock 423 of entry 26), 1188 Celebras the Cursed (the Purple Crystals end) and 1192
# Princess Theradras (the Pristine Waters end, the stock 429 of entry 273). The stock Purple end is Lord Vyletongue
# (424); the Maraudon build moves it to Celebras the Cursed (handoff 7 #11 A, ruling 1: Celebras ends the section, so a
# group that stops after Vyletongue gets no Finder reward), so `lfg_override(272, last_encounter=425)` takes the link
# off 424 and puts it on 425, and the heroic copy 1188 inherits it. One map, one instance, one heroic lock for all
# three (a player who ran Orange heroic today is bound to the same instance for Purple and Pristine; the Amulet of
# Union carries between the Finder instances, which are separate saves on normal and heroic alike).
lfg_override(272, last_encounter=425)
lfg_heroic(338, normal=26, group=CLASSIC_HEROIC)  # Maraudon - Orange Crystals
lfg_heroic(339, normal=272, group=CLASSIC_HEROIC)  # Maraudon - Purple Crystals
lfg_heroic(340, normal=273, group=CLASSIC_HEROIC)  # Maraudon - Pristine Waters

# Sunken Temple (map 109, the Sunken Temple build, WP-H): two sections of one 5-player heroic map, each a heroic entry
# of its normal row (28 is stock, 341 is declared in source/world/lfg_classic_sections.py; both start at the zone-in)
# that copies the normal row's start and completes on the heroic copy of the section's last boss: 1199 the Shade of
# Eranikus (the main level end, entry 28, the stock final boss 493) and 1196 Weaver (the ring end, entry 341, handoff 7
# #6 A). The other six heroic rows end nothing (the optional wing's Atal'alarion 1200 included). One map, one instance,
# one heroic lock for both (a player who ran the ring heroic today is bound to the same instance for the main level).
lfg_heroic(342, normal=28, group=CLASSIC_HEROIC)  # Sunken Temple
lfg_heroic(343, normal=341, group=CLASSIC_HEROIC)  # Sunken Temple - The Ring
