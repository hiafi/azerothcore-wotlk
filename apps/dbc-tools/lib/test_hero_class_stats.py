"""Tests for lib/hero_class_stats.py (Classless Hero HC2: class 10 creation rows)."""

import unittest

from lib import hero_class_stats as hcs

# The live level 60 and 80 rows of the nine averaged classes (player_class_stats, 2026-12-11).
LIVE = {
    60: {1: (1689, 0, 120, 80, 110, 30, 45), 2: (1381, 1512, 105, 65, 100, 70, 75),
         3: (1467, 1720, 55, 125, 90, 65, 70),
         4: (1523, 0, 80, 130, 75, 35, 50), 5: (1397, 1376, 35, 40, 50, 120, 125),
         7: (1423, 1520, 85, 55, 95, 90, 100), 8: (1370, 1213, 30, 35, 45, 125, 120),
         9: (1414, 1373, 45, 50, 65, 110, 115), 11: (1483, 1244, 65, 60, 70, 100, 110)},
    80: {1: (8121, 0, 174, 113, 159, 36, 59), 2: (6934, 4394, 151, 90, 143, 98, 105),
         3: (7324, 5046, 74, 181, 128, 90, 97),
         4: (7604, 0, 113, 189, 105, 43, 67), 5: (6960, 3863, 43, 51, 67, 174, 181),
         7: (6939, 4396, 120, 74, 136, 128, 143), 8: (6963, 3268, 36, 43, 59, 181, 174),
         9: (7136, 3856, 59, 67, 89, 159, 166), 11: (7417, 3496, 89, 82, 98, 143, 159)},
}


def _rows(per_level: dict[int, dict[int, tuple]]) -> dict[tuple[int, int], dict]:
    """Every level 1-80 of the classes gets the given level's numbers (only the levels under test are checked)."""
    level_data = per_level[60]
    rows = {}
    for level in range(1, hcs.MAX_LEVEL + 1):
        data = per_level.get(level, level_data)
        for class_id, values in data.items():
            rows[(class_id, level)] = dict(zip(("BaseHP", "BaseMana", *hcs.STATS), values))
    return rows


class StatRowsTest(unittest.TestCase):
    def test_the_bonus_formulas_mirror_the_core(self):
        self.assertEqual(hcs.health_from_stamina(15), 15)
        self.assertEqual(hcs.health_from_stamina(20), 20)
        self.assertEqual(hcs.health_from_stamina(110), 20 + 90 * 10)
        self.assertEqual(hcs.mana_from_intellect(12), 12)
        self.assertEqual(hcs.mana_from_intellect(125), 20 + 105 * 15)

    def test_level_60_is_the_ruled_blend(self):
        row = hcs.hero_rows(_rows(LIVE))[59]
        self.assertEqual(row["Level"], 60)
        self.assertEqual([row[s] for s in hcs.STATS], [69, 71, 78, 83, 90])
        self.assertEqual((row["BaseHP"], row["BaseMana"]), (2009, 1843))

    def test_level_80_follows_the_formula(self):
        # The handoff's example said BaseMana 3,928 at 80; the ruled formula gives 4,228 (Mage 3,268 + 2,435 for
        # 181 Intellect - 1,475 for the Hero's 117).
        row = hcs.hero_rows(_rows(LIVE))[79]
        self.assertEqual([row[s] for s in hcs.STATS], [95, 99, 109, 117, 128])
        self.assertEqual((row["BaseHP"], row["BaseMana"]), (8621, 4228))

    def test_totals_equal_a_warrior_and_a_mage(self):
        rows = _rows(LIVE)
        for row in hcs.hero_rows(rows):
            level = row["Level"]
            warrior, mage = rows[(1, level)], rows[(8, level)]
            self.assertEqual(row["BaseHP"] + hcs.health_from_stamina(row["Stamina"]),
                             warrior["BaseHP"] + hcs.health_from_stamina(warrior["Stamina"]))
            self.assertEqual(row["BaseMana"] + hcs.mana_from_intellect(row["Intellect"]),
                             mage["BaseMana"] + hcs.mana_from_intellect(mage["Intellect"]))

    def test_every_level_once_and_the_death_knight_ignored(self):
        rows = _rows(LIVE)
        rows.update({(6, level): dict.fromkeys(("BaseHP", "BaseMana", *hcs.STATS), 9999) for level in range(1, 81)})
        out = hcs.hero_rows(rows)
        self.assertEqual([r["Level"] for r in out], list(range(1, 81)))
        self.assertEqual({r["Class"] for r in out}, {10})
        self.assertEqual(out[59]["Strength"], 69)

    def test_a_missing_source_row_names_it(self):
        rows = _rows(LIVE)
        del rows[(9, 42)]
        with self.assertRaisesRegex(KeyError, "class 9 level 42"):
            hcs.hero_rows(rows)

    def test_round_half_up(self):
        self.assertEqual(hcs.round_half_up(68.5), 69)
        self.assertEqual(hcs.round_half_up(77.77), 78)
        self.assertEqual(hcs.round_half_up(82.4), 82)


