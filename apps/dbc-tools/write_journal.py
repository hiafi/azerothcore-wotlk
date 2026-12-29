#!/usr/bin/env python3
"""
Dungeon Journal, stage J1 (`.agents/plans/dungeon-journal/dungeon-journal.PLAN.md`): writes the journal's client
table, `client/ui-overrides/Interface/FrameXML/EncounterJournalData.lua` (the private repo hiafi/wow-client-ui,
shipped in patch-X by `build_patch_x.py`), from one YAML file per instance under `source/journal/*.yaml`. The window
(`EncounterJournalFrame.lua`, stage J2) reads `ENCOUNTER_JOURNAL` and draws one page per boss, Normal and Heroic.

Source schema (one file per instance; every key below is checked by `validate`):

    instance: deadmines            # key, also the file stem
    status: held                   # optional: held = checked, but not shipped ("Writing rules")
    held_reason: ...               # required with status: held (why, and what unholds it)
    name: The Deadmines
    map: 36                        # Map.dbc id (the window opens on the instance you stand in)
    lfg_ids: [6, 301]              # the Dungeon Finder entries this page covers, normal and heroic (the tests
                                   # check coverage and `levels` with them)
    floors: [1]                    # pages that share a map need this or `subzones`: the page's floors of the client's
                                   # dungeon map (patch-W DungeonMap.dbc FloorIndex), see "Shared maps"
    subzones: [The Rookery]        # the other way: the page's room names, where the parts share floors
    band: Early                    # one of BANDS
    levels: "17-20"                # the level range shown on the instance page (text, "N-M")
    heroic_level: 60               # optional: the instance has a Heroic at this level
    world_source: deadmines        # optional: the source/world/dungeons/<stem>.py whose heroic() gives the heroic
                                   # lootids (default: the instance key; a shared-map page such as one Scarlet
                                   # Monastery wing names its map's file)
    zone_names: [Deadmines]        # optional: other names the client may report for the instance (GetInstanceInfo's
                                   # name or the zone text), matched like `name` when the window opens inside it
    story: >-                      # the instance page's paragraph
    bosses:                        # in kill order
      - key: rhahkzor
        name: Rhahk'Zor
        creature: 644              # the model on the page (creature_template entry)
        covers: [643]              # optional: other boss-script entries this page describes (Sneed in his Shredder)
        chest: {normal: 301380, heroic: 301381}   # optional: the boss's loot is in a chest ("Loot"): its
                                   # gameobject_loot_template Entry on each difficulty (heroic goes with heroic_level)
        kind: rare                 # optional: rare | optional
        lore: >-
        overview: >-
        heroic_overview: >-                  # optional: replaces overview on Heroic
        roles: {tank: ..., healer: ..., damage: ...}
        heroic_roles: {healer: ...}          # optional: replaces those lines on Heroic
        sections:                            # headers: phases, "Throughout", adds
          - title: Throughout
            heroic_title: ...                # optional: the header on Heroic (a threshold that moves)
            heroic_only: true                # optional
            abilities:
              - name: Cave In
                spell: 205210                # optional: the icon (and J2's optional hover tooltip)
                icon: Interface\\Icons\\X    # optional: a texture instead of the spell's icon
                tags: [weakened]             # TAGS; both difficulties; output sorted in TAGS order
                heroic_tags: [interrupt]     # optional: the tags on Heroic instead
                heroic_only: true            # optional: Heroic only (J2 adds the Heroic tag)
                normal_only: true            # optional: Normal only (Heroic replaces it; Bazzalan's Fan of Knives)
                text: ...
                heroic_text: ...             # optional: replaces text on Heroic

Shared maps (user 2026-12-28): one page per dungeon, however many Finder sections it has (Wailing Caverns lists four
entries); only the stock split dungeons get a page per part (the Scarlet Monastery wings, Dire Maul, Blackrock Spire,
Stratholme). Those pages share `map`, name their map's file in `world_source`, carry the client's instance name in
`zone_names`, and each lists its `floors`: the dungeon maps patch-W ships (build_patch_w.py) give the parts their own
floors, which the window reads (GetCurrentMapDungeonLevel). Blackrock Spire's halves share floors 4-7, but its rooms
have names (WMOAreaTable.dbc), so its pages list `subzones` (GetSubZoneText) instead. All pages of a map use the same
key. No floor, subzone, Finder entry or boss may be on two pages.

Writing rules (PLAN section 3, J1 handoff, the user's rulings on the J1 report 2026-12-27): player voice, no damage or
healing numbers, health thresholds and stack counts stay as numbers (`number_problems` is the lint). No `|` in any
text: the client reads it as a UI escape (`|c`, `|r`, `|T`, `|n`).

- Magnitudes (`MAGNITUDES`, `magnitude_word`): the share of the target's max health, from the code's percent of the
  reference row (a tank hit: the tank row). light 1-10%, moderate 11-25%, heavy 26-50%, very heavy 51-80%, extreme
  81% and up. What is measured: one hit; a patch you stand in, written "... every second", one tick; a damage over
  time, a channel or a mechanic whose parts add up (a full spin, both passes of a blade) the whole of it, and the text
  says so ("a full spin is very heavy").
- Tags (`TAGS`) go on both difficulties where they apply: `interrupt` = worth interrupting, `magic` / `poison` /
  `curse` / `disease` = worth dispelling (or purging), on Normal too; the text can still say the miss is harsher on
  Heroic. `heroic_tags` only where the Heroic set differs. `tank` / `healer` mark a role's job, `weakened` a hit that
  gives Weakened, `deadly` a mechanic where one mistake can kill you outright from full health (goes with the extreme
  word, and with mechanics that add up to a kill, such as a full spin at 20% a second).
- Weakened (and every tag) is explained once, by the tag's tooltip in the window (`TAG_TEXT`), never in the overviews.
- Levels are the Dungeon Finder's recommended range (LFGDungeons Target_Level_Min-Target_Level_Max).
- A held instance (`status: held`) is validated, its spells and creatures checked, but it is not written to the Lua
  and the coverage test skips it like an instance not written yet (Deadmines, until its rulings 34 and 35 are built).

Output (the Lua contract J2 reads; every string escaped, the file is deterministic):

    ENCOUNTER_JOURNAL_BANDS = { "Early", "Mid", "Late", "Level 60", "Raids" }
    ENCOUNTER_JOURNAL_TAGS = { "interrupt", ... }      -- TAGS in display order; labels are J2's
    ENCOUNTER_JOURNAL_TAG_TEXT = { interrupt = "...", ... }  -- TAG_TEXT: every tag's tooltip, one line or two
    ENCOUNTER_JOURNAL = {                               -- instances by band, then the first level, then the name
      { key, name, map, band, levels, heroicLevel?, zoneNames? = { ... }, lfgIds? = { ... }, floors? = { ... },
        subzones? = { ... }, story,
        bosses = {                                      -- kill order
          { key, name, creature, covers?, kind?, lore, overview, heroicOverview?,
            roles = { tank, healer, damage }, heroicRoles? = { tank?, healer?, damage? },
            sections = {
              { title, heroicTitle?, heroicOnly?,
                abilities = {
                  { name, spell?, icon, tags = { ... }, heroicTags? = { ... }, heroicOnly?, normalOnly?, text,
                    heroicText? },               -- tags and heroicTags in ENCOUNTER_JOURNAL_TAGS order
                } },
            },
            loot? = {                                 -- J8; absent when the page has no declared gear
              normal? = { list, ... }, heroic? = { list, ... },   -- heroic only in an instance with a heroic
              hardMode? = { list, ... },              -- the hard mode lists, shown on the Heroic tab under "Hard mode"
            },
          },
        } },
    }
    list = { picks? = N (drops N distinct items, only when above 1), per? = N (one item for every N players in the
             raid, at least one), chance? = true (explicit-chance rows),
             items = { { id, name, quality, ilvl, slot, type, icon, equip, class, subclass, prof?, classes?,
                         token? = true, chance? = percent }, ... } }   -- items sorted by type, then slot
    ENCOUNTER_JOURNAL_BY_MAP = { [map] = index into ENCOUNTER_JOURNAL }   -- the first page of a shared map

`icon` is always set: the texture path resolved here (the YAML `icon`, else the spell's SpellIconID through
SpellIcon.dbc), so the client needs no Spell.dbc lookup. A Normal page hides `heroicOnly` rows and sections; a Heroic
page shows them tagged Heroic, hides `normalOnly` rows, and uses `heroicOverview` / `heroicText` / `heroicTags` /
`heroicTitle` / `heroicRoles` where set. The window jumps to the instance you stand in by matching the client's
instance name or zone text against `name` and every `zoneNames` entry (lower case, letters and digits only, a leading
"the" dropped); the 3.3.5 client reports no map id, so `ENCOUNTER_JOURNAL_BY_MAP` is used only by a client that does.

Spell and icon sources, all offline (`SpellIndex`): the spells every `source/npcs/*` package and file declares (the
DSL registry, loaded without the SQL replay, about 1 s), then the stock `Spell.dbc` (`var/extractors/dbc/`); icon
paths from the working-copy `SpellIcon.dbc` (`var/model-visual-dbc/DBFilesClient/`, custom icons included), then
`var/spell_icon_names.csv` (the stock table). A worktree has no `var/`, so each falls back to the shared checkout.

Loot (stage J8, rulings 2026-12-28): each boss page gets an Abilities and a Loot tab. The Loot tab lists the boss's
own gear only: its `boss_loot()` lists (set tokens count as gear) and the equippable items and tokens of its
`loot_chance()` rows, never cloth, food, consumables, world drop references or quest items (none of those is
declared). A group is filed by its `LootMode` (`LOOT_MODES`, exact values, not bits): 1 is the boss's list, 2 is
hard mode (shown on the Heroic tab as its own group; the ability pages still never mention hard mode); 4 and 8
(Blackrock Spire's flex second roll of a list already shown, its flex hard mode re-roll, and the Ring of Law's title
holder token) are left out; 0x8000 is a raid or world boss list the kill code draws (below); any other value is an
error, so a new loot system cannot slip in unlabeled. `LootView` resolves them through the same view generate.py builds,
offline (about 35 s: the item_template replay, the item expansion and the chests' rows):

- the DSL registry of `source/items` (`load_items_dir`), `item_variants.expand()` for every item's tier entries,
  names, item levels and qualities, and `loot_tables.build()` for the rows of each (lootid, group), the `picks` pool
  of a reference row and the explicit chances of a `loot_chance()` group;
- the lootids: a page's `creature` and every `covers` entry. Normal is the lootid a `source/npcs` declaration gives the
  creature, else its entry (every stock boss row drops from its own entry). Heroic is the heroic body's lootid from
  the instance's world source, `source/world/dungeons/<world_source or instance>.py` (`heroic(overrides={entry:
  {"columns": {"lootid": ...}}})`, the heroic body from `source/world/heroic_ids.lock`), else the normal lootid (the
  heroic template copies the normal row). A journaled instance with a heroic whose bosses have heroic bodies must
  have that file (no silent fall back to the normal lootids), and a heroic body that has loot rows of its own entry
  must resolve to that entry. A hard mode group on a Normal lootid is an error (the Heroic tab is the only place it
  shows);
- the icons: the item's `displayid` -> `ItemDisplayInfo.dbc` (`var/extractors/dbc/`, the stock client file; no
  custom display rows exist) InventoryIcon -> `Interface\\Icons\\<name>`, so the client needs no item cache to draw
  a row. Slot and type labels are written ready-made; `equip` / `class` / `subclass` stay for the filter.

Raid and world boss lists (Molten Core, Zul'Gurub, Azuregos, Lord Kazzak): the engine never rolls the 0x8000 row, it
only links the pool. The boss's OnKill draws from the pool (mod-dungeon-bosses Kit/DungeonKitLoot.cpp AddLoot,
AddDistinctLoot): max(1, players / 5) different items, of the Normal pool or the Heroic one by the raid's difficulty.
The hard mode pools (declared at the `heroic_hm` tier: Ragnaros, Hakkar's ladder chest) give max(1, players / 10).
These lists carry `per` (`KIT_PER`, `KIT_HARD_MODE_PER`) instead of `picks`: one item for every that many players.
Bonus chests that draw other bosses' lists again (Molten Core's brand chest) are not shown.

Chests (`chest`): a boss whose gear drops from a chest names the chest's loot id (`gameobject_loot_template` Entry: a
chest template's Data1) for each difficulty. The rows are hand SQL, so they are replayed from the base table and every
update file in apply order (`replay_loot_rows`, only the Entries asked for); a reference row reads the DSL's pool, else
the replayed `reference_loot_template`. The creature rules hold: gear and tokens only, LootMode 1 the list and 2 the
hard mode list. Quest rows and reference rows with a chance (world drop and recipe pools) are left out. Two special
cases, and an id that is not found, or a chest with no gear, is an error:

- the same id on both difficulties is one chest whose script sets LootMode 2 on Heroic (the Chest of The Seven): rows
  and pool rows with bit 1 are Normal, with bit 2 Heroic, and it has no hard mode list;
- a chest the instance code fills from a raid pool names the pools instead, `chest: {normal: 1702018, heroic: 1702028}`
  (Majordomo's Cache of the Firelord, loot 16719): each must be linked from a chest by a 0x8000 row.

Lists keep their group order; items in a list are sorted by type, then slot (user rule): Cloth, Leather, Mail, Plate,
other armor, cloaks, jewelry (neck, finger, trinket), weapons (by weapon type), shields, off-hand frills, relics,
tokens; each in paper doll slot order, then by name.

The "Usable by me" filter reads `prof` (the proficiency spell the item needs: Cloth 9078, Leather 9077, Mail 8737,
Plate Mail 750, Shield 9116 and the weapon skills; absent on rings, necks, trinkets, cloaks, off-hand frills, relics
and tokens, which always show) and `classes` (the AllowableClass mask when not every class may use the item, or a
relic's class; the window lets the Hero pass it, as the server does).

usage:
    python3 write_journal.py [--check] [--out PATH]
"""

