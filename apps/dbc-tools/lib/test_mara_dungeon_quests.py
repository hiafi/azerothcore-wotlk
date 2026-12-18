"""
Maraudon build, the dungeon quests WP (Q; HANDOFF 4.Q and section 7 #29 A; the dungeon doc's Dungeon quests
walkthrough, decisions 44 to 50 and checks 1 to 10; the STAGE-Q and R-Q designer rulings of HANDOFF section 10): the
four dryads, the sixteen reward items, the six stock reward lock lines and the hand SQL rev_dungeon_quests_maraudon.sql
(no new item shape: ruling 5 B put the Shroud of Riven Stone on the stock shape 62).

Checks:
  - the SQL: 7028 at count 10 and minimum 39 with the tank cloak in slot 5; 7029 neutral, starting with the Filled
    Cerulean Vial, in an exclusive group with 7041; the Vylestem Vine at faction 0; 7044 and 7046 at minimum 39, 7046's
    blue choice of five beside the Scepter; 7064 neutral at 43 without reputation and its rares, the four cloaks on
    7064 and 7065, the pair in one exclusive group; 7066 at XP difficulty 9 with the rares in slots 1-3 and the two new
    epics in 4-5; 7067 starting with the Amulet of Spirits (ruling 12 A); 7068 neutral without reputation, its pair
    grouped, the
    fragments on Purple's three satyrs at 50% quest only; 90125 by upsert with its fail-closed clear; the text UPDATEs
    guarded on the stock text and free of faction cities; the starters and enders per the walkthrough; the three dryad
    spawns at the designer's points (MaraudonRework.h) with spawnMask 1; split guards (a stock half never waits on a
    new item); no reward looked up by name; the ruled text (ruling 15 A) and the vine's real Scion count (ruling 14 A);
    the dryads' replacement Amulet of Spirits gossip (ruling 12 A: menu, condition, SmartAI rows);
  - kill credit: 90125's three objectives and 7064's are normal boss entries with heroic bodies (never skipped), and
    the satyrs' heroic bodies read the normal lootid;
  - the NPCs: four faction 35 civilians at level 45 with npcflag 3 (gossip + quest giver), the amulet menu 5300070,
    SmartAI, Cavindra's look and no script or loot, in Q's slice under the header's names; all four normal only;
  - the items: `maraq_` declarations in mint order with the walkthrough's names, slots, roles and shapes; ruling 24 and
    cloth healers; every stat at least 1; the stock lock lines (the Rod and the Aim at 59, ruling 4 B); no shape SQL;
    the sixteen ids are the next mint ids
    after the gear's, and once the write run has minted them the SQL's literals are exactly the lock's;
  - live (read only, skipped without a DB client): the quest items and rewards carry no faction flag and no race mask
    (LS B28), the stock enders kept are faction 35, no `conditions` row gates a quest drop.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_dungeon_quests.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no maraq_ line):

    MARAQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mara_dungeon_quests.py

It must print OK with no skip. A failure in test_the_choices_are_the_minted_ids means the ids moved: put the ids of
item_ids.lock into the SQL (and its name guards).
"""

from __future__ import annotations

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
SQL = PENDING / "rev_dungeon_quests_maraudon.sql"
SHAPE_DIR = PENDING / "itemization_templates_v2"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
ITEMS_FILE = "maraudon_x_quest_rewards.py"
DUNGEON_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "maraudon.py"
HEADER = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Maraudon" / "MaraudonRework.h"

END_DRYAD, ORANGE, PURPLE, PRISTINE = 302112, 302113, 302114, 302115
DRYADS = (END_DRYAD, ORANGE, PURPLE, PRISTINE)
CELEBRAS_REDEEMED, ZAETARS_SPIRIT = 13716, 12238
TWISTED, VYLE, VYLE_A, LEGENDS, SCEPTER = 7028, 7029, 7041, 7044, 7046
EARTH, EARTH_A, SEED, PARIAH, SHARD, SHARD_A = 7064, 7065, 7066, 7067, 7068, 7070
COURT = 90125
AMULET_OF_SPIRITS = 17757
AMULET_MENU, AMULET_TEXT = 5300070, 900194   # Q's first gossip and npc_text ids (D9H holds 5300068-9, 900192-3)
AMULET_LINE = "I have lost my Amulet of Spirits."
ROTGRIP, LANDSLIDE, GIZLOCK, THERADRAS = 13596, 12203, 13601, 12201
SATYRS = (11790, 11791, 11792)
FRAGMENT = 17756
SPAWNS = {   # entry: (guid, header point, x, y, z, o)
    ORANGE: (3021130, "kDryadOrange", "1028.94, -445.9, -43.32, 3.754"),
    PURPLE: (3021140, "kDryadPurple", "759.16, -594.54, -33.22, 4.461"),
    PRISTINE: (3021150, "kDryadPristine", "488.9, 24.31, -96.31, 0.176"),
}
# the walkthrough's Dungeon quests table: giver -> quests, ender -> quests
STARTERS = {
    ORANGE: {TWISTED, VYLE, LEGENDS, PARIAH},
    PURPLE: {TWISTED, LEGENDS, PARIAH, SHARD},
    PRISTINE: {TWISTED, LEGENDS, EARTH, PARIAH, COURT},
}
ENDERS = {
    END_DRYAD: {TWISTED, VYLE, PARIAH},
    ORANGE: {TWISTED, VYLE, PARIAH},
    PURPLE: {TWISTED, PARIAH, SHARD},
    PRISTINE: {TWISTED, EARTH, PARIAH, COURT},
    CELEBRAS_REDEEMED: {TWISTED, PARIAH, SHARD},
    ZAETARS_SPIRIT: {TWISTED, EARTH, PARIAH, COURT},
}

