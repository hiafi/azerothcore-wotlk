"""
Molten Core build T1, trash kit A: source/npcs/molten_core/trash_a.py and
data/sql/updates/pending_db_world/rev_trash_a_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/TrashKitsALogic.h, TrashKitsA.cpp).

Reads files only, so it passes before and after a write run. The slices are lib/test_mcore_npcs.py's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_trash_a.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.dungeon_kit import RESOLVE_SCRIPT  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "molten_core"
FILE = PACKAGE / "trash_a.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_trash_a_molten_core.sql"
SPELLS = range(225880, 225960)
LAVA_SPAWN = 302385
FIRE, PHYSICAL, MAGIC = 4, 1, 1
HIT, PERIODIC = "spell_dungeon_refflat_damage", "spell_dungeon_refflat_periodic"

# stock kind -> its script
KINDS = {
    11658: "npc_mcore_molten_giant", 11665: "npc_mcore_lava_annihilator", 11668: "npc_mcore_firelord",
    11669: "npc_mcore_flame_imp", 11671: "npc_mcore_core_hound", 11673: "npc_mcore_ancient_core_hound",
}


def constants() -> dict:
    values = {}
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return values


def load():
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


class TrashADataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dt = constants()
        cls.header = (MDB / "TrashKitsALogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "TrashKitsA.cpp").read_text(encoding="utf-8")
        cls.reg = load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells if int(s["id"]) in SPELLS}
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}

    def _cpp(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*([\d.]+)f?[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _spell(self, name: str) -> dict:
        return self.spells[self.dt[name]]

    def _scripts(self, name: str) -> set[str]:
        return {str(row["ScriptName"]) for row in self.reg.spell_script_names
                if int(row["spell_id"]) == self.dt[name]}

    def test_the_file_names_its_owner(self):
        self.assertIn("Molten Core build T1:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_ids_are_the_headers(self):
        ids = {n: v for n, v in self.dt.items() if n.startswith("SPELL_")}
        header = {n: int(v) for n, v in re.findall(r"\b(SPELL_\w+)\s*=\s*(\d+),", self.header)}
        self.assertEqual(ids, header)
        self.assertEqual(set(ids.values()), set(self.spells))
        for name in ids:
            with self.subTest(name=name):
                self.assertRegex(self.cpp, rf"\b{name}\b", "declared and never used")

    def test_the_kinds_are_bound(self):
        for entry, script in KINDS.items():
            with self.subTest(entry=entry):
                row = self.edits[entry]
                self.assertEqual((row["ScriptName"], row["AIName"]), (script, ""))
                self.assertEqual(set(row) - {"entry", "id", "_update_columns"}, {"ScriptName", "AIName"})
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script}, kInstanceScriptName);", self.cpp)

    def test_the_lava_spawn(self):
        row = next(r for r in self.reg.creature_templates if int(r["entry"]) == LAVA_SPAWN)
        self.assertEqual(self.dt["NPC_LAVA_SPAWN"], int(self._cpp("NPC_LAVA_SPAWN")))
        self.assertEqual((row["ScriptName"], row["AIName"], row["lootid"]), ("npc_mcore_lava_spawn", "", 0))
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_mcore_lava_spawn, kInstanceScriptName);", self.cpp)

    # --- the numbers of both sides

    def test_the_times(self):
        for spell, field, name in (
                ("SPELL_FISTS_BAR", "cast_time_ms", "kFistsWarnMs"),
                ("SPELL_NOVA_BAR", "cast_time_ms", "kChorusCastMs"),
                ("SPELL_BREATH_BAR", "cast_time_ms", "kBreathWarnMs"),
                ("SPELL_PATH_MARK", "duration_ms", "kPathMs"),
                ("SPELL_KINDLING_MARK", "duration_ms", "kKindlingMarkMs")):
            with self.subTest(spell=spell):
                self.assertEqual(int(self._spell(spell)[field]), int(self._cpp(name)))

    def test_the_percent_hits(self):
        """A percent in the row is the kit script's; the others take theirs from the C++ and carry none."""
        for name, script in (("SPELL_KNOCK_AWAY", HIT), ("SPELL_FIREBALL", HIT), ("SPELL_BREATH_TANK", HIT),
                             ("SPELL_SOUL_BURN", PERIODIC), ("SPELL_SERRATED_BITE", PERIODIC)):
            with self.subTest(name=name):
                self.assertEqual(self._scripts(name), {script})
                self.assertGreater(int(self._spell(name)["effect1"]["base_points"]), 0)
                self.assertNotIn(f"Hit(p, {name}", self.cpp)
        for name in ("SPELL_FISTS_SHARE", "SPELL_NOVA_HIT", "SPELL_DETONATE_HIT"):
            with self.subTest(name=name):
                self.assertEqual(self._scripts(name), set())
                self.assertEqual(int(self._spell(name)["effect1"]["base_points"]), 0)
        for name in ("SPELL_PATH_BURN", "SPELL_KINDLING_BURN", "SPELL_BREATH_HIT"):
            with self.subTest(name=name):
                self.assertEqual(self._scripts(name), {RESOLVE_SCRIPT})
                self.assertRegex(self.cpp, rf"(burnSpell = |Spell\(){name}\b")

    def test_no_threat_and_no_caster_modifiers(self):
        for name in self.dt:
            if name.startswith("SPELL_") and int((self._spell(name)["effect1"] or {}).get("type", 0)) == 2:
                raw = self._spell(name)["raw_overrides"]
                with self.subTest(name=name):
                    self.assertTrue(int(raw["AttributesEx"]) & 0x400)
                    self.assertTrue(int(raw["AttributesEx3"]) & 0x20000000)

    def test_soul_burn_and_the_bite(self):
        burn, bite = self._spell("SPELL_SOUL_BURN"), self._spell("SPELL_SERRATED_BITE")
        self.assertEqual(int(burn["dispel"]), MAGIC)
        self.assertEqual([int(burn[f"effect{i}"]["apply_aura"]) for i in (1, 2, 3)], [3, 27, 79])
        self.assertEqual((int(burn["effect3"]["base_points"]), int(burn["effect3"]["misc_value"])), (-50, PHYSICAL))
        self.assertIn("d.dispels.emplace_back(SPELL_SOUL_BURN, 3, true);", self.cpp)
        self.assertEqual((int(bite["dispel"]), int(bite["raw_overrides"]["CumulativeAura"])), (0, 10))
        self.assertFalse(int(bite["raw_overrides"].get("AttributesEx3", 0)) & 0x80, "the pack shares one stack")

    def test_the_fireball_can_be_kicked_and_the_bars_cannot(self):
        ball = self._spell("SPELL_FIREBALL")
        self.assertEqual((int(ball["cast_time_ms"]), ball["raw_overrides"]["InterruptFlags"],
                          ball["raw_overrides"]["PreventionType"]), (2000, 15, 1))
        self.assertNotIn("CastingTimeIndex", ball["raw_overrides"])
        for name in ("SPELL_FISTS_BAR", "SPELL_NOVA_BAR", "SPELL_BREATH_BAR"):
            self.assertEqual(self._spell(name)["raw_overrides"]["InterruptFlags"], 0, name)

    def test_every_spell_reaches(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                far = any(row[f"effect{i}"] and int(row[f"effect{i}"]["implicit_target_a"]) == 25 for i in (1, 2, 3))
                if far:
                    self.assertGreaterEqual(float(row["range_yards"]), 100.0)
                self.assertNotRegex(row["raw_overrides"]["AuraDescription_Lang_enUS"], r"[0-9$]")

    def test_the_kit_only_takes_who_fights(self):
        """The picks, the chorus and the detonation pass over a player out of the fight (Q-3, m-1, m-3)."""
        self.assertNotIn("DungeonKit::PickRule rule;", self.cpp)
        self.assertEqual(self.cpp.count("PickRule rule = FightRule("), 4)
        self.assertIn("Fighters(kChorusYards)", self.cpp)
        self.assertIn("Fighters(kDetonateYards)", self.cpp)

    def test_a_raised_mob_drops_nothing(self):
        self.assertEqual(self.cpp.count("add->SetLootMode(0);"), 1)

    # --- the rev

    def test_the_rev(self):
        text = re.sub(r"^--.*$", "", SQL.read_text(encoding="utf-8"), flags=re.M)
        statements = [" ".join(s.split()) for s in text.split(";") if s.strip()]
        self.assertEqual(len(statements), 5)
        self.assertEqual({s.split("`")[1] for s in statements},
                         {"smart_scripts", "creature_template_addon", "creature_text"})
        insert = next(s for s in statements if s.startswith("INSERT"))
        self.assertTrue(any(s.startswith("DELETE FROM `creature_text`") for s in statements[:-1]))
        columns = re.findall(r"`(\w+)`", insert.split(" VALUES ")[0])[1:]
        values = ast.literal_eval(insert.split(" VALUES ")[1])
        self.assertEqual((len(columns), len(values)), (13, 13))
        self.assertEqual((values[0], values[1], values[4]), (LAVA_SPAWN, 0, 16))
        self.assertIn("EMOTE_SPLIT = 0;", self.cpp)
        self.assertNotRegex(text, r"spawnMask|`creature`|creature_formations|waypoint|linked_respawn")


if __name__ == "__main__":
    unittest.main()