from __future__ import annotations

import argparse
import csv
import re
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

import yaml

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

REPO_ROOT = TOOL_ROOT.parent.parent
SHARED_CHECKOUT = Path("/home/plex/wow_server/azerothcore-wotlk")
JOURNAL_DIR = TOOL_ROOT / "source" / "journal"
NPC_DIR = TOOL_ROOT / "source" / "npcs"
OUT_PATH = REPO_ROOT / "client" / "ui-overrides" / "Interface" / "FrameXML" / "EncounterJournalData.lua"

BANDS = ("Early", "Mid", "Late", "Level 60", "Raids")
# Display order. interrupt and the four dispel types mark a cast worth interrupting or an effect worth dispelling, on
# every difficulty where the row shows (ruling 2, 2026-12-27); tank / healer mark a role's job; weakened marks a hit
# that gives Weakened; deadly marks a mechanic where one mistake can kill you outright from full health (ruling 6).
TAGS = ("interrupt", "magic", "poison", "curse", "disease", "tank", "healer", "weakened", "deadly")
KINDS = ("rare", "optional")
ROLES = ("tank", "healer", "damage")
STATUSES = ("held",)
ICON_RE = r"Interface\\Icons\\[A-Za-z0-9_\-]+"

# Every tag's tooltip in the window (ruling 4: Weakened is explained here once, not in each overview). Player voice;
# the number lint applies (the stack cap is allowed).
TAG_TEXT = {
    "interrupt": "Worth interrupting. A kick, a silence or a stun stops the cast.",
    "magic": "A Magic effect worth dispelling, or a buff on the enemy worth purging.",
    "poison": "A Poison worth curing.",
    "curse": "A Curse worth removing.",
    "disease": "A Disease worth curing.",
    "tank": "The tank's job.",
    "healer": "The healers' job.",
    "weakened": (
        "Getting hit gives you Weakened: your damage done is lower for a while, more with each stack, up to 7 stacks. "
        "Each new stack refreshes it. It cannot be dispelled, and dodging the hit gives none."
    ),
    "deadly": "One mistake here can kill you from full health.",
}

# The magnitude scale the text uses instead of numbers (ruling 1, 2026-12-27): the share of the target's max health,
# inclusive percent bounds (None: no top). What is measured: the module docstring, "Writing rules".
MAGNITUDES = (
    ("light", 1, 10),
    ("moderate", 11, 25),
    ("heavy", 26, 50),
    ("very heavy", 51, 80),
    ("extreme", 81, None),
)


def magnitude_word(pct: float) -> str:
    """The magnitude word for a hit of `pct` percent of max health (rounded to a whole percent first)."""
    whole = max(1, round(pct))
    for word, low, high in MAGNITUDES:
        if whole >= low and (high is None or whole <= high):
            return word
    raise ValueError(pct)


# Field length caps J2 lays out (characters).
CAPS = {
    "instance_name": 40, "levels": 9, "story": 900,
    "boss_name": 40, "lore": 600, "overview": 600, "role": 240,
    "section_title": 48, "ability_name": 40, "text": 360,
}

# "No numbers" lint (decision 2 B): a digit or a % sign in player text is flagged unless it is part of one of these.
# Health thresholds ("at 50% health", "Below 30% health", "until 25% health", "at 67% and 34% health") and stack
# counts ("up to 3 stacks", "10 stacks") are structure, not damage. A percent of health is allowed only as such a
# threshold, after at / below / above / under / over / until; "takes 40% health" is damage and is flagged. Counts and
# durations are written in words.
NUMBER_ALLOWED = (
    re.compile(r"\b(?:[Aa]t|[Bb]elow|[Aa]bove|[Uu]nder|[Oo]ver|[Uu]ntil) "
               r"\d{1,3}%(?:(?:,| and| or) \d{1,3}%)* health\b"),
    re.compile(r"\b\d{1,2} stacks?\b"),
)
NUMBER_RE = re.compile(r"[0-9][0-9.,]*%?|%")


def number_problems(text: str) -> list[str]:
    """The digits and % signs of `text` outside the allowed phrases, as short excerpts."""
    masked = text
    for pattern in NUMBER_ALLOWED:
        masked = pattern.sub(lambda m: "#" * len(m.group(0)), masked)
    out = []
    for m in NUMBER_RE.finditer(masked):
        start = max(0, m.start() - 20)
        out.append(text[start:m.end() + 20])
    return out


class JournalError(ValueError):
    pass


def is_int(value) -> bool:
    """An integer, and not a bool (YAML `true` is a Python bool, which `isinstance(x, int)` accepts)."""
    return type(value) is int


# --- loading and validation ------------------------------------------------------------------------------------------


def load_instances(journal_dir: Path = JOURNAL_DIR) -> list[dict]:
    """Every `<journal_dir>/*.yaml`, parsed, in file name order."""
    out = []
    for path in sorted(journal_dir.glob("*.yaml")):
        with path.open(encoding="utf-8") as fh:
            data = yaml.safe_load(fh)
        if not isinstance(data, dict):
            raise JournalError(f"{path.name}: not a mapping")
        data["_file"] = path.name
        out.append(data)
    return out


def _check_keys(where: str, entry: dict, required: tuple, optional: tuple, problems: list[str]) -> bool:
    if not isinstance(entry, dict):
        problems.append(f"{where}: not a mapping")
        return False
    for key in required:
        if key not in entry or entry[key] in (None, "", []):
            problems.append(f"{where}: missing {key}")
    for key in entry:
        if key not in required and key not in optional and not key.startswith("_"):
            problems.append(f"{where}: unknown key {key}")
    return True


def _check_text(where: str, value, cap: str, problems: list[str], numbers: bool = True) -> None:
    if value is None:
        return
    if not isinstance(value, str):
        problems.append(f"{where}: not a string")
        return
    if len(value) > CAPS[cap]:
        problems.append(f"{where}: {len(value)} characters, cap {CAPS[cap]}")
    if value != value.strip() or "  " in value:
        problems.append(f"{where}: stray whitespace")
    if "|" in value:
        problems.append(f"{where}: a | in player text (the client reads it as a UI escape)")
    if numbers:
        for excerpt in number_problems(value):
            problems.append(f"{where}: a number in player text: ...{excerpt}...")


def _check_tags(where: str, tags, problems: list[str]) -> None:
    if tags is None:
        return
    if not isinstance(tags, list):
        problems.append(f"{where}: tags must be a list")
        return
    for tag in tags:
        if tag not in TAGS:
            problems.append(f"{where}: unknown tag {tag!r}")
    if len(set(tags)) != len(tags):
        problems.append(f"{where}: duplicate tag")


