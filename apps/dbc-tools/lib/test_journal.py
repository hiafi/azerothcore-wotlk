"""
Dungeon Journal, stage J1: the journal source (source/journal/*.yaml) and its generator (write_journal.py). Offline:
no DB, no docker.

Rule tests (fixtures): the schema, the tags, the difficulty rules (heroic_text and heroic_tags only on a row that
exists on both difficulties), the length caps, the "no numbers" lint and its allow-list, the Lua escaping and the
instance order.

Data tests (the real source):
  - every file validates;
  - every `spell` resolves (dbc-tools source/npcs, then the stock Spell.dbc) to an icon path (skipped when neither
    this checkout nor the shared one has var/extractors/dbc/Spell.dbc and the SpellIcon working copy);
  - every `creature` / `covers` entry is a real creature of that instance: the dungeon's creature list in
    source/world/dungeons/<world_source or instance>.py (the generated CREATURES block, extracted from the live world
    DB, plus its `extra=` boss-kit entries), and its `map` is that file's `dungeon(<map>, ...)`;
  - coverage: every boss with a rework script has a page. A boss is a `boss_*` script registered in
    modules/mod-dungeon-bosses/src/<Dungeon>/*.cpp (`Register...(boss_x)` or a `"boss_x"` script name) whose
    ScriptName a source/npcs declaration binds to a creature entry, or a script on EXTRA_BOSS_SCRIPTS (reworked
    bosses and encounter partners registered under an `npc_` name, with their entries); that entry must be some
    page's `creature` or `covers` among the journal files of that dungeon (one, or one per part of a shared map).
    Dungeons on NOT_WRITTEN_YET and held instances
    (`status: held`) are skipped (J4 shrinks the list); a listed dungeon that has a journal file, or a dungeon with
    boss scripts on neither side, fails;
  - the Finder: every normal and heroic Dungeon Finder entry of a journaled map (stock LFGDungeons.dbc and the
    declared rows of source/world/lfg_*.py) is on one page, and `levels` is the entries' recommended range;
  - the render is deterministic;
  - loot (J8, `LootDataTests`, about 30 s: one `LootView.load` for the class): every journaled boss whose lootids
    have a declared list or explicit-chance gear row gets loot, held instances included (they resolve, they are not
    written); every item resolves (name, icon); a hard mode list sits only under `hardMode` and holds exactly the
    boss's LootMode 2 rows and hard mode kit pools; every list is sorted by type, then slot; every LootMode of every
    `*_loot.py` is one of a hand-written set and every lootid of every file splits without a problem; hand-checked
    tables of lootids and of chests give the expected lists; every journaled boss has loot or is on
    NO_LOOT_OF_THEIR_OWN. Skipped
    without var/extractors/dbc/ItemDisplayInfo.dbc (here or in the shared checkout).

Loot rule tests (fixtures, `LootRuleTests`): the type and slot order, the labels, the filter fields, the Lua shape and
how `LootView.lists` splits a lootid's groups (lists, a picks pool, explicit chances, hard mode).

Do not run the file directly (`python lib/test_journal.py` puts lib/ first on sys.path, and its source.py shadows the
source/ package the item sources import from, so the loot tests error); `run_tests.py` or `pytest` both work:

    cd apps/dbc-tools && .venv/bin/python3 run_tests.py lib/test_journal.py
"""

from __future__ import annotations

import copy
import dataclasses
import re
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import write_journal as W  # noqa: E402

LOOT_MODE_HARD_MODE_1 = 0x2   # SharedDefines.h: the only LootMode the journal files as hard mode
# The hard mode lists the kill code draws (Hakkar's ladder chest, Ragnaros), by their pool.
KIT_HARD_MODE_POOLS = {1700959, 1702030}

# (instance, boss) pages whose boss drops no gear of its own, on purpose.
NO_LOOT_OF_THEIR_OWN = {
    ("scholomance", "kirtonos"),            # 10506
    ("zul_farrak", "sandfury_executioner"),  # 7274: his loot is on Sezz'ziz
}

MODULE_SRC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
DUNGEON_DIR = TOOL_ROOT / "source" / "world" / "dungeons"

# modules/mod-dungeon-bosses/src/<Dungeon> -> the journal's instance key (the source/journal/<key>.yaml stem, the
# source/world/dungeons/<key>.py stem).
INSTANCE_OF_DIR = {
    "BlackfathomDeeps": "blackfathom_deeps", "BlackrockDepths": "blackrock_depths",
    "BlackrockSpire": "blackrock_spire", "Deadmines": "deadmines", "DireMaul": "dire_maul",
    "Gnomeregan": "gnomeregan", "Maraudon": "maraudon", "MoltenCore": "molten_core",
    "RagefireChasm": "ragefire_chasm", "RazorfenDowns": "razorfen_downs", "RazorfenKraul": "razorfen_kraul",
    "ScarletMonastery": "scarlet_monastery", "Scholomance": "scholomance", "ShadowfangKeep": "shadowfang_keep",
    "Stockade": "stormwind_stockade", "Stratholme": "stratholme", "SunkenTemple": "sunken_temple",
    "Uldaman": "uldaman", "WailingCaverns": "wailing_caverns", "WorldBosses": "world_bosses",
    "ZulFarrak": "zul_farrak", "ZulGurub": "zul_gurub",
}

# Dungeons whose journal pages are not written yet (J4 and J5 remove them as they land). A journal file with
# `status: held` (Deadmines, J1b ruling 3) is skipped by the coverage test the same way, but stays off this list.
NOT_WRITTEN_YET: frozenset[str] = frozenset()

_SCRIPT_RES = (re.compile(r"Register\w*\(\s*(boss_[a-z0-9_]+)"), re.compile(r'"(boss_[a-z0-9_]+)"'))
_ANY_SCRIPT_RE = re.compile(r"Register\w*\(\s*([a-z][a-z0-9_]+)")

# Reworked bosses and boss-encounter partners whose script is not named boss_* (J2 review M3), by dungeon dir:
# script -> the creature entries it drives (the page's `creature` or `covers`). The entries are written out because
# some are bound by hand SQL, not by source/npcs (Sergeant Bly's crew: rev_skeleton_zul_farrak.sql); where source/npcs
# binds the script too, the test checks the two agree. Audited 2026-12-27 against every non-boss_ creature script
# in modules/mod-dungeon-bosses/src and each dungeon doc's encounter list: adds, event NPCs, look-alike copies and
# hard-mode-only scripts (the BRD Ring encore, Maraudon's khans, Scholomance's examiners) stay off. Recheck a
# dungeon's doc against this list when its J4 wave starts. Ribbly Screwspigot and Plugger Spazzring (BRD) have no
# rework creature script, so no script test can see them; their pages are checked by hand.
EXTRA_BOSS_SCRIPTS: dict[str, dict[str, tuple[int, ...]]] = {
    "BlackrockDepths": {
        "npc_fineous_darkvire_rework": (9056,),     # Fineous Darkvire, required (encounter list row 5)
        "npc_phalanx_rework": (9502,),              # Phalanx, optional
        "npc_verek_rework": (9042,),                # Verek, with Warder Stilgiss
    },
    "DireMaul": {
        "npc_dm_chorush_the_observer": (14324,),    # Cho'Rush the Observer, in King Gordok's encounter
        "npc_pimgib_rework": (14349,),              # Pimgib, with Lethtendris
        "npc_ferra_rework": (14308,),               # Ferra, with Illyanna Ravenoak
    },
    "Scholomance": {
        "npc_sc_master_corvane": (300542,),         # Master Corvane, with the Ravenian
    },
    "ZulFarrak": {                                  # Sergeant Bly's crew (Weegli never fights)
        "npc_bly_crew_bly": (7604,), "npc_bly_crew_raven": (7605,), "npc_bly_crew_oro": (7606,),
        "npc_bly_crew_murta": (7608,),
    },
    "ZulGurub": {
        "npc_zealot_lorkhan_rework": (11347,),      # Zealot Lor'Khan, in High Priest Thekal's encounter
        "npc_zealot_zath_rework": (11348,),         # Zealot Zath, the same
        "npc_zg_mandokir_ohgan": (14988,),          # Ohgan, Bloodlord Mandokir's raptor
        "npc_zg_edge_champion": (301473, 301474, 301475),   # the Edge of Madness champions' heroic bodies
    },
}


