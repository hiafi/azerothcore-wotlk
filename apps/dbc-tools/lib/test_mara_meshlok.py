"""
Maraudon build WP-D4, Meshlok the Harvester (the rare): source/npcs/maraudon/meshlok.py against its C++
(modules/mod-dungeon-bosses src/Maraudon/MeshlokLogic.h, MaraudonRework.h) and its SQL rev
(data/sql/updates/pending_db_world/rev_meshlok_maraudon.sql).

Checks:
  - the file binds 12237 once through boss_binding with D4's immunity row (IMMUNITY_MESHLOK, the header's 1979);
  - the eleven spells sit in his slice (222510-222549) at the header's ids and count; every id the file names in the
    spell or creature reservation sits in his slices;
  - the header's Tune numbers agree with the file's (seed aura, the two bars, Fattened);
  - the seed is a number-free dummy debuff that outlasts the 6 s carry; spores and the pulse are exact script hits
    (base point 0, DieSides 0, caster modifiers ignored); Ripe and Fattened are fixed-percent auras;
  - Harvest and War Stomp are 2 s bars, not interruptible; the stomp hit is a Physical resolve copy;
  - the Bog Pod 302054: its script, his faction, no loot or XP, no instance bind, the Green Seedling's model;
  - the SQL rev writes the immunity row 1979, deletes the stock smart_scripts rows 1 and 2, and writes
    creature_text_sql(12237, TEXTS, TEXT_COMMENT) (whitespace aside); the texts are boss emotes for the header's
    groups.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_meshlok.py
"""

from __future__ import annotations

import importlib.util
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "MeshlokLogic.h"
SHARED_HEADER = MODULE_DIR / "MaraudonRework.h"
CPP = MODULE_DIR / "boss_meshlok_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_meshlok_maraudon.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "maraudon"
FILE = PACKAGE / "meshlok.py"

ENTRY = 12237
POD = 302054
SLICE = range(222510, 222550)
CREATURE_SLICE = range(302054, 302060)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
(SEED, SPORES, SOW_LOOK, POD_PULSE, RIPE, HARVEST, FATTENED, FATTENED_HEROIC, WAR_STOMP, WAR_STOMP_HIT,
 WAR_STOMP_LOOK) = range(222510, 222521)
IMMUNITY = 1979

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_MOD_SCALE = 61
AURA_MOD_DAMAGE_PERCENT_DONE = 79
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_INSTANCE_BIND = 0x00000001
FLAGS_EXTRA_NO_XP = 0x00000040
TEXT_TYPE_BOSS_EMOTE = 41


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "meshlok.py"):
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


