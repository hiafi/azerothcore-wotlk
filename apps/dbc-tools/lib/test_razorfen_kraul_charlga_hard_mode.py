"""
Razorfen Kraul build WP-D8H, Our New Allies (Charlga Razorflank's heroic hard mode):
source/npcs/razorfen_kraul/charlga_hard_mode.py and the trigger vial source/items/razorfen_kraul_x_hard_mode_trigger.py
against their C++ (modules/mod-dungeon-bosses src/RazorfenKraul/CharlgaHardModeLogic.h, charlga_hard_mode.cpp) and the
SQL rev (data/sql/updates/pending_db_world/rev_charlga_hard_mode_razorfen_kraul.sql).

Checks:
  - the spells sit in D8H's slice (220790-220807 of 220790-220849) and CharlgaHardModeLogic.h names the same ids at the
    same offsets and the same count; the units are 301894, 301895 and 301897 on every side, and 301896 is not
    declared (s7 #7 A: the crone is Charlga herself);
  - the units: level 60, faction 16, undead (the patch a kit helper), neither calling nor answering assistance, no loot,
    no XP; the header's health on the level 60 base; the Abomination's melee; their displays and scale; their AIs;
  - nothing is kickable; both bars must land and are the header's length (at least the 1.5 s floor);
  - the hits are resolve copies; Plague Bolt is a 10 s Disease ticking every second with the script's amount; Plagued
    Blood and Rot stack with the header's percents; the looks carry WP-V's CH_ ids;
  - the trigger vial's use spell: a DUMMY on any target (positive: it never pulls her), scripted by the vial's
    SpellScript;
  - the TRIGGER vial (70920) is a non-equippable use item, not the gear's hard mode trinket of the same name
    (76385-76388 in source/items/item_ids.lock under `rfk_hm_vial_of_tainted_blood`, gear HANDOFF risk 7); its
    source/items.csv row (when the shared row lands) and the rev's item_template row agree with TRIGGER_VIAL;
  - the rev: the item upsert, the conditions row on 4421 (DELETE then INSERT), the crone's creature_model_info row from
    _visuals.py, the texts rendered by _common.creature_text_sql (whitespace aside) on the header's groups.

Passes before and after a write run (RB-109): nothing here is minted.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_charlga_hard_mode.py
"""

from __future__ import annotations

import ast
import csv
import importlib.util
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "CharlgaHardModeLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SCRIPT = MODULE_DIR / "charlga_hard_mode.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_charlga_hard_mode_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
DT_FILE = PACKAGE / "charlga_hard_mode.py"
VISUALS = PACKAGE / "_visuals.py"
ITEM_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_x_hard_mode_trigger.py"
ITEMS_CSV = TOOL_ROOT / "source" / "items.csv"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"

SLICE = range(220790, 220850)
(VIAL_USE, VIAL_DRINK_LOOK, TAINT_LOOK, PLAGUED_BLOOD, PLAGUE_BOLTS, PATCH_HIT, PATCH_LOOK, BOLT_DOT, RISEN_RISE_LOOK,
 RISEN_DRINK, RISEN_BURST, ABOM_CLEAVE, ABOM_CLEAVE_HIT, ABOM_CLOUD_LOOK, ABOM_CLOUD_HIT, CRONE_RISE_LOOK, BLOAT_HIT,
 ROT) = range(220790, 220808)
CHARLGA = 4421
RISEN = 301894
ABOMINATION = 301895
UNUSED_CRONE = 301896
PATCH = 301897
TRIGGER_ENTRY = 70920
GEAR_TRINKET = (76385, 76386, 76387, 76388)
GEAR_KEY = "rfk_hm_vial_of_tainted_blood"

SCHOOL_PHYSICAL = 1                 # the spell row keeps the school mask
SCHOOL_NATURE = 8
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
AURA_PERIODIC_DAMAGE = 3
AURA_DUMMY = 4
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_HEALING_PCT = 118
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ANY = 25
DISPEL_DISEASE = 3
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_CANT_CANCEL = 0x80000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FACTION_MONSTER = 16
TYPE_UNDEAD = 6
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
BASE_60 = 3052                      # creature_classlevelstats basehp0, warrior 60 (the Stockade D6H's SELECT)
WARNING_FLOOR_MS = 1500


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", DT_FILE.name):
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


