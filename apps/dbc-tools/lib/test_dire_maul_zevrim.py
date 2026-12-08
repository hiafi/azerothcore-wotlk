"""
Dire Maul build WP-D1, Zevrim Thornhoof: source/npcs/dire_maul/zevrim_thornhoof.py against its C++
(modules/mod-dungeon-bosses src/DireMaul/ZevrimLogic.h, boss_zevrim_thornhoof_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Zevrim's slice (217250-217266 of 217250-217309) and ZevrimLogic.h names the same ids; the stock
    Sacrifice 22651 and Intense Pain 22478 are never declared;
  - the Sacrifice's bar is 2 s and not kickable; the registry hits are resolve copies; the leech and the knife are the
    kit's percent spell at the header's numbers; the heroic knife is the kit's lethal strike;
  - Stolen Bark -5% taken a stack (DBC ceiling = the header's technical ceiling), the roots root for the header's 3 s,
    Intense Pain is Magic, ticks every 3 s for 15 s and is bound to its AuraScript; the looks carry WP-V's ZT_ ids;
  - Thorn Bindings 301630 and the pool's look 301631: the script names, displays, no loot; both in the reservation;
  - the boss's binding: boss_zevrim_thornhoof_rework, SmartAI off, immunity set -251 kept, 175,000 on the base row;
  - the SQL rev drops his three SmartAI rows and writes his five yells (groups 0-4, type 14).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_zevrim.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "ZevrimLogic.h"
SCRIPT = MODULE_DIR / "boss_zevrim_thornhoof_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_zevrim_thornhoof_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217250, 217310)
(SACRIFICE_CAST, SACRIFICE_PULL, THORN_BINDINGS, LEECH, LEECH_HEAL, LEECH_BEAM, KNIFE, KNIFE_LETHAL, BLOOD_HIT,
 BLOODFED, BLOODFED_HEAL, ROOTS_HIT, ROOTS_ROOT, STOLEN_BARK, BLOODROOT_HIT, INTENSE_PAIN,
 LEAP_LOOK) = range(217250, 217267)
BINDINGS = 301630
POOL = 301631
ZEVRIM = 11490
BASE_HP = 2784

AURA_PERIODIC_DAMAGE, AURA_ROOT, AURA_TAKEN = 3, 26, 87
EFFECT_INSTAKILL, EFFECT_HEAL = 1, 10
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT = "spell_dungeon_refflat_damage"
LETHAL = "spell_dungeon_lethal_strike"
PAIN_SCRIPT = "spell_dm_zevrim_intense_pain"
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test, and
    may be mid-edit while the wing builds in parallel)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "zevrim_thornhoof.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        return _load_package(package)


def _load_package(package: Path):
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


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


class ZevrimDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in (BINDINGS, POOL)}
        cls.models = {int(e["CreatureID"]): e for e in getattr(reg, "creature_template_models", [])
                      if int(e["CreatureID"]) in (BINDINGS, POOL)}
        cls.edits = [e for e in reg.creature_template_edits if int(e["entry"]) == ZEVRIM]
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SACRIFICE_CAST, LEAP_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*kSpellsZevrim\.first \+ (\d+)", _header())}
        self.assertEqual({SACRIFICE_CAST + n for n in header_ids}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        for stock in (22651, 22478):
            self.assertNotIn(stock, self.all_spell_ids)

    def test_bar(self):
        bar = self.spells[SACRIFICE_CAST]
        self.assertEqual(bar["cast_time_ms"], int(_header_number("kSacrificeCastMs")))
        self.assertGreaterEqual(bar["cast_time_ms"], 1500)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)

    def test_hits(self):
        for resolve in (BLOOD_HIT, ROOTS_HIT, BLOODROOT_HIT):
            self.assertIn((resolve, RESOLVE), self.scripts)
        for refflat, name in ((LEECH, "kLeechPct"), (KNIFE, "kKnifePct")):
            self.assertIn((refflat, REFFLAT), self.scripts)
            s = self.spells[refflat]
            self.assertEqual(s["effect1"]["base_points"] + 1, round(_header_number(name) * 100), refflat)
            self.assertEqual(_raw(s, "EffectMiscValueB_1"), 0, refflat)     # heroic as normal
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, refflat)
        # R-1-E MINOR-2: the normal knife is Shadow (armor never cuts the 40%), like the heroic one.
        self.assertEqual(self.spells[KNIFE]["school"], 32)
        lethal = self.spells[KNIFE_LETHAL]
        self.assertEqual(lethal["effect1"]["type"], EFFECT_INSTAKILL)
        self.assertIn((KNIFE_LETHAL, LETHAL), self.scripts)
        for heal in (LEECH_HEAL, BLOODFED_HEAL):
            self.assertEqual(self.spells[heal]["effect1"]["type"], EFFECT_HEAL)
            self.assertEqual(self.spells[heal]["effect1"]["base_points"], 0)

    def test_auras(self):
        bark = self.spells[STOLEN_BARK]
        self.assertEqual(bark["effect1"]["apply_aura"], AURA_TAKEN)
        self.assertEqual(bark["effect1"]["base_points"] + 1, -int(_header_number("kBarkPctPerStack")))
        self.assertEqual(_raw(bark, "CumulativeAura"), int(_header_number("kBarkTechnicalCeiling")))
        self.assertLess(_raw(bark, "CumulativeAura") * _header_number("kBarkPctPerStack"), 100)
        root = self.spells[ROOTS_ROOT]
        self.assertEqual(root["effect1"]["apply_aura"], AURA_ROOT)
        self.assertEqual(root["duration_ms"], int(_header_number("kRootsRootMs")))
        bound = self.spells[THORN_BINDINGS]
        self.assertEqual(bound["effect1"]["apply_aura"], AURA_ROOT)
        self.assertGreater(bound["duration_ms"], int(_header_number("kBoundMs")))
        pain = self.spells[INTENSE_PAIN]
        self.assertEqual(pain["dispel"], 1)                                 # Magic: the dispel list
        self.assertEqual(pain["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(pain["effect1"]["amplitude"], int(_header_number("kPainTickMs")))
        self.assertEqual(pain["duration_ms"], int(_header_number("kPainDurationMs")))
        self.assertIn((INTENSE_PAIN, PAIN_SCRIPT), self.scripts)
        # Rule 2 (R-1-E MINOR-1): never grounded or reflected; still dispellable.
        self.assertEqual(_raw(pain, "AttributesEx") & 0x88, 0x88)
        self.assertIn(f"RegisterSpellScript({PAIN_SCRIPT})", self.cpp)
        for spell_id in (THORN_BINDINGS, ROOTS_ROOT, STOLEN_BARK, BLOODFED):
            self.assertEqual(self.spells[spell_id]["dispel"], 0, spell_id)
        for spell_id in (THORN_BINDINGS, ROOTS_ROOT, INTENSE_PAIN):
            self.assertTrue(_raw(self.spells[spell_id], "AuraInterruptFlags") & AURA_INTERRUPT_CHANGE_MAP, spell_id)

    def test_looks(self):
        looks = {
            SACRIFICE_CAST: "ZT_CAST", SACRIFICE_PULL: "ZT_PULL", THORN_BINDINGS: "ZT_ROOT", LEECH_BEAM: "ZT_LEECH",
            KNIFE: "ZT_KNIFE", KNIFE_LETHAL: "ZT_KNIFE", BLOODFED: "ZT_BLOODFED", ROOTS_HIT: "ZT_LANE",
            ROOTS_ROOT: "ZT_ROOT", STOLEN_BARK: "ZT_BARK", INTENSE_PAIN: "ZT_PAIN", LEAP_LOOK: "ZT_PULL_ALT",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)

    def test_creatures(self):
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": [BINDINGS, POOL]}), [])
        bindings = self.creatures[BINDINGS]
        self.assertEqual(bindings["name"], "Thorn Bindings")
        self.assertEqual(bindings["ScriptName"], "npc_dm_thorn_bindings")
        self.assertEqual(bindings["lootid"], 0)
        self.assertEqual(float(bindings["DamageModifier"]), 0.0)
        n, _ = _header_nh("kBindingsHealth")
        self.assertEqual(math.ceil(BASE_HP * float(bindings["HealthModifier"])), int(n))
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_dm_thorn_bindings", self.cpp)
        pool = self.creatures[POOL]
        self.assertEqual(pool["ScriptName"], "")
        self.assertTrue(int(pool["unit_flags"]) & 0x02000000)              # not selectable
        if self.models:
            self.assertEqual(int(self.models[BINDINGS]["CreatureDisplayID"]), _visual("DISPLAY_THORN_BINDINGS"))
            self.assertEqual(int(self.models[POOL]["CreatureDisplayID"]), _visual("DISPLAY_BLOOD_POOL"))

    def test_template(self):
        self.assertTrue(self.edits)
        cols = {}
        for e in self.edits:
            cols.update(e)
        self.assertEqual(cols["ScriptName"], "boss_zevrim_thornhoof_rework")
        self.assertEqual(cols["AIName"], "")
        self.assertEqual(int(cols["CreatureImmunitiesId"]), -251)       # s3.5 D1: set -251 kept
        self.assertNotIn("DamageModifier", cols)                         # ZT7: the stock melee
        n, _ = _header_nh("kBossHealth")
        self.assertEqual(math.ceil(BASE_HP * float(cols["HealthModifier"])), int(n))

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 11490 AND `source_type` = 0 AND `id` "
                      "BETWEEN 0 AND 2;", sql)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 11490;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual({int(e) for e, _, _, _ in lines}, {ZEVRIM})
        groups = {int(g): int(t) for _, g, _, t in lines}
        self.assertEqual(sorted(groups), [0, 1, 2, 3, 4])
        self.assertEqual(set(groups.values()), {14})
        for name, group in (("YELL_AGGRO", 0), ("YELL_SACRIFICE", 1), ("YELL_ROOTS", 2), ("YELL_KNIFE", 3),
                            ("YELL_DEATH", 4)):
            match = re.search(rf"\b{name}\s*=\s*(\d+),", _header())
            self.assertTrue(match, name)
            self.assertEqual(int(match.group(1)), group)


if __name__ == "__main__":
    unittest.main()