def boss_scripts_by_dir() -> dict[str, set[str]]:
    """<Dungeon> dir -> the boss_* script names its .cpp files register."""
    out: dict[str, set[str]] = {}
    for cpp in MODULE_SRC.glob("*/*.cpp"):
        text = cpp.read_text(encoding="utf-8")
        for pattern in _SCRIPT_RES:
            for name in pattern.findall(text):
                out.setdefault(cpp.parent.name, set()).add(name)
    return out


def registered_scripts_by_dir() -> dict[str, set[str]]:
    """<Dungeon> dir -> every script name its .cpp files register (any `Register...(name`)."""
    out: dict[str, set[str]] = {}
    for cpp in MODULE_SRC.glob("*/*.cpp"):
        out.setdefault(cpp.parent.name, set()).update(_ANY_SCRIPT_RE.findall(cpp.read_text(encoding="utf-8")))
    return out


def script_bindings(registries) -> dict[str, set[int]]:
    """ScriptName -> the creature entries a source/npcs declaration binds it to."""
    out: dict[str, set[int]] = {}
    for reg in registries:
        for row in [*reg.creature_templates, *reg.creature_template_edits]:
            name = row.get("ScriptName")
            if name:
                out.setdefault(name, set()).add(int(row["entry"]))
    return out


_CREATURE_RE = re.compile(r'\bcreature\(\s*(\d+),\s*"((?:[^"\\]|\\.)*)"')
_DUNGEON_RE = re.compile(r"\bdungeon\(\s*(\d+),")


def dungeon_creatures(instance: str) -> tuple[int | None, dict[int, str]]:
    """(map id, {entry: name}) of source/world/dungeons/<instance>.py, or (None, {}) without that file."""
    path = DUNGEON_DIR / f"{instance}.py"
    if not path.is_file():
        return None, {}
    text = path.read_text(encoding="utf-8")
    found = _DUNGEON_RE.search(text)
    return (int(found.group(1)) if found else None), {int(e): n for e, n in _CREATURE_RE.findall(text)}


def source_of(inst: dict) -> str:
    """The source/world/dungeons stem (= INSTANCE_OF_DIR value) a page belongs to; the parts of a shared map name it."""
    return inst.get("world_source") or inst["instance"]


LFG_TYPES = (1, 5)            # LFGDungeons TypeID: a normal dungeon, a heroic one
LFG_HOLIDAY_GROUP = 11        # LFGDungeonGroup: the holiday bosses (Headless Horseman, Crown Chemical Co.)
_LFG_DUNGEON_RE = re.compile(r"^lfg_dungeon\(\s*(\d+),.*?map_id=(\d+)", re.M | re.S)
_LFG_HEROIC_RE = re.compile(r"^lfg_heroic\((\d+), normal=(\d+)", re.M)
_LFG_OVERRIDE_RE = re.compile(r"^lfg_override\((\d+), type_id=1\b", re.M)   # a stock raid row made a dungeon one


def stock_lfg_rows() -> dict[int, dict] | None:
    """LFGDungeons id -> {map, type, group, target (min, max)} of the stock file, or None without it. A row without a
    recommended range (Scholomance, Stratholme, Dire Maul North) has its target level twice."""
    import struct

    path = W._var("var", "extractors", "dbc", "LFGDungeons.dbc")
    if path is None:
        return None
    data = path.read_bytes()
    _magic, count, fields, size, _strings = struct.unpack_from("<4sIIII", data, 0)
    out = {}
    for i in range(count):
        row = struct.unpack_from(f"<{fields}I", data, 20 + i * size)
        out[row[0]] = {"target": (row[21] or row[20], row[22] or row[20]), "map": row[23], "type": row[26],
                       "group": row[31]}
    return out


def finder_entries(stock: dict[int, dict]) -> dict[int, dict]:
    """Finder id -> {map, target or None} of every dungeon entry, normal and heroic, stock and declared."""
    out = {i: {"map": r["map"], "target": r["target"] if r["type"] == 1 else None} for i, r in stock.items()
           if r["type"] in LFG_TYPES and r["group"] != LFG_HOLIDAY_GROUP}
    text = "\n".join(p.read_text(encoding="utf-8")
                     for p in sorted((TOOL_ROOT / "source" / "world").glob("lfg_*.py")))
    for lfg_id in map(int, _LFG_OVERRIDE_RE.findall(text)):
        out[lfg_id] = {"map": stock[lfg_id]["map"], "target": stock[lfg_id]["target"]}
    for lfg_id, map_id in _LFG_DUNGEON_RE.findall(text):
        out[int(lfg_id)] = {"map": int(map_id), "target": None}
    for lfg_id, normal in _LFG_HEROIC_RE.findall(text):
        out[int(lfg_id)] = {"map": out.get(int(normal), stock.get(int(normal)))["map"], "target": None}
    return out


def _ability(**kw) -> dict:
    return {"name": "Hit", "spell": 1, "text": "Step out.", **kw}


def _instance(abilities=None, sections=None, **boss_kw) -> dict:
    boss = {
        "key": "b", "name": "Boss", "creature": 1, "lore": "Lore.", "overview": "Overview.",
        "roles": {"tank": "T.", "healer": "H.", "damage": "D."},
        "sections": sections or [{"title": "Throughout", "abilities": abilities or [_ability()]}], **boss_kw,
    }
    return {"_file": "x.yaml", "instance": "x", "name": "X", "map": 1, "band": "Early", "levels": "10-12",
            "story": "Story.", "bosses": [boss]}


