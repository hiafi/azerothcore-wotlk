"""
Dire Maul build WP-D15, King Gordok with Cho'Rush: source/npcs/dire_maul/king_gordok.py (the two bindings, the totem
and stalkers 301730-301732, spells 218270-218304), data/sql/updates/pending_db_world/rev_king_gordok_dire_maul.sql
(the SmartAI rows and the texts) and the C++ they must agree with (modules/mod-dungeon-bosses src/DireMaul/
GordokLogic.h and boss_king_gordok_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_gordok.py
"""

from __future__ import annotations

import ast
import math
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

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MDB / "GordokLogic.h"
SCRIPT = MDB / "boss_king_gordok_rework.cpp"
REWORK = MDB / "DireMaulRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_king_gordok_dire_maul.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "king_gordok.py"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
COMMON = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "_common.py"

FIRST, LAST = 218270, 218304
CREATURES = (("NPC_LIGHTNING_TOTEM", "LIGHTNING_TOTEM"), ("NPC_FLAME_PATCH", "FLAME_PATCH"),
             ("NPC_LOOK_STALKER", "LOOK_STALKER"))
KING_TEXTS = (("YELL_KING_THUNDER", 1), ("YELL_KING_PATH", 2), ("YELL_KING_SPARED", 3), ("YELL_KING_GET_UP", 4),
              ("YELL_KING_LEARN", 5), ("EMOTE_KING_TAG_TEAM", 6), ("YELL_KING_SUDDEN", 7))
CHORUSH_TEXTS = (("YELL_CHORUSH_THUNDER", 1), ("YELL_CHORUSH_PATH", 2), ("YELL_CHORUSH_SPARED", 3),
                 ("YELL_CHORUSH_LONG_LIVE", 4), ("YELL_CHORUSH_COURT", 5), ("YELL_CHORUSH_ROUND_1", 6),
                 ("YELL_CHORUSH_ROUND_2", 7), ("YELL_CHORUSH_ROUND_3", 8), ("YELL_CHORUSH_ROUND_LAST", 9),
                 ("YELL_CHORUSH_CHEATING", 10))

RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT_PERIODIC = "spell_dungeon_refflat_periodic"
EFFECT_SCHOOL_DAMAGE = 2
AURA_PERIODIC_DAMAGE, AURA_MOD_STUN, AURA_MOD_MELEE_HASTE, AURA_MOD_DAMAGE_PERCENT_DONE = 3, 12, 138, 79
INTERRUPT_KICK = 0x08
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000


def _constants(path: Path) -> SimpleNamespace:
    """A DT file's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(path.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


def _load():
    """The package with only this WP's file beside the shared modules (the Fengus D12 pattern)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "dire_maul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "king_gordok.py"):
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


def _header_value(text: str, name: str) -> str:
    match = re.search(rf"\b{name}\s*=\s*([^,;/]+?)\s*[,;]", text)
    if not match:
        raise AssertionError(f"{name} not in GordokLogic.h")
    return match.group(1).rstrip("f").strip()


def _header_spells(text: str) -> dict[str, int]:
    return {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z0-9_]+)\s*=\s*(2182\d\d|2183\d\d)\b",
                                                           text)}


class GordokTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.rework = REWORK.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.dt_text = DT_FILE.read_text(encoding="utf-8")
        cls.dt = _constants(DT_FILE)
        cls.common = _constants(COMMON)

    def test_spell_ids_match_the_header(self):
        header = _header_spells(self.logic)
        self.assertEqual(sorted(header.values()), list(range(FIRST, LAST + 1)))
        for name, value in header.items():
            self.assertEqual(getattr(self.dt, name), value, name)
            self.assertRegex(self.dt_text, rf"\n\w+_{value} = ", f"{name} declared in king_gordok.py")
        self.assertIn(f"kSpellCount = {self.dt.SPELLS_USED}", self.logic)
        self.assertEqual(self.dt.SPELLS_USED, LAST - FIRST + 1)
        self.assertIn("SPELL_MORTAL_STRIKE_STOCK = 15708", self.logic)

    def test_slice(self):
        lo, hi = self.common.SPELL_SLICES["gordok"]
        self.assertEqual((lo, hi), (218270, 218339))
        self.assertIn("kSpellsGordok{ 218270, 218339 }", self.rework)
        for spell_id in map(int, re.findall(r"\n\w+_(\d{6}) = ", self.dt_text)):
            if spell_id >= 300000:
                continue    # creatures
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_creatures_match_the_header(self):
        lo, hi = self.common.CREATURE_RESERVATION
        for offset, (header_name, dt_name) in enumerate(CREATURES):
            entry = getattr(self.dt, dt_name)
            self.assertEqual(int(_header_value(self.logic, header_name)), entry, header_name)
            self.assertEqual(entry, 301730 + offset, dt_name)
            self.assertTrue(lo <= entry <= hi, entry)
        self.assertEqual(int(_header_value(self.logic, "kCreatureHardModeFirst")), 301735)
        self.assertEqual((self.dt.KING_GORDOK, self.dt.CHORUSH), (11501, 14324))
        # D14 owns Da Court's Reaver 301714: not minted here.
        self.assertNotIn("301714", self.dt_text)

    def test_numbers_match_tune(self):
        for dt_name, tune in (("TEAMWORK_MAX", "kTeamworkMax"), ("CHARGE_MARK_MS", "kChargeMarkMs"),
                              ("STOMP_CAST_MS", "kStompCastMs"), ("SETUP_CAST_MS", "kSetUpCastMs"),
                              ("TAG_WARN_MS", "kTagWarnMs"), ("WHIRL_CAST_MS", "kWhirlCastMs"),
                              ("REND_MS", "kRendMs"), ("BLOODLUST_MS", "kBloodlustMs"),
                              ("KNOCKOUT_MS", "kKnockoutMs"), ("STRUCK_MS", "kStruckMs"),
                              ("PATCH_LOOK_MS", "kPatchLifeMs")):
            self.assertEqual(int(_header_value(self.logic, tune)), getattr(self.dt, dt_name), dt_name)
        self.assertEqual(self.dt.PAIN_HUNDREDTHS, (int(_header_value(self.logic, "kPainHundredths")),
                                                   int(_header_value(self.logic, "kPainHeroicHundredths"))))
        self.assertEqual(self.dt.REND_HUNDREDTHS, (int(_header_value(self.logic, "kRendHundredths")),
                                                   int(_header_value(self.logic, "kRendHeroicHundredths"))))
        self.assertEqual(float(_header_value(self.logic, "kTotemZapRangeYd")), self.dt.TOTEM_ZAP_RANGE)
        self.assertIn("return t == Tier::HardMode ? 460000 : t == Tier::Heroic ? 350000 : 220000;", self.logic)
        self.assertIn("kChoRushHealth(bool heroic) { return heroic ? 65000 : 40000; }", self.logic)
        self.assertIn("kTotemHealth(bool heroic) { return heroic ? 5000 : 3000; }", self.logic)
        for ms in (self.dt.CHARGE_MARK_MS, self.dt.STOMP_CAST_MS, self.dt.SETUP_CAST_MS, self.dt.TAG_WARN_MS,
                   self.dt.WHIRL_CAST_MS):
            self.assertGreaterEqual(ms, 1500)   # the warning floor

    def test_health(self):
        self.assertEqual(self.dt.BASE_HP_62_ELITE, 3237)
        self.assertEqual(self.dt.BASE_HP_60_PALADIN, 2442)
        self.assertEqual(self.dt.BASE_HP_60_WARRIOR, 3052)
        self.assertEqual((self.dt.BOSS_HEALTH, self.dt.CHORUSH_HEALTH, self.dt.TOTEM_HEALTH), (220000, 40000, 3000))
        self.assertEqual(self.dt.STOCK_IMMUNITY_SET, -251)

    def test_script_names(self):
        for name in ("boss_king_gordok_rework", "npc_dm_chorush_the_observer", "npc_dm_gordok_lightning_totem"):
            self.assertIn(f"'{name}'", self.dt_text)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({name},", self.script)

    def test_sql(self):
        self.assertIn("`entryorguid` = 11501 AND `source_type` = 0 AND `id` BETWEEN 0 AND 8;", self.sql)
        self.assertIn("`entryorguid` = 14324 AND `source_type` = 0 AND `id` BETWEEN 0 AND 21;", self.sql)
        self.assertRegex(self.sql, r"`entryorguid` BETWEEN 1432400 AND 1432402 AND `source_type` = 9\s+"
                                   r"AND `id` BETWEEN 0 AND 1;")
        self.assertIn("`SourceTypeOrReferenceId` = 22 AND `SourceEntry` = 14324 AND `SourceGroup` IN (20, 21);",
                      self.sql)
        self.assertIn("`CreatureID` = 11501 AND `GroupID` BETWEEN 1 AND 7;", self.sql)
        self.assertIn("`CreatureID` = 14324 AND `GroupID` BETWEEN 1 AND 10;", self.sql)
        for creature, texts in ((11501, KING_TEXTS), (14324, CHORUSH_TEXTS)):
            groups = re.findall(rf"\({creature}, (\d+), 0, '", self.sql)
            self.assertEqual(groups, [str(g) for _, g in texts], creature)
            for name, group in texts:
                self.assertEqual(int(_header_value(self.logic, name)), group, name)
        # Stock group 0 of each is kept.
        self.assertNotIn("`GroupID` BETWEEN 0", self.sql)
        emote = re.findall(r"\(11501, 6, 0, '(?:[^']|'')*', (\d+),", self.sql)
        self.assertEqual(emote, ["41"])     # the boss emote
        self.assertNotIn("\t", self.sql)

    def test_registry_rows(self):
        reg = _load()
        spells = {int(e["id"]): e for e in reg.spells if FIRST <= int(e["id"]) <= 218339}
        scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names}
        self.assertEqual(sorted(spells), list(range(FIRST, LAST + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": sorted(spells)}), [])
        d = self.dt
        resolves = (d.SPELL_CHARGE_HIT, d.SPELL_STOMP_HIT, d.SPELL_FLAMESTRIKE_HIT, d.SPELL_PATCH_BURN,
                    d.SPELL_TOTEM_HIT, d.SPELL_EXPLOSION_HIT, d.SPELL_CLEAVE_HIT, d.SPELL_PAIN_BURST_HIT,
                    d.SPELL_AFTERSHOCK_HIT, d.SPELL_WHIRL_HIT)
        for resolve in resolves:
            self.assertIn((resolve, RESOLVE), scripts, resolve)
        # The totem's zap: exact amount, ignores modifiers (rule 2), no resolve script.
        zap = spells[d.SPELL_TOTEM_ZAP]
        self.assertEqual(zap["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(zap["effect1"]["base_points"], 0)
        self.assertTrue(_raw(zap, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertNotIn((d.SPELL_TOTEM_ZAP, RESOLVE), scripts)
        # The set-ups are kickable; every bar of the King must land.
        for kick in (d.SPELL_SETUP_TOTEM, d.SPELL_SETUP_FLAMESTRIKE, d.SPELL_SETUP_PAIN):
            self.assertEqual(spells[kick]["cast_time_ms"], d.SETUP_CAST_MS, kick)
            self.assertEqual(_raw(spells[kick], "InterruptFlags"), INTERRUPT_KICK, kick)
            self.assertEqual(_raw(spells[kick], "PreventionType"), 1, kick)
        for bar, ms in ((d.SPELL_STOMP_BAR, d.STOMP_CAST_MS), (d.SPELL_WHIRL_BAR, d.WHIRL_CAST_MS),
                        (d.SPELL_TAG_THUNDER, d.TAG_WARN_MS), (d.SPELL_TAG_PATH, d.TAG_WARN_MS),
                        (d.SPELL_TAG_SPARED, d.TAG_WARN_MS)):
            self.assertEqual(spells[bar]["cast_time_ms"], ms, bar)
            self.assertEqual(_raw(spells[bar], "InterruptFlags"), 0, bar)
            self.assertEqual(_raw(spells[bar], "PreventionType"), 0, bar)
        # Pain and Rend: the kit's percent periodics, hundredths in the base points, heroic in MiscValueB.
        for periodic, hundredths, tick in ((d.SPELL_PAIN, d.PAIN_HUNDREDTHS, 3000),
                                           (d.SPELL_REND, d.REND_HUNDREDTHS, 1000)):
            row = spells[periodic]
            self.assertIn((periodic, REFFLAT_PERIODIC), scripts)
            self.assertEqual(row["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
            self.assertEqual(row["effect1"]["base_points"], hundredths[0])
            self.assertEqual(_raw(row, "EffectMiscValueB_1"), hundredths[1])
            self.assertEqual(row["effect1"]["amplitude"], tick)
        self.assertEqual(spells[d.SPELL_PAIN]["dispel"], 1)        # Magic: the dispel list
        self.assertEqual(spells[d.SPELL_REND]["duration_ms"], d.REND_MS)
        self.assertEqual(_raw(spells[d.SPELL_REND], "CumulativeAura"), d.REND_STACKS)
        # Bloodlust: purgeable, the script's value. Knock-out lands through his stun immunity. Anger: the script's.
        lust = spells[d.SPELL_BLOODLUST]
        self.assertEqual(lust["dispel"], 1)
        self.assertEqual(lust["effect1"]["apply_aura"], AURA_MOD_MELEE_HASTE)
        self.assertEqual(lust["duration_ms"], d.BLOODLUST_MS)
        knockout = spells[d.SPELL_KNOCKOUT]
        self.assertEqual(knockout["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertTrue(int(knockout["attributes"]) & ATTR0_NO_IMMUNITIES)
        self.assertEqual(knockout["duration_ms"], d.KNOCKOUT_MS)
        self.assertEqual(spells[d.SPELL_ANGER]["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_raw(spells[d.SPELL_TEAMWORK], "CumulativeAura"), d.TEAMWORK_MAX)
        self.assertEqual(spells[d.SPELL_BEAT_STRUCK]["duration_ms"], d.STRUCK_MS)
        edits = {}
        chorush = {}
        for e in reg.creature_template_edits:
            if int(e["entry"]) == d.KING_GORDOK:
                edits.update(e)
            if int(e["entry"]) == d.CHORUSH:
                chorush.update(e)
        self.assertEqual(edits["ScriptName"], "boss_king_gordok_rework")
        self.assertEqual(edits["AIName"], "")
        self.assertEqual(int(edits["CreatureImmunitiesId"]), d.STOCK_IMMUNITY_SET)
        self.assertEqual(math.ceil(d.BASE_HP_62_ELITE * float(edits["HealthModifier"])), d.BOSS_HEALTH)
        self.assertEqual(chorush["ScriptName"], "npc_dm_chorush_the_observer")
        self.assertEqual(chorush["AIName"], "")
        self.assertEqual(math.ceil(d.BASE_HP_60_PALADIN * float(chorush["HealthModifier"])), d.CHORUSH_HEALTH)
        self.assertFalse(int(chorush["flags_extra"]) & 0x1)       # no INSTANCE_BIND: he never dies
        made = {int(e["entry"]): e for e in reg.creature_templates if 301730 <= int(e["entry"]) <= 301749}
        self.assertEqual(sorted(made), [301730, 301731, 301732])
        totem = made[d.LIGHTNING_TOTEM]
        self.assertEqual(totem["ScriptName"], "npc_dm_gordok_lightning_totem")
        self.assertEqual(int(totem["faction"]), 45)
        self.assertEqual(math.ceil(d.BASE_HP_60_WARRIOR * float(totem["HealthModifier"])), d.TOTEM_HEALTH)
        for helper in (d.FLAME_PATCH, d.LOOK_STALKER):
            self.assertEqual(int(made[helper]["unit_flags"]) & 0x02000002, 0x02000002, helper)

    def test_style(self):
        for path in (DT_FILE, SQL, Path(__file__)):
            for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
                self.assertLessEqual(len(line), 120, f"{path.name}:{number}")
                self.assertEqual(line, line.rstrip(), f"{path.name}:{number} trailing whitespace")
                self.assertNotIn(chr(0x2014), line, f"{path.name}:{number} em dash")


if __name__ == "__main__":
    unittest.main()
