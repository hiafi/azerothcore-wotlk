"""
Molten Core (map 409, a raid): every creature of the raid as a reference declaration. The `CREATURES` block is generated
by apps/dbc-tools/extract_dungeon_creatures.py --map 409 from the live world DB; rerun it to refresh the block and never
edit inside the markers. Hand edits go in the `dungeon(...)` call.

A skeleton by WP-S0 of the Molten Core build: normal only, so this file emits nothing. WP H owns it from here
(.agents/plans/molten-core-build/molten-core-build.HANDOFF.md s3.3, s4.1): `heroic=raid_heroic(...)` as in zul_gurub.py
(MapDifficulty 1020, access row 142, encounters 1201-1210, spawnMask bit 4), `extra=` for what the scripts summon and
`roles=` where a boss's own adds follow their boss.
"""

from lib.dsl.dungeon import creature, dungeon

# BEGIN GENERATED CREATURES (extract_dungeon_creatures.py) - do not edit inside this block by hand
CREATURES = (
    creature(11502, "Ragnaros", "boss"),  # L63 boss warrior
    creature(11982, "Magmadar", "boss", spawns=1),  # L63 boss warrior
    creature(11988, "Golemagg the Incinerator", "boss", spawns=1),  # L63 boss warrior
    creature(12018, "Majordomo Executus", "boss"),  # L63 boss warrior
    creature(12056, "Baron Geddon", "boss", spawns=1),  # L63 boss warrior
    creature(12057, "Garr", "boss", spawns=1),  # L63 boss warrior
    creature(12098, "Sulfuron Harbinger", "boss", spawns=1),  # L63 boss warrior
    creature(12118, "Lucifron", "boss", spawns=1),  # L63 boss paladin
    creature(12259, "Gehennas", "boss", spawns=1),  # L63 boss paladin
    creature(12264, "Shazzrah", "boss", spawns=1),  # L63 boss paladin
    creature(11658, "Molten Giant", "trash", spawns=13),  # L62 elite warrior
    creature(11659, "Molten Destroyer", "trash", spawns=9),  # L63 elite warrior
    creature(11661, "Flamewaker", "trash", spawns=2),  # L62 elite paladin
    creature(11662, "Flamewaker Priest", "trash", spawns=4),  # L62 elite mage
    creature(11663, "Flamewaker Healer", "trash", summoned_by=(  # L60 elite paladin
        "creature 12018 summon group 1 (script)",
    )),
    creature(11664, "Flamewaker Elite", "trash", summoned_by=(  # L62 elite paladin
        "creature 12018 summon group 1 (script)",
    )),
    creature(11665, "Lava Annihilator", "trash", spawns=19),  # L61-62 elite warrior
    creature(11666, "Firewalker", "trash", spawns=13),  # L61-62 elite warrior
    creature(11667, "Flameguard", "trash", spawns=13),  # L61-62 elite warrior
    creature(11668, "Firelord", "trash", spawns=18),  # L61-62 elite warrior
    creature(11669, "Flame Imp", "trash", spawns=50),  # L61-62 elite warrior
    creature(11671, "Core Hound", "trash", spawns=25),  # L61 elite warrior
    creature(11672, "Core Rager", "trash", spawns=2),  # L62 elite warrior
    creature(11673, "Ancient Core Hound", "trash", spawns=15),  # L62 elite warrior
    creature(12076, "Lava Elemental", "trash", spawns=14),  # L61-62 elite warrior
    creature(12099, "Firesworn", "trash", spawns=8),  # L60 elite warrior
    creature(12100, "Lava Reaver", "trash", spawns=6),  # L62-63 elite warrior
    creature(12101, "Lava Surger", "trash", spawns=12),  # L61-62 elite warrior
    creature(12119, "Flamewaker Protector", "trash", spawns=2),  # L62 elite paladin
    creature(12265, "Lava Spawn", "trash", summoned_by=("creature 11668 smart cast 19392",)),  # L60 elite warrior
)
# END GENERATED CREATURES

molten_core = dungeon(409, "Molten Core", creatures=CREATURES)