def _check_chest(where: str, chest, has_heroic: bool, problems: list[str]) -> None:
    if chest is None:
        return
    if not _check_keys(f"{where}: chest", chest, ("normal", "heroic") if has_heroic else ("normal",), (), problems):
        return
    if not all(is_int(loot_id) and loot_id > 0 for loot_id in chest.values()):
        problems.append(f"{where}: chest loot ids must be positive integers")


INSTANCE_REQUIRED = ("instance", "name", "map", "band", "levels", "story", "bosses")
INSTANCE_OPTIONAL = ("heroic_level", "world_source", "zone_names", "lfg_ids", "floors", "subzones", "status",
                     "held_reason")
BOSS_REQUIRED = ("key", "name", "creature", "lore", "overview", "roles", "sections")
BOSS_OPTIONAL = ("covers", "kind", "chest", "heroic_overview", "heroic_roles")
SECTION_REQUIRED = ("title", "abilities")
SECTION_OPTIONAL = ("heroic_title", "heroic_only")
ABILITY_REQUIRED = ("name", "text")
ABILITY_OPTIONAL = ("spell", "icon", "tags", "heroic_tags", "heroic_only", "normal_only", "heroic_text")


def validate(instances: list[dict]) -> list[str]:
    """Every schema, tag, difficulty, length and number problem of `instances` (an empty list = shippable)."""
    problems: list[str] = []
    keys = set()
    for inst in instances:
        where = inst.get("_file", "?")
        if not _check_keys(where, inst, INSTANCE_REQUIRED, INSTANCE_OPTIONAL, problems):
            continue
        key = inst.get("instance")
        if inst.get("_file") and key and inst["_file"] != f"{key}.yaml":
            problems.append(f"{where}: instance key {key!r} is not the file stem")
        if key in keys:
            problems.append(f"{where}: duplicate instance {key!r}")
        keys.add(key)
        if not is_int(inst.get("map")):
            problems.append(f"{where}: map must be an integer")
        if inst.get("band") not in BANDS:
            problems.append(f"{where}: band {inst.get('band')!r} is not one of {BANDS}")
        if not re.fullmatch(r"\d{1,2}(-\d{1,2})?", str(inst.get("levels", ""))):
            problems.append(f"{where}: levels must read N or N-M")
        status = inst.get("status")
        if status is not None and status not in STATUSES:
            problems.append(f"{where}: status {status!r} is not one of {STATUSES}")
        if (status == "held") != bool(inst.get("held_reason")):
            problems.append(f"{where}: held_reason goes with status: held, and only with it")
        heroic_level = inst.get("heroic_level")
        if heroic_level is not None and not is_int(heroic_level):
            problems.append(f"{where}: heroic_level must be an integer")
        world_source = inst.get("world_source")
        if world_source is not None and not (
                isinstance(world_source, str) and re.fullmatch(r"[a-z0-9_]+", world_source)):
            problems.append(f"{where}: world_source must name a source/world/dungeons/<stem>.py stem")
        for id_list in ("lfg_ids", "floors"):
            ids = inst.get(id_list)
            if ids is not None and not (isinstance(ids, list) and ids and all(is_int(i) and i > 0 for i in ids)
                                        and len(set(ids)) == len(ids)):
                problems.append(f"{where}: {id_list} must be a non-empty list of different positive integers")
        subzones = inst.get("subzones")
        if subzones is not None and not (isinstance(subzones, list) and subzones
                                         and all(isinstance(s, str) and s.strip() for s in subzones)
                                         and len(set(subzones)) == len(subzones)):
            problems.append(f"{where}: subzones must be a non-empty list of different names")
        _check_text(f"{where}: name", inst.get("name"), "instance_name", problems, numbers=False)
        zone_names = inst.get("zone_names")
        if zone_names is not None:
            if not isinstance(zone_names, list) or not zone_names:
                problems.append(f"{where}: zone_names must be a non-empty list")
            else:
                for alias in zone_names:
                    if not isinstance(alias, str) or not alias:
                        problems.append(f"{where}: zone_names entries must be names")
                        continue
                    _check_text(f"{where}: zone_names", alias, "instance_name", problems, numbers=False)
                if len(set(zone_names)) != len(zone_names) or inst.get("name") in zone_names:
                    problems.append(f"{where}: zone_names repeats a name")
        _check_text(f"{where}: story", inst.get("story"), "story", problems)
        bosses = inst.get("bosses") or []
        if not isinstance(bosses, list):
            problems.append(f"{where}: bosses must be a list")
            continue
        boss_keys, entries = set(), set()
        for boss in bosses:
            bwhere = f"{where}: boss {boss.get('key', '?') if isinstance(boss, dict) else '?'}"
            if not _check_keys(bwhere, boss, BOSS_REQUIRED, BOSS_OPTIONAL, problems):
                continue
            if boss.get("key") in boss_keys:
                problems.append(f"{bwhere}: duplicate key")
            boss_keys.add(boss.get("key"))
            for entry in [boss.get("creature"), *(boss.get("covers") or [])]:
                if not is_int(entry):
                    problems.append(f"{bwhere}: creature entries must be integers")
                elif entry in entries:
                    problems.append(f"{bwhere}: creature {entry} is on two pages")
                entries.add(entry)
            if boss.get("kind") is not None and boss["kind"] not in KINDS:
                problems.append(f"{bwhere}: kind {boss['kind']!r} is not one of {KINDS}")
            _check_chest(bwhere, boss.get("chest"), heroic_level is not None, problems)
            _check_text(f"{bwhere}: name", boss.get("name"), "boss_name", problems, numbers=False)
            _check_text(f"{bwhere}: lore", boss.get("lore"), "lore", problems)
            _check_text(f"{bwhere}: overview", boss.get("overview"), "overview", problems)
            _check_text(f"{bwhere}: heroic_overview", boss.get("heroic_overview"), "overview", problems)
            if boss.get("heroic_overview") is not None and heroic_level is None:
                problems.append(f"{bwhere}: heroic_overview in an instance with no heroic_level")
            for block, required in (("roles", ROLES), ("heroic_roles", ())):
                roles = boss.get(block)
                if roles is None:
                    continue
                if _check_keys(f"{bwhere}: {block}", roles, required, ROLES, problems):
                    for role, line in roles.items():
                        _check_text(f"{bwhere}: {block}.{role}", line, "role", problems)
            _validate_sections(bwhere, boss.get("sections"), problems, has_heroic=heroic_level is not None)
    if not problems:   # the page-against-page rules need well-formed pages
        problems += _shared_map_problems(instances)
    return problems


def _shared_map_problems(instances: list[dict]) -> list[str]:
    """Pages that share a map each list their floors or each their subzones (and only those pages do); no floor,
    subzone or boss of a map, and no Finder entry, is on two pages."""
    problems: list[str] = []
    by_map: dict[int, list[dict]] = {}
    lfg_owner: dict[int, str] = {}
    for inst in instances:
        by_map.setdefault(inst["map"], []).append(inst)
        for lfg_id in inst.get("lfg_ids") or []:
            if lfg_id in lfg_owner:
                problems.append(f"lfg id {lfg_id} is on two pages: {lfg_owner[lfg_id]} and {inst['instance']}")
            lfg_owner[lfg_id] = inst["instance"]
    for map_id, pages in sorted(by_map.items()):
        if len(pages) == 1:
            for key in ("floors", "subzones"):
                if pages[0].get(key):
                    problems.append(f"{pages[0]['instance']}: {key} on a page that shares its map with no other")
            continue
        key = "subzones" if any(page.get("subzones") for page in pages) else "floors"
        if key == "subzones" and any(page.get("floors") for page in pages):
            problems.append(f"map {map_id}: some pages have floors, some subzones")
        place_owner: dict[int | str, str] = {}
        entry_owner: dict[int, str] = {}
        for page in pages:
            if not page.get(key):
                problems.append(f"{page['instance']}: shares map {map_id}, so it needs {key}")
            for place in page.get(key) or []:
                if place in place_owner:
                    problems.append(f"map {map_id} {key[:-1]} {place} is on two pages: {place_owner[place]} and "
                                    f"{page['instance']}")
                place_owner[place] = page["instance"]
            for boss in page["bosses"]:
                for entry in [boss["creature"], *(boss.get("covers") or [])]:
                    if entry in entry_owner:
                        problems.append(f"map {map_id} creature {entry} is on two pages: {entry_owner[entry]} and "
                                        f"{page['instance']}")
                    entry_owner[entry] = page["instance"]
    return problems


