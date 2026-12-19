"""
Blackrock Depths' four Dungeon Finder sections (Blackrock Depths build, WP-H; lib/dsl/lfg.py `lfg_dungeon()` and
`lfg_override(last_encounter=)`, WP-FD; handoff 7.1 #3, #12 and 3.8): the normal side. Stock has two entries on map
230, 30 "Prison" and 276 "Upper City", both starting at the dungeon entrance and ending at Bael'Gar / the Emperor
only on paper (30's final boss was Gerstahn's row). The rework splits the dungeon into four runs, each with its own
start and its own last boss:

| Section | Finder entry | Window (target) | Start | Last boss (completes the run) |
| --- | --- | --- | --- | --- |
| 1 Detention Block | 30 (stock row) | 47-57 (51), stock | the stock entrance | the Ring of Law (230) |
| 2 Shadowforge City | 308 (new) | 48-58 (53) | S2g, the Ring's south gallery | Bael'Gar (235) |
| 3 Manufactory | 309 (new) | 50-60 (55) | the Shadowforge Lock lever room | Golem Lord Argelmach (237) |
| 4 Imperial Seat | 276 (stock row, start moved) | 51-61 (55), stock | S4b, lower Guzzler floor | the Emperor (245) |

The heroic entries 310-313 (source/world/lfg_classic_heroic.py) copy each row's start and complete on the heroic copy of
the same boss. All four normal rows sit in Classic Dungeons (group 1), so Random Classic Dungeon (258) draws them.

The two new windows are a designer pick (handoff 7 #3, built as recommended). `like=30` gives the texture
(BLACKROCKDEPTHS), descriptions, expansion and order of the stock Prison row.

The starts come from the NAVMESH report (.agents/plans/blackrock-depths-build/blackrock-depths-build.NAVMESH-REPORT.md,
"Section 2/3/4"; the handoff's 3.8 table); the x axis is north, y west, and every spot is `[navmesh estimate]` until
`.gps` confirms it in game (the playtest guide lists the checks). Facing is cosmetic: each start faces the first leg of
its own route. Every start has a matching entrance-type row in mod-dungeon-checkpoint (module SQL), so a wipe in a
section returns the group to its start: the S2g row is up in the gallery, 55 yd from the Ring's centre and 18 yd above
its floor, so nowhere near areatrigger 1526 (the arena trigger, the BRS K-m3 lesson), and the new rows sit away from
every boss pull.

A section's last boss moves `lastEncounterDungeon` (the Finder's completion link): 227 Gerstahn -> 0 (comes from the
section 1 edit, nothing to write by hand), 230 the Ring -> 30, 235 Bael'Gar -> 308, 237 Argelmach -> 309; 245 the
Emperor stays 276. The same edit is what the heroic copies follow.

Gnomeregan's two sections (14 and 320), Uldaman's three (22, 323 and 324), Dire Maul West's credit move (36),
Wailing Caverns' two sections (1 and 332) and Sunken Temple's two (341 and 28) follow at the end of the file.

Shared file (no --scope owns it): only a full generate.py run writes these rows. `instance_encounters` rows naming 308
and 309 need `lfgdungeons_dbc` 308 / 309 loaded first (ObjectMgr::LoadInstanceEncounters skips the row otherwise): the
Finder rows ship in the same full run.
"""

from lib.dsl.lfg import lfg_dungeon, lfg_override

# Section 1: the stock row ends at the Ring of Law now (Gerstahn 227 loses the link, the Ring 230 takes it).
lfg_override(30, last_encounter=230)

# Section 2: Shadowforge City, Bael'Gar ends the run. Start S2g (544.0, -181.3, -36.0), the flat south end of the Ring's
# spectator gallery (z -36, clearance 13.2 yd), on the first leg to Loregrain and facing it. The first pick, S2a
# (595, -92, -45) in the table hall north of the Ring, landed a group 5-7 yd from two patrolling Fireguards (guids 45943,
# 47836) and 16 yd from an Anvilrage pack: the brd-s2 bot smoke run (2026-11-18) wiped there in 41 s. The gallery units
# stand down for a section 2 instance (mod-dungeon-bosses GalleryStandsDownOnEntry); from S2g the nearest other hostile
# is 35 yd away (a Bloodhound 24 yd below) and the nearest patrol 64 yd.
lfg_dungeon(
    308, "Blackrock Depths - Shadowforge City", map_id=230, like=30, min_level=48, max_level=58, target_level=53,
    last_encounter=235, position=(544.0, -181.3, -36.0, 5.18),
)

# Section 3: Manufactory, Golem Lord Argelmach ends the run. Start (607.2, -47.8, -59.8), 8 yd from the Shadowforge Lock
# lever 161460 (615.6, -49.8, -60.1) and facing it: the group pulls the lever itself (door 161516 must be open on the
# way, handoff 7.1 #12).
lfg_dungeon(
    309, "Blackrock Depths - Manufactory", map_id=230, like=30, min_level=50, max_level=60, target_level=55,
    last_encounter=237, position=(607.2, -47.8, -59.8, 6.05),
)