class RuleTests(unittest.TestCase):
    def test_a_fixture_is_clean(self):
        self.assertEqual(W.validate([_instance()]), [])

    def test_required_and_unknown_keys(self):
        inst = _instance(abilities=[{"name": "Hit", "spell": 1}])
        inst["bosses"][0].pop("lore")
        inst["bosses"][0]["sections"][0]["abilities"][0]["damage"] = 5
        problems = "\n".join(W.validate([inst]))
        self.assertIn("missing lore", problems)
        self.assertIn("missing text", problems)
        self.assertIn("unknown key damage", problems)

    def test_known_tags_only(self):
        problems = W.validate([_instance([_ability(tags=["interrupt", "stun"])])])
        self.assertEqual(len(problems), 1)
        self.assertIn("unknown tag 'stun'", problems[0])

    def test_heroic_text_needs_a_row_on_both_difficulties(self):
        self.assertEqual(W.validate([_instance([_ability(), _ability(heroic_text="Run.")])]), [])
        problems = "\n".join(W.validate([_instance([_ability(), _ability(heroic_only=True, heroic_text="Run.")])]))
        self.assertIn("heroic_text on a heroic-only row", problems)
        problems = "\n".join(W.validate([_instance([_ability(), _ability(heroic_only=True, heroic_tags=[])])]))
        self.assertIn("heroic_tags on a heroic-only row", problems)
        sections = [{"title": "T", "abilities": [_ability()]},
                    {"title": "H", "heroic_only": True, "abilities": [_ability(heroic_text="Run.")]}]
        self.assertIn("heroic_text on a heroic-only row", "\n".join(W.validate([_instance(sections=sections)])))

    def test_normal_only_rows(self):
        self.assertEqual(W.validate([_instance([_ability(), _ability(normal_only=True)])]), [])
        problems = "\n".join(W.validate([_instance([_ability(), _ability(normal_only=True, heroic_only=True),
                                                     _ability(normal_only=True, heroic_text="Run.")])]))
        self.assertIn("normal_only on a heroic-only row", problems)
        self.assertIn("heroic_text on a normal-only row", problems)

    def test_normal_must_show_something(self):
        problems = "\n".join(W.validate([_instance([_ability(heroic_only=True)])]))
        self.assertIn("every row is heroic only", problems)
        self.assertIn("nothing shows on Normal", problems)

    def test_a_row_needs_an_icon_source(self):
        problems = W.validate([_instance([{"name": "Hit", "text": "Step out."}])])
        self.assertEqual(len(problems), 1)
        self.assertIn("needs a spell or an icon", problems[0])

    def test_an_icon_is_a_full_path(self):
        icon = "Interface\\Icons\\Ability_Stealth"
        self.assertEqual(W.validate([_instance([_ability(icon=icon)])]), [])
        for bad in ("Ability_Stealth", "Interface\\\\Icons\\\\Ability_Stealth", 5):
            self.assertIn("icon must read", "\n".join(W.validate([_instance([_ability(icon=bad)])])), bad)
        index = W.SpellIndex(spells={1: ("dbc-tools", 1)}, icons={1: "Interface\\Icons\\ability_stealth"})
        self.assertEqual(W.resolve_icons([_instance([_ability(icon=icon)])], index)[1], [])
        _icons, problems = W.resolve_icons([_instance([_ability(icon="Interface\\Icons\\No_Such")])], index)
        self.assertIn("is no SpellIcon.dbc texture", problems[0])

    def test_length_caps(self):
        problems = W.validate([_instance([_ability(text="Run away. " * 40)])])
        self.assertTrue(any(f"cap {W.CAPS['text']}" in p for p in problems), problems)

    def test_numbers_are_flagged(self):
        for text in ("Deals 20% of your health.", "Lasts 6 sec.", "Every 15 seconds.", "Hits 3 players.",
                     "Takes 40 percent.", "The bite takes 40% health.", "Lose 30% health every second.",
                     "Heals him for 25% health."):
            self.assertTrue(W.number_problems(text), text)

    def test_thresholds_and_stacks_are_allowed(self):
        for text in ("At 50% health he calls his allies.", "Below 30% health he attacks faster.",
                     "At 67% and 34% health he stomps.", "He cannot drop until 25% health.",
                     "Seasoned stacks up to 10 stacks.", "Weakened, up to 7 stacks.", "Each strike adds 1 stack."):
            self.assertEqual(W.number_problems(text), [], text)

    def test_pipes_are_rejected(self):
        problems = "\n".join(W.validate([_instance([_ability(text="Step |cffff0000out|r.")])]))
        self.assertIn("a | in player text", problems)
        inst = _instance()
        inst["bosses"][0]["name"] = "Boss|n"
        self.assertIn("a | in player text", "\n".join(W.validate([inst])))

    def test_bools_are_not_integers(self):
        inst = _instance([_ability(spell=True)], creature=True)
        inst["map"] = True
        inst["heroic_level"] = True
        problems = "\n".join(W.validate([inst]))
        for message in ("map must be an integer", "heroic_level must be an integer",
                        "creature entries must be integers", "spell must be an integer"):
            self.assertIn(message, problems)

    def test_heroic_must_show_something(self):
        heroic = dict(_instance([_ability(), _ability(normal_only=True)]), heroic_level=60)
        self.assertEqual(W.validate([heroic]), [])
        heroic = dict(_instance(sections=[{"title": "T", "abilities": [_ability()]},
                                          {"title": "N", "abilities": [_ability(normal_only=True)]}]),
                      heroic_level=60)
        self.assertIn("every row is normal only", "\n".join(W.validate([heroic])))
        heroic = dict(_instance([_ability(normal_only=True)]), heroic_level=60)
        problems = "\n".join(W.validate([heroic]))
        self.assertIn("nothing shows on Heroic", problems)
        # No heroic level: no Heroic page, so normal-only rows everywhere are fine.
        self.assertEqual(W.validate([_instance([_ability(normal_only=True)])]), [])

    def test_heroic_overview(self):
        inst = dict(_instance(heroic_overview="On Heroic he alternates."), heroic_level=60)
        self.assertEqual(W.validate([inst]), [])
        self.assertIn("heroic_overview in an instance with no heroic_level",
                      "\n".join(W.validate([_instance(heroic_overview="X.")])))
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('heroicOverview = "On Heroic he alternates."', text)

    def test_zone_names(self):
        inst = dict(_instance(), zone_names=["The X Caverns", "X Depths"])
        self.assertEqual(W.validate([inst]), [])
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('zoneNames = { "The X Caverns", "X Depths" },', text)
        self.assertNotIn("zoneNames = ", W.render_lua([_instance()], {("x", "b", 0, 0): "I"}))
        for bad, message in (("X Caverns", "must be a non-empty list"), ([], "must be a non-empty list"),
                             (["X"], "repeats a name"), (["A", "A"], "repeats a name"), ([3], "must be names")):
            problems = "\n".join(W.validate([dict(_instance(), zone_names=bad)]))
            self.assertIn(message, problems, bad)

    def _wings(self, **second) -> list[dict]:
        """Two pages of one map, sound as they stand."""
        first = dict(_instance(), instance="x", floors=[1], zone_names=["The X"], lfg_ids=[18, 314])
        other = dict(copy.deepcopy(_instance(creature=2)), _file="y.yaml", instance="y", name="Y", levels="12-14",
                     floors=[2, 3], zone_names=["The X"], lfg_ids=[165])
        other.update(second)
        return [first, other]

    def test_pages_that_share_a_map(self):
        self.assertEqual(W.validate(self._wings()), [])
        for second, message in (({"floors": [1, 2]}, "floor 1 is on two pages"),
                                ({"lfg_ids": [314]}, "lfg id 314 is on two pages"),
                                ({"bosses": _instance()["bosses"]}, "creature 1 is on two pages")):
            self.assertIn(message, "\n".join(W.validate(self._wings(**second))))
        wings = self._wings()
        del wings[1]["floors"]
        self.assertIn("y: shares map 1, so it needs floors", "\n".join(W.validate(wings)))
        self.assertIn("shares its map with no other", "\n".join(W.validate([dict(_instance(), floors=[1])])))
        # Finder entries are unique across maps too; floors and creatures only within one.
        apart = self._wings(map=2, lfg_ids=[18])
        for inst in apart:
            del inst["floors"]
        self.assertEqual(W.validate(apart), ["lfg id 18 is on two pages: x and y"])
        for key in ("floors", "lfg_ids"):
            for bad in ([], 3, ["1"], [1, 1], [0], [True]):
                self.assertIn(f"{key} must be a non-empty list",
                              "\n".join(W.validate([dict(_instance(), **{key: bad})])), (key, bad))

    def test_pages_that_share_floors_use_subzones(self):
        def wings(first, second):
            pages = self._wings()
            for page, places in zip(pages, (first, second)):
                del page["floors"]
                page.update(places)
            return pages
        rooms = wings({"subzones": ["The Pit"]}, {"subzones": ["The Hall", "The Roof"]})
        self.assertEqual(W.validate(rooms), [])
        for first, second, message in (
                ({"subzones": ["The Pit"]}, {"subzones": ["The Pit"]}, "subzone The Pit is on two pages"),
                ({"subzones": ["The Pit"]}, {}, "y: shares map 1, so it needs subzones"),
                ({"subzones": ["The Pit"]}, {"floors": [1]}, "some pages have floors, some subzones"),
                ({"subzones": []}, {"subzones": ["The Pit"]}, "subzones must be a non-empty list")):
            self.assertIn(message, "\n".join(W.validate(wings(first, second))))
        self.assertIn("shares its map with no other",
                      "\n".join(W.validate([dict(_instance(), subzones=["The Pit"])])))
        text = W.render_lua(rooms, {(key, "b", 0, 0): "Interface\\Icons\\A" for key in "xy"})
        self.assertIn('    lfgIds = { 165 },\n    subzones = { "The Hall", "The Roof" },', text)

    def test_shared_map_render(self):
        icons = {(key, "b", 0, 0): "Interface\\Icons\\A" for key in "xy"}
        text = W.render_lua(self._wings(), icons)
        for snippet in ("    lfgIds = { 18, 314 },\n    floors = { 1 },",
                        "    lfgIds = { 165 },\n    floors = { 2, 3 },",
                        "ENCOUNTER_JOURNAL_BY_MAP = {\n  [1] = 1,\n}"):
            self.assertIn(snippet, text)

    def test_tags_render_in_display_order(self):
        inst = dict(_instance([_ability(tags=["tank", "poison"], heroic_tags=["deadly", "weakened", "interrupt"])]),
                    heroic_level=60)
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('tags = { "poison", "tank" }', text)
        self.assertIn('heroicTags = { "interrupt", "weakened", "deadly" }', text)

    def test_lint_reaches_every_player_field(self):
        inst = _instance([_ability(text="Hits for 20%.", heroic_text="Every 10 sec.")])
        inst["story"] = "Founded in 1999."
        inst["bosses"][0]["roles"]["healer"] = "Heal 3 targets."
        inst["bosses"][0]["heroic_roles"] = {"tank": "Taunt at 5 stacks of 3 debuffs."}
        problems = [p for p in W.validate([inst]) if "a number in player text" in p]
        self.assertEqual(len(problems), 5, problems)

    def test_held_needs_a_reason(self):
        inst = _instance()
        inst["status"] = "held"
        self.assertIn("held_reason goes with status: held", "\n".join(W.validate([inst])))
        inst["held_reason"] = "Waiting on the tank rule."
        self.assertEqual(W.validate([inst]), [])
        inst["status"] = "draft"
        self.assertIn("status 'draft' is not one of", "\n".join(W.validate([inst])))

    def test_held_instances_are_not_shipped(self):
        held = dict(_instance(), status="held", held_reason="Later.")
        live = dict(_instance(), instance="y", map=2)
        self.assertEqual([i["instance"] for i in W.shipped([held, live])], ["y"])

    def test_magnitude_scale(self):
        for pct, word in ((1, "light"), (5, "light"), (10, "light"), (11, "moderate"), (15, "moderate"),
                          (25, "moderate"), (26, "heavy"), (35, "heavy"), (50, "heavy"), (51, "very heavy"),
                          (60, "very heavy"), (80, "very heavy"), (81, "extreme"), (100, "extreme"), (110, "extreme")):
            self.assertEqual(W.magnitude_word(pct), word, pct)
        self.assertEqual([m[0] for m in W.MAGNITUDES], ["light", "moderate", "heavy", "very heavy", "extreme"])

    def test_every_tag_has_a_tooltip(self):
        self.assertEqual(W.tag_text_problems(), [])
        self.assertIn("up to 7 stacks", W.TAG_TEXT["weakened"])

    def test_lua_string_escapes(self):
        self.assertEqual(W.lua_string('He said "go"\\\n'), '"He said \\"go\\"\\\\\\n"')
        self.assertEqual(W.lua_string("Rhahk'Zor"), '"Rhahk\'Zor"')

    def test_instance_order(self):
        def inst(key, band, levels):
            return {"instance": key, "name": key.title(), "band": band, "levels": levels}
        ordered = W.instance_order([inst("mc", "Raids", "60"), inst("sm", "Mid", "30-40"),
                                    inst("dm", "Early", "17-20"), inst("rfc", "Early", "13-18")])
        self.assertEqual([i["instance"] for i in ordered], ["rfc", "dm", "sm", "mc"])

    def test_render_shape(self):
        inst = _instance([_ability(tags=["tank"], heroic_tags=["tank", "interrupt"], heroic_text="Kick it."),
                          _ability(name="Volley", heroic_only=True, tags=["interrupt"]),
                          _ability(name="Fan", normal_only=True)], covers=[2], kind="rare")
        inst["heroic_level"] = 60
        icons = {("x", "b", 0, 0): "Interface\\Icons\\A", ("x", "b", 0, 1): "Interface\\Icons\\B",
                 ("x", "b", 0, 2): "Interface\\Icons\\C"}
        text = W.render_lua([inst], icons)
        self.assertTrue(text.startswith("-- Generated by apps/dbc-tools/write_journal.py"))
        for snippet in ('ENCOUNTER_JOURNAL_TAG_TEXT = {\n  interrupt = "', 'heroicLevel = 60', 'covers = { 2 }',
                        'kind = "rare"', 'icon = "Interface\\\\Icons\\\\A"', 'heroicTags = { "interrupt", "tank" }',
                        'heroicOnly = true', 'normalOnly = true', 'heroicText = "Kick it."',
                        "ENCOUNTER_JOURNAL_BY_MAP = {\n  [1] = 1,\n}"):
            self.assertIn(snippet, text)
        self.assertEqual(text, W.render_lua([copy.deepcopy(inst)], dict(icons)))


