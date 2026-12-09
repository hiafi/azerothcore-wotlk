"""
Wailing Caverns build WP-D9: Mutanus the Devourer's declarations (source/npcs/wailing_caverns/mutanus_the_devourer.py)
against his C++ (modules/mod-dungeon-bosses src/WailingCaverns/MutanusLogic.h, WailingCavernsRework.h kSpellsMutanus)
and the rulings: the kick table (s7 #28 A: no kick; Naralex's Nightmare, Thundercrack, Terrify and Devour are bars that
land; Terrify's fear is Magic), rule 84 (Naralex's Nightmare, Thundercrack and Terrify are slice copies), the looks
(s3.10: never a WRONG visual; the red Nightmare Portal SV 15214, s7 #27 A), the slice, the units, the bindings S0 wrote
(and the ectoplasm's script and health) and the rev's rows (texts, the dream thorn GO, INSERT value counts).

mutanus_the_devourer.py is loaded alone (a temporary package of _common.py, _visuals.py and mutanus_the_devourer.py),
so the other boss files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_mutanus.py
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

PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
LOGIC = MODULE_DIR / "MutanusLogic.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_mutanus_wailing_caverns.sql"

_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_AURA_DUMMY = 4
_AURA_MOD_FEAR = 7
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_EFFECT_TRIGGER_SPELL = 64
_DISPEL_MAGIC = 1
_ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"
_COLUMNS = {"creature_text": 13, "gameobject_template": 35, "gameobject_template_addon": 9}     # live, 2026-12-08


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "mutanus_the_devourer.py"):
            shutil.copy(PACKAGE / name, pkg / name)
        return registry.load_class_package(
            pkg, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _cpp_enum(name: str) -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index(f"enum {name}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+),", body)}


def _values_per_tuple(sql: str, table: str) -> list[int]:
    """The value count of every tuple of every INSERT INTO `table` (strings may hold commas and doubled quotes)."""
    counts = []
    for m in re.finditer(rf"INSERT INTO `{table}` \(.*?\) VALUES\s*(.*?);", sql, re.S):
        body = m.group(1)
        if "ON DUPLICATE KEY UPDATE" in body:
            body = body[:body.index("ON DUPLICATE KEY UPDATE")]
        depth, n, in_str, i = 0, 0, False, 0
        while i < len(body):
            c = body[i]
            if in_str:
                if c == "'" and i + 1 < len(body) and body[i + 1] == "'":
                    i += 2
                    continue
                if c == "'":
                    in_str = False
            elif c == "'":
                in_str = True
            elif c == "(":
                depth += 1
                if depth == 1:
                    n = 1
            elif c == ")":
                depth -= 1
                if depth == 0:
                    counts.append(n)
            elif c == "," and depth == 1:
                n += 1
            i += 1
    return counts


class WailingCavernsMutanusTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = (PACKAGE / "mutanus_the_devourer.py").read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("MutanusSpells")
        self.assertEqual(len(cpp), 17)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsMutanus\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219830", "219889")])
        for spell_id in self.spells:
            self.assertTrue(219830 <= spell_id <= 219889, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)

    def test_units_match_the_header(self):
        cpp = _cpp_enum("MutanusCreatures")
        self.assertEqual(cpp, {"NPC_DREAM_MUTANUS": 301810, "NPC_DREAM_NARALEX": 301811,
                               "NPC_NIGHTMARE_THORN": 301812, "NPC_NIGHTMARE_PORTAL": 301813})
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name.removeprefix('NPC_')} = {value}\s", name)
        self.assertEqual(_cpp_enum("MutanusGameObjects"), {"GO_DREAM_THORN": 301554})
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("(301554, 10, 6946, 'Nightmare Thorn'", rev)
        self.assertIn("'go_wc_dwell_object', 0)", rev)
        self.assertIn("(301554, 0, 16, 0, 0, 0, 0, 0, 0)", rev)
        rows = {int(r["entry"]): r for r in self.reg.creature_templates} if hasattr(self.reg, "creature_templates") \
            else {}
        if rows:
            self.assertEqual(rows[301812]["ScriptName"], "npc_wc_nightmare_thorn")
            self.assertEqual(int(rows[301810]["unit_flags"]) & 0x02000002, 0x02000002)
            self.assertEqual(int(rows[301811]["unit_flags"]) & 0x02000002, 0x02000002)
        self.assertIn("ScriptName='npc_wc_nightmare_ectoplasm'", self.text)
        self.assertIn("ECTOPLASM_HEALTH_MODIFIER = 1.24", self.text)
        # S0's bindings kept as written (one creature_template_columns call per entry)
        self.assertEqual(self.text.count("creature_template_columns(MUTANUS"), 1)
        self.assertEqual(self.text.count("creature_template_columns(\n    DISCIPLE"), 1)
        self.assertEqual(self.text.count("creature_template_columns(NARALEX"), 1)
        self.assertEqual(self.text.count("creature_template_columns(\n    NIGHTMARE_ECTOPLASM"), 1)

    def test_kick_table(self):
        # every bar of his lands: InterruptFlags 0, PreventionType 0, his swing left alone
        for spell_id, cast in ((219830, 2000), (219839, 2500), (219842, 2000), (219844, 2000)):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertEqual(s.raw_overrides["DefenseType"], 0, spell_id)
            self.assertEqual(s.cast_time_ms, cast, spell_id)
            self.assertTrue(s.raw_overrides["AttributesEx2"] & _ATTR2_DO_NOT_RESET_COMBAT_TIMERS, spell_id)
        # rule 84: the stock schools of the copies (7967 Shadow, 8150 Nature, 7399 Shadow)
        self.assertEqual(int(self.spells[219830].school), _SCHOOL_SHADOW)
        self.assertEqual(int(self.spells[219842].school), _SCHOOL_NATURE)
        self.assertEqual(int(self.spells[219844].school), _SCHOOL_SHADOW)
        # Terrify's fear: Magic, 2 s, a fear; nothing else of his is dispellable
        fear = self.spells[219846]
        self.assertEqual(fear.dispel, _DISPEL_MAGIC)
        self.assertEqual(fear.duration_ms, 2000)
        self.assertEqual(int(fear.effects[0].apply_aura), _AURA_MOD_FEAR)
        for spell_id, s in self.spells.items():
            if spell_id != 219846:
                self.assertEqual(s.dispel, 0, spell_id)

    def test_numbers(self):
        def amount(e):
            return e.base_points + e.die_sides

        fed = self.spells[219837]
        self.assertEqual(int(fed.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(amount(fed.effects[0]), 10)
        self.assertEqual(fed.raw_overrides["CumulativeAura"], 255)
        self.assertEqual(amount(self.spells[219838].effects[0]), 15)
        unravel = self.spells[219835]
        self.assertEqual(int(unravel.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(amount(unravel.effects[0]), 10)
        self.assertEqual(unravel.duration_ms, 15000)
        pull = self.spells[219832]
        self.assertEqual(pull.cast_time_ms, 1000)
        self.assertEqual(int(pull.effects[0].type), _EFFECT_TRIGGER_SPELL)
        self.assertEqual(pull.effects[0].trigger_spell, 219833)
        self.assertEqual(pull.raw_overrides["InterruptFlags"], 13)
        marker = self.spells[219833]
        self.assertEqual(int(marker.effects[0].apply_aura), _AURA_DUMMY)
        self.assertEqual(marker.duration_ms, 2000)
        # the C++ numbers these mirror
        logic = LOGIC.read_text(encoding="utf-8")
        for needle in ("kNightmareCastMs = 2000", "kThornUseMs = 1000", "kUnravelPct = 10", "kUnravelMs = 15000",
                       "kFedPct{ 10, 10, 15 }", "kDevourCastMs = 2500", "kCrackWindupMs = 2000",
                       "kTerrifyCastMs = 2000", "kFearMs = 2000"):
            self.assertIn(needle, logic)

    def test_looks(self):
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        expect = {219830: 87, 219831: 14991, 219834: 90344, 219837: 90554, 219838: 90554, 219840: 10906,
                  219841: 15214, 219842: 358, 219844: 736}
        for spell_id, visual in expect.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)

    def test_rev(self):
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3654 AND `GroupID` = 0;", rev)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3678 AND `GroupID` BETWEEN 12 AND 15;", rev)
        for line in ("%s opens his jaws wide.", "Stand close. When he wakes, the nightmare will not go quietly.",
                     "The way is open! Pull the thorns from him!",
                     "He has taken Naralex! I will hold the way. Finish it!", "I cannot hold it! Out, all of you!"):
            self.assertIn(line, rev)
        # the emote is a raid boss emote (type 41)
        self.assertRegex(rev, r"\(3654, 0, 0, '%s opens his jaws wide\.', 41,")
        # the stock groups are never touched
        self.assertNotRegex(rev, r"CreatureID` = 3679")
        # RB-94: every INSERT's tuples carry the live column count
        for table, n in _COLUMNS.items():
            counts = _values_per_tuple(rev, table)
            self.assertTrue(counts, table)
            self.assertEqual(set(counts), {n}, table)
        # the texts' groups in the C++ header
        logic = LOGIC.read_text(encoding="utf-8")
        for needle in ("EMOTE_DEVOUR                = 0", "SAY_DISCIPLE_RITUAL         = 12",
                       "SAY_DISCIPLE_PORTAL         = 13", "SAY_DISCIPLE_SWALLOWED      = 14",
                       "SAY_DISCIPLE_OUT_OF_TIME    = 15"):
            self.assertIn(needle, logic)


if __name__ == "__main__":
    unittest.main()