# Section 4: Imperial Seat (stock entry 276; the Emperor already ends it). The start moves from the dungeon entrance
# to S4b (843.8, -167.8, -49.7), the lower Guzzler floor (clearance 20.3 yd, 36-47 yd from Hurley, Ribbly and Plugger),
# facing the Bar Door.
lfg_override(276, position=(843.8, -167.8, -49.7, 4.64))

# Gnomeregan's two Dungeon Finder sections (Gnomeregan build, WP-H; handoff 3.3, 3.8 and 7 #5 / #6 A). Stock has one
# entry on map 90, 14 "Gnomeregan" (levels 23-33, target 27, start (-332.22, -2.28, -150.86), Thermaplugg ends it). The
# rework splits the dungeon in two runs: section 1 (entry 14, the dungeon's front: Techbot, Viscous Fallout and
# Electrocutioner 6000) and section 2 (the new entry 320 "Gnomeregan - The Workshop": from the Train Depot through the
# Mobile Alert System, Crowd Pummeler and Thermaplugg). The heroic entries 321 and 322 (source/world/
# lfg_classic_heroic.py) copy each row's start and complete on the heroic copy of the same boss.
#
# | Section | Finder entry | Window (target) | Start | Last boss (completes the run) |
# | 1 | 14 (stock row) | 23-33 (27), stock | the stock start | Electrocutioner 6000 (380) |
# | 2 | 320 (new) | 23-33 (27) | the Train Depot landing | Mekgineer Thermaplugg (382) |
#
# Section 1: the stock row's final boss moves from Thermaplugg (382) to Electrocutioner (380); 382 loses the link and
# the new entry 320 takes it. The stock start stays (the Finder drops a group 2.0 yd above the floor, a harmless drop).
lfg_override(14, last_encounter=380)

# Section 2: The Workshop, Thermaplugg ends the run. The start is the Train Depot landing (area trigger 523's target,
# -736.51, 2.71, -249.99, facing 3.14; the NAVMESH report found it clean); the Workshop Door is sealed until the
# Mobile Alert System dies, which opens it. `like=14` gives the texture (GNOMEREGAN), descriptions, expansion and order
# of the stock row; the window is the stock row's. Its checkpoint row (the Depot landing, reached only) is in the
# checkpoint SQL of mod-dungeon-checkpoint.
lfg_dungeon(
    320, "Gnomeregan - The Workshop", map_id=90, like=14, min_level=23, max_level=33, target_level=27,
    last_encounter=382, position=(-736.51, 2.71, -249.99, 3.14),
)

# Uldaman's two new Dungeon Finder sections (Uldaman build, WP-H; handoff 3.3, 3.8 and 7 #6 A). Stock has one entry on
# map 70, 22 "Uldaman" (levels 35-45, target 39, start (-226.8, 49.09, -46.03, 1.39) at area trigger 286's landing, the
# stock final boss Archaedas 554). The rework splits the dungeon in three runs, each with its own start and last boss
# (the heroic entries 325-327 in source/world/lfg_classic_heroic.py copy each row's start and complete on the heroic
# copy of the same boss):
#
# | Section | Finder entry | Window (target) | Start | Last boss (completes the run) |
# | 1 The Excavation | 22 (stock row) | 35-45 (39), stock | the stock front landing | Ironaya (549) |
# | 2 Stonevault | 323 (new) | 35-45 (40) | the back door's landing | Grimlok (553) |
# | 3 Temple of the Keepers | 324 (new) | 35-45 (40) | the West Temple Door | Archaedas (554) |
#
# Section 1: the stock row's final boss moves from Archaedas (554) to Ironaya (549); 554 loses the link and the new
# entry 324 takes it. The stock start stays. Sections 2 and 3: `like=22` gives the texture (ULDAMAN), descriptions,
# expansion and order of the stock row; the window is the stock row's, the target 40 (the first boss of the section
# is level 39 and the last is level 40). The starts are UldamanRework.h `kSection2Start` (area trigger 902's target,
# the landing in front of the Echomok Door) and `kSection3Start` (the West Temple Door's spot, 25 yd reach of the
# checkpoint module's entrance row); each has its own entrance-type row in mod-dungeon-checkpoint.
lfg_override(22, last_encounter=549)

lfg_dungeon(
    323, "Uldaman - Stonevault", map_id=70, like=22, min_level=35, max_level=45, target_level=40,
    last_encounter=553, position=(-214.02, 383.61, -38.77, 0.5),
)

lfg_dungeon(
    324, "Uldaman - Temple of the Keepers", map_id=70, like=22, min_level=35, max_level=45, target_level=40,
    last_encounter=554, position=(50.04, 247.25, -26.52, 0.20),
)

