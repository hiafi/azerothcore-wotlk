"""
Molten Core build WP-S0, the data skeleton: source/npcs/molten_core/ (the build's files; the gear's hydraxis_vendor.py
is not checked here), source/world/dungeons/molten_core.py and the S0 SQL rev against the skeleton's C++
(modules/mod-dungeon-bosses src/MoltenCore/).

Checks:
  - _common.py's slices equal MoltenCoreRework.h's and stay inside the `molten_core` reservation;
  - every id a declaration file mints lies in that file's own slices;
  - the ten boss ScriptNames of _common.py are registered by a boss file, each entry the header's; a boss WP's binding
    uses that name with SmartAI off, never names flags_extra without INSTANCE_BIND, and binds nothing unregistered;
  - the rev: the seven runes take the script and lose their lock, the brand chest is a script-filled group loot chest,
    the dead respawn conditions go, no spawn is inserted or deleted;
  - the world file lists the ten bosses as bosses;
  - the _common.py text helpers render the live creature_text columns, reach the raid and refuse a number in an aura
    text.

Reads the files only, so it passes before and after a write run, and as the boss WPs fill their files.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_npcs.py
"""

from __future__ import annotations

import importlib.util
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
HEADER = MODULE_DIR / "MoltenCoreRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "molten_core"
WORLD_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "molten_core.py"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_molten_core.sql"

INSTANCE_BIND = 0x1
RUNES = (176951, 176952, 176953, 176954, 176955, 176956, 176957)
BRAND_CHEST = 301650

# declaration file -> the suffix of the header's IdRange names (kSpells..., kCreatures..., kGameObjects...)
FILES = {
    "lucifron": "Lucifron", "magmadar": "Magmadar", "gehennas": "Gehennas", "garr": "Garr", "shazzrah": "Shazzrah",
    "geddon": "Geddon", "sulfuron": "Sulfuron", "golemagg": "Golemagg", "majordomo": "Majordomo",
    "ragnaros": "Ragnaros", "ragnaros_hard_mode": "HardMode", "trash_a": "TrashA", "trash_b": "TrashB",
}
# header entry name -> the boss's ScriptName
BOSSES = {
    "NPC_LUCIFRON": "boss_lucifron_rework", "NPC_MAGMADAR": "boss_magmadar_rework",
    "NPC_GEHENNAS": "boss_gehennas_rework", "NPC_GARR": "boss_garr_rework", "NPC_SHAZZRAH": "boss_shazzrah_rework",
    "NPC_BARON_GEDDON": "boss_baron_geddon_rework", "NPC_SULFURON_HARBINGER": "boss_sulfuron_rework",
    "NPC_GOLEMAGG": "boss_golemagg_rework", "NPC_MAJORDOMO_EXECUTUS": "boss_majordomo_rework",
    "NPC_RAGNAROS": "boss_ragnaros_rework",
}


def load_common():
    spec = importlib.util.spec_from_file_location("mcore_common", PACKAGE / "_common.py")
    common = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(common)
    return common


def load_package():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
        shapeshift_index={}, existing_creature_rows=t._AnyRows(),
        creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=t.spell_tables.dsl_live_data(
            {}, t.spell_tables.load_live_item_template_rows,
            lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
            lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
            lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
        ),
    )


def statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


def registered(macro: str) -> set[str]:
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(rf"^\s*{macro}\((\w+),", path.read_text(encoding="utf-8"), re.M))
    return names


class MoltenCoreSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = load_common()
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.reg = load_package()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.creature_scripts = registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = statements(S0_REV)

    def _range(self, name: str) -> tuple[int, int]:
        found = re.findall(rf"IdRange {name}\{{ (\d+), (\d+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0][0]), int(found[0][1])

    def _number(self, name: str) -> int:
        found = re.findall(rf"\b{name}\s*=\s*(\d+)[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    # --- ids

    def test_the_slices_are_the_headers(self):
        c = self.common
        self.assertEqual(set(c.SPELL_SLICES), set(FILES))
        self.assertEqual(set(c.CREATURE_RANGES), set(FILES))
        block = id_blocks.RESERVATIONS["molten_core"]
        for file, suffix in FILES.items():
            with self.subTest(file=file):
                self.assertTrue((PACKAGE / f"{file}.py").is_file())
                self.assertEqual(c.SPELL_SLICES[file], self._range(f"kSpells{suffix}"))
                self.assertEqual(c.CREATURE_RANGES[file], self._range(f"kCreatures{suffix}"))
                if file in c.GAMEOBJECT_RANGES:
                    self.assertEqual(c.GAMEOBJECT_RANGES[file], self._range(f"kGameObjects{suffix}"))
                else:
                    self.assertNotIn(f"kGameObjects{suffix}{{", self.header)
                for kind, table in (("spell", c.SPELL_SLICES), ("creature", c.CREATURE_RANGES),
                                    ("gameobject", c.GAMEOBJECT_RANGES)):
                    if file in table:
                        self.assertGreaterEqual(table[file][0], block[kind]["start"])
                        self.assertLessEqual(table[file][1], block[kind]["end"])

    def test_each_file_mints_in_its_own_slices(self):
        block = id_blocks.RESERVATIONS["molten_core"]
        for file in FILES:
            text = (PACKAGE / f"{file}.py").read_text(encoding="utf-8")
            code = re.sub(r'""".*?"""|#[^\n]*', "", text, flags=re.S)
            for kind, table in (("spell", self.common.SPELL_SLICES), ("creature", self.common.CREATURE_RANGES)):
                for name in re.findall(rf"\b(?:id|entry)=(\d{{6}})\b", code):
                    if block[kind]["start"] <= int(name) <= block[kind]["end"]:
                        with self.subTest(file=file, id=name):
                            self.assertTrue(table[file][0] <= int(name) <= table[file][1])

    # --- scripts

    def test_the_boss_scripts(self):
        self.assertEqual(self.common.SCRIPT_NAMES, {self._number(npc): script for npc, script in BOSSES.items()})
        self.assertLessEqual(set(BOSSES.values()), self.creature_scripts)

    def test_what_is_bound(self):
        for entry, row in self.edits.items():
            with self.subTest(entry=entry):
                script = row.get("ScriptName")
                if script:
                    self.assertIn(script, self.creature_scripts, "a bound name nothing registers")
                    self.assertEqual(row.get("AIName"), "")
                if entry in self.common.SCRIPT_NAMES:
                    self.assertIn(script, (None, self.common.SCRIPT_NAMES[entry]))
                    self.assertNotIn("HealthModifier", row, "the raid frame sets a boss's health")
                    if "flags_extra" in row:
                        self.assertTrue(int(row["flags_extra"]) & INSTANCE_BIND, "the lockout")

    def test_the_gear_never_imports_common(self):
        self.assertNotIn("_common", (PACKAGE / "hydraxis_vendor.py").read_text(encoding="utf-8"))

    # --- the rev

    def test_the_runes(self):
        self.assertEqual(self.go_scripts, {"go_mcore_rune"})
        self.assertIn('kRuneScriptName[] = "go_mcore_rune"', self.header)
        ids = ", ".join(str(e) for e in RUNES)
        self.assertIn("UPDATE `gameobject_template` SET `Data1` = 0, `ScriptName` = 'go_mcore_rune' WHERE `entry` IN "
                      f"({ids})", self.rev)
        self.assertEqual({self._number(f"GO_RUNE_{n}") for n in ("KRESS", "MOHN", "BLAZ", "MAZJ", "ZETH", "KORO",
                                                                "THERI")}, set(RUNES))

    def test_the_brand_chest(self):
        self.assertEqual(self._number("GO_BRAND_CHEST"), BRAND_CHEST)
        insert = [s for s in self.rev if s.startswith("INSERT INTO `gameobject_template` ")]
        self.assertEqual(len(insert), 1)
        columns = re.findall(r"`(\w+)`", insert[0].split(" VALUES ")[0])[1:]
        values = re.search(r" VALUES \((.*?)\) ON DUPLICATE", insert[0]).group(1).split(", ")
        self.assertEqual((len(columns), len(values)), (35, 35))
        row = dict(zip(columns, values))
        self.assertEqual((row["entry"], row["type"], row["displayId"]), (str(BRAND_CHEST), "3", "51"))
        # the kit's chest contract (DungeonKitLoot.h LootChest): lock 57, no loot id, consumable, group loot
        self.assertEqual((row["Data0"], row["Data1"], row["Data3"], row["Data15"]), ("57", "0", "1", "1"))
        self.assertTrue([s for s in self.rev if s.startswith("INSERT INTO `gameobject_template_addon`")
                         and s.endswith(f"VALUES ({BRAND_CHEST}, 0, 0, 0, 0, 0, 0, 0, 0)")])

    def test_what_the_rev_touches(self):
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 29 AND `SourceGroup` = 0 AND "
                      "`SourceEntry` IN (11671, 12099, 12101)", self.rev)
        tables = {re.match(r"(?:UPDATE|DELETE FROM|INSERT INTO) `(\w+)`", s).group(1) for s in self.rev}
        self.assertEqual(tables, {"gameobject_template", "gameobject_template_addon", "conditions"})
        self.assertNotIn("DELETE FROM `gameobject_template` ", " ".join(self.rev))

    # --- the world file, the text helpers

    def test_the_world_file(self):
        text = WORLD_FILE.read_text(encoding="utf-8")
        bosses = {int(e) for e in re.findall(r'^    creature\((\d+), "[^"]+", "boss"', text, re.M)}
        self.assertEqual(bosses, set(self.common.SCRIPT_NAMES))
        self.assertIn('409, "Molten Core"', text)

    def test_the_text_helpers(self):
        c = self.common
        sql = c.creature_text_sql(12057, [c.yell(3, "It's burning."), c.boss_emote(4, "%s calls $n!")], "Garr - x")
        delete, insert = [s for s in sql.split(";\n") if s]
        self.assertEqual(delete, "DELETE FROM `creature_text` WHERE `CreatureID` = 12057 AND `GroupID` IN (3, 4)")
        self.assertIn("(12057, 3, 0, 'It''s burning.', 14, 0, 100, 0, 0, 0, 0, 3, 'Garr - x')", insert)
        self.assertIn("(12057, 4, 0, '%s calls $n!', 41, 0, 100, 0, 0, 0, 0, 3, 'Garr - x')", insert)
        self.assertEqual(len(c.CREATURE_TEXT_COLUMNS), 13)
        with self.assertRaises(ValueError):
            c.creature_text_sql(1, [c.yell(1, "a"), c.yell(1, "b")], "x")
        with self.assertRaises(ValueError):
            c.yell(1, " a")
        with self.assertRaises(ValueError):
            c.aura_text("Burns for 5 seconds.")
        self.assertEqual(c.aura_text("Burning."), "Burning.")


if __name__ == "__main__":
    unittest.main()
