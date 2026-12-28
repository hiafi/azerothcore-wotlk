"""
The level 60 dungeon quests (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md; the Dungeon quests sections
of the dungeon docs; boss-rework-systems.md section 14). Stage Q60-A: Stratholme and Scholomance. Stage Q60-B:
Blackrock Spire and Dire Maul.

`DUNGEONS` holds one `Dungeon` record each; the generic classes run every check over all of them:

  - the SQL: guarded UPDATEs only (each reward UPDATE with a name guard per item it sets, and no other lookup by name),
    DELETE before INSERT, the new quest's row and its fail-closed clear, the moved quests neutral with no reputation,
    the chain lockouts cleared, the starters and enders, no faction city, em dash or UK spelling in the text;
  - the spawns: EXPECTED GAP until the designer's `.gps` spots come. While the spawn block is commented out (BEGIN SPAWN
    TODO .. END SPAWN TODO) its check is skipped; once it is not, the rows are checked;
  - the NPCs: faction 35, quest giver, civilian, normal only, in the dungeon's ids.yaml reservation;
  - the items: the declarations in mint order, the shares of ruling 19, ruling 24's tank stat rule, every stat at least
    1, unique names, donors no other items file uses; the predicted ids, against item_ids.lock once minted;
  - source text: the tests that search a C++ file for a word (Balnazzar, no objective boss changes entry) or an SQL
    string (the 5081 / 4903 twins) pin that text, not the behavior; the behavior is in the playtest guide;
  - live (read only, skipped without a DB client): the reserved ids hold nothing else, quest items carry no faction
    flag.

Run from apps/dbc-tools (as a script, lib/source.py would shadow the source package):

    python3 -m pytest -q lib/test_dungeon_quests_60.py

The deploy gate, between the write run and db-import (fails while an item is not minted or a spawn is missing):

    DQ60_REQUIRE_DEPLOY=1 python3 -m pytest -q lib/test_dungeon_quests_60.py
"""

from __future__ import annotations

import ast
import math
import os
import re
import sys
import unittest
from collections import Counter
from dataclasses import dataclass, field
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry, materialized_tier_stats  # noqa: E402

PENDING = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
MODULE = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
ITEMS_DIR = TOOL_ROOT / "source" / "items"
REWARD_LOCK = ITEMS_DIR / "quest_rewards.lock"
ID_LOCK = ITEMS_DIR / "item_ids.lock"
REQUIRE_DEPLOY = bool(os.environ.get("DQ60_REQUIRE_DEPLOY"))

GREEN, BLUE, EPIC = 2, 3, 4
ILEVEL = {GREEN: 55, BLUE: 60, EPIC: 63}
STR, AGI, INT, SPI = "Strength (Solo)", "Agility (Solo)", "Intellect (Solo)", "Spirit (Solo)"


@dataclass(frozen=True)
class Npc:
    name: str
    subname: str
    display: int
    creature_type: int
    starts: tuple[int, ...]
    ends: tuple[int, ...]


@dataclass(frozen=True)
class Dungeon:
    package: str                # source/npcs/, source/world/dungeons/ and rev_dungeon_quests_<package>
    map_id: int
    sort: int                   # QuestSortID
    items_file: str
    prefix: str                 # item key prefix
    first_id: int               # the first minted id
    items: dict[str, tuple]     # key: (name, like, quality, primary, secondary), in mint order
    slots: dict[int, dict[int, str]]   # quest: {choice slot: item key}
    npcs: dict[int, Npc]
    new_quests: dict[int, tuple[str, tuple[int, ...]]]   # quest: (title, the creatures to kill)
    capstones: tuple[int, ...]
    moved: tuple[int, ...]      # stock quests moved in
    cleared_prev: dict[int, int] = field(default_factory=dict)   # quest: its old PrevQuestID
    cleared_next: dict[int, int] = field(default_factory=dict)   # quest: its old RewardNextQuest
    quest_items: tuple[int, ...] = ()
    sql_suffix: str = ""        # Dire Maul: its unsuffixed file is an earlier stage's, applied already
    raid_quests: tuple[int, ...] = ()          # new quests that also count in a raid group (Flags 64)
    reputation: dict[int, int] = field(default_factory=dict)   # quest: its old RewardFactionID1 (529 when not listed)
    races: dict[int, int] = field(default_factory=dict)        # quest: its old AllowableRaces (0 when not listed)
    dropped_starters: tuple[tuple[int, int], ...] = ()         # (stock creature, quest) rows removed

    @property
    def sql(self) -> Path:
        return PENDING / f"rev_dungeon_quests_{self.package}{self.sql_suffix}.sql"

    def ids(self) -> dict[str, int]:
        return {key: self.first_id + n for n, key in enumerate(self.items)}


