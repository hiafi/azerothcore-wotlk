"""
Sunken Temple build, the dungeon quests WP (Q; the dungeon doc's Dungeon quests walkthrough, decisions 66 A to 71;
boss-rework-systems.md section 14; HANDOFF section 10): the entrance NPC Jin'zakk (302220), the seven reward items,
the capstone's three epic lock lines and the hand SQL rev_dungeon_quests_sunken_temple.sql.

Checks:
  - the SQL: 3528 at XP difficulty 9 with the Essence of Hakkar drop gone (the Avatar's death fills the egg); 1445 at
    10 fetishes, 1475 neutral at 5 tablets with its green pair, 4143 neutral, filed under Sunken Temple and grouped
    with 4146 (4148 still opens from either); 1446's third blue; 3446 leading into 3447 at the altar; the chain
    lockouts cleared (1444, 1469, 4142); 90126 by upsert with its fail-closed clear and the four drakes as objectives;
    the map-109 tablet chest 301630 (a copy of 37099, not group-shared; the stock chest untouched) and its 27
    tablets on the upper ring's floor, spread out, off every drake arena, pull, mechanic spot and stair top; the NPC's
    spawn (normal only) with its starters and enders; every stock UPDATE guarded on the stock values; no reward looked
    up by name; no faction city in the new text;
  - kill credit: 90126's four objectives are normal boss entries with heroic bodies (never skipped);
  - the NPC: a faction 35 civilian quest giver at level 45 in Q's slice, normal only, an `extra=` npc;
  - the items: `sunkq_` declarations in mint order; rings and necks without a primary; every stat at least 1; the
    capstone's stock blues at epic; the seven ids are the next mint ids after the gear's, and once the write run has
    minted them the SQL's literals are exactly the lock's;
  - live (read only, skipped without a DB client): the quest items carry no faction flag and no race mask, the stock
    quest objects are friendly or neutral, no `conditions` row gates a quest drop, the copy matches the stock chest
    37099 and its ids hold nothing else (before and after the import).

Run from apps/dbc-tools (as a script, lib/source.py would shadow the source package):

    .venv/bin/python3 -m pytest -q lib/test_sunk_dungeon_quests.py

After the deploy's write run (without the variable the minted-ids check is skipped while item_ids.lock has no sunkq_
line):

    SUNKQ_REQUIRE_MINTED=1 .venv/bin/python3 -m pytest -q lib/test_sunk_dungeon_quests.py
"""

from __future__ import annotations

import math
import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib.test_hard_mode_item_effects import _load_items_registry, materialized_tier_stats  # noqa: E402

PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
SQL = PENDING / "rev_dungeon_quests_sunken_temple.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
ITEMS_FILE = "sunken_temple_x_quest_rewards.py"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "sunken_temple.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple" / "SunkenTempleRework.h"

JINZAKK, JINZAKK_GUID = 302220, 3022200
FETISHES, JAMMALAN, TABLETS, ALTAR, IDOL, HAZE, HAZE_A, GOD_HAKKAR, WATCH = (1445, 1446, 1475, 3446, 3447, 4143, 4146,
                                                                             3528, 90126)
DRAKES = (5721, 5720, 5719, 5722)   # Dreamscythe, Weaver, Morphaz, Hazzas
TABLET_CHEST, STOCK_TABLET_CHEST, TABLET_GUIDS = 301630, 37099, tuple(range(3016300, 3016327))
STARTS = {FETISHES, JAMMALAN, TABLETS, ALTAR, HAZE, WATCH}
ENDS = {FETISHES, JAMMALAN, TABLETS, HAZE, WATCH}