# key: (name, like, quality, item level, primary shape, secondary shape): declaration order is the mint order, and
# the order the SQL's slots take them (7028 slot 5, 90125 slots 1-4, 7046 slots 1-5, 7064 slots 1-4, 7066 slots 4-5)
NEW_ITEMS = {
    "maraq_carvingbreaker_cloak": ("Carvingbreaker Cloak", 14791, 2, 52, None, "Dodge (Solo, Any)"),
    "maraq_tombwater_slippers": ("Tombwater Slippers", 14447, 2, 55, "Spirit (Solo)", "Haste (Solo)"),
    "maraq_gearcrusher_bracers": ("Gearcrusher Bracers", 14861, 2, 55, "Strength (Solo)", "Parry (Solo)"),
    "maraq_stonecourt_cape": ("Stonecourt Cape", 14673, 2, 55, "Agility (Solo)", "Crit (Solo)"),
    "maraq_siltstone_loop": ("Siltstone Loop", 7497, 2, 55, None, "Haste (Solo)"),
    "maraq_graven_oath_legguards": ("Graven Oath Legguards", 14962, 3, 54, "Strength (Solo)", "Crit/Mastery"),
    "maraq_uncursed_bulwark_belt": ("Uncursed Bulwark Belt", 14927, 3, 54, "Strength (Solo)", "Dodge/Parry"),
    "maraq_lakewardens_jerkin": ("Lakewarden's Jerkin", 14664, 3, 54, "Agility (Solo)", "Haste/Versatility"),
    "maraq_redeemers_silk_wraps": ("Redeemer's Silk Wraps", 14142, 3, 54, "Spirit (Solo)", "Haste/CDH"),
    "maraq_keepers_insight_band": ("Keeper's Insight Band", 13283, 3, 54, None, "Crit/Haste"),
    "maraq_earthwardens_drape": ("Earthwarden's Drape", 15652, 3, 56, "Agility (Solo)", "Crit/Mastery"),
    "maraq_seedkeepers_shawl": ("Seedkeeper's Shawl", 10174, 3, 56, "Intellect (Solo)", "Haste/CDH"),
    "maraq_shroud_of_riven_stone": ("Shroud of Riven Stone", 8266, 3, 56, "Strength (Solo)", "Dodge/Parry"),
    "maraq_cape_of_the_cleansed_earth": ("Cape of the Cleansed Earth", 10194, 3, 56, "Strength (Solo)", "Crit/Haste"),
    "maraq_moonglade_claymore": ("Moonglade Claymore", 16039, 4, 56, "Strength (Solo)", "Crit/Mastery"),
    "maraq_bulwark_of_the_sleeping_seed": ("Bulwark of the Sleeping Seed", 20502, 4, 56, "Strength (Solo)",
                                           "Parry/Block"),
}
# like: (kind, slot) for the stat rules
LIKE_SLOT = {
    14791: ("cloak", "back"), 14447: ("cloth", "feet"), 14861: ("plate", "wrist"), 14673: ("cloak", "back"),
    7497: ("ring", "finger"), 14962: ("plate", "legs"), 14927: ("plate", "waist"), 14664: ("leather", "chest"),
    14142: ("cloth", "hands"), 13283: ("ring", "finger"), 15652: ("cloak", "back"), 10174: ("cloak", "back"),
    8266: ("cloak", "back"), 10194: ("cloak", "back"), 16039: ("weapon", "two-hand"), 20502: ("shield", "off-hand"),
}
FIRST_ID = 77208   # the gear mints up to 77207 (mara_stonemothers_bindings empowered_3); these sixteen follow
LAST_ID = FIRST_ID + len(NEW_ITEMS) - 1
QUEST_SLOTS = {   # quest: {slot: item id}
    TWISTED: {5: FIRST_ID},
    COURT: {1: FIRST_ID + 1, 2: FIRST_ID + 2, 3: FIRST_ID + 3, 4: FIRST_ID + 4},
    SCEPTER: {1: FIRST_ID + 5, 2: FIRST_ID + 6, 3: FIRST_ID + 7, 4: FIRST_ID + 8, 5: FIRST_ID + 9},
    EARTH: {1: FIRST_ID + 10, 2: FIRST_ID + 11, 3: FIRST_ID + 12, 4: FIRST_ID + 13},
    SEED: {4: FIRST_ID + 14, 5: FIRST_ID + 15},
}
STOCK_RARES = (17705, 17743, 17753)   # Thrash Blade, Resurgence Rod, Verdant Keeper's Aim
TANK_WORDS = ("Dodge", "Parry", "Block")
NAME_GUARD = re.compile(r"EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = '((?:[^']|'')*)'\)")
FACTION_CITY_WORDS = ("Orgrimmar", "Theramore", "Shadowprey", "Nijel", "Stonetalon", "Silverpine", "Uthel'nay",
                      "Vark", "Feralas", "Horde", "Alliance")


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
        m = re.match(r"(\d+) (maraq_\w+) normal\b", line)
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

    def _split(self, stmt: str) -> tuple[str, str]:
        return stmt[:_where_at(stmt)], stmt[_where_at(stmt):]

    def _slot_ids(self, stmt: str) -> dict[int, int]:
        head = stmt[:_where_at(stmt)] if stmt.startswith("UPDATE") else stmt
        return {int(slot): int(item) for slot, item in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", head)}

    def _guard_names(self, stmt: str) -> list[tuple[int, str]]:
        return [(int(i), n.replace("''", "'")) for i, n in NAME_GUARD.findall(stmt)]

    def _names_of(self, ids) -> list[tuple[int, str]]:
        names = [v[0] for v in NEW_ITEMS.values()]
        return [(i, names[i - FIRST_ID]) for i in ids]

    def _slots(self, quest: int, where: str) -> None:
        stmt = self._one("UPDATE `quest_template`", where)
        self.assertEqual(self._slot_ids(stmt), QUEST_SLOTS[quest])
        self.assertEqual(self._guard_names(stmt), self._names_of(QUEST_SLOTS[quest].values()))

    def test_twisted_evils(self):
        head, guard = self._split(self._one("UPDATE `quest_template` SET `MinLevel` = 39, `RequiredItemCount1` = 10",
                                            f"`ID` = {TWISTED} AND"))
        for want in ("`MinLevel` = 41", "`RequiredItemId1` = 17684", "`RequiredItemCount1` = 15"):
            self.assertIn(want, guard)
        self._slots(TWISTED, f"`RewardChoiceItemID5` = {FIRST_ID},")

    def test_vyletongue_corruption_goes_neutral_with_a_filled_vial(self):
        head, guard = self._split(self._one("UPDATE `quest_template` SET `AllowableRaces` = 0, `StartItem` = 17696",
                                            f"`ID` = {VYLE} AND"))
        for want in ("`AllowableRaces` = 690", "`StartItem` = 17693", "`RequiredItemId2` = 17696",
                     "`RequiredNpcOrGo1` = 13696"):
            self.assertIn(want, guard)
        self.assertNotIn("MinLevel", head, "Orange's floor 41 stays")
        self.assertIn("UPDATE `gameobject_template_addon` SET `faction` = 0 WHERE `entry` = 178908 AND `faction` = 114",
                      self.stmts)

    def test_the_mirrored_pairs_share_an_exclusive_group(self):
        for neutral, stock in ((VYLE, VYLE_A), (EARTH, EARTH_A), (SHARD, SHARD_A)):
            self.assertIn(f"UPDATE `quest_template_addon` SET `ExclusiveGroup` = {neutral} WHERE `ID` IN ({neutral}, "
                          f"{stock}) AND `ExclusiveGroup` = 0", self.stmts)
        for stock in (VYLE_A, SHARD_A):
            self.assertNotRegex(self.code, rf"`ID` = {stock}\b", f"{stock} stays stock otherwise")
        self.assertNotIn("RewardNextQuest", self.code)
        self.assertNotRegex(self.code, rf"ExclusiveGroup` = \d+ WHERE `ID` IN \([^)]*\b{SEED}\b",
                            "the open-world quest never shares a group (shared doc rule 3)")

    def test_legends_and_the_scepter(self):
        for quest, guard in ((LEGENDS, "`RequiredItemId1` = 17703"), (SCEPTER, "`RewardItem1` = 17191")):
            self.assertIn(f"UPDATE `quest_template` SET `MinLevel` = 39 WHERE `ID` = {quest} AND `MinLevel` = 41 AND "
                          f"{guard}", self.stmts)
        self._slots(SCEPTER, f"`RewardChoiceItemID1` = {FIRST_ID + 5},")
        stmt = self._one("UPDATE `quest_template`", f"`RewardChoiceItemID1` = {FIRST_ID + 5},")
        self.assertNotIn("RewardItem1` = 0", stmt, "the Scepter stays the reward everyone gets")
        self.assertNotRegex(self.code, r"PrevQuestID", "7046 keeps 7044 as its prerequisite")

    def test_corruption_of_earth_and_seed(self):
        head, guard = self._split(self._one("UPDATE `quest_template` SET `AllowableRaces` = 0, `MinLevel` = 43",
                                            f"`ID` = {EARTH} AND"))
        for want in ("`RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0",
                     "`RewardChoiceItemID1` = 0", "`RewardChoiceItemID2` = 0", "`RewardChoiceItemID3` = 0"):
            self.assertIn(want, head)
        for want in ("`AllowableRaces` = 690", "`MinLevel` = 45", "`RequiredNpcOrGo1` = 12201",
                     "`RewardFactionID1` = 609", *(f"`RewardChoiceItemID{n}` = {e}" for n, e in
                                                   enumerate(STOCK_RARES, 1))):
            self.assertIn(want, guard)
        self.assertNotIn("EXISTS", head + guard, "split guards: the stock half never waits on a new item")
        alliance = self._one("UPDATE `quest_template` SET", f"WHERE `ID` = {EARTH_A} AND")
        self.assertNotIn("AllowableRaces` = 0", alliance)
        self.assertNotIn("RewardFaction", alliance, "7065 keeps its stock reputation")
        self._slots(EARTH, f"`RewardChoiceItemID1` = {FIRST_ID + 10},")
        self.assertIn(f"`ID` IN ({EARTH}, {EARTH_A})", self._one("UPDATE `quest_template`",
                                                                  f"`RewardChoiceItemID1` = {FIRST_ID + 10},"))

    def test_seed_of_life_is_the_capstone(self):
        stock = self._one("UPDATE `quest_template` SET `RewardXPDifficulty` = 9", f"`ID` = {SEED} AND")
        self.assertEqual(self._slot_ids(stock), {n: e for n, e in enumerate(STOCK_RARES, 1)})
        self.assertNotIn("EXISTS", stock)
        self.assertIn("`RewardXPDifficulty` = 7", stock[_where_at(stock):])
        self._slots(SEED, f"`RewardChoiceItemID4` = {FIRST_ID + 14},")
        self.assertNotRegex(self.code, rf"`ID` = {SEED} AND `AllowableRaces`", "its stock faction stays")

    def test_the_pariahs_instructions(self):
        self.assertIn(f"UPDATE `quest_template` SET `StartItem` = 17757 WHERE `ID` = {PARIAH} AND `StartItem` = 17781 "
                      "AND `RequiredItemId1` = 17758 AND `AllowableRaces` = 0",
                      [" ".join(stmt.split()) for stmt in self.stmts])

    def test_shadowshard_fragments(self):
        head, guard = self._split(self._one("UPDATE `quest_template` SET `AllowableRaces` = 0,",
                                            f"`ID` = {SHARD} AND"))
        self.assertIn("`RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0", head)
        for want in ("`AllowableRaces` = 690", "`RewardFactionID1` = 530", "`RequiredItemCount1` = 10"):
            self.assertIn(want, guard)
        self.assertIn(f"DELETE FROM `creature_loot_template` WHERE `Entry` IN (11790, 11791, 11792) AND `Item` = "
                      f"{FRAGMENT}", self.stmts)
        rows = re.findall(r"\((\d+), (\d+), 0, (\d+), (\d), 1, 0, 1, 1, '[^']*'\)",
                          self._one("INSERT INTO `creature_loot_template`", "VALUES"))
        self.assertEqual(sorted((int(e), int(i), int(c), int(q)) for e, i, c, q in rows),
                         [(s, FRAGMENT, 50, 1) for s in SATYRS])

    def test_the_princesss_court(self):
        court = self._one("INSERT INTO `quest_template`", f"({COURT}, ")
        self.assertIn("ON DUPLICATE KEY UPDATE", court)
        ids = ", ".join(f"{FIRST_ID + n}, 1" for n in range(1, 5))
        self.assertIn(f"({COURT}, 2, 50, 43, 2100, 81, 6, 0, 8, {ids}, 0,", court)
        self.assertIn(f"{ROTGRIP}, {LANDSLIDE}, {GIZLOCK}, 1, 1, 1, '', '', '', '', 0)", court)
        self.assertIn("'The Princess''s Court'", court)
        clear = self._one("UPDATE `quest_template`", f"WHERE `ID` = {COURT} AND NOT (")
        self.assertEqual(self._guard_names(clear), self._names_of(QUEST_SLOTS[COURT].values()))
        self.assertNotRegex(self.code, r"DELETE FROM `quest_template` ")
        for table in ("quest_template_addon", "quest_request_items", "quest_offer_reward"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `ID` = {COURT}", self.stmts)

    def test_the_text_updates_are_guarded_on_the_stock_text(self):
        for quest in (TWISTED, VYLE, EARTH, PARIAH, SHARD):
            stmt = self._one("UPDATE `quest_template` SET `LogDescription`", f"WHERE `ID` = {quest} AND")
            head, guard = self._split(stmt)
            self.assertRegex(guard, r"AND `LogDescription` (=|LIKE) '")
            self.assertRegex(guard, r"AND `QuestCompletionLog` = '")
            for word in FACTION_CITY_WORDS:
                self.assertNotIn(word, head, f"{quest}: {word}")
        for quest in (LEGENDS, SCEPTER):
            stmt = self._one("UPDATE `quest_template` SET `QuestCompletionLog`", f"WHERE `ID` = {quest} AND")
            self.assertIn("in Maraudon", stmt[:_where_at(stmt)])
            self.assertIn("Silverpine Forest", stmt[_where_at(stmt):])
        for table in ("quest_request_items", "quest_offer_reward"):
            for stmt in (s for s in self.stmts if s.startswith(f"UPDATE `{table}`")):
                self.assertRegex(stmt[_where_at(stmt):], r"AND `(CompletionText|RewardText)` (=|LIKE) '")
                for word in FACTION_CITY_WORDS + ("Marandis",):
                    self.assertNotIn(word, stmt[:_where_at(stmt)])
        self.assertNotIn("—", self.text, "no em dash")
        self.assertNotIn("colour", self.text.lower())

    def test_starters_and_enders(self):
        starters = _rows(self._one("INSERT INTO `creature_queststarter`", f"({ORANGE}, "))
        got = {}
        for npc, quest in starters:
            got.setdefault(npc, set()).add(quest)
        self.assertEqual(got, STARTERS)
        enders = _rows(self._one("INSERT INTO `creature_questender`", f"({ORANGE}, "))
        got = {}
        for npc, quest in enders:
            got.setdefault(npc, set()).add(quest)
        self.assertEqual(got, ENDERS)
        self.assertEqual(len(enders), len(set(enders)))
        for table in ("creature_queststarter", "creature_questender"):
            self.assertIn(f"DELETE FROM `{table}` WHERE `id` IN ({', '.join(map(str, DRYADS))})", self.stmts)
        self.assertIn(f"DELETE FROM `creature_questender` WHERE `id` = {CELEBRAS_REDEEMED} AND `quest` IN (7028, 7067, "
                      "7068)", self.stmts)
        self.assertIn(f"DELETE FROM `creature_questender` WHERE `id` = {ZAETARS_SPIRIT} AND `quest` IN (7028, 7064, "
                      "7067, 90125)", self.stmts)
        self.assertNotRegex(self.code, r"DELETE FROM `creature_quest(starter|ender)` WHERE `id` = (13656|11823|13697|"
                            r"13699|13717|7311)", "the stock givers and enders keep their rows")

    def test_the_spawns(self):
        stmt = self._one("INSERT INTO `creature`", str(SPAWNS[ORANGE][0]))
        header = HEADER.read_text(encoding="utf-8")
        for entry, (guid, point, xyzo) in SPAWNS.items():
            self.assertIn(f"({guid}, {entry}, 349, 0, 0, 1, 1, 0, {xyzo}, 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,", stmt)
            m = re.search(rf"{point}\{{ ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f \}}", header)
            self.assertTrue(m, point)
            self.assertEqual([float(v) for v in m.groups()], [float(v) for v in xyzo.split(", ")], point)
        guids = ", ".join(str(g) for g, *_ in SPAWNS.values())
        self.assertIn(f"DELETE FROM `creature` WHERE `guid` IN ({guids}) AND `id` IN ({ORANGE}, {PURPLE}, {PRISTINE})",
                      self.stmts)
        columns = stmt.split("(", 1)[1].split(")", 1)[0].split(",")
        self.assertEqual(len(columns), 25, "the live creature column count (RB-94)")
        values = stmt.split("VALUES", 1)[1]
        rows = re.findall(r"\((\d{7}, (?:[^'()]|'[^']*')*)\)", values)
        self.assertEqual([len(re.sub(r"'[^']*'", "''", row).split(",")) for row in rows], [25, 25, 25])
        self.assertNotRegex(self.code, rf"\({END_DRYAD * 10}, ", "the end dryad is a summon")

    def test_no_reward_is_looked_up_by_name(self):
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        guarded = {int(i) for i, _ in NAME_GUARD.findall(self.code)}
        self.assertEqual(guarded, set(range(FIRST_ID, LAST_ID + 1)))

    def test_every_statement_is_a_guarded_update_a_delete_or_an_insert(self):
        for s in self.stmts:
            self.assertRegex(s, r"^(UPDATE|DELETE FROM|INSERT INTO)\b", s[:60])
            if s.startswith("UPDATE"):
                self.assertIn("WHERE", s, s[:60])
                self.assertRegex(s[s.index("WHERE"):], r"`(ID|entry)` (=|IN)", s[:60])

    def test_inserts_follow_their_delete(self):
        lines = self.text.splitlines()
        for n, line in enumerate(lines):
            if line.startswith("INSERT INTO") and not line.startswith("INSERT INTO `quest_template` "):
                self.assertTrue(any(lines[k].startswith("DELETE FROM") for k in range(max(0, n - 3), n)), line)

    def test_no_new_shape(self):
        """Ruling 5 B: the Shroud of Riven Stone takes the stock Dodge/Parry shape 62 with Strength; the rule-free
        shape 112 and its SQL file are gone (R-Q m1 closed)."""
        self.assertFalse((SHAPE_DIR / "rev_maraudon_quest_shapes.sql").exists())
        self.assertNotRegex(self.code, r"item_shape")

    def test_the_vine_text_counts_two_scions(self):
        """Ruling 14 A: the vine's stock row 0 summons its third Scion at the map origin, so a heal brings two to the
        vine; no comment claims three."""
        self.assertNotRegex(self.text, r"(?i)three Scions")
        self.assertIn("two Scions at the vine", " ".join(line.lstrip("- ") for line in self.text.splitlines()))

    def test_the_ruled_text(self):
        """Ruling 15 A (R-Q text notes 1, 2, 3 and 6)."""
        flat = " ".join(self.stmts)
        self.assertNotIn("at an entrance of Maraudon", flat)
        self.assertEqual(flat.count("Cavindra''s kin in Maraudon, to Celebras the Redeemed or to Zaetar''s Spirit"),
                         4, "7028 and 7067, log and completion")
        self.assertIn("and Magra in the Pristine Waters.", flat)
        self.assertNotIn("on the road to the Pristine Waters", flat)
        twisted = self._one("UPDATE `quest_template` SET `LogDescription`", f"WHERE `ID` = {TWISTED} AND")
        head = twisted[:_where_at(twisted)]
        self.assertIn("bring them to me. They are safer out of Maraudon than in it.',", head)
        self.assertNotIn("too long at rest", head)
        self.assertIn("has dug in and claimed her crystals for himself", self._one("INSERT INTO `quest_template`",
                                                                                   f"({COURT}, "))

    def test_the_dryads_replacement_amulet(self):
        """Ruling 12 A: one shared menu on the four dryads; its option shows to a player holding no Amulet of Spirits
        (bags or bank), adds one under the same guard and closes the menu."""
        self.assertIn(f"DELETE FROM `npc_text` WHERE `ID` = {AMULET_TEXT}", self.stmts)
        self.assertRegex(self._one("INSERT INTO `npc_text`", "VALUES"), rf"VALUES \({AMULET_TEXT},\s+'The dryad")
        self.assertIn(f"INSERT INTO `gossip_menu` (`MenuID`, `TextID`) VALUES\n({AMULET_MENU}, {AMULET_TEXT})",
                      self.stmts)
        option = self._one("INSERT INTO `gossip_menu_option`", "VALUES")
        self.assertIn(f"({AMULET_MENU}, 0, 0, '{AMULET_LINE}', 0, 1, 1, 0, 0, 0, 0, '', 0, 0)", option)
        conditions = self._one("INSERT INTO `conditions`", "VALUES")
        self.assertIn(f"(15, {AMULET_MENU}, 0, 0, 0, 2, 0, {AMULET_OF_SPIRITS}, 1, 1, 1, 0, 0, ''", conditions)
        for entry in DRYADS:
            self.assertIn(f"(22, 1, {entry}, 0, 0, 2, 0, {AMULET_OF_SPIRITS}, 1, 1, 1, 0, 0, ''", conditions)
        smart = self._one("INSERT INTO `smart_scripts`", "VALUES")
        rows = re.findall(r"\((\d+), 0, (\d), 0, 62, 0, 100, 0, (\d+), 0, 0, 0, 0, 0, (\d+), (\d+), (\d), 0, 0, 0, "
                          r"0, 7, 0, 0, 0, 0, 0, 0, 0, 0,", smart)
        self.assertEqual(sorted(rows), sorted(
            [(str(e), "0", str(AMULET_MENU), "56", str(AMULET_OF_SPIRITS), "1") for e in DRYADS]
            + [(str(e), "1", str(AMULET_MENU), "72", "0", "0") for e in DRYADS]))
        ids = ", ".join(map(str, DRYADS))
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `entryorguid` IN ({ids}) AND `source_type` = 0", self.stmts)
        self.assertIn(f"DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceEntry` IN ({ids})",
                      self.stmts)


class TestKillCredit(unittest.TestCase):
    def test_the_objectives_are_normal_entries_with_heroic_bodies(self):
        """Rotgrip, Landslide, Gizlock and Theradras are heroic bodies (difficulty_entry_1 copies keep the normal
        entry), never skipped."""
        world = DUNGEON_FILE.read_text(encoding="utf-8")
        skipped = {int(x) for x in re.findall(r"\d+", "".join(re.findall(r"skip=\(([^)]*)\)", world)))}
        for entry in (ROTGRIP, LANDSLIDE, GIZLOCK, THERADRAS):
            self.assertRegex(world, rf"\n\s+{entry}: _boss\({entry}, ")
            self.assertNotIn(entry, skipped)

    def test_the_satyrs_heroic_bodies_read_the_normal_lootid(self):
        world = DUNGEON_FILE.read_text(encoding="utf-8")
        own = re.search(r"_HEROIC_LOOTID: tuple\[int, \.\.\.\] = \(([^)]*)\)", world)
        self.assertTrue(own)
        own_ids = {int(x) for x in re.findall(r"\d+", own.group(1))}
        for satyr in SATYRS:
            self.assertNotIn(satyr, own_ids)
            self.assertRegex(world, rf"creature\({satyr}, \"Putridus")


class TestNpcs(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from lib import test_mara_npcs  # noqa: PLC0415

        reg = test_mara_npcs._load()
        cls.rows = {int(r["entry"]): r for r in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}

    def test_the_dryads(self):
        names = {END_DRYAD: "Aurindra", ORANGE: "Aurindra", PURPLE: "Lavendra", PRISTINE: "Merindra"}
        for entry in DRYADS:
            with self.subTest(entry=entry):
                row = self.rows[entry]
                self.assertEqual(row["name"], names[entry])
                self.assertEqual(row["subname"], "Kin of Cavindra")
                self.assertEqual(int(row["faction"]), 35)
                self.assertEqual(int(row["npcflag"]), 3, "gossip + quest giver (ruling 12 A)")
                self.assertEqual(int(row["gossip_menu_id"]), AMULET_MENU)
                self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (45, 45))
                self.assertEqual(int(row["flags_extra"]), 2)
                self.assertEqual((row["ScriptName"], row["AIName"]), ("", "SmartAI"))
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(int(row.get("difficulty_entry_1") or 0), 0)
                self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), 14425)

    def test_the_header_names_them(self):
        header = HEADER.read_text(encoding="utf-8")
        for name, entry in (("NPC_ORANGE_END_DRYAD", END_DRYAD), ("NPC_DRYAD_ORANGE", ORANGE),
                            ("NPC_DRYAD_PURPLE", PURPLE), ("NPC_DRYAD_PRISTINE", PRISTINE)):
            self.assertRegex(header, rf"{name}\s*=\s*{entry},")
        self.assertIn("IdSlice constexpr kCreaturesQuests{ 302112, 302117 };", header)

    def test_normal_only(self):
        text = DUNGEON_FILE.read_text(encoding="utf-8")
        found = re.search(r"_NORMAL_ONLY_CREATURES = \(([^)]*)\)", text)
        self.assertTrue(found)
        self.assertTrue(set(DRYADS) <= {int(x) for x in re.findall(r"\d+", found.group(1))})


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"].startswith("maraq_")}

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
            self.assertIsNone(d.extra_dps, f"{key}: no DPS cap (item level 56 is above the flat epic curve)")
            share = 0 if primary is None else (8000 if quality == 2 else 6000)
            self.assertEqual(d.primary_share, share, key)
        self.assertEqual(self.decls["maraq_carvingbreaker_cloak"].extra_stamina, 0.25)

    def test_ruling_24_and_cloth_healers(self):
        for key, (_name, like, _q, _i, primary, secondary) in NEW_ITEMS.items():
            kind, _slot = LIKE_SLOT[like]
            if kind == "ring" or (primary and primary.startswith(("Spirit", "Intellect"))):
                for word in TANK_WORDS:
                    self.assertNotIn(word, secondary, key)
            if primary and primary.startswith("Spirit"):
                self.assertEqual(kind, "cloth", f"{key}: a healer armor piece is cloth")
            if kind == "ring":
                self.assertIsNone(primary, f"{key}: a ring carries no primary (ruling 18)")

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
        """A look donor no other items file uses (feedback: look donors vs unbuilt designs)."""
        for path in ITEMS_DIR.glob("*.py"):
            if path.name == ITEMS_FILE:
                continue
            text = path.read_text(encoding="utf-8")
            for like in LIKE_SLOT:
                self.assertNotRegex(text, rf"(like|base)\s*=\s*{like}\b", f"{path.name} uses {like}")
                self.assertNotRegex(text, rf"\(\s*\"\w+\",\s*\"[^\"]*\",\s*{like},", f"{path.name} uses {like}")
        self.assertEqual(sorted(LIKE_SLOT), sorted(v[1] for v in NEW_ITEMS.values()))