STRATHOLME = Dungeon(
    package="stratholme", map_id=329, sort=2017, items_file="x_dungeon_quests_60_a_stratholme.py", prefix="stratq_",
    first_id=77606,
    items={
        "stratq_oathkeepers_aegis": ("Oathkeeper's Aegis", 13083, EPIC, STR, "Parry/Versatility (Any)"),
        "stratq_greathelm_of_the_broken_crusade": ("Greathelm of the Broken Crusade", 12633, EPIC, STR, "Crit/Haste"),
        "stratq_zverenhoffs_reach": ("Zverenhoff's Reach", 20660, EPIC, AGI, "Crit/Haste"),
        "stratq_cowl_of_the_burning_city": ("Cowl of the Burning City", 13936, EPIC, INT, "Crit/Mastery"),
        "stratq_lightbringers_mantle": ("Lightbringer's Mantle", 19059, EPIC, SPI, "Haste/CDH"),
        "stratq_bastion_gatekeepers_band": ("Bastion Gatekeeper's Band", 19514, BLUE, None, "CDH/Versatility"),
        "stratq_chain_of_the_unmasked": ("Chain of the Unmasked", 22327, BLUE, None, "Crit/Proc"),
        "stratq_shroud_of_the_false_crusade": ("Shroud of the False Crusade", 18413, BLUE, INT, "Haste/Mastery"),
        "stratq_lightkeepers_wraps": ("Lightkeeper's Wraps", 23129, BLUE, SPI, "Crit/Haste"),
        "stratq_ward_of_the_dawn": ("Ward of the Dawn", 17759, BLUE, None, "CDH/Versatility"),
        "stratq_grace_of_the_dawn": ("Grace of the Dawn", 20071, BLUE, None, "Haste/CDH"),
        "stratq_gravewalkers_spaulders": ("Gravewalker's Spaulders", 12610, GREEN, STR, "Parry (Solo)"),
        "stratq_plaguecutters_boots": ("Plaguecutter's Boots", 10257, GREEN, AGI, "Haste (Solo)"),
        "stratq_fleshgatherers_gloves": ("Fleshgatherer's Gloves", 20655, GREEN, INT, "Proc (Solo)"),
    },
    slots={
        5263: {1: "stratq_oathkeepers_aegis", 2: "stratq_greathelm_of_the_broken_crusade",
               3: "stratq_zverenhoffs_reach", 4: "stratq_cowl_of_the_burning_city", 5: "stratq_lightbringers_mantle"},
        90127: {1: "stratq_bastion_gatekeepers_band", 2: "stratq_chain_of_the_unmasked",
                3: "stratq_shroud_of_the_false_crusade", 4: "stratq_lightkeepers_wraps"},
        5213: {3: "stratq_ward_of_the_dawn", 4: "stratq_grace_of_the_dawn"},   # beside the stock 13209 and 19812
        5212: {1: "stratq_gravewalkers_spaulders", 2: "stratq_plaguecutters_boots", 3: "stratq_fleshgatherers_gloves"},
    },
    npcs={
        302450: Npc("Argent Agent Dovrel", "The Argent Dawn", 16131, 7, (5243, 90127), (5243, 90127)),
        302451: Npc("Argent Agent Merrin", "The Argent Dawn", 11407, 7, (5212, 5213), (5212, 5213)),
    },
    new_quests={90127: ("The Crusade's True Master", (10813,))},
    capstones=(5263,), moved=(5243, 5212, 5213),
    cleared_prev={5213: 5212}, cleared_next={5212: 5213},
    quest_items=(13180, 13174, 13176, 13251),
)

SCHOLOMANCE = Dungeon(
    package="scholomance", map_id=289, sort=2057, items_file="x_dungeon_quests_60_b_scholomance.py",
    prefix="scholoq_", first_id=77620,
    items={
        "scholoq_greaves_of_caer_darrow": ("Greaves of Caer Darrow", 22328, EPIC, STR, "Parry/Mastery"),
        "scholoq_headmasters_seal": ("Headmaster's Seal", 20721, BLUE, None, "Mastery/Versatility"),
        "scholoq_expulsion_notice": ("Expulsion Notice", 22340, BLUE, None, "Haste/Mastery"),
        "scholoq_gandlings_lost_lecture": ("Gandling's Lost Lecture", 19308, BLUE, INT, "Haste/Proc"),
        "scholoq_truants_wraps": ("Truant's Wraps", 13107, BLUE, SPI, "Crit/CDH"),
        "scholoq_boneclutch_belt": ("Boneclutch Belt", 13502, GREEN, STR, "Parry (Solo)"),
        "scholoq_hatchling_hide_gloves": ("Hatchling Hide Gloves", 13957, GREEN, AGI, "Crit (Solo)"),
        "scholoq_eggwardens_sash": ("Eggwarden's Sash", 19094, GREEN, SPI, "Haste (Solo)"),
    },
    slots={
        5466: {4: "scholoq_greaves_of_caer_darrow"},   # beside the stock 13982, 13986 and 13984
        90128: {1: "scholoq_headmasters_seal", 2: "scholoq_expulsion_notice", 3: "scholoq_gandlings_lost_lecture",
                4: "scholoq_truants_wraps"},
        5529: {1: "scholoq_boneclutch_belt", 2: "scholoq_hatchling_hide_gloves", 3: "scholoq_eggwardens_sash"},
    },
    npcs={302452: Npc("Maelin of Caer Darrow", "", 11016, 6, (5529, 4771, 90128), (5529, 4771, 90128))},
    new_quests={90128: ("School's Out", (1853,))},
    capstones=(5466,), moved=(5529, 4771),
    cleared_prev={4771: 5531}, cleared_next={5531: 4771},
    quest_items=(12368, 13626, 13752),
)

BLACKROCK_SPIRE = Dungeon(
    package="blackrock_spire", map_id=229, sort=1583, items_file="x_dungeon_quests_60_c_blackrock_spire.py",
    prefix="brsq_", first_id=77628,
    items={
        "brsq_flamewardens_heart": ("Flamewarden's Heart", 20036, EPIC, None, "Haste/CDH"),
        "brsq_bracers_of_the_broken_war_council": ("Bracers of the Broken War Council", 23090, BLUE, STR,
                                                   "Parry/Mastery"),
        "brsq_warchiefs_broken_oath": ("Warchief's Broken Oath", 13392, BLUE, None, "Haste/Versatility"),
        "brsq_fang_of_the_false_warchief": ("Fang of the False Warchief", 19095, BLUE, None, "Crit/CDH"),
        "brsq_drape_of_the_blue_watch": ("Drape of the Blue Watch", 19086, BLUE, INT, "Crit/Proc"),
        "brsq_matrons_wraps": ("Matron's Wraps", 18337, BLUE, SPI, "Haste/Mastery"),
        "brsq_broodguard_waistplate": ("Broodguard Waistplate", 14934, GREEN, STR, "Parry (Solo)"),
        "brsq_venomstep_boots": ("Venomstep Boots", 10222, GREEN, AGI, "Proc (Solo)"),
        "brsq_silkspinners_mitts": ("Silkspinner's Mitts", 14314, GREEN, INT, "Haste (Solo)"),
    },
    slots={
        5102: {4: "brsq_flamewardens_heart"},   # beside the stock 13966, 13968 and 13965
        4974: {4: "brsq_flamewardens_heart"},
        5081: {6: "brsq_bracers_of_the_broken_war_council"},   # beside the stock 13958, 13959, 13961, 13962 and 13963
        90129: {1: "brsq_warchiefs_broken_oath", 2: "brsq_fang_of_the_false_warchief",
                3: "brsq_drape_of_the_blue_watch", 4: "brsq_matrons_wraps"},
        4862: {1: "brsq_broodguard_waistplate", 2: "brsq_venomstep_boots", 3: "brsq_silkspinners_mitts"},
    },
    npcs={
        302453: Npc("Rixi Cogfang", "", 9780, 7, (5081, 4701, 4862), (5081, 4701, 4862)),
        302454: Npc("Azurelle", "", 18521, 2, (4768, 90129), (4768, 90129)),
    },
    new_quests={90129: ("The False Warchief", (10429, 10363))},
    capstones=(5102, 4974), moved=(5081, 4701, 4862, 4768),
    cleared_prev={5081: 5002, 4768: 4769}, cleared_next={5002: 5081, 4769: 4768},
    quest_items=(12530, 12358, 12630), raid_quests=(90129,),
    reputation={5081: 72, 4701: 69, 4862: 0, 4768: 68}, races={5081: 1101}, dropped_starters=((9560, 5081),),
)