def _validate_sections(bwhere: str, sections, problems: list[str], has_heroic: bool = True) -> None:
    """Every section with rows shows at least one row on each difficulty it appears on (a header with nothing under
    it is a bug), and the boss shows something on Normal and, when the instance has one, on Heroic."""
    if not isinstance(sections, list):
        problems.append(f"{bwhere}: sections must be a list")
        return
    has_normal = has_heroic_row = False
    for section in sections:
        swhere = f"{bwhere}: section {section.get('title', '?') if isinstance(section, dict) else '?'}"
        if not _check_keys(swhere, section, SECTION_REQUIRED, SECTION_OPTIONAL, problems):
            continue
        _check_text(f"{swhere}: title", section.get("title"), "section_title", problems, numbers=False)
        _check_text(f"{swhere}: heroic_title", section.get("heroic_title"), "section_title", problems, numbers=False)
        section_heroic = bool(section.get("heroic_only"))
        if section_heroic and section.get("heroic_title"):
            problems.append(f"{swhere}: heroic_title on a heroic_only section (use title)")
        abilities = section.get("abilities") or []
        normal_rows = heroic_rows = 0
        for ability in abilities:
            awhere = f"{swhere}: {ability.get('name', '?') if isinstance(ability, dict) else '?'}"
            if not _check_keys(awhere, ability, ABILITY_REQUIRED, ABILITY_OPTIONAL, problems):
                continue
            _check_text(f"{awhere}: name", ability.get("name"), "ability_name", problems, numbers=False)
            _check_text(f"{awhere}: text", ability.get("text"), "text", problems)
            _check_text(f"{awhere}: heroic_text", ability.get("heroic_text"), "text", problems)
            _check_tags(f"{awhere}: tags", ability.get("tags"), problems)
            _check_tags(f"{awhere}: heroic_tags", ability.get("heroic_tags"), problems)
            heroic_only = section_heroic or bool(ability.get("heroic_only"))
            if heroic_only and "heroic_text" in ability:
                problems.append(f"{awhere}: heroic_text on a heroic-only row (write it as text)")
            if heroic_only and "heroic_tags" in ability:
                problems.append(f"{awhere}: heroic_tags on a heroic-only row (write them as tags)")
            if ability.get("normal_only"):
                if heroic_only:
                    problems.append(f"{awhere}: normal_only on a heroic-only row")
                for key in ("heroic_text", "heroic_tags"):
                    if key in ability:
                        problems.append(f"{awhere}: {key} on a normal-only row")
            if section_heroic and "heroic_only" in ability:
                problems.append(f"{awhere}: heroic_only inside a heroic_only section")
            if ability.get("spell") is not None and not is_int(ability["spell"]):
                problems.append(f"{awhere}: spell must be an integer")
            if ability.get("spell") is None and not ability.get("icon"):
                problems.append(f"{awhere}: needs a spell or an icon")
            icon = ability.get("icon")
            if icon is not None and not (isinstance(icon, str) and re.fullmatch(ICON_RE, icon)):
                problems.append(f"{awhere}: icon must read Interface\\Icons\\<name> (a bare name draws nothing)")
            if not heroic_only:
                normal_rows += 1
            if not ability.get("normal_only"):
                heroic_rows += 1
        if not abilities:
            problems.append(f"{swhere}: no abilities")
        if not section_heroic and abilities and not normal_rows:
            problems.append(f"{swhere}: every row is heroic only (mark the section heroic_only)")
        if has_heroic and abilities and not heroic_rows:
            problems.append(f"{swhere}: every row is normal only (the Heroic page shows an empty header)")
        has_normal = has_normal or (not section_heroic and normal_rows > 0)
        has_heroic_row = has_heroic_row or heroic_rows > 0
    if not has_normal:
        problems.append(f"{bwhere}: nothing shows on Normal")
    if has_heroic and not has_heroic_row:
        problems.append(f"{bwhere}: nothing shows on Heroic")


def is_held(inst: dict) -> bool:
    return inst.get("status") == "held"


def shipped(instances: list[dict]) -> list[dict]:
    """The instances the Lua carries: every one but the held ones."""
    return [inst for inst in instances if not is_held(inst)]


def tag_text_problems() -> list[str]:
    """TAG_TEXT covers exactly TAGS, and every tooltip passes the number lint."""
    problems = [f"TAG_TEXT: no text for {tag!r}" for tag in TAGS if not TAG_TEXT.get(tag)]
    problems += [f"TAG_TEXT: {tag!r} is not a tag" for tag in TAG_TEXT if tag not in TAGS]
    for tag, text in TAG_TEXT.items():
        problems += [f"TAG_TEXT {tag}: a number in player text: ...{e}..." for e in number_problems(text)]
        if "|" in text:
            problems.append(f"TAG_TEXT {tag}: a | in player text (the client reads it as a UI escape)")
    return problems


# --- spells and icons ------------------------------------------------------------------------------------------------


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.is_file()), None)


def _var(*parts: str) -> Path | None:
    """`parts` under this checkout, else under the shared checkout (a worktree has no var/)."""
    return _first_existing(REPO_ROOT.joinpath(*parts), SHARED_CHECKOUT.joinpath(*parts))


class _AnyRows(dict):
    """creature_template_columns() wants a live row for the stock entry it edits; an empty one does here."""

    def __contains__(self, key):
        return True

    def get(self, key, default=None):
        return super().get(key, {})


class _AnySet(set):
    def __contains__(self, key):
        return True


class _AnyTrainer:
    def trainer_problems(self, trainer_id):
        return []


def load_npc_registries(npc_dir: Path = NPC_DIR) -> list:
    """The DSL registry of every package and file under `source/npcs/`, loaded the way the id-block test does: no
    SQL replay (the creature and trainer checks accept everything; the live rows are loaded only if a file asks)."""
    from lib.dsl import registry  # noqa: PLC0415

    kwargs = _dsl_kwargs()
    out = []
    for path in sorted(npc_dir.iterdir()):
        if path.name.startswith(("_", ".")):
            continue
        if path.is_dir():
            if any(path.glob("*.py")):
                out.append(registry.load_class_package(path, **kwargs))
        elif path.suffix == ".py":
            out.append(registry.load_class_file(path, **kwargs))
    return out


def _stock_spell_icons(path: Path) -> dict[int, int]:
    """Spell.dbc id -> SpellIconID, read straight from the records (every Spell.dbc field is 4 bytes)."""
    from lib import dbcfmt  # noqa: PLC0415

    data = path.read_bytes()
    _magic, count, fields, size, _strings = struct.unpack_from("<4sIIII", data, 0)
    if fields != len(dbcfmt.SPELL.fmt) or size != 4 * fields:
        raise JournalError(f"{path}: unexpected Spell.dbc layout ({fields} fields, {size} bytes a record)")
    icon_col = dbcfmt.SPELL.columns.index("SpellIconID")
    out = {}
    for i in range(count):
        base = 20 + i * size
        spell_id = struct.unpack_from("<I", data, base)[0]
        out[spell_id] = struct.unpack_from("<I", data, base + 4 * icon_col)[0]
    return out


def _icon_paths(dbc: Path | None, csv_path: Path | None) -> dict[int, str]:
    out: dict[int, str] = {}
    if csv_path:
        with csv_path.open(encoding="utf-8", newline="") as fh:
            for row in csv.DictReader(fh):
                out[int(row["id"])] = row["path"]
    if dbc:
        data = dbc.read_bytes()
        _magic, count, _fields, size, _strings = struct.unpack_from("<4sIIII", data, 0)
        strings = data[20 + count * size:]
        for i in range(count):
            icon_id, offset = struct.unpack_from("<2I", data, 20 + i * size)
            if offset < len(strings):
                out[icon_id] = strings[offset:strings.index(b"\0", offset)].decode("utf-8", "replace")
    return out


@dataclass
class SpellIndex:
    """Spell id -> (source, icon id) and icon id -> texture path."""

    spells: dict[int, tuple[str, int | None]] = field(default_factory=dict)
    icons: dict[int, str] = field(default_factory=dict)
    stock_loaded: bool = False

    @classmethod
    def load(cls, registries: list | None = None) -> SpellIndex:
        index = cls()
        spell_dbc = _var("var", "extractors", "dbc", "Spell.dbc")
        if spell_dbc:
            index.spells.update({sid: ("Spell.dbc", icon) for sid, icon in _stock_spell_icons(spell_dbc).items()})
            index.stock_loaded = True
        for reg in registries if registries is not None else load_npc_registries():
            for spell in reg.spells:
                icon = spell.get("spell_icon_id")
                if icon is None:
                    icon = (spell.get("raw_overrides") or {}).get("SpellIconID")
                if icon is None and spell["id"] in index.spells:
                    icon = index.spells[spell["id"]][1]
                index.spells[spell["id"]] = ("dbc-tools", icon)
        index.icons = _icon_paths(
            _var("apps", "dbc-tools", "var", "model-visual-dbc", "DBFilesClient", "SpellIcon.dbc"),
            _var("apps", "dbc-tools", "var", "spell_icon_names.csv"),
        )
        return index

    def icon_for(self, spell_id: int) -> str | None:
        entry = self.spells.get(spell_id)
        if not entry or not entry[1]:
            return None
        return self.icons.get(entry[1])


def resolve_icons(instances: list[dict], index: SpellIndex) -> tuple[dict[tuple, str], list[str]]:
    """(instance, boss, section index, ability index) -> texture path, and the rows whose spell or icon is missing."""
    icons: dict[tuple, str] = {}
    problems: list[str] = []
    known = {path.lower() for path in index.icons.values()}
    for inst in instances:
        for boss in inst["bosses"]:
            for si, section in enumerate(boss["sections"]):
                for ai, ability in enumerate(section["abilities"]):
                    where = f"{inst['instance']}: {boss['key']}: {ability['name']}"
                    spell_id = ability.get("spell")
                    if spell_id is not None and spell_id not in index.spells:
                        problems.append(f"{where}: spell {spell_id} is in neither dbc-tools source nor Spell.dbc")
                    if ability.get("icon") and ability["icon"].lower() not in known:
                        problems.append(f"{where}: {ability['icon']} is no SpellIcon.dbc texture")
                    icon = ability.get("icon") or (index.icon_for(spell_id) if spell_id is not None else None)
                    if not icon:
                        problems.append(f"{where}: spell {spell_id} has no icon")
                        continue
                    icons[(inst["instance"], boss["key"], si, ai)] = icon
    return icons, problems


# --- loot (stage J8) -------------------------------------------------------------------------------------------------
#
# A boss page's Loot tab: the boss's own gear lists (`boss_loot()`, tokens included) and its explicit-chance gear rows
# (`loot_chance()`, equippable items and tokens only), per difficulty, resolved through the same view generate.py
# builds: the DSL registry of source/items (`load_items_dir`), `item_variants.expand()` for every item's tiers and
# entries, and `loot_tables.build()` for the rows. Only a boss's chest (`chest`) reads loot SQL. See the module
# docstring, "Loot".

