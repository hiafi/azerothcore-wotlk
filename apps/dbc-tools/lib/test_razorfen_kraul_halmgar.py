"""
Razorfen Kraul build WP-D5, Earthcaller Halmgar (the 30% rare): source/npcs/razorfen_kraul/earthcaller_halmgar.py
against its C++ (modules/mod-dungeon-bosses src/RazorfenKraul/HalmgarLogic.h, boss_earthcaller_halmgar_rework.cpp).

Checks:
  - the twelve spells sit in Halmgar's slice (220650-220669 of the reservation) at the header's offsets, and the two
    creatures 301889 and 301890 are in the creature slice; no stock spell (Lightning Bolt 9532, Earthbind Totem 2484,
    Summon Earth Rumbler 8270) is declared;
  - the bars are the header's lengths (the bolt 3 s; the slam 3 s, heroic 4 s and then 2 s), not interruptible
    (InterruptFlags 0, PreventionType 0), Nature for the bolt, and carry WP-V's looks;
  - the two hits are resolve copies (Nature bolt, Physical slam); the two slows are snares of -50% and -70% for the
    header's rider length, Dispel none, number-free text (rule 99);
  - the looks are instant DUMMY self visuals with V's ids;
  - his binding (the S0 stub's one creature_template_columns call, unchanged) and the two adds' rows: the header's
    health on the level 27 warrior base 800, the script names the C++ registers, the elemental and totem types, the
    boss immunity set on the Rumbler, no loot and no XP, the stock displays;
  - F-1d (R-1-B n2): the hand rev rev_earthcaller_halmgar_razorfen_kraul.sql takes his spawn's wander off (one UPDATE
    by guid and id, no INSERT, no move).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_halmgar.py
"""

from __future__ import annotations

import math
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
LOGIC = MODULE_DIR / "HalmgarLogic.h"
HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SCRIPT = MODULE_DIR / "boss_earthcaller_halmgar_rework.cpp"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_earthcaller_halmgar_razorfen_kraul.sql"

SLICE = range(220650, 220670)
(BOLT, BOLT_HIT, TOTEM_LAND, SLOW, SLOW_HEROIC, WINDUP, WINDUP_HEROIC, WINDUP_SECOND, SLAM_HIT, SUMMON, SLAM_LOOK,
 SLOW_LOOK) = range(220650, 220662)
