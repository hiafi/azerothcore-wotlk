"""
Razorfen Kraul build WP-D8, Charlga Razorflank: source/npcs/razorfen_kraul/charlga_razorflank.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/CharlgaLogic.h, boss_charlga_razorflank_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Charlga's slice (220730-220745 of 220730-220789) and CharlgaLogic.h names the same ids at the
    same offsets and the same count; the pool and the stain's stalker are 301891 and 301892 on every side;
  - the kick table: Chain Bolt is the one kickable cast (Nature, InterruptFlags 15, silence); Purity (Holy), the drink
    and Stir the Blood (Physical) are InterruptFlags 0 and PreventionType 0; the bar lengths are the header's;
  - the registry hits are resolve copies; the bolt's landing, the drinker's price and the blood's burn are script hits
    that ignore caster modifiers and are not resolve-bound; the looks carry WP-V's CH_ ids;
  - Renew is Magic (the purge reward) with a 10 s, 2 s tick heal; Swollen and Boar God's Blood are not dispellable,
    stack, and carry +10% a stack; the player cannot cancel the blood;
  - the boss's binding is S0's (one edit, no faction, no DamageModifier); the helpers are not-selectable,
    not-attackable kit helpers with no XP and the blood quad display;
  - the SQL rev deletes the one duplicate stock line by CreatureID, GroupID AND ID, and touches nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_charlga.py
"""

from __future__ import annotations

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
HEADER = MODULE_DIR / "CharlgaLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_charlga_razorflank_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
DT_FILE = PACKAGE / "charlga_razorflank.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220730, 220790)
(BOLT, BOLT_HIT, BOLT_JUMP, PURITY, PURITY_HIT, PURITY_BURN, DRINK, SWOLLEN, RENEW, BLOOD, BLOOD_BURN, THIRST,
 STAIN_HIT, STIR, STIR_HIT, SPLASH_LOOK) = range(220730, 220746)
CHARLGA = 4421
POOL = 301891
STAIN = 301892

