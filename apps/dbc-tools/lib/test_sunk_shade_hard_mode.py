"""
Sunken Temple build D6H, Wake the Dreamer: source/npcs/sunken_temple/shade_hard_mode.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/WakeTheDreamerLogic.h, shade_of_eranikus_hard_mode.cpp,
go_essence_font_wake.cpp, SunkenTempleRework.h) and its SQL rev (rev_shade_hard_mode_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds no stock entry (the hard mode's units are its own), every id it names in the
    reservation's spell, creature or GameObject range sits in its slice (spells 224160-224239, creatures
    302175-302189, GOs 301629-301629);
  - the five spells sit in the slice and WakeTheDreamerLogic.h names the same ids at the same count; the tags are G1's
    1530-1535 (1536 the Lull bar's latch id); the DT constants are the header's Tune; the brood's health;
  - Lull the brood's one kick (0x08, PreventionType 1, 2.5 s); Cleave a Physical resolve copy; Sundered a stacking
    number-free armor cut; the looks are stock SpellVisuals;
  - the creatures: the three adds with the scripts the C++ registers, his faction and level, the Wyrmkin kickable
    (1981), the stock looks; the stage 2 body is V's;
  - the texts the spec's, in the header's groups (10-12, after D6's); the SQL rev creature_text_sql's output, nothing
    else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_shade_hard_mode.py
"""

from __future__ import annotations

import importlib.util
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
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "shade_hard_mode.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "WakeTheDreamerLogic.h"
D6_HEADER = MODULE_DIR / "ShadeOfEranikusLogic.h"
SHARED_HEADER = MODULE_DIR / "SunkenTempleRework.h"
CPP = MODULE_DIR / "shade_of_eranikus_hard_mode.cpp"
FONT_CPP = MODULE_DIR / "go_essence_font_wake.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_shade_hard_mode_sunken_temple.sql"

ENTRIES = {}
SPELLS = (224160, 224239)
CREATURES = (302175, 302189)
GAMEOBJECTS = (301629, 301629)
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
USED = 5
LULL_BAR, DRINK_LOOK, CLEAVE, CLEAVE_LOOK, SUNDER = range(224160, 224160 + USED)
WYRMKIN, WANDERER, SCALEBANE = 302175, 302176, 302177
WARRIOR_50_BASE_HEALTH = 2215

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_HEAL = 10
AURA_MOD_RESISTANCE_PCT = 101
ATTR0_AURA_IS_DEBUFF = 0x04000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
TEXT_TYPE_YELL = 14
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"

# The spec's lines (the Texts table, S:1484-1495).
SPEC_TEXTS = {
    10: ("Who wakes the dreamer? No. No! I was not to be woken!", TEXT_TYPE_YELL),
    11: ("Come, my children!", TEXT_TYPE_YELL),
    12: ("I am awake. And the Nightmare is awake with me.", TEXT_TYPE_YELL),
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "shade_hard_mode.py"):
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


def _text() -> str:
    return FILE.read_text(encoding="utf-8")


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _visual(name: str) -> float:
    """A constant of the package's _visuals.py (no relative imports)."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d6h", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of shade_hard_mode.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", _text(), flags=re.M)
    assert match, name
    return float(match.group(1))


def _header_number(name: str, text: str | None = None) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", text if text is not None else _header())
    assert match, name
    return float(match.group(1))


def _header_ids(prefix: str, base: str) -> dict[str, int]:
    """`<PREFIX>X = <base>.first + n` (the spells, the creatures, the tags)."""
    first = {"kSpellSlice": SPELLS[0], "kCreatureSlice": CREATURES[0], "kTagBlock": 1530}[base]
    return {name: first + int(n) for name, n in
            re.findall(rf"\b({prefix}\w+)\s*=\s*{base}\.first \+ (\d+),", _header())}


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _raw(spell: dict, column: str):
    return (spell.get("raw_overrides") or {}).get(column, 0) or 0


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


def _texts():
    """The file's text list and its comment, read from its source (the file needs the registry to import)."""
    common = load_common()
    src = _text()
    namespace = {"yell": common.yell}
    exec(src[src.index("TEXT_COMMENT ="):], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header_enum(name: str) -> dict[str, int]:
    header = _header()
    start = header.index(f"enum {name}")
    block = header[start:header.index("};", start)]
    return {k: int(v) for k, v in re.findall(r"\b([A-Z][A-Z0-9_]+)\s*=\s*(\d+)", block)}


class SunkShadeHardModeStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = _text()
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        self.assertNotIn("boss_binding(", self.text)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if value in S0_UNITS:
                continue
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            if RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1]:
                self.assertIsNotNone(GAMEOBJECTS, value)
                self.assertTrue(GAMEOBJECTS[0] <= value <= GAMEOBJECTS[1], value)

    def test_the_font_is_s0s_binding(self):
        self.assertEqual(self.common.GO_SCRIPT_NAMES[148512], "go_essence_font_wake")
        font = FONT_CPP.read_text(encoding="utf-8")
        self.assertIn("RegisterDungeonReworkGameObjectAI(go_essence_font_wake, ", font)
        self.assertIn("SetGuidData(DATA_SHADE_HM_TOGGLE, player->GetGUID())", font)
        self.assertIn("IsBotPlayer(player)", font)                     # rule 160: bots never arm