# key: (name, like, quality, ilvl, primary, secondary)
NEW_ITEMS = {
    "sunkq_exiles_carved_charm": ("Exile's Carved Charm", 13473, 3, 58, None, "Crit/Versatility"),
    "sunkq_tabletkeepers_gloves": ("Tabletkeeper's Gloves", 9665, 2, 55, "Intellect (Solo)", "Haste (Solo)"),
    "sunkq_stonecircle_loop": ("Stonecircle Loop", 18400, 2, 55, None, "Versatility (Solo)"),
    "sunkq_watchers_scale_band": ("Watcher's Scale Band", 10739, 3, 55, None, "Mastery/Versatility"),
    "sunkq_dreamwardens_wraps": ("Dreamwarden's Wraps", 14311, 3, 55, "Intellect (Solo)", "Haste/CDH"),
    "sunkq_talon_of_the_green_flight": ("Talon of the Green Flight", 19159, 3, 55, None, "Crit/Haste"),
    "sunkq_drape_of_the_emerald_watch": ("Drape of the Emerald Watch", 19121, 3, 55, "Intellect (Solo)",
                                         "Crit/Mastery"),
}
FIRST_ID = 77468   # the gear mints up to 77467 (sunk_wingveil_cloak empowered_3); these seven follow
LAST_ID = FIRST_ID + len(NEW_ITEMS) - 1
QUEST_SLOTS = {JAMMALAN: {3: FIRST_ID}, TABLETS: {1: FIRST_ID + 1, 2: FIRST_ID + 2},
               WATCH: {1: FIRST_ID + 3, 2: FIRST_ID + 4, 3: FIRST_ID + 5, 4: FIRST_ID + 6}}
NAME_GUARD = re.compile(r"EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = '((?:[^']|'')*)'\)")
FACTION_CITY_WORDS = ("Stonard", "Stormwind", "Orgrimmar", "Ironforge", "Horde", "Alliance", "Fel'zerul",
                      "Brohann")


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("--"))


def _statements(text: str) -> list[str]:
    return [s.strip() for s in re.split(r";\s*\n", _code(text) + "\n") if s.strip()]


def _where_at(stmt: str) -> int:
    """Index of the statement's own WHERE: the last one before any `EXISTS (SELECT` guard (its subquery has one)."""
    cut = stmt.find("EXISTS (SELECT")
    return (stmt if cut < 0 else stmt[:cut]).rindex("WHERE")


def _minted() -> dict[str, int]:
    minted: dict[str, int] = {}
    for line in ID_LOCK.read_text(encoding="utf-8").splitlines():
        m = re.match(r"(\d+) (sunkq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


def _rows(stmt: str) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in row.split(", ")) for row in re.findall(r"\(([\d, ]+)\)", stmt.split("VALUES", 1)[1])]


