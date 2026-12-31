"""
Sunken Temple build D4, Jammal'an and Ogom: source/npcs/sunken_temple/jammalan_ogom.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/JammalanOgomLogic.h, boss_jammalan_ogom_rework.cpp) and its SQL rev
(data/sql/updates/pending_db_world/rev_jammalan_ogom_sunken_temple.sql).

Checks:
  - the file binds 5710, 5711 once each through boss_binding; every id it names in the reservation's spell, creature or
    GameObject range sits in its slice (spells 223860-223959, creatures 302145-302149, GOs none); _common.py names
    every entry it binds;
  - the 28 spells sit at the header's ids (JammalanOgomSpells: kSpellSlice.first + n) and count;
  - the header's Tune numbers agree with the file's (casts, DoTs, durations vs the script's clocks: RB-153), and the
    header's Look ids with the file's _visuals constants;
  - Smite and Shadow Bolt are kickable bars; the Scream, the Storm, the devouring and Mass Penance are not; the hits
    are resolve copies; the DoTs tick through the kit's percent script (Magic or Curse as the dispel table says);
    Hammers is a Magic stun; Devoured stacks with no design cap;
  - the SQL rev: the stock SmartAI rows (5710 0-14, 5711 0-3) and their two conditions, the texts as
    creature_text_sql renders them (whitespace aside); the text groups are the C++ enums'.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_jammalan_ogom.py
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
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "JammalanOgomLogic.h"
CPP = MODULE_DIR / "boss_jammalan_ogom_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_jammalan_ogom_sunken_temple.sql"
FILE = PACKAGE / "jammalan_ogom.py"

ENTRIES = {"JAMMALAN": 5710, "OGOM": 5711}
SPELLS = (223860, 223959)
CREATURES = (302145, 302149)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
USED = 29

SCHOOL_HOLY = 2
SCHOOL_SHADOW = 32
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
EFFECT_PERSISTENT_AREA_AURA = 27
EFFECT_WEAPON_PERCENT_DAMAGE = 31
AURA_PERIODIC_DAMAGE = 3
AURA_DUMMY = 4
AURA_MOD_FEAR = 7
AURA_MOD_STUN = 12
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
ATTR1_IS_CHANNELED = 0x4
ATTR2_CAN_TARGET_DEAD = 0x1
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
DISPEL_MAGIC = 1
DISPEL_CURSE = 2
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "jammalan_ogom.py"):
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
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d4", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of jammalan_ogom.py."""
    match = re.search(rf"^{name}\s*=\s*(-?[\d.]+)", _text(), flags=re.M)
    assert match, name
    return float(match.group(1))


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


