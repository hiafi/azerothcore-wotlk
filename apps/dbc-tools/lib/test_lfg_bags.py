"""
Random dungeon bags: the table (lib/lfg_bags_data.py) against the plan, and the files write_lfg_bags.py renders from it
(rev_lfg_random_bags.sql, rev_lfg_random_bags_gear.sql and the source/items.csv rows). Design:
.agents/plans/lfg-satchels/lfg-satchels.PLAN.md (designer, 2027-01-02). The rules that read the tables are C++
(src/server/game/Entities/Player/LfgBags.h, tested in src/test/server/game/Entities/LfgBagsTest.cpp).

`ItemTests` replays the item data (about 90 s), `GearListTests` loads the boss loot (about 100 s and 3 GB).

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_lfg_bags.py [TableTests FileTests ...]
"""

from __future__ import annotations

import re
import struct
import sys
import unittest
from collections import Counter
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
# Run directly, lib/ is first on the path, and its source.py would shadow the `source` package.
sys.path[:] = [str(TOOL_ROOT)] + [p for p in sys.path if Path(p or ".").resolve() != TOOL_ROOT / "lib"]

import write_lfg_bags as W  # noqa: E402
from lib import lfg_bags_data as T  # noqa: E402
from lib.table_testkit import codestyle_sql  # noqa: E402

LEVELS = range(15, 61)
PRIMARIES = {T.STRENGTH, T.AGILITY, T.INTELLECT, T.SPIRIT}
MANA_REGENERATION = 43
TANK_STATS = {T.DODGE, T.PARRY, T.BLOCK, 12}   # 12 Defense
CLOTH, LEATHER, MAIL, PLATE = 1, 2, 3, 4
# The heaviest armor each class trains. custom_weapon_proficiency.cpp grants it from level 1 on this server. A Hero gets
# the type of its chest piece; counted here in the one its focus wears most.
ARMOR = {T.WARRIOR: PLATE, T.PALADIN: PLATE, T.DEATH_KNIGHT: PLATE, T.HUNTER: MAIL, T.SHAMAN: MAIL, T.ROGUE: LEATHER,
         T.DRUID: LEATHER, T.PRIEST: CLOTH, T.MAGE: CLOTH, T.WARLOCK: CLOTH}
HERO_ARMOR = {T.STRENGTH: PLATE, T.AGILITY: LEATHER, T.INTELLECT: CLOTH, T.SPIRIT: CLOTH}
ARMOR_TYPE_SLOTS = {1, 3, 5, 20, 6, 7, 8, 9, 10}
SHIELD, HELD, ANY_SLOTS, RELIC = 14, 23, {2, 11, 12, 16}, 28
RELIC_CLASS = {7: T.PALADIN, 8: T.DRUID, 9: T.SHAMAN, 10: T.DEATH_KNIGHT}


def names(kind: int, key: int, level: int) -> list[str]:
    return [row["name"] for row in T.supply_at(kind, key, level)]


def spec(name: str) -> T.Spec:
    return next(s for s in T.SPECS if s.name == name)


def fitting(items: list[dict], kind: int, who: T.Spec, level: int) -> list[dict]:
    """LfgBags::StatItemFits, for a player with every kind of item equipped."""
    wanted = {*who.primary, *who.secondary}
    if kind == T.GEM and who.healer:
        wanted.add(T.G.MP5)
    return [i for i in items if i["kind"] == kind and i["min_level"] <= level <= i["max_level"]
            and wanted.issuperset(i["stats"])]


