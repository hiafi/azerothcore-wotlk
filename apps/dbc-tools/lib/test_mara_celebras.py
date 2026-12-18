"""
Maraudon build WP-D5, Celebras the Cursed: source/npcs/maraudon/celebras_the_cursed.py against its C++
(modules/mod-dungeon-bosses src/Maraudon/CelebrasLogic.h, boss_celebras_the_cursed_rework.cpp, MaraudonRework.h) and
its SQL rev (data/sql/updates/pending_db_world/rev_celebras_maraudon.sql).

Checks:
  - the file binds 12225 once through boss_binding; every id it names in the spell or creature reservation sits in
    its slices (222550-222619, 302060-302069);
  - the twenty spells sit at the header's ids (CelebrasSpells: kSpellSlice.first + n) and count;
  - the header's Tune numbers agree with the file's (the bars, the channels, the roots, Lucid, Vigor, the heal);
  - Wrath and both Twisted Tranquility channels are kickable (the channels: ChannelInterruptFlags interrupt,
    PreventionType silence, channeled); the roots bar is not (and Physical); the hits are resolve copies;
  - the roots: Magic, a root and the kit's percent ticks (2%, heroic 5% in EffectMiscValueB);
  - the creatures: the treants' binding (13743), the friendly spirit 302060 and the heroic Shade 302061 with the
    scripts the C++ registers, their models; no kneel (68442) and no Redeemed summon in D5's files;
  - the SQL rev: the stock SmartAI rows 0-3 (row 4 kept), the guards' standing spawns (guid and id), the texts as
    creature_text_sql renders them (whitespace aside); the text groups are the C++ enum's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_celebras.py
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
from lib.test_mara_npcs import PACKAGE, load_common  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon"
HEADER = MODULE_DIR / "CelebrasLogic.h"
CPP = MODULE_DIR / "boss_celebras_the_cursed_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_celebras_maraudon.sql"
FILE = PACKAGE / "celebras_the_cursed.py"

ENTRY = 12225
TREANT = 13743
SPIRIT = 302060
SHADE = 302061
SPELLS = (222550, 222619)
CREATURES = (302060, 302069)
RESERVATION_SPELLS = (222300, 223099)
RESERVATION_CREATURES = (302020, 302119)
SLICE = range(SPELLS[0], SPELLS[1] + 1)

SCHOOL_NORMAL = 1
SCHOOL_NATURE = 8
SCHOOL_SHADOW = 32
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_DUMMY = 3
EFFECT_APPLY_AURA = 6
EFFECT_HEAL_PCT = 136
AURA_PERIODIC_DAMAGE = 3
AURA_DUMMY = 4
AURA_MOD_ROOT = 26
AURA_MOD_DECREASE_SPEED = 33
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
ATTR1_IS_CHANNELED = 0x4
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_INSTANCE_BIND = 0x1
FLAGS_EXTRA_NO_XP = 0x40
TEXT_TYPE_SAY = 12
TEXT_TYPE_YELL = 14
TEXT_TYPE_BOSS_EMOTE = 41


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "maraudon"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "celebras_the_cursed.py"):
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
    """A constant of the package's _visuals.py (no relative imports), the names this boss file imports."""
    spec = importlib.util.spec_from_file_location("mara_visuals_for_d5", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _file_number(name: str) -> float:
    """A module-level `NAME = <number>` of celebras_the_cursed.py."""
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
    """CelebrasSpells: `SPELL_X = kSpellSlice.first + n`."""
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
    """The file's TEXTS / SPIRIT_TEXTS and their comments, read from its source (the file needs the registry)."""
    common = load_common()
    src = _text()
    start = src.index("TEXT_COMMENT =")
    end = src.index("# --- the treants")
    namespace = {"yell": common.yell, "say": common.say, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _cpp_enum(name: str) -> dict[str, int]:
    cpp = CPP.read_text(encoding="utf-8")
    start = cpp.index(f"enum {name}")
    block = cpp[start:cpp.index("};", start)]
    return {k: int(v) for k, v in re.findall(r"\b([A-Z_]+)\s*=\s*(\d+)", block)}


class MaraCelebrasTextTest(unittest.TestCase):
    """Text checks only (fast)."""

    @classmethod
    def setUpClass(cls):
        cls.text = _text()
        cls.common = load_common()

    def test_binds_the_boss_once(self):
        self.assertIn("CELEBRAS = 12225", self.text)
        self.assertEqual(len(re.findall(r"creature_template_columns\(CELEBRAS,", self.text)), 1)
        self.assertIn("boss_binding(CELEBRAS", self.text)
        self.assertIn(ENTRY, self.common.SCRIPT_NAMES)
        self.assertIn(ENTRY, self.common.HEALTH_MODIFIER)
        self.assertIn(ENTRY, self.common.IMMUNITY)
        self.assertEqual(len(re.findall(r"creature_template_columns\(CORRUPT_FORCE,", self.text)), 1)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)

    def test_spell_ids_match_the_header(self):
        header = _header_spells()
        self.assertEqual(len(header), 20)
        self.assertEqual(int(_header_number("kSpellsUsed")), len(header))
        self.assertEqual(int(_file_number("SPELLS_USED")), len(header))
        for name, spell_id in header.items():
            self.assertEqual(int(_file_number(name)), spell_id, name)
        self.assertIn("NPC_SPIRIT_OF_CELEBRAS  = kCreatureSlice.first + 0", _header())
        self.assertIn("NPC_SHADE_OF_THE_CURSE  = kCreatureSlice.first + 1", _header())
        self.assertEqual(int(_file_number("SPIRIT")), SPIRIT)
        self.assertEqual(int(_file_number("SHADE")), SHADE)

    def test_tune_matches_the_header(self):
        for file_name, header_name in (("WRATH_CAST_MS", "kWrathCastMs"), ("ROOTS_CAST_MS", "kRootsCastMs"),
                                       ("ROOTS_MS", "kRootsMs"), ("ROOTS_TICK_MS", "kRootsTickMs"),
                                       ("TWISTED_MS", "kTwistedMs"), ("TWISTED_SLOW_PCT", "kTwistedSlowPct"),
                                       ("TWISTED_SLOW_MS", "kTwistedSlowMs"),
                                       ("SPIRIT_CHANNEL_MS", "kSpiritChannelMs"), ("HEAL_PCT", "kHealPct"),
                                       ("LUCID_MS", "kLucidMs"), ("LUCID_TAKEN_PCT", "kLucidTakenPct"),
                                       ("VIGOR_PCT", "kVigorPctPerStack"), ("VIGOR_CAP", "kVigorCap")):
            self.assertEqual(_file_number(file_name), _header_number(header_name), file_name)
        normal, heroic = _header_pair("kRootsHundredthsPerTick")
        self.assertEqual(_file_number("ROOTS_HUNDREDTHS"), normal)
        self.assertEqual(_file_number("ROOTS_HUNDREDTHS_HEROIC"), heroic)
        # The visuals of the header's Look namespace.
        for v_name, header_name in (("CE_BEAM", "kBeam"), ("CE_WRATH", "kWrath"), ("CE_ROOTS", "kRoots"),
                                    ("CE_CALM", "kCalm"), ("CE_SPIRIT", "kSpirit"), ("CE_SHADOW", "kShadow"),
                                    ("CE_RISE", "kRise"), ("CE_TRANQUILITY", "kTranquility"),
                                    ("CE_SPIRIT_CDI", "kSpiritDisplay"), ("CE_BODY_CDI", "kShadeDisplay")):
            self.assertEqual(_visual(v_name), _header_number(header_name), v_name)

    def test_no_kneel_and_no_redeemed_summon(self):
        for path in (FILE, HEADER, CPP, SQL_REV):
            text = path.read_text(encoding="utf-8")
            self.assertNotIn("68442,", text, path.name)
            self.assertNotIn("SummonCreature(13716", text, path.name)


class MaraCelebrasDeclarationTest(unittest.TestCase):
    """The package loaded (the registry's rows)."""

    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        cls.registered = set(re.findall(r"RegisterDungeonReworkCreatureAI\((\w+),", CPP.read_text(encoding="utf-8")))

    def test_twenty_spells(self):
        self.assertEqual(sorted(self.spells), list(range(222550, 222570)))

    def test_the_kickable_casts(self):
        wrath = self.spells[222550]
        self.assertEqual(int(wrath["cast_time_ms"]), 2000)
        self.assertEqual(_raw(wrath, "InterruptFlags"), 15)
        self.assertEqual(_raw(wrath, "PreventionType"), 1)
        for spell_id in (222552, 222555):
            channel = self.spells[spell_id]
            self.assertEqual(channel["name"], "Twisted Tranquility")
            self.assertTrue(_raw(channel, "AttributesEx") & ATTR1_IS_CHANNELED)
            self.assertEqual(_raw(channel, "ChannelInterruptFlags"), 0x08)
            self.assertEqual(_raw(channel, "PreventionType"), 1)
            self.assertEqual(int(channel["duration_ms"]), 6000)
            self.assertEqual(_raw(channel, "SpellVisualID_1"), 94173)
        roots_bar = self.spells[222556]
        self.assertEqual(int(roots_bar["cast_time_ms"]), 1500)
        self.assertEqual(_raw(roots_bar, "InterruptFlags"), 0)
        self.assertEqual(int(roots_bar["school"]), SCHOOL_NORMAL)    # a Wrath kick's Nature lockout never holds it

    def test_the_hits_are_resolve_copies(self):
        for spell_id, school in ((222551, SCHOOL_NATURE), (222553, SCHOOL_NATURE), (222558, SCHOOL_SHADOW),
                                 (222559, SCHOOL_SHADOW)):
            hit = self.spells[spell_id]
            self.assertEqual(int(hit["school"]), school, spell_id)
            self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertIn((spell_id, "spell_boss_mechanics_resolve"), self.scripts)
            self.assertTrue(_raw(hit, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)

    def test_the_roots(self):
        roots = self.spells[222557]
        self.assertEqual(int(roots["dispel"]), 1)
        self.assertEqual(int(roots["duration_ms"]), 6000)
        tick = _effect(roots, 0)
        self.assertEqual(int(tick["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(tick["base_points"]), 200)
        self.assertEqual(int(tick["amplitude"]), 2000)
        self.assertEqual(_raw(roots, "EffectMiscValueB_1"), 500)
        self.assertEqual(int(_effect(roots, 1)["apply_aura"]), AURA_MOD_ROOT)
        self.assertIn((222557, "spell_dungeon_refflat_periodic"), self.scripts)
        self.assertTrue(_raw(roots, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)

    def test_the_auras(self):
        slow = self.spells[222554]
        self.assertEqual(int(_effect(slow)["apply_aura"]), AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(slow["duration_ms"]), 3000)
        lucid = self.spells[222560]
        self.assertEqual(int(_effect(lucid)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(_effect(lucid)["base_points"]), 30)
        self.assertEqual(_raw(lucid, "SpellVisualID_1"), 94012)
        for spell_id, stacks in ((222562, 5), (222563, 255)):
            vigor = self.spells[spell_id]
            self.assertEqual(int(_effect(vigor)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
            self.assertEqual(int(_effect(vigor)["base_points"]), 10)
            self.assertEqual(_raw(vigor, "CumulativeAura"), stacks)
        tranq = self.spells[222564]
        self.assertTrue(_raw(tranq, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(int(tranq["duration_ms"]), 10000)
        self.assertEqual(_raw(tranq, "SpellVisualID_1"), 11144)
        heal = self.spells[222565]
        self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL_PCT)
        self.assertEqual(int(_effect(heal)["base_points"]), 3)

    def test_the_creatures(self):
        treant = self.edits[TREANT]
        self.assertEqual(treant["ScriptName"], "npc_corrupt_force_rework")
        self.assertEqual(treant["AIName"], "")
        self.assertEqual(int(treant["minlevel"]), 46)
        self.assertIn("npc_corrupt_force_rework", self.registered)

        spirit = self.creatures[SPIRIT]
        self.assertEqual(spirit["name"], "Spirit of Celebras")
        self.assertEqual(spirit["ScriptName"], "npc_spirit_of_celebras_rework")
        self.assertIn("npc_spirit_of_celebras_rework", self.registered)
        self.assertEqual(int(spirit["faction"]), 35)
        self.assertEqual(int(spirit["RegenHealth"]), 0)
        self.assertTrue(int(spirit["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(self.models[SPIRIT]["CreatureDisplayID"]), 13715)

        shade = self.creatures[SHADE]
        self.assertEqual(shade["name"], "Shade of the Curse")
        self.assertEqual(shade["ScriptName"], "npc_shade_of_the_curse_rework")
        self.assertIn("npc_shade_of_the_curse_rework", self.registered)
        self.assertEqual(int(shade["faction"]), 90)
        self.assertEqual(int(shade["minlevel"]), 60)
        self.assertEqual(int(shade["CreatureImmunitiesId"]), 0)     # stun, silence and kick land
        self.assertFalse(int(shade["flags_extra"]) & FLAGS_EXTRA_INSTANCE_BIND)
        self.assertEqual(int(shade["lootid"]), 0)
        self.assertEqual(int(self.models[SHADE]["CreatureDisplayID"]), 12350)
        self.assertAlmostEqual(float(self.models[SHADE]["DisplayScale"]), 0.8)


class MaraCelebrasRevTest(unittest.TestCase):
    def test_the_sql_rev(self):
        common, ns = _texts()
        statements = _statements(SQL_REV)
        joined = " ".join(statements)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12225 AND `id` IN "
                      "(0, 1, 2, 3)", joined)
        self.assertIn("UPDATE `creature` SET `MovementType` = 0, `wander_distance` = 0 WHERE `guid` IN (55107, "
                      "55108, 55109) AND `id` = 13743", joined)
        for entry, texts, comment in ((ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"]),
                                      (SPIRIT, ns["SPIRIT_TEXTS"], ns["SPIRIT_TEXT_COMMENT"])):
            rendered = [" ".join(s.split()) for s in common.creature_text_sql(entry, texts, comment).split(";")
                        if s.strip()]
            self.assertTrue(rendered)
            for statement in rendered:
                self.assertIn(statement, statements)
        touched = {re.search(r"(?:DELETE FROM|INSERT INTO|UPDATE) `(\w+)`", s).group(1) for s in statements}
        self.assertEqual(touched, {"smart_scripts", "creature", "creature_text"})

    def test_the_texts(self):
        _, ns = _texts()
        boss = _cpp_enum("CelebrasTexts")
        self.assertEqual({int(t["group"]) for t in ns["TEXTS"]}, set(boss.values()))
        types = {int(t["group"]): int(t["type"]) for t in ns["TEXTS"]}
        for name, group in boss.items():
            want = {"YELL": TEXT_TYPE_YELL, "SAY": TEXT_TYPE_SAY, "EMOTE": TEXT_TYPE_BOSS_EMOTE}[name.split("_")[0]]
            self.assertEqual(types[group], want, name)
        for t in ns["TEXTS"]:
            if int(t["type"]) == TEXT_TYPE_BOSS_EMOTE:
                self.assertTrue(str(t["text"]).startswith(("%s ", "%s'")))
        spirit = _cpp_enum("SpiritTexts")
        self.assertEqual({int(t["group"]) for t in ns["SPIRIT_TEXTS"]}, set(spirit.values()))


if __name__ == "__main__":
    unittest.main()