DIRE_MAUL = Dungeon(
    package="dire_maul", map_id=429, sort=2557, items_file="x_dungeon_quests_60_d_dire_maul.py", prefix="dmaulq60_",
    first_id=77637,
    items={
        "dmaulq60_keepers_rootband": ("Keeper's Rootband", 19109, BLUE, None, "CDH/Versatility"),
        "dmaulq60_satyrhorn_pendant": ("Satyrhorn Pendant", 18340, BLUE, None, "Crit/Mastery"),
        "dmaulq60_cloak_of_the_clean_grove": ("Cloak of the Clean Grove", 19085, BLUE, INT, "Crit/Haste"),
        "dmaulq60_bough_wardens_wraps": ("Bough-Warden's Wraps", 10213, BLUE, SPI, "Haste/CDH"),
        "dmaulq60_shendralar_bulwark": ("Shen'dralar Bulwark", 13243, BLUE, STR, "Parry/Haste"),
        "dmaulq60_athenaeum_slippers": ("Athenaeum Slippers", 13391, BLUE, SPI, "Haste/Mastery"),
        "dmaulq60_kingsbane_band": ("Kingsbane Band", 13001, BLUE, None, "Mastery/Versatility"),
        "dmaulq60_gordok_tooth_necklace": ("Gordok Tooth Necklace", 22150, BLUE, None, "Haste/Proc"),
        "dmaulq60_cape_of_the_new_king": ("Cape of the New King", 13203, BLUE, INT, "Mastery/Proc"),
        "dmaulq60_ogre_tamers_wraps": ("Ogre Tamer's Wraps", 14457, BLUE, SPI, "Crit/Mastery"),
    },
    slots={
        90130: {1: "dmaulq60_keepers_rootband", 2: "dmaulq60_satyrhorn_pendant",
                3: "dmaulq60_cloak_of_the_clean_grove", 4: "dmaulq60_bough_wardens_wraps"},
        7462: {4: "dmaulq60_shendralar_bulwark", 5: "dmaulq60_athenaeum_slippers"},   # beside 18420, 18421 and 18424
        7877: {4: "dmaulq60_shendralar_bulwark", 5: "dmaulq60_athenaeum_slippers"},
        90131: {1: "dmaulq60_kingsbane_band", 2: "dmaulq60_gordok_tooth_necklace",
                3: "dmaulq60_cape_of_the_new_king", 4: "dmaulq60_ogre_tamers_wraps"},
    },
    npcs={
        302455: Npc("Keeper Thalwen", "Cenarion Circle", 15306, 7, (7441, 90130), (7441, 90130)),
        302456: Npc("Archivist Ildreth", "House of Shen'dralar", 14421, 7, (7461, 7462, 7877), (7461,)),
        302457: Npc("Grubnok the Unkinged", "", 12473, 7, (90131,), (90131,)),
    },
    new_quests={90130: ("The Root of the Rot", (11492,)), 90131: ("A Crown for Nobody", (11501,))},
    capstones=(), moved=(7441, 7461), quest_items=(18261,), sql_suffix="_60", reputation={7441: 809, 7461: 0},
)

DUNGEONS = (STRATHOLME, SCHOLOMANCE, BLACKROCK_SPIRE, DIRE_MAUL)

NAME_GUARD = re.compile(r"EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) "
                        r"AND `name` = '((?:[^']|'')*)'\)")
SPAWN_TODO = re.compile(r"^-- BEGIN SPAWN TODO\n(.*?)^-- END SPAWN TODO\n", re.M | re.S)
FACTION_CITY_WORDS = ("Stormwind", "Orgrimmar", "Ironforge", "Undercity", "Darnassus", "Thunder Bluff", "Horde",
                      "Alliance", "Southshore", "Tarren Mill")
UPSERTS = ("INSERT INTO `quest_template` ",)   # tables whose rows are never deleted (codestyle-sql not_delete)


def _code(text: str) -> str:
    return "\n".join(line for line in text.splitlines() if not line.lstrip().startswith("--"))


def _statements(text: str) -> list[str]:
    return [s.strip() for s in re.split(r";\s*\n", _code(text) + "\n") if s.strip()]


def _where_at(stmt: str) -> int:
    """Index of the statement's own WHERE: the last one before any `EXISTS (SELECT` guard (its subquery has one)."""
    cut = stmt.find("EXISTS (SELECT")
    return (stmt if cut < 0 else stmt[:cut]).rindex("WHERE")


def _head(stmt: str) -> str:
    return stmt[:_where_at(stmt)]


def _guard(stmt: str) -> str:
    return stmt[_where_at(stmt):]


def _rows(stmt: str) -> list[tuple[int, ...]]:
    return [tuple(int(v) for v in row.split(", ")) for row in re.findall(r"\(([\d, ]+)\)", stmt.split("VALUES", 1)[1])]


def _minted(prefix: str) -> dict[str, int]:
    found = re.findall(rf"^(\d+) ({prefix}\w+) normal\b", ID_LOCK.read_text(encoding="utf-8"), re.M)
    assert len({key for _, key in found}) == len(found), prefix
    return {key: int(entry) for entry, key in found}


def _load_npcs(package: str):
    t = id_blocks
    return registry.load_class_package(
        TOOL_ROOT / "source" / "npcs" / package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(),
        existing_group_ids=t._AnySet(), shapeshift_index={}, existing_creature_rows=t._AnyRows(),
        creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=t.spell_tables.dsl_live_data(
            {}, t.spell_tables.load_live_item_template_rows,
            lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
            lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
            lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
        ),
    )


class _SqlCase(unittest.TestCase):
    def each(self):
        for d in DUNGEONS:
            text = d.sql.read_text(encoding="utf-8")
            with self.subTest(dungeon=d.package):
                yield d, text, _statements(text)

    def one(self, stmts: list[str], prefix: str, needle: str) -> str:
        found = [s for s in stmts if s.startswith(prefix) and needle in s]
        self.assertEqual(len(found), 1, f"{prefix} ... {needle}: {len(found)} statements")
        return found[0]