# Dire Maul's West section's Finder credit (Dire Maul build, WP-FD-DM; handoff 2.5, 3.4 F6 and 7 #7 A, ruling 47).
# Stock has three entries on map 429, 34 "Dire Maul - East" (ends at Alzzin the Wildshaper, 346), 36 "Dire Maul - West"
# and 38 "Dire Maul - North" (ends at King Gordok, 368). Stock ends West at Prince Tortheldrin (361). The rework turns
# the Prince into the West gate (he is hostile on sight and his death opens Immol'thar's prison), so the run ends at
# Immol'thar (349): 349 takes the link, 361 loses it. East and North already end on their rework's last boss, so only
# West is edited. The heroic entries 329-331 (WP-H, source/world/lfg_classic_heroic.py) copy each row's start and
# complete on the heroic copy of the same boss.
#
# The client's lockout list keeps the stock order (Immol'thar 6000 before the Prince 7000): handoff 7 #7 A, cosmetic
# only, so no DungeonEncounter row is repointed. Cho'Rush's row 367 (7 #8 A) needs no data: the stock row already
# credits creature 14324 (no lastEncounterDungeon) and the instance script's CreditChoRush fires it at the King's death.
lfg_override(36, last_encounter=349)

# Wailing Caverns' two Dungeon Finder sections (Wailing Caverns build, WP-FD-WC; handoff 3.4 F4 / F5, 4.1 and 7 #7 A,
# ruled as recommended in 10).
# Stock has one entry on map 43, 1 "Wailing Caverns" (levels 15-25, target 19, no `lfg_dungeon_template` row: the
# queue lands on areatrigger 228's target, the Barrens entrance), ended by Mutanus the Devourer (592). The rework
# splits the dungeon in two runs, each with its own start and last boss (the heroic entries 333 and 334 are WP-H's,
# source/world/lfg_classic_heroic.py; they copy each row's start and complete on the heroic copy of the same boss):
#
# | Section | Finder entry | Window (target) | Start | Last boss (completes the run) |
# | 1 The Pit of Fangs | 1 (stock row) | 15-25 (19), stock | the entrance (areatrigger 228) | Lord Cobrahn (586) |
# | 2 The Winding Chasm | 332 (new) | 15-25 (19) | (-118.1, -73.1, -68.1) | Verdan the Everliving (591) |
#
# Section 1: the stock row's final boss moves from Mutanus (592) to Cobrahn (586); `lfg_override` sets 592 to
# `lastEncounterDungeon` 0 in the same step (the stock key is updated, never deleted). Section 2: `like=1` gives the
# texture (WAILINGCAVERNS), description, expansion and order of the stock row, so the entry joins Random Classic (258)
# with it; Verdan (591) takes the new link. Mutanus completes NO Finder entry (he is the full clear's boss, after all
# four fang lords: the lockout still lists him, bit 7); the rare Deviate Faerie Dragon has no DungeonEncounter or
# `instance_encounters` row and gets none (handoff 7 #7 A). No new normal DungeonEncounter row is written.
#
# Section 2 start: handoff 3.8 (ruling 24) and the navmesh report put the Winding Chasm landing at (-118.1, -73.1,
# -68.1), facing 4.94. The checkpoint row for it is CP-WC's (mod-dungeon-checkpoint).
lfg_override(1, last_encounter=586)

lfg_dungeon(
    332, "Wailing Caverns - The Winding Chasm", map_id=43, like=1, min_level=15, max_level=25, target_level=19,
    last_encounter=591, position=(-118.1, -73.1, -68.1, 4.94),
)

# Sunken Temple's two Dungeon Finder sections (Sunken Temple build, WP-S0; handoff 2.5, 4.1 S0 bullet and 7 #6, ruled
# A in 10).
# Stock has one entry on map 109, 28 "Sunken Temple" (levels 45-55, target 49, no `lfg_dungeon_template` row: the
# queue lands on areatrigger 446's target), ended by the Shade of Eranikus (493). The rework splits the dungeon in two
# runs from the same zone-in (the heroic entries 342 and 343 are WP-H's, source/world/lfg_classic_heroic.py; they copy
# each row's start and complete on the heroic copy of the same boss):
#
# | Section | Finder entry | Window (target) | Start | Last boss (completes the run) |
# | 1 The ring | 341 (new) | 45-55 (49) | the zone-in | Weaver (487) |
# | 2 The main level | 28 (stock row) | 45-55 (49), stock | the zone-in | the Shade of Eranikus (493), stock |
#
# Section 1: `like=28` gives the texture, description, expansion and order of the stock row, so the entry joins Random
# Classic (258) with it; Weaver (487) takes the new link. Its name is a designer question (STAGE-S0 report). Section 2:
# the stock row keeps its final boss and gets a template row at the zone-in (SunkenTempleRework.h kZoneIn), so a
# Finder group lands where a walking group enters. The optional wing (the statues, the Defenders and Atal'alarion)
# belongs to the main level and completes no Finder entry. No new normal DungeonEncounter row is written.
lfg_override(28, position=(-319.24, 99.9, -131.85, 3.19))

lfg_dungeon(
    341, "Sunken Temple - The Ring", map_id=109, like=28, min_level=45, max_level=55, target_level=49,
    last_encounter=487, position=(-319.24, 99.9, -131.85, 3.19),
)