class TableTests(unittest.TestCase):
    def test_every_class_spec_has_a_row(self):
        per_class = Counter(s.cls for s in T.SPECS if not s.tank or s.name in (
            "Protection Warrior", "Protection Paladin", "Blood Death Knight"))
        self.assertEqual(per_class, {**{c: 3 for c in range(1, 12) if c != T.HERO}, T.HERO: 4})
        self.assertEqual(Counter(s.cls for s in T.SPECS if s.default), {c: 1 for c in range(1, 12)})
        self.assertTrue(all(not s.tank for s in T.SPECS if s.default))
        keys = [(s.spec, s.tank) for s in T.SPECS]
        self.assertEqual(len(keys), len(set(keys)))

    def test_spec_stats(self):
        for s in T.SPECS:
            with self.subTest(s.name):
                self.assertTrue(PRIMARIES.issuperset(s.primary))
                self.assertFalse(PRIMARIES & set(s.secondary))
                self.assertEqual(s.tank, bool(TANK_STATS & set(s.secondary)))
                self.assertEqual(s.tank, TANK_STATS.issuperset(s.secondary))
                if not s.tank:
                    self.assertEqual(len(s.secondary), 6 if s.cls == T.HERO else 3)

    def test_spec_stats_follow_the_sim_weights(self):
        """Hand-copied samples of the plan's table."""
        for name, primary, secondary in (
            ("Marksmanship Hunter", (T.AGILITY,), {T.CRIT, T.HASTE, T.VERSATILITY}),
            ("Restoration Shaman", (T.INTELLECT,), {T.COOLDOWN_HASTE, T.HASTE, T.MASTERY}),
            ("Balance Druid", (T.SPIRIT,), {T.CRIT, T.HASTE, T.MASTERY}),
            ("Discipline Priest", (T.INTELLECT, T.SPIRIT), {T.MASTERY, T.HASTE, T.CRIT}),
            ("Destruction Warlock", (T.INTELLECT,), {T.HASTE, T.PROC_CHANCE, T.MASTERY}),
            ("Feral Druid, tank", (T.AGILITY,), {T.DODGE}),
            ("Blood Death Knight", (T.STRENGTH,), {T.DODGE, T.PARRY}),
            ("Protection Paladin", (T.STRENGTH,), {T.BLOCK, T.DODGE, T.PARRY}),
        ):
            self.assertEqual((spec(name).primary, set(spec(name).secondary)), (primary, secondary), name)

    def test_potions_at_the_level_edges(self):
        for level, healing, mana in ((15, "Healing Potion", "Lesser Mana Potion"),
                                     (20, "Healing Potion", "Lesser Mana Potion"),
                                     (21, "Greater Healing Potion", "Lesser Mana Potion"),
                                     (22, "Greater Healing Potion", "Mana Potion"),
                                     (34, "Greater Healing Potion", "Greater Mana Potion"),
                                     (35, "Superior Healing Potion", "Greater Mana Potion"),
                                     (45, "Major Healing Potion", "Superior Mana Potion"),
                                     (49, "Major Healing Potion", "Major Mana Potion"),
                                     (60, "Major Healing Potion", "Major Mana Potion")):
            self.assertEqual((names(T.HEALING, 0, level), names(T.MANA, 0, level)), ([healing], [mana]), level)

    def test_elixirs_at_the_level_edges(self):
        for name, level, battle, guardian in (
            ("Arms Warrior", 19, "Elixir of Lion's Strength", "Elixir of Minor Fortitude"),
            ("Arms Warrior", 60, "Elixir of Giants", "Elixir of Superior Defense"),
            ("Protection Warrior", 45, "Elixir of Brute Force", "Elixir of Superior Defense"),
            ("Protection Warrior", 15, "Elixir of Lion's Strength", "Elixir of Minor Defense"),
            ("Combat Rogue", 46, "Elixir of the Mongoose", "Elixir of Superior Defense"),
            ("Combat Rogue, tank", 29, "Elixir of Agility", "Elixir of Greater Defense"),
            ("Fire Mage", 36, "Elixir of Minor Precision", "Elixir of Wisdom"),
            ("Fire Mage", 37, "Arcane Elixir", "Elixir of Greater Intellect"),
            ("Holy Priest", 40, "Elixir of Greater Firepower", "Elixir of Greater Intellect"),
            ("Holy Priest", 47, "Greater Arcane Elixir", "Elixir of the Sages"),
        ):
            who = spec(name)
            self.assertEqual((names(T.BATTLE, who.battle, level), names(T.GUARDIAN, who.guardian, level)),
                             ([battle], [guardian]), f"{name} {level}")

    def test_every_spec_and_level_has_supplies(self):
        """At least one item of every kind, for every spec at every level 15 to 60."""
        items = T.stat_items()
        for s in T.SPECS:
            for level in LEVELS:
                with self.subTest(spec=s.name, level=level):
                    self.assertEqual(len(T.supply_at(T.HEALING, 0, level)), 1)
                    self.assertEqual(len(T.supply_at(T.MANA, 0, level)), 1)
                    self.assertEqual(len(T.supply_at(T.BATTLE, s.battle, level)), 1)
                    self.assertEqual(len(T.supply_at(T.GUARDIAN, s.guardian, level)), 1)
                    for skill in T.BUNDLES:
                        self.assertTrue(T.supply_at(T.BUNDLE, skill, level))
                    for stat in s.secondary:
                        self.assertEqual(len(T.supply_at(T.MISSIVE, stat, level)), 1)
                    enchants = fitting(items, T.ENCHANT, s, level)
                    self.assertTrue([e for e in enchants if not e["worn"][0]])   # also without any equipment
                    self.assertTrue(all(("Lesser" in e["name"]) == (level < 60) for e in enchants))
                    self.assertEqual(bool(fitting(items, T.GEM, s, level)), level == 60)
                    self.assertEqual(len(fitting(items, T.META, s, level)), 5 if level == 60 else 0)
            for stat in ((T.STAMINA,) if s.tank else s.primary):
                self.assertEqual(len(T.supply_at(T.FLASK, stat, 60)), 1)

    def test_bundle_edges(self):
        bar = [(r["name"], r["min_count"], r["max_count"]) for level in (25, 26, 45, 46, 55, 56)
               for r in T.supply_at(T.BUNDLE, T.BLACKSMITHING, level)]
        self.assertEqual(bar, [("Bronze Bar", 8, 10), ("Steel Bar", 8, 10), ("Mithril Bar", 8, 10),
                               ("Thorium Bar", 6, 8), ("Thorium Bar", 6, 8), ("Thorium Bar", 8, 10)])
        self.assertEqual({(r["choice"], r["name"]) for r in T.supply_at(T.BUNDLE, T.ENCHANTING, 60)},
                         {(0, "Illusion Dust"), (0, "Greater Eternal Essence")})
        self.assertEqual(len({r["choice"] for r in T.supply_at(T.BUNDLE, T.JEWELCRAFTING, 60)}), 6)

    def test_bonus_weights_are_percents(self):
        for key, (missive, rows) in T.BONUSES.items():
            self.assertAlmostEqual(missive + sum(weight for _item, weight in rows), 100, msg=key)
        self.assertEqual(len(T.RAID_SCROLLS), 17)

    def test_bags(self):
        bags = T.bags()
        normal_first = {band.first for band in T.BANDS}
        normal_repeat = {band.repeat for band in T.BANDS}
        for level in (1, 15, 59, 60, 80):
            rows = {b["entry"]: b for b in bags if b["min_level"] <= level <= b["max_level"]}
            self.assertEqual(set(rows), {*normal_first, *normal_repeat, 70700, 70706})
            self.assertEqual(len(rows), sum(b["min_level"] <= level <= b["max_level"] for b in bags))
            for entry, bag in rows.items():
                self.assertEqual(bool(bag["gear"]), entry in normal_first)
                self.assertEqual(bag["guardian"], entry in normal_first or entry == 70700)
                self.assertEqual(bag["bonus_chance"], 10 if bag["guardian"] else 0)
                self.assertEqual(bag["bundles"], 2 if entry == 70700 else 1)
        at = {(b["entry"], b["min_level"]): (b["enchant_chance"], b["gem_chance"], b["single_roll"]) for b in bags}
        self.assertEqual(at[51999, 1], (100, 0, 0))
        self.assertEqual(at[52003, 60], (50, 50, 0))
        self.assertEqual(at[70701, 1], (25, 0, 0))
        self.assertEqual(at[70705, 60], at[70706, 1])
        self.assertEqual(at[70706, 1], (12.5, 12.5, 1))
        self.assertEqual(at[70700, 1], (100, 100, 0))

    def test_left_out_items(self):
        for item in T.stat_items():
            self.assertNotRegex(item["name"], "Crusader|Spellsurge|Blade Warding|Swiftness|Subtlety|Steelweave")
        gems = {i["item"] for i in T.stat_items() if i["kind"] != T.ENCHANT}
        self.assertEqual(gems, {*range(70720, 70757), *range(70810, 70815)})

    def test_mana_regeneration_gems_are_for_healers(self):
        items = T.stat_items()
        mp5 = {i["item"] for i in items if T.G.MP5 in i["stats"]}
        for s in T.SPECS:
            self.assertEqual(bool(mp5 & {i["item"] for i in fitting(items, T.GEM, s, 60)}), s.healer, s.name)