def _header_spells() -> dict[str, int]:
    """JammalanOgomSpells: `SPELL_X = kSpellSlice.first + n`."""
    return {name: SPELLS[0] + int(n) for name, n in
            re.findall(r"\b(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


def _texts():
    """The file's text lists and their comments, read from its source (the file needs the registry)."""
    common = load_common()
    src = _text()
    start = src.index("JAMMALAN_TEXT_COMMENT =")
    end = src.index("# --- helpers")
    namespace = {"yell": common.yell, "say": common.say, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _cpp_enum(name: str) -> dict[str, int]:
    cpp = CPP.read_text(encoding="utf-8")
    start = cpp.index(f"enum {name}")
    block = cpp[start:cpp.index("};", start)]
    return {k: int(v) for k, v in re.findall(r"\b([A-Z_]+)\s*=\s*(\d+)", block)}


class SunkJammalanOgomTextTest(unittest.TestCase):
    """Text checks only (fast)."""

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

    def test_spell_ids_match_the_header(self):
        header = _header_spells()
        self.assertEqual(len(header), USED)
        self.assertEqual(int(_header_number("kSpellsUsed")), USED)
        self.assertEqual(int(_file_number("SPELLS_USED")), USED)
        for name, spell_id in header.items():
            self.assertEqual(int(_file_number(name)), spell_id, name)

    def test_tune_matches_the_header(self):
        for file_name, header_name in (("SMITE_CAST_MS", "kSmiteCastMs"), ("BOLT_CAST_MS", "kBoltCastMs"),
                                       ("NOVA_RADIUS_YD", "kNovaRadiusYd"), ("HOLY_FIRE_MS", "kHolyFireMs"),
                                       ("HOLY_FIRE_TICK_MS", "kHolyFireTickMs"), ("WEAKNESS_MS", "kWeaknessMs"),
                                       ("WEAKNESS_TICK_MS", "kWeaknessTickMs"),
                                       ("WEAKNESS_HUNDREDTHS", "kWeaknessHundredths"),
                                       ("WEAKNESS_DAMAGE_DONE_PCT", "kWeaknessDamageDonePct"),
                                       ("DEVOUR_CAST_MS", "kDevourCastMs"), ("SERMON_TICK_MS", "kSermonTickMs"),
                                       ("SCREAM_CAST_MS", "kScreamCastMs"), ("SCREAM_FEAR_MS", "kScreamFearMs"),
                                       ("PENANCE_MS", "kPenanceMs"), ("HOLY_STRIKE_MS", "kHolyStrikeMs"),
                                       ("HOLY_STRIKE_TAKEN_PCT", "kHolyStrikeTakenPct"),
                                       ("HOLY_STRIKE_WEAPON_PCT", "kHolyStrikeWeaponPct"),
                                       ("CONSECRATION_RADIUS_YD", "kConsecrationRadiusYd"),
                                       ("CONSECRATION_MS", "kConsecrationMs"), ("STORM_CAST_MS", "kStormCastMs"),
                                       ("HAMMER_MS", "kHammerMs"), ("DEVOURED_PCT", "kDevouredDamagePct")):
            self.assertEqual(_file_number(file_name), _header_number(header_name), file_name)
        for file_names, header_name in ((("HOLY_FIRE_HUNDREDTHS", "HOLY_FIRE_HUNDREDTHS_HEROIC"),
                                         "kHolyFireHundredths"),
                                        (("SERMON_HUNDREDTHS", "SERMON_HUNDREDTHS_HEROIC"), "kSermonHundredths"),
                                        (("SERMON_MS", "SERMON_MS_HEROIC"), "kSermonMs")):
            normal, heroic = _header_pair(header_name)
            self.assertEqual(_file_number(file_names[0]), normal, header_name)
            self.assertEqual(_file_number(file_names[1]), heroic, header_name)
        # RB-153: the Nova look spans the warning and the circle.
        self.assertEqual(_file_number("NOVA_LOOK_MS"), _header_number("kNovaWarnMs") +
                         _header_number("kNovaLingerMs"))
        # The visuals of the header's Look namespace.
        for v_name, header_name in (("JO_SMITE", "kSmite"), ("JO_NOVA_ZONE", "kNovaZone"),
                                    ("JO_HOLY_FIRE", "kHolyFire"), ("JO_HOLY_FIRE_TINT", "kGoldTint"),
                                    ("JO_OGOM_TINT", "kGoldTint"), ("JO_CURSE_OF_AGONY", "kCurse"),
                                    ("JO_DRAIN_SOUL", "kDrainSoul"), ("JO_CANNIBALIZE", "kCannibalize"),
                                    ("JO_SHADOW_WORD_PAIN", "kShadowWordPain"), ("JO_PSYCHIC_SCREAM", "kScreamRing"),
                                    ("JO_PENANCE", "kPenance"), ("JO_PENANCE_BOLT", "kPenanceBolt"),
                                    ("JO_CONSECRATION", "kConsecration"),
                                    ("JO_DIVINE_STORM", "kDivineStorm"), ("JO_HAMMER_OF_JUSTICE", "kHammer"),
                                    ("JO_SHADOWFORM", "kShadowform")):
            self.assertEqual(_visual(v_name), _header_number(header_name), v_name)

    def test_tags_are_g1s(self):
        tags = dict(re.findall(r"\b(TAG_\w+)\s*=\s*kTagBlock\.first \+ (\d+),", _header()))
        self.assertEqual({name: 1470 + int(n) for name, n in tags.items()}, {
            "TAG_HOLY_NOVA": 1470, "TAG_SMITE": 1471, "TAG_SCREAM": 1472, "TAG_CONSECRATION": 1473,
            "TAG_STORM": 1474, "TAG_KILL_ORDER": 1475, "TAG_DISPELS": 1476, "TAG_SCRIPTED": 1477,
            "TAG_DEVOURED": 1478})


class SunkJammalanOgomDeclarationTest(unittest.TestCase):
    """The package loaded (the registry's rows)."""

    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}

    def test_the_spells(self):
        self.assertEqual(sorted(self.spells), list(range(SPELLS[0], SPELLS[0] + USED)))

    def test_the_bars(self):
        for spell_id, kickable, cast_ms in ((223860, True, 2000), (223866, True, 2000), (223873, False, 2500),
                                            (223881, False, 2000), (223869, False, 4000), (223870, False, 4000)):
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), cast_ms, spell_id)
            self.assertEqual(_raw(bar, "InterruptFlags"), 15 if kickable else 0, spell_id)
            self.assertEqual(_raw(bar, "PreventionType"), 1 if kickable else 0, spell_id)
        for spell_id in (223869, 223870):     # the devouring targets the corpse
            self.assertTrue(_raw(self.spells[spell_id], "AttributesEx2") & ATTR2_CAN_TARGET_DEAD)
        penance = self.spells[223876]
        self.assertTrue(_raw(penance, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(int(penance["duration_ms"]), 3000)
        self.assertEqual(_raw(penance, "ChannelInterruptFlags"), 0)
        self.assertEqual(_raw(penance, "InterruptFlags"), 0)

    def test_the_hits_are_resolve_copies(self):
        for spell_id, school in ((223861, SCHOOL_HOLY), (223862, SCHOOL_HOLY), (223863, SCHOOL_HOLY),
                                 (223867, SCHOOL_SHADOW), (223877, SCHOOL_HOLY), (223880, SCHOOL_HOLY),
                                 (223883, SCHOOL_HOLY)):
            hit = self.spells[spell_id]
            self.assertEqual(int(hit["school"]), school, spell_id)
            self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)

    def test_the_dots(self):
        for spell_id, dispel, duration, bp, heroic in ((223865, DISPEL_MAGIC, 12000, 400, 600),
                                                       (223868, DISPEL_CURSE, 16000, 400, 400),
                                                       (223871, DISPEL_MAGIC, 16000, 300, 300),
                                                       (223872, DISPEL_MAGIC, 20000, 600, 600)):
            dot = self.spells[spell_id]
            self.assertEqual(int(dot["dispel"]), dispel, spell_id)
            self.assertEqual(int(dot["duration_ms"]), duration, spell_id)
            tick = _effect(dot, 0)
            self.assertEqual(int(tick["apply_aura"]), AURA_PERIODIC_DAMAGE, spell_id)
            self.assertEqual(int(tick["base_points"]), bp, spell_id)
            self.assertEqual(int(tick["amplitude"]), 2000, spell_id)
            self.assertEqual(_raw(dot, "EffectMiscValueB_1"), heroic, spell_id)
            self.assertIn((spell_id, "spell_dungeon_refflat_periodic"), self.scripts)
            self.assertTrue(_raw(dot, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
        weakness = _effect(self.spells[223868], 1)
        self.assertEqual(int(weakness["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(weakness["base_points"]), -25)

    def test_the_auras(self):
        fear = self.spells[223874]
        self.assertEqual(int(_effect(fear)["apply_aura"]), AURA_MOD_FEAR)
        self.assertEqual(int(fear["duration_ms"]), 2000)
        self.assertEqual(int(fear["dispel"]), 0)
        hammer = self.spells[223884]
        self.assertEqual(int(_effect(hammer)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(hammer["dispel"]), DISPEL_MAGIC)
        self.assertEqual(int(hammer["duration_ms"]), 2000)
        strike = self.spells[223878]
        self.assertEqual(int(strike["school"]), SCHOOL_HOLY)
        self.assertEqual(int(_effect(strike, 0)["type"]), EFFECT_WEAPON_PERCENT_DAMAGE)
        taken = _effect(strike, 1)
        self.assertEqual(int(taken["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(taken["base_points"]), 50)
        self.assertEqual(int(taken["misc_value"]), SCHOOL_HOLY)
        self.assertEqual(int(strike["duration_ms"]), 30000)
        devoured = self.spells[223885]
        self.assertEqual(int(_effect(devoured)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_effect(devoured)["base_points"]), 20)
        self.assertEqual(_raw(devoured, "CumulativeAura"), 255)
        for spell_id, radius, duration in ((223864, 6.0, 14000), (223879, 10.0, 60000)):
            look = self.spells[spell_id]
            self.assertEqual(int(_effect(look)["type"]), EFFECT_PERSISTENT_AREA_AURA, spell_id)
            self.assertAlmostEqual(float(_effect(look)["radius_yards"]), radius)
            self.assertEqual(int(look["duration_ms"]), duration, spell_id)

    def test_the_penance_bolt_is_a_look_only(self):
        bolt = self.spells[223888]
        self.assertEqual(int(_effect(bolt)["type"]), EFFECT_DUMMY)
        self.assertEqual(_raw(bolt, "SpellVisualID_1"), _visual("JO_PENANCE_BOLT"))

    def test_no_do_not_wire_visuals(self):
        for spell in self.spells.values():
            for column in ("SpellVisualID_1", "SpellVisualID_2"):
                self.assertNotIn(_raw(spell, column), (3643, 247), spell["id"])


class SunkJammalanOgomRevTest(unittest.TestCase):
    def test_the_sql_rev(self):
        common, ns = _texts()
        statements = _statements(SQL_REV)
        joined = " ".join(statements)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5710 AND `id` BETWEEN "
                      "0 AND 14", joined)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5711 AND `id` BETWEEN "
                      "0 AND 3", joined)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 15 AND "
                      "`SourceEntry` = 5710 AND `SourceId` = 0", joined)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 4 AND "
                      "`SourceEntry` = 5711 AND `SourceId` = 0", joined)
        for entry, texts, comment in ((5710, ns["JAMMALAN_TEXTS"], ns["JAMMALAN_TEXT_COMMENT"]),
                                      (5711, ns["OGOM_TEXTS"], ns["OGOM_TEXT_COMMENT"])):
            rendered = [" ".join(s.split()) for s in common.creature_text_sql(entry, texts, comment).split(";")
                        if s.strip()]
            self.assertTrue(rendered)
            for statement in rendered:
                self.assertIn(statement, statements)
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO|UPDATE) `(\w+)`", s).group(1) for s in statements}
        self.assertEqual(touched, {"smart_scripts", "conditions", "creature_text"})

    def test_the_texts(self):
        _, ns = _texts()
        for enum, texts in (("JammalanTexts", ns["JAMMALAN_TEXTS"]), ("OgomTexts", ns["OGOM_TEXTS"])):
            groups = _cpp_enum(enum)
            self.assertEqual({int(t["group"]) for t in texts}, set(groups.values()), enum)
            types = {int(t["group"]): int(t["type"]) for t in texts}
            for name, group in groups.items():
                want = {"YELL": TEXT_TYPE_YELL, "EMOTE": TEXT_TYPE_BOSS_EMOTE}[name.split("_")[0]]
                self.assertEqual(types[group], want, name)
            for t in texts:
                if int(t["type"]) == TEXT_TYPE_BOSS_EMOTE:
                    self.assertTrue(str(t["text"]).startswith(("%s ", "%s'")))


if __name__ == "__main__":
    unittest.main()
