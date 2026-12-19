"""
Sunken Temple build D6, the Shade of Eranikus: source/npcs/sunken_temple/shade_of_eranikus.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/ShadeOfEranikusLogic.h, boss_shade_of_eranikus_rework.cpp,
SunkenTempleRework.h) and its SQL rev (rev_shade_of_eranikus_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 5709 once through boss_binding (S0's binding alone), every id it names in the
    reservation's spell, creature or GameObject range sits in its slice (spells 224060-224159, creatures
    302160-302174, GOs none), and _common.py names every entry it binds;
  - the twenty spells sit in the slice and ShadeOfEranikusLogic.h names the same ids at the same count; the tags are
    G1's 1510-1522; the DT constants are the header's Tune;
  - Deep Slumber a 2 s sleep stun (Mechanic 10) with 90% less damage taken; Restless and Slept number-free debuffs;
  - the Nightmare bar must land (InterruptFlags 0), the Roar bar is the one kick (0x08, PreventionType 1);
  - the hits are resolve copies in the spec's schools; the poison the one dispel, a refflat periodic;
  - the looks are V's numbers (the header's Visuals namespace);
  - the creatures: the three adds with the scripts the C++ registers, the header's health on normal; the cloud carrier
    a helper with the invisible look;
  - the texts the spec's, in the header's groups; the SQL rev the smart_scripts and condition deletes and
    creature_text_sql's output, nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_shade_of_eranikus.py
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

FILE = PACKAGE / "shade_of_eranikus.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "ShadeOfEranikusLogic.h"
SHARED_HEADER = MODULE_DIR / "SunkenTempleRework.h"
CPP = MODULE_DIR / "boss_shade_of_eranikus_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_shade_of_eranikus_sunken_temple.sql"

ENTRY = 5709
ENTRIES = {"SHADE_OF_ERANIKUS": ENTRY}
SPELLS = (224060, 224159)
CREATURES = (302160, 302174)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
USED = 20
(CLOUD_LOOK, SLEEP, RESTLESS, RESTLESS_HIT, NIGHTMARE_BAR, NIGHTMARE_HIT, ROAR_BAR, ROAR, ROAR_FEAR, BREATH_LOOK,
 BREATH, CORROSION, SWEEP_LOOK, SWEEP, POISON, POISON_IMPACT, DREAMER_SLEEPS, PULSE, DREAM_RETURNS,
 SLEPT) = range(224060, 224060 + USED)
DREAMWALKER, WHELP, NIGHTMARE_ADD, CLOUD = 302160, 302161, 302162, 302163
WARRIOR_50_BASE_HEALTH = 2215

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
SCHOOL_SHADOW = 32
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_HEAL = 10
AURA_PERIODIC_DAMAGE = 3
AURA_DUMMY = 4
AURA_MOD_FEAR = 7
AURA_MOD_STUN = 12
AURA_MOD_POWER_COST_SCHOOL_PCT = 72
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_RESISTANCE_PCT = 101
MECHANIC_FEAR = 5
MECHANIC_SLEEP = 10
DISPEL_POISON = 4
ATTR0_AURA_IS_DEBUFF = 0x04000000
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
TEXT_TYPE_SAY = 12
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"

# The spec's lines (the Texts table; the emotes' "The Shade of Eranikus" is %s, the waking sleeper Talk's target $n).
SPEC_TEXTS = {
    1: ("%s begins to cast Waking Nightmare. Sleep through it!", TEXT_TYPE_BOSS_EMOTE),
    2: ("You will not wake from this.", TEXT_TYPE_YELL),
    3: ("%s sinks into slumber. Something walks out of his dream!", TEXT_TYPE_BOSS_EMOTE),
    4: ("The dream returns to me.", TEXT_TYPE_YELL),
    5: ("$n wakes, and the nightmare wakes with them.", TEXT_TYPE_BOSS_EMOTE),
    6: ("Ysera... I kept the watch.", TEXT_TYPE_SAY),
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "shade_of_eranikus.py"):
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


def _visual(name: str) -> int:
    """A constant of the package's _visuals.py (no relative imports)."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d6", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of shade_of_eranikus.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", _text(), flags=re.M)
    assert match, name
    return float(match.group(1))


