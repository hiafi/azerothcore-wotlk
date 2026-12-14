"""
Classless Hero HC6: the ability list the server validates against and the Hero skill lines (lib/hero_abilities.py,
source/world/hero_abilities.py, lib/dsl/classes.py's skill_line()). Fixture tests, plus a consistency check of the
committed JSON and SQL outputs (the full regeneration check is `write_class_advancement.py --check`).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_hero_abilities.py
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import write_class_advancement as W  # noqa: E402
from lib import dbcfmt, hero_abilities as H, source  # noqa: E402
from lib.table_testkit import load_dsl  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")


def _table() -> dict[str, dict]:
    return {
        "MAGE": {"classId": 8, "abilities": [
            {"spell": 133, "how": "start", "level": 1},
            {"spell": 116, "how": "trainer", "level": 4},
            {"spell": 12472, "how": "talent"},
        ]},
        "DRUID": {"classId": 11, "abilities": [
            {"spell": 20580, "how": "start", "level": 1, "races": 0x8},
        ]},
        "WARRIOR": {"classId": 1, "abilities": [{"spell": 78, "how": "start", "level": 1}]},
    }


class RowsTest(unittest.TestCase):
    def test_rows_are_sorted_by_class_then_spell_and_carry_the_kind_code(self):
        rows = H.ability_rows(_table())
        rows = [r for r in rows if r["spell"] != 53428]     # the extra ability, tested below
        self.assertEqual([(r["class"], r["spell"]) for r in rows],
                         [(1, 78), (8, 116), (8, 133), (8, 12472), (11, 20580)])
        self.assertEqual([r["kind"] for r in rows], [1, 0, 1, 2, 1])
        self.assertEqual([r["level"] for r in rows], [1, 4, 1, 0, 1])
        self.assertEqual([r["races"] for r in rows], [0, 0, 0, 0, 1101])  # Night Elf only -> the Alliance

    def test_the_skill_line_of_a_class(self):
        self.assertEqual(H.skill_line_id(1), 1001)
        self.assertEqual(H.skill_line_id(11), 1011)
        self.assertEqual({c for c, _n, _i in H.CLASS_LINES}, {1, 2, 3, 4, 5, 6, 7, 8, 9, 11})

    def test_a_clean_table_passes(self):
        self.assertEqual(H.check_rows(H.ability_rows(_table())), [])

    def test_a_spell_in_two_classes_is_refused(self):
        rows = H.ability_rows(_table()) + [{"class": 1, "spell": 133, "level": 1, "kind": 1, "races": 0, "requires": 0}]
        (error,) = H.check_rows(rows)
        self.assertIn("133", error)

    def test_bad_rows_are_refused(self):
        for row, text in (
            ({"class": 10, "spell": 5, "level": 1, "kind": 0, "races": 0, "requires": 0}, "no Hero skill line"),
            ({"class": 8, "spell": 5, "level": 81, "kind": 0, "races": 0, "requires": 0}, "outside 0-80"),
            ({"class": 8, "spell": 5, "level": 1, "kind": 3, "races": 0, "requires": 0}, "unknown kind"),
            ({"class": 8, "spell": 5, "level": 1, "kind": 2, "races": 0, "requires": 0}, "talent ability has level 0"),
            ({"class": 8, "spell": 5, "level": 0, "kind": 0, "races": 0, "requires": 0}, "talent ability has level 0"),
        ):
            with self.subTest(row=row):
                errors = H.check_rows([row])
                self.assertTrue(any(text in e for e in errors), errors)

    def test_too_many_rows_for_the_id_block_are_refused(self):
        rows = [{"class": 8, "spell": 1000 + i, "level": 1, "kind": 0, "races": 0, "requires": 0}
                for i in range(H.SLA_ID_END - H.SLA_ID_START + 2)]
        self.assertTrue(any("do not fit" in e for e in H.check_rows(rows)))

    def test_ability_ids_sit_inside_the_reserved_block(self):
        self.assertEqual(H.sla_id(0), H.SLA_ID_START)
        self.assertEqual(H.sla_id(H.SLA_ID_END - H.SLA_ID_START), H.SLA_ID_END)
        block = IDS["skilllineability"]
        self.assertLessEqual(block["start"], H.SLA_ID_START)
        self.assertGreaterEqual(block["end"], H.SLA_ID_END)
        reserved = IDS["reservations"]["hero_abilities"]["skilllineability"]
        self.assertEqual((reserved["start"], reserved["end"]), (H.SLA_ID_START, H.SLA_ID_END))


class RaceMaskTest(unittest.TestCase):
    def test_a_one_faction_mask_widens_to_the_faction(self):
        self.assertEqual(H.widen_races(0), 0)
        self.assertEqual(H.widen_races(162), 690)       # Bloodlust: Orc, Tauren, Troll -> the Horde
        self.assertEqual(H.widen_races(1024), 1101)     # Heroism: Draenei -> the Alliance
        self.assertEqual(H.widen_races(1101), 1101)
        self.assertEqual(H.widen_races(690), 690)
        self.assertEqual(H.widen_races(2 | 1), 2 | 1)   # spans both factions: left alone for check_rows to refuse

    def test_the_faction_masks_are_the_race_bits(self):
        bit = lambda race: 1 << (race - 1)  # noqa: E731
        self.assertEqual(sum(bit(r) for r in (1, 3, 4, 7, 11)), H.ALLIANCE_RACES)
        self.assertEqual(sum(bit(r) for r in (2, 5, 6, 8, 10)), H.HORDE_RACES)

    def test_shaman_faction_spells_reach_every_race_of_the_faction(self):
        table = {"SHAMAN": {"classId": 7, "abilities": [
            {"spell": 2825, "how": "trainer", "level": 60, "races": 162},
            {"spell": 32182, "how": "trainer", "level": 60, "races": 1024},
        ]}}
        rows = {r["spell"]: r for r in H.ability_rows(table)}
        self.assertEqual(rows[2825]["races"], 690)
        self.assertEqual(rows[32182]["races"], 1101)
        self.assertEqual(H.check_rows(rows.values()), [])

    def test_a_mask_spanning_both_factions_is_refused(self):
        row = {"class": 8, "spell": 5, "level": 1, "kind": 0, "races": 3, "requires": 0}
        self.assertTrue(any("not one faction" in e for e in H.check_rows([row])))


class RequiresTest(unittest.TestCase):
    ROW = {"class": 2, "spell": 25782, "level": 52, "kind": 0, "races": 0, "requires": 19740}

    def test_a_requirement_must_be_an_ability(self):
        errors = H.check_rows([self.ROW])
        self.assertTrue(any("not a Hero ability" in e for e in errors), errors)
        base = {"class": 2, "spell": 19740, "level": 4, "kind": 0, "races": 0, "requires": 0}
        self.assertEqual(H.check_rows([base, self.ROW]), [])

    def test_a_spell_cannot_require_itself(self):
        row = dict(self.ROW, requires=25782)
        self.assertTrue(any("requires itself" in e for e in H.check_rows([row])))

    def test_the_greater_blessings_get_their_trainer_requirement(self):
        table = {"PALADIN": {"classId": 2, "abilities": [
            {"spell": 19740, "how": "trainer", "level": 4}, {"spell": 19742, "how": "trainer", "level": 14},
            {"spell": 25782, "how": "trainer", "level": 52}, {"spell": 25894, "how": "trainer", "level": 54},
        ]}}
        rows = {r["spell"]: r["requires"] for r in H.ability_rows(table) if r["class"] == 2}
        self.assertEqual(rows, {19740: 0, 19742: 0, 25782: 19740, 25894: 19742})

    def test_the_sql_carries_the_requirement(self):
        sql = H.render_sql([dict(self.ROW), {"class": 2, "spell": 19740, "level": 4, "kind": 0, "races": 0,
                                             "requires": 0}])
        self.assertIn("(25782, 2, 52, 0, 0, 19740, 1002)", sql)
        self.assertIn("`req_spell` int unsigned", sql)


class ExtraAbilityTest(unittest.TestCase):
    def test_runeforging_is_a_death_knight_start_ability(self):
        rows = {r["spell"]: r for r in H.ability_rows(_table())}
        self.assertEqual((rows[53428]["class"], rows[53428]["kind"], rows[53428]["level"]), (6, 1, 1))

    def test_a_listed_spell_is_not_added_twice(self):
        table = {"DEATHKNIGHT": {"classId": 6, "abilities": [{"spell": 53428, "how": "trainer", "level": 4}]}}
        (row,) = [r for r in H.ability_rows(table) if r["spell"] == 53428]
        self.assertEqual(row["level"], 4)


class StockRowTest(unittest.TestCase):
    def test_a_spell_with_only_the_hero_row_is_refused(self):
        rows = H.ability_rows(_table())
        covered = {r["spell"] for r in rows if r["spell"] != 116}
        (error,) = H.check_stock_rows(rows, covered)
        self.assertIn("116", error)

    def test_a_covered_table_passes(self):
        rows = H.ability_rows(_table())
        self.assertEqual(H.check_stock_rows(rows, {r["spell"] for r in rows}), [])


class OutputsTest(unittest.TestCase):
    def test_json_round_trips(self):
        rows = H.ability_rows(_table())
        self.assertEqual(H.parse_json(H.render_json(rows)), rows)

    def test_json_with_other_columns_is_refused(self):
        with self.assertRaisesRegex(ValueError, "columns"):
            H.parse_json('{"columns": ["spell"], "abilities": []}')

    def test_the_sql_creates_the_table_and_inserts_every_row(self):
        rows = H.ability_rows(_table())
        sql = H.render_sql(rows)
        self.assertIn("CREATE TABLE IF NOT EXISTS `hero_ability`", sql)
        self.assertIn("DELETE FROM `hero_ability`;", sql)
        self.assertIn("(20580, 11, 1, 1, 1101, 0, 1011);", sql)
        self.assertIn("(12472, 8, 0, 2, 0, 0, 1008),", sql)
        self.assertEqual(sql.count("\n("), len(rows))
        self.assertTrue(all(len(line) <= 120 for line in sql.splitlines()))

    def test_the_committed_table_has_the_reviewed_rows(self):
        rows = {r["spell"]: r for r in H.parse_json(W.HERO_JSON_PATH.read_text())}
        self.assertEqual(rows[2825]["races"], 690)      # Bloodlust: any Horde race
        self.assertEqual(rows[32182]["races"], 1101)    # Heroism: any Alliance race
        self.assertEqual(rows[53428]["class"], 6)       # Runeforging
        self.assertEqual(rows[25782]["requires"], 19740)
        self.assertEqual(rows[25898]["requires"], 20217)
        self.assertTrue(all(r["races"] in (0, 690, 1101) for r in rows.values()))

    def test_the_committed_files_agree_with_each_other(self):
        rows = H.parse_json(W.HERO_JSON_PATH.read_text())
        self.assertEqual(H.check_rows(rows), [])
        self.assertEqual(W.HERO_SQL_PATH.read_text(), H.render_sql(rows))
        self.assertEqual(rows, sorted(rows, key=lambda r: (r["class"], r["spell"])))


class SkillLineTest(unittest.TestCase):
    HEAD = "from lib.dsl.classes import skill_line\n"

    def _load(self, text: str) -> dict:
        return load_dsl(self.HEAD + text, ids_cfg=IDS)

    def test_a_new_class_line(self):
        (row,) = self._load('skill_line(1001, name="Warrior", icon=561)\n')["skill_lines"]
        self.assertEqual((row["ID"], row["CategoryID"], row["SpellIconID"], row["DisplayName_Lang_enUS"]),
                         (1001, 7, 561, "Warrior"))
        self.assertTrue(set(dbcfmt.SKILLLINE.columns) <= set(row))

    def test_errors(self):
        for text, error in (
            ('skill_line(393, name="Warrior", icon=561)\n', "skillline"),
            ('skill_line(1001, name="", icon=561)\n', "name"),
            ('skill_line(1001, name="A", icon=-1)\n', "icon"),
            ('skill_line(1001, name="A", icon=1)\nskill_line(1001, name="B", icon=1)\n', "twice"),
        ):
            with self.subTest(text=text), self.assertRaisesRegex(Exception, error):
                self._load(text)


if __name__ == "__main__":
    unittest.main()
