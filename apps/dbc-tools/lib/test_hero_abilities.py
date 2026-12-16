"""
Classless Hero HC6: the ability list the server validates against and the Hero skill lines (lib/hero_abilities.py,
source/world/hero_abilities.py, lib/dsl/classes.py's skill_line()), and the Class Advancement UI H3 ability economy
(lib/hero_ability_points_data.py, `Economy`). Fixture tests, plus a consistency check of the committed JSON and SQL
outputs and of the economy data (the full regeneration check is `write_class_advancement.py --check`).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_hero_abilities.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import write_class_advancement as W  # noqa: E402
from lib import dbcfmt, hero_abilities as H, hero_ability_points_data as P, source  # noqa: E402
from lib.table_testkit import load_dsl  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")


def _table() -> dict[str, dict]:
    return {
        "MAGE": {"classId": 8, "abilities": [
            {"spell": 133, "how": "start", "level": 1},
            {"spell": 116, "how": "trainer", "level": 4},
            {"spell": 12472, "how": "talent", "talent": 36},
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
        self.assertEqual([r["talent"] for r in rows], [0, 0, 0, 36, 0])

    def test_a_talent_ability_names_its_talent_and_no_other_kind_does(self):
        base = {"class": 8, "spell": 5, "level": 0, "kind": 2, "races": 0, "requires": 0, "talent": 36}
        self.assertEqual(H.check_rows([base]), [])
        for row in (dict(base, talent=0), dict(base, kind=0, level=4)):
            with self.subTest(row=row):
                self.assertTrue(any("names its talent" in e for e in H.check_rows([row])))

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
        points = {"category": 1, "cost": 2, "package": 4, "talent": 0}
        sql = H.render_sql([dict(self.ROW, **points), {"class": 2, "spell": 19740, "level": 4, "kind": 0, "races": 0,
                                                       "requires": 0, **points}])
        self.assertIn("(25782, 2, 52, 0, 0, 19740, 1002, 1, 2, 4, 0, 0)", sql)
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


def _row(spell: int, kind: int = 0, talent: int = 0, package: int = 0) -> dict:
    return {"class": 9, "spell": spell, "level": 0 if kind == 2 else 1, "kind": kind, "talent": talent,
            "package": package}


class PurchaseOverlapTest(unittest.TestCase):
    """Review H3 H1: no spell may belong to two purchases (Immolation Aura was a row of Dark Apotheosis and a hidden
    spell of Metamorphosis)."""

    # Metamorphosis (talent 1886) teaches 47241 and, through 59673, 59671, 54785 and 50589; Dark Apotheosis (1282)
    # teaches 200835, 50589 and, through 200864, 54785, 200839 and 59671.
    TEACHES = {1886: [47241, 59671, 54785, 50589], 1282: [200835, 50589, 54785, 200839, 59671]}

    def test_a_row_another_purchase_teaches_is_refused(self):
        rows = [_row(47241, 2, 1886), _row(200835, 2, 1282), _row(50589, 2, 1282)]
        errors = H.check_purchases(rows, self.TEACHES)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("spell 50589 is a row", errors[0])
        self.assertIn("talent 1282", errors[0])
        self.assertIn("talent 1886", errors[0])

    def test_declared_hidden_spells_may_be_shared(self):
        rows = [_row(47241, 2, 1886), _row(200835, 2, 1282)]
        self.assertEqual(H.check_purchases(rows, self.TEACHES), [])

    def test_an_undeclared_shared_hidden_spell_is_refused(self):
        rows = [_row(47241, 2, 1886), _row(200835, 2, 1282)]
        errors = H.check_purchases(rows, self.TEACHES, {50589: "", 54785: ""})
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("hidden spell 59671", errors[0])

    def test_a_stale_declaration_is_refused(self):
        rows = [_row(47241, 2, 1886)]
        errors = H.check_purchases(rows, self.TEACHES)
        self.assertEqual(len(errors), 3, errors)
        self.assertTrue(all("no two purchases share" in error for error in errors), errors)

    def test_a_package_row_that_is_also_a_talent_spell_is_refused(self):
        rows = [_row(100, package=3), _row(101, package=3), _row(200, 2, 7)]
        errors = H.check_purchases(rows, {7: [200, 101]}, {})
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("package 3", errors[0])
        self.assertIn("talent 7", errors[0])

    def test_rows_of_one_purchase_may_share(self):
        rows = [_row(200835, 2, 1282), _row(200836, 2, 1282)]  # one purchase, two rows
        self.assertEqual(H.check_purchases(rows, {1282: [200835, 200836]}, {}), [])

    def test_shared_hidden_spells_get_a_line_row_of_their_class(self):  # 150A
        rows = [_row(47241, 2, 1886), _row(200835, 2, 1282)]
        line = H.line_rows(rows, self.TEACHES)
        self.assertEqual([(r["class"], r["spell"], r["talent"]) for r in line], [(9, 50589, 0), (9, 54785, 0),
                                                                                (9, 59671, 0)])
        self.assertEqual(H.check_line_rows(rows, self.TEACHES), [])
        book = H.spellbook_rows(rows, line)
        self.assertEqual([r["spell"] for r in book], [47241, 50589, 54785, 59671, 200835])
        self.assertEqual(H.parse_json(H.render_json(line)), [{k: r[k] for k in H.JSON_HEADER_KEYS} for r in line])

    def test_a_shared_hidden_spell_of_two_classes_or_none_gets_no_line_row(self):
        rows = [_row(47241, 2, 1886), dict(_row(200835, 2, 1282), **{"class": 8})]
        self.assertEqual(H.line_rows(rows, self.TEACHES), [])
        errors = H.check_line_rows(rows, self.TEACHES)
        self.assertEqual(len(errors), 3, errors)
        self.assertIn("classes [8, 9]", errors[0])
        errors = H.check_line_rows([_row(47241, 2, 1886)], {1886: [47241]}, {50589: ""})
        self.assertIn("classes []", errors[0])
        errors = H.check_line_rows([_row(50589, 2, 1886)], self.TEACHES, {50589: ""})
        self.assertIn("is a hero_ability row", errors[0])

    def test_the_committed_table_has_no_overlap_row(self):
        rows = _sql_rows(W.HERO_SQL_PATH.read_text())
        self.assertNotIn(50589, {r["spell"] for r in rows})
        self.assertEqual([r["spell"] for r in rows if r["talent"] == 1282], [200835])


class OutputsTest(unittest.TestCase):
    def test_json_round_trips(self):
        rows = H.ability_rows(_table())
        self.assertEqual(H.parse_json(H.render_json(rows)), [{k: r[k] for k in H.JSON_HEADER_KEYS} for r in rows])

    def test_json_with_other_columns_is_refused(self):
        with self.assertRaisesRegex(ValueError, "columns"):
            H.parse_json('{"columns": ["spell"], "abilities": []}')

    def test_the_sql_creates_the_table_and_inserts_every_row(self):
        rows = H.ability_rows(_table(), _economy())
        sql = H.render_sql(rows)
        self.assertLess(sql.index("DROP TABLE IF EXISTS `hero_ability`;"), sql.index("CREATE TABLE `hero_ability` ("))
        for column in ("`category` tinyint unsigned", "`cost` tinyint unsigned", "`package` smallint unsigned",
                       "`talent` int unsigned"):
            self.assertIn(column, sql)
        self.assertIn("DELETE FROM `hero_ability`;", sql)
        self.assertIn("`replaced_by` int unsigned", sql)
        self.assertIn("(20580, 11, 1, 1, 1101, 0, 1011, 7, 0, 0, 0, 0);", sql)
        self.assertIn("(12472, 8, 0, 2, 0, 0, 1008, 3, 2, 0, 36, 0),", sql)
        self.assertIn("(116, 8, 4, 0, 0, 0, 1008, 0, 3, 1, 0, 0),", sql)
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
        self.assertEqual(rows, sorted(rows, key=lambda r: (r["class"], r["spell"])))
        # 150A: the shared hidden spells have a Warlock line row and no hero_ability row.
        line = [r for r in rows if r["spell"] in H.SHARED_HIDDEN_SPELLS]
        self.assertEqual([(r["class"], r["spell"]) for r in line], [(9, 50589), (9, 54785), (9, 59671)])
        rows = [r for r in rows if r["spell"] not in H.SHARED_HIDDEN_SPELLS]
        sql_rows = _sql_rows(W.HERO_SQL_PATH.read_text())
        self.assertEqual([{k: r[k] for k in H.JSON_HEADER_KEYS} for r in sql_rows], rows)
        self.assertEqual(H.check_rows(sql_rows), [])
        self.assertEqual(H.check_points(sql_rows), [])
        self.assertEqual(W.HERO_SQL_PATH.read_text(), H.render_sql(sql_rows))
        for row in sql_rows:
            self.assertEqual({k: row[k] for k in ("category", "cost", "package")}, H.ECONOMY.points_of(row["spell"]))
            self.assertEqual(row["replaced_by"], P.REPLACED_BY.get(row["spell"], 0))

    def test_the_hc6_file_is_not_the_target_and_sorts_first(self):
        hc6 = W.HERO_SQL_PATH.with_name("rev_classless_hero_abilities.sql")
        self.assertNotEqual(W.HERO_SQL_PATH, hc6)
        self.assertLess(hc6.name, W.HERO_SQL_PATH.name)  # applied before the H3 file that replaces its table


_SQL_ROW = re.compile(r"^\((\d+(?:, \d+){11})\)[,;]$", re.M)
_SQL_COLUMNS = ("spell", "class", "level", "kind", "races", "requires", "skill_line", "category", "cost", "package",
                "talent", "replaced_by")


def _sql_rows(sql: str) -> list[dict]:
    """The rows of a rendered hero_ability file, keyed like `ability_rows` (skill_line dropped)."""
    rows = []
    for match in _SQL_ROW.finditer(sql):
        row = dict(zip(_SQL_COLUMNS, (int(v) for v in match[1].split(", "))))
        del row["skill_line"]
        rows.append(row)
    return rows


def _economy(**overrides) -> H.Economy:
    """A small economy over `_table()` (+ Runeforging): Frostbolt in a Mage package at 3 with a second member."""
    data = {
        "categories": {1: {78: P.CORE}, 6: {53428: P.CORE}, 8: {133: P.CORE, 116: P.CORE, 120: P.CORE,
                                                                  12472: P.COOLDOWN}, 11: {20580: P.FREE}},
        "packages": (P.Package(1, 8, "Frost Kit", P.CORE, 3, (116, 120)),),
        "cost_exceptions": {},
        "replaced_by": {},
    }
    data.update(overrides)
    return H.Economy(data["categories"], data["packages"], data["cost_exceptions"], data["replaced_by"])


def _econ_table() -> dict[str, dict]:
    table = _table()
    table["MAGE"]["abilities"].append({"spell": 120, "how": "trainer", "level": 26})
    return table


class EconomyTest(unittest.TestCase):
    def test_rows_carry_category_cost_and_package(self):
        rows = {r["spell"]: r for r in H.ability_rows(_econ_table(), _economy())}
        pick = lambda r: (r["category"], r["cost"], r["package"])  # noqa: E731
        self.assertEqual(pick(rows[78]), (P.CORE, 2, 0))
        self.assertEqual(pick(rows[116]), (P.CORE, 3, 1))
        self.assertEqual(pick(rows[120]), (P.CORE, 3, 1))
        self.assertEqual(pick(rows[12472]), (P.COOLDOWN, 2, 0))
        self.assertEqual(pick(rows[20580]), (P.FREE, 0, 0))
        self.assertEqual(H.check_points(rows.values(), _economy()), [])

    def test_a_cost_exception(self):
        economy = _economy(cost_exceptions={133: 1})
        self.assertEqual(economy.points_of(133), {"category": P.CORE, "cost": 1, "package": 0})
        self.assertEqual(economy.points_of(999), {"category": None, "cost": None, "package": 0})

    def _errors(self, rows=None, **overrides) -> list[str]:
        economy = _economy(**overrides)
        return H.check_points(H.ability_rows(_econ_table(), economy) if rows is None else rows, economy)

    def assertError(self, errors: list[str], text: str):  # noqa: N802
        self.assertTrue(any(text in e for e in errors), errors)

    def test_an_unclassified_row_is_refused(self):
        table = _econ_table()
        table["MAGE"]["abilities"].append({"spell": 999, "how": "trainer", "level": 10})
        economy = _economy()
        self.assertError(H.check_points(H.ability_rows(table, economy), economy), "999 (class 8) has no category")

    def test_a_classified_spell_missing_from_the_table_is_refused(self):
        categories = _economy().categories
        categories[8][555] = P.UTILITY
        self.assertError(self._errors(categories=categories), "555 (class 8) is classified but is no Hero ability")

    def test_a_spell_classified_under_another_class_is_refused(self):
        categories = _economy().categories
        del categories[1][78]
        categories[8][78] = P.CORE
        self.assertError(self._errors(categories=categories), "spell 78 is classified under class 8")

    def test_package_rows_must_share_category_and_cost_and_class(self):
        rows = H.ability_rows(_econ_table(), _economy())
        by_spell = {r["spell"]: r for r in rows}
        by_spell[120]["cost"] = 2
        self.assertError(self._errors(rows), "members differ in category or cost")
        rows = H.ability_rows(_econ_table(), _economy())
        next(r for r in rows if r["spell"] == 120)["class"] = 1
        self.assertError(self._errors(rows), "member 120 is class 1, the package class 8")

    def test_free_costs_nothing_and_costs_stay_within_1_to_3(self):
        rows = H.ability_rows(_econ_table(), _economy())
        next(r for r in rows if r["spell"] == 20580)["cost"] = 2
        next(r for r in rows if r["spell"] == 133)["cost"] = 4
        next(r for r in rows if r["spell"] == 78)["cost"] = 0
        errors = self._errors(rows)
        self.assertError(errors, "spell 20580: a Free ability costs 2")
        self.assertError(errors, "spell 133: cost 4 is outside 1-3")
        self.assertError(errors, "spell 78: cost 0 is outside 1-3")

    def test_contradictions_in_the_data_are_refused(self):
        member_elsewhere = _economy().categories
        member_elsewhere[8][120] = P.UTILITY
        cases = (
            ({"packages": (P.Package(2, 8, "Frost Kit", P.CORE, 3, (116, 120)),)}, "expected 1"),
            ({"categories": member_elsewhere}, "member 120 is Utility, the package Core"),
            ({"packages": (P.Package(1, 1, "Frost Kit", P.CORE, 3, (116, 120)),)}, "is not in class 1's CATEGORIES"),
            ({"packages": (P.Package(1, 8, "A", P.CORE, 3, (116,)), P.Package(2, 8, "B", P.CORE, 3, (116, 120)))},
             "spell 116 is in package 1 and package 2"),
            ({"cost_exceptions": {116: 1}}, "a cost exception for a package member"),
            ({"cost_exceptions": {20580: 1}}, "a cost exception for a Free ability"),
            ({"categories": {**_economy().categories, 2: {78: P.CORE}}}, "class 1 and class 2"),
        )
        for overrides, text in cases:
            with self.subTest(text=text):
                self.assertError(_economy(**overrides).check_data(), text)

    def test_a_replaced_ability_names_a_talent_ability_of_its_class(self):  # 147A
        economy = _economy(replaced_by={133: 36})
        rows = {r["spell"]: r for r in H.ability_rows(_econ_table(), economy)}
        self.assertEqual(rows[133]["replaced_by"], 36)
        self.assertEqual(rows[116]["replaced_by"], 0)
        self.assertEqual(H.check_points(rows.values(), economy), [])
        self.assertError(self._errors(replaced_by={78: 36}), "names talent 36, which is no talent ability of class 1")
        self.assertError(self._errors(replaced_by={133: 99}), "names talent 99")
        self.assertError(self._errors(replaced_by={12472: 36}), "a talent ability cannot be replaced")
        self.assertError(self._errors(replaced_by={20580: 36}), "a Free ability cannot be replaced")
        self.assertError(self._errors(replaced_by={4242: 36}), "REPLACED_BY lists a spell CATEGORIES does not classify")


# Abilities per category and class (classless-ui.H3-CLASSIFICATION.md, Summary, then the 145A Free pass): Core, Buff,
# Utility, Cooldown, Defensive, Mobility, Flavor, Free.
CLASSIFICATION_COUNTS = {
    1: (27, 4, 10, 4, 5, 3, 0, 0), 2: (30, 13, 12, 6, 3, 0, 1, 0), 3: (38, 3, 17, 4, 2, 1, 13, 0),
    4: (32, 1, 10, 4, 5, 3, 5, 0), 5: (29, 6, 11, 12, 3, 1, 2, 0), 6: (35, 1, 6, 10, 5, 0, 2, 1),
    7: (35, 6, 11, 7, 1, 1, 6, 0), 8: (27, 6, 10, 6, 8, 1, 29, 0), 9: (42, 3, 11, 7, 4, 3, 6, 0),
    11: (41, 6, 19, 7, 4, 3, 5, 0),
}


class EconomyDataTest(unittest.TestCase):
    """lib/hero_ability_points_data.py against the H3 classification (revision 3) and rulings."""

    def test_the_data_is_consistent(self):
        self.assertEqual(H.ECONOMY.check_data(), [])

    def test_categories_per_class_match_the_classification(self):
        self.assertEqual(set(P.CATEGORIES), set(CLASSIFICATION_COUNTS))
        for class_id, counts in CLASSIFICATION_COUNTS.items():
            got = tuple(sum(1 for c in P.CATEGORIES[class_id].values() if c == n) for n in range(8))
            self.assertEqual(got, counts, class_id)
        self.assertEqual(sum(len(spells) for spells in P.CATEGORIES.values()), 695)

    def test_packages(self):
        self.assertEqual(len(P.PACKAGES), 45)
        self.assertEqual([p.id for p in P.PACKAGES], list(range(1, 46)))
        by_name = {p.name: p for p in P.PACKAGES}
        self.assertEqual(len(by_name), 45)
        at_3 = {p.name for p in P.PACKAGES if p.cost == 3}
        self.assertEqual(at_3, {"Warrior Stances", "Paladin Auras", "Rogue Poisons", "Runeforging",
                                "Shaman Attunements"})  # 131B, 137A
        self.assertTrue(all(p.cost == 2 for p in P.PACKAGES if p.name not in at_3))
        self.assertEqual(len(by_name["Portal Mastery"].members), 26)
        self.assertEqual(by_name["Portal Mastery"].category, P.FLAVOR)
        self.assertEqual(set(by_name["Defensive Stance"].members), {71, 355})  # 129
        self.assertIn(53428, by_name["Runeforging"].members)
        # 145A
        self.assertEqual(set(by_name["Warrior Stances"].members), {2457, 2458, 12678})
        self.assertEqual(set(by_name["Blood Presence"].members), {48266, 56222, 49410})
        tracking = by_name["Hunter Tracking"]
        self.assertEqual((tracking.id, tracking.class_id, tracking.category, tracking.cost),
                         (43, P.HUNTER, P.FLAVOR, 2))
        self.assertEqual(set(tracking.members), {1494, 19878, 19879, 19880, 19882, 19883, 19884, 19885})
        plague, icy = by_name["Plague Strike"], by_name["Icy Touch"]
        self.assertEqual((plague.id, plague.class_id, plague.category, plague.cost), (44, P.DEATH_KNIGHT, P.CORE, 2))
        self.assertEqual(set(plague.members), {45462, 59879})
        self.assertEqual((icy.id, icy.class_id, icy.category, icy.cost), (45, P.DEATH_KNIGHT, P.CORE, 2))
        self.assertEqual(set(icy.members), {45477, 59921})

    def test_rulings(self):
        points = H.ECONOMY.points_of
        self.assertEqual(points(5500), {"category": P.FLAVOR, "cost": 1, "package": 0})    # Sense Demons, 138
        self.assertEqual(points(20608), {"category": P.UTILITY, "cost": 2, "package": 0})  # Reincarnation, 138
        self.assertEqual(points(75)["category"], P.CORE)                                  # Auto Shot, 130B
        self.assertEqual(points(1161)["package"], 0)                                      # Challenging Shout, 136A
        self.assertEqual(points(1494), {"category": P.FLAVOR, "cost": 2, "package": 43})  # a tracker, 145A
        self.assertEqual(points(12678), {"category": P.CORE, "cost": 3, "package": 1})    # Stance Mastery, 145A
        self.assertEqual(P.COST_EXCEPTIONS, {5500: 1, 5502: 1, 5225: 1, 1860: 1, 20719: 1, 2836: 1})  # 138, 145A
        for spell in (5502, 5225, 1860, 20719, 2836):
            self.assertEqual(points(spell), {"category": P.FLAVOR, "cost": 1, "package": 0}, spell)
        free = [spell for spells in P.CATEGORIES.values() for spell, c in spells.items() if c == P.FREE]
        self.assertEqual(free, [61455])                                                   # Runic Focus, 145A
        self.assertEqual(points(61455), {"category": P.FREE, "cost": 0, "package": 0})
        self.assertEqual(P.REPLACED_BY, {1122: 60092, 18540: 60092})  # Legion's Call: Inferno, Ritual of Doom (147A)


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