# Item.dbc / item_template InventoryType -> slot label (the client's own words).
SLOT_LABELS = {
    1: "Head", 2: "Neck", 3: "Shoulder", 4: "Shirt", 5: "Chest", 6: "Waist", 7: "Legs", 8: "Feet", 9: "Wrist",
    10: "Hands", 11: "Finger", 12: "Trinket", 13: "One-Hand", 14: "Off Hand", 15: "Ranged", 16: "Back",
    17: "Two-Hand", 19: "Tabard", 20: "Chest", 21: "Main Hand", 22: "Off Hand", 23: "Held In Off-hand", 25: "Thrown",
    26: "Ranged", 28: "Relic",
}
# Paper doll order within a type (the user rule: type first, then slot).
SLOT_ORDER = (1, 2, 3, 16, 5, 20, 4, 19, 9, 10, 6, 7, 8, 11, 12, 21, 13, 22, 17, 14, 23, 15, 26, 25, 28)
ITEM_CLASS_WEAPON, ITEM_CLASS_ARMOR = 2, 4
ARMOR_TYPE_SLOTS = frozenset((1, 3, 5, 6, 7, 8, 9, 10, 20))  # the slots an armor type (cloth .. plate) applies to
ARMOR_TYPES = {1: "Cloth", 2: "Leather", 3: "Mail", 4: "Plate"}
RELIC_TYPES = {7: "Libram", 8: "Idol", 9: "Totem", 10: "Sigil"}
# Weapon subclass -> type label, in display order.
WEAPON_TYPES = {
    15: "Dagger", 13: "Fist Weapon", 0: "Axe", 1: "Axe", 4: "Mace", 5: "Mace", 7: "Sword", 8: "Sword",
    6: "Polearm", 10: "Staff", 2: "Bow", 3: "Gun", 18: "Crossbow", 16: "Thrown", 19: "Wand", 20: "Fishing Pole",
    14: "Miscellaneous", 17: "Spear",
}
# The proficiency spell a character must know to equip the item (the filter, "Usable by me"): armor types and
# shields by subclass, weapons by subclass. Rings, necks, trinkets, cloaks, off-hand frills, relics and tokens need
# none (relics go by class, `classes`).
ARMOR_PROFICIENCY = {1: 9078, 2: 9077, 3: 8737, 4: 750, 6: 9116}  # Cloth, Leather, Mail, Plate Mail, Shield
WEAPON_PROFICIENCY = {
    0: 196, 1: 197, 2: 264, 3: 266, 4: 198, 5: 199, 6: 200, 7: 201, 8: 202, 10: 227, 13: 15590, 15: 1180,
    16: 2567, 18: 5011, 19: 5009,
}
# A relic with no AllowableClass of its own: the class whose relic slot takes it (Player::FindEquipSlot).
RELIC_CLASSES = {7: 1 << 1, 8: 1 << 10, 9: 1 << 6, 10: 1 << 5}  # Paladin, Druid, Shaman, Death Knight
ALL_CLASSES_MASK = (1 << 11) - 1  # classes 1-11 (the Hero is 10, bit 512)
DIFFICULTIES = ("normal", "heroic", "hardMode")
# An explicit-chance row of one of these InventoryTypes is not gear: not equipped (0: keys, mounts, novelties, quest
# items), a bag (18), ammo (24) or a quiver (27). Tokens are InventoryType 0 and always count.
NOT_GEAR_SLOTS = frozenset((0, 18, 24, 27))

# A loot group's LootMode (the exact value; SharedDefines.h LootModes) -> whether it is hard mode. The journal knows
# these two and the skipped ones below; any other value is an error (a new loot system gets a ruling first).
LOOT_MODES = {0x1: False, 0x2: True}   # LOOT_MODE_DEFAULT: the boss's list; LOOT_MODE_HARD_MODE_1: its hard mode
SKIPPED_LOOT_MODES = {
    0x4: "a second roll the boss script adds: Blackrock Spire's flex list (a copy of a list already shown) and the "
         "Ring of Law title holder's token (Blackrock Depths, decided with its pages)",
    0x8: "Blackrock Spire's flex hard mode re-roll (a copy of the hard mode list)",
}
# A row at this LootMode never rolls: it links the pool the kill code draws from (Molten Core, Zul'Gurub, the world
# bosses). One item for every this many players, at least one: max(1, held / 5) of a list, max(1, held / 10) of a hard
# mode list (Ragnaros; Hakkar's ladder at its first hard mode rung, 3 aspects).
KIT_LINK_MODE = 0x8000
KIT_PER = 5
KIT_HARD_MODE_PER = 10
HARD_MODE_TIER = "heroic_hm"   # the item tier of every hard mode list


@dataclass(frozen=True)
class LootItem:
    """One item a list can drop, ready for the client: no item cache needed to draw the row."""

    entry: int
    name: str
    quality: int
    ilvl: int
    inventory_type: int
    item_class: int
    subclass: int
    icon: str
    slot: str
    type: str
    proficiency: int | None = None
    classes: int | None = None  # AllowableClass (or a relic's class) when not every class may use it
    token: bool = False

    @property
    def sort_key(self) -> tuple:
        return (*type_rank(self), slot_rank(self.inventory_type), self.name, self.entry)


def type_rank(item: LootItem) -> tuple[int, int]:
    """(group, rank in group): Cloth, Leather, Mail, Plate, other armor, cloaks, jewelry, weapons (by weapon type),
    shields, off-hand frills, relics, tokens, the rest (user rule 2026-11-29: type first, then slot)."""
    inv, cls, sub = item.inventory_type, item.item_class, item.subclass
    if item.token:
        return (12, 0)
    if cls == ITEM_CLASS_ARMOR and inv in ARMOR_TYPE_SLOTS:
        return (sub - 1, 0) if sub in ARMOR_TYPES else (4, 0)
    if inv == 16:
        return (5, 0)
    if inv in (2, 11, 12):
        return (6, 0)
    if cls == ITEM_CLASS_WEAPON:
        order = list(WEAPON_TYPES)
        return (7, order.index(sub) if sub in order else len(order))
    if inv == 14 or (cls == ITEM_CLASS_ARMOR and sub == 6):
        return (8, 0)
    if inv == 23:
        return (9, 0)
    if inv == 28 or (cls == ITEM_CLASS_ARMOR and sub in RELIC_TYPES):
        return (10, sub)
    return (13, 0)


def slot_rank(inventory_type: int) -> int:
    return SLOT_ORDER.index(inventory_type) if inventory_type in SLOT_ORDER else len(SLOT_ORDER)


def item_labels(inventory_type: int, item_class: int, subclass: int) -> tuple[str, str]:
    """(slot, type) as the row shows them: "Head" / "Plate", "One-Hand" / "Sword", "Finger" / ""."""
    slot = SLOT_LABELS.get(inventory_type, "")
    kind = ""
    if item_class == ITEM_CLASS_ARMOR:
        if inventory_type in ARMOR_TYPE_SLOTS:
            kind = ARMOR_TYPES.get(subclass, "")
        elif subclass == 6:
            kind = "Shield"
        elif subclass in RELIC_TYPES:
            kind = RELIC_TYPES[subclass]
    elif item_class == ITEM_CLASS_WEAPON:
        kind = WEAPON_TYPES.get(subclass, "")
    return slot, kind


def proficiency_for(inventory_type: int, item_class: int, subclass: int) -> int | None:
    if item_class == ITEM_CLASS_ARMOR and (inventory_type in ARMOR_TYPE_SLOTS or subclass == 6):
        return ARMOR_PROFICIENCY.get(subclass)
    if item_class == ITEM_CLASS_WEAPON:
        return WEAPON_PROFICIENCY.get(subclass)
    return None


def class_mask_for(allowable, inventory_type: int, item_class: int, subclass: int) -> int | None:
    """The classes that may use the item when not all may: AllowableClass, or a relic's class; None = everyone."""
    mask = _plain(allowable)
    if mask is not None and 0 < mask and (mask & ALL_CLASSES_MASK) != ALL_CLASSES_MASK \
            and (mask & ALL_CLASSES_MASK) != ALL_CLASSES_MASK & ~(1 << 9):
        return mask & ALL_CLASSES_MASK
    if item_class == ITEM_CLASS_ARMOR and (inventory_type == 28 or subclass in RELIC_TYPES):
        return RELIC_CLASSES.get(subclass)
    return None


def _plain(value) -> int | None:
    try:
        return int(float(value))
    except (TypeError, ValueError):
        return None


@dataclass
class LootList:
    items: list[LootItem]
    picks: int = 1
    chances: dict[int, float] | None = None  # entry -> percent, for an explicit-chance group
    per: int = 0  # a raid list: one item for every this many players (0: `picks` items)


@dataclass
class BossLoot:
    normal: list[LootList] = field(default_factory=list)
    heroic: list[LootList] = field(default_factory=list)
    hardMode: list[LootList] = field(default_factory=list)

    def empty(self) -> bool:
        return not (self.normal or self.heroic or self.hardMode)


def _item_display_icons(path: Path | None) -> dict[int, str]:
    """ItemDisplayInfo.dbc id -> its inventory icon as a texture path (the client's Interface\\Icons\\ folder)."""
    if path is None:
        return {}
    data = path.read_bytes()
    _magic, count, fields, size, _strings = struct.unpack_from("<4sIIII", data, 0)
    if fields < 6 or size != 4 * fields:
        raise JournalError(f"{path}: unexpected ItemDisplayInfo.dbc layout ({fields} fields, {size} bytes a record)")
    strings = data[20 + count * size:]
    out = {}
    for i in range(count):
        base = 20 + i * size
        display = struct.unpack_from("<I", data, base)[0]
        offset = struct.unpack_from("<I", data, base + 4 * 5)[0]  # InventoryIcon_1
        if 0 < offset < len(strings):
            name = strings[offset:strings.index(b"\0", offset)].decode("utf-8", "replace")
            if name:
                out[display] = "Interface\\Icons\\" + name
    return out


def is_gear(item: LootItem) -> bool:
    return item.token or item.inventory_type not in NOT_GEAR_SLOTS


def replay_loot_rows(table: str, entries: set[int], references: set[int] = frozenset()) -> tuple[list[dict], list[str]]:
    """The rows of `table` whose Entry is in `entries` (or whose Reference is in `references`) as the server has them:
    the base table, then every update and module file in apply order. Also the statements on those ids the replay could
    not apply. The other rows are dropped file by file, and only the table's own statements are read, for speed."""
    from lib import loot_tables, sql_dump, sqlcorpus, trainer_state  # noqa: PLC0415

    if not entries and not references:
        return [], []
    base = trainer_state.BASE_SQL_DIR / f"{table}.sql"
    defaults = sql_dump.parse_create_table_defaults(base, table)
    int_columns = sql_dump.parse_create_table_int_columns(base, table)
    ids_re = re.compile(rf"\b(?:{'|'.join(str(i) for i in sorted(entries | references))})\b")
    rows: dict[tuple, dict] = {}
    problems: list[str] = []
    for path in [base, *trainer_state._migration_files_mentioning(table, loose=True)]:
        text = sqlcorpus.read_text(path)
        if path != base:
            text = ";\n".join(s for s in text.split(";\n") if table in s or "SET @" in s) + ";\n"
        skipped: list[str] = []
        sql_dump.apply_composite_key_statements(
            rows, loot_tables.COLUMNS, loot_tables.KEY_COLUMNS, table, text, skipped.append, defaults=defaults,
            source=path.name, int_columns=int_columns,
        )
        problems += [f"{path.name}: a {table} statement the replay cannot apply: {' '.join(s.split())[:100]}"
                     for s in skipped if ids_re.search(s)]
        rows = {key: row for key, row in rows.items()
                if int(row["Entry"]) in entries or int(row.get("Reference") or 0) in references}
    return [{c: row.get(c, defaults.get(c)) for c in loot_tables.COLUMNS} for row in rows.values()], problems