class SunkShadeHardModeHeaderTest(unittest.TestCase):
    """Text checks only (fast): the DT file and the header agree."""

    def test_spell_ids_match_the_header(self):
        header = _header_ids("SPELL_HM_", "kSpellSlice")
        self.assertEqual(len(header), USED)
        self.assertEqual(int(_header_number("kSpellsUsed")), USED)
        self.assertEqual(set(header.values()), set(range(SPELLS[0], SPELLS[0] + USED)))
        for spell_id in header.values():
            self.assertRegex(_text(), rf"\b\w+_{spell_id} = ")
        self.assertEqual(header, {"SPELL_HM_LULL_BAR": LULL_BAR, "SPELL_HM_DRINK_LOOK": DRINK_LOOK,
                                  "SPELL_HM_CLEAVE": CLEAVE, "SPELL_HM_CLEAVE_LOOK": CLEAVE_LOOK,
                                  "SPELL_HM_SUNDER": SUNDER})

    def test_creature_ids_match_the_header(self):
        self.assertEqual(_header_ids("NPC_HM_", "kCreatureSlice"),
                         {"NPC_HM_WYRMKIN": WYRMKIN, "NPC_HM_WANDERER": WANDERER, "NPC_HM_SCALEBANE": SCALEBANE})
        for name, entry in (("NIGHTMARE_WYRMKIN", WYRMKIN), ("NIGHTMARE_WANDERER", WANDERER),
                            ("NIGHTMARE_SCALEBANE", SCALEBANE)):
            self.assertIn(f"{name} = {entry}", _text())

    def test_tags_are_g1s(self):
        self.assertEqual(_header_ids("TAG_HM_", "kTagBlock"), {
            "TAG_HM_BED": 1530, "TAG_HM_LULL": 1531, "TAG_HM_CLEAVE": 1532, "TAG_HM_WANDERER": 1533,
            "TAG_HM_BROOD": 1534, "TAG_HM_HOLDS": 1535, "TAG_HM_LULL_BAR": 1536})

    def test_tune_matches_the_header(self):
        for file_name, header_name in (("LULL_CAST_MS", "kLullCastMs"), ("SUNDER_MS", "kSunderMs"),
                                       ("SUNDER_ARMOR_PCT", "kSunderArmorPct"),
                                       ("SUNDER_MAX_STACKS", "kSunderMaxStacks")):
            self.assertEqual(_file_number(file_name), _header_number(header_name), file_name)
        self.assertGreaterEqual(_file_number("LULL_CAST_MS"), 1500)        # rule 7
        self.assertEqual(int(_file_number("LEVEL")), 50)
        self.assertEqual(int(_file_number("FACTION_SHADE")), 50)

    def test_the_brood_health_matches_the_header(self):
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertEqual(int(re.search(r"kBaseHealthWarrior50 = (\d+);", shared).group(1)), WARRIOR_50_BASE_HEALTH)
        self.assertIn("kSpellsShadeHardMode{ 224160, 224239 }", shared)
        self.assertIn("kCreaturesShadeHardMode{ 302175, 302189 }", shared)
        for modifier, want in (("WYRMKIN_HEALTH_MODIFIER", _header_number("kWyrmkinHealth")),
                               ("WANDERER_HEALTH_MODIFIER", _header_number("kWandererHealth")),
                               ("SCALEBANE_HEALTH_MODIFIER", _header_number("kScalebaneHealth"))):
            built = math.ceil(WARRIOR_50_BASE_HEALTH * _file_number(modifier) - 1e-6)
            self.assertGreaterEqual(built, want, modifier)
            self.assertLessEqual(built, want + 5, modifier)

    def test_the_stage2_body_is_vs(self):
        self.assertEqual(_visual("SH_HM_BODY_CDI"), _header_number("kStage2BodyCdi"))
        self.assertAlmostEqual(_visual("SH_HM_BODY_SCALE"), _header_number("kStage2BodyScale"))