HALMGAR = 4842
RUMBLER = 301889
TOTEM = 301890
BASE_HP_WARRIOR_27 = 800
IMMUNITY = 1977
RESOLVE = "spell_boss_mechanics_resolve"
SCHOOL_PHYSICAL, SCHOOL_NATURE = 1, 8       # the spell's school mask
MECHANIC_SNARE = 11
AURA_MOD_DECREASE_SPEED = 33
EFFECT_DUMMY = 3


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the bosses build in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "earthcaller_halmgar.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        t = id_blocks
        return registry.load_class_package(
            package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _logic() -> str:
    return LOGIC.read_text(encoding="utf-8")


def _tune(name: str) -> int:
    """`inline constexpr std::uint32_t kName = 123;` or the `NH<...> kName{ normal, heroic };` first number."""
    match = re.search(rf"\b{name}\s*=\s*(\d+);", _logic())
    assert match, name
    return int(match.group(1))


def _nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*([\d.]+)f?,\s*([\d.]+)f?\s*\}};", _logic())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class HalmgarDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == HALMGAR]
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(m["CreatureID"]): m for m in reg.creature_template_models if int(m["Idx"]) == 0}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8") if SCRIPT.exists() else ""

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BOLT, SLOW_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine, "creature": [RUMBLER, TOTEM]}),
                         [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        self.assertEqual({BOLT + n for n in header_ids}, set(mine))
        self.assertEqual(_tune("kSpellsUsed"), len(mine))
        self.assertIn("IdSlice constexpr kSpellsHalmgar{ 220650, 220669 };", HEADER.read_text(encoding="utf-8"))
        header = HEADER.read_text(encoding="utf-8")
        self.assertIn("NPC_STONE_RUMBLER           = 301889", header)
        self.assertIn("NPC_EARTHBIND_TOTEM         = 301890", header)
        # Stock Lightning Bolt 9532, Earthbind Totem 2484 and Summon Earth Rumbler 8270 are donors, never declared.
        for stock in (9532, 2484, 8270, 2630):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_the_names_the_header_pins(self):
        names = {name: int(n) for name, n in re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _logic())}
        want = {"SPELL_LIGHTNING_BOLT": BOLT, "SPELL_LIGHTNING_BOLT_HIT": BOLT_HIT, "SPELL_TOTEM_LAND": TOTEM_LAND,
                "SPELL_SLOW": SLOW, "SPELL_SLOW_HEROIC": SLOW_HEROIC, "SPELL_SLAM_WINDUP": WINDUP,
                "SPELL_SLAM_WINDUP_HEROIC": WINDUP_HEROIC, "SPELL_SLAM_WINDUP_SECOND": WINDUP_SECOND,
                "SPELL_GROUND_SLAM_HIT": SLAM_HIT, "SPELL_SUMMON_RUMBLER": SUMMON, "SPELL_SLAM_LOOK": SLAM_LOOK,
                "SPELL_SLOW_LOOK": SLOW_LOOK}
        self.assertEqual({k: BOLT + v for k, v in names.items()}, want)

    def test_the_bars(self):
        bolt = self.spells[BOLT]
        self.assertEqual(bolt["cast_time_ms"], _tune("kBoltCastMs"))
        self.assertEqual(int(bolt["school"]), SCHOOL_NATURE)
        self.assertEqual(_raw(bolt, "SpellVisualID_1"), 173)               # stock Lightning Bolt's look
        windup_n, windup_h = _nh("kWindupMs")
        for sid, ms in ((WINDUP, windup_n), (WINDUP_HEROIC, windup_h), (WINDUP_SECOND, _tune("kSlamApartMs"))):
            with self.subTest(spell=sid):
                bar = self.spells[sid]
                self.assertEqual(bar["cast_time_ms"], ms)
                self.assertGreaterEqual(bar["cast_time_ms"], 1500)          # rule 81: the 1.5 s floor
                self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual("HA_TREMOR"))
        self.assertEqual((windup_n, windup_h), (3000.0, 4000.0))            # s7 #21 A
        for sid in (BOLT, WINDUP, WINDUP_HEROIC, WINDUP_SECOND):
            with self.subTest(spell=sid):                                   # they must land: no kick, no silence
                self.assertEqual(_raw(self.spells[sid], "InterruptFlags"), 0)
                self.assertEqual(_raw(self.spells[sid], "PreventionType"), 0)

    def test_the_hits_are_resolve_copies(self):
        for sid, school in ((BOLT_HIT, SCHOOL_NATURE), (SLAM_HIT, SCHOOL_PHYSICAL)):
            with self.subTest(spell=sid):
                self.assertIn((sid, RESOLVE), self.scripts)
                self.assertEqual(int(self.spells[sid]["school"]), school)
                self.assertEqual(self.spells[sid]["effect1"]["base_points"], 0)   # the registry's number, not ours

    def test_the_slows(self):
        pct_n, pct_h = _nh("kSlowPct")
        rider_ms = _tune("kSlowRiderMs")
        for sid, pct in ((SLOW, pct_n), (SLOW_HEROIC, pct_h)):
            with self.subTest(spell=sid):
                slow = self.spells[sid]
                effect = slow["effect1"]
                self.assertEqual(int(effect["apply_aura"]), AURA_MOD_DECREASE_SPEED)
                self.assertEqual(int(effect["base_points"]), -(int(pct) + 1))   # BasePoints + DieSides 1
                self.assertEqual(int(slow["mechanic"]), MECHANIC_SNARE)
                self.assertEqual(int(slow["dispel"]), 0)                        # designer question 6
                self.assertEqual(int(slow["duration_ms"]), rider_ms)
                for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                    text = (slow.get("raw_overrides") or {}).get(column, "")
                    self.assertTrue(text)
                    self.assertIsNone(re.search(r"[0-9$]", text), text)         # rule 99: number-free
        self.assertEqual((pct_n, pct_h), (50.0, 70.0))
        self.assertGreaterEqual(rider_ms, 2 * _tune("kSlowTickMs"))

    def test_looks(self):
        for sid, name in ((TOTEM_LAND, "HA_TOTEM_LAND"), (SLAM_LOOK, "HA_SLAM"), (SLOW_LOOK, "HA_SLOW"),
                          (SUMMON, "HA_RESUMMON")):
            with self.subTest(spell=sid):
                self.assertEqual(_raw(self.spells[sid], "SpellVisualID_1"), _visual(name))
                self.assertEqual(self.spells[sid]["effect1"]["type"], EFFECT_DUMMY)   # an instant DUMMY, no handler
                self.assertEqual(self.spells[sid]["cast_time_ms"], 0)

    def test_the_binding(self):
        self.assertEqual(len(self.edits), 1)                                    # one call per entry (S0's)
        cols = self.edits[0]
        self.assertEqual(cols["ScriptName"], "boss_earthcaller_halmgar_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), IMMUNITY)
        self.assertNotIn("DamageModifier", cols)                                # the stock 7.5
        self.assertNotIn("faction", cols)
        if self.cpp:
            self.assertIn("RegisterDungeonReworkCreatureAI(boss_earthcaller_halmgar_rework", self.cpp)

    def test_the_adds(self):
        header = HEADER.read_text(encoding="utf-8")
        rumbler_h = re.search(r"kStoneRumbler\{ (\d+), (\d+) \}", header)
        totem_h = re.search(r"kEarthbindTotem\{ (\d+), (\d+) \}", header)
        self.assertIsNotNone(rumbler_h)
        self.assertIsNotNone(totem_h)
        for entry, name, script, creature_type, want in (
                (RUMBLER, "Stone Rumbler", "npc_rfk_stone_rumbler_rework", 4, int(rumbler_h.group(1))),
                (TOTEM, "Earthbind Totem", "npc_rfk_earthbind_totem_rework", 11, int(totem_h.group(1)))):
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (27, 27))
                self.assertEqual(int(row["unit_class"]), 1)
                self.assertEqual(int(row["faction"]), 152)
                self.assertEqual(int(row["type"]), creature_type)
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                built = math.ceil(BASE_HP_WARRIOR_27 * float(row["HealthModifier"]))
                self.assertLessEqual(abs(built - want), 5)
                self.assertEqual(int(row["lootid"]), 0)
                self.assertTrue(int(row["flags_extra"]) & 0x40)                 # no XP
                self.assertTrue(int(row["flags_extra"]) & 0x02000000)           # never assists
                self.assertTrue(int(row["flags_extra"]) & 0x04000000)
                self.assertEqual(int(row["MovementType"]), 0)
                if self.cpp:
                    self.assertIn(f"RegisterDungeonReworkCreatureAI({script}", self.cpp)
        self.assertEqual(int(self.rows[RUMBLER]["CreatureImmunitiesId"]), IMMUNITY)
        self.assertGreater(float(self.rows[RUMBLER]["DamageModifier"]), 1.0)    # the stock 4528 is 1.0 at 21-23
        self.assertEqual(float(self.rows[TOTEM]["DamageModifier"]), 0.0)        # a totem never swings
        # The heroic copy is WP-H's: when the lock or the prediction names it, the row points at it.
        for entry in (RUMBLER, TOTEM):
            self.assertIn("difficulty_entry_1", self.rows[entry])

    def test_the_rev_stops_his_wander(self):
        sql = REV.read_text(encoding="utf-8")
        statements = [line for line in sql.splitlines() if line and not line.startswith("--")]
        self.assertEqual(statements, ["UPDATE `creature` SET `wander_distance` = 0, `MovementType` = 0 "
                                      "WHERE `id` = 4842 AND `guid` = 1975863;"])
        self.assertNotIn("INSERT", sql)
        self.assertTrue(sql.endswith("\n") and "\t" not in sql)
        self.assertTrue(all(len(line) <= 120 for line in sql.splitlines()))

    def test_the_displays(self):
        self.assertEqual(_visual("DISPLAY_RUMBLER"), 9589)
        self.assertEqual(_visual("DISPLAY_TOTEM"), 4588)
        self.assertEqual(int(self.models[RUMBLER]["CreatureDisplayID"]), 9589)
        self.assertEqual(int(self.models[TOTEM]["CreatureDisplayID"]), 4588)


if __name__ == "__main__":
    unittest.main()