@dataclass
class LootView:
    """The loot side of the journal: the resolved loot plan and everything needed to turn a row into a LootItem."""

    plan: object
    heroic_pairs: dict[int, int]
    items: dict[int, LootItem]
    problems: list[str] = field(default_factory=list)
    declarations: list = field(default_factory=list)  # every lib/dsl/loot.py LootDecl of source/items
    heroic_lootids: dict[int, int] = field(default_factory=dict)  # journal creature -> its heroic body's lootid
    normal_lootids: dict[int, int] = field(default_factory=dict)  # journal creature -> its normal lootid
    hard_mode_pools: set[int] = field(default_factory=set)  # the declared pools at the hard mode tier
    chests: dict[int, list[dict]] = field(default_factory=dict)  # chest loot id -> its gameobject_loot_template rows
    chest_pools: dict[int, list[dict]] = field(default_factory=dict)  # hand SQL pool of a chest -> its rows
    kit_chest_pools: set[int] = field(default_factory=set)  # the pools a chest's KIT_LINK_MODE row links

    @classmethod
    def load(cls, instances: list[dict], registries: list) -> LootView:
        from lib import heroic_templates, item_variants, loot_tables, source, spell_tables  # noqa: PLC0415
        from lib.dsl import items as items_dsl  # noqa: PLC0415

        ids_cfg = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
        merged = items_dsl.load_items_dir(TOOL_ROOT / "source" / "items", ids_cfg=ids_cfg)
        live_items = spell_tables.load_live_item_template_rows()
        expansion = item_variants.expand(
            merged["item_declarations"], ids_cfg=ids_cfg, live_rows=live_items,
            columns=spell_tables.ITEM_TEMPLATE_COLUMNS,
        )
        problems = [f"items: {e}" for e in expansion.errors]
        tokens = {e["id"][1]: e["_decl"] for e in merged.get("item_set_declarations", []) if e["id"][0] == "token"}
        heroic_pairs = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        view = cls(plan=None, heroic_pairs=heroic_pairs, items={}, problems=problems)
        view._resolve_lootids(instances, registries)
        # The creature rows the loot rules read: each journaled boss's normal entry and heroic body with the lootids
        # found above (the rest of the world is not needed to resolve the rows; its warnings are not ours).
        creature_rows = {}
        for entry, lootid in view.normal_lootids.items():
            creature_rows[entry] = {"entry": entry, "lootid": lootid, "name": str(entry)}
            if entry in heroic_pairs:
                heroic = heroic_pairs[entry]
                creature_rows[heroic] = {"entry": heroic, "lootid": view.heroic_lootids.get(entry, lootid),
                                         "name": str(heroic)}
        plan = loot_tables.build(
            merged["loot_declarations"], expansion, ids_cfg=ids_cfg, heroic_pairs=heroic_pairs,
            creature_rows=creature_rows, strict_lootid=False, tokens=tokens, require_heroic_lists=False,
        )
        view.problems += [f"loot: {e}" for e in plan.errors]
        view.plan = plan
        view.problems += view.heroic_lootid_problems()
        view.declarations = [entry["_decl"] for entry in merged["loot_declarations"]]
        view.hard_mode_pools = {d.reference for d in view.declarations if d.reference and d.tier == HARD_MODE_TIER}
        view.load_chests(instances)
        icons = _item_display_icons(_var("var", "extractors", "dbc", "ItemDisplayInfo.dbc"))
        if not icons:
            view.problems.append("no var/extractors/dbc/ItemDisplayInfo.dbc (here or in the shared checkout): the loot "
                                 "rows need it for their icons (README, client DBCs)")
            return view
        view._index_items(expansion, tokens, live_items, icons)
        return view

    def load_chests(self, instances: list[dict]) -> None:
        """The rows of every `chest` id, and of the hand SQL pools they roll (the DSL's pools are in the plan)."""
        ids = {loot_id for inst in instances for boss in inst.get("bosses") or []
               for loot_id in (boss.get("chest") or {}).values()}
        rows, problems = replay_loot_rows("gameobject_loot_template", ids, ids)
        self.kit_chest_pools = {int(r["Reference"]) for r in rows if int(r["LootMode"]) == KIT_LINK_MODE}
        self.chests = {}
        for row in rows:
            if int(row["Entry"]) in ids:
                self.chests.setdefault(int(row["Entry"]), []).append(row)
        pools = {int(row["Reference"]) for found in self.chests.values() for row in found
                 if int(row["Reference"] or 0) and not float(row["Chance"] or 0)
                 and int(row["LootMode"]) != KIT_LINK_MODE} - set(self.plan.references)
        rows, more = replay_loot_rows("reference_loot_template", pools)
        self.chest_pools = {}
        for row in rows:
            self.chest_pools.setdefault(int(row["Entry"]), []).append(row)
        self.problems += [f"chests: {p}" for p in problems + more]

    def _resolve_lootids(self, instances: list[dict], registries: list) -> None:
        """Normal: the lootid a source/npcs declaration gives the creature, else its entry (every stock boss's
        creature_template row drops from its own entry). Heroic: the lootid the instance's world source gives the
        heroic body (`heroic(overrides={entry: {"columns": {"lootid": ...}}})`), else the normal lootid (the heroic
        template copies the normal row)."""
        from lib.dsl import dungeon as dungeon_dsl  # noqa: PLC0415
        from lib.dsl import registry  # noqa: PLC0415

        declared: dict[int, int] = {}
        for reg in registries:
            for row in [*reg.creature_templates, *reg.creature_template_edits]:
                if "lootid" in row and _plain(row["lootid"]) is not None:
                    declared[int(row["entry"])] = _plain(row["lootid"])
        for inst in instances:
            heroic_override: dict[int, int] = {}
            stem = inst.get("world_source") or inst["instance"]
            path = TOOL_ROOT / "source" / "world" / "dungeons" / f"{stem}.py"
            has_heroic_bodies = inst.get("heroic_level") is not None and any(
                entry in self.heroic_pairs for boss in inst.get("bosses") or []
                for entry in [boss.get("creature"), *(boss.get("covers") or [])])
            if not path.is_file() and (has_heroic_bodies or inst.get("world_source")):
                self.problems.append(
                    f"{inst['instance']}: no world source {path.relative_to(TOOL_ROOT)} for its heroic lootids (set "
                    "world_source: to the source/world/dungeons stem of its map)")
            if path.is_file():
                reg = registry.load_class_file(path, **_dsl_kwargs())
                for decl in reg.dungeons:
                    spec = decl.get("heroic")
                    if not spec:
                        continue
                    for entry, values in dungeon_dsl.override_dict(spec).items():
                        lootid = (values.get("columns") or {}).get("lootid")
                        if lootid is not None:
                            heroic_override[entry] = int(lootid)
            for boss in inst.get("bosses") or []:
                for entry in [boss.get("creature"), *(boss.get("covers") or [])]:
                    if not is_int(entry):
                        continue
                    normal = declared.get(entry, entry)
                    self.normal_lootids[entry] = normal
                    if inst.get("heroic_level") is not None and entry in self.heroic_pairs:
                        self.heroic_lootids[entry] = heroic_override.get(entry, normal)

    def heroic_lootid_problems(self) -> list[str]:
        """A heroic body with loot rows of its own entry (its heroic list) whose resolved lootid is another one: the
        world source did not give it its own lootid, so the Heroic tab would show some other list."""
        own = {entry for entry, _group in self.plan.groups}
        return [f"heroic body {self.heroic_pairs[entry]} (of {entry}) has loot rows of its own, but its lootid "
                f"resolves to {lootid} (the world source's heroic() override is missing)"
                for entry, lootid in sorted(self.heroic_lootids.items())
                if self.heroic_pairs[entry] in own and lootid != self.heroic_pairs[entry]]

    def _index_items(self, expansion, tokens: dict, live_items: dict, icons: dict[int, str]) -> None:
        from lib import loot_tables  # noqa: PLC0415

        def make(entry: int, name: str, quality, ilvl, inv, cls, sub, display, allowable, token_slots=None):
            icon = icons.get(_plain(display) or 0)
            if token_slots is not None:
                slot = ", ".join(SLOT_LABELS.get(s, str(s)) for s in token_slots)
                self.items[entry] = LootItem(entry, name, _plain(quality) or 0, _plain(ilvl) or 0, 0,
                                             _plain(cls) or 0, _plain(sub) or 0, icon or "", slot, "Token",
                                             token=True)
                return
            inv, cls, sub = _plain(inv) or 0, _plain(cls) or 0, _plain(sub) or 0
            slot, kind = item_labels(inv, cls, sub)
            self.items[entry] = LootItem(
                entry, name, _plain(quality) or 0, _plain(ilvl) or 0, inv, cls, sub, icon or "", slot, kind,
                proficiency_for(inv, cls, sub), class_mask_for(allowable, inv, cls, sub),
            )

        for item in expansion.items:
            for tier in item.tiers:
                row = {**item.source_row, **item.like_columns, **tier.columns}
                make(tier.entry, loot_tables._item_name(item, tier), tier.quality, tier.ilvl, item.inventory_type,
                     item.item_class, item.subclass, row.get("displayid"), row.get("AllowableClass"))
        for token in tokens.values():
            like = live_items.get(token.like, {})
            columns = dict(token.columns)
            for tier_name, entry in token.entries:
                spec = token.ladder.tier(tier_name)
                explicit = spec is not None and spec.explicit
                make(entry, token.name, spec.quality if explicit else token.quality,
                     spec.ilvl if explicit else token.ilvl, 0, like.get("class"), like.get("subclass"),
                     columns.get("displayid", like.get("displayid")), None, token_slots=token.slots)
        self._live_items = live_items
        self._icons = icons

    def item(self, entry: int) -> LootItem | None:
        """A declared item tier or token, else the live item_template row (a `loot_chance()` row names any entry)."""
        if entry in self.items:
            return self.items[entry]
        row = getattr(self, "_live_items", {}).get(entry)
        if row is None:
            return None
        inv, cls, sub = (_plain(row.get(c)) or 0 for c in ("InventoryType", "class", "subclass"))
        slot, kind = item_labels(inv, cls, sub)
        found = LootItem(
            entry, str(row.get("name") or entry), _plain(row.get("Quality")) or 0, _plain(row.get("ItemLevel")) or 0,
            inv, cls, sub, self._icons.get(_plain(row.get("displayid")) or 0, ""), slot, kind,
            proficiency_for(inv, cls, sub), class_mask_for(row.get("AllowableClass"), inv, cls, sub),
        )
        self.items[entry] = found
        return found

    def lists(self, lootid: int) -> tuple[list[LootList], list[LootList], list[str]]:
        """(default lists, hard mode lists, problems) of one lootid, in group order. A list group's rows (or its
        picks pool's) are the items; an explicit-chance group keeps its equippable items and tokens, with chances."""
        plan = self.plan
        default: list[LootList] = []
        hard: list[LootList] = []
        problems: list[str] = []
        for (entry, group), rows in sorted(plan.groups.items()):
            if entry != lootid or not rows:
                continue
            chance_group = (entry, group) in plan.chance_groups
            by_mode: dict[bool, LootList] = {}
            for row in rows:
                mode = int(row["LootMode"])
                if mode in SKIPPED_LOOT_MODES:
                    continue
                ref = int(row["Reference"] or 0)
                kit = mode == KIT_LINK_MODE and ref
                if mode not in LOOT_MODES and not kit:
                    problems.append(f"lootid {lootid} group {group}: LootMode {mode:#x} is not one the journal knows "
                                    f"(LOOT_MODES, SKIPPED_LOOT_MODES, KIT_LINK_MODE)")
                    continue
                hard_mode = ref in self.hard_mode_pools if kit else LOOT_MODES[mode]
                members = plan.references.get(ref, []) if ref else [row]
                if ref and not members:
                    problems.append(f"lootid {lootid} group {group}: reference {ref} has no rows")
                    continue
                target = by_mode.setdefault(hard_mode, LootList(items=[], chances={} if chance_group else None))
                if kit:
                    target.per = KIT_HARD_MODE_PER if hard_mode else KIT_PER
                elif ref and not chance_group:
                    target.picks = int(row["MaxCount"])
                for member in members:
                    item = self.item(int(member["Item"]))
                    if item is None:
                        problems.append(f"lootid {lootid} group {group}: item {member['Item']} resolves to nothing")
                        continue
                    if (chance_group or kit) and not is_gear(item):
                        continue  # a key, a mount, a novelty, a bag or a quest item: not gear
                    if not item.icon:
                        problems.append(f"lootid {lootid} group {group}: item {item.entry} ({item.name}) has no icon")
                    target.items.append(item)
                    if chance_group:
                        target.chances[item.entry] = float(row["Chance"])
            for hard_mode, found in sorted(by_mode.items()):
                if found.items:
                    found.items.sort(key=lambda i: i.sort_key)
                    (hard if hard_mode else default).append(found)
        return default, hard, problems

    def chest_lists(self, loot_id: int, bit: int | None = None) -> tuple[list[LootList], list[LootList], list[str]]:
        """`lists` for a chest (docstring, "Chests"). `bit`: the LootMode bit of the difficulty, for one chest that
        serves both; None for a chest of its own, where the LootMode tells the hard mode list."""
        problems: list[str] = []
        where = f"chest {loot_id}"
        if loot_id in self.kit_chest_pools:   # the instance code draws the raid's items from the pool
            pool = [self.item(int(row["Item"])) for row in self.plan.references.get(loot_id, [])]
            found = LootList(sorted((i for i in pool if i and is_gear(i)), key=lambda i: i.sort_key), per=KIT_PER)
            if None in pool or not found.items:
                problems.append(f"{where}: the pool has no gear or an item that resolves to nothing")
            return [found] if found.items else [], [], problems
        if loot_id not in self.chests:
            return [], [], [f"{where}: no gameobject_loot_template rows, and no chest links it as a raid pool"]
        lists: dict[tuple[bool, int, bool], LootList] = {}   # (hard mode, group, explicit chances)
        for row in sorted(self.chests[loot_id], key=lambda r: (int(r["GroupId"]), int(r["Item"]))):
            mode, group, chance = int(row["LootMode"]), int(row["GroupId"]), float(row["Chance"] or 0)
            ref = int(row["Reference"] or 0)
            if mode in SKIPPED_LOOT_MODES or mode == KIT_LINK_MODE:
                continue
            if int(row["QuestRequired"] or 0) or (ref and chance):   # a quest item, a world drop or recipe pool
                continue
            if mode not in ((1, 2, 3) if bit else LOOT_MODES):
                problems.append(f"{where} group {group}: LootMode {mode:#x} is not one the journal knows")
                continue
            if bit and not mode & bit:
                continue
            members = (self.plan.references.get(ref) or self.chest_pools.get(ref, [])) if ref else [row]
            if not members:
                problems.append(f"{where} group {group}: reference {ref} has no rows")
            key = (bit is None and LOOT_MODES[mode], group, chance > 0)
            target = lists.setdefault(key, LootList(items=[], chances={} if chance else None))
            if ref:
                target.picks = int(row["MaxCount"])
            for member in members:
                if bit and not int(member["LootMode"]) & bit:
                    continue
                item = self.item(int(member["Item"]))
                if item is None or (ref and int(member["Reference"] or 0)):
                    problems.append(f"{where} group {group}: item {member['Item']} resolves to nothing")
                    continue
                if not is_gear(item):
                    continue
                if not item.icon:
                    problems.append(f"{where} group {group}: item {item.entry} ({item.name}) has no icon")
                target.items.append(item)
                if chance:
                    target.chances[item.entry] = chance
        default: list[LootList] = []
        hard: list[LootList] = []
        for (hard_mode, _group, _chance), found in sorted(lists.items()):
            if found.items:
                found.items.sort(key=lambda i: i.sort_key)
                (hard if hard_mode else default).append(found)
        if not default:
            problems.append(f"{where}: no gear")
        return default, hard, problems

    def boss_loot(self, inst: dict, boss: dict) -> tuple[BossLoot, list[str]]:
        """The page's loot, per difficulty: the lists of its creature and every `covers` entry, then its chest's."""
        out = BossLoot()
        problems: list[str] = []
        where = f"{inst.get('instance')}: {boss.get('key')}"
        seen: set[tuple[str, int]] = set()

        def add(difficulty: str, lootid: int, resolved: tuple) -> None:
            default, hard, found = resolved
            problems.extend(f"{where}: {p}" for p in found)
            getattr(out, difficulty).extend(default)
            if hard and difficulty == "normal":
                problems.append(f"{where}: lootid {lootid} has a hard mode group on Normal (the journal shows "
                                "hard mode loot on the Heroic tab only)")
            elif hard:
                out.hardMode.extend(hard)

        for entry in [boss.get("creature"), *(boss.get("covers") or [])]:
            for difficulty, lootid in (("normal", self.normal_lootids.get(entry)),
                                       ("heroic", self.heroic_lootids.get(entry))):
                if lootid is None or (difficulty, lootid) in seen:
                    continue
                seen.add((difficulty, lootid))
                add(difficulty, lootid, self.lists(lootid))
        chest = boss.get("chest") or {}
        shared = chest.get("normal") == chest.get("heroic")
        for difficulty, bit in (("normal", 1), ("heroic", 2)):
            if difficulty in chest:
                add(difficulty, chest[difficulty], self.chest_lists(chest[difficulty], bit if shared else None))
        return out, problems


