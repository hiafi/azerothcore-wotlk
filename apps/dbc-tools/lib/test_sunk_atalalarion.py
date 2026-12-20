"""
Sunken Temple build D7, Atal'alarion: source/npcs/sunken_temple/atalalarion.py against its C++ (modules/
mod-dungeon-bosses src/SunkenTemple/AtalalarionLogic.h, boss_atalalarion_rework.cpp) and its SQL rev
(rev_atalalarion_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 8580 once through boss_binding (S0's binding alone), every id it names in the
    reservation's spell, creature or GameObject range sits in its slice (spells 224240-224309, creatures
    302190-302194, GOs 301623-301628), and _common.py names its entry;
  - the thirteen spells sit in the slice and AtalalarionLogic.h names the same ids at the same count;
  - the bars at the header's lengths, not kickable; the roar, the lash, the Tremor and the Slam resolve copies in
    their schools; the tank's Slam an exact script amount; Bound, Unbound and Fury self auras (number-free text,
    NO_IMMUNITIES, the stack cap); the Tremor's stun and the bleed at the header's lengths, not dispellable; the
    chain a channel wearing V's pick;
  - the Chain Stalker: invisible, not selectable, no script, no heroic entry;
  - the texts the spec's, in the header's groups; the SQL rev the smart_scripts and condition deletes, the seal
    GameObject and creature_text_sql's output, nothing else.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_atalalarion.py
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

FILE = PACKAGE / "atalalarion.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "AtalalarionLogic.h"
CPP = MODULE_DIR / "boss_atalalarion_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_atalalarion_sunken_temple.sql"

ENTRIES = {"ATALALARION": 8580}
ENTRY = 8580
SPELLS = (224240, 224309)
CREATURES = (302190, 302194)
GAMEOBJECTS = (301623, 301628)
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(CHAIN_BEAM, BOUND, ROAR, LASH, UNBOUND, FURY, TREMOR_BAR, TREMOR, TREMOR_STUN, SLAM_BAR, SLAM, SLAM_TANK,
 BLEED) = range(224240, 224253)
CHAIN_STALKER = 302190
SEAL_GO = 301623

SCHOOL_PHYSICAL = 1
SCHOOL_NATURE = 8
SCHOOL_SHADOW = 32
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_PERIODIC_DAMAGE = 3
AURA_MOD_STUN = 12
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
MECHANIC_STUN = 12
MECHANIC_BLEED = 15
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR1_IS_CHANNELED = 0x00000004
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
ATTR3_ALWAYS_HIT = 0x00040000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ANY = 25
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
UNIT_FLAG_NON_ATTACKABLE = 0x2
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"

# The spec's lines (S:1752-1764); 0 and 1 are stock and stay.
SPEC_TEXTS = {
    2: ("A statue above begins to glow. A chain is coming for %s!", 41),
    3: ("Chains! Always their chains!", 14),
    4: ("You cannot hold me!", 14),
    5: ("%s raises his fists. Get away from him!", 41),
    6: ("Let the blood flow!", 14),
    7: ("The last one. Now nothing holds me.", 14),
    8: ("They should have... thrown away the key.", 12),
}
HEADER_GROUPS = {
    "EMOTE_AT_SEAL": 2, "YELL_AT_BOUND": 3, "YELL_AT_MISSED": 4, "EMOTE_AT_TREMOR": 5, "YELL_AT_BLOOD": 6,
    "YELL_AT_LAST_CHAIN": 7, "SAY_AT_DEATH": 8,
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "atalalarion.py"):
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
    """_common.py alone (its imports are absolute), for the text helpers."""
    spec = importlib.util.spec_from_file_location("sunk_d7_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """The DT file's text list, read from its source (the file needs the registry to import)."""
    common = _common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXTS = [")
    end = src.index("\n\n", src.index("TEXT_COMMENT ="))
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote, "say": common.say, "_line": common._line,
                 "TEXT_TYPE_BOSS_EMOTE": common.TEXT_TYPE_BOSS_EMOTE}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    """A constant of the package's _visuals.py (no relative imports), the names this boss file imports."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d7", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _dt_number(name: str) -> float:
    match = re.search(rf"^{name} = (-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _raw(spell: dict, column: str):
    return (spell.get("raw_overrides") or {}).get(column, 0) or 0


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";\n") if s.strip()]


class SunkAtalalarionStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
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


class AtalalarionDeclarationTest(unittest.TestCase):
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

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CHAIN_BEAM, BLEED + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"\bSPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_dt_number("SPELLS_USED")), len(mine))
        for stock in (12887, 6524):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_the_bars(self):
        for spell_id, py, cpp, look in ((TREMOR_BAR, "TREMOR_CAST_MS", "kTremorCastMs", "AT_GROUND_TREMOR"),
                                        (SLAM_BAR, "SLAM_CAST_MS", "kSlamCastMs", "AT_SWEEPING_SLAM")):
            with self.subTest(spell=spell_id):
                bar = self.spells[spell_id]
                self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(cpp)))
                self.assertEqual(int(bar["cast_time_ms"]), int(_dt_number(py)))
                self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)  # rule 7
                self.assertEqual(_raw(bar, "InterruptFlags"), 0)
                self.assertEqual(_raw(bar, "PreventionType"), 0)
                self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)
                self.assertEqual(_raw(bar, "SpellVisualID_1"), _visual(look))
                self.assertEqual(_visual(look), int(_header_number(look)))

    def test_the_registry_hits(self):
        for spell_id, school in ((ROAR, SCHOOL_NATURE), (LASH, SCHOOL_SHADOW), (TREMOR, SCHOOL_PHYSICAL),
                                 (SLAM, SCHOOL_PHYSICAL)):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["school"]), school)
                self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(len(self.scripts), 4)

    def test_the_tanks_slam_is_a_script_amount(self):
        hit = self.spells[SLAM_TANK]
        self.assertEqual(int(hit["school"]), SCHOOL_PHYSICAL)
        effect = _effect(hit)
        self.assertEqual(int(effect["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(effect["base_points"]), 0)
        self.assertEqual(int(effect["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
        self.assertNotIn((SLAM_TANK, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(_raw(hit, "CastingTimeIndex"), 0)

    def test_his_self_auras(self):
        bound = self.spells[BOUND]
        self.assertEqual(int(bound["duration_ms"]), int(_header_number("kBoundMs")))
        self.assertEqual(int(bound["duration_ms"]), int(_dt_number("BOUND_MS")))
        effect = _effect(bound)
        self.assertEqual(int(effect["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(effect["base_points"]), int(_header_number("kBoundTakenPct")))
        self.assertEqual(int(effect["die_sides"]), 0)                    # exactly 30%
        self.assertEqual(int(effect["misc_value"]), 127)                 # every school
        self.assertEqual(_raw(bound, "SpellVisualID_1"), _visual("AT_BOUND"))
        for spell_id in (BOUND, UNBOUND, FURY):
            with self.subTest(spell=spell_id):
                aura = self.spells[spell_id]
                self.assertTrue(int(aura["attributes"]) & ATTR0_NO_IMMUNITIES)   # through his immunity row
                self.assertEqual(int(_effect(aura)["implicit_target_a"]), TARGET_UNIT_CASTER)
                self.assertEqual(int(aura["dispel"]), 0)
                self.assertFalse(re.search(r"[0-9$]", _raw(aura, "AuraDescription_Lang_enUS")))  # rule 99
        for spell_id in (UNBOUND, FURY):
            with self.subTest(spell=spell_id):
                aura = self.spells[spell_id]
                self.assertEqual(int(aura["duration_ms"]), -1)
                self.assertEqual(int(_effect(aura)["apply_aura"]), AURA_DUMMY)
                self.assertEqual(_raw(aura, "CumulativeAura"), int(_header_number("kAuraStackCap")))
        self.assertEqual(_raw(self.spells[FURY], "SpellVisualID_1"), _visual("AT_ENRAGE"))

    def test_the_debuffs(self):
        stun = self.spells[TREMOR_STUN]
        self.assertEqual(int(stun["duration_ms"]), int(_header_number("kTremorStunMs")))
        self.assertEqual(int(stun["duration_ms"]), int(_dt_number("TREMOR_STUN_MS")))
        self.assertEqual(int(_effect(stun)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(int(stun["mechanic"]), MECHANIC_STUN)
        bleed = self.spells[BLEED]
        self.assertEqual(int(bleed["duration_ms"]), int(_header_number("kBleedMs")))
        self.assertEqual(int(_effect(bleed)["amplitude"]), int(_header_number("kBleedTickMs")))
        self.assertEqual(int(_effect(bleed)["apply_aura"]), AURA_PERIODIC_DAMAGE)
        self.assertEqual(int(_effect(bleed)["base_points"]), 0)          # the script's amount
        self.assertEqual(int(bleed["mechanic"]), MECHANIC_BLEED)
        self.assertTrue(_raw(bleed, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        # R-1 GC m1: the bleed is a healing check that lands; a dodge, parry or miss never eats it.
        self.assertTrue(_raw(bleed, "AttributesEx3") & ATTR3_ALWAYS_HIT)
        self.assertEqual(_raw(bleed, "SpellVisualID_1"), _visual("AT_REND_MARK"))
        for debuff in (stun, bleed):
            self.assertTrue(int(debuff["attributes"]) & ATTR0_AURA_IS_DEBUFF)
            self.assertEqual(int(debuff["dispel"]), 0)
            self.assertFalse(re.search(r"[0-9$]", _raw(debuff, "AuraDescription_Lang_enUS")))

    def test_the_chain_is_vs_pick(self):
        beam = self.spells[CHAIN_BEAM]
        self.assertEqual(_raw(beam, "SpellVisualID_1"), _visual("AT_CHAIN"))
        self.assertEqual(_visual("AT_CHAIN"), int(_header_number("AT_CHAIN")))
        self.assertTrue(_raw(beam, "AttributesEx") & ATTR1_IS_CHANNELED)
        self.assertEqual(int(_effect(beam)["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
        self.assertGreater(int(beam["duration_ms"]), int(_header_number("kBoundMs")))
        for name in ("AT_BOUND", "AT_ENRAGE", "AT_REND_MARK", "AT_SEAL_GODI"):
            self.assertEqual(_visual(name), int(_header_number(name)))

    def test_the_chain_stalker(self):
        self.assertEqual(set(self.creatures), {CHAIN_STALKER})
        c = self.creatures[CHAIN_STALKER]
        self.assertEqual(c["name"], "Chain Stalker")
        self.assertEqual(c["ScriptName"], "")
        self.assertEqual(c["AIName"], "")
        self.assertEqual(int(c["unit_flags"]) & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE),
                         UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE)
        self.assertTrue(int(c["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertEqual(int(c["lootid"]), 0)
        self.assertNotIn("difficulty_entry_1", {k for k, v in c.items() if v not in (0, "0", None)})
        self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models.get(CHAIN_STALKER, [])],
                         [_visual("DISPLAY_INVISIBLE_STALKER")])
        self.assertRegex(_header(), r"NPC_CHAIN_STALKER\s*=\s*kCreatureSlice\.first \+ 0,")

    def test_the_boss_row_is_s0s_binding_alone(self):
        edits = self.edits[ENTRY]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_atalalarion_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(int(e["CreatureImmunitiesId"]), 1977)  # CLEAR2: snare and root immune
        self.assertNotIn(ENTRY, self.creatures)
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)


class AtalalarionTextTest(unittest.TestCase):
    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        groups = {k: int(v) for k, v in re.findall(r"\b((?:YELL|EMOTE|SAY)_AT_\w+)\s*=\s*(\d+),", _header())}
        self.assertEqual(groups["YELL_AT_BANISHMENT"], 0)
        self.assertEqual(groups["YELL_AT_AGGRO"], 1)
        for name, group in HEADER_GROUPS.items():
            self.assertEqual(groups[name], group, name)
        got = {t["group"]: (t["text"], t["type"]) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)

    def test_the_script_talks_each_group(self):
        cpp = CPP.read_text(encoding="utf-8")
        for name in ("YELL_AT_AGGRO", *HEADER_GROUPS):
            self.assertIn(f"Talk({name}", cpp)


class AtalalarionSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_stock_smartai_goes(self):
        self.assertEqual(self.statements[0], "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = "
                                             "8580 AND `id` BETWEEN 1 AND 7")
        self.assertEqual(self.statements[1], "DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND "
                                             "`SourceGroup` = 2 AND `SourceEntry` = 8580 AND `SourceId` = 0")

    def test_the_seal_gameobject(self):
        insert = self.statements[2]     # an upsert: gameobject_template rows are never deleted (codestyle-sql)
        match = re.match(r"INSERT INTO `gameobject_template` \(([^)]*)\) VALUES \((.*)\) ON DUPLICATE KEY UPDATE ",
                         insert)
        self.assertTrue(match)
        columns = [c.strip(" `") for c in match.group(1).split(",")]
        values = [v.strip() for v in re.findall(r"\s*('(?:[^']|'')*'|[^,]+)", match.group(2))]
        self.assertEqual(len(columns), 35)
        self.assertEqual(len(values), 35)
        row = dict(zip(columns, values))
        self.assertEqual(int(row["entry"]), SEAL_GO)
        self.assertEqual(int(row["type"]), 5)
        self.assertEqual(int(row["displayId"]), _visual("AT_SEAL_GODI"))
        self.assertEqual(row["ScriptName"], "''")
        self.assertNotIn("DELETE FROM `gameobject_template` ", " ".join(self.statements))
        self.assertEqual(self.statements[3], f"DELETE FROM `gameobject_template_addon` WHERE `entry` = {SEAL_GO}")
        self.assertTrue(self.statements[4].endswith(f"VALUES ({SEAL_GO}, 0, 16, 0, 0, 0, 0, 0, 0)"))
        self.assertRegex(_header(), r"GO_SEAL\s*=\s*kGameObjectSlice\.first \+ 0,")

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        self.assertEqual([s.rstrip(";") for s in self.statements[5:]], [s.rstrip(";") for s in rendered])
        self.assertIn("`GroupID` IN (2, 3, 4, 5, 6, 7, 8)", self.statements[5])     # 0 and 1 stay stock

    def test_nothing_else_is_touched(self):
        for s in self.statements[5:]:
            self.assertTrue(s.startswith(("DELETE FROM `creature_text` ", "INSERT INTO `creature_text` ")), s[:60])
        body = " ".join(self.statements)
        for forbidden in ("creature_template", "waypoint", "creature_addon", "`creature` ", "INSERT INTO `conditions`",
                          "INSERT INTO `gameobject` "):
            self.assertNotIn(forbidden, body)
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)


if __name__ == "__main__":
    unittest.main()