def _constants(path: Path) -> SimpleNamespace:
    """A file's literal top-level assignments, read without running it (spell() needs an active registry)."""
    values = {}
    for node in ast.parse(path.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


def _common():
    spec = importlib.util.spec_from_file_location("rfk_common_d8h", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9.]+)", text, re.M))
    value = values[name]
    while not value.replace(".", "").isdigit():     # an alias (CH_TAINT = SHIPPED_SHADOW_POOL)
        value = values[value]
    return int(value) if value.isdigit() else float(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


DT = _constants(DT_FILE)
ITEM = _constants(ITEM_FILE)


class AlliesDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = [int(e["entry"]) for e in reg.creature_template_edits]
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(VIAL_USE, ROT + 1)))
        self.assertEqual(id_blocks.out_of_reservation(
            "razorfen_kraul", {"spell": mine, "creature": [RISEN, ABOMINATION, PATCH]}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({VIAL_USE + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = DT_FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {VIAL_USE + int(offset)}\b", name)
        self.assertEqual(DT.SPELLS_USED, len(mine))
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsOurNewAllies{ 220790, 220849 }", shared)
        self.assertRegex(shared, rf"NPC_RISEN_DEATHS_HEAD\s*=\s*{RISEN}")
        self.assertRegex(shared, rf"NPC_PLAGUED_ABOMINATION\s*=\s*{ABOMINATION}")
        self.assertRegex(shared, rf"NPC_PLAGUE_PATCH_STALKER\s*=\s*{PATCH}")
        self.assertEqual((DT.NPC_RISEN, DT.NPC_ABOMINATION, DT.NPC_PATCH), (RISEN, ABOMINATION, PATCH))
        self.assertNotIn(UNUSED_CRONE, self.creatures)
        self.assertNotIn(CHARLGA, self.edits)               # D8's binding stays D8's (one edit, charlga_razorflank.py)

    def test_the_units(self):
        health = {RISEN: "kRisenDeathsHead", ABOMINATION: "kPlaguedAbomination"}
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        for entry, script in ((RISEN, "npc_rfk_risen_deaths_head"), (ABOMINATION, "npc_rfk_plagued_abomination")):
            row = self.creatures[entry]
            self.assertEqual(row["ScriptName"], script)
            self.assertEqual(row["AIName"], "")
            self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (60, 60))
            self.assertEqual(int(row["faction"]), FACTION_MONSTER)
            self.assertEqual(int(row["type"]), TYPE_UNDEAD)
            self.assertEqual(int(row["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)
            self.assertTrue(int(row["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(row["lootid"]), 0)
            self.assertEqual(int(row["mingold"]) + int(row["maxgold"]), 0)
            self.assertEqual(int(row.get("CreatureImmunitiesId") or 0), 0)      # slows and roots work (the spec)
            hp = int(re.search(rf"\b{health[entry]} = (\d+);", shared).group(1))
            self.assertAlmostEqual(float(row["HealthModifier"]) * BASE_60, hp, delta=1.0)
            self.assertIn(f"{script}(", SCRIPT.read_text(encoding="utf-8"))
        self.assertEqual(float(self.creatures[RISEN]["DamageModifier"]), 0.0)    # it never fights
        self.assertEqual(float(self.creatures[ABOMINATION]["DamageModifier"]), DT.ABOMINATION_DAMAGE)
        # R-1-C m2: about 205 a 2.0 s swing, 5% of the 34h:60 tank row 4,110 (live 60/1: damage_base 33.9625, AP 252;
        # (1.25 x base + AP / 14) x DamageModifier x 2.0 s, lib/heroic_templates.py)
        swing = (1.25 * 33.9625 + 252 / 14) * DT.ABOMINATION_DAMAGE * 2.0
        self.assertAlmostEqual(swing / 4110, 0.05, delta=0.002)
        self.assertEqual(int(self.creatures[ABOMINATION]["rank"]), 1)
        patch = self.creatures[PATCH]
        self.assertEqual(patch["ScriptName"], "npc_rfk_plague_patch")
        self.assertEqual(int(patch["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
        self.assertTrue(int(patch["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(self.models[RISEN]["CreatureDisplayID"]), _visual("DISPLAY_RISEN"))
        self.assertEqual(int(self.models[ABOMINATION]["CreatureDisplayID"]), _visual("DISPLAY_ABOMINATION"))
        self.assertAlmostEqual(float(self.models[ABOMINATION]["DisplayScale"]), _visual("ABOMINATION_SCALE"))
        self.assertEqual(int(self.models[PATCH]["CreatureDisplayID"]), _visual("DISPLAY_INVISIBLE_STALKER"))

    def test_nothing_is_kickable_and_the_bars_must_land(self):
        for spell_id, cast in ((RISEN_DRINK, "kRisenDrinkMs"), (ABOM_CLEAVE, "kCleaveCastMs")):
            s = self.spells[spell_id]
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(s["cast_time_ms"]), int(_header_number(cast)), spell_id)
            self.assertGreaterEqual(int(s["cast_time_ms"]), WARNING_FLOOR_MS)
        self.assertEqual([i for i, s in self.spells.items() if _raw(s, "InterruptFlags")], [])

    def test_hits(self):
        for spell_id, school in ((PATCH_HIT, SCHOOL_NATURE), (RISEN_BURST, SCHOOL_NATURE),
                                 (ABOM_CLEAVE_HIT, SCHOOL_PHYSICAL), (ABOM_CLOUD_HIT, SCHOOL_NATURE),
                                 (BLOAT_HIT, SCHOOL_NATURE)):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(int(self.spells[spell_id]["school"]), school, spell_id)

    def test_plague_bolt_is_the_disease(self):
        dot = self.spells[BOLT_DOT]
        self.assertEqual(int(dot.get("dispel") or 0), DISPEL_DISEASE)
        self.assertEqual(int(dot["duration_ms"]), int(_header_number("kBoltDotMs")))
        tick = _effect(dot)
        self.assertEqual(int(tick["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(tick["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(tick["amplitude"]), int(_header_number("kBoltDotTickMs")))
        self.assertEqual(int(tick.get("base_points") or 0), 0)
        self.assertEqual(int(tick["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
        self.assertTrue(_raw(dot, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertNotIn((BOLT_DOT, RESOLVE), self.scripts)

    def test_stacks(self):
        for spell_id, aura, pct in ((PLAGUED_BLOOD, AURA_MOD_HEALING_PCT, -_header_number("kPlaguedBloodPct")),
                                    (ROT, AURA_MOD_DAMAGE_PERCENT_TAKEN, _header_number("kRotPct"))):
            s = self.spells[spell_id]
            self.assertEqual(int(s.get("dispel") or 0), 0)
            self.assertEqual(int(s["duration_ms"]), -1)
            self.assertGreater(_raw(s, "CumulativeAura"), 1)
            self.assertTrue(int(s.get("attributes") or 0) & ATTR0_CANT_CANCEL)
            self.assertEqual(int(_effect(s)["apply_aura"]), aura)
            self.assertEqual(int(_effect(s)["base_points"]), int(pct))
        self.assertEqual(int(self.spells[PLAGUE_BOLTS]["duration_ms"]), int(_header_number("kPlagueBoltsMs")))

    def test_looks(self):
        for spell_id, name in ((VIAL_DRINK_LOOK, "CH_DRINK"), (TAINT_LOOK, "CH_TAINT"),
                               (PATCH_LOOK, "CH_PLAGUE_PATCH_STATE"), (RISEN_RISE_LOOK, "CH_RISE"),
                               (RISEN_DRINK, "CH_DRINK"), (ABOM_CLOUD_LOOK, "CH_ABOM_CLOUD"),
                               (CRONE_RISE_LOOK, "CH_RISE"), (ROT, "SHIPPED_SHADOW_DOTS")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        for spell_id in (TAINT_LOOK, PATCH_LOOK, ABOM_CLOUD_LOOK, PLAGUE_BOLTS):
            self.assertEqual(int(_effect(self.spells[spell_id])["apply_aura"]), AURA_DUMMY, spell_id)

    def test_the_vial_use(self):
        use = self.spells[VIAL_USE]
        self.assertIn((VIAL_USE, "spell_rfk_vial_of_tainted_blood"), self.scripts)
        self.assertEqual(int(_effect(use)["type"]), EFFECT_DUMMY)
        # positive (TARGET_UNIT_TARGET_ANY): giving the vial never pulls her; never TARGET_UNIT_TARGET_ENEMY
        self.assertEqual(int(_effect(use)["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
        self.assertEqual(int(use["cast_time_ms"]), 0)
        self.assertIn("RegisterSpellScript(spell_rfk_vial_of_tainted_blood)", SCRIPT.read_text(encoding="utf-8"))
        # R-1-C M1: handed over from outside her heroic aggro (12 yd, no bounding radii), with room for the ramp
        self.assertEqual(float(use["range_yards"]), DT.VIAL_RANGE_YD)
        self.assertGreaterEqual(DT.VIAL_RANGE_YD, 30.0)
        self.assertGreater(DT.VIAL_RANGE_YD, 2 * _common().BOSS_DETECTION_RANGE)


class TriggerVialTest(unittest.TestCase):
    def test_the_table(self):
        v = ITEM.TRIGGER_VIAL
        self.assertEqual(v["key"], "rfkt_vial_of_tainted_blood")
        self.assertEqual(v["entry"], TRIGGER_ENTRY)
        self.assertEqual(v["entry"], DT.ITEM_TRIGGER_VIAL)
        self.assertEqual(int(_header_number("ITEM_TRIGGER_VIAL")), TRIGGER_ENTRY)
        self.assertEqual(v["spell"], VIAL_USE)
        self.assertEqual((v["class"], v["subclass"], v["inventory_type"]), (15, 4, 0))     # a use item, not gear
        self.assertEqual((v["maxcount"], v["bonding"], v["charges"], v["map"]), (1, 0, -1, 0))
        self.assertGreaterEqual(v["entry"], 70000)
        self.assertLessEqual(v["entry"], 70999)                 # the hand-picked block, never item_minted

    def test_it_is_not_the_gear_trinket(self):
        v = ITEM.TRIGGER_VIAL
        self.assertEqual(tuple(ITEM.GEAR_TRINKET_ENTRIES), GEAR_TRINKET)
        self.assertNotIn(v["entry"], GEAR_TRINKET)
        lock = ITEM_LOCK.read_text(encoding="utf-8")
        gear = {int(m) for m in re.findall(rf"^(\d+) {GEAR_KEY} ", lock, re.M)}
        self.assertEqual(gear, set(GEAR_TRINKET))
        self.assertNotRegex(lock, rf"^{TRIGGER_ENTRY} ", "the trigger vial is hand-picked, never in the item lock")
        gear_file = (TOOL_ROOT / "source" / "items" / "razorfen_kraul_hard_mode.py").read_text(encoding="utf-8")
        self.assertIn(f'item("{GEAR_KEY}", name="{v["name"]}"', gear_file)
        self.assertIn("TRIGGER vial", ITEM_FILE.read_text(encoding="utf-8"))
        self.assertIn("not the gear", DT_FILE.read_text(encoding="utf-8"))

    def test_the_items_csv_row(self):
        rows = {}
        with ITEMS_CSV.open(encoding="utf-8", newline="") as handle:
            for row in csv.DictReader(handle):
                rows[int(row["id"])] = row
        if TRIGGER_ENTRY not in rows:
            self.skipTest("source/items.csv 70920 is a shared-file request (STAGE-D8H-REPORT.md)")
        row, v = rows[TRIGGER_ENTRY], ITEM.TRIGGER_VIAL
        self.assertEqual((int(row["class_id"]), int(row["subclass_id"]), int(row["sound_override_subclass_id"]),
                          int(row["material"]), int(row["display_info_id"]), int(row["inventory_type"]),
                          int(row["sheathe_type"])),
                         (v["class"], v["subclass"], v["sound_override_subclass"], v["material"], v["display"],
                          v["inventory_type"], v["sheath"]))

    def test_the_reservation(self):
        reservation = id_blocks.RESERVATIONS["razorfen_kraul"].get("item")
        if reservation is None:
            self.skipTest("source/ids.yaml razorfen_kraul item 70920-70929 is a shared-file request")
        self.assertTrue(reservation["start"] <= TRIGGER_ENTRY <= reservation["end"])


class AlliesSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_item_upsert(self):
        v = ITEM.TRIGGER_VIAL
        inserts = [s for s in self.statements if s.startswith("INSERT INTO `item_template`")]
        self.assertEqual(len(inserts), 1)
        head, values = inserts[0].split(" VALUES ", 1)
        columns = re.findall(r"`(\w+)`", head)[1:]
        values = values.split(" ON DUPLICATE KEY UPDATE ")[0].strip()[1:-1]
        cells = [c.strip() for c in re.findall(r"'(?:[^']|'')*'|[^,]+", values)]
        self.assertEqual(len(columns), len(cells))
        row = dict(zip(columns, cells))
        expect = {
            "entry": v["entry"], "class": v["class"], "subclass": v["subclass"],
            "SoundOverrideSubclass": v["sound_override_subclass"], "displayid": v["display"],
            "Quality": v["quality"], "Flags": v["flags"], "SellPrice": v["sell_price"],
            "InventoryType": v["inventory_type"], "ItemLevel": v["item_level"], "RequiredLevel": v["required_level"],
            "maxcount": v["maxcount"], "stackable": v["stackable"], "spellid_1": v["spell"],
            "spelltrigger_1": v["spell_trigger"], "spellcharges_1": v["charges"], "bonding": v["bonding"],
            "Material": v["material"], "sheath": v["sheath"], "Map": v["map"],
        }
        for column, value in expect.items():
            self.assertEqual(int(row[column]), value, column)
        self.assertEqual(row["name"], "'" + v["name"].replace("'", "''") + "'")
        self.assertEqual(row["description"], "'" + v["description"].replace("'", "''") + "'")
        self.assertFalse(any(s.startswith("DELETE FROM `item_template`") for s in self.statements))

    def test_the_condition(self):
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 17 AND `SourceGroup` = 0 AND "
                      f"`SourceEntry` = {VIAL_USE}", self.statements)
        insert = [s for s in self.statements if s.startswith("INSERT INTO `conditions`")]
        self.assertEqual(len(insert), 1)
        self.assertEqual(len(re.findall(r"`\w+`", insert[0].split(" VALUES ")[0])) - 1, 15)
        self.assertIn(f"(17, 0, {VIAL_USE}, 0, 0, 31, 1, 3, {CHARLGA}, 0, 0, 0, 0, ''", insert[0])

    def test_the_crone_model_info(self):
        self.assertIn(f"UPDATE `creature_model_info` SET `BoundingRadius` = {_visual('CRONE_MODEL_RADIUS')}, "
                      f"`CombatReach` = {_visual('CRONE_MODEL_REACH')}, `Gender` = {_visual('CRONE_MODEL_GENDER')} "
                      f"WHERE `DisplayID` = {_visual('DISPLAY_CRONE')}", self.statements)
        self.assertEqual(_visual("DISPLAY_CRONE"), int(_header_number("DISPLAY_CRONE")))

    def test_the_texts(self):
        common = _common()

        def lines(texts):
            return [common.yell(g, t) if kind == "yell" else common.boss_emote(g, t) for g, kind, t in texts]

        want = []
        for entry, texts, comment in ((CHARLGA, DT.CHARLGA_TEXTS, DT.TEXT_COMMENT),
                                      (RISEN, DT.RISEN_TEXTS, DT.RISEN_TEXT_COMMENT)):
            want += [" ".join(s.split()) for s in common.creature_text_sql(entry, lines(texts), comment).split(";")
                     if s.strip()]
        self.assertEqual([s for s in self.statements if "`creature_text`" in s], want)
        header = _header()
        groups = {name: int(n) for name, n in re.findall(r"(TEXT_\w+)\s*=\s*(\d+)[,;]", header)}
        self.assertEqual(sorted(g for g, _, _ in DT.CHARLGA_TEXTS),
                         sorted(groups[n] for n in ("TEXT_TAINT_DRINK", "TEXT_ALLIES_COME", "TEXT_FALL", "TEXT_RISE")))
        self.assertEqual([g for g, _, _ in DT.RISEN_TEXTS], [groups["TEXT_RISEN_SWELLS"]])
        self.assertNotIn(4, [g for g, _, _ in DT.CHARLGA_TEXTS])     # the stock opener stays D8's
        for _, _, text in (*DT.CHARLGA_TEXTS, *DT.RISEN_TEXTS):
            self.assertNotRegex(text, r"[0-9$]")

    def test_no_loot_bit_or_spawn_edits(self):
        for table in ("creature_loot_template", "`creature` ", "smart_scripts", "creature_template`"):
            self.assertFalse(any(table in s for s in self.statements), table)


if __name__ == "__main__":
    unittest.main()