class SunkShadeHardModeDeclarationTest(unittest.TestCase):
    """The package loaded (the registry's rows)."""

    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spells = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = [e for e in reg.creature_template_edits]
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(LULL_BAR, SUNDER + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        for stock in (700, 430, 15284, 11597):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_the_lull_is_the_broods_one_kick(self):
        lull = self.spells[LULL_BAR]
        self.assertEqual(int(lull["cast_time_ms"]), int(_header_number("kLullCastMs")))
        self.assertEqual(int(_raw(lull, "InterruptFlags")), 0x08)
        self.assertEqual(int(_raw(lull, "PreventionType")), 1)
        self.assertEqual(int(lull["school"]), SCHOOL_NATURE)
        self.assertEqual(int(_effect(lull)["type"]), EFFECT_DUMMY)
        # F-1e: V's SH_HM_LULL (7982, hands only); never Sleep's stun-pose SV 87 (banned).
        self.assertEqual(_raw(lull, "SpellVisualID_1"), int(_visual("SH_HM_LULL")))
        self.assertNotEqual(_raw(lull, "SpellVisualID_1"), 87)

    def test_the_cleave(self):
        cleave = self.spells[CLEAVE]
        self.assertEqual(int(cleave["school"]), SCHOOL_NORMAL)
        self.assertEqual(self.scripts, {(CLEAVE, RESOLVE_SCRIPT)})
        sunder = self.spells[SUNDER]
        self.assertTrue(int(sunder["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(sunder["duration_ms"]), int(_header_number("kSunderMs")))
        cut = _effect(sunder)
        self.assertEqual(int(cut["apply_aura"]), AURA_MOD_RESISTANCE_PCT)
        self.assertEqual(int(cut["base_points"]) + int(cut["die_sides"]), -int(_header_number("kSunderArmorPct")))
        self.assertEqual(int(cut["misc_value"]), 1)                     # armor only
        self.assertEqual(int(_raw(sunder, "CumulativeAura")), int(_header_number("kSunderMaxStacks")))
        self.assertEqual(int(sunder["dispel"]), 0)
        for spell in self.spells.values():                              # rule 99: number-free aura text
            aura_text = (spell.get("raw_overrides") or {}).get("AuraDescription_Lang_enUS") or ""
            self.assertIsNone(re.search(r"[0-9$]", str(aura_text)), spell["id"])

    def test_the_looks(self):
        for spell_id, name in ((DRINK_LOOK, "SH_HM_DRINK"), (CLEAVE_LOOK, "SH_HM_CLEAVE")):
            look = self.spells[spell_id]
            self.assertEqual(_raw(look, "SpellVisualID_1"), int(_visual(name)), spell_id)
            self.assertNotIn(int(_effect(look)["type"]), (EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL), spell_id)
        for spell in self.spells.values():
            for column in ("SpellVisualID_1", "SpellVisualID_2"):
                self.assertNotIn(_raw(spell, column), (3643, 247), spell["id"])

    def test_the_creatures(self):
        cpp = CPP.read_text(encoding="utf-8")
        scripts = {WYRMKIN: "npc_shade_hm_wyrmkin_rework", WANDERER: "npc_shade_hm_wanderer_rework",
                   SCALEBANE: "npc_shade_hm_scalebane_rework"}
        self.assertEqual(set(self.creatures), set(scripts))
        self.assertEqual(self.edits, [])                                # no stock row touched
        for entry, script in scripts.items():
            add = self.creatures[entry]
            self.assertEqual(add["ScriptName"], script)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", cpp)
            self.assertEqual(add["AIName"], "")
            self.assertEqual(int(add["faction"]), 50)                   # his stock faction
            self.assertEqual((int(add["minlevel"]), int(add["maxlevel"])), (50, 50))
            self.assertEqual(int(add["rank"]), 1)
            self.assertTrue(int(add["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(add["lootid"]), 0)
            self.assertFalse(int(add["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE)
        self.assertEqual(int(self.creatures[WYRMKIN]["CreatureImmunitiesId"]), 1981)   # the kick table's HM Wyrmkin
        self.assertEqual(int(self.creatures[WANDERER]["CreatureImmunitiesId"]), 0)
        self.assertEqual(int(self.creatures[SCALEBANE]["CreatureImmunitiesId"]), 0)
        looks = {entry: [int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])] for entry in scripts}
        self.assertEqual(looks, {WYRMKIN: [int(_visual("SH_HM_WYRMKIN_CDI"))],
                                 WANDERER: [int(_visual("SH_HM_WANDERER_CDI"))],
                                 SCALEBANE: [int(_visual("SH_HM_SCALEBANE_CDI"))]})
        for local in ("WYRMKIN_CDI =", "WANDERER_CDI =", "SCALEBANE_CDI =", "SV_LULL =", "SV_DRINK =", "SV_CLEAVE ="):
            self.assertNotIn("\n" + local, _text(), local)          # F-1e: V's names, no local copies


class SunkShadeHardModeRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(5709, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";") if s.strip()]
        self.assertEqual(self.statements, rendered)

    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        got = {int(t["group"]): (t["text"], int(t["type"])) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)
        self.assertEqual(_header_enum("WakeTheDreamerTexts"),
                         {"YELL_HM_WAKE": 10, "YELL_HM_BROOD": 11, "YELL_HM_STAGE2": 12})
        last_d6 = int(_header_number("kTextGroupLastD6", D6_HEADER.read_text(encoding="utf-8")))
        self.assertGreater(min(got), last_d6)

    def test_nothing_else_is_touched(self):
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO|UPDATE) `(\w+)`", s).group(1) for s in self.statements}
        self.assertEqual(touched, {"creature_text"})
        self.assertIn("`GroupID` IN (10, 11, 12)", " ".join(self.statements))
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)


if __name__ == "__main__":
    unittest.main()
