"""
Molten Core build T2, trash kit B: source/npcs/molten_core/trash_b.py and
data/sql/updates/pending_db_world/rev_trash_b_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/TrashKitsBLogic.h, TrashKitsB.cpp).

Reads files only, so it passes before and after a write run. The slices are lib/test_mcore_npcs.py's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_trash_b.py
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
FILE = PACKAGE / "trash_b.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_trash_b_molten_core.sql"
SPELLS = range(225960, 226040)
FIRE, PHYSICAL = 4, 1
PERIODIC = "spell_dungeon_refflat_periodic"

# stock kind -> its script
KINDS = {
    12101: "npc_mcore_lava_surger", 11659: "npc_mcore_molten_destroyer", 11666: "npc_mcore_firewalker",
    11667: "npc_mcore_flameguard", 12076: "npc_mcore_lava_elemental", 12100: "npc_mcore_lava_reaver",
}
# the kinds whose stock SmartAI rows the rev retires (12076 and 12100 had none)
RETIRED = (11659, 11666, 11667, 12101)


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


class TrashBDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.dt = constants()
        cls.header = (MDB / "TrashKitsBLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "TrashKitsB.cpp").read_text(encoding="utf-8")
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
        self.assertIn("Molten Core build T2:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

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

    def test_no_creature_of_its_own(self):
        self.assertEqual([r for r in self.reg.creature_templates if 302395 <= int(r["entry"]) <= 302404], [])

    # --- the numbers of both sides

    def test_the_times(self):
        for spell, field, name in (
                ("SPELL_SURGE_MARK", "duration_ms", "kSurgeWarnMs"),
                ("SPELL_SURGE_BAR", "cast_time_ms", "kSurgeWarnMs"),
                ("SPELL_TREMOR_BAR", "cast_time_ms", "kTremorWarnMs"),
                ("SPELL_TREMOR_LOCK", "duration_ms", "kTremorLockMs"),
                ("SPELL_BLOSSOM_CHANNEL", "duration_ms", "kBlossomMs"),
                ("SPELL_CONE_BAR", "cast_time_ms", "kConeWarnMs"),
                ("SPELL_BARRAGE_BAR", "cast_time_ms", "kBarrageWarnMs"),
                ("SPELL_REAVE_BAR", "cast_time_ms", "kReaveWarnMs"),
                ("SPELL_MOLTEN_STRIKE", "duration_ms", "kStrikeMs")):
            with self.subTest(spell=spell):
                self.assertEqual(int(self._spell(spell)[field]), int(self._cpp(name)))

    def test_the_stacks_and_the_strike(self):
        strike = self._spell("SPELL_MOLTEN_STRIKE")
        self.assertEqual(int(strike["raw_overrides"]["CumulativeAura"]), int(self._cpp("kStrikeMaxStacks")))
        self.assertEqual(int(strike["effect1"]["base_points"]), int(self._cpp("kStrikeHundredths")))
        self.assertEqual(int(strike["effect1"]["apply_aura"]), 3)               # PERIODIC_DAMAGE
        self.assertEqual(self._scripts("SPELL_MOLTEN_STRIKE"), {PERIODIC})
        self.assertFalse(int(strike["raw_overrides"].get("AttributesEx3", 0)) & 0x80, "the stacks are the tank's")
        self.assertIn("d.tauntSwaps.emplace_back(NPC_LAVA_REAVER, uint32(SPELL_MOLTEN_STRIKE), "
                      "uint8(kStrikeSwapStacks));", self.cpp)
        self.assertLessEqual(int(self._cpp("kStrikeSwapStacks")), int(self._cpp("kStrikeMaxStacks")))

    def test_the_knock_is_a_throw_and_nothing_else(self):
        knock = self._spell("SPELL_SURGE_KNOCK")
        self.assertEqual(int(knock["effect1"]["type"]), 98)                     # KNOCK_BACK
        self.assertFalse(knock["effect2"])
        self.assertEqual((int(knock["effect1"]["base_points"]), int(knock["effect1"]["misc_value"])), (125, 75))
        self.assertEqual(self._scripts("SPELL_SURGE_KNOCK"), set())

    def test_the_silence_is_a_silence(self):
        lock = self._spell("SPELL_TREMOR_LOCK")
        self.assertEqual([int(lock[f"effect{i}"]["apply_aura"]) for i in (1, 2)], [4, 27])     # DUMMY, MOD_SILENCE
        self.assertEqual((int(lock["dispel"]), int(lock["mechanic"])), (0, 9))
        self.assertIn(".Rider(SPELL_TREMOR_LOCK)", self.cpp)

    def test_the_channel_is_a_channel_nobody_can_kick(self):
        raw = self._spell("SPELL_BLOSSOM_CHANNEL")["raw_overrides"]
        self.assertTrue(int(raw["AttributesEx"]) & 0x4, "IS_CHANNELED")
        self.assertTrue(int(raw["AttributesEx"]) & 0x400, "no threat")
        self.assertEqual((raw["InterruptFlags"], raw["ChannelInterruptFlags"], raw["PreventionType"]), (0, 0, 0))
        self.assertIn("me->CastSpell(target, SPELL_BLOSSOM_CHANNEL, false)", self.cpp)

    def test_the_percent_hits(self):
        """The tick takes its amount from the C++; the others are copies of the resolve spell, which sets theirs."""
        tick = self._spell("SPELL_BLOSSOM_TICK")
        self.assertEqual(int(tick["effect1"]["base_points"]), 0)
        self.assertEqual(self._scripts("SPELL_BLOSSOM_TICK"), set())
        self.assertIn("Hit(target, SPELL_BLOSSOM_TICK, BlossomPct(_tick));", self.cpp)
        for name in ("SPELL_SURGE_HIT", "SPELL_TREMOR_HIT", "SPELL_BLOSSOM_END", "SPELL_CONE_HIT",
                     "SPELL_BARRAGE_HIT", "SPELL_REAVE_HIT"):
            with self.subTest(name=name):
                self.assertEqual(self._scripts(name), {RESOLVE_SCRIPT})
                self.assertRegex(self.cpp, rf"(\.Spell\(|spellId = ){name}\b")

    def test_the_schools(self):
        for name, school in (("SPELL_BLOSSOM_END", FIRE), ("SPELL_CONE_HIT", FIRE), ("SPELL_BARRAGE_HIT", FIRE),
                             ("SPELL_BLOSSOM_TICK", FIRE), ("SPELL_MOLTEN_STRIKE", FIRE),
                             ("SPELL_SURGE_HIT", PHYSICAL), ("SPELL_TREMOR_HIT", PHYSICAL),
                             ("SPELL_REAVE_HIT", PHYSICAL)):
            with self.subTest(name=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
        self.assertIn("School(SPELL_SCHOOL_FIRE)", self.cpp)

    def test_no_threat_and_no_caster_modifiers(self):
        for name in self.dt:
            if name.startswith("SPELL_") and int((self._spell(name)["effect1"] or {}).get("type", 0)) == 2:
                raw = self._spell(name)["raw_overrides"]
                with self.subTest(name=name):
                    self.assertTrue(int(raw["AttributesEx"]) & 0x400)
                    self.assertTrue(int(raw["AttributesEx3"]) & 0x20000000)

    def test_the_bars_cannot_be_kicked(self):
        for name in ("SPELL_SURGE_BAR", "SPELL_TREMOR_BAR", "SPELL_CONE_BAR", "SPELL_BARRAGE_BAR",
                     "SPELL_REAVE_BAR"):
            with self.subTest(name=name):
                raw = self._spell(name)["raw_overrides"]
                self.assertEqual((raw["InterruptFlags"], raw["PreventionType"]), (0, 0))

    def test_every_spell_reaches(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                far = any(row[f"effect{i}"] and int(row[f"effect{i}"]["implicit_target_a"]) == 25 for i in (1, 2, 3))
                if far:
                    self.assertGreaterEqual(float(row["range_yards"]), 100.0)
                self.assertNotRegex(row["raw_overrides"]["AuraDescription_Lang_enUS"], r"[0-9$]")

    def test_the_reave_is_fifty_and_sixty(self):
        self.assertEqual((self._cpp("kReavePct"), self._cpp("kReavePctHeroic")), (50.0, 60.0))
        self.assertIn("ReavePct(Heroic())", self.cpp)

    def test_the_kit_only_takes_who_fights(self):
        """The picks and the Surge pass over a player out of the fight, in the air or behind a wall (Q-3, m-1, m-2)."""
        self.assertNotIn("DungeonKit::PickRule rule;", self.cpp)
        self.assertEqual(self.cpp.count("PickRule rule = FightRule("), 3)
        self.assertIn("spec.lane.rayYd = kSurgeMaxYd + kSurgeOverrunYd;", self.cpp)
        for test in ("!player->IsInCombat()", "MoltenCoreKit::IsThrown(player)", "!me->IsWithinLOSInMap(player)"):
            self.assertIn(test, self.cpp)

    def test_a_blossom_cut_short_ends(self):
        self.assertIn("if (BlossomCutShort(", self.cpp)

    # --- the rev

    def test_the_rev(self):
        text = re.sub(r"^--.*$", "", SQL.read_text(encoding="utf-8"), flags=re.M)
        statements = [" ".join(s.split()) for s in text.split(";") if s.strip()]
        self.assertEqual(statements, [
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN "
            f"({', '.join(str(e) for e in RETIRED)})"])
        self.assertNotRegex(text, r"spawnMask|`creature`|creature_formations|waypoint|linked_respawn|creature_text")
        for entry in RETIRED:
            self.assertIn(KINDS[entry], self.cpp)


if __name__ == "__main__":
    unittest.main()
