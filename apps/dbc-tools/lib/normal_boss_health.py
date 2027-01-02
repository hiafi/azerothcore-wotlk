"""
The normal boss health scale of the dungeons below level 60 (designer, 2027-01-01: their bosses had a little too much
health, "an across the board 40% HP nerf"): every boss of `BOSSES` goes out with `HEALTH_SCALE` times the
`HealthModifier` its own file declares. `apply()` runs in generate.py right after the source is loaded, so `--check`
and the full run see the same rows.

- **Normal only.** A heroic creature is its own level 60 row with its own solved health (lib/heroic_templates.py), and
  the hard modes are heroic and set their health in C++. Neither reads the normal HealthModifier.
- **The boss files, the C++ headers' `Health` / `HealthModifier` tables and their tests keep the unscaled design
  numbers** (`<dungeon>Rework.h`, source/npcs/<dungeon>/): to read a live value, multiply by the scale. To retune all
  of them again, change `HEALTH_SCALE`; to retune one boss, change its own file.
- **Bosses only.** Adds, trash, totems and quest creatures keep their health, and so do the unreworked stock rares
  (Spawn of Hakkar, Sandarr Dunereaver, Dustwraith, Zerillis: about 6,000 each).
- **Two normal healths are set in C++** mid-fight, Mograine's at his rising and the last of Jammal'an and Ogom: they
  go through `DungeonKit::NormalBossHealth` (Kit/DungeonKitNormalHealth.h), which holds the same scale.
  lib/test_normal_boss_health.py pins the two together; a new value there needs a worldserver rebuild.
- The scale multiplies a declared value, never a live one (that would shrink the boss again on every run): a boss
  here with no declaration is an ERROR. A full creature_template() row must name its HealthModifier (left out, the
  helper fills in the live value).

Not here: Scholomance, Stratholme, Dire Maul, Blackrock Spire and Blackrock Depths (level 60 dungeons).
"""

from __future__ import annotations

HEALTH_SCALE = 0.6

# map: the normal creature entries of its bosses.
BOSSES: dict[int, tuple[int, ...]] = {
    # Ragefire Chasm: Oggleflint, Jergosh, Bazzalan, Taragaman
    389: (11517, 11518, 11519, 11520),
    # Deadmines: VanCleef, Sneed's Shredder, Sneed, Rhahk'Zor, Cookie, Mr. Smite, Greenskin, Gilnid, Miner Johnson
    36: (639, 642, 643, 644, 645, 646, 647, 1763, 3586),
    # Wailing Caverns: Kresh, Mutanus, Cobrahn (301770: his Dream Serpent, one pool with him), Pythas, Anacondra,
    # Serpentis, Skum, Verdan, Deviate Faerie Dragon
    43: (3653, 3654, 3669, 301770, 3670, 3671, 3673, 3674, 5775, 5912),
    # Shadowfang Keep: Deathsworn Captain, Razorclaw, Silverlaine, Rethilgore, Nandos, Fenrus, Arugal, Springvale, Odo
    33: (3872, 3886, 3887, 3914, 3927, 4274, 4275, 4278, 4279),
    # Blackfathom Deeps: Aku'mai, Old Serra'kis, Sarevess, Kelris, Ghamoo-ra, Gelihast, Baron Aquanis, Lorgus Jett
    48: (4829, 4830, 4831, 4832, 4887, 6243, 12876, 12902),
    # The Stockade: Dextren Ward, Kam Deepfury, Targorr, Bazil Thredd, Hamhock, Bruegal Ironknuckle
    34: (1663, 1666, 1696, 1716, 1717, 1720),
    # Gnomeregan: Dark Iron Ambassador, Crowd Pummeler, Electrocutioner, Viscous Fallout, Thermaplugg, Techbot,
    # Mobile Alert System
    90: (6228, 6229, 6235, 7079, 7800, 301105, 301110),
    # Razorfen Kraul: Ramtusk, Charlga, Agathelos, Aggem, Blind Hunter, Jargba, Halmgar, Roogug, The Tainted Blood
    47: (4420, 4421, 4422, 4424, 4425, 4428, 4842, 6168, 301898),
    # Scarlet Monastery: Loksey, Herod, Mograine, Whitemane, Vishas, Thalnos, Doan, Fallen Champion, Ironspine,
    # Azshir, Ambrose Kell, Hollis Grey, Crell, Halden, Brother Aldous Thorne
    189: (3974, 3975, 3976, 3977, 3983, 4543, 6487, 6488, 6489, 6490, 300910, 300913, 300940, 300942, 300946),
    # Razorfen Downs: Ragglesnout, Tuten'kash, Plaguemaw, Mordresh, Amnennar, Glutton
    129: (7354, 7355, 7356, 7357, 7358, 8567),
    # Uldaman: Archaedas, Grimlok, Stone Keeper, Baelog, Eric, Olaf, Revelosh, Obsidian Sentinel, Ancient Stone
    # Keeper, Ironaya, Galgann Firehammer
    70: (2748, 4854, 4857, 6906, 6907, 6908, 6910, 7023, 7206, 7228, 7291),
    # Zul'Farrak: Ukorz, Zum'rah, Theka, Gahz'rilla, Executioner, Sezz'ziz, Bly and his crew (Raven, Oro, Murta;
    # Weegli 7607 is not in the fight), Velratha, Nekrum, Ruuzlu, Antu'sul
    209: (7267, 7271, 7272, 7273, 7274, 7275, 7604, 7605, 7606, 7608, 7795, 7796, 7797, 8127),
    # Maraudon: Theradras, Landslide, Celebras, Vyletongue, Meshlok, Razorlash, Noxxion, Rotgrip, Gizlock
    349: (12201, 12203, 12225, 12236, 12237, 12258, 13282, 13596, 13601),
    # Sunken Temple: Eranikus, Jammal'an, Ogom, the six defenders, Morphaz, Weaver, Dreamscythe, Hazzas, Avatar of
    # Hakkar, Atal'alarion
    109: (5709, 5710, 5711, 5712, 5713, 5714, 5715, 5716, 5717, 5719, 5720, 5721, 5722, 8443, 8580),
}

MARK = "_normal_health_scaled"  # a row this module already scaled


def apply(
    dsl_classes: dict, scale: float = HEALTH_SCALE, bosses: dict[int, tuple[int, ...]] | None = None,
) -> list[str]:
    """Multiplies the declared HealthModifier of every boss in place and returns the ERRORs. A second call is
    a no-op."""
    wanted = {entry for entries in (BOSSES if bosses is None else bosses).values() for entry in entries}
    found: set[int] = set()
    for row in dsl_classes.get("creature_template_edits", []):
        entry = int(row["entry"])
        if entry in wanted and "HealthModifier" in row:
            _scale(row, scale)
            found.add(entry)
    for row in dsl_classes.get("creature_templates", []):
        entry = int(row["entry"])
        if entry in wanted:
            _scale(row, scale)
            found.add(entry)
    return [
        f"normal boss health: creature {entry} (lib/normal_boss_health.py BOSSES) has no declared HealthModifier to "
        f"scale - declare it in the boss's source file, or take the entry out of BOSSES"
        for entry in sorted(wanted - found)
    ]


def _scale(row: dict, scale: float) -> None:
    if not row.get(MARK):
        row["HealthModifier"] = round(float(row["HealthModifier"]) * scale, 4)
        row[MARK] = True
