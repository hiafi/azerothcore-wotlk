"""
Zul'Gurub build WP-D3H, Mar'li's hard mode (Two bodies, Into the nest): source/npcs/zul_gurub/marli_hard_mode.py (the
Avatar of Shadra 301427, the Nest Egg 301428 and the spells 215670-215673), the D3H rev (her lines 10 and 11, the
Avatar's line) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/MarliHardModeLogic.h and
marli_hard_mode.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_marli_hard_mode.py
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

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "marli_hard_mode.py"
D3_FILE = PACKAGE / "marli.py"
VISUALS_FILE = PACKAGE / "_visuals.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "MarliHardModeLogic.h"
SCRIPT = MDB / "marli_hard_mode.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_1796347422317126682.sql"

FIRST = 215670
SLICE = range(215670, 215700)
NAMES = ("SPELL_KINSHIP", "SPELL_MEND", "SPELL_INTO_THE_NEST", "SPELL_NESTING")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
UNITS = {"NPC_AVATAR_OF_SHADRA": (301427, "npc_marli_avatar_rework"),
         "NPC_NEST_EGG": (301428, "npc_marli_nest_egg_rework")}
MARLI = 14510

EFFECT_DUMMY, EFFECT_APPLY_AURA = 3, 6
AURA_DUMMY, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 79
SCHOOL_SHADOW, SCHOOL_NATURE = 32, 8
NO_IMMUNITIES = 0x20000000


def _literals(path: Path) -> SimpleNamespace:
    """A module's top-level literal constants."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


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
    die = int(effect.get("die_sides", 1))
    return int(effect["base_points"]) + (1 if die >= 1 else (-1 if die <= -1 else 0))


hm = _literals(DT_FILE)
vis = _literals(VISUALS_FILE)


class MarliHardModeTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// S0's frame name.")]
        cls.d3 = D3_FILE.read_text(encoding="utf-8")

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d3h_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_the_creatures_and_their_scripts(self):
        for name, (entry, script) in UNITS.items():
            with self.subTest(unit=name):
                self.assertRegex(self.logic, rf"{name}\s*=\s*{entry},")
                self.assertIn(entry, self.creatures)
                self.assertEqual(self.creatures[entry]["ScriptName"], script)
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.script)
                self.assertIn(entry, self.models)
                # the top of Mar'li's range, the part D3 left for D3H
                self.assertTrue(301427 <= entry <= 301434)
        self.assertEqual((hm.AVATAR_OF_SHADRA, hm.NEST_EGG), tuple(e for e, _ in UNITS.values()))
        self.assertEqual(id_blocks.out_of_reservation(
            "zul_gurub", {"creature": [e for e, _ in UNITS.values()]}), [])
        self.assertIn("RegisterSpellScript(spell_zg_marli_mend);", self.script)
        self.assertIn((IDS["SPELL_MEND"], "spell_zg_marli_mend"), self.scripts)
        self.assertIn("RegisterMarliHardMode(", self.script)

    # --- the Avatar and the egg ---------------------------------------------------------------------------------------

    def test_the_avatar_fights_as_she_does(self):
        a = self.creatures[hm.AVATAR_OF_SHADRA]
        self.assertEqual((a["minlevel"], a["maxlevel"], a["rank"]), (63, 63, 3))
        self.assertEqual(a["DamageModifier"], 14.05)
        self.assertEqual(a["CreatureImmunitiesId"], -273)
        self.assertEqual(a["lootid"], 0)
        # no instance bind (her kill binds), no XP
        self.assertEqual(int(a["flags_extra"]) & 1, 0)
        self.assertEqual(int(a["flags_extra"]) & 0x40, 0x40)
        self.assertEqual(a["faction"], 28)
        self.assertEqual(self.models[hm.AVATAR_OF_SHADRA]["CreatureDisplayID"], vis.DISPLAY_AVATAR)
        # x3 in all: the display row is x2 (V AVATAR_OBJECT_SCALE = AVATAR_TOTAL_SCALE / 2)
        self.assertEqual(self.models[hm.AVATAR_OF_SHADRA]["DisplayScale"], vis.AVATAR_TOTAL_SCALE / 2.0)
        self.assertEqual(vis.DISPLAY_AVATAR, 15226)

    def test_the_egg_is_an_unselectable_stalker(self):
        e = self.creatures[hm.NEST_EGG]
        self.assertEqual(int(e["unit_flags"]) & 0x02000002, 0x02000002)
        self.assertEqual(e["DamageModifier"], 0.0)
        self.assertEqual(self.models[hm.NEST_EGG]["CreatureDisplayID"], vis.DISPLAY_INVISIBLE_STALKER)

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_kinship(self):
        k = self.spells[IDS["SPELL_KINSHIP"]]
        self.assertEqual(k["effect1"]["type"], EFFECT_APPLY_AURA)
        self.assertEqual(k["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(k["effect1"]), int(self._tune("kKinshipDamagePct")))
        self.assertEqual(hm.KINSHIP_DAMAGE_PCT, int(self._tune("kKinshipDamagePct")))
        self.assertEqual(int(k["dispel"]), 0)
        self.assertTrue(int(k["attributes"]) & NO_IMMUNITIES)

    def test_mend_is_a_kickable_shadow_cast(self):
        m = self.spells[IDS["SPELL_MEND"]]
        self.assertEqual(int(m["cast_time_ms"]), int(self._tune("kMendCastMs")))
        self.assertEqual(hm.MEND_CAST_MS, int(self._tune("kMendCastMs")))
        self.assertEqual(int(m["raw_overrides"]["InterruptFlags"]), 15)
        self.assertEqual(int(m["raw_overrides"]["PreventionType"]), 1)
        self.assertEqual(m["effect1"]["type"], EFFECT_DUMMY)
        # rule 20: Shadow, as Drain Life: none of her must-land casts (Nature) shares it
        self.assertEqual(int(m["school"]), SCHOOL_SHADOW)
        self.assertIn("SPELL_MEND, 4", self.script)
        # 3% of the bar
        self.assertEqual(self._tune("kMendBasisPoints"), "300")

    def test_the_markers(self):
        haul = self.spells[IDS["SPELL_INTO_THE_NEST"]]
        self.assertEqual(haul["effect1"]["type"], EFFECT_DUMMY)
        self.assertEqual(int(haul["raw_overrides"]["SpellVisualID_1"]), vis.ML_WEB_PULL)
        nest = self.spells[IDS["SPELL_NESTING"]]
        self.assertEqual(nest["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(int(self.spells[IDS["SPELL_MEND"]]["raw_overrides"]["SpellVisualID_1"]), vis.VX_RENEW)

    def test_every_spell_has_a_range(self):
        # mem dbc-null-range: a row with no range gets near zero range and triggered casts fail silently
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertIsNotNone(spell.get("range_yards"))

    # --- the C++ and D3 -----------------------------------------------------------------------------------------------

    def test_the_hard_mode_numbers(self):
        self.assertEqual(self._tune("kHealthPerPlayer"), "335000")
        self.assertEqual(self._tune("kHardEnrageMs"), "480000")
        self.assertEqual(self._tune("kKinshipYd"), "20.f")
        self.assertEqual(self._tune("kNestAtPct"), "40.f")
        self.assertEqual(self._tune("kRingRadiusYd"), "20.f")
        self.assertEqual(self._tune("kEggSpacingYd"), "4.f")
        self.assertEqual(self._tune("kLooseEggPerK"), "2")
        self.assertEqual(self._tune("kEggTouchYd"), "3.f")
        self.assertEqual(self._tune("kEggTouchMs"), "3000")
        self.assertEqual(self._tune("kShockHatchYd"), "5.f")
        self.assertEqual(self._tune("kNestShockPerK"), "5")
        # section 7 #20 A: the nest point
        self.assertEqual((self._tune("kNestX"), self._tune("kNestY")), ("-12304.8f", "-1662.8f"))

    def test_d3s_rows_are_used_not_copied(self):
        # D3H declares no copy of D3's Poison Shock, Corrosive Poison or the mother's Feed: it casts D3's rows
        for name in ("SPELL_POISON_SHOCK", "SPELL_CORROSIVE_POISON", "SPELL_MOTHER_FEED", "SPELL_MOTHER_FEED_HEAL",
                     "SPELL_BROOD_WAKES"):
            self.assertIn(f"ML::{name}", self.script, name)
        self.assertIn("mother_feed_215622", self.d3)

    # --- the rev ------------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        self.assertRegex(self.sql, r"\(14510, 10, 0, '%s tears in two\. The Avatar of Shadra walks out of her!', 41, "
                                   r"0, 100, 0, 0, 0, 0, 3,")
        self.assertRegex(self.sql, r"\(14510, 11, 0, 'Come\. See where my children sleep\.', 14, 0, 100, 0, 0, 0, 0, "
                                   r"3,")
        self.assertRegex(self.sql, r"\(301427, 0, 0, '%s turns to feed on \$n!', 41, 0, 100, 0, 0, 0, 0, 3,")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 14510 AND `GroupID` BETWEEN 10 AND 12;",
                      self.sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 301427;", self.sql)
        self.assertRegex(self.logic, r"EMOTE_TWO_BODIES\s*= ZgMarli::kFirstHardModeText,")
        self.assertRegex(self.logic, r"AVATAR_EMOTE_FEEDS = 0;")
        self.assertNotIn("flags_extra", self.sql)


if __name__ == "__main__":
    unittest.main()
