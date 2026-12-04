"""
Zul'Gurub build WP-D2H, High Priest Venoxis's hard mode (Serenity): source/npcs/zul_gurub/venoxis_hard_mode.py (the
spirit 301415, the spells 215570-215577), data/sql/updates/pending_db_world/rev_venoxis_hard_mode_zul_gurub.sql (his
two lines) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/VenoxisHardModeLogic.h and
venoxis_hard_mode.cpp), plus the looks against source/npcs/zul_gurub/_visuals.py.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_venoxis_hard_mode.py
"""

from __future__ import annotations

import ast
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "venoxis_hard_mode.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "VenoxisHardModeLogic.h"
D2_LOGIC = MDB / "VenoxisLogic.h"
SCRIPT = MDB / "venoxis_hard_mode.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_venoxis_hard_mode_zul_gurub.sql"

FIRST, COUNT = 215570, 8
SLICE = range(215570, 215600)
SPIRIT = 301415
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 79
SCHOOL_HOLY, SCHOOL_NATURE = 2, 8
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
REFFLAT = "spell_dungeon_refflat_damage"


def _dt_constants() -> SimpleNamespace:
    """venoxis_hard_mode.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


hm = _dt_constants()


def _load():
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


def _shown(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect["die_sides"])


class VenoxisHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.d2_logic = D2_LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(hm, name)]

    def _tune(self, name: str, text: str | None = None) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", text if text is not None else self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(hm, name), spell_id)
        self.assertIn("NPC_SPIRIT      = kCreatureRange.first + 5,", self.logic)
        self.assertEqual(hm.NPC_SPIRIT, SPIRIT)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [SPIRIT]}), [])

    # --- the spirit ---------------------------------------------------------------------------------------------------

    def test_the_spirit_cannot_be_attacked(self):
        row = self.creatures[SPIRIT]
        self.assertEqual(row["name"], "Spirit of Venoxis")
        self.assertEqual(int(row["faction"]), 35)
        self.assertTrue(int(row["unit_flags"]) & 0x2)              # not attackable
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)       # not selectable
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(self.models[SPIRIT]["CreatureDisplayID"], visuals.DISPLAY_SPIRIT_VENOXIS)
        self.assertIn("SummonCreature(NPC_SPIRIT", self.script)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_ACID_SPLASH_HIT": (hm.SPLASH_HUNDREDTHS, SCHOOL_NATURE, "kSplashPct"),
               "SPELL_BLESSING_HIT": (hm.BLESSING_HUNDREDTHS, SCHOOL_HOLY, "kBlessingPct")}
        for name, (hundredths, school, tune) in pct.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), hundredths)
                self.assertEqual(spell["school"], school)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), f"{hundredths // 100}.f")
        # Hard mode at least heroic: the Blessing hits as hard as the heroic Holy Nova.
        self.assertGreaterEqual(hm.BLESSING_HUNDREDTHS // 100, float(self._tune("kHeroicNovaPct", self.d2_logic)
                                                                     .rstrip("f").rstrip(".")))

    def test_the_bars_are_not_kickable(self):
        for name, cast_ms, tune in (("SPELL_MOLT", hm.MOLT_CAST_MS, "kMoltCastMs"),
                                    ("SPELL_ACID_SPLASH_BAR", hm.SPLASH_CAST_MS, "kSplashCastMs")):
            with self.subTest(spell=name):
                bar = self._spell(name)
                self.assertEqual(bar["cast_time_ms"], cast_ms)
                self.assertEqual(int(bar["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(self._tune(tune), str(cast_ms))
                self.assertIn(f"{name}, kBarCastFlags", self.script)
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)

    def test_wrath_of_hethiss_stacks_to_its_ceiling(self):
        wrath = self._spell("SPELL_WRATH_OF_HETHISS")
        self.assertEqual(wrath["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(wrath["effect1"]), hm.WRATH_PCT)
        self.assertEqual(wrath["effect1"]["misc_value"], 127)
        self.assertEqual(wrath["raw_overrides"]["CumulativeAura"], hm.WRATH_MAX_STACKS)
        self.assertEqual(wrath["dispel"], 0)
        self.assertEqual(self._tune("kWrathPctPerStack"), f"{hm.WRATH_PCT}.f")
        self.assertEqual(self._tune("kWrathMaxStacks"), str(hm.WRATH_MAX_STACKS))

    def test_the_mark_lasts_the_heads_up(self):
        mark = self._spell("SPELL_BLESSING_MARK")
        self.assertEqual(mark["duration_ms"], hm.BLESSING_MARK_MS)
        self.assertEqual(self._tune("kBlessingMarkMs"), str(hm.BLESSING_MARK_MS))
        self.assertEqual(mark["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(mark["dispel"], 0)

    def test_the_health_and_the_enrage(self):
        self.assertEqual(self._tune("kHealthPerPlayer"), "357000")
        self.assertGreaterEqual(357000, int(self._tune("kHeroicHealthPerPlayer", self.d2_logic)))
        self.assertEqual(self._tune("kEnrageMs"), "510000")
        self.assertIn("RegisterVenoxisHardMode(", self.script)
        self.assertIn("Tune::kHealthPerPlayer);", self.script)

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_MOLT": visuals.VX_MOLT, "SPELL_MOLT_BURST": visuals.VX_BURST,
                 "SPELL_ACID_SPLASH_BAR": visuals.VX_ACID_SPLASH, "SPELL_BLESSING_MARK": visuals.VX_BLESSING,
                 "SPELL_BLESSING_NOVA": visuals.VX_BLESSING_ALT}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)
        # The C++ display constants (Hethiss, the grown pool's disc).
        self.assertEqual(int(self._tune("kDisplayHethiss")), visuals.DISPLAY_HETHISS)
        self.assertEqual(float(self._tune("kHethissScale").rstrip("f")), visuals.HETHISS_SCALE)
        self.assertEqual(int(self._tune("kDisplayPoolDisc")), visuals.DISPLAY_ACID_POOL_DISC)
        self.assertEqual(float(self._tune("kDiscQuadRadiusYd").rstrip("f")), visuals.DISC_QUAD_RADIUS)
        for wrong in getattr(visuals, "WRONG_SPELL_VISUALS", ()):
            with self.subTest(wrong=wrong):
                self.assertNotIn(wrong, [s["raw_overrides"].get("SpellVisualID_1") for s in self.spells.values()])

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"TEXT_MOLT": 9, "TEXT_BLESSING": 10}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertRegex(self.logic, rf"\b{name}\s*= {group},")
                self.assertRegex(self.sql, rf"\(14507, {group}, 0, '[^']+', 41, 0, 100, 0, 0, 0, 0, 3,")
        self.assertIn("`GroupID` BETWEEN 9 AND 10", self.sql)
        self.assertIn("TEXT_HARD_ENRAGE    = 8,", self.d2_logic)    # D2's last group: D2H's follow it
        self.assertNotRegex(self.sql, r"`GroupID` (=|IN|BETWEEN) *\(?([1-8])\b")


if __name__ == "__main__":
    unittest.main()