def _dsl_kwargs() -> dict:
    """The DSL loader arguments for an offline load (no SQL replay): the creature and trainer checks accept
    everything; the live rows are loaded only if a file asks for them."""
    from lib import dbcfmt, source, spell_tables, state  # noqa: PLC0415

    return dict(
        ids_cfg=source.load_ids(TOOL_ROOT / "source" / "ids.yaml"), trainer_index=_AnyTrainer(),
        existing_group_ids=_AnySet(), shapeshift_index={}, existing_creature_rows=_AnyRows(),
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=spell_tables.dsl_live_data(
            {}, spell_tables.load_live_item_template_rows,
            lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY),
            lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
            lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY),
        ),
    )


def resolve_loot(instances: list[dict], view: LootView) -> tuple[dict[tuple[str, str], BossLoot], list[str]]:
    """(instance, boss) -> the page's loot (pages with no declared gear are absent), and every problem."""
    out: dict[tuple[str, str], BossLoot] = {}
    problems = list(view.problems)
    for inst in instances:
        for boss in inst.get("bosses") or []:
            loot, found = view.boss_loot(inst, boss)
            problems += found
            if inst.get("heroic_level") is None:
                loot.heroic, loot.hardMode = [], []
            if not loot.empty():
                out[(inst["instance"], boss["key"])] = loot
    return out, problems


# --- rendering ---------------------------------------------------------------------------------------------------


_LUA_ESCAPES = {"\\": "\\\\", '"': '\\"', "\n": "\\n", "\r": "\\r", "\t": "\\t"}


def lua_string(text: str) -> str:
    """`text` as a double-quoted Lua string literal (the escape set of write_class_advancement.py)."""
    out = []
    for ch in str(text):
        if ch in _LUA_ESCAPES:
            out.append(_LUA_ESCAPES[ch])
        elif ord(ch) < 0x20 or ord(ch) == 0x7F:
            out.append(f"\\{ord(ch):03d}")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def _lua_list(values) -> str:
    return "{ " + ", ".join(lua_string(v) if isinstance(v, str) else str(v) for v in values) + " }" if values else "{}"


def instance_order(instances: list[dict]) -> list[dict]:
    """By band, then the first level of the range, then the name."""
    return sorted(instances, key=lambda i: (BANDS.index(i["band"]), int(str(i["levels"]).split("-")[0]), i["name"]))