def _loot_item(entry, inv, cls, sub, name="Item", token=False):
    slot, kind = W.item_labels(inv, cls, sub)
    if token:
        slot, kind = "Head", "Token"
    return W.LootItem(entry, name, 3, 20, inv, cls, sub, "Interface\\Icons\\X", slot, kind,
                      W.proficiency_for(inv, cls, sub), W.class_mask_for(-1, inv, cls, sub), token=token)


class _Plan:
    def __init__(self, groups, references=None, chance_groups=()):
        self.groups, self.references, self.chance_groups = groups, references or {}, set(chance_groups)


def _row(entry, item, group, mode=1, reference=0, max_count=1, chance=0):
    return {"Entry": entry, "Item": item, "Reference": reference, "LootMode": mode, "GroupId": group,
            "MaxCount": max_count, "Chance": chance}


class LootRuleTests(unittest.TestCase):
    def test_type_then_slot_order(self):
        items = [
            _loot_item(1, 12, 4, 0, "Trinket"), _loot_item(2, 13, 2, 7, "Sword"), _loot_item(3, 1, 4, 4, "Plate Helm"),
            _loot_item(4, 8, 4, 1, "Cloth Boots"), _loot_item(5, 1, 4, 1, "Cloth Hood"),
            _loot_item(6, 16, 4, 1, "Cape"),
            _loot_item(7, 28, 4, 7, "Libram"), _loot_item(8, 2, 4, 0, "Neck"), _loot_item(9, 11, 4, 0, "Ring"),
            _loot_item(10, 17, 2, 1, "Axe 2H"), _loot_item(11, 13, 2, 15, "Dagger"), _loot_item(12, 14, 4, 6, "Shield"),
            _loot_item(13, 5, 4, 2, "Leather Chest"), _loot_item(14, 0, 15, 0, "Token", token=True),
            _loot_item(15, 23, 4, 0, "Orb"), _loot_item(16, 3, 4, 3, "Mail Shoulders"),
        ]
        ordered = [i.name for i in sorted(items, key=lambda i: i.sort_key)]
        self.assertEqual(ordered, [
            "Cloth Hood", "Cloth Boots", "Leather Chest", "Mail Shoulders", "Plate Helm", "Cape", "Neck", "Ring",
            "Trinket", "Dagger", "Axe 2H", "Sword", "Shield", "Orb", "Libram", "Token",
        ])

    def test_labels_and_filter_fields(self):
        self.assertEqual(W.item_labels(1, 4, 4), ("Head", "Plate"))
        self.assertEqual(W.item_labels(20, 4, 1), ("Chest", "Cloth"))
        self.assertEqual(W.item_labels(16, 4, 1), ("Back", ""))
        self.assertEqual(W.item_labels(11, 4, 0), ("Finger", ""))
        self.assertEqual(W.item_labels(17, 2, 8), ("Two-Hand", "Sword"))
        self.assertEqual(W.item_labels(14, 4, 6), ("Off Hand", "Shield"))
        self.assertEqual(W.item_labels(28, 4, 8), ("Relic", "Idol"))
        self.assertEqual(W.proficiency_for(1, 4, 4), 750)
        self.assertEqual(W.proficiency_for(14, 4, 6), 9116)
        self.assertEqual(W.proficiency_for(17, 2, 8), 202)
        for inv, cls, sub in ((16, 4, 1), (2, 4, 0), (11, 4, 0), (12, 4, 0), (23, 4, 0), (28, 4, 7)):
            self.assertIsNone(W.proficiency_for(inv, cls, sub), (inv, cls, sub))
        self.assertIsNone(W.class_mask_for(-1, 1, 4, 4))
        self.assertIsNone(W.class_mask_for(0, 1, 4, 4))
        self.assertIsNone(W.class_mask_for(1535, 1, 4, 4))   # every stock class
        self.assertIsNone(W.class_mask_for(32767, 1, 4, 4))
        self.assertEqual(W.class_mask_for(2 | 64, 1, 4, 3), 66)
        self.assertEqual(W.class_mask_for(-1, 28, 4, 7), 2)    # a libram: Paladin
        self.assertEqual(W.class_mask_for(-1, 28, 4, 8), 1024)  # an idol: Druid

    def test_chest_schema(self):
        inst = _instance(chest={"normal": 10})
        self.assertEqual(W.validate([inst]), [])
        inst["heroic_level"] = 60
        self.assertIn("missing heroic", "\n".join(W.validate([inst])))
        inst["bosses"][0]["chest"] = {"normal": 10, "heroic": 11}
        self.assertEqual(W.validate([inst]), [])
        for bad, message in (({"normal": 10, "heroic": "11"}, "positive integers"), (10, "not a mapping"),
                             ({"normal": 10, "heroic": 11, "hard": 12}, "unknown key hard")):
            inst["bosses"][0]["chest"] = bad
            self.assertIn(message, "\n".join(W.validate([inst])))

    def _view(self, plan, items):
        view = W.LootView(plan=plan, heroic_pairs={}, items={i.entry: i for i in items})
        view._live_items, view._icons = {}, {}
        return view

    def test_lists_split_groups_picks_chances_and_hard_mode(self):
        gear = [_loot_item(1, 1, 4, 4, "Helm"), _loot_item(2, 12, 4, 0, "Trinket"), _loot_item(3, 16, 4, 1, "Cape"),
                _loot_item(4, 0, 15, 0, "Key"), _loot_item(5, 0, 15, 0, "Token", token=True),
                _loot_item(6, 18, 1, 0, "Bag")]
        plan = _Plan(
            groups={
                (10, 1): [_row(10, 900, 1, reference=900, max_count=2)],
                (10, 2): [_row(10, 2, 2, mode=2), _row(10, 3, 2, mode=2)],
                (10, 4): [_row(10, 4, 4, chance=5), _row(10, 3, 4, chance=10), _row(10, 6, 4, chance=10),
                          _row(10, 901, 4, mode=2, reference=901, chance=8)],
                (11, 1): [_row(11, 1, 1)],
                (10, 5): [],
            },
            references={900: [_row(900, 1, 1), _row(900, 2, 1), _row(900, 5, 1)], 901: [_row(901, 1, 0, mode=2)]},
            chance_groups={(10, 4)},
        )
        default, hard, problems = self._view(plan, gear).lists(10)
        self.assertEqual(problems, [])
        self.assertEqual([(l.picks, [i.name for i in l.items], l.chances) for l in default], [
            (2, ["Helm", "Trinket", "Token"], None),
            (1, ["Cape"], {3: 10.0}),
        ])
        self.assertEqual([(l.picks, [i.name for i in l.items], l.chances) for l in hard], [
            (1, ["Cape", "Trinket"], None),
            (1, ["Helm"], {1: 8.0}),
        ])

    def _shape(self, lists):
        return [(f"per {l.per}" if l.per else l.picks, [i.name for i in l.items], l.chances) for l in lists]

    def test_chest_lists(self):
        gear = [_loot_item(1, 1, 4, 4, "Helm"), _loot_item(2, 12, 4, 0, "Trinket"), _loot_item(3, 16, 4, 1, "Cape"),
                _loot_item(4, 0, 15, 0, "Key"), _loot_item(5, 18, 1, 0, "Bag"), _loot_item(6, 11, 4, 0, "Ring")]
        view = self._view(_Plan(groups={}, references={900: [_row(900, 2, 1), _row(900, 1, 1)]}), gear)
        quest = {**_row(20, 6, 0, chance=100), "QuestRequired": 1}
        rows = {
            20: [_row(20, 2, 1), _row(20, 1, 1), _row(20, 4, 1), _row(20, 3, 0, chance=5), _row(20, 5, 0, chance=1),
                 quest, _row(20, 901, 2, reference=901, chance=20), _row(20, 6, 3, mode=2), _row(20, 3, 4, mode=4)],
            21: [_row(21, 900, 1, reference=900, max_count=2)],
            22: [_row(22, 902, 1, mode=3, reference=902, max_count=2)],   # one chest, both difficulties
            23: [_row(23, 4, 1)],
            24: [_row(24, 903, 1, reference=903), _row(24, 1, 2, mode=16)],
        }
        view.chests = {k: [{"QuestRequired": 0, **r} for r in v] for k, v in rows.items()}
        view.chest_pools = {902: [_row(902, 1, 1), _row(902, 3, 1), _row(902, 2, 2, mode=2)]}
        default, hard, problems = view.chest_lists(20)
        self.assertEqual((self._shape(default), self._shape(hard), problems),
                         ([(1, ["Cape"], {3: 5.0}), (1, ["Helm", "Trinket"], None)], [(1, ["Ring"], None)], []))
        self.assertEqual(self._shape(view.chest_lists(21)[0]), [(2, ["Helm", "Trinket"], None)])
        self.assertIn("LootMode 0x3 is not one", "\n".join(view.chest_lists(22)[2]))
        loot, problems = view.boss_loot({"instance": "x"}, {"key": "b", "chest": {"normal": 22, "heroic": 22}})
        self.assertEqual(problems, [])
        self.assertEqual(self._shape(loot.normal), [(2, ["Helm", "Cape"], None)])
        self.assertEqual(self._shape(loot.heroic), [(2, ["Trinket"], None)])
        self.assertEqual(loot.hardMode, [])
        for chest, messages in ((23, ["no gear"]), (24, ["reference 903 has no rows", "LootMode 0x10"]),
                                (900, ["no gameobject_loot_template rows"])):
            text = "\n".join(view.chest_lists(chest)[2])
            for message in messages:
                self.assertIn(message, text)
        view.kit_chest_pools = {900}   # linked from a chest: the instance code draws the raid's count
        default, hard, problems = view.chest_lists(900)
        self.assertEqual((self._shape(default), hard, problems),
                         ([(f"per {W.KIT_PER}", ["Helm", "Trinket"], None)], [], []))

    def test_chest_rows_replay_in_apply_order(self):
        from lib import trainer_state  # noqa: PLC0415

        head = "INSERT INTO `gameobject_loot_template` (`Entry`, `Item`, `LootMode`, `GroupId`) VALUES\n"
        files = {
            "2026_01_01_00.sql": f"DELETE FROM `gameobject_loot_template` WHERE `Entry` = 12260;\n{head}"
                                 "(12260, 1, 1, 1),\n(12260, 2, 1, 1),\n(999999, 5, 1, 1);\n",
            "rev_b.sql": "DELETE FROM `gameobject_loot_template` WHERE `Entry` IN (12260, 7) AND `Item` = 1;\n"
                         f"DELETE FROM `creature_text` WHERE `CreatureID` = 1;\n{head}(12260, 3, 2, 1);\n",
        }
        with tempfile.TemporaryDirectory() as tmp:
            paths = []
            for name, text in files.items():
                paths.append(Path(tmp) / name)
                paths[-1].write_text(text, encoding="utf-8")
            with mock.patch.object(trainer_state, "_migration_files_mentioning", return_value=paths):
                rows, problems = W.replay_loot_rows("gameobject_loot_template", {12260})
        self.assertEqual(problems, [])
        self.assertEqual([(r["Entry"], r["Item"], r["LootMode"]) for r in rows], [(12260, 2, 1), (12260, 3, 2)])

    def test_lists_skip_flex_modes_read_kit_links_and_reject_unknown_ones(self):
        gear = [_loot_item(1, 1, 4, 4, "Helm"), _loot_item(2, 12, 4, 0, "Trinket"), _loot_item(3, 16, 4, 1, "Cape")]
        plan = _Plan(
            groups={
                (10, 1): [_row(10, 1, 1)],
                (10, 2): [_row(10, 2, 2, mode=2)],
                (10, 11): [_row(10, 1, 11, mode=4)],           # Blackrock Spire's flex second roll
                (10, 12): [_row(10, 2, 12, mode=8)],           # its flex hard mode re-roll
                (10, 13): [_row(10, 900, 13, mode=0x8000, reference=900, max_count=9)],   # a kit-read link
                (10, 14): [_row(10, 901, 14, mode=0x8000, reference=901, max_count=9)],   # a hard mode one
                (13, 1): [_row(13, 3, 1, mode=0x8000)],        # no pool to draw from
                (11, 1): [_row(11, 3, 1, mode=3)],             # 1 | 2: neither a list nor hard mode
                (12, 1): [_row(12, 3, 1, mode=16)],
            },
            references={900: [_row(900, 3, 1, mode=0x8000)], 901: [_row(901, 1, 1, mode=0x8000)]},
        )
        view = self._view(plan, gear)
        view.hard_mode_pools = {901}
        default, hard, problems = view.lists(10)
        self.assertEqual(problems, [])
        self.assertEqual(self._shape(default), [(1, ["Helm"], None), (f"per {W.KIT_PER}", ["Cape"], None)])
        self.assertEqual(self._shape(hard), [(1, ["Trinket"], None), (f"per {W.KIT_HARD_MODE_PER}", ["Helm"], None)])
        for lootid, mode in ((11, "0x3"), (12, "0x10"), (13, "0x8000")):
            default, hard, problems = view.lists(lootid)
            self.assertEqual((default, hard), ([], []))
            self.assertIn(f"LootMode {mode} is not one the journal knows", "\n".join(problems))

    def test_heroic_lootids_need_a_world_source(self):
        pairs = {11517: 310496}
        boss = {"key": "b", "creature": 11517}
        view = W.LootView(plan=None, heroic_pairs=pairs, items={})
        view._resolve_lootids([{"instance": "no_such_map", "heroic_level": 60, "bosses": [boss]}], [])
        self.assertIn("no world source", "\n".join(view.problems))
        self.assertEqual(view.heroic_lootids, {11517: 11517})   # resolved, but reported
        view = W.LootView(plan=None, heroic_pairs=pairs, items={})
        view._resolve_lootids([{"instance": "a_wing", "world_source": "ragefire_chasm", "heroic_level": 60,
                                "bosses": [boss]}], [])
        self.assertEqual((view.problems, view.heroic_lootids), ([], {11517: 310496}))
        # Normal only (no heroic_level): no world source needed.
        view = W.LootView(plan=None, heroic_pairs=pairs, items={})
        view._resolve_lootids([{"instance": "no_such_map", "bosses": [boss]}], [])
        self.assertEqual((view.problems, view.heroic_lootids), ([], {}))
        # A heroic body with rows of its own whose lootid resolved elsewhere.
        view.plan = _Plan(groups={(310496, 1): [_row(310496, 1, 1)]})
        view.heroic_lootids = {11517: 11517}
        self.assertIn("has loot rows of its own", "\n".join(view.heroic_lootid_problems()))
        view.heroic_lootids = {11517: 310496}
        self.assertEqual(view.heroic_lootid_problems(), [])

    def test_world_source_schema(self):
        inst = _instance()
        inst["world_source"] = "Scarlet Monastery"
        self.assertIn("world_source must name", "\n".join(W.validate([inst])))
        inst["world_source"] = "scarlet_monastery"
        self.assertEqual(W.validate([inst]), [])

    def test_boss_loot_puts_hard_mode_under_hard_mode_only(self):
        gear = [_loot_item(1, 1, 4, 4, "Helm"), _loot_item(2, 12, 4, 0, "Trinket")]
        plan = _Plan(groups={(10, 1): [_row(10, 1, 1)], (20, 1): [_row(20, 1, 1)], (20, 2): [_row(20, 2, 2, mode=2)]})
        view = self._view(plan, gear)
        view.normal_lootids, view.heroic_lootids = {7: 10}, {7: 20}
        loot, problems = view.boss_loot({"instance": "x"}, {"key": "b", "creature": 7})
        self.assertEqual(problems, [])
        self.assertEqual([[i.entry for i in l.items] for l in loot.normal], [[1]])
        self.assertEqual([[i.entry for i in l.items] for l in loot.heroic], [[1]])
        self.assertEqual([[i.entry for i in l.items] for l in loot.hardMode], [[2]])
        view.normal_lootids = {7: 20}
        _loot, problems = view.boss_loot({"instance": "x"}, {"key": "b", "creature": 7})
        self.assertIn("hard mode group on Normal", "\n".join(problems))

    def test_render_loot_shape(self):
        inst = _instance()
        inst["heroic_level"] = 60
        helm = _loot_item(1, 1, 4, 4, "Helm")
        token = _loot_item(5, 0, 15, 0, "Token", token=True)
        loot = W.BossLoot(normal=[W.LootList(items=[helm, token], picks=2)],
                          heroic=[W.LootList(items=[helm], chances={1: 2.5})], hardMode=[W.LootList(items=[helm])])
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"}, {("x", "b"): loot})
        for snippet in ("        loot = {\n          normal = {\n            { picks = 2, items = {",
                        'id = 1, name = "Helm", quality = 3, ilvl = 20, slot = "Head", type = "Plate", '
                        'icon = "Interface\\\\Icons\\\\X", equip = 1, class = 4, subclass = 4, prof = 750 },',
                        'slot = "Head", type = "Token"', "token = true", "{ chance = true, items = {",
                        "prof = 750, chance = 2.5 },", "          hardMode = {"):
            self.assertIn(snippet, text)
        self.assertNotIn("        loot = {", W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"}))


class DataTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.instances = W.load_instances()
        cls.registries = W.load_npc_registries()

    def test_there_is_a_journal(self):
        self.assertIn("ragefire_chasm", {i["instance"] for i in W.shipped(self.instances)})
        self.assertIn("deadmines", {i["instance"] for i in self.instances if W.is_held(i)})

    def test_the_source_validates(self):
        self.assertEqual(W.validate(self.instances), [])

    def test_every_spell_resolves_to_an_icon(self):
        index = W.SpellIndex.load(self.registries)
        if not index.stock_loaded or not index.icons:
            self.skipTest("no var/extractors/dbc/Spell.dbc or SpellIcon working copy here or in the shared checkout")
        _icons, problems = W.resolve_icons(self.instances, index)
        self.assertEqual(problems, [])

    def test_every_creature_is_the_instances(self):
        """In the dungeon's own file, or summoned by the fight and so only bound to a script by source/npcs."""
        scripted = {e for entries in script_bindings(self.registries).values() for e in entries}
        problems = []
        for inst in self.instances:
            if inst["instance"] == "world_bosses":   # open world: no dungeon file and no map of their own
                problems += [f"world_bosses: creature {b['creature']} has no script" for b in inst["bosses"]
                             if b["creature"] not in scripted]
                continue
            map_id, creatures = dungeon_creatures(source_of(inst))
            if map_id is None:
                problems.append(f"{inst['instance']}: no source/world/dungeons/{source_of(inst)}.py")
                continue
            if map_id != inst["map"]:
                problems.append(f"{inst['instance']}: map {inst['map']}, the dungeon file says {map_id}")
            for boss in inst["bosses"]:
                for entry in [boss["creature"], *(boss.get("covers") or [])]:
                    if entry not in creatures and entry not in scripted:
                        problems.append(f"{inst['instance']}: {boss['key']}: creature {entry} is not in the dungeon")
        self.assertEqual(problems, [])

    def test_every_reworked_boss_has_a_page(self):
        bindings = script_bindings(self.registries)
        pages: dict[str, set[int]] = {}
        for inst in self.instances:
            pages.setdefault(source_of(inst), set()).update(
                e for b in inst["bosses"] for e in [b["creature"], *(b.get("covers") or [])])
        held = {source_of(i) for i in self.instances if W.is_held(i)}
        problems = []
        for dungeon, scripts in sorted(boss_scripts_by_dir().items()):
            instance = INSTANCE_OF_DIR.get(dungeon)
            if instance is None:
                problems.append(f"{dungeon}: boss scripts in a dungeon INSTANCE_OF_DIR does not name")
                continue
            if dungeon in NOT_WRITTEN_YET:
                if instance in pages:
                    problems.append(f"{dungeon}: has a journal file, take it off NOT_WRITTEN_YET")
                continue
            if instance in held:
                continue
            for script in sorted(scripts):
                entries = bindings.get(script)
                if not entries:
                    problems.append(f"{dungeon}: {script} is bound to no creature in source/npcs")
                for entry in sorted(entries or ()):
                    if entry not in pages.get(instance, set()):
                        problems.append(f"{dungeon}: {script} (creature {entry}) has no journal page")
            for script, entries in sorted(EXTRA_BOSS_SCRIPTS.get(dungeon, {}).items()):
                for entry in entries:
                    if entry not in pages.get(instance, set()):
                        problems.append(f"{dungeon}: {script} (creature {entry}, EXTRA_BOSS_SCRIPTS) has no journal "
                                        "page")
        self.assertEqual(problems, [])

    def test_the_finder_entries_are_covered(self):
        stock = stock_lfg_rows()
        if stock is None:
            self.skipTest("no var/extractors/dbc/LFGDungeons.dbc here or in the shared checkout")
        entries = finder_entries(stock)
        self.assertEqual({i for i, e in entries.items() if e["map"] == 43}, {1, 332, 333, 334})   # hand-checked
        problems = []
        claimed = {}
        for inst in self.instances:
            for lfg_id in inst.get("lfg_ids") or []:
                claimed[lfg_id] = inst["instance"]
                if entries.get(lfg_id, {}).get("map") != inst["map"]:
                    problems.append(f"{inst['instance']}: lfg id {lfg_id} is no Finder entry of map {inst['map']}")
            targets = [entries[i]["target"] for i in inst.get("lfg_ids") or [] if entries.get(i, {}).get("target")]
            if targets:
                low, high = min(t[0] for t in targets), max(t[1] for t in targets)
                want = str(low) if low == high else f"{low}-{high}"
                if inst["levels"] != want:
                    problems.append(f"{inst['instance']}: levels {inst['levels']}, the Finder recommends {want}")
        maps = {inst["map"] for inst in self.instances}
        problems += [f"Finder entry {i} (map {e['map']}) is on no page" for i, e in sorted(entries.items())
                     if e["map"] in maps and i not in claimed]
        self.assertEqual(problems, [])

    def test_extra_boss_scripts_are_real(self):
        """Every EXTRA_BOSS_SCRIPTS script is registered in its dungeon dir and is no boss_* script (the main loop has
        those); where source/npcs binds it, the entries match."""
        registered = registered_scripts_by_dir()
        bindings = script_bindings(self.registries)
        problems = []
        for dungeon, scripts in sorted(EXTRA_BOSS_SCRIPTS.items()):
            if dungeon not in INSTANCE_OF_DIR:
                problems.append(f"{dungeon}: not in INSTANCE_OF_DIR")
            for script, entries in sorted(scripts.items()):
                if script.startswith("boss_"):
                    problems.append(f"{dungeon}: {script} is a boss_ script, the main coverage loop has it")
                if script not in registered.get(dungeon, set()):
                    problems.append(f"{dungeon}: {script} is registered in no .cpp of the dir")
                if not entries:
                    problems.append(f"{dungeon}: {script} lists no creature entry")
                if script in bindings and bindings[script] != set(entries):
                    problems.append(f"{dungeon}: {script} is bound to {sorted(bindings[script])} in source/npcs, the "
                                    f"list says {sorted(entries)}")
        self.assertEqual(problems, [])

    def test_not_written_yet_names_real_dungeons(self):
        self.assertLessEqual(NOT_WRITTEN_YET, set(boss_scripts_by_dir()))



def _item_display_info() -> bool:
    return W._var("var", "extractors", "dbc", "ItemDisplayInfo.dbc") is not None


@unittest.skipUnless(_item_display_info(), "no var/extractors/dbc/ItemDisplayInfo.dbc here or in the shared checkout")
class LootDataTests(unittest.TestCase):
    """The real loot (J8): one LootView for the class (about 30 s)."""

    @classmethod
    def setUpClass(cls):
        cls.instances = W.load_instances()
        cls.registries = W.load_npc_registries()
        cls.view = W.LootView.load(cls.instances, cls.registries)
        cls.loot, cls.problems = W.resolve_loot(cls.instances, cls.view)

    def test_the_loot_resolves(self):
        self.assertEqual(self.problems, [])

    def _gear_lootids(self) -> set[int]:
        """The lootids with a declared list or an explicit-chance row of gear."""
        out = set()
        for decl in self.view.declarations:
            if decl.chance is not None:
                item = self.view.item(decl.item_entry)
                if item is not None and (item.token or item.inventory_type not in W.NOT_GEAR_SLOTS):
                    out.add(decl.lootid)
            elif decl.listing and not decl.removal:
                out.add(decl.lootid)
        return out

    def test_every_boss_with_declared_gear_has_loot(self):
        gear = self._gear_lootids()
        problems = []
        for inst in self.instances:
            for boss in inst["bosses"]:
                entries = [boss["creature"], *(boss.get("covers") or [])]
                loot = self.loot.get((inst["instance"], boss["key"]))
                for difficulty, lootids in (("normal", self.view.normal_lootids),
                                            ("heroic", self.view.heroic_lootids)):
                    declared = {lootids[e] for e in entries if e in lootids} & gear
                    if declared and not (loot and (getattr(loot, difficulty) or
                                                   (difficulty == "heroic" and loot.hardMode))):
                        problems.append(f"{inst['instance']}: {boss['key']}: {difficulty} lootids {sorted(declared)} "
                                        f"have gear, the page has none")
        self.assertEqual(problems, [])
        # A page with Normal gear in an instance with a heroic has Heroic gear too (a Normal-only instance such as
        # Zul'Gurub, or a rare with no list of its own, needs neither).
        for inst in self.instances:
            if inst.get("heroic_level") is None:
                continue
            for boss in inst["bosses"]:
                loot = self.loot.get((inst["instance"], boss["key"]))
                if loot and loot.normal:
                    self.assertTrue(loot.heroic, (inst["instance"], boss["key"]))

    def test_every_boss_has_loot_or_is_listed(self):
        bosses = {(inst["instance"], boss["key"]) for inst in self.instances for boss in inst["bosses"]}
        self.assertEqual(bosses - set(self.loot), NO_LOOT_OF_THEIR_OWN & bosses)

    def test_held_instances_resolve_but_are_not_written(self):
        held = {i["instance"] for i in self.instances if W.is_held(i)}
        self.assertTrue(held)
        self.assertTrue({key[0] for key in self.loot} >= held)
        sneed = self.loot[("deadmines", "sneed")]
        self.assertEqual([l.picks for l in sneed.normal], [2])
        self.assertEqual(len(self.loot[("deadmines", "vancleef")].hardMode), 1)

    def test_every_item_resolves(self):
        problems = []
        for (instance, boss), loot in sorted(self.loot.items()):
            for difficulty in W.DIFFICULTIES:
                for found in getattr(loot, difficulty):
                    if not found.items:
                        problems.append(f"{instance}: {boss}: an empty {difficulty} list")
                    for item in found.items:
                        if not item.name or not item.icon.startswith("Interface\\Icons\\") or not item.ilvl:
                            problems.append(f"{instance}: {boss}: item {item.entry} {item.name!r} {item.icon!r}")
                        if not item.token and not item.slot:
                            problems.append(f"{instance}: {boss}: item {item.entry} has no slot label")
                        for text in (item.name, item.slot, item.type):
                            if "|" in text:
                                problems.append(f"{instance}: {boss}: a | in {text!r}")
        self.assertEqual(problems, [])

    def test_hard_mode_lists_only_under_hard_mode(self):
        plan = self.view.plan

        def hard_rows(lootid):
            out = set()
            for (entry, _group), rows in plan.groups.items():
                if entry != lootid:
                    continue
                for row in rows:
                    ref = int(row["Reference"] or 0)
                    if int(row["LootMode"]) != LOOT_MODE_HARD_MODE_1 and ref not in KIT_HARD_MODE_POOLS:
                        continue
                    for member in (plan.references.get(ref, []) if ref else [row]):
                        item = self.view.item(int(member["Item"]))
                        if item and (item.token or item.inventory_type not in W.NOT_GEAR_SLOTS):
                            out.add(item.entry)
            return out

        for inst in self.instances:
            for boss in inst["bosses"]:
                loot = self.loot.get((inst["instance"], boss["key"]))
                if loot is None:
                    continue
                entries = [boss["creature"], *(boss.get("covers") or [])]
                want = set()
                for entry in entries:
                    if entry in self.view.heroic_lootids:
                        want |= hard_rows(self.view.heroic_lootids[entry])
                    self.assertEqual(hard_rows(self.view.normal_lootids[entry]), set(), boss["key"])
                got = {i.entry for found in loot.hardMode for i in found.items}
                self.assertEqual(got, want, boss["key"])
                for difficulty in ("normal", "heroic"):
                    shown = {i.entry for found in getattr(loot, difficulty) for i in found.items}
                    self.assertFalse(shown & want, (boss["key"], difficulty))

    def test_every_loot_file_uses_known_loot_modes(self):
        """Every `*_loot.py` group's LootMode is one this hand-written set names (not the generator's tables), and
        every lootid splits without a problem: the files with no pages yet load too."""
        known = {0x1, 0x2, 0x4, 0x8, 0x8000}
        modes = {int(r["LootMode"]) for rows in self.view.plan.groups.values() for r in rows}
        self.assertEqual(modes - known, set())
        lootids = {entry for entry, _group in self.view.plan.groups}
        for lootid in (9736, 12118, 11380, 6109):   # Blackrock Spire, Molten Core, Zul'Gurub, Azuregos
            self.assertIn(lootid, lootids)
        problems = []
        for lootid in sorted(lootids):
            problems += self.view.lists(lootid)[2]
        self.assertEqual(problems, [])

    def test_hand_checked_lists(self):
        """Lists read from the loot files by hand (2026-12-28), not from the generator's rule: the default lists'
        item names, then the hard mode lists'."""
        heroic = self.view.heroic_pairs
        expected = {
            11520: ([["Crystalline Cuffs", "Crested Helm of the Beast", "Hungerer's Legplates", "Subterranean Cape",
                      "Searing Blade Talisman", "Cursed Felblade", "Libram of the Hungerer"]], []),   # Taragaman
            310499: ([["Crystalline Cuffs", "Crested Helm of the Beast", "Hungerer's Legplates", "Subterranean Cape",
                       "Searing Blade Talisman", "Cursed Felblade", "Libram of the Hungerer"]],
                     [["Heart of the Starving", "Taragaman's Fang", "Felstorm Greatblade"]]),
            # Quartermaster Zigris: the flex second roll (group 11, LootMode 4) is not a hard mode list.
            9736: ([["Cloudrunner Girdle", "Supply Sergeant's Girdle", "Quartermaster's Blunderbuss"]], []),
            310240: ([["Cloudrunner Girdle", "Supply Sergeant's Girdle", "Quartermaster's Blunderbuss"]], []),
            # Overlord Wyrmthalak heroic: the list, the token, the war horn at LootMode 2 (its LootMode 8 copy skipped).
            310228: ([["Mark of the Dragon Lord", "Heart of Wyrmthalak", "Heart of the Scale", "Relentless Scythe",
                       "Chillpike", "Trindlehaven Staff"], ["Molten Shoulders"]],
                     [["Bloodaxe War Horn", "Shardstaff of Stolen Power", "Ward of the Three Tribes"]]),
            # Gorosh: the title holder's legs token (LootMode 4) is left out.
            9027: ([["Savage Gladiator Chain", "Bloodclot Band"]], []),
            # Edwin VanCleef heroic.
            310004: ([["Corsair's Overshirt", "Blackened Defias Armor", "Cape of the Brotherhood", "Cruel Barb"]],
                     [["Blackguard's Signet", "Lantern of the Roaring Flame", "Powder Keg Fuse"]]),
            # The lists the kill code draws (0x8000 links). Azuregos; Ragnaros heroic; High Priestess Jeklik heroic
            # (the wrist token on both lists); Hakkar heroic (his hard mode list is the ladder chest's).
            6109: ([["Crystal Adorned Crown", "Leggings of Arcane Supremacy", "Snowblind Shoes",
                     "Unmelting Ice Girdle", "Drape of Benediction", "Puissant Cape", "Fang of the Mystics",
                     "Eskhandar's Left Claw", "Typhoon", "Cold Snap"]], []),
            heroic[11502]: ([["Crown of Destruction", "Onslaught Girdle", "Cloak of the Shrouded Mists",
                              "Dragon's Blood Cape", "Choker of the Fire Lord", "Band of Accuria", "Band of Sulfuras",
                              "Essence of the Pure Flame", "Perdition's Blade", "Spinal Reaper",
                              "Bonereaver's Edge", "Malistar's Defender"]],
                            [["Brand of the Seven Runes", "Cooled Magma Heart", "Heart of the Living Flame",
                              "Living Meteor", "Splitting Blow"]]),
            heroic[14517]: ([["Zulian Headdress", "Animist's Spaulders", "Seafury Boots", "Peacekeeper Boots",
                              "Cloak of the Hakkari Worshippers", "Jeklik's Opaline Talisman", "Primalist's Band",
                              "Seal of Servitude", "Jeklik's Crusher", "Bloodseeker's Fang", "Zulian Defender",
                              "Wristband of the Gurubashi"]],
                            [["Wings of Vengeance", "Hir'eek's Screech", "Wristband of the Gurubashi"]]),
            heroic[14834]: ([["Seafury Gauntlets", "Peacekeeper Gauntlets", "Bloodsoaked Legplates",
                              "Cloak of Consumption", "Soul Corrupter's Necklace", "The Eye of Hakkar",
                              "Fang of the Faceless", "Ancient Hakkari Manslayer", "Bloodcaller",
                              "Warblade of the Hakkari", "Zin'rokh, Destroyer of Worlds",
                              "Gurubashi Dwarf Destroyer", "Touch of Chaos", "Aegis of the Blood God"]],
                            [["Heartspike of the Blood God", "Scepter of the Soulflayer",
                              "Zin'rokh, Devourer of Worlds", "Staff of the Blood Pledge", "Bloodletter's Longbow",
                              "Bulwark of the Five Loa"]]),
        }
        for lootid, want in expected.items():
            default, hard, problems = self.view.lists(lootid)
            self.assertEqual(problems, [], lootid)
            got = ([[i.name for i in l.items] for l in default], [[i.name for i in l.items] for l in hard])
            self.assertEqual(got, want, lootid)
        # Drawn by the kill code: one item for every 5 players, a hard mode list one for every 10.
        for lootid, per in ((6109, ([5], [])), (11502, ([5], [])), (heroic[11502], ([5], [10])),
                            (heroic[14834], ([5], [10]))):
            default, hard, _problems = self.view.lists(lootid)
            self.assertEqual(([l.per for l in default], [l.per for l in hard]), per, lootid)

    def test_hand_checked_chests(self):
        """Chests read from the hand SQL (2026-12-28): (picks, item name -> (Normal entry, Heroic entry))."""
        view = dataclasses.replace(self.view, problems=[])
        majordomo = {"normal": 1702018, "heroic": 1702028}   # the Cache of the Firelord's pools
        view.load_chests([*self.instances, {"bosses": [{"chest": majordomo}]}])
        self.assertEqual(view.problems, [])
        expected = (
            ({"normal": 301400, "heroic": 301401}, 1, {   # Uldaman, the Coffer of the Keepers
                "Breastplate of the Restless Ring": (75192, 75193), "Granite-shell Bracers": (75197, 75198),
                "Fault Line Sash": (75202, 75203), "Keeper-trod Sabatons": (75207, 75208),
                "Idol of the Inheritance": (75212, 75213)}),
            ({"normal": 12260, "heroic": 12260}, 2, {     # Blackrock Depths, the Chest of The Seven
                "Wraith Scythe": (11920, 73082), "Blood-etched Blade": (11922, 73086),
                "The Hammer of Grace": (11923, 73090), "Deathdealer Breastplate": (11926, 73094),
                "Ebonsteel Spaulders": (12557, 73098), "Swiftwalker Boots": (12553, 73102)}),
            ({"normal": 301360, "heroic": 301361}, 1, {   # Zul'Farrak, the crew's Treasure Sack: no bags, no rod
                "Troll Protector": (2040, 74617), "Eyegouger": (9480, 74621), "Flaming Incinerator": (9483, 74625),
                "Sergeant's Dented Breastplate": (74629, 74630), "Raven's Soft-step Gloves": (74634, 74635),
                "Murta's Mending Wraps": (74639, 74640), "Blastfuse Bandolier": (74644, 74645),
                "Ill-gotten Coin": (74649, 74650), "Weegli's Blunderbuss": (74654, 74655)}),
        )
        for chest, picks, items in expected:
            loot, problems = view.boss_loot({"instance": "x"}, {"key": "b", "chest": chest})
            self.assertEqual((problems, loot.hardMode), ([], []), chest)
            for index, lists in enumerate((loot.normal, loot.heroic)):
                self.assertEqual([l.picks for l in lists], [picks], chest)
                self.assertEqual({i.name: i.entry for i in lists[0].items},
                                 {name: entries[index] for name, entries in items.items()}, chest)
        loot, problems = view.boss_loot({"instance": "x"}, {"key": "majordomo", "chest": majordomo})
        self.assertEqual((problems, loot.hardMode), ([], []))
        for lists, ilvl in ((loot.normal, 66), (loot.heroic, 76)):
            self.assertEqual([(l.per, len(l.items), {i.ilvl for i in l.items}) for l in lists], [(5, 10, {ilvl})])
            self.assertIn("Finkle's Lava Dredger", [i.name for i in lists[0].items])

    def test_lists_are_sorted_by_type_then_slot(self):
        for (instance, boss), loot in sorted(self.loot.items()):
            for difficulty in W.DIFFICULTIES:
                for found in getattr(loot, difficulty):
                    keys = [i.sort_key for i in found.items]
                    self.assertEqual(keys, sorted(keys), (instance, boss, difficulty))

    def test_the_render_is_deterministic(self):
        index = W.SpellIndex.load(self.registries)
        if not index.stock_loaded or not index.icons:
            self.skipTest("no stock Spell.dbc or SpellIcon working copy")
        text = W.build(index=index, loot_view=self.view, registries=self.registries)
        self.assertEqual(text, W.build(index=index, loot_view=self.view, registries=self.registries))
        for inst in self.instances:
            self.assertEqual(f'key = "{inst["instance"]}"' in text, not W.is_held(inst), inst["instance"])
        self.assertIn("hardMode = {", text)
        self.assertNotIn('"Sneed"', text)   # held Deadmines stays out of the file, loot included


if __name__ == "__main__":
    unittest.main()