class CreationRowsTest(unittest.TestCase):
    INFOS = {(race, cls): {"race": race, "class": cls, "map": 0, "zone": 12, "position_x": "-8949.95",
                           "position_y": "-132.493", "position_z": "83.5312", "orientation": "0"}
             for race in hcs.RACES for cls in (1, 2)}

    def test_one_create_info_row_per_race_from_the_warrior_and_the_blood_elf_paladin(self):
        infos = dict(self.INFOS)
        infos[(10, 2)] = {**infos[(10, 2)], "zone": 3431}
        del infos[(10, 1)]
        rows = hcs.create_info_rows(infos)
        self.assertEqual([r["race"] for r in rows], list(hcs.RACES))
        self.assertEqual({r["class"] for r in rows}, {10})
        self.assertEqual(rows[hcs.RACES.index(10)]["zone"], 3431)

    def test_actions_keep_attack_and_racials_on_the_main_bar(self):
        live = [
            {"race": 2, "class": 1, "button": 72, "action": 6603, "type": 0},
            {"race": 2, "class": 1, "button": 73, "action": 78, "type": 0},     # Heroic Strike: dropped
            {"race": 2, "class": 1, "button": 74, "action": 20572, "type": 0},  # Blood Fury -> Shaman variant
            {"race": 2, "class": 1, "button": 84, "action": 6603, "type": 0},   # another stance bar: dropped
            {"race": 10, "class": 2, "button": 0, "action": 6603, "type": 0},
            {"race": 10, "class": 2, "button": 1, "action": 21084, "type": 0},  # Seal: dropped
            {"race": 10, "class": 2, "button": 3, "action": 28730, "type": 0},
            {"race": 10, "class": 1, "button": 72, "action": 1, "type": 0},     # no BE warrior: ignored
            {"race": 1, "class": 1, "button": 82, "action": 59752, "type": 0},
            {"race": 1, "class": 8, "button": 0, "action": 133, "type": 0},     # other classes: ignored
        ]
        rows = hcs.action_rows(live)
        self.assertEqual([(r["race"], r["button"], r["action"]) for r in rows],
                         [(1, 0, 59752), (2, 0, 6603), (2, 1, 33697), (10, 0, 6603), (10, 1, 28730)])
        self.assertEqual({r["class"] for r in rows}, {10})

    def test_the_migration_deletes_before_it_inserts(self):
        sql = hcs.render_migration(hcs.hero_rows(_rows(LIVE)), hcs.create_info_rows(self.INFOS),
                                   [{"race": 1, "class": 10, "button": 0, "action": 6603, "type": 0}])
        for table in ("playercreateinfo", "playercreateinfo_action", "player_class_stats"):
            self.assertLess(sql.index(f"DELETE FROM `{table}`"), sql.index(f"INSERT INTO `{table}`"))
        self.assertIn("(10, 60, 2009, 1843, 69, 71, 78, 83, 90)", sql)
        self.assertNotIn(";;", sql)


if __name__ == "__main__":
    unittest.main()