def _header_number(name: str) -> float:
    """A constant of the header: `kName = 3000;` or `kName = 8.f;`."""
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _shared_pair(name: str) -> tuple[float, float]:
    """An NH constant of SunkenTempleRework.h: `kName{ 10, 20 }`."""
    text = SHARED_HEADER.read_text(encoding="utf-8")
    match = re.search(rf"\b{name}\s*\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}}", text)
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _header_spells() -> dict[str, int]:
    """ShadeOfEranikusSpells: `SPELL_SH_X = kSpellSlice.first + n`."""
    return {name: SPELLS[0] + int(n) for name, n in
            re.findall(r"\b(SPELL_SH_\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}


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
    namespace = {"yell": common.yell, "say": common.say, "boss_emote": common.boss_emote,
                 "TEXT_TYPE_BOSS_EMOTE": common.TEXT_TYPE_BOSS_EMOTE}
    exec(src[src.index("TEXT_COMMENT ="):], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header_enum(name: str) -> dict[str, int]:
    header = _header()
    start = header.index(f"enum {name}")
    block = header[start:header.index("};", start)]
    return {k: int(v) for k, v in re.findall(r"\b([A-Z_]+)\s*=\s*(\d+)", block)}


class SunkShadeOfEranikusStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = _text()
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        for const, entry in ENTRIES.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const},", self.text)), 1)
                self.assertIn(f"boss_binding({const}", self.text)
                self.assertIn(entry, self.common.SCRIPT_NAMES)
                self.assertIn(entry, self.common.HEALTH_MODIFIER)
                self.assertIn(entry, self.common.IMMUNITY)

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


class SunkShadeOfEranikusHeaderTest(unittest.TestCase):
    """Text checks only (fast): the DT file and the header agree."""

    def test_spell_ids_match_the_header(self):
        header = _header_spells()
        self.assertEqual(len(header), USED)
        self.assertEqual(int(_header_number("kSpellsUsed")), USED)
        self.assertEqual(set(header.values()), set(range(SPELLS[0], SPELLS[0] + USED)))
        for spell_id in header.values():
            self.assertRegex(_text(), rf"\b\w+_{spell_id} = ")
        self.assertEqual(header["SPELL_SH_NIGHTMARE_BAR"], NIGHTMARE_BAR)
        self.assertEqual(header["SPELL_SH_ROAR_BAR"], ROAR_BAR)
        self.assertEqual(header["SPELL_SH_POISON"], POISON)
        self.assertEqual(header["SPELL_SH_SLEPT"], SLEPT)
        self.assertIn("SPELL_STOCK_PASSIVE_VISUAL = 12535", _header())
        self.assertIn("SPELL_STOCK_THRASH = 8876", _header())

    def test_tune_matches_the_header(self):
        for file_name, header_name in (("SLEEP_MS", "kSleepMs"), ("SLEEP_TAKEN_PCT", "kSleepTakenReductionPct"),
                                       ("RESTLESS_MS", "kRestlessMs"), ("NIGHTMARE_CAST_MS", "kNightmareCastMs"),
                                       ("ROAR_CAST_MS", "kRoarCastMs"), ("ROAR_FEAR_MS", "kRoarFearMs"),
                                       ("CORROSION_MS", "kCorrosionMs"), ("CORROSION_ARMOR_PCT", "kCorrosionArmorPct"),
                                       ("POISON_MS", "kPoisonMs"), ("POISON_TICK_MS", "kPoisonTickMs"),
                                       ("POISON_COST_PCT", "kPoisonCostPct"), ("DREAMER_SLEEP_MS", "kDreamerSleepMs")):
            self.assertEqual(_file_number(file_name), _header_number(header_name), file_name)
        self.assertEqual(_file_number("POISON_TICK_HUNDREDTHS"), _header_number("kPoisonTickPct") * 100)
        self.assertLessEqual(_file_number("SLEEP_MS"), 2000)                       # the 2 s control rule
        self.assertLessEqual(_file_number("ROAR_FEAR_MS"), 2000)
        self.assertGreaterEqual(_file_number("NIGHTMARE_CAST_MS"), 1500)           # rule 7
        self.assertGreaterEqual(_file_number("ROAR_CAST_MS"), 1500)
        self.assertEqual(int(_file_number("LEVEL")), 50)

    def test_the_add_health_matches_the_header(self):
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertEqual(int(re.search(r"kBaseHealthWarrior50 = (\d+);", shared).group(1)), WARRIOR_50_BASE_HEALTH)
        self.assertIn("kSpellsShade{ 224060, 224159 }", shared)
        self.assertIn("kCreaturesShade{ 302160, 302174 }", shared)
        for modifier, want in (("DREAMWALKER_HEALTH_MODIFIER", _shared_pair("kDreamwalker")[0]),
                               ("WHELP_HEALTH_MODIFIER", _header_number("kWhelpHealth")),
                               ("NIGHTMARE_HEALTH_MODIFIER", _header_number("kNightmareAddBase"))):
            built = math.ceil(WARRIOR_50_BASE_HEALTH * _file_number(modifier) - 1e-6)
            self.assertGreaterEqual(built, want, modifier)
            self.assertLessEqual(built, want + 5, modifier)

    def test_the_looks_are_vs(self):
        for name in ("SH_CLOUD", "SH_NIGHTMARE", "SH_ROAR", "SH_TAIL_SWEEP", "SH_SLEEP", "SH_CORROSIVE_BREATH",
                     "SH_POISON_TINT", "SH_POISON_IMPACT", "SH_DREAMWALKER_CDI", "SH_PERSONAL_NIGHTMARE_CDI",
                     "SH_BROOD_CDI"):
            self.assertEqual(_visual(name), _header_number(name), name)
            self.assertRegex(_text(), rf"\b{name}\b", name)

    def test_tags_are_g1s(self):
        tags = dict(re.findall(r"\b(TAG_SH_\w+)\s*=\s*kTagBlock\.first \+ (\d+),", _header()))
        self.assertEqual({name: 1510 + int(n) for name, n in tags.items()}, {
            "TAG_SH_CLOUD": 1510, "TAG_SH_NIGHTMARE_SOAK": 1511, "TAG_SH_ROAR": 1512, "TAG_SH_BREATH": 1513,
            "TAG_SH_SWEEP": 1514, "TAG_SH_DREAMWALKER": 1515, "TAG_SH_WHELP": 1516, "TAG_SH_NIGHTMARE_ADD": 1517,
            "TAG_SH_LIVE": 1518, "TAG_SH_NIGHTMARE": 1519, "TAG_SH_ROAR_BAR": 1520, "TAG_SH_NIGHTMARE_BAR": 1521,
            "TAG_SH_PULSE": 1522})


class SunkShadeOfEranikusDeclarationTest(unittest.TestCase):
    """The package loaded (the registry's rows)."""

    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spells = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CLOUD_LOOK, SLEPT + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        for stock in (12535, 8876, 12884, 11876, 12890):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_deep_slumber(self):
        sleep = self.spells[SLEEP]
        self.assertTrue(int(sleep["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(sleep["duration_ms"]), int(_header_number("kSleepMs")))
        self.assertEqual(int(sleep["mechanic"]), MECHANIC_SLEEP)
        self.assertEqual(int(_effect(sleep, 0)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(_effect(sleep, 0)["mechanic"]), MECHANIC_SLEEP)
        taken = _effect(sleep, 1)
        self.assertEqual(int(taken["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(taken["base_points"]) + int(taken["die_sides"]), -int(_header_number(
            "kSleepTakenReductionPct")))
        self.assertEqual(int(sleep["dispel"]), 0)
        self.assertEqual(_raw(sleep, "SpellVisualID_1"), _visual("SH_SLEEP"))

    def test_restless_and_slept(self):
        for spell_id in (RESTLESS, SLEPT):
            aura = self.spells[spell_id]
            self.assertTrue(int(aura["attributes"]) & ATTR0_AURA_IS_DEBUFF)
            self.assertEqual(int(_effect(aura)["apply_aura"]), AURA_DUMMY)
            self.assertEqual(int(aura["dispel"]), 0)
        self.assertEqual(int(self.spells[RESTLESS]["duration_ms"]), int(_header_number("kRestlessMs")))
        self.assertEqual(int(self.spells[SLEPT]["duration_ms"]), -1)
        self.assertEqual(int(_raw(self.spells[SLEPT], "CumulativeAura")), 255)
        for spell in self.spells.values():                              # rule 99: number-free aura text
            aura_text = (spell.get("raw_overrides") or {}).get("AuraDescription_Lang_enUS") or ""
            self.assertIsNone(re.search(r"[0-9$]", str(aura_text)), spell["id"])

    def test_the_bars(self):
        nightmare = self.spells[NIGHTMARE_BAR]
        self.assertEqual(int(nightmare["cast_time_ms"]), int(_header_number("kNightmareCastMs")))
        self.assertEqual(int(_raw(nightmare, "InterruptFlags")), 0)       # must land
        self.assertEqual(int(nightmare["school"]), SCHOOL_SHADOW)
        self.assertEqual(_raw(nightmare, "SpellVisualID_1"), _visual("SH_NIGHTMARE"))
        roar = self.spells[ROAR_BAR]
        self.assertEqual(int(roar["cast_time_ms"]), int(_header_number("kRoarCastMs")))
        self.assertEqual(int(_raw(roar, "InterruptFlags")), 0x08)         # the one kick
        self.assertEqual(int(_raw(roar, "PreventionType")), 1)
        self.assertEqual(int(_effect(roar)["type"]), EFFECT_DUMMY)
        self.assertEqual(_raw(roar, "SpellVisualID_1"), _visual("SH_ROAR"))

    def test_the_hits_are_resolve_copies(self):
        schools = {RESTLESS_HIT: SCHOOL_NATURE, NIGHTMARE_HIT: SCHOOL_SHADOW, ROAR: SCHOOL_NORMAL,
                   BREATH: SCHOOL_NATURE, SWEEP: SCHOOL_NORMAL, PULSE: SCHOOL_NATURE}
        for spell_id, school in schools.items():
            self.assertEqual(int(self.spells[spell_id]["school"]), school, spell_id)
            self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(self.scripts, {(s, RESOLVE_SCRIPT) for s in schools} | {(POISON, REFFLAT_PERIODIC)})

    def test_the_riders(self):
        fear = self.spells[ROAR_FEAR]
        self.assertEqual(int(fear["duration_ms"]), int(_header_number("kRoarFearMs")))
        self.assertEqual(int(fear["mechanic"]), MECHANIC_FEAR)
        self.assertEqual(int(_effect(fear)["apply_aura"]), AURA_MOD_FEAR)
        corrosion = self.spells[CORROSION]
        self.assertEqual(int(corrosion["duration_ms"]), int(_header_number("kCorrosionMs")))
        cut = _effect(corrosion)
        self.assertEqual(int(cut["apply_aura"]), AURA_MOD_RESISTANCE_PCT)
        self.assertEqual(int(cut["base_points"]) + int(cut["die_sides"]), -int(_header_number("kCorrosionArmorPct")))
        self.assertEqual(int(cut["misc_value"]), 1)                     # armor only
        self.assertEqual(int(corrosion["dispel"]), 0)

    def test_the_poison(self):
        poison = self.spells[POISON]
        self.assertEqual(int(poison["dispel"]), DISPEL_POISON)          # the one dispel
        self.assertEqual(int(poison["duration_ms"]), int(_header_number("kPoisonMs")))
        tick = _effect(poison, 0)
        self.assertEqual(int(tick["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(tick["amplitude"]), int(_header_number("kPoisonTickMs")))
        hundredths = int(_header_number("kPoisonTickPct") * 100)
        self.assertEqual(int(tick["base_points"]) + int(tick["die_sides"]), hundredths)
        self.assertEqual(int(_raw(poison, "EffectMiscValueB_1")), hundredths)
        cost = _effect(poison, 1)
        self.assertEqual(int(cost["apply_aura"]), AURA_MOD_POWER_COST_SCHOOL_PCT)
        self.assertEqual(int(cost["base_points"]) + int(cost["die_sides"]), int(_header_number("kPoisonCostPct")))
        self.assertEqual(_raw(poison, "SpellVisualID_1"), _visual("SH_POISON_TINT"))
        self.assertEqual(_raw(self.spells[POISON_IMPACT], "SpellVisualID_1"), _visual("SH_POISON_IMPACT"))

    def test_the_looks(self):
        for spell_id, name in ((CLOUD_LOOK, "SH_CLOUD"), (BREATH_LOOK, "SH_CORROSIVE_BREATH"),
                               (SWEEP_LOOK, "SH_TAIL_SWEEP"), (DREAMER_SLEEPS, "SH_SLEEP")):
            look = self.spells[spell_id]
            self.assertEqual(_raw(look, "SpellVisualID_1"), _visual(name), spell_id)
            self.assertNotIn(int(_effect(look)["type"]), (EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL), spell_id)
        self.assertEqual(int(self.spells[CLOUD_LOOK]["duration_ms"]), -1)
        self.assertEqual(int(self.spells[DREAMER_SLEEPS]["duration_ms"]), int(_header_number("kDreamerSleepMs")))
        heal = self.spells[DREAM_RETURNS]
        self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL)
        self.assertEqual(int(_effect(heal)["base_points"]), 0)          # the script's amount
        for spell in self.spells.values():
            for column in ("SpellVisualID_1", "SpellVisualID_2"):
                self.assertNotIn(_raw(spell, column), (3643, 247), spell["id"])

    def test_the_creatures(self):
        cpp = CPP.read_text(encoding="utf-8")
        scripts = {DREAMWALKER: "npc_lumbering_dreamwalker_rework", WHELP: "npc_shade_nightmare_whelp_rework",
                   NIGHTMARE_ADD: "npc_shade_personal_nightmare_rework"}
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
        cloud = self.creatures[CLOUD]
        self.assertEqual(cloud["ScriptName"], "")
        self.assertTrue(int(cloud["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE)
        self.assertTrue(int(cloud["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        looks = {entry: [int(m["CreatureDisplayID"]) for m in self.models.get(entry, [])]
                 for entry in (DREAMWALKER, WHELP, NIGHTMARE_ADD, CLOUD)}
        self.assertEqual(looks, {DREAMWALKER: [_visual("SH_DREAMWALKER_CDI")], WHELP: [_visual("SH_BROOD_CDI")],
                                 NIGHTMARE_ADD: [_visual("SH_PERSONAL_NIGHTMARE_CDI")],
                                 CLOUD: [_visual("DISPLAY_INVISIBLE_STALKER")]})
        self.assertEqual(set(self.creatures), {DREAMWALKER, WHELP, NIGHTMARE_ADD, CLOUD})
        header = _header()
        for name, entry in (("NPC_SH_DREAMWALKER", DREAMWALKER), ("NPC_SH_WHELP", WHELP),
                            ("NPC_SH_NIGHTMARE", NIGHTMARE_ADD), ("NPC_SH_CLOUD", CLOUD)):
            self.assertRegex(header, rf"\b{name}\s*= kCreatureSlice\.first \+ {entry - CREATURES[0]},")

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[ENTRY]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_shade_of_eranikus_rework")
        self.assertEqual(e["AIName"], "")
        self.assertNotIn(ENTRY, self.creatures)
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)


class SunkShadeOfEranikusRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_stock_smartai_goes(self):
        self.assertEqual(self.statements[0], "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = "
                                             "5709 AND `id` BETWEEN 0 AND 7")
        self.assertEqual(self.statements[1], "DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND "
                                             "`SourceGroup` = 7 AND `SourceEntry` = 5709 AND `SourceId` = 0 AND "
                                             "`ConditionTypeOrReference` = 13")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";") if s.strip()]
        self.assertEqual(self.statements[2:], rendered)

    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        got = {int(t["group"]): (t["text"], int(t["type"])) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)
        groups = _header_enum("ShadeOfEranikusTexts")
        self.assertEqual(groups, {"YELL_SH_AGGRO": 0, "EMOTE_SH_NIGHTMARE": 1, "YELL_SH_NIGHTMARE": 2,
                                  "EMOTE_SH_SLEEPS": 3, "YELL_SH_DREAM_RETURNS": 4, "EMOTE_SH_SLEEPER_WAKES": 5,
                                  "SAY_SH_DEATH": 6})
        want = {"YELL": TEXT_TYPE_YELL, "EMOTE": TEXT_TYPE_BOSS_EMOTE, "SAY": TEXT_TYPE_SAY}
        for name, group in groups.items():
            if group:
                self.assertEqual(got[group][1], want[name.split("_")[0]], name)
        self.assertLessEqual(max(got), int(_header_number("kTextGroupLastD6")))

    def test_nothing_else_is_touched(self):
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO|UPDATE) `(\w+)`", s).group(1) for s in self.statements}
        self.assertEqual(touched, {"smart_scripts", "conditions", "creature_text"})
        self.assertNotIn("`GroupID` IN (0", " ".join(self.statements))  # the stock pull yell stays
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)

    def test_the_insert_column_count(self):
        inserts = [s for s in self.statements if s.startswith("INSERT INTO `creature_text` ")]
        self.assertEqual(len(inserts), 1)
        match = re.match(r"INSERT INTO `creature_text` \(([^)]*)\) VALUES (.*)$", inserts[0])
        self.assertTrue(match)
        self.assertEqual(len(match.group(1).split(",")), 13)                   # the live table's 13 columns
        rows = re.findall(r"\((5709, .*?'Shade of Eranikus \(Sunken Temple build D6\)')\)", match.group(2))
        self.assertEqual(len(rows), 6)
        for row in rows:
            self.assertEqual(len(re.findall(r"\s*('(?:[^']|'')*'|[^,']+)", row)), 13)


if __name__ == "__main__":
    unittest.main()
