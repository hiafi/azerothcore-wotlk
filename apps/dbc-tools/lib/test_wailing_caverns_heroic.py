"""
Wailing Caverns' heroic declaration (Wailing Caverns build, WP-H): source/world/dungeons/wailing_caverns.py as
generate.py loads it, the two heroic Finder entries 333 and 334 of source/world/lfg_classic_heroic.py (with FD-WC's
credit moves in source/world/lfg_classic_sections.py), the dropped `lfg_exclude(43)` and the three conf lines (the
content gate's `43:N,H`, BM's `MapLevels` pin `43h:60`, DD's `Heroic.Maps` += 43).

Covered: the heroic() arguments (MapDifficulty 1014 with MaxPlayers 5, dungeon_access 136, DungeonEncounter
1156-1163, spawn masks, no event spawns, the quest NPCs pinned normal-only), the roles / extra declarations, the boss
overrides against WailingCavernsRework.h's `Health` table (handoff 3.6), the heroic melee of decision 4 B, the boss
columns the heroic copy reads from the edited normal rows, the kit units' overrides following their
`creature_template()` declarations (a docstring or comment naming the entry does not count; the text scan agrees with
the real npc package), the predicted heroic ids (`_HEROIC_ID`, `HEROIC_PREDICTED`, each kit row's
`difficulty_entry_1`), and the expansion against the live replay: no ERROR or WARNING beyond the named ones, the eight
heroic encounters paired with the stock rows in (OrderIndex, Bit, ID) order and their credits, the two Finder ends
(the heroic Cobrahn 333, the heroic Verdan 334; the heroic Mutanus ends nothing), the creature set and the predicted
heroic_ids.lock lines (310728 on), the bosses' INSTANCE_BIND, immunity, assist flags and detection range, the tier's
trash, the spawn masks (the hidden Shambler stays hidden) and the client MapDifficulty.dbc / DungeonEncounter.dbc rows
(the patch-Z merge). Heroic predictions hold until the write run mints heroic_ids.lock: every test that reads a
predicted id accepts the state before it (a prediction) and after it (the lock's lines, the same numbers).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_heroic.py
"""

from __future__ import annotations

import ast
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402
from lib import dbcfile, dbcfmt, dungeon_checks, dungeon_encounters, dungeon_heroic, heroic_templates  # noqa: E402
from lib import lfg_dungeons, source, spawn_state, spell_tables, sqlcorpus, state  # noqa: E402
from lib.dsl import registry  # noqa: E402

DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "wailing_caverns.py"
LFG_FILE = TOOL_ROOT / "source" / "world" / "lfg.py"
LFG_HEROIC_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_heroic.py"
LFG_SECTIONS_FILE = TOOL_ROOT / "source" / "world" / "lfg_classic_sections.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
LOGIC_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = LOGIC_DIR / "WailingCavernsRework.h"
CONTENT_GATE_DIST = REPO_ROOT / "modules" / "mod-content-gate" / "conf" / "content_gate.conf.dist"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

# The BM and DD modules are separate repositories with their own worktrees: the conf dists are read from the build's
# worktrees first (its own edit), else from the module directories of this checkout when they are present there.
_WORKTREES = Path("/home/plex/wow_server/worktrees")


def _first_existing(*paths: Path) -> Path | None:
    return next((p for p in paths if p.exists()), None)


BM_CONF_DIST = _first_existing(
    _WORKTREES / "boss-mechanics-wailing-caverns" / "conf" / "mod_boss_mechanics.conf.dist",
    REPO_ROOT / "modules" / "mod-boss-mechanics" / "conf" / "mod_boss_mechanics.conf.dist",
)
DD_CONF_DIST = _first_existing(
    _WORKTREES / "mod-dungeon-difficulties-wailing-caverns" / "conf" / "mod_dungeon_difficulties.conf.dist",
    REPO_ROOT / "modules" / "mod-dungeon-difficulties" / "conf" / "mod_dungeon_difficulties.conf.dist",
)

MAP_ID = 43
MAP_DIFFICULTY_ID, ACCESS_ID = 1014, 136
HEROIC_ENCOUNTER_IDS = tuple(range(1156, 1164))
# normal id -> (heroic id, OrderIndex, Bit, name, creature credit): the pairing is (OrderIndex, Bit, ID)
ENCOUNTERS = {
    585: (1156, 0, 0, "Lady Anacondra", 3671),
    586: (1157, 1000, 1, "Lord Cobrahn", 3669),
    587: (1158, 2000, 2, "Kresh", 3653),
    588: (1159, 3000, 3, "Lord Pythas", 3670),
    589: (1160, 4000, 4, "Skum", 3674),
    590: (1161, 5000, 5, "Lord Serpentis", 3673),
    591: (1162, 6000, 6, "Verdan the Everliving", 5775),
    592: (1163, 7000, 7, "Mutanus the Devourer", 3654),
}
# the two Finder sections: heroic entry -> (normal entry, the heroic final encounter)
FINDER = {333: (1, 1157), 334: (332, 1162)}
FINDER_NORMAL_ENTRIES = (1, 332)

# Heroic boss health: WailingCavernsRework.h `Health` (handoff 3.6; the single source every boss WP reads). entry ->
# (the `kName{ normal, heroic }` constant, heroic health).
BOSSES = {
    3671: ("kAnacondra", 420_000),
    3653: ("kKresh", 350_000),
    3669: ("kCobrahn", 200_000),
    3670: ("kPythas", 380_000),
    3674: ("kSkum", 400_000),
    5912: ("kFaerieDragon", 235_000),
    3673: ("kSerpentis", 220_000),
    5775: ("kVerdan", 430_000),
    3654: ("kMutanus", 500_000),
}
BOSS_ROLE_FROM_TRASH = (5912,)  # the extraction's trash, a boss here (his own slot 8)
NPCS = (3678, 3679)  # the Disciple and Naralex: awakening NPCs, no heroic body
# the heroic bosses' melee: about 10% of the `43h:60` tank row (4,110) a 2.0 s swing (Uldaman decision 4 B)
BOSS_MELEE = 411
TIER_MELEE = {"normal": 200, "elite": 550, "rare": 900}
# stock adds the script resizes: entry -> (constant, heroic health, melee 1: DamageModifier 0 / passive)
STOCK_ADDS = {
    5763: ("kNightmareEctoplasm", 12_000),
}
# kit units with their own heroic body: entry -> (health, the header constant); a melee of 1 for each (DamageModifier 0)
KIT_ADDS = {
    301770: (200_000, "kCobrahn"),          # the Dream Serpent shares Cobrahn's heroic figure, each body
    301790: (40_000, "kSerpentisPet"),
    301791: (40_000, "kSerpentisPet"),
    301792: (40_000, "kSerpentisPet"),
    301812: (5_000, None),                  # the waking Nightmare Thorn: MutanusLogic.h kThornHealth{ 0, 5000, 6000 }
}
NO_MELEE = tuple(KIT_ADDS) + tuple(STOCK_ADDS)
# the units that never get a heroic body: stalkers, helpers, the dream twins and selves, the heroic-only bodies (module
# docstring): the Fragment, the Living Vine, the quest NPCs (when they exist)
NO_HEROIC = (301750, 301751, 301752, 301753, 301754, 301765, 301766, 301771, 301775, 301776, 301777, 301780, 301781,
             301785, 301793, 301794, 301795, 301805, 301810, 301811, 301813, 301760, 301761)