class TestSql(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = SQL.read_text(encoding="utf-8")
        cls.code = _code(cls.text)
        cls.stmts = _statements(cls.text)

    def _one(self, prefix: str, needle: str) -> str:
        found = [s for s in self.stmts if s.startswith(prefix) and needle in s]
        self.assertEqual(len(found), 1, f"{prefix} ... {needle}: {len(found)} statements")
        return found[0]

    def _head(self, stmt: str) -> str:
        return stmt[:_where_at(stmt)]

    def _guard(self, stmt: str) -> str:
        return stmt[_where_at(stmt):]

    def _slot_ids(self, stmt: str) -> dict[int, int]:
        head = self._head(stmt) if stmt.startswith("UPDATE") else stmt
        return {int(slot): int(item) for slot, item in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", head)}

    def _guard_names(self, stmt: str) -> list[tuple[int, str]]:
        return [(int(i), n.replace("''", "'")) for i, n in NAME_GUARD.findall(stmt)]

    def _names_of(self, ids) -> list[tuple[int, str]]:
        names = [v[0] for v in NEW_ITEMS.values()]
        return [(i, names[i - FIRST_ID]) for i in ids]

    def test_the_capstone(self):
        stmt = self._one("UPDATE `quest_template` SET `RewardXPDifficulty` = 9", f"`ID` = {GOD_HAKKAR}")
        guard = self._guard(stmt)
        for needle in ("`RewardXPDifficulty` = 7", "`RequiredItemId1` = 10662", "`RewardChoiceItemID1` = 10749",
                       "`RewardChoiceItemID2` = 10750", "`RewardChoiceItemID3` = 10751"):
            self.assertIn(needle, guard)
        self.assertIn("defeat him with the egg in your pack", self._head(stmt))
        self.assertIn("DELETE FROM `creature_loot_template` WHERE `Entry` = 8443 AND `Item` = 10663", self.stmts)

    def test_fetishes_and_tablets(self):
        stmt = self._one("UPDATE `quest_template` SET `RequiredItemCount1` = 10", f"`ID` = {FETISHES}")
        self.assertIn("`RewardFactionID1` = 0", self._head(stmt))
        self.assertIn("`RequiredItemCount1` = 20", self._guard(stmt))
        stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0, `RequiredItemCount1` = 5",
                         f"`ID` = {TABLETS}")
        self.assertIn("`AllowableRaces` = 1101", self._guard(stmt))
        self.assertIn("`RequiredItemCount1` = 10", self._guard(stmt))
        self.assertIn("'Gather 5 Atal''ai Tablets along the walls", self._head(stmt), "the log names the count")
        self.assertNotRegex(self.code, r"\b6 Atal''ai Tablets", "no text still asks for 6")

    def test_the_reward_slots(self):
        stmt = self._one("UPDATE `quest_template` SET `RewardChoiceItemID3`", f"`ID` = {JAMMALAN}")
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[JAMMALAN])
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[JAMMALAN].values()))
        stmt = self._one("UPDATE `quest_template` SET `RewardItem1` = 0", f"`ID` = {TABLETS}")
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[TABLETS])
        self.assertIn("`RewardItem1` = 1490", self._guard(stmt), "the talisman stays until both greens exist")
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[TABLETS].values()))
        stmt = self._one("INSERT INTO `quest_template`", f"({WATCH}, ")
        values = [int(v) for v in re.search(rf"\(({WATCH}, [\d, ]+),\s*'", stmt).group(1).split(", ")]
        self.assertEqual(values[:9], [WATCH, 2, 50, 45, 1417, 81, 7, 0, 8])
        self.assertEqual(values[9:17], [FIRST_ID + 3, 1, FIRST_ID + 4, 1, FIRST_ID + 5, 1, FIRST_ID + 6, 1])
        self.assertEqual(values[17], 0, "neutral")
        self.assertIn(f"{', '.join(map(str, DRAKES))}, 1, 1, 1, 1,", stmt)
        self.assertIn("ON DUPLICATE KEY UPDATE", stmt)
        clear = self._one("UPDATE `quest_template` SET `RewardChoiceItemID1` = 0", f"`ID` = {WATCH} AND NOT (")
        self.assertEqual(self._guard_names(clear), self._names_of(QUEST_SLOTS[WATCH].values()))

    def test_the_chain_lockouts_are_cleared(self):
        for quest, prev in ((FETISHES, 1444), (TABLETS, 1469), (ALTAR, 3444), (HAZE, 4142)):
            self.assertIn(f"UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = {quest} AND "
                          f"`PrevQuestID` = {prev}", self.stmts)
        for quest, nxt in ((1444, FETISHES), (1469, TABLETS), (4142, HAZE)):
            self.assertIn(f"UPDATE `quest_template` SET `RewardNextQuest` = 0 WHERE `ID` = {quest} AND "
                          f"`RewardNextQuest` = {nxt}", self.stmts)

    def test_the_haze_pair(self):
        self.assertIn(f"UPDATE `quest_template_addon` SET `ExclusiveGroup` = {HAZE} WHERE `ID` IN ({HAZE}, {HAZE_A}) "
                      "AND `ExclusiveGroup` = 0", self.stmts)
        self.assertIn(f"UPDATE `quest_template_addon` SET `NextQuestID` = 4148 WHERE `ID` = {HAZE} AND "
                      "`NextQuestID` = 0", self.stmts, "the Bloodpetal Zapper opens from either half")
        stmt = self._one("UPDATE `quest_template` SET `AllowableRaces` = 0,", f"`ID` = {HAZE}")
        self.assertIn("`AllowableRaces` = 1101", self._guard(stmt))
        self.assertIn("`QuestSortID` = 1417", self._head(stmt), "the log files it under Sunken Temple")
        self.assertIn("`QuestSortID` = 490", self._guard(stmt))

    def test_the_altar_leads_into_the_idol(self):
        stmt = self._one("UPDATE `quest_template` SET `RewardNextQuest` = 3447", f"`ID` = {ALTAR}")
        self.assertIn("`RewardNextQuest` = 0", self._guard(stmt))
        self.assertIn(f"UPDATE `quest_template_addon` SET `PrevQuestID` = {ALTAR} WHERE `ID` = {IDOL} AND "
                      "`PrevQuestID` = 3444", self.stmts)
        self.assertEqual(_rows(self._one("INSERT INTO `gameobject_queststarter`", "148836")), [(148836, IDOL)])

    def test_the_text_updates_are_guarded_on_the_stock_text(self):
        for stmt in (s for s in self.stmts if s.startswith("UPDATE `quest_template` SET")
                     and ("`LogDescription`" in s or "`QuestDescription`" in s)):
            head, guard = self._head(stmt), self._guard(stmt)
            self.assertRegex(guard, r"`(LogDescription|QuestDescription|AllowableRaces|RewardFactionID1|"
                                    r"RewardXPDifficulty)` (=|LIKE) ", head[:80])
            for word in FACTION_CITY_WORDS:
                self.assertNotIn(word, head, f"{head[:60]}: {word}")
        for table in ("quest_request_items", "quest_offer_reward"):
            for stmt in (s for s in self.stmts if s.startswith(f"UPDATE `{table}`")):
                self.assertRegex(self._guard(stmt), r"AND `(CompletionText|RewardText)` (=|LIKE) '")
                for word in FACTION_CITY_WORDS:
                    self.assertNotIn(word, self._head(stmt))
        self.assertNotIn("\u2014", self.text, "no em dash")
        self.assertNotIn("colour", self.text.lower())

    def test_the_tablet_chest_is_a_map_109_copy(self):
        stmt = self._one("INSERT INTO `gameobject_template`", f"({TABLET_CHEST}, ")
        self.assertIn(f"({TABLET_CHEST}, 3, 403, 'Atal''ai Tablet', '', '', '', 1, 43, 3626, 0, 1, 0, 0, 0, 0, 0, 0, "
                      "0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,\n    0, 0, 0, '', '', 0)", stmt, "37099's row, unshared")
        self.assertIn("`Data15` = VALUES(`Data15`)", stmt)
        self.assertEqual(_rows(self._one("INSERT INTO `gameobject_template_addon`", f"({TABLET_CHEST}, ")),
                         [(TABLET_CHEST, 0, 4, 0, 0, 0, 0, 0, 0)], "faction 0, GO_FLAG_INTERACT_COND (as 37099)")
        self.assertEqual(_rows(self._one("INSERT INTO `gameobject_questitem`", f"({TABLET_CHEST}, ")),
                         [(TABLET_CHEST, 0, 6288, 0)])
        for table, key in (("gameobject_template_addon", "entry"), ("gameobject_questitem", "GameObjectEntry")):
            self.assertIn(f"DELETE FROM `{table}` WHERE `{key}` = {TABLET_CHEST}", self.stmts)
        self.assertNotRegex(self.code, rf"\b{STOCK_TABLET_CHEST}\b", "the stock chest and its map-0 tablets stay stock")
        self.assertIn(f"IdSlice constexpr kGameObjectsQuests{{ {TABLET_CHEST}, 301639 }};",
                      HEADER.read_text(encoding="utf-8"))

    def test_the_tablets(self):
        self.assertIn(f"DELETE FROM `gameobject` WHERE `guid` BETWEEN {TABLET_GUIDS[0]} AND {TABLET_GUIDS[-1]} AND "
                      f"`id` = {TABLET_CHEST}", self.stmts)
        stmt = self._one("INSERT INTO `gameobject`", f"({TABLET_GUIDS[0]}, ")
        rows = re.findall(r"\((\d{7}), (\d+), (\d+), 0, 0, (\d), 1, ([-\d.]+), ([-\d.]+), ([-\d.]+), ([-\d.]+), "
                          r"0, 0, ([-\d.]+), ([-\d.]+), (\d+), 100, 1, '', 0,", stmt)
        self.assertEqual([int(r[0]) for r in rows], list(TABLET_GUIDS))
        spots = []
        for guid, entry, map_id, mask, x, y, z, o, r2, r3, respawn in rows:
            self.assertEqual((int(entry), int(map_id), int(mask), int(respawn)), (TABLET_CHEST, 109, 3, 86400), guid)
            self.assertAlmostEqual(float(r2), math.sin(float(o) / 2), places=4, msg=guid)
            self.assertAlmostEqual(float(r3), math.cos(float(o) / 2), places=4, msg=guid)
            self.assertAlmostEqual(float(z), -53.95, places=2, msg=f"{guid}: on the upper ring's floor")
            spots.append((float(x), float(y)))
        self.assertGreaterEqual(len(spots) // 5, 5, "enough for five players at five each (no group share)")
        nearest = min(math.dist(a, b) for i, a in enumerate(spots) for b in spots[i + 1:])
        self.assertGreaterEqual(nearest, 6.5, "spread out")

        # Clear of the ring's fights, read from SunkenTempleRework.h: outside each drake arena (the capped box) by
        # 5 yd, 20 yd from the re-homed pulls, 15 yd from the stair tops (the checkpoints). Five tablets stand along the
        # walls of the far half of Dreamscythe's runway (past the capped box): looted once he is dead.
        header = HEADER.read_text(encoding="utf-8")

        def point(name):
            m = re.search(rf"Point3 constexpr {name}{{ ([-\d.]+)f, ([-\d.]+)f,", header)
            return float(m.group(1)), float(m.group(2))

        cap = float(re.search(r"float constexpr kRingCapYd = ([\d.]+)f;", header).group(1))
        arenas = []
        for spot, x0, x1, y0, y1 in re.findall(r"CappedBox\((k\w+Spot)\.XY\(\), kRingCapYd, ([-\d.]+)f, ([-\d.]+)f, "
                                               r"([-\d.]+)f, ([-\d.]+)f,", header):
            arenas.append((point(spot), float(x0), float(x1), float(y0), float(y1)))
        self.assertEqual(len(arenas), 3, "the three drake arenas")
        rehomes = [(float(a), float(b)) for a, b in
                   re.findall(r"\{ ([-\d.]+)f, ([-\d.]+)f, -5[34]\.\d+f, [\d.]+f \},\s+// R\d", header)]
        self.assertEqual(len(rehomes), 4)
        stairs = [point("kStairATop"), point("kStairBTop")]
        for x, y in spots:
            for (cx, cy), x0, x1, y0, y1 in arenas:
                # the capped box grown by 5 yd: a point outside it is 5 yd or more outside the arena
                inside = math.dist((x, y), (cx, cy)) < cap + 5 and x0 - 5 < x < x1 + 5 and y0 - 5 < y < y1 + 5
                self.assertFalse(inside, f"({x}, {y}) within 5 yd of the arena round ({cx}, {cy})")
            for p in rehomes:
                self.assertGreaterEqual(math.dist((x, y), p), 20.0, f"({x}, {y}) near {p}")
            for p in stairs:
                self.assertGreaterEqual(math.dist((x, y), p), 15.0, f"({x}, {y}) near the stair top {p}")

    def test_the_npc_spawn_and_its_quests(self):
        stmt = self._one("INSERT INTO `creature`", f"({JINZAKK_GUID}, ")
        self.assertIn(f"({JINZAKK_GUID}, {JINZAKK}, 109, 0, 0, 1, 1, 0, -323.8841, 91.74792, -131.85, 1.37057, 300, 0, "
                      "0, 0, 0, 0, 0, 0, 0, '', 0, 0,", stmt, "normal only (spawnMask 1)")
        columns = stmt.split("(", 1)[1].split(")", 1)[0].split(",")
        self.assertEqual(len(columns), 25, "the live creature column count")
        self.assertIn(f"DELETE FROM `creature` WHERE `guid` = {JINZAKK_GUID} AND `id` = {JINZAKK}", self.stmts)
        for table, want in (("creature_queststarter", STARTS), ("creature_questender", ENDS)):
            rows = _rows(self._one(f"INSERT INTO `{table}`", f"({JINZAKK}, "))
            self.assertEqual({npc for npc, _ in rows}, {JINZAKK})
            self.assertEqual(sorted(q for _, q in rows), sorted(want))
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` = {JINZAKK}", self.stmts)
        self.assertNotRegex(self.code, r"DELETE FROM `creature_quest(starter|ender)` WHERE `id` = (1443|1442|7766)\b",
                            "the stock givers and enders keep their rows")

    def test_no_reward_is_looked_up_by_name(self):
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        self.assertEqual({int(i) for i, _ in NAME_GUARD.findall(self.code)}, set(range(FIRST_ID, LAST_ID + 1)))

    def test_every_statement_is_a_guarded_update_a_delete_or_an_insert(self):
        for s in self.stmts:
            self.assertRegex(s, r"^(UPDATE|DELETE FROM|INSERT INTO)\b", s[:60])
            if s.startswith("UPDATE"):
                self.assertRegex(s[_where_at(s):], r"`(ID|entry)` (=|IN)", s[:60])

    def test_inserts_follow_their_delete(self):
        lines = self.text.splitlines()
        for n, line in enumerate(lines):
            if line.startswith("INSERT INTO") and not line.startswith(("INSERT INTO `quest_template` ",
                                                                       "INSERT INTO `gameobject_template` ")):
                self.assertTrue(any(lines[k].startswith("DELETE FROM") for k in range(max(0, n - 3), n)), line)


class TestKillCredit(unittest.TestCase):
    def test_the_drakes_are_normal_entries_with_heroic_bodies(self):
        """The four objectives keep their normal entries; their heroic bodies (difficulty_entry_1) credit them."""
        world = DUNGEON_FILE.read_text(encoding="utf-8")
        skipped = {int(x) for x in re.findall(r"\d+", "".join(re.findall(r"skip=\(([^)]*)\)", world)))}
        for entry in DRAKES:
            self.assertRegex(world, rf"\n\s+{entry}: _boss\({entry}, ")
            self.assertNotIn(entry, skipped)


class TestNpcs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import test_sunk_npcs  # noqa: PLC0415

        reg = test_sunk_npcs._load()
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_jinzakk(self):
        row = self.rows[JINZAKK]
        self.assertEqual((row["name"], row["subname"]), ("Jin'zakk", "Atal'ai Exile"))
        self.assertEqual(int(row["faction"]), 35)
        self.assertEqual(int(row["npcflag"]), 2, "quest giver")
        self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (45, 45))
        self.assertEqual(int(row["flags_extra"]) & 2, 2, "civilian")
        self.assertEqual((row.get("ScriptName") or "", row.get("AIName") or ""), ("", ""))
        self.assertEqual(int(row.get("lootid") or 0), 0)
        self.assertEqual(int(row.get("gossip_menu_id") or 0), 0)
        self.assertEqual(int(row.get("difficulty_entry_1") or 0), 0)
        self.assertEqual(int(self.models[JINZAKK]["CreatureDisplayID"]), 6590)

    def test_in_qs_slice(self):
        self.assertIn("IdSlice constexpr kCreaturesQuests{ 302220, 302224 };", HEADER.read_text(encoding="utf-8"))

    def test_normal_only_extra_npc(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        self.assertIn("_NORMAL_ONLY_CREATURES = tuple(range(302220, 302225))", text)
        self.assertIn(f'creature({JINZAKK}, "Jin\'zakk", "npc", spawns=1),', text)


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("sunkq_")}

    def test_the_declarations_in_mint_order(self):
        self.assertEqual(list(self.decls), list(NEW_ITEMS))

    def test_the_new_items(self):
        for key, (name, like, quality, ilvl, primary, secondary) in NEW_ITEMS.items():
            d = self.decls[key]
            self.assertEqual((d.name, d.like, d.quality, d.ilvl, d.primary, d.secondary),
                             (name, like, quality, ilvl, primary, secondary), key)
            self.assertEqual(d.required_level, 0, key)
            self.assertEqual(d.ladder.name, "quest_reward", key)
            self.assertIsNone(d.base, key)
            share = 0 if primary is None else (8000 if quality == 2 else 6000)
            self.assertEqual(d.primary_share, share, key)

    def test_healer_and_ring_rules(self):
        for key, (_name, _like, _q, _i, primary, secondary) in NEW_ITEMS.items():
            if primary and primary.startswith(("Spirit", "Intellect")):
                for word in ("Dodge", "Parry", "Block"):
                    self.assertNotIn(word, secondary, key)

    def test_every_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        for key, tiers in stats.items():
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                primary, quality = NEW_ITEMS[key][4], NEW_ITEMS[key][2]
                want = (1 if quality == 2 else 2) + (0 if primary is None else 1)
                self.assertEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in NEW_ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")

    def test_no_donor_is_another_files(self):
        likes = {v[1] for v in NEW_ITEMS.values()}
        for path in ITEMS_DIR.glob("*.py"):
            if path.name == ITEMS_FILE:
                continue
            text = path.read_text(encoding="utf-8")
            for like in likes:
                self.assertNotRegex(text, rf"(like|base)\s*=\s*{like}\b", f"{path.name} uses {like}")


class TestLive(unittest.TestCase):
    """Read only; skipped with no live DB."""

    @classmethod
    def setUpClass(cls):
        from lib.drop_guard import mysql_command, run_sql  # noqa: PLC0415

        cmd = mysql_command()
        if not cmd:
            raise unittest.SkipTest("no live DB client")
        cls.query = staticmethod(lambda sql: [line.split("\t") for line in run_sql(cmd, sql).splitlines() if line])

    def test_quest_items_carry_no_faction_flag(self):
        entries = (6181, 6212, 6288, 10465, 10466, 10662, 11318, 10749, 10750, 10751)
        rows = self.query(f"SELECT entry, FlagsExtra, AllowableRace FROM item_template WHERE entry IN "
                          f"({', '.join(map(str, entries))})")
        self.assertEqual(len(rows), len(entries))
        for entry, flags_extra, races in rows:
            self.assertEqual(int(flags_extra) & 3, 0, entry)
            self.assertEqual(int(races), -1, entry)

    def test_the_quest_objects_are_usable_by_both(self):
        rows = self.query("SELECT entry, faction FROM gameobject_template_addon WHERE entry IN (148836, 148838, "
                          f"148512, {STOCK_TABLET_CHEST})")
        for entry, faction in rows:
            self.assertIn(int(faction), (0, 35), entry)

    def test_the_copy_matches_the_stock_chest(self):
        rows = self.query("SELECT t.type, t.displayId, t.size, t.Data0, t.Data1, t.Data2, t.Data3, a.faction, a.flags, "
                          "q.ItemId FROM gameobject_template t JOIN gameobject_template_addon a ON a.entry = t.entry "
                          "JOIN gameobject_questitem q ON q.GameObjectEntry = t.entry "
                          f"WHERE t.entry = {STOCK_TABLET_CHEST}")
        self.assertEqual(rows, [["3", "403", "1", "43", "3626", "0", "1", "0", "4", "6288"]])

    def test_the_copys_ids_hold_nothing_else(self):
        rows = self.query(f"SELECT COUNT(*) FROM gameobject_template WHERE entry = {TABLET_CHEST} AND "
                          "name <> 'Atal''ai Tablet'")
        self.assertEqual(rows, [["0"]])
        rows = self.query(f"SELECT COUNT(*) FROM gameobject WHERE guid BETWEEN {TABLET_GUIDS[0]} AND "
                          f"{TABLET_GUIDS[-1]} AND id <> {TABLET_CHEST}")
        self.assertEqual(rows, [["0"]])

    def test_no_condition_gates_a_quest_drop(self):
        rows = self.query("SELECT COUNT(*) FROM conditions WHERE SourceTypeOrReferenceId IN (1, 4) "
                          "AND SourceEntry IN (6181, 6212, 6288, 11318)")
        self.assertEqual(rows, [["0"]])


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_capstone_blues_are_epic(self):
        want = {10749: "10749 53 4 58 6 32 6000 -", 10750: "10750 53 4 58 23 33 6000 -",
                10751: "10751 53 4 58 9 34 6000 -"}
        for entry, line in want.items():
            self.assertEqual(" ".join(self.lines[entry]), line, entry)

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index(ITEMS_FILE)
        self.assertTrue(names[i - 1].startswith("sunken_temple"), names[i - 1])
        self.assertFalse(i + 1 < len(names) and names[i + 1].startswith("sunken_temple"))

    def test_the_first_id_follows_the_gear(self):
        ids = [int(m.group(1)) for m in re.finditer(r"^(\d+) (\w+) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        self.assertEqual(max(i for i in ids if i < FIRST_ID), FIRST_ID - 1)

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        got = sorted({int(i) for i in re.findall(r"\b(774[6-9]\d)\b", _code(SQL.read_text(encoding="utf-8")))})
        self.assertEqual(got, list(range(FIRST_ID, LAST_ID + 1)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("SUNKQ_REQUIRE_MINTED"):
            self.fail("SUNKQ_REQUIRE_MINTED is set and item_ids.lock has no sunkq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no sunkq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, LAST_ID + 1)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