SCHOOL_PHYSICAL = 1                 # the spell row keeps the school mask
SCHOOL_HOLY = 2
SCHOOL_FIRE = 4
SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_PERIODIC_HEAL = 8
AURA_MOD_SCALE = 61
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_HEALING_DONE_PERCENT = 136
DISPEL_MAGIC = 1
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_CANT_CANCEL = 0x80000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
POOL_RADIUS = 3.0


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
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9]+)", text, re.M))
    value = values[name]
    while not value.isdigit():          # an alias (DISPLAY_POOL = SHIPPED_BLOOD_QUAD_DISPLAY)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class CharlgaDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(BOLT, SPLASH_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine, "creature": [POOL, STAIN]}),
                         [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({BOLT + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = DT_FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {BOLT + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsCharlga{ 220730, 220789 }", shared)
        self.assertRegex(shared, rf"NPC_BLOOD_POOL\s*=\s*{POOL}")
        self.assertRegex(shared, rf"NPC_STAIN_STALKER\s*=\s*{STAIN}")
        self.assertIn(f"NPC_POOL = {POOL}", dt)
        self.assertIn(f"NPC_STAIN = {STAIN}", dt)

    def test_kick_table(self):
        bolt = self.spells[BOLT]
        self.assertEqual(_school(bolt), SCHOOL_NATURE)
        self.assertEqual(_raw(bolt, "InterruptFlags"), 15)
        self.assertEqual(_raw(bolt, "PreventionType"), 1)
        self.assertEqual(int(bolt["cast_time_ms"]), int(_header_number("kBoltCastMs")))
        for spell_id, school, cast in ((PURITY, SCHOOL_HOLY, "kPurityCastMs"),
                                       (DRINK, SCHOOL_PHYSICAL, "kDrinkCastMs"),
                                       (STIR, SCHOOL_PHYSICAL, "kStirCastMs")):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), school, spell_id)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(s["cast_time_ms"]), int(_header_number(cast)), spell_id)
            self.assertGreaterEqual(int(s["cast_time_ms"]), 1500)
            self.assertFalse(_school(s) & SCHOOL_NATURE, spell_id)     # never the kickable school (rule 26)
        kickable = [i for i, s in self.spells.items() if _raw(s, "InterruptFlags")]
        self.assertEqual(kickable, [BOLT])

    def test_hits(self):
        for spell_id, school in ((BOLT_JUMP, SCHOOL_NATURE), (PURITY_HIT, SCHOOL_HOLY), (STAIN_HIT, SCHOOL_NATURE),
                                 (STIR_HIT, SCHOOL_NATURE)):
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), school, spell_id)
        for spell_id, school in ((BOLT_HIT, SCHOOL_NATURE), (PURITY_BURN, SCHOOL_HOLY), (BLOOD_BURN, SCHOOL_FIRE)):
            s = self.spells[spell_id]
            self.assertEqual(_school(s), school, spell_id)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertEqual(int(_effect(s).get("base_points") or 0), 0)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotIn((spell_id, RESOLVE), self.scripts)

    def test_looks(self):
        for spell_id, name in ((BOLT, "CH_BOLT"), (PURITY, "CH_PURITY_CAST"), (PURITY_HIT, "CH_PURITY_IMPACT"),
                               (PURITY_BURN, "CH_PURITY_IMPACT"), (DRINK, "CH_DRINK"), (SWOLLEN, "CH_SWOLLEN"),
                               (RENEW, "CH_RENEW"), (BLOOD, "CH_DRUNK"), (SPLASH_LOOK, "CH_SPLASH"),
                               (STIR, "CH_STIR_CAST")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        # Stir the Blood's bar (INT queue, F-1e; F-2 moved it to _visuals.py): the stock Blood Heal 36476's look,
        # SV 8508 (stock Spell.dbc; precast kit 7191 BloodLust_Cast_Hand, cast 7278, impact 220 BloodyExplosion)
        self.assertEqual(_visual("CH_STIR_CAST"), 8508)
        self.assertEqual(_raw(self.spells[STIR], "SpellVisualID_1"), 8508)
        self.assertNotIn("STIR_CAST_VISUAL", DT_FILE.read_text(encoding="utf-8"))

    def test_the_file_ends_with_one_newline(self):
        text = DT_FILE.read_text(encoding="utf-8")
        self.assertTrue(text.endswith("\n") and not text.endswith("\n\n"))

    def test_renew_is_the_purge_reward(self):
        renew = self.spells[RENEW]
        self.assertEqual(int(renew.get("dispel") or 0), DISPEL_MAGIC)
        self.assertEqual(int(renew["duration_ms"]), int(_header_number("kRenewMs")))
        heal = _effect(renew)
        self.assertEqual(int(heal["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(heal["apply_aura"]), AURA_PERIODIC_HEAL)
        self.assertEqual(int(heal["amplitude"]), int(_header_number("kRenewTickMs")))
        self.assertEqual(int(heal.get("base_points") or 0), 0)
        self.assertTrue(_raw(renew, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)

    def test_stacks(self):
        pct = int(_header_number("kSwollenDamagePct"))
        swollen, blood = self.spells[SWOLLEN], self.spells[BLOOD]
        for s in (swollen, blood, self.spells[THIRST]):
            self.assertEqual(int(s.get("dispel") or 0), 0)
            self.assertEqual(int(s.get("mechanic") or 0), 0)
            self.assertEqual(int(s["duration_ms"]), -1)
        for s in (swollen, blood):
            self.assertGreater(_raw(s, "CumulativeAura"), 1)
            self.assertEqual(int(_effect(s)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
            self.assertEqual(int(_effect(s)["base_points"]), pct)
        self.assertEqual(int(_effect(swollen, 1)["apply_aura"]), AURA_MOD_SCALE)
        self.assertEqual(int(_effect(blood, 1)["apply_aura"]), AURA_MOD_HEALING_DONE_PERCENT)
        self.assertEqual(int(_effect(blood, 1)["base_points"]), pct)
        self.assertTrue(int(blood.get("attributes") or 0) & ATTR0_CANT_CANCEL)
        self.assertRegex(_header(), r"kStackHitPct\s*=\s*25")

    def test_bindings(self):
        self.assertEqual(len(self.edits[CHARLGA]), 1)
        self.assertEqual(DT_FILE.read_text(encoding="utf-8").count("creature_template_columns("), 1)
        boss = self.edits[CHARLGA][0]
        self.assertEqual(boss.get("ScriptName"), "boss_charlga_razorflank_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        quad = _visual("DISPLAY_POOL")
        for entry in (POOL, STAIN):
            helper = self.creatures[entry]
            self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
            self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(helper["minlevel"]), 27)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), quad)
            self.assertAlmostEqual(float(self.models[entry]["DisplayScale"]), round(POOL_RADIUS / 6.5, 4), places=3)


class CharlgaSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_only_the_duplicate_line_goes(self):
        self.assertEqual(self.statements, [
            "DELETE FROM `creature_text` WHERE `CreatureID` = 4421 AND `GroupID` = 2 AND `ID` = 1"])
        groups = {int(g) for g in re.findall(r"TEXT_\w+\s*=\s*(\d+),", _header())}
        self.assertEqual(groups, {0, 1, 2, 3, 4})


if __name__ == "__main__":
    unittest.main()