NORMAL_ONLY = (301760, 301761)  # Disciple Tamra and Disciple Halwen (the dungeon quests WP adds them)
SHAMBLER_GUID = 45724  # hidden by the S0 rev (spawnMask 0, s7 #24 A): stays hidden on heroic
EXTRA_TRASH = tuple(sorted(KIT_ADDS))
FIRST_HEROIC_ID = 310728  # the lock ends at 310727 (Dire Maul's Lightning Totem)
STOCK_SET = (3636, 3637, 3640, 3653, 3654, 3669, 3670, 3671, 3673, 3674, 3840, 5048, 5053, 5055, 5056, 5755, 5756,
             5761, 5762, 5763, 5775, 5912, 8886)


def _header_numbers(constant: str) -> tuple[int, ...]:
    """The numbers of `<constant>{ a, b[, c] }` in WailingCavernsRework.h."""
    return _numbers(HEADER, constant)


def _numbers(path: Path, constant: str) -> tuple[int, ...]:
    text = path.read_text(encoding="utf-8")
    m = re.search(rf"\b{constant}\{{\s*(\d+),\s*(\d+)(?:,\s*(\d+))?\s*\}}", text)
    assert m, f"{path.name}: {constant}"
    return tuple(int(v) for v in m.groups() if v is not None)


def _source_table(name: str) -> dict:
    """A module-level literal dict of wailing_caverns.py (`_HEROIC_ID`)."""
    text = DUNGEON_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(found[1])


def _own_heroic_loot() -> bool:
    m = re.search(r"^_HEROIC_BOSS_OWN_LOOT\s*=\s*(True|False)\s*$", DUNGEON_FILE.read_text(encoding="utf-8"), re.M)
    return bool(m) and m.group(1) == "True"


def _own_loot_entries() -> tuple[int, ...]:
    m = re.search(r"^_HEROIC_LOOTID(?:: [^=]+)?\s*=\s*(\(.*?\))\s*$", DUNGEON_FILE.read_text(encoding="utf-8"),
                  re.M | re.S)
    assert m, "_HEROIC_LOOTID"
    return tuple(ast.literal_eval(m[1]))


OWN_LOOT = _own_heroic_loot()


def _kit_declared() -> set[int]:
    """The entries source/npcs/wailing_caverns/*.py declares with creature_template(<entry>, ...) or a private helper
    taking the entry first (a literal or a module constant), outside docstrings and comments."""
    pattern = re.compile(r"\b(?:creature_template|_\w+)\(\s*(\d{6}|[A-Z][A-Z0-9_]*)\s*,")
    constant = re.compile(r"^([A-Z][A-Z0-9_]*)\s*=\s*(\d{6})[ \t]*(?:#.*)?$", re.M)
    docstring = re.compile(r'"""(?:.|\n)*?"""|\'\'\'(?:.|\n)*?\'\'\'')
    found: set[int] = set()
    for path in KIT_DIR.glob("*.py"):
        text = docstring.sub("", path.read_text(encoding="utf-8"))
        text = "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("#"))
        names = {name: int(value) for name, value in constant.findall(text)}
        for arg in pattern.findall(text):
            if arg.isdigit():
                found.add(int(arg))
            elif arg in names:
                found.add(names[arg])
    return found & set(range(301750, 301870))  # spell helpers take a 6-digit id first too


def _entry(root: Path | None = None) -> tuple[dict, object]:
    reg = registry.load_class_package((root or TOOL_ROOT / "source") / "world" / "dungeons", ids_cfg=IDS)
    return {e["map_id"]: e for e in reg.dungeons}[MAP_ID], reg