class TestLive(unittest.TestCase):
    """LS B28: a neutral quest's items carry no faction flag (FlagsExtra 1 Horde only, 2 Alliance only) and no race
    mask, the kept stock enders are friendly to both, and no condition gates a quest drop. Read only; skipped with no
    live DB."""

    @classmethod
    def setUpClass(cls):
        from lib.drop_guard import mysql_command, run_sql  # noqa: PLC0415

        cmd = mysql_command()
        if not cmd:
            raise unittest.SkipTest("no live DB client")
        cls.query = staticmethod(lambda sql: [line.split("\t") for line in run_sql(cmd, sql).splitlines() if line])

    def test_quest_items_and_stock_rewards_carry_no_faction_flag(self):
        entries = (17684, 17693, 17696, 17702, 17703, 17756, 17757, 17758, 17760, 17761, 17762, 17763, 17764, 17765,
                   17191, 17705, 17743, 17753, 17768, 17770, 17772, 17773, 17774, 17775, 17776, 17777, 17778, 17779)
        rows = self.query(f"SELECT entry, FlagsExtra, AllowableRace FROM item_template WHERE entry IN "
                          f"({', '.join(map(str, entries))})")
        self.assertEqual(len(rows), len(entries))
        for entry, flags_extra, races in rows:
            self.assertEqual(int(flags_extra) & 3, 0, entry)
            self.assertEqual(int(races), -1, entry)

    def test_the_kept_end_npcs_are_friendly_to_both(self):
        rows = self.query(f"SELECT entry, faction, npcflag & 2 FROM creature_template WHERE entry IN "
                          f"({CELEBRAS_REDEEMED}, {ZAETARS_SPIRIT})")
        self.assertEqual(sorted(rows), [[str(ZAETARS_SPIRIT), "35", "2"], [str(CELEBRAS_REDEEMED), "35", "2"]])

    def test_no_condition_gates_a_quest_drop(self):
        rows = self.query("SELECT COUNT(*) FROM conditions WHERE SourceTypeOrReferenceId = 1 "
                          "AND SourceEntry IN (17684, 17702, 17703, 17756, 17757, 17761, 17762, 17763, 17764, 17765)")
        self.assertEqual(rows, [["0"]])


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_the_stock_reward_lines(self):
        # the walkthrough's rewards: <entry> <quest level> <quality> <ilvl> <primary> <secondary> <share> <spells>
        want = {
            17775: "17775 47 2 52 71 28 8000 -",    # Acumen Robes: Spirit / Versatility (was Intellect)
            17776: "17776 47 2 52 23 72 8000 -",    # Sprightring Helm: Agility / CDH (kept)
            17777: "17777 47 2 52 24 73 8000 -",    # Relentless Chain: Intellect / Proc (Spell Power dropped)
            17779: "17779 47 2 52 22 26 8000 -",    # Hulkstone Pauldrons: Strength / Haste (kept)
            17768: "17768 47 2 52 0 27 0 -",        # Woodseed Hoop: - / Mastery (kept)
            17778: "17778 47 2 52 23 25 8000 -",    # Sagebrush Girdle: Agility / Crit (kept)
            17770: "17770 47 2 52 22 72 8000 all",  # Branchclaw Gauntlets: Strength / CDH (kept)
            17772: "17772 42 2 47 0 25 0 -",        # Zealous Shadowshard Pendant: - / Crit (kept)
            17773: "17773 42 2 47 0 26 0 -",        # Prodigious Shadowshard Pendant: - / Haste (kept)
            17774: "17774 48 3 53 0 36 0 all",      # Mark of the Chosen: green -> blue, Mastery / Versatility, its proc
            17191: "17191 49 3 54 7 30 6000 -",     # Scepter of Celebras (kept)
            17705: "17705 51 4 56 23 40 6000 all",  # Thrash Blade: epic, Agility / Haste+Proc, its extra attack
            17743: "17743 51 4 59 24 38 6000 -",    # Resurgence Rod: epic 59 (ruling 4 B), Int / Haste+CDH
            17753: "17753 51 4 59 23 34 6000 all",  # Verdant Keeper's Aim: epic 59 (ruling 4 B), Agi / Haste+Mastery
        }
        for entry, line in want.items():
            self.assertEqual(" ".join(self.lines[entry]), line, entry)

    def test_the_file_sorts_after_the_gears_last_file(self):
        names = sorted(p.name for p in ITEMS_DIR.glob("*.py") if not p.name.startswith("_"))
        i = names.index(ITEMS_FILE)
        self.assertTrue(names[i - 1].startswith("maraudon"), names[i - 1])
        self.assertFalse(names[i + 1].startswith("maraudon"), names[i + 1])

    def test_the_first_id_follows_the_gear(self):
        """The highest minted id below the sixteen is the gear's last (77207), before and after the write run, so the
        sixteen take 77208 on. A later build minting above them does not change this (RB-109)."""
        ids = [int(m.group(1)) for m in re.finditer(r"^(\d+) (\w+) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        top = max(i for i in ids if i < FIRST_ID)
        self.assertEqual(top, FIRST_ID - 1)

    def test_the_sql_ids_are_consecutive_in_declaration_order(self):
        text = _code(SQL.read_text(encoding="utf-8"))
        got = sorted({int(i) for i in re.findall(r"\b(772[0-2]\d)\b", text)})
        self.assertEqual(got, list(range(FIRST_ID, LAST_ID + 1)))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("MARAQ_REQUIRE_MINTED"):
            self.fail("MARAQ_REQUIRE_MINTED is set and item_ids.lock has no maraq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no maraq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        self.assertEqual([minted[k] for k in NEW_ITEMS], list(range(FIRST_ID, LAST_ID + 1)),
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