class TestSql(_SqlCase):
    def test_every_statement_is_a_guarded_update_a_delete_or_an_insert(self):
        for _d, _text, stmts in self.each():
            for s in stmts:
                self.assertRegex(s, r"^(UPDATE|DELETE FROM|INSERT INTO)\b", s[:60])
                if s.startswith("UPDATE"):
                    key = "entry" if s.startswith("UPDATE `gameobject_template`") else "ID"
                    self.assertRegex(_guard(s), rf"^WHERE `{key}` = \d+\s+AND ", s[:60])

    def test_every_guard_reads_a_value_its_update_replaces(self):
        """A second import changes nothing: one of the columns an UPDATE sets is also in its guard, at another value."""
        for _d, _text, stmts in self.each():
            for s in (s for s in stmts if s.startswith("UPDATE") and "AND NOT (" not in s):
                if s.startswith("UPDATE `quest_offer_reward`") and "REPLACE(" in s:
                    continue
                if text := re.search(r"SET\s+`(\w+Text)` = '((?:[^']|'')*)'", s):   # a text swap: its guard misses it
                    old = re.search(rf"`{text[1]}` LIKE '((?:[^']|'')*)'", _guard(s))[1]
                    self.assertNotRegex(text[2], "^" + ".*".join(map(re.escape, old.split("%"))) + "$", s[:90])
                    continue
                if s.startswith("UPDATE `quest_template` SET\n    `LogDescription`"):   # 7461: text alone
                    old = re.search(r"`LogDescription` LIKE '%((?:[^']|'')*)%'", _guard(s))[1]
                    self.assertNotIn(old, _head(s))
                    continue
                set_values = dict(re.findall(r"`(\w+)` = (\d+)", _head(s)))
                old_values = dict(re.findall(r"`(\w+)` = (\d+)", _guard(s).split("EXISTS")[0]))
                self.assertTrue(any(c in old_values and old_values[c] != v for c, v in set_values.items()), s[:90])

    def test_inserts_follow_their_delete(self):
        for _d, text, _stmts in self.each():
            lines = text.splitlines()
            for n, line in enumerate(lines):
                if line.startswith("INSERT INTO") and not line.startswith(UPSERTS):
                    self.assertTrue(lines[n - 1].startswith("DELETE FROM"), line)

    def test_no_reward_is_looked_up_by_name(self):
        for d, text, _stmts in self.each():
            code = _code(text)
            self.assertNotIn("SELECT", NAME_GUARD.sub("", code))
            self.assertEqual({int(i) for i, _ in NAME_GUARD.findall(code)}, set(d.ids().values()))

    def test_the_reward_slots(self):
        for d, _text, stmts in self.each():
            ids = d.ids()
            for quest, slots in d.slots.items():
                want = {slot: ids[key] for slot, key in slots.items()}
                names = [(ids[key], d.items[key][0]) for key in slots.values()]
                if quest in d.new_quests:
                    stmt = self.one(stmts, "UPDATE `quest_template` SET `RewardChoiceItemID1` = 0", f"`ID` = {quest} ")
                    self.assertIn(f"`ID` = {quest} AND NOT (", stmt)
                else:
                    stmt = self.one(stmts, "UPDATE `quest_template` SET\n    `RewardChoiceItemID", f"`ID` = {quest} ")
                    got = {int(s): int(i) for s, i in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", _head(stmt))}
                    self.assertEqual(got, want, quest)
                    amounts = re.findall(r"`RewardChoiceItemQuantity(\d)` = 1\b", _head(stmt))
                    self.assertEqual([int(a) for a in amounts], list(want), quest)
                    for slot in slots:
                        self.assertIn(f"`RewardChoiceItemID{slot}` = 0", _guard(stmt), "the slot was free")
                self.assertEqual([(int(i), n.replace("''", "'")) for i, n in NAME_GUARD.findall(stmt)], names, quest)

    def test_the_new_quests(self):
        for d, _text, stmts in self.each():
            for quest, (title, kills) in d.new_quests.items():
                stmt = self.one(stmts, "INSERT INTO `quest_template`", f"({quest}, ")
                values = [int(v) for v in re.search(rf"\(({quest}, [\d, ]+),\s*'", stmt).group(1).split(", ")]
                flags = 72 if quest in d.raid_quests else 8
                self.assertEqual(values[:9], [quest, 2, 60, 55, d.sort, 81, 7, 0, flags])
                choice = [v for slot in sorted(d.slots[quest]) for v in (d.ids()[d.slots[quest][slot]], 1)]
                self.assertEqual(values[9:], [*choice, 0], "the choice, then AllowableRaces 0")
                self.assertIn("'" + title.replace("'", "''") + "'", stmt)
                none = [0] * (4 - len(kills))
                objectives = ", ".join(map(str, [*kills, *none, *[1] * len(kills), *none]))
                self.assertIn(f"\n    {objectives}, '', '', '', '', 0)", stmt)
                self.assertIn("ON DUPLICATE KEY UPDATE", stmt)
                for table, key in (("quest_template_addon", "ID"), ("quest_request_items", "ID"),
                                   ("quest_offer_reward", "ID")):
                    self.assertIn(f"DELETE FROM `{table}` WHERE `{key}` = {quest}", stmts)
                    self.one(stmts, f"INSERT INTO `{table}`", f"({quest}, ")

    def test_the_capstones(self):
        for d, _text, stmts in self.each():
            for quest in d.capstones:
                stmt = self.one(stmts, "UPDATE `quest_template` SET `RewardXPDifficulty` = 9", f"`ID` = {quest} ")
                self.assertIn("`RewardXPDifficulty` = 7", _guard(stmt))

    def test_the_moved_quests_lose_their_reputation(self):
        for d, _text, stmts in self.each():
            for quest in d.moved:
                stmt = self.one([s for s in stmts if "`LogDescription` = '" in s], "UPDATE `quest_template`",
                                f"`ID` = {quest} ")
                faction, races = d.reputation.get(quest, 529), d.races.get(quest, 0)
                self.assertIn(f"`AllowableRaces` = {races}", _guard(stmt), quest)
                self.assertEqual("`AllowableRaces` = 0" in _head(stmt), bool(races), quest)
                self.assertIn(f"`RewardFactionID1` = {faction}", _guard(stmt), quest)
                if faction:
                    self.assertIn("`RewardFactionID1` = 0, `RewardFactionValue1` = 0, `RewardFactionOverride1` = 0",
                                  _head(stmt), quest)
                    self.assertIn("`RewardFactionID2` = 0", _guard(stmt), quest)
                self.assertIn("`LogDescription` = '", _head(stmt), quest)
                self.assertIn("`QuestCompletionLog` = 'Return to ", _head(stmt), quest)

    def test_the_replaced_text_is_what_the_guard_reads(self):
        """A REPLACE that finds nothing changes nothing without a word: its guard must hold the text it takes out."""
        found = 0
        for _d, _text, stmts in self.each():
            for s in stmts:
                for column, old, new in re.findall(r"= REPLACE\(`(\w+)`, '((?:[^']|'')*)',\s+'((?:[^']|'')*)'\)", s):
                    found += 1
                    like = re.search(rf"`{column}` LIKE '%((?:[^']|'')*)%'", _guard(s))[1]
                    self.assertIn(old, like)
                    self.assertNotIn(old, new)
        self.assertEqual(found, 4)

    def test_the_minimum_level_is_the_finders(self):
        """Decision 15: every quest an entrance NPC gives can be taken at 55."""
        got = {}
        for _d, _text, stmts in self.each():
            for s in stmts:
                if m := re.fullmatch(r"UPDATE `quest_template` SET `MinLevel` = 55 WHERE `ID` = (\d+) AND "
                                     r"`MinLevel` = (\d+)", s):
                    got[int(m[1])] = int(m[2])
        self.assertEqual(got, {4771: 57, 4768: 57, 7461: 56, 7462: 56, 7877: 56})

    def test_the_chain_lockouts_are_cleared(self):
        for d, _text, stmts in self.each():
            for quest, prev in d.cleared_prev.items():
                self.assertIn(f"UPDATE `quest_template_addon` SET `PrevQuestID` = 0 WHERE `ID` = {quest} AND "
                              f"`PrevQuestID` = {prev}", stmts)
            for quest, nxt in d.cleared_next.items():
                stmt = self.one([s for s in stmts if "`RewardNextQuest` = 0" in s], "UPDATE `quest_template`",
                                f"`ID` = {quest} ")
                self.assertIn(f"`RewardNextQuest` = {nxt}", _guard(stmt))

    def test_the_starters_and_enders(self):
        for d, text, stmts in self.each():
            for table, attr in (("creature_queststarter", "starts"), ("creature_questender", "ends")):
                rows = _rows(self.one(stmts, f"INSERT INTO `{table}`", "VALUES"))
                want = [(entry, quest) for entry, npc in d.npcs.items() for quest in getattr(npc, attr)]
                self.assertEqual(sorted(rows), sorted(want), table)
                dropped = [f"DELETE FROM `{table}` WHERE `id` = {npc} AND `quest` = {quest}"
                           for npc, quest in d.dropped_starters if attr == "starts"]
                for stmt in dropped:
                    self.assertIn(stmt, stmts)
                deletes = [s for s in stmts if s.startswith(f"DELETE FROM `{table}`") and s not in dropped]
                got = {int(i) for s in deletes for i in re.findall(r"\d+", s)}
                self.assertEqual(got, set(d.npcs), "the other stock givers and enders keep their rows")

    def test_the_text(self):
        for _d, text, stmts in self.each():
            # What a statement writes: an UPDATE's guard and the text a REPLACE takes out are stock text.
            written = "\n".join(_head(s) if s.startswith("UPDATE") else s for s in stmts)
            written = re.sub(r"REPLACE\(`RewardText`, '(?:[^']|'')*'", "", written)
            strings = "\n".join(re.findall(r"'((?:[^']|'')*)'", written))
            for word in FACTION_CITY_WORDS:
                self.assertNotIn(word, strings)
            self.assertNotIn("\u2014", text, "no em dash")
            self.assertNotIn("\u2013", text, "no en dash")
            self.assertNotIn("colour", text.lower())


class TestSpawns(_SqlCase):
    """The NPC spots come from the designer (`.gps`): an expected gap until then, never made-up coordinates."""

    def test_the_npc_spawns(self):
        missing = []
        for d in DUNGEONS:
            text = d.sql.read_text(encoding="utf-8")
            if not [s for s in _statements(text) if s.startswith("INSERT INTO `creature` ")]:
                block = SPAWN_TODO.search(text)
                self.assertIsNotNone(block, f"{d.package}: neither spawn rows nor the marked spawn block")
                for entry in d.npcs:
                    self.assertIn(f"({entry * 10}, {entry}, {d.map_id}, 0, 0, 1, 1, 0, X, Y, Z, O, 300, ", block[1])
                missing.append(d.package)
        if missing and REQUIRE_DEPLOY:
            self.fail(f"DQ60_REQUIRE_DEPLOY is set and the quest NPCs have no spawn yet: {', '.join(missing)}")
        for d in (d for d in DUNGEONS if d.package not in missing):
            with self.subTest(dungeon=d.package):
                stmts = _statements(d.sql.read_text(encoding="utf-8"))
                stmt = self.one(stmts, "INSERT INTO `creature` ", "VALUES")
                self.assertEqual(len(stmt.split("(", 1)[1].split(")", 1)[0].split(",")), 25, "the column count")
                rows = re.findall(r"\((\d+), (\d+), (\d+), 0, 0, 1, 1, 0, (-?\d[\d.]*), (-?\d[\d.]*), (-?\d[\d.]*), "
                                  r"(-?\d[\d.]*), 300, 0, 0, 0, 0, 0, 0, 0, 0, '', 0, 0,", stmt)
                self.assertEqual([(int(g), int(e), int(m)) for g, e, m, *_ in rows],
                                 [(entry * 10, entry, d.map_id) for entry in d.npcs], "normal only (spawnMask 1)")
                delete = self.one(stmts, "DELETE FROM `creature` ", "`guid`")
                self.assertEqual({int(n) for n in re.findall(r"\d+", delete)},
                                 {n for entry in d.npcs for n in (entry, entry * 10)})
        if missing:
            self.skipTest(f"EXPECTED GAP: no designer spot yet for the quest NPCs of {', '.join(missing)}")


class TestNpcs(unittest.TestCase):
    def test_the_npcs(self):
        for d in DUNGEONS:
            reg = _load_npcs(d.package)
            rows = {int(r["entry"]): r for r in reg.creature_templates}
            models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
            for entry, npc in d.npcs.items():
                with self.subTest(entry=entry):
                    row = rows[entry]
                    self.assertEqual((row["name"], row["subname"] or ""), (npc.name, npc.subname))
                    self.assertEqual((int(row["faction"]), int(row["npcflag"])), (35, 2))
                    self.assertEqual((int(row["minlevel"]), int(row["maxlevel"])), (60, 60))
                    self.assertEqual(int(row["type"]), npc.creature_type)
                    self.assertEqual(int(row["flags_extra"]) & 2, 2, "civilian")
                    self.assertEqual((row.get("ScriptName") or "", row.get("AIName") or ""), ("", ""))
                    for column in ("lootid", "gossip_menu_id", "difficulty_entry_1", "unit_flags"):
                        self.assertEqual(int(row.get(column) or 0), 0, column)
                    self.assertEqual(int(models[entry]["CreatureDisplayID"]), npc.display)

    def test_normal_only_extra_npcs_in_their_slice(self):
        for d in DUNGEONS:
            world = (TOOL_ROOT / "source" / "world" / "dungeons" / f"{d.package}.py").read_text(encoding="utf-8")
            tuple_text = re.search(r"^_NORMAL_ONLY_CREATURES = \(([^)]*)\)", world, re.M).group(1)
            normal_only = {int(n) for n in re.findall(r"\d+", tuple_text)}
            self.assertIn("normal_only_creatures=_NORMAL_ONLY_CREATURES,", world)
            slice_ = id_blocks.RESERVATIONS[f"{d.package}_quests"]["creature"]
            self.assertEqual(list(range(slice_["start"], slice_["end"] + 1)), sorted(d.npcs))
            for entry, npc in d.npcs.items():
                with self.subTest(entry=entry):
                    self.assertIn(entry, normal_only)
                    self.assertIn(f'creature({entry}, "{npc.name}", "npc", spawns=1),', world)


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.all = [(e["id"], e["_decl"]) for e in cls.reg.item_declarations]
        cls.decls = {d.package: {k: v for k, v in cls.all if k.startswith(d.prefix)} for d in DUNGEONS}

    def test_the_declarations_in_mint_order(self):
        for d in DUNGEONS:
            self.assertEqual(list(self.decls[d.package]), list(d.items), d.package)

    def test_the_new_items(self):
        for d in DUNGEONS:
            for key, (name, like, quality, primary, secondary) in d.items.items():
                with self.subTest(key=key):
                    decl = self.decls[d.package][key]
                    self.assertEqual((decl.name, decl.like, decl.quality, decl.ilvl, decl.primary, decl.secondary),
                                     (name, like, quality, ILEVEL[quality], primary, secondary))
                    self.assertEqual((decl.required_level, decl.ladder.name, decl.base), (0, "quest_reward", None))
                    self.assertEqual(decl.primary_share, 0 if primary is None else 8000 if quality == GREEN else 6000)

    def test_no_tank_stat_on_jewelry_or_healer_and_caster_pieces(self):
        for d in DUNGEONS:
            for key, (_name, _like, _quality, primary, secondary) in d.items.items():
                if primary in (None, INT, SPI):
                    self.assertNotRegex(secondary, "Dodge|Parry|Block", f"{key} (ruling 24)")

    def test_every_stat_rounds_to_a_point(self):
        for d in DUNGEONS:
            for key, tiers in materialized_tier_stats(self.decls[d.package]).items():
                _name, _like, quality, primary, _secondary = d.items[key]
                for tier, got in tiers.items():
                    self.assertGreaterEqual(min(got.values()), 1, f"{key} {tier}: {got}")
                    want = (1 if quality == GREEN else 2) + (0 if primary is None else 1)
                    self.assertEqual(len(got), want, f"{key} {tier}: {got}")

    def test_names_are_unique_across_the_declarations(self):
        names = [decl.name for _, decl in self.all if decl.name]
        for d in DUNGEONS:
            for key, (name, *_rest) in d.items.items():
                self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")

    def test_no_donor_is_used_twice(self):
        """Every number written in an items file counts, so a donor passed by position (or in a table) is seen too."""
        likes = [v[1] for d in DUNGEONS for v in d.items.values()]
        self.assertEqual(len(likes), len(set(likes)))
        own = {d.items_file for d in DUNGEONS}
        for path in ITEMS_DIR.glob("*.py"):
            tree = ast.parse(path.read_text(encoding="utf-8"))
            numbers = Counter(n.value for n in ast.walk(tree) if isinstance(n, ast.Constant) and type(n.value) is int)
            for like in likes:
                self.assertLessEqual(numbers[like], 1 if path.name in own else 0, f"{path.name} uses {like}")
        used = Counter()
        for name in own:
            tree = ast.parse((ITEMS_DIR / name).read_text(encoding="utf-8"))
            used.update(n.value for n in ast.walk(tree) if isinstance(n, ast.Constant) and n.value in likes)
        self.assertEqual({like: used[like] for like in likes}, dict.fromkeys(likes, 1))


class TestIds(unittest.TestCase):
    # The eight quest NPCs of both stages, reserved together (ids.yaml): one reservation per dungeon.
    NPC_SLICES = {"stratholme_quests": (302450, 302451), "scholomance_quests": (302452, 302452),
                  "blackrock_spire_quests": (302453, 302454), "dire_maul_quests": (302455, 302457)}

    def test_the_npc_reservations(self):
        block = id_blocks.BLOCKS["creature"]
        for name, (start, end) in self.NPC_SLICES.items():
            self.assertEqual(id_blocks.RESERVATIONS[name], {"creature": {"start": start, "end": end}}, name)
            self.assertTrue(block["start"] <= start and end <= block["end"], name)
            for owner, tables in id_blocks.RESERVATIONS.items():
                if owner != name and "creature" in tables:
                    other = tables["creature"]
                    self.assertFalse(start <= other["end"] and other["start"] <= end, f"{name} vs {owner}")

    def test_the_dungeons_ids_follow_each_other(self):
        """The files load, and so mint, in name order: each dungeon's block starts where the one before it ends."""
        files = [d.items_file for d in DUNGEONS]
        self.assertEqual(files, sorted(files))
        for before, after in zip(DUNGEONS, DUNGEONS[1:]):
            self.assertEqual(before.first_id + len(before.items), after.first_id, after.package)

    def test_the_sql_ids_are_the_next_mint(self):
        ids = {i for d in DUNGEONS for i in d.ids().values()}
        lock = [int(m) for m in re.findall(r"^(77\d{3}) ", ID_LOCK.read_text(encoding="utf-8"), re.M)]
        self.assertEqual(max(i for i in lock if i < min(ids)), min(ids) - 1, "the ids follow the last minted one")

    def test_the_choices_are_the_minted_ids(self):
        for d in DUNGEONS:
            with self.subTest(dungeon=d.package):
                minted = _minted(d.prefix)
                if not minted and REQUIRE_DEPLOY:
                    self.fail(f"DQ60_REQUIRE_DEPLOY is set and item_ids.lock has no {d.prefix} line: write run first")
                if not minted:
                    self.skipTest("the write run has not minted the quest rewards yet")
                self.assertEqual(minted, d.ids(), "deploy step: set the ids of item_ids.lock into the SQL and here")


class TestStratholme(_SqlCase):
    HOLY_WATER, CRATE, CRATES = 13180, 176224, tuple(range(3024500, 3024507))

    def setUp(self):
        self.stmts = _statements(STRATHOLME.sql.read_text(encoding="utf-8"))

    def test_two_holy_waters(self):
        stmt = self.one(self.stmts, "UPDATE `quest_template` SET `RequiredItemCount1` = 2", "`ID` = 5243 ")
        self.assertIn("`RequiredItemCount1` = 5", _guard(stmt))
        self.assertIn("recover 2 Stratholme Holy Water", _head(stmt))

    def test_the_crates(self):
        stmt = self.one(self.stmts, "INSERT INTO `gameobject`", "VALUES")
        rows = re.findall(r"\((\d+), (\d+), 329, 0, 0, 3, 1, ([-\d.]+), ([-\d.]+), ([-\d.]+), ([-\d.]+), 0, 0, "
                          r"([-\d.]+), ([-\d.]+), 86400, 100, 1,\s+'', 0,", stmt)
        self.assertEqual([(int(r[0]), int(r[1])) for r in rows], [(g, self.CRATE) for g in self.CRATES])
        self.assertIn(f"DELETE FROM `gameobject` WHERE `guid` BETWEEN {self.CRATES[0]} AND {self.CRATES[-1]} AND "
                      f"`id` = {self.CRATE}", self.stmts)
        for guid, _entry, _x, _y, _z, o, r2, r3 in rows:
            self.assertAlmostEqual(float(r2), math.sin(float(o) / 2), places=4, msg=guid)
            self.assertAlmostEqual(float(r3), math.cos(float(o) / 2), places=4, msg=guid)
        spots = [(float(r[2]), float(r[3])) for r in rows]
        nearest = min(math.dist(a, b) for i, a in enumerate(spots) for b in spots[i + 1:])
        self.assertGreaterEqual(nearest, 30.0, "spread out")

    def test_the_active_agents_turn_in_fits_four_choices_and_two_enders(self):
        stmt = self.one(self.stmts, "UPDATE `quest_offer_reward`", "`ID` = 5213 ")
        self.assertNotIn("either this Seal", _head(stmt))
        self.assertNotIn("speak with me", _head(stmt))

    def test_balnazzar_is_credited_as_himself(self):
        """90127's objective is 10813: the reworked Dathrohan (10812) changes entry and cannot die before he does. Pins
        source text only (the two calls are in the script); the credit itself is a playtest check."""
        code = (MODULE / "Stratholme" / "boss_dathrohan_balnazzar_rework.cpp").read_text(encoding="utf-8")
        self.assertIn("me->UpdateEntry(NPC_BALNAZZAR", code)
        self.assertIn("ClampMaskDamage(", code)


class TestScholomance(_SqlCase):
    def setUp(self):
        self.stmts = _statements(SCHOLOMANCE.sql.read_text(encoding="utf-8"))

    def test_the_capstones_stock_rewards_are_epic(self):
        lines = {}
        for line in REWARD_LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                lines[int(fields[0])] = " ".join(fields)
        want = {13982: "13982 60 4 63 22 66 6000 -", 13984: "13984 60 4 63 23 74 6000 all",
                13986: "13986 60 4 63 8 29 6000 -", 14002: "14002 60 4 63 71 74 6000 -"}
        for entry, line in want.items():
            self.assertEqual(lines[entry], line)

    def test_ten_hatchlings(self):
        stmt = self.one(self.stmts, "UPDATE `quest_template` SET `RequiredNpcOrGoCount1` = 10", "`ID` = 5529 ")
        self.assertIn("`RequiredNpcOrGoCount1` = 20", _guard(stmt))
        self.assertIn("Kill 10 Plagued Hatchlings", _head(stmt))

    def test_maelin_needs_no_aura(self):
        """She is seen by everyone: the stock ghosts' Caer Darrow Ghosts (17622) hides a unit without the Essence. Pins
        source text only."""
        npcs = (TOOL_ROOT / "source" / "npcs" / "scholomance" / "dungeon_quests.py").read_text(encoding="utf-8")
        self.assertNotIn("17622", npcs.split('"""', 2)[2])
        self.assertNotIn("creature_template_addon", " ".join(self.stmts))


class TestMapMarkers(_SqlCase):
    def test_the_wrong_markers_go(self):
        """The turn-in markers of 5081, 4701 and 4768 lead to one side's camp, 7461's objectives to another map."""
        got = {}
        for d, _text, stmts in self.each():
            for table in ("quest_poi", "quest_poi_points"):
                got[d.package, table] = [int(m[1]) for s in stmts if (
                    m := re.fullmatch(rf"DELETE FROM `{table}` WHERE `QuestID` = (\d+)", s))]
        for table in ("quest_poi", "quest_poi_points"):
            self.assertEqual(got["blackrock_spire", table], [5081, 4701, 4768])
            self.assertEqual(got["dire_maul", table], [7461])
            self.assertEqual(got["stratholme", table] + got["scholomance", table], [])


class TestBlackrockSpire(_SqlCase):
    def setUp(self):
        self.stmts = _statements(BLACKROCK_SPIRE.sql.read_text(encoding="utf-8"))
        self.lines = {}
        for line in REWARD_LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                self.lines[int(fields[0])] = " ".join(fields)

    def test_the_capstones_stock_trinkets_are_epic_with_modern_stats(self):
        for entry, line in {13965: "13965 60 4 63 0 29 0 -", 13966: "13966 60 4 63 0 36 0 -",
                            13968: "13968 60 4 63 0 30 0 -"}.items():
            self.assertEqual(self.lines[entry], line)

    def test_the_darkstone_tablets_greens(self):
        """Also the rewards of 4765 Delivery to Ridgewell, so that quest gives the new stats too."""
        for entry, line in {15860: "15860 60 2 60 22 25 8000 -", 15861: "15861 60 2 60 23 26 8000 -"}.items():
            self.assertEqual(self.lines[entry], line)

    def test_the_twin_quests_share_a_group_and_both_open_the_horde_chain(self):
        """Pins the SQL text only: that a player with 5081 alone reaches 4941 and 4974 was read from ObjectMgr and
        Player, and is a playtest check."""
        self.assertIn("UPDATE `quest_template_addon` SET `NextQuestID` = 4941, `ExclusiveGroup` = 4903\n"
                      "    WHERE `ID` = 5081 AND `NextQuestID` = 0 AND `ExclusiveGroup` = 0", self.stmts)
        for quest, group in ((4903, 4903), (4701, 4701), (4724, 4701)):
            self.assertIn(f"UPDATE `quest_template_addon` SET `ExclusiveGroup` = {group} WHERE `ID` = {quest} AND "
                          "`ExclusiveGroup` = 0", self.stmts)
        self.assertFalse([s for s in self.stmts if "`ID` = 4941" in s], "4941 keeps its own row")

    def test_the_lower_spire_quests_count_in_a_raid_group(self):
        """Decision 13: 6 to 10 players are a raid group. The Horde copies of the same kills too."""
        for quest, old in ((5081, 8), (4701, 8), (4862, 8), (4903, 0), (4724, 8)):
            self.assertIn(f"UPDATE `quest_template` SET `Flags` = {old | 64} WHERE `ID` = {quest} AND `Flags` = {old}",
                          self.stmts)

    def test_put_her_down_suits_both_givers(self):
        stmt = self.one(self.stmts, "UPDATE `quest_template` SET", "`ID` = 4701 AND `RequiredNpcOrGo1`")
        self.assertNotRegex(_head(stmt), "Cenarius|My scouts|travel to")

    def test_the_tablets_breadcrumb_is_cleared(self):
        self.assertIn("UPDATE `quest_template_addon` SET `BreadcrumbForQuestId` = 0 WHERE `ID` = 4769 AND "
                      "`BreadcrumbForQuestId` = 4768", self.stmts)

    def test_four_eggs(self):
        stmt = self.one(self.stmts, "UPDATE `quest_template` SET `RequiredItemCount1` = 4", "`ID` = 4862 ")
        self.assertIn("`RequiredItemCount1` = 15", _guard(stmt))
        self.assertIn("Collect 4 Spire Spider Eggs", _head(stmt))

    def test_every_player_loots_the_one_tablet(self):
        """Not consumed, restocked after 1 second (stock Scourge Data 176249's values)."""
        self.assertIn("UPDATE `gameobject_template` SET `Data2` = 1, `Data3` = 0\n    WHERE `entry` = 175385 AND "
                      "`Data1` = 12881 AND `Data2` = 0 AND `Data3` = 1", self.stmts)

    def test_no_objective_boss_changes_entry(self):
        """Pins source text only (no script names UpdateEntry); the kill credit itself is a playtest check."""
        for path in (MODULE / "BlackrockSpire").glob("*.cpp"):
            self.assertNotIn("UpdateEntry(", path.read_text(encoding="utf-8"), path.name)


class TestDireMaul(_SqlCase):
    def setUp(self):
        self.stmts = _statements(DIRE_MAUL.sql.read_text(encoding="utf-8"))

    def test_the_treasure_changes_in_its_choice_and_level_alone(self):
        for quest in (7462, 7877):
            stmts = [s for s in self.stmts if s.startswith("UPDATE") and re.search(rf"\b{quest}\b", s)]
            self.assertEqual(len(stmts), 2, quest)
            self.assertNotIn("Description", "".join(stmts))

    def test_the_moved_text_names_no_speaker(self):
        """7441 and 7461 have a stock ender and an entrance one: nothing is in the robbed elder's own voice."""
        stmts = [s for s in self.stmts if "`ID` = 7441 " in s or "`ID` = 7461 " in s]
        self.assertEqual(len(stmts), 5)
        for s in stmts:
            self.assertNotRegex(_head(s).lower(), r"\b(i|my|me)\b", s[:90])

    def test_no_objective_boss_changes_entry(self):
        """Pins source text only (no script names UpdateEntry); the kill credit itself is a playtest check."""
        for path in (MODULE / "DireMaul").glob("*.cpp"):
            self.assertNotIn("UpdateEntry(", path.read_text(encoding="utf-8"), path.name)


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
        entries = [i for d in DUNGEONS for i in d.quest_items]
        rows = self.query("SELECT entry, FlagsExtra, AllowableRace FROM item_template WHERE entry IN "
                          f"({', '.join(map(str, entries))})")
        self.assertEqual(len(rows), len(entries))
        for entry, flags_extra, races in rows:
            self.assertEqual((int(flags_extra) & 3, int(races)), (0, -1), entry)

    def test_the_reserved_ids_hold_nothing_else(self):
        for d in DUNGEONS:
            for entry, npc in d.npcs.items():
                name = npc.name.replace("'", "''")
                self.assertEqual(self.query(f"SELECT COUNT(*) FROM creature_template WHERE entry = {entry} AND "
                                            f"name <> '{name}'"), [["0"]], entry)
                self.assertEqual(self.query(f"SELECT COUNT(*) FROM creature WHERE guid = {entry * 10} AND "
                                            f"id <> {entry}"), [["0"]], entry)
            for quest, (title, _kills) in d.new_quests.items():
                title = title.replace("'", "''")
                self.assertEqual(self.query(f"SELECT COUNT(*) FROM quest_template WHERE ID = {quest} AND "
                                            f"LogTitle <> '{title}'"), [["0"]], quest)
            for key, entry in d.ids().items():
                name = d.items[key][0].replace("'", "''")
                self.assertEqual(self.query(f"SELECT COUNT(*) FROM item_template WHERE entry = {entry} AND "
                                            f"name <> '{name}'"), [["0"]], entry)
        guids = TestStratholme.CRATES
        self.assertEqual(self.query(f"SELECT COUNT(*) FROM gameobject WHERE guid BETWEEN {guids[0]} AND {guids[-1]} "
                                    f"AND id <> {TestStratholme.CRATE}"), [["0"]])


if __name__ == "__main__":
    unittest.main()