def _fixture(root: Path, *, kit_text: dict[str, str] | None = None) -> Path:
    """A copy of the dungeon file beside a fake npc package (so `_KIT_NPCS` points into `root`)."""
    (root / "world" / "dungeons").mkdir(parents=True)
    (root / "npcs" / "wailing_caverns").mkdir(parents=True)
    (root / "world" / "dungeons" / "wailing_caverns.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
    for name, text in (kit_text or {}).items():
        (root / "npcs" / "wailing_caverns" / name).write_text(text)
    return root


def _overrides(heroic: dict) -> dict:
    return {entry: {k: (dict(v) if k == "columns" else v) for k, v in dict(pairs).items()}
            for entry, pairs in heroic["overrides"]}


def _conf_value(path: Path | None, key: str) -> str:
    assert path is not None, "the conf dist is in none of the build worktrees"
    m = re.search(rf'^{re.escape(key)}\s*=\s*"([^"]*)"', path.read_text(encoding="utf-8"), re.M)
    assert m, key
    return m[1]


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # taken right before the declaration loads: another WP may land its files at any time (the other WPs run in
        # this worktree), and both must see the same set
        cls.declared = _kit_declared()
        cls.entry, cls.reg = _entry()
        cls.heroic = cls.entry["heroic"]

    def test_the_ids_are_the_next_of_their_blocks(self):
        self.assertEqual((self.heroic["map_difficulty_id"], self.heroic["access_id"]), (MAP_DIFFICULTY_ID, ACCESS_ID))
        self.assertEqual(self.heroic["encounter_ids"], HEROIC_ENCOUNTER_IDS)
        self.assertEqual(self.heroic["min_level"], 60)

    def test_the_heroic_row_is_a_five_player_row_not_flex(self):
        self.assertEqual(self.heroic["max_players"], 5)
        md = {r["ID"]: r for r in self.reg.map_difficulties}[MAP_DIFFICULTY_ID]
        self.assertEqual((md["MapID"], md["Difficulty"], md["RaidDuration"], md["MaxPlayers"]), (MAP_ID, 1, 86400, 5))
        self.assertEqual(md["Message_Lang_enUS"], "Heroic Difficulty requires you to be level 60.")
        self.assertEqual(md["Difficultystring"], "DUNGEON_DIFFICULTY_5PLAYER_HEROIC")
        access = {r["id"]: r for r in self.reg.dungeon_access}[ACCESS_ID]
        self.assertEqual((access["map_id"], access["difficulty"], access["min_level"]), (MAP_ID, 1, 60))
        # one row and one access row for both sections (handoff 2.5, 7 #6 A): nothing else of the map
        self.assertEqual([r["ID"] for r in self.reg.map_difficulties if r["MapID"] == MAP_ID], [MAP_DIFFICULTY_ID])

    def test_spawns_go_to_heroic_and_the_quest_givers_are_pinned_to_normal(self):
        self.assertTrue(self.heroic["spawn_mask"])
        self.assertFalse(self.heroic["event_spawns"])
        # Disciple Tamra 301760 and Disciple Halwen 301761 (level 20, normal only): the quests WP adds more givers
        # to `_NORMAL_ONLY_CREATURES`, so the pin must hold at least these two
        self.assertTrue(set(NORMAL_ONLY) <= set(self.heroic["normal_only_creatures"]))

    def test_no_stock_encounter_row_is_repointed(self):
        # the eight stock rows 585-592 keep their names, bits and credits (FD-WC's credit moves are instance_encounters
        # links, not rows); the rare has no row and no new normal row is declared
        self.assertEqual([d for d in self.reg.encounter_declarations if 585 <= d["id"] <= 592], [])
        self.assertEqual([d for d in self.reg.encounter_declarations if d.get("map_id") == MAP_ID], [])

    def test_the_header_names_the_same_slots_and_finder_entries(self):
        text = HEADER.read_text(encoding="utf-8")
        normal = re.search(r"kEncounterNormal\{ \{\s*([\d, ]+) \} \}", text)
        heroic = re.search(r"kEncounterHeroic\{ \{\s*([\d, ]+) \} \}", text)
        self.assertIsNotNone(normal)
        self.assertIsNotNone(heroic)
        self.assertEqual([int(x) for x in normal[1].split(",")], sorted(ENCOUNTERS))
        self.assertEqual([int(x) for x in heroic[1].split(",")], [ENCOUNTERS[n][0] for n in sorted(ENCOUNTERS)])
        sections = re.findall(r'\{ SECTION_\w+, "[^"]+", (\d+), (\d+), \{', text)
        self.assertEqual({int(h): int(n) for n, h in sections}, {h: n for h, (n, _end) in FINDER.items()})

    def test_roles_and_extras(self):
        by_entry = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in BOSSES:
            self.assertEqual(by_entry[entry]["role"], "boss", entry)
        for entry in BOSS_ROLE_FROM_TRASH:
            self.assertEqual(by_entry[entry]["source"], "extracted", entry)  # the extraction lists him as trash
        for entry in NPCS:
            self.assertEqual(by_entry[entry]["role"], "npc", entry)  # no heroic body; the instance owns the scene
        # the quests WP: Mad Magglish moved inside, declared and skipped (no heroic body, no shifted heroic ids)
        self.assertEqual(self.entry["skip"], (3655,))
        self.assertEqual(by_entry[3655]["source"], "extra")
        for extra in EXTRA_TRASH:
            self.assertEqual(by_entry[extra]["source"], "extra", extra)
            self.assertEqual(by_entry[extra]["role"], "trash", extra)
            self.assertTrue(by_entry[extra]["summoned_by"], extra)  # a summon: no spawns, free text names who
            self.assertEqual(by_entry[extra]["spawns"], 0, extra)
        for not_declared in NO_HEROIC:
            if not_declared in NORMAL_ONLY:
                # the quests WP declares the Disciples (npc role, spawned): no heroic body either way
                self.assertEqual(by_entry[not_declared]["role"], "npc", not_declared)
                continue
            self.assertNotIn(not_declared, by_entry)  # run on their normal entry or have no body at all

    def test_the_boss_overrides_are_the_headers_heroic_health_and_decision_4b_melee(self):
        overrides = _overrides(self.heroic)
        loot = _own_loot_entries()
        for entry, (constant, expected) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], expected)
                self.assertEqual(overrides[entry]["health"], expected)
                self.assertEqual(overrides[entry]["melee"], BOSS_MELEE)
                self.assertNotIn("tier", overrides[entry])
                if OWN_LOOT and entry in loot:
                    self.assertEqual(overrides[entry]["columns"], {"lootid": _source_table("_HEROIC_ID")[entry]})
                else:
                    self.assertNotIn("columns", overrides[entry])  # the normal row's columns come across by themselves

    def test_the_heroic_loot_scaffold_is_consistent(self):
        """On since the loot WP (L) landed the groups: the flag, the tuple and the loot file go together."""
        loot = _own_loot_entries()
        self.assertTrue(set(loot) <= set(BOSSES), "a heroic lootid names a non-boss")
        if not OWN_LOOT:
            self.assertEqual(loot, (), "heroic lootids are listed while the own-loot flag is off")

    def test_the_heroic_boss_melee_is_ten_percent_of_the_heroic_tank_reference(self):
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows")
        heroic_row = next(r for r in rows.split() if r.startswith("60h:")).split(":")
        self.assertEqual(round(int(heroic_row[2]) * 0.10), BOSS_MELEE)  # the tank column

    def test_the_stock_adds_follow_the_header(self):
        overrides = _overrides(self.heroic)
        for entry, (constant, health) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                self.assertEqual(_header_numbers(constant)[1], health)
                self.assertEqual(overrides[entry], {"health": health, "melee": 1})
        # D9's Tune table names the same figure
        self.assertEqual(_numbers(LOGIC_DIR / "MutanusLogic.h", "kThornHealth")[1], KIT_ADDS[301812][0])

    def test_the_kit_adds_follow_the_header_once_declared(self):
        overrides = _overrides(self.heroic)
        for entry, (health, constant) in KIT_ADDS.items():
            with self.subTest(entry=entry):
                if constant:
                    self.assertEqual(_header_numbers(constant)[1], health)
                self.assertEqual(entry in overrides, entry in self.declared, entry)
                if entry in overrides:
                    self.assertEqual(overrides[entry], {"health": health, "melee": 1}, entry)

    def test_the_predicted_ids_in_the_source_are_the_lock_mint_order(self):
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(ids), sorted(ids, key=ids.get))  # ids follow the entry order
        self.assertEqual(min(ids.values()), FIRST_HEROIC_ID)
        self.assertEqual(sorted(ids.values()), list(range(FIRST_HEROIC_ID, FIRST_HEROIC_ID + len(ids))))
        self.assertEqual(sorted(e for e in ids if e < 300000), list(STOCK_SET))
        self.assertEqual(sorted(e for e in ids if e >= 300000), sorted(KIT_ADDS))
        self.assertTrue(set(BOSSES) <= set(ids))
        self.assertFalse(set(ids) & set(NO_HEROIC))
        # the stock set is 23 entries: the nine bosses and fourteen trash entries of the extraction
        self.assertEqual(len([e for e in ids if e < 300000]), 23)

    def test_the_npc_package_predictions_are_the_same_numbers(self):
        """HEROIC_PREDICTED of source/npcs/wailing_caverns/_common.py is the kit part of `_HEROIC_ID`."""
        text = (KIT_DIR / "_common.py").read_text(encoding="utf-8")
        m = re.search(r"^HEROIC_PREDICTED: dict\[int, int\] = (\{.*?^\})", text, re.M | re.S)
        self.assertIsNotNone(m)
        predicted = ast.literal_eval(m[1])
        ids = _source_table("_HEROIC_ID")
        self.assertEqual(predicted, {e: h for e, h in ids.items() if e >= 300000})

    def test_the_text_scan_agrees_with_the_real_npc_package(self):
        """Whatever creature_template() rows the real package declares, the scan sees (a miss would leave a declared
        unit on the tier's body: R1-KIT M-4 of the Scarlet Monastery build)."""
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "world" / "dungeons").mkdir(parents=True)
            shutil.copytree(KIT_DIR, root / "npcs" / "wailing_caverns", ignore=shutil.ignore_patterns("__pycache__"))
            (root / "world" / "dungeons" / "wailing_caverns.py").write_text(DUNGEON_FILE.read_text(encoding="utf-8"))
            entry, _reg = _entry(root)
        overrides = _overrides(entry["heroic"])
        for unit in KIT_ADDS:
            self.assertEqual(unit in overrides, unit in self.declared, unit)
        self.assertEqual(self.declared & set(KIT_ADDS), set(KIT_ADDS), "a kit add is not declared by any npc file")

    def test_a_kit_override_appears_when_a_source_file_declares_the_template(self):
        cases = {
            "literal": ("g = creature_template(301770, 'Dream Serpent', **{})\n", True),
            "constant": ("SERPENT = 301770\ng = creature_template(SERPENT, 'Dream Serpent')\n", True),
            "constant with a comment": ("SERPENT = 301770  # D3\ng = creature_template(SERPENT, 'Serpent')\n", True),
            "helper": ("def _unit(entry, name):\n    return creature_template(entry, name)\n"
                       "g = _unit(301770, 'Dream Serpent')\n", True),
            "docstring": ('"""creature_template(301770, ...) is named here and is not a declaration."""\n', False),
            "comment": ("# creature_template(301770, 'Dream Serpent')\n", False),
            "columns edit": ("creature_template_columns(301770, x=1)\n", False),
            "other unit": ("w = creature_template(301771, 'Waking Light')\n", False),
        }
        for label, (text, expected) in cases.items():
            with self.subTest(case=label), tempfile.TemporaryDirectory() as d:
                root = _fixture(Path(d), kit_text={"lord_cobrahn.py": text})
                entry, _reg = _entry(root)
                self.assertEqual(301770 in _overrides(entry["heroic"]), expected)

    def test_an_added_kit_unit_that_never_lands_gets_no_override(self):
        with tempfile.TemporaryDirectory() as d:
            root = _fixture(Path(d))  # an empty npc package: no kit unit declared at all
            entry, _reg = _entry(root)
        self.assertTrue(set(KIT_ADDS).isdisjoint(_overrides(entry["heroic"])))

    def test_the_declared_kit_rows_name_their_heroic_entry(self):
        """Each heroic-bodied kit unit's full `creature_template()` row carries `difficulty_entry_1` =
        heroic_entry(<its entry>): the predicted id, or the lock's line after the write run (the same number)."""
        text = {path.name: path.read_text(encoding="utf-8") for path in KIT_DIR.glob("*.py")}
        for entry, name in ((301770, "NPC_DREAM_SERPENT"), (301790, "ZEPHYRA"), (301791, "RIPCLAW"),
                            (301792, "OLD_COIL"), (301812, "NIGHTMARE_THORN")):
            with self.subTest(entry=entry):
                self.assertTrue(any(f"'difficulty_entry_1': heroic_entry({name})" in body for body in text.values()))

    def test_the_boss_columns_are_the_normal_rows_the_kits_build_on(self):
        """The heroic copy reads the normal row after the run's creature_template_columns() edits: the immunity set,
        INSTANCE_BIND with both assist flags and detection range 12 are the kit's (_common.boss_columns), so a boss that
        stops carrying them would lose them on heroic too."""
        common = _load_common()
        self.assertEqual(common.BOSS_FLAGS_EXTRA, 0x00000001 | 0x02000000 | 0x04000000)
        self.assertEqual(common.BOSS_DETECTION_RANGE, 12.0)
        self.assertEqual(common.IMMUNITY_WC_BOSS, 1977)   # s10 U7 B: fear, horror and stun (1972 + HORROR)

    def test_the_finder_exclusion_is_dropped_for_this_map_only(self):
        """handoff 7 #6 A: `lfg_exclude(43)` is gone (the prune pass emits the DELETE of its `disables` row); the
        other exclusion of the file stays."""
        text = LFG_FILE.read_text(encoding="utf-8")
        self.assertIsNone(re.search(r"^lfg_exclude\(43\b", text, re.M))
        self.assertRegex(text, r'(?m)^lfg_exclude\(109, "Sunken Temple"\)')

    def test_the_conf_dists(self):
        gate = CONTENT_GATE_DIST.read_text(encoding="utf-8")
        kalimdor = re.search(r'^ContentGate\.Open\.Instances\.Kalimdor\s*=\s*"([^"]*)"', gate, re.M)
        self.assertIsNotNone(kalimdor)
        self.assertIn("43:N,H", kalimdor[1].split())
        self.assertNotIn("43:N", kalimdor[1].split())  # the gate opens both sections' heroic at once
        bm_levels = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.MapLevels").split()
        self.assertIn("43h:60", bm_levels)  # the heroic (all level 60 bodies) and the hard mode read the 60h row
        # normal stays unpinned (handoff 7 #4 A): the level 20 bosses read the row 20, the level 17 to 19 adds
        # interpolate rows 16 and 20, the rare at 19 about 1,250 / 1,238
        self.assertFalse([p for p in bm_levels if p.startswith("43:")], "normal Wailing Caverns must stay unpinned")
        rows = _conf_value(BM_CONF_DIST, "BossMechanics.ReferenceHealth.Rows").split()
        self.assertIn("20:1300:1290", rows)
        self.assertIn("16:1100:1080", rows)
        self.assertIn("60h:4120:4110", rows)
        dd = _conf_value(DD_CONF_DIST, "DungeonDifficulties.Heroic.Maps").split()
        self.assertIn("43", dd)
        self.assertTrue({"36", "209", "90", "70", "34", "429"} <= set(dd))
        # both modules' text and the shipped value agree on the string that grew
        bm_text = BM_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(bm_text.count("429:60 429h:60 43h:60"), 2)
        dd_text = DD_CONF_DIST.read_text(encoding="utf-8")
        self.assertEqual(dd_text.count("34 429 43"), 3)  # the example, the shipped list in the text and the value