class FileTests(unittest.TestCase):
    def test_the_files_match_the_table(self):
        self.assertEqual(W.SQL_PATH.read_text(), W.render_sql(), "stale: run write_lfg_bags.py")
        self.assertEqual(W.ITEMS_CSV.read_text(), W.render_csv(W.ITEMS_CSV.read_text()), "stale: run write_lfg_bags.py")

    def test_codestyle(self):
        for path in (W.SQL_PATH, W.GEAR_SQL_PATH):
            result = codestyle_sql(path.read_text().rstrip("\n"))
            self.assertEqual(result.returncode, 0, result.stdout)

    def test_other_rows_are_left_alone(self):
        """Only the bags of the two queues; 52004 and later are the TBC and Wrath ones."""
        sql = W.SQL_PATH.read_text()
        for entry in (52004, 52005, 10054):
            self.assertNotRegex(sql, rf"^\({entry},|= {entry}\b|AND {entry}\b")
        self.assertNotIn("RewardMoney", sql)
        self.assertNotIn("RewardXPDifficulty", sql)

    def test_it_applies_after_the_heroic_rewards(self):
        """The updater runs pending files by name; that file's upsert of quest 90001 and loot of 70700 come first."""
        self.assertTrue((W.SQL_DIR / "rev_lfg_classic_heroic_rewards.sql").exists())
        self.assertGreater(W.SQL_PATH.name, "rev_lfg_classic_heroic_rewards.sql")