HEADER = (
    "-- Generated by apps/dbc-tools/write_journal.py from apps/dbc-tools/source/journal/*.yaml. Do not edit.\n"
    "-- ENCOUNTER_JOURNAL = { { key, name, map, band, levels, heroicLevel, zoneNames, lfgIds, floors,\n"
    "-- subzones, story, bosses = { { key, name, creature, covers, kind, lore, overview, heroicOverview,\n"
    "-- roles = { tank, healer, damage }, heroicRoles, sections = { { title, heroicTitle, heroicOnly,\n"
    "-- abilities = { { name, spell, icon, tags, heroicTags, heroicOnly, normalOnly, text,\n"
    "-- heroicText } } } } } } } }, instances by band then level, bosses in kill order.\n"
    "-- A Normal page hides heroicOnly rows and sections; a Heroic page hides normalOnly rows and uses\n"
    "-- heroicOverview, heroicText, heroicTags, heroicTitle and heroicRoles where set. icon is the resolved texture\n"
    "-- path; tags are in ENCOUNTER_JOURNAL_TAGS order. zoneNames are other names the current-instance jump matches.\n"
    "-- lfgIds are the page's Dungeon Finder entries. Pages that share a map have floors (the client's dungeon map\n"
    "-- levels) or subzones (its room names).\n"
    "-- A boss's loot = { normal, heroic, hardMode } holds lists of { picks, per, chance, items = { { id, name,\n"
    "-- quality, ilvl, slot, type, icon, equip, class, subclass, prof, classes, token, chance } } }, items by\n"
    "-- type then slot; hardMode shows on the Heroic tab. ENCOUNTER_JOURNAL_TAG_TEXT[tag] is each tag's tooltip\n"
    "-- (.agents/plans/dungeon-journal/dungeon-journal.PLAN.md, section 3).\n"
)


def render_lua(instances: list[dict], icons: dict[tuple, str], loot: dict | None = None) -> str:
    ordered = instance_order(instances)
    lines = [HEADER.rstrip("\n"), f"ENCOUNTER_JOURNAL_BANDS = {_lua_list(BANDS)}",
             f"ENCOUNTER_JOURNAL_TAGS = {_lua_list(TAGS)}", "ENCOUNTER_JOURNAL_TAG_TEXT = {"]
    lines += [f"  {tag} = {lua_string(TAG_TEXT[tag])}," for tag in TAGS]
    lines += ["}", "ENCOUNTER_JOURNAL = {"]
    for inst in ordered:
        lines.append("  {")
        lines.append(
            f"    key = {lua_string(inst['instance'])}, name = {lua_string(inst['name'])}, map = {inst['map']},"
        )
        head = f"    band = {lua_string(inst['band'])}, levels = {lua_string(str(inst['levels']))},"
        if inst.get("heroic_level") is not None:
            head += f" heroicLevel = {inst['heroic_level']},"
        lines.append(head)
        if inst.get("zone_names"):
            lines.append(f"    zoneNames = {_lua_list(inst['zone_names'])},")
        for key, lua_key in (("lfg_ids", "lfgIds"), ("floors", "floors"), ("subzones", "subzones")):
            if inst.get(key):
                lines.append(f"    {lua_key} = {_lua_list(inst[key])},")
        lines.append(f"    story = {lua_string(inst['story'])},")
        lines.append("    bosses = {")
        for boss in inst["bosses"]:
            lines += _boss_lines(inst, boss, icons, (loot or {}).get((inst["instance"], boss["key"])))
        lines += ["    },", "  },"]
    lines.append("}")
    lines.append("ENCOUNTER_JOURNAL_BY_MAP = {")
    first_page: dict[int, int] = {}
    for n, inst in enumerate(ordered, 1):
        first_page.setdefault(inst["map"], n)
    lines += [f"  [{map_id}] = {n}," for map_id, n in first_page.items()]
    lines.append("}")
    return "\n".join(lines) + "\n"


def tag_order(tags) -> list[str]:
    """`tags` in TAGS (display) order."""
    return sorted(tags or [], key=TAGS.index)


def _roles_line(roles: dict) -> str:
    return "{ " + ", ".join(f"{r} = {lua_string(roles[r])}" for r in ROLES if r in roles) + " }"


def _loot_item_line(item: LootItem, chance: float | None) -> str:
    parts = [f"id = {item.entry}", f"name = {lua_string(item.name)}", f"quality = {item.quality}",
             f"ilvl = {item.ilvl}", f"slot = {lua_string(item.slot)}", f"type = {lua_string(item.type)}",
             f"icon = {lua_string(item.icon)}", f"equip = {item.inventory_type}", f"class = {item.item_class}",
             f"subclass = {item.subclass}"]
    if item.proficiency is not None:
        parts.append(f"prof = {item.proficiency}")
    if item.classes is not None:
        parts.append(f"classes = {item.classes}")
    if item.token:
        parts.append("token = true")
    if chance is not None:
        parts.append(f"chance = {chance:g}")
    return "{ " + ", ".join(parts) + " },"


def _loot_lines(loot: BossLoot) -> list[str]:
    lines = ["        loot = {"]
    for difficulty in DIFFICULTIES:
        lists = getattr(loot, difficulty)
        if not lists:
            continue
        lines.append(f"          {difficulty} = {{")
        for found in lists:
            head = "            {"
            if found.picks > 1:
                head += f" picks = {found.picks},"
            if found.per:
                head += f" per = {found.per},"
            if found.chances is not None:
                head += " chance = true,"
            lines += [head + " items = {"]
            for item in found.items:
                chance = found.chances.get(item.entry) if found.chances is not None else None
                lines.append("              " + _loot_item_line(item, chance))
            lines.append("            } },")
        lines.append("          },")
    lines.append("        },")
    return lines


def _boss_lines(inst: dict, boss: dict, icons: dict[tuple, str], loot: BossLoot | None = None) -> list[str]:
    head = (f"      {{ key = {lua_string(boss['key'])}, name = {lua_string(boss['name'])}, "
            f"creature = {boss['creature']},")
    if boss.get("covers"):
        head += f" covers = {_lua_list(boss['covers'])},"
    if boss.get("kind"):
        head += f" kind = {lua_string(boss['kind'])},"
    lines = [head, f"        lore = {lua_string(boss['lore'])},", f"        overview = {lua_string(boss['overview'])},"]
    if boss.get("heroic_overview"):
        lines.append(f"        heroicOverview = {lua_string(boss['heroic_overview'])},")
    lines.append(f"        roles = {_roles_line(boss['roles'])},")
    if boss.get("heroic_roles"):
        lines.append(f"        heroicRoles = {_roles_line(boss['heroic_roles'])},")
    lines.append("        sections = {")
    for si, section in enumerate(boss["sections"]):
        head = f"          {{ title = {lua_string(section['title'])},"
        if section.get("heroic_title"):
            head += f" heroicTitle = {lua_string(section['heroic_title'])},"
        if section.get("heroic_only"):
            head += " heroicOnly = true,"
        lines += [head, "            abilities = {"]
        for ai, ability in enumerate(section["abilities"]):
            parts = [f"name = {lua_string(ability['name'])}"]
            if ability.get("spell") is not None:
                parts.append(f"spell = {ability['spell']}")
            parts.append(f"icon = {lua_string(icons[(inst['instance'], boss['key'], si, ai)])}")
            parts.append(f"tags = {_lua_list(tag_order(ability.get('tags')))}")
            if "heroic_tags" in ability:
                parts.append(f"heroicTags = {_lua_list(tag_order(ability['heroic_tags']))}")
            if ability.get("heroic_only"):
                parts.append("heroicOnly = true")
            if ability.get("normal_only"):
                parts.append("normalOnly = true")
            lines.append("              { " + ", ".join(parts) + ",")
            lines.append(f"                text = {lua_string(ability['text'])},")
            if ability.get("heroic_text"):
                lines.append(f"                heroicText = {lua_string(ability['heroic_text'])},")
            lines.append("              },")
        lines += ["            } },"]
    lines += ["        },"]
    if loot is not None and not loot.empty():
        lines += _loot_lines(loot)
    lines += ["      },"]
    return lines


# --- entry point ---------------------------------------------------------------------------------------------------


def build(journal_dir: Path = JOURNAL_DIR, index: SpellIndex | None = None, loot_view: LootView | None = None,
          registries: list | None = None) -> str:
    """The Lua file's text. Raises JournalError listing every problem. `loot_view` (LootView.load, about 30 s: the
    item_template replay and the item expansion) and `registries` (load_npc_registries) may be passed in to reuse."""
    instances = load_instances(journal_dir)
    problems = validate(instances) + tag_text_problems()
    if problems:
        raise JournalError("\n  ".join(["the journal source has problems:", *problems]))
    if index is None or loot_view is None:
        registries = registries if registries is not None else load_npc_registries()
    index = index or SpellIndex.load(registries)
    if not index.stock_loaded:
        raise JournalError("no stock Spell.dbc in var/extractors/dbc/ (here or in the shared checkout)")
    if not index.icons:
        raise JournalError("no SpellIcon.dbc working copy or spell_icon_names.csv (here or in the shared checkout)")
    icons, problems = resolve_icons(instances, index)   # held instances too: their rows must stay sound
    if problems:
        raise JournalError("\n  ".join(["unresolved spells or icons:", *problems]))
    loot_view = loot_view or LootView.load(instances, registries)
    loot, problems = resolve_loot(instances, loot_view)   # held instances too
    if problems:
        raise JournalError("\n  ".join(["unresolved loot:", *problems]))
    return render_lua(shipped(instances), icons, loot)


def _write(path: Path, text: str, check: bool) -> bool:
    """True when `path` is stale. Writes it unless `check`."""
    stale = not path.is_file() or path.read_bytes() != text.encode("utf-8")
    if check:
        print(f"stale: {path}" if stale else f"{path} is current")
    elif stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode("utf-8"))
        print(f"wrote {path} ({len(text.encode('utf-8'))} bytes)")
    else:
        print(f"{path} is current")
    return stale


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="exit 1 if the file is stale, write nothing")
    parser.add_argument("--out", type=Path, default=OUT_PATH, help=f"output file (default: {OUT_PATH})")
    args = parser.parse_args()
    try:
        text = build()
    except JournalError as error:
        print(f"ERROR: {error}")
        return 1
    stale = _write(args.out, text, args.check)
    return 1 if args.check and stale else 0


if __name__ == "__main__":
    sys.exit(main())