def _load_common():
    """source/npcs/wailing_caverns/_common.py as a module (the dungeon files never import the npc packages)."""
    import importlib.util  # noqa: PLC0415

    spec = importlib.util.spec_from_file_location("wc_common_for_heroic_test", KIT_DIR / "_common.py",
                                                  submodule_search_locations=[str(KIT_DIR)])
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: about a minute; cold: a few minutes)."""

    @classmethod
    def setUpClass(cls):
        sqlcorpus.activate(generate.CACHE_DIR, generate.cache_code_version())
        try:
            creature_index = spell_tables.load_creature_table_index()
            existing = {int(r["entry"]): r for r in creature_index.live_rows("creature_template")}
            cls.dsl = {
                k: list(v) if isinstance(v, list) else v for k, v in registry.load_classes_dir(
                    generate.SOURCE_DIR / "world" / "dungeons", ids_cfg=IDS, existing_creature_rows=existing,
                    creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS, live_data={},
                ).items()
            }
            # The npc package declares the build's units (source/npcs/wailing_caverns/) as they land
            kit = registry.load_class_package(
                KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
            )
            for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
            # only Wailing Caverns' heroic is expanded here (the other dungeons have their own tests)
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"]
                                                 if 585 <= d["id"] <= 592]
            cls.index = spell_tables.load_spell_table_index()
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids=set(), ids_cfg=IDS))
            cls.credits = {int(r["entry"]): r for r in cls.index.live_rows("instance_encounters")}
            cls.live = dungeon_heroic.load_live_world(existing, cls.index)
            cls.out = dungeon_heroic.expand(cls.dsl, lambda: cls.live, ids_cfg=IDS)
            cls.out_live_spawns = {
                table: {int(guid): row for guid, row in cls.live.spawns.get(table, {}).items()
                        if int(row.get("map") or 0) == MAP_ID} for table in spawn_state.SPAWN_TABLES
            }
            cls.existing = existing
            # generate.py's next step: the finder (source/world/lfg_classic_*.py) with only this map's entries; the
            # heroic file loads before the sections file (alphabetical), FD-WC's credit moves are in the latter
            heroic = registry.load_class_file(LFG_HEROIC_FILE, ids_cfg=IDS)
            sections = registry.load_class_file(LFG_SECTIONS_FILE, ids_cfg=IDS)
            cls.dsl["lfg_group_declarations"] = list(heroic.lfg_group_declarations)
            cls.dsl["lfg_dungeon_declarations"] = [
                d for d in heroic.lfg_dungeon_declarations
                if d["kind"] == "random" or d.get("normal") in FINDER_NORMAL_ENTRIES
            ] + [d for d in sections.lfg_dungeon_declarations
                 if (d["kind"] == "override" and d["id"] == 1) or (d["kind"] == "dungeon" and d["id"] == 332)]
            cls.lfg_inputs = lfg_dungeons.load_inputs(cls.index)
            cls.lfg_out = lfg_dungeons.expand(cls.dsl, lambda: cls.lfg_inputs)
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.reports = {r.normal: r for r in cls.out.heroic_reports}
        cls.declared = _kit_declared()

    def _heroic_link_errors(self) -> list[str]:
        """The ERRORs that ask a declared kit unit to name its heroic entry in difficulty_entry_1
        (lib/dungeon_heroic.py: 'declares the full row - set difficulty_entry_1 there', or 'already has
        difficulty_entry_1 = <the predicted id>' while a lower unit has not landed yet). INT's reconcile sets them:
        `test_declared_kit_units_carry_their_heroic_entry` checks them, not this."""
        return [e for e in self.out.errors
                if "declares the full row - set difficulty_entry_1" in e
                or ("the normal row already has difficulty_entry_1 = " in e and re.search(r"creature 30\d{4} ->", e))]

    def test_it_is_clean(self):
        self.assertEqual((self.encounters.errors, self.encounters.warnings), ([], []))
        self.assertEqual([e for e in self.out.errors if e not in self._heroic_link_errors()], [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual((self.lfg_out.errors, self.lfg_out.warnings), ([], []))

    def test_declared_kit_units_carry_their_heroic_entry(self):
        """A heroic-bodied kit unit names its heroic id in its own `creature_template()` row: the one of the predicted
        table once every lower-numbered unit is declared too (a missing lower unit shifts the later ones down). A row
        that names none yet is the run's own ERROR (filtered above)."""
        predicted = _source_table("_HEROIC_ID")
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        units = sorted(e for e in predicted if e >= 300000)
        for entry in units:
            if entry not in rows:
                continue
            with self.subTest(entry=entry):
                linked = int(rows[entry].get("difficulty_entry_1") or 0)
                self.assertTrue(linked, f"{entry} names no difficulty_entry_1")
                if all(lower in rows for lower in units if lower < entry):
                    self.assertEqual(linked, predicted[entry])
                else:
                    self.assertLessEqual(linked, predicted[entry])
        if set(units) <= set(rows):
            self.assertEqual(self._heroic_link_errors(), [])  # every unit landed and names its id: nothing left

    def test_eight_heroic_encounters_pair_with_the_stock_rows(self):
        rows = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 1}
        self.assertEqual(sorted(rows), list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename,
                                                       dbcfmt.DUNGEONENCOUNTER) if r["MapID"] == MAP_ID}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))  # the eight stock rows, untouched
        self.assertEqual({r["ID"] for r in self.dsl["dungeon_encounters"] if r["Difficulty"] == 0}, set())
        for normal_id, (heroic_id, order, bit, name, _credit) in ENCOUNTERS.items():
            with self.subTest(encounter=normal_id):
                row, source_row = rows[heroic_id], normal[normal_id]
                self.assertEqual((row["MapID"], row["Difficulty"]), (MAP_ID, 1))
                self.assertEqual((row["Bit"], row["OrderIndex"], row["Name_Lang_enUS"]),
                                 (source_row["Bit"], source_row["OrderIndex"], source_row["Name_Lang_enUS"]))
                self.assertEqual((row["Bit"], row["OrderIndex"]), (bit, order))
                self.assertEqual(source_row["Name_Lang_enUS"], name)
        self.assertEqual([r["OrderIndex"] for _i, r in sorted(rows.items())],
                         sorted(r["OrderIndex"] for r in rows.values()))  # ids in OrderIndex order
        self.assertEqual(sorted(r["Bit"] for r in rows.values()), list(range(8)))

    def test_the_credits_are_the_normal_creatures(self):
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        for normal_id, (heroic_id, _order, _bit, _name, credit) in ENCOUNTERS.items():
            for entry in (normal_id, heroic_id):
                self.assertEqual((int(by_entry[entry]["creditType"]), int(by_entry[entry]["creditEntry"])),
                                 (0, credit), entry)  # a heroic body credits the NORMAL entry

    def test_each_section_ends_on_its_heroic_final_boss(self):
        """333 (the Pit of Fangs) completes on the heroic Cobrahn (1157), 334 (the Winding Chasm) on the heroic Verdan
        (1162); no other heroic row ends a Finder entry (the heroic Mutanus 1163 gives the stock link 1 up). The
        normal links are the deployed ones (592 -> 1) or what the write run leaves (586 -> 1, 591 -> 332, 592 -> 0):
        `live_rows` replays the pending revs, and FD-WC's links are a write run's work, so both states pass."""
        by_entry = {**self.credits, **{int(r["entry"]): r for r in self.dsl["instance_encounters"]}}
        self.assertEqual({e: int(by_entry[e]["lastEncounterDungeon"]) for e in HEROIC_ENCOUNTER_IDS},
                         {e: next((h for h, (_n, end) in FINDER.items() if end == e), 0) for e in HEROIC_ENCOUNTER_IDS})
        normal = {e: int(by_entry[e]["lastEncounterDungeon"]) for e in ENCOUNTERS}
        zeros = {e: 0 for e in ENCOUNTERS}
        self.assertIn(normal, ({**zeros, 592: 1}, {**zeros, 586: 1, 591: 332}))

    def test_the_creature_set(self):
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        self.assertEqual({e for e in mapping if e < 300000}, {e for e in ids if e < 300000})
        for out in NO_HEROIC:
            self.assertNotIn(out, mapping)
        for boss in BOSSES:
            self.assertIn(boss, mapping)
        for npc in NPCS:
            self.assertNotIn(npc, mapping)  # the Disciple and Naralex keep their normal entries
        declared_rows = {int(r["entry"]) for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for unit in KIT_ADDS:
            self.assertEqual(unit in mapping, unit in declared_rows, unit)
        block = IDS["creature_heroic"]
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        for normal, heroic in mapping.items():
            self.assertTrue(block["start"] <= heroic <= block["end"], (normal, heroic))
        self.assertEqual(len(set(mapping.values())), len(mapping))
        self.assertFalse(set(mapping.values()) & {h for n, h in locked.items() if n not in mapping})
        # the extraction's non-hostile creatures never get a body
        for entry in (c["entry"] for c in self.entry["creatures"] if c["role"] in ("npc", "critter", "trigger")):
            self.assertNotIn(entry, mapping, entry)

    def test_the_predicted_lock_lines(self):
        """The ids the first write run mints: normal-entry order from 310728 for the stock set, the kit units after
        them in entry order, each unit's creature_template naming its id in difficulty_entry_1. After the write run the
        lines are committed: the same numbers."""
        mapping = self.entry["heroic_entries"]
        ids = _source_table("_HEROIC_ID")
        locked = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text()).pairs
        fresh = {n: h for n, h in mapping.items() if n not in locked}
        if set(fresh) != set(mapping):  # after the write run the lines are committed
            fresh = mapping
        stock = {n: h for n, h in fresh.items() if n < 300000}
        self.assertEqual(stock, {n: h for n, h in ids.items() if n < 300000})
        kit = sorted(e for e in fresh if e >= 300000)
        for rank, entry in enumerate(kit):  # consecutive after the stock set; a missing lower unit shifts down only
            self.assertEqual(fresh[entry], FIRST_HEROIC_ID + len(stock) + rank, entry)
            self.assertLessEqual(fresh[entry], ids[entry], entry)
        if {e for e in ids if e >= 300000} <= set(fresh):
            for entry in (e for e in ids if e >= 300000):
                self.assertEqual(fresh[entry], ids[entry], entry)
        # nothing of this map is committed before the write run: the run appends one line per template (or none after)
        self.assertIn(len(self.out.lock_appended), (0, len(mapping)))

    def test_bosses(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        edited = dungeon_heroic.with_declared_templates(self.live, self.dsl).creature_templates
        heroic_entry = self.entry["heroic_entries"]
        for boss, (_constant, health) in BOSSES.items():
            with self.subTest(boss=boss):
                report = self.reports[boss]
                self.assertEqual(report.role, "boss")
                self.assertEqual(report.solved.health, health)
                self.assertEqual(report.solved.tier_row, "boss")
                row, normal = rows[heroic_entry[boss]], edited[boss]
                self.assertEqual((row["minlevel"], row["maxlevel"], row["exp"]), (60, 60, 0))
                # the copy carries the edited normal row's immunity set, assist flags and detection range
                self.assertEqual(int(row["CreatureImmunitiesId"]), int(normal["CreatureImmunitiesId"]))
                self.assertEqual(int(row["flags_extra"]), int(normal["flags_extra"]) | 1)
                self.assertEqual(int(row["flags_extra"]) & 1, 1)  # INSTANCE_BIND
                self.assertEqual(float(row["detection_range"]), float(normal["detection_range"]))
                self.assertEqual((row["AIName"], row["ScriptName"]), ("", ""))  # the normal entry's script runs
                lootid = _source_table("_HEROIC_ID")[boss] if OWN_LOOT and boss in _own_loot_entries() else \
                    int(normal["lootid"])
                self.assertEqual(int(row["lootid"]), lootid)
                self.assertEqual(int(row["KillCredit1"]), 0)
                self.assertNotIn(boss, normal_rows)  # a stock row: edited by creature_template_columns() only
        # every reworked boss keeps the kit's columns on heroic: the immunity set 1977 (fear, horror and stun, s10
        # U7 B), both assist flags and detection range 12 (S0's boss_columns)
        common = _load_common()
        for boss in BOSSES:
            row = rows[heroic_entry[boss]]
            self.assertEqual(int(row["flags_extra"]) & common.BOSS_FLAGS_EXTRA, common.BOSS_FLAGS_EXTRA, boss)
            self.assertEqual(float(row["detection_range"]), common.BOSS_DETECTION_RANGE, boss)
            self.assertEqual(int(row["CreatureImmunitiesId"]), common.IMMUNITY_WC_BOSS, boss)

    def test_the_boss_melee_is_decision_4b(self):
        for boss in BOSSES:
            solved = self.reports[boss].solved
            swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
            self.assertAlmostEqual(swing, BOSS_MELEE, delta=5, msg=boss)

    def test_the_stock_add(self):
        for entry, (_constant, health) in STOCK_ADDS.items():
            with self.subTest(entry=entry):
                report = self.reports[entry]
                self.assertEqual((report.role, report.solved.tier_row), ("trash", "normal"))
                self.assertEqual(report.solved.health, health)
                solved = report.solved
                swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                self.assertAlmostEqual(swing, 1, delta=1.0)  # nothing by data: a melee of 1

    def test_the_kit_adds(self):
        heroic_entry = self.entry["heroic_entries"]
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        normal_rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if not r.get(dungeon_heroic.DERIVED)}
        for entry, (health, _constant) in KIT_ADDS.items():
            if entry not in heroic_entry:
                continue
            with self.subTest(entry=entry):
                report = self.reports[entry]
                self.assertEqual(report.solved.health, health)
                solved = report.solved
                swing = (solved.min_damage + solved.max_damage) / 2 * 2000 / solved.swing_ms
                self.assertAlmostEqual(swing, 1, delta=1.0)
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # none binds: not a boss role
                self.assertEqual(float(normal_rows[entry]["DamageModifier"]), 0.0, entry)  # nothing by data
                self.assertLess(float(row["DamageModifier"]), 0.01)
                predicted = _source_table("_HEROIC_ID")[entry]
                self.assertLessEqual(heroic_entry[entry], predicted)  # the run mints it, lower while units are missing
        if 301770 in heroic_entry:  # the Dream Serpent is a body of Cobrahn's heroic figure, each
            self.assertEqual(self.reports[301770].solved.health, self.reports[3669].solved.health)

    def test_the_trash_takes_the_tier_as_it_is(self):
        rows = {int(r["entry"]): r for r in self.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}
        heroic_entry = self.entry["heroic_entries"]
        tier = {0: ("normal", 15_000, 200), 1: ("elite", 46_250, 550), 2: ("rare", 92_500, 900),
                4: ("rare", 92_500, 900)}
        resized = {*BOSSES, *STOCK_ADDS, *KIT_ADDS}
        trash = [e for e in heroic_entry if e not in resized]
        self.assertGreater(len(trash), 10)
        for entry in trash:
            with self.subTest(entry=entry):
                report = self.reports[entry]
                row_name, health, melee = tier[report.rank]
                self.assertEqual((report.role, report.solved.tier_row, report.solved.health),
                                 ("trash", row_name, health))
                swing = (report.solved.min_damage + report.solved.max_damage) / 2 * 2000 / report.solved.swing_ms
                self.assertAlmostEqual(swing, melee, delta=melee * 0.01)
                row = rows[heroic_entry[entry]]
                self.assertEqual((row["minlevel"], row["maxlevel"]), (60, 60))
                self.assertEqual(int(row["flags_extra"]) & 1, 0)  # no bind on trash

    def test_the_stock_normal_rows_only_gain_difficulty_entry_1(self):
        """The bosses' normal rows are edited by creature_template_columns() of the boss files, not here: this
        expansion adds only `difficulty_entry_1` (the engine link) to the stock rows."""
        mapping = self.entry["heroic_entries"]
        stock = {e: h for e, h in mapping.items() if e < 300000}
        edits = [r for r in self.dsl.get("creature_template_edits", [])
                 if int(r["entry"]) in stock and "difficulty_entry_1" in r]
        self.assertEqual({int(r["entry"]): int(r["difficulty_entry_1"]) for r in edits}, stock)

    def test_the_smart_ai_widening_touches_no_script_the_rework_replaces(self):
        """The boss revs drop the SmartAI of the nine bosses (and the Ectoplasm); whatever is widened is SmartAI that
        stays."""
        replaced = {*BOSSES, 5763}
        blocks = [b for b in self.out.smart_blocks if "UPDATE `smart_scripts` " in b]
        widened = {int(g) for b in blocks for g in re.findall(r"`entryorguid` = (\d+)", b)}
        self.assertFalse(widened & replaced, sorted(widened & replaced))

    def test_every_spawn_goes_to_heroic_except_the_hidden_shambler(self):
        """By guid, not by a note's count: a later hand spawn changes the counts, and after the write run there is
        nothing left to set. The Shambler 45724 (spawnMask 0 from the S0 rev) stays hidden: `0 | 2` would make it
        heroic-only (lib/dungeon_heroic.py leaves a mask 0 spawn alone). The quest NPCs, once spawned, stay at 1."""
        for table in ("creature", "gameobject"):
            events = self.live.event_guids.get(table, set())
            blocks = [b for b in self.out.spawn_blocks if f"UPDATE `{table}` " in b]
            guids = {int(g) for block in blocks for g in re.findall(r"\d+", block.split("`guid` IN (")[1])} \
                if blocks else set()
            for guid, row in self.out_live_spawns[table].items():
                if guid in events:
                    self.assertNotIn(guid, guids, (table, guid))
                    continue
                if spawn_state.spawn_mask(row) == 0:
                    self.assertNotIn(guid, guids, (table, guid))  # hidden stays hidden
                    continue
                if table == "creature" and spawn_state.spawn_entry(row) in NORMAL_ONLY:
                    self.assertNotIn(guid, guids, (table, guid))  # a quest giver: normal only
                    self.assertFalse(spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT, guid)
                    continue
                # set by these blocks or carrying the bit already (the hand spawns of the boss WPs' revs)
                self.assertTrue(guid in guids or spawn_state.spawn_mask(row) & dungeon_heroic.HEROIC_SPAWN_BIT,
                                (table, guid))
        self.assertTrue(self.out_live_spawns["creature"], "no live creature spawn of map 43: the replay is empty")
        hidden = {g for g, r in self.out_live_spawns["creature"].items() if spawn_state.spawn_mask(r) == 0}
        self.assertEqual(hidden, {SHAMBLER_GUID})
        self.assertIn("1 hidden (spawnMask 0) spawn(s) left hidden", "\n".join(self.out.notes))

    def test_the_patch_z_rows_merge_beside_the_stock_rows(self):
        md_path = state.BASE_DBC_DIR / dbcfmt.MAPDIFFICULTY.dbc_filename
        base = dbcfile.read_dbc(md_path, dbcfmt.MAPDIFFICULTY)
        merged = {r["ID"]: r for r in base}
        merged.update(dungeon_checks.map_difficulty_client_rows(self.dsl["map_difficulties"]))
        packed = dbcfile.pack_client_dbc(dbcfmt.MAPDIFFICULTY, list(merged.values()), base)
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.MAPDIFFICULTY.dbc_filename
            path.write_bytes(packed)
            back = dbcfile.read_dbc(path, dbcfmt.MAPDIFFICULTY)
        by_id = {r["ID"]: r for r in back}
        self.assertEqual((by_id[MAP_DIFFICULTY_ID]["MapID"], by_id[MAP_DIFFICULTY_ID]["Difficulty"],
                          by_id[MAP_DIFFICULTY_ID]["MaxPlayers"]), (MAP_ID, 1, 5))
        edited = {r["ID"] for r in self.dsl["map_difficulties"] if r["ID"] < 1000}
        self.assertEqual({k: v for k, v in by_id.items() if k < 1000 and k not in edited},
                         {r["ID"]: r for r in base if r["ID"] not in edited})
        order = [(r["MapID"], r["Difficulty"]) for r in back]
        self.assertEqual(order, sorted(order))
        self.assertEqual(sum(1 for r in back if r["MapID"] == MAP_ID and r["Difficulty"] == 1), 1)

        de_path = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        base_de = dbcfile.read_dbc(de_path, dbcfmt.DUNGEONENCOUNTER)
        merged_de = {r["ID"]: r for r in base_de}
        merged_de.update(dungeon_heroic.client_encounter_rows(self.dsl["dungeon_encounters"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.DUNGEONENCOUNTER.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.DUNGEONENCOUNTER, list(merged_de.values()), base_de))
            back_de = dbcfile.read_dbc(path, dbcfmt.DUNGEONENCOUNTER)
        self.assertEqual(len(back_de), len(base_de) + 8)
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 1),
                         list(HEROIC_ENCOUNTER_IDS))
        normal = {r["ID"]: r for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 0}
        self.assertEqual(sorted(normal), sorted(ENCOUNTERS))
        self.assertEqual({i: normal[i]["Bit"] for i in normal}, {i: ENCOUNTERS[i][2] for i in ENCOUNTERS})

    # --- the Finder -------------------------------------------------------------------------------------------

    def _rows(self):
        return {r["ID"]: r for r in self.dsl["lfg_dungeons"]}

    def _stock(self):
        return {r["ID"]: r for r in dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename,
                                                     dbcfmt.LFGDUNGEONS)}

    def test_the_two_heroic_entries(self):
        rows, stock = self._rows(), self._stock()
        # 332 is a new normal row (FD-WC): its heroic copy reads that row, so it is compared with it
        for heroic_id, (normal_id, _end) in FINDER.items():
            with self.subTest(entry=heroic_id):
                row = rows[heroic_id]
                normal = rows.get(normal_id) or stock[normal_id]
                self.assertEqual(row["Name_Lang_enUS"], normal["Name_Lang_enUS"])
                self.assertEqual((row["TypeID"], row["Difficulty"], row["Group_Id"], row["MapID"], row["Flags"]),
                                 (5, 1, 12, MAP_ID, 3))
                self.assertEqual((row["MinLevel"], row["MaxLevel"]), (60, 62))
                self.assertEqual(row["TextureFilename"], normal["TextureFilename"])
                self.assertEqual(int(row["Faction"]), int(normal["Faction"]))
                self.assertEqual(int(row["Faction"]), -1)  # both factions, as the stock row
        self.assertEqual(rows[333]["Name_Lang_enUS"], "Wailing Caverns")
        self.assertEqual(rows[334]["Name_Lang_enUS"], "Wailing Caverns - The Winding Chasm")
        # no stock row is rewritten (entry 1 only changes its credit link); the new normal row is FD-WC's 332
        self.assertNotIn(1, rows, "the stock normal Finder row 1 of map 43 was rewritten")

    def test_the_heroic_entries_copy_the_normal_entries_start_points(self):
        templates = {int(r["dungeonId"]): r for r in self.dsl["lfg_dungeon_templates"]}
        own = ("id", "dungeonId", "name", lfg_dungeons.DERIVED)
        # entry 1 has no lfg_dungeon_template row (the Finder falls back to the areatrigger 228): 333 copies none;
        # 334 copies 332's declared start
        self.assertNotIn(1, self.lfg_inputs.positions)
        self.assertNotIn(333, templates)
        copy, normal = templates[334], templates[332]
        for column in spell_tables.LFG_DUNGEON_TEMPLATE_COLUMNS:
            if column not in own:
                self.assertEqual(copy[column], normal[column], column)
        self.assertEqual((normal["position_x"], normal["position_y"], normal["position_z"], normal["orientation"]),
                         (-118.1, -73.1, -68.1, 4.94))

    def test_the_client_lfg_file_gains_the_new_rows_and_random_classic_heroic_draws_them(self):
        base = dbcfile.read_dbc(state.BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename, dbcfmt.LFGDUNGEONS)
        merged = {r["ID"]: r for r in base}
        merged.update(lfg_dungeons.client_dungeon_rows(self.dsl["lfg_dungeons"]))
        new = set(merged) - {r["ID"] for r in base}
        self.assertTrue(set(FINDER) <= new)
        pool = {i for i, r in merged.items() if r["Group_Id"] == 12 and r["TypeID"] == 5}
        self.assertTrue(set(FINDER) <= pool)


if __name__ == "__main__":
    unittest.main()