class ItemTests(unittest.TestCase):
    """Against the replayed item data: the items exist under the names and levels the table says."""

    @classmethod
    def setUpClass(cls):
        from lib import item_variants, spell_tables  # noqa: PLC0415

        cls.items = spell_tables.load_live_item_template_rows()
        tables, _catalog = item_variants.load_itemization_tables()
        cls.stats = {}
        shapes: dict[int, set[int]] = {}
        for row in tables["item_shape_stat"].values():
            for one in row if isinstance(row, list) else (row,):
                shapes.setdefault(int(one["shape_id"]), set()).add(int(one["stat_type"]))
        for (entry,), row in tables["item_itemization"].items():
            cls.stats[entry] = {s for c in ("primary_shape_id", "secondary_shape_id")
                                for s in shapes.get(int(row[c] or 0), ())}
        cls.gear = gear_from_sql()
        cls.windows = finder_windows()

    def test_supplies(self):
        for row in T.supplies():
            item = self.items.get(row["item"])
            self.assertIsNotNone(item, row["name"])
            self.assertEqual(item["name"], row["name"])
            if row["kind"] in (T.HEALING, T.MANA, T.BATTLE, T.GUARDIAN, T.FLASK):
                self.assertEqual(max(int(item["RequiredLevel"]), 1), row["min_level"], row["name"])

    def test_stat_items(self):
        for row in T.stat_items():
            self.assertEqual(self.items[row["item"]]["name"], row["name"])

    def test_fallback_loot_covers_every_bag(self):
        self.assertEqual({row["entry"] for row in T.fallback_loot()}, {row["entry"] for row in T.bags()})

    def test_repeat_bags_are_copies(self):
        for band in (*T.BANDS, T.HEROIC_BAND):
            first, repeat = self.items[band.first], self.items[band.repeat]
            for column in W.ITEM_COLUMNS:
                if column not in ("entry", "VerifiedBuild"):
                    self.assertEqual(str(first[column]), str(repeat[column]), f"{band.repeat} {column}")

    def test_gear_items(self):
        for dungeon, entries in self.gear.items():
            self.assertIn(dungeon, self.windows)
            for entry in entries:
                self.assertEqual(int(self.items[entry]["Quality"]), W.QUALITY_RARE, entry)
                self.assertLessEqual(int(self.items[entry]["RequiredLevel"]), 60, entry)
                self.assertIn(entry, self.stats)

    def gear_counts(self, who: T.Spec) -> dict[int, tuple[int, int]]:
        """Level -> the pieces that fit the spec, and those among them with a tank stat."""
        armor = HERO_ARMOR[who.primary[0]] if who.cls == T.HERO else ARMOR[who.cls]
        out = {}
        for level in LEVELS:
            pool = {e for dungeon, entries in self.gear.items()
                    if self.windows[dungeon][0] <= level <= self.windows[dungeon][1] for e in entries}
            fits = [e for e in pool if self.gear_fits(e, who, armor, level)]
            out[level] = (len(fits), sum(bool(TANK_STATS & self.stats[e]) for e in fits))
        return out

    def gear_fits(self, entry: int, who: T.Spec, armor: int, level: int) -> bool:
        """LfgBags::GearFits after CanUseItem, for a player who trained every weapon of the spec."""
        item, stats = self.items[entry], self.stats[entry]
        inventory, subclass = int(item["InventoryType"]), int(item["subclass"])
        classes = int(item["AllowableClass"])
        if int(item["RequiredLevel"]) > level or not (classes == -1 or classes & (1 << (who.cls - 1))):
            return False
        if stats & PRIMARIES and not stats & set(who.primary):
            return False
        if stats & TANK_STATS and not who.tank:
            return False
        if MANA_REGENERATION in stats and not {T.INTELLECT, T.SPIRIT} & set(who.primary):
            return False
        if int(item["class"]) == 2:
            return subclass in who.weapons
        if inventory in ARMOR_TYPE_SLOTS:
            return subclass == armor
        if inventory == RELIC:
            return who.cls in (RELIC_CLASS[subclass], T.HERO)
        return (inventory in ANY_SLOTS or (inventory == SHIELD and who.shield) or (inventory == HELD and who.held))

    def test_every_spec_finds_gear(self):
        """Nobody falls back to the second crafting bundle for want of gear (before the pieces already owned)."""
        for s in T.SPECS:
            counts = self.gear_counts(s)
            self.assertEqual([level for level, (count, _tank) in counts.items() if not count], [], s.name)


