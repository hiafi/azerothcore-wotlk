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
    band: Early                    # one of BANDS
    levels: "17-20"                # the level range shown on the instance page (text, "N-M")
    heroic_level: 60               # optional: the instance has a Heroic at this level
    zone_names: [Deadmines]        # optional: other names the client may report for the instance (GetInstanceInfo's
                                   # name or the zone text), matched like `name` when the window opens inside it
    story: >-                      # the instance page's paragraph
    bosses:                        # in kill order
      - key: rhahkzor
        name: Rhahk'Zor
        creature: 644              # the model on the page (creature_template entry)
        covers: [643]              # optional: other boss-script entries this page describes (Sneed in his Shredder)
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
      { key, name, map, band, levels, heroicLevel?, zoneNames? = { ... }, story,
        bosses = {                                      -- kill order
          { key, name, creature, covers?, kind?, lore, overview, heroicOverview?,
            roles = { tank, healer, damage }, heroicRoles? = { tank?, healer?, damage? },
            sections = {
              { title, heroicTitle?, heroicOnly?,
                abilities = {
                  { name, spell?, icon, tags = { ... }, heroicTags? = { ... }, heroicOnly?, normalOnly?, text,
                    heroicText? },               -- tags and heroicTags in ENCOUNTER_JOURNAL_TAGS order
                } },
            } },
        } },
    }
    ENCOUNTER_JOURNAL_BY_MAP = { [map] = index into ENCOUNTER_JOURNAL }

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


INSTANCE_REQUIRED = ("instance", "name", "map", "band", "levels", "story", "bosses")
INSTANCE_OPTIONAL = ("heroic_level", "zone_names", "status", "held_reason")
BOSS_REQUIRED = ("key", "name", "creature", "lore", "overview", "roles", "sections")
BOSS_OPTIONAL = ("covers", "kind", "heroic_overview", "heroic_roles")
SECTION_REQUIRED = ("title", "abilities")
SECTION_OPTIONAL = ("heroic_title", "heroic_only")
ABILITY_REQUIRED = ("name", "text")
ABILITY_OPTIONAL = ("spell", "icon", "tags", "heroic_tags", "heroic_only", "normal_only", "heroic_text")


def validate(instances: list[dict]) -> list[str]:
    """Every schema, tag, difficulty, length and number problem of `instances` (an empty list = shippable)."""
    problems: list[str] = []
    keys, maps = set(), set()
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
        elif inst["map"] in maps:
            problems.append(f"{where}: duplicate map {inst['map']}")
        maps.add(inst.get("map"))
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
    from lib import dbcfmt, source, spell_tables, state  # noqa: PLC0415 - heavy, only for the DSL load
    from lib.dsl import registry  # noqa: PLC0415

    kwargs = dict(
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
    for inst in instances:
        for boss in inst["bosses"]:
            for si, section in enumerate(boss["sections"]):
                for ai, ability in enumerate(section["abilities"]):
                    where = f"{inst['instance']}: {boss['key']}: {ability['name']}"
                    spell_id = ability.get("spell")
                    if spell_id is not None and spell_id not in index.spells:
                        problems.append(f"{where}: spell {spell_id} is in neither dbc-tools source nor Spell.dbc")
                    icon = ability.get("icon") or (index.icon_for(spell_id) if spell_id is not None else None)
                    if not icon:
                        problems.append(f"{where}: spell {spell_id} has no icon")
                        continue
                    icons[(inst["instance"], boss["key"], si, ai)] = icon
    return icons, problems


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
    "-- ENCOUNTER_JOURNAL = { { key, name, map, band, levels, heroicLevel, zoneNames, story, bosses = { { key, name,\n"
    "-- creature, covers, kind, lore, overview, heroicOverview, roles = { tank, healer, damage }, heroicRoles,\n"
    "-- sections = { { title, heroicTitle, heroicOnly, abilities = { { name, spell, icon, tags, heroicTags,\n"
    "-- heroicOnly, normalOnly, text, heroicText } } } } } } } }, instances by band then level, bosses in kill order.\n"
    "-- A Normal page hides heroicOnly rows and sections; a Heroic page hides normalOnly rows and uses\n"
    "-- heroicOverview, heroicText, heroicTags, heroicTitle and heroicRoles where set. icon is the resolved texture\n"
    "-- path; tags are in ENCOUNTER_JOURNAL_TAGS order. zoneNames are other names the current-instance jump matches.\n"
    "-- ENCOUNTER_JOURNAL_TAG_TEXT[tag] is each tag's tooltip\n"
    "-- (.agents/plans/dungeon-journal/dungeon-journal.PLAN.md, section 3).\n"
)


def render_lua(instances: list[dict], icons: dict[tuple, str]) -> str:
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
        lines.append(f"    story = {lua_string(inst['story'])},")
        lines.append("    bosses = {")
        for boss in inst["bosses"]:
            lines += _boss_lines(inst, boss, icons)
        lines += ["    },", "  },"]
    lines.append("}")
    lines.append("ENCOUNTER_JOURNAL_BY_MAP = {")
    lines += [f"  [{inst['map']}] = {n}," for n, inst in enumerate(ordered, 1)]
    lines.append("}")
    return "\n".join(lines) + "\n"


def tag_order(tags) -> list[str]:
    """`tags` in TAGS (display) order."""
    return sorted(tags or [], key=TAGS.index)


def _roles_line(roles: dict) -> str:
    return "{ " + ", ".join(f"{r} = {lua_string(roles[r])}" for r in ROLES if r in roles) + " }"


def _boss_lines(inst: dict, boss: dict, icons: dict[tuple, str]) -> list[str]:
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
    lines += ["        } },"]
    return lines


# --- entry point ---------------------------------------------------------------------------------------------------


def build(journal_dir: Path = JOURNAL_DIR, index: SpellIndex | None = None) -> str:
    """The Lua file's text. Raises JournalError listing every problem."""
    instances = load_instances(journal_dir)
    problems = validate(instances) + tag_text_problems()
    if problems:
        raise JournalError("\n  ".join(["the journal source has problems:", *problems]))
    index = index or SpellIndex.load()
    if not index.stock_loaded:
        raise JournalError("no stock Spell.dbc in var/extractors/dbc/ (here or in the shared checkout)")
    if not index.icons:
        raise JournalError("no SpellIcon.dbc working copy or spell_icon_names.csv (here or in the shared checkout)")
    icons, problems = resolve_icons(instances, index)   # held instances too: their rows must stay sound
    if problems:
        raise JournalError("\n  ".join(["unresolved spells or icons:", *problems]))
    return render_lua(shipped(instances), icons)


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