def _common():
    """_common.py alone (no relative imports), for creature_text_sql and the tables."""
    spec = importlib.util.spec_from_file_location("mara_d4_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _visual(name: str) -> int:
    """A constant of the package's _visuals.py (no relative imports), the names this boss file imports."""
    spec = importlib.util.spec_from_file_location("mara_visuals_for_d4", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _texts():
    """meshlok.py's TEXTS and TEXT_COMMENT, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("# --- helpers")
    namespace = {"boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace["TEXTS"], namespace["TEXT_COMMENT"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _raw_text(spell: dict, column: str) -> str:
    return str((spell.get("raw_overrides") or {}).get(column, "") or "")


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_pair(name: str) -> tuple[float, float]:
    """An NH constant: `kName{ 10.f, 20.f }`."""
    match = re.search(rf"\b{name}\s*\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of meshlok.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class MeshlokDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = _common()

    def test_binds_the_boss_once_with_his_immunity(self):
        self.assertIn("MESHLOK = 12237", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(MESHLOK,", self.text)), 1)
        self.assertIn("boss_binding(MESHLOK, immunity=IMMUNITY_MESHLOK)", self.text)
        self.assertEqual(self.common.IMMUNITY_MESHLOK, IMMUNITY)
        self.assertRegex(SHARED_HEADER.read_text(encoding="utf-8"), r"kImmunityMeshlok\s*=\s*1979;")
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        immunity = [int(r["CreatureImmunitiesId"]) for r in self.edits.get(ENTRY, []) if "CreatureImmunitiesId" in r]
        self.assertEqual(immunity, [IMMUNITY])

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertIn(value, SLICE)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertIn(value, CREATURE_SLICE)

    def test_spells_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(SEED, WAR_STOMP_LOOK + 1)))
        self.assertEqual(id_blocks.out_of_reservation("maraudon", {"spell": mine}), [])
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_file_number("SPELLS_USED")), len(mine))
        order = ("SEED", "SPORES", "SOW_LOOK", "POD_PULSE", "RIPE", "HARVEST", "FATTENED", "FATTENED_HEROIC",
                 "WAR_STOMP", "WAR_STOMP_HIT", "WAR_STOMP_LOOK")
        for offset, name in enumerate(order):
            self.assertIsNotNone(re.search(rf"\bSPELL_{name}\s*=\s*kSpellSlice\.first \+ {offset},", _header()),
                                 name)
            self.assertEqual(int(_file_number(f"SPELL_{name}")), SEED + offset, name)
        self.assertIsNotNone(re.search(r"NPC_BOG_POD\s*=\s*kCreatureSlice\.first \+ 0;", _header()))
        self.assertEqual(CREATURE_SLICE[0], POD)

    def test_tune_numbers_agree(self):
        self.assertEqual(_header_number("kSeedAuraMs"), _file_number("SEED_AURA_MS"))
        self.assertEqual(_header_number("kHarvestCastMs"), _file_number("HARVEST_CAST_MS"))
        self.assertEqual(_header_number("kStompCastMs"), _file_number("STOMP_CAST_MS"))
        self.assertEqual(_header_pair("kFattenedPct"),
                         (_file_number("FATTENED_PCT"), _file_number("FATTENED_PCT_HEROIC")))
        self.assertEqual(int(_effect(self.spells[FATTENED])["base_points"]), int(_file_number("FATTENED_PCT")))
        self.assertEqual(int(_effect(self.spells[FATTENED_HEROIC])["base_points"]),
                         int(_file_number("FATTENED_PCT_HEROIC")))

    def test_the_seed(self):
        s = self.spells[SEED]
        self.assertEqual(int(s["duration_ms"]), 6500)
        self.assertTrue(int(s["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(s.get("dispel", 0) or 0), 0)
        e = _effect(s)
        self.assertEqual(int(e["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(e["apply_aura"]), AURA_DUMMY)
        self.assertEqual(_raw(s, "SpellVisualID_1"), 180)
        for column, value in (s.get("raw_overrides") or {}).items():
            if column.startswith(("Description", "AuraDescription")) and isinstance(value, str):
                self.assertFalse(re.search(r"\d", value), column)

    def test_script_hits_are_exact(self):
        for spell_id in (SPORES, POD_PULSE):
            s = self.spells[spell_id]
            self.assertEqual(int(s["school"]), SCHOOL_NATURE, spell_id)
            e = _effect(s)
            self.assertEqual(int(e["type"]), EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertEqual(int(e.get("base_points", 0) or 0), 0, spell_id)
            self.assertEqual(int(e.get("die_sides", 0) or 0), 0, spell_id)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
            self.assertEqual(_raw(s, "SpellVisualID_1"), 6099, spell_id)

    def test_fixed_auras(self):
        ripe = _effect(self.spells[RIPE])
        self.assertEqual(int(ripe["apply_aura"]), AURA_MOD_SCALE)
        self.assertEqual(int(ripe["base_points"]), 50)
        self.assertEqual(_raw(self.spells[RIPE], "SpellVisualID_1"), 90812)
        for spell_id in (FATTENED, FATTENED_HEROIC):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE, spell_id)
            self.assertEqual(_raw(s, "CumulativeAura"), 255, spell_id)
            self.assertEqual(int(s["duration_ms"]), -1, spell_id)

    def test_bars_and_the_stomp(self):
        for spell_id in (HARVEST, WAR_STOMP):
            s = self.spells[spell_id]
            self.assertEqual(int(s["cast_time_ms"]), 2000, spell_id)
            self.assertEqual(_raw(s, "InterruptFlags"), 0, spell_id)          # the kick table: none for him
            self.assertEqual(_raw(s, "PreventionType"), 0, spell_id)
            self.assertEqual(int(_effect(s)["type"]), EFFECT_DUMMY, spell_id)
        hit = self.spells[WAR_STOMP_HIT]
        self.assertEqual(int(hit["school"]), SCHOOL_NORMAL)
        self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(_raw(self.spells[WAR_STOMP_LOOK], "SpellVisualID_1"), 90752)

    def test_the_bog_pod(self):
        self.assertIn(POD, self.creatures)
        pod = self.creatures[POD]
        self.assertEqual(pod["name"], "Bog Pod")
        self.assertEqual(pod["ScriptName"], "npc_mara_bog_pod_rework")
        self.assertIn('kPodScriptName[] = "npc_mara_bog_pod_rework";', _header())
        self.assertIn("RegisterDungeonReworkCreatureAI(npc_mara_bog_pod_rework,", CPP.read_text(encoding="utf-8"))
        self.assertEqual(int(pod["faction"]), 834)
        self.assertEqual(int(pod["minlevel"]), 46)
        self.assertEqual(int(pod["lootid"]), 0)
        flags = int(pod["flags_extra"])
        self.assertFalse(flags & FLAGS_EXTRA_INSTANCE_BIND)
        self.assertTrue(flags & FLAGS_EXTRA_NO_XP)
        self.assertIn("creature_model(BOG_POD, display_id=ME_POD_CDI)", self.text)
        self.assertEqual(_visual("ME_POD_CDI"), 19292)

    def test_the_sql_rev(self):
        common, texts, comment = _texts()
        statements = _statements(SQL_REV)
        joined = " ".join(statements)
        self.assertIn("DELETE FROM `creature_immunities` WHERE `ID` = 1979", joined)
        self.assertRegex(joined, r"INSERT INTO `creature_immunities` .*VALUES \(1979, 8, 0, 1217821862,")
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12237 AND `id` IN "
                      "(1, 2)", joined)
        rendered = [" ".join(s.split()) for s in common.creature_text_sql(ENTRY, texts, comment).split(";")
                    if s.strip()]
        self.assertTrue(rendered)
        for statement in rendered:
            self.assertIn(statement, statements)
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO) `(\w+)`", s).group(1) for s in statements}
        self.assertEqual(touched, {"creature_immunities", "smart_scripts", "creature_text"})

    def test_the_texts(self):
        _, texts, _ = _texts()
        groups = {int(v) for v in re.findall(r"\bEMOTE_\w+\s*=\s*(\d+)", _header())}
        self.assertEqual({int(t["group"]) for t in texts}, groups)
        for t in texts:
            self.assertEqual(int(t["type"]), TEXT_TYPE_BOSS_EMOTE)
            self.assertTrue(str(t["text"]).startswith("%s "))


if __name__ == "__main__":
    unittest.main()