class GearListTests(unittest.TestCase):
    def test_the_gear_file_matches_the_boss_loot(self):
        self.assertEqual(W.GEAR_SQL_PATH.read_text(), W.render_gear_sql(W.load_gear_rows()),
                         "stale: run write_lfg_bags.py")


def gear_from_sql() -> dict[int, set[int]]:
    out: dict[int, set[int]] = {}
    for dungeon, item in re.findall(r"^\((\d+), (\d+), '", W.GEAR_SQL_PATH.read_text(), re.M):
        out.setdefault(int(dungeon), set()).add(int(item))
    return out


def finder_windows() -> dict[int, tuple[int, int]]:
    """Finder entry -> its level window: the stock LFGDungeons.dbc and the declared rows."""
    import write_journal  # noqa: PLC0415

    path = write_journal._var("var", "extractors", "dbc", "LFGDungeons.dbc")
    if path is None:
        raise unittest.SkipTest("no var/extractors/dbc/LFGDungeons.dbc here or in the shared checkout")
    data = path.read_bytes()
    _magic, count, fields, size, _strings = struct.unpack_from("<4sIIII", data, 0)
    rows = (struct.unpack_from(f"<{fields}I", data, 20 + i * size) for i in range(count))
    out = {row[0]: (row[18], row[19]) for row in rows}
    text = "\n".join(p.read_text(encoding="utf-8") for p in sorted(W.LFG_SOURCES.glob("lfg_*.py")))
    for call in re.findall(r"^lfg_(?:dungeon|override)\((.*?)\)$", text, re.M | re.S):
        level = {key: int(value) for key, value in re.findall(r"(min_level|max_level)=(\d+)", call)}
        if level:
            out[int(re.match(r"\s*(\d+)", call)[1])] = (level["min_level"], level["max_level"])
    return out


if __name__ == "__main__":
    unittest.main()
