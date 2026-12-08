"""
Dire Maul build, the stock quest changes WP (HANDOFF 4.Q, section 7 #35 A): Lethtendris's Web's epic choice of five,
the Cho'Rush giver and ender rows, and the hand SQL rev_dungeon_quests_dire_maul.sql.

Checks:
  - the SQL: 7488 and 7489 take XP difficulty 9 (guarded on the stock 7) and the choice of five at slots 1-5, with the
    fixed Lorespinner reward cleared, every free slot guarded, every new id a literal with a fail-closed name guard and
    no lookup by name (Ragefire Chasm R-Q-m1); no quest is inserted, nothing sits in the 90100-90199 quest block, no
    reputation, money or text column is written; Cho'Rush (14324) gets npcflag 3 (guarded on the stock 1) and starts and
    ends 1318 and 7703, DELETE before INSERT; nothing in the file touches Knot, Kreeg or Kromcrush;
  - the hooks the boss WPs built: Knot's quest flag is held by the instance until Slip'kik's slot is DONE (so 5525 and
    7429 wait: a `conditions` row would not stop the repeatable 7429's turn-in), the Broken Trap's SmartAI row sets
    data 1 1 on Slip'kik and no longer freezes him, Kreeg's yield gives his template npcflags back, and the King's
    script turns Cho'Rush friendly once the King is DONE;
  - the items: `dmaulq_` declarations in mint order with the handoff's names, looks, slots, roles and G18 A's
    secondaries, all epic at item level 60, one tier on the quest ladder, every stat at least a point; Lorespinner
    is declared here (key `qr_18491`, base 18491) and its line is gone from quest_rewards.lock, whose other lines are
    untouched;
    item_ids.lock still records `18491 qr_18491 normal base`; the four new ids are the next four mint ids in
    declaration order, and once the write run has minted them the SQL's literals are exactly the lock's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_quest_rewards.py

After the deploy's write run, with the minted-ids check made mandatory (without the variable it is skipped while
item_ids.lock has no dmaulq_ line):

    DMAULQ_REQUIRE_MINTED=1 apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_quest_rewards.py

It must print OK with no skip. A failure in test_the_choices_are_the_minted_ids means the ids moved: put the ids of
item_ids.lock into the SQL.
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
SQL = PENDING / "rev_dungeon_quests_dire_maul.sql"
SLIPKIK_SQL = PENDING / "rev_guard_slipkik_dire_maul.sql"
LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
ID_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"

QUEST_LEVEL = 57
EPIC = 4
LORESPINNER = 18491
WEB_QUESTS = (7488, 7489)
CHORUSH = 14324
CHORUSH_QUESTS = (1318, 7703)

# key: (name, like, primary shape, secondary shape): declaration order is the mint order
NEW_ITEMS = {
    "dmaulq_weavers_slippers": ("Weaver's Slippers", 14290, "Spirit (Solo)", "Crit/Mastery"),
    "dmaulq_webbreaker_bulwark": ("Webbreaker Bulwark", 11785, "Strength (Solo)", "Parry/Mastery"),
    "dmaulq_webcutter": ("Webcutter", 8190, "Agility (Solo)", "Crit/Mastery"),
    "dmaulq_strand_of_the_web": ("Strand of the Web", 14292, "Strength (Solo)", "Haste/Mastery"),
}
# the choice slots in order: the stock dagger first, then the new items
CHOICE_ORDER = ("qr_18491",) + tuple(NEW_ITEMS)
# the armor and slot each `like` item has (live item_template, SELECT 2026-12-08): class, subclass, InventoryType
LIKE_SLOT = {
    14290: ("cloth", "feet"),      # Arachnidian Footpads, class 4 subclass 1 inventory type 8
    11785: ("shield", "shield"),   # Rock Golem Bulwark, class 4 subclass 6 inventory type 14
    8190: ("sword", "one-hand"),   # Hanzo Sword, class 2 subclass 7 inventory type 13, delay 1500
    14292: ("cloth", "back"),      # Arachnidian Cape, class 4 subclass 1 inventory type 16
}
NAME_GUARD = re.compile(r"AND EXISTS \(SELECT 1 FROM `item_template` WHERE `entry` = (\d+) AND `name` = "
                        r"'((?:[^']|'')*)'\)")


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
        m = re.match(r"(\d+) (dmaulq_\w+) normal\b", line)
        if m:
            assert m.group(2) not in minted, m.group(2)
            minted[m.group(2)] = int(m.group(1))
    return minted


class TestSql(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = SQL.read_text(encoding="utf-8")
        cls.code = _code(cls.text)
        cls.stmts = _statements(cls.text)

    def _reward_update(self) -> str:
        found = [s for s in self.stmts if s.startswith("UPDATE `quest_template`")
                 and "`RewardChoiceItemID" in s[:_where_at(s)]]
        self.assertEqual(len(found), 1, "one UPDATE sets the Web's five choices (both quests)")
        return found[0]

    def _choice_ids(self) -> list[int]:
        stmt = self._reward_update()
        new = stmt[:_where_at(stmt)]
        slots = {int(slot): int(item) for slot, item in re.findall(r"`RewardChoiceItemID(\d)` = (\d+)", new)}
        self.assertEqual(sorted(slots), [1, 2, 3, 4, 5])
        quantities = re.findall(r"`RewardChoiceItemQuantity(\d)` = (\d+)", new)
        self.assertEqual(sorted((int(a), int(b)) for a, b in quantities), [(n, 1) for n in range(1, 6)])
        return [slots[n] for n in range(1, 6)]

    def test_the_web_quests_take_xp_difficulty_9_and_keep_the_rest(self):
        stmt = next(s for s in self.stmts if s.startswith("UPDATE `quest_template` SET `RewardXPDifficulty`"))
        self.assertEqual(stmt, "UPDATE `quest_template` SET `RewardXPDifficulty` = 9 WHERE `ID` IN (7488, 7489) "
                               "AND `RewardXPDifficulty` = 7")

    def test_the_choice_is_five_items_lorespinner_first(self):
        ids = self._choice_ids()
        self.assertEqual(ids[0], LORESPINNER)
        self.assertEqual(len(set(ids)), 5)
        self.assertEqual(ids[1:], list(range(ids[1], ids[1] + 4)), "the write run mints the four in declaration order")

    def test_the_fixed_reward_is_cleared_and_every_slot_guarded_free(self):
        stmt = self._reward_update()
        new, guard = stmt[:_where_at(stmt)], stmt[_where_at(stmt):]
        self.assertIn("`RewardItem1` = 0", new)
        self.assertIn("`RewardAmount1` = 0", new)
        self.assertIn("`RewardItem1` = 18491", guard)
        for slot in range(1, 7):
            self.assertIn(f"`RewardChoiceItemID{slot}` = 0", guard, f"slot {slot} is guarded free")
        self.assertRegex(guard, r"WHERE `ID` IN \(7488, 7489\)")
        self.assertNotRegex(new, r"RewardItem[2-4]|RewardChoiceItemID6")

    def test_no_reward_is_looked_up_by_name(self):
        """The only SELECTs are the fail-closed EXISTS guards: a check of a literal id, never a lookup of it."""
        rest = NAME_GUARD.sub("", self.code)
        self.assertNotIn("SELECT", rest)
        self.assertNotIn("LIMIT 1", rest)
        self.assertNotRegex(rest, r"`name` = ")
        self.assertEqual(len(NAME_GUARD.findall(self.code)), 5)

    def test_every_new_id_carries_its_name_guard(self):
        stmt = self._reward_update()
        ids = self._choice_ids()
        names = ["Lorespinner"] + [NEW_ITEMS[k][0] for k in NEW_ITEMS]
        want = [(str(i), n.replace("'", "''")) for i, n in zip(ids, names)]
        self.assertEqual(NAME_GUARD.findall(stmt[_where_at(stmt):]), want, "one guard per item, in slot order")
        self.assertNotIn(" OR ", stmt[_where_at(stmt):], "the guards are ANDed")

    def test_the_file_writes_no_text_money_reputation_or_new_quest(self):
        self.assertNotIn("INSERT INTO `quest_template`", self.code)
        self.assertEqual(re.findall(r"\b901[0-9]{2}\b", self.code), [], "no id of the 90100-90199 quest block")
        self.assertNotRegex(self.code, r"RewardMoney|RewardFaction|LogDescription|QuestDescription|AllowableRaces")
        self.assertNotIn("quest_offer_reward", self.code)
        self.assertNotIn("quest_request_items", self.code)
        self.assertNotIn("quest_template_addon", self.code)

    def test_chorush_gives_and_ends_the_two_quests(self):
        for table in ("creature_queststarter", "creature_questender"):
            delete = f"DELETE FROM `{table}` WHERE `id` = 14324 AND `quest` IN (1318, 7703)"
            insert = f"INSERT INTO `{table}` (`id`, `quest`) VALUES\n(14324, 1318),\n(14324, 7703)"
            self.assertIn(delete, self.stmts, table)
            self.assertIn(insert, self.stmts, table)
            self.assertLess(self.stmts.index(delete), self.stmts.index(insert), f"{table}: DELETE before INSERT")

    def test_chorush_gets_the_quest_flag_guarded_on_the_stock_value(self):
        self.assertIn("UPDATE `creature_template` SET `npcflag` = 3 WHERE `entry` = 14324 AND `npcflag` = 1",
                      self.stmts)

    def test_kromcrushs_own_rows_and_the_other_quests_are_untouched(self):
        # Kromcrush 14325, Kreeg 14322 and Knot 14338 start and end their stock quests; nothing here moves them.
        self.assertNotRegex(self.code, r"\b(14325|14322|14338)\b")
        self.assertNotRegex(self.code, r"\b(5518|5519|5525|7429|5528|1193|7461|7462|7877|7441)\b")

    def test_every_statement_is_a_guarded_update_a_delete_or_an_insert(self):
        for s in self.stmts:
            self.assertRegex(s, r"^(UPDATE|DELETE FROM|INSERT INTO)\b", s[:50])
            if s.startswith("UPDATE"):
                self.assertIn("WHERE", s, s[:50])
        # every UPDATE's own WHERE checks the stock value it changes
        for s in self.stmts:
            if s.startswith("UPDATE"):
                self.assertRegex(s[_where_at(s):], r"AND `\w+` = \d+", s[:50])


class TestHooks(unittest.TestCase):
    """What the boss WPs built that the quest changes rest on (HANDOFF 4.Q 'Owner of the hook')."""

    @classmethod
    def setUpClass(cls):
        cls.instance = (MDB / "instance_dire_maul_rework.cpp").read_text(encoding="utf-8")
        cls.rework = (MDB / "DireMaulRework.h").read_text(encoding="utf-8")
        cls.kit = (MDB / "DireMaulKit.cpp").read_text(encoding="utf-8")
        cls.king = (MDB / "boss_king_gordok_rework.cpp").read_text(encoding="utf-8")
        cls.slipkik_sql = SLIPKIK_SQL.read_text(encoding="utf-8")

    def test_knots_quest_flag_is_held_until_slipkiks_slot_is_done(self):
        """5525 / 7429 (and 5518 / 5519, one flag for all four) wait for Slip'kik: a yield or a death sets DONE."""
        self.assertRegex(self.rework, r"KnotQuestsOpen\(std::uint32_t slipkikSlot\)\s*\{\s*return slipkikSlot == "
                                      r"DungeonKit::State::Done;")
        self.assertIn("knot->RemoveNpcFlag(UNIT_NPC_FLAG_QUESTGIVER)", self.instance)
        self.assertIn("knot->SetNpcFlag(UNIT_NPC_FLAG_QUESTGIVER)", self.instance)
        self.assertRegex(self.instance, r"KnotQuestsOpen\(Slot\(BOSS_SLIPKIK\)\)")
        self.assertGreaterEqual(self.instance.count("ApplyKnotQuests("), 4, "create, slot change, watch, definition")

    def test_no_condition_row_gates_free_knot(self):
        """A `conditions` row cannot stop a repeatable quest's turn-in (7429); the instance's flag is the gate."""
        self.assertNotIn("`conditions`", _code(SQL.read_text(encoding="utf-8")))

    def test_the_broken_trap_counts_one_trap_part_and_no_longer_freezes(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `entryorguid` = 179485 AND `source_type` = 1 AND `id` "
                      "BETWEEN 0 AND 2", self.slipkik_sql)
        row = re.search(r"\(179485, 1, 0, 0, 20, 0, 100, 0, 1193, .*?,\s*'Broken Trap", self.slipkik_sql, re.S)
        self.assertIsNotNone(row)
        self.assertIn("45, 1, 1,", row.group(0), "action 45 (set data) 1 1")
        self.assertIn("19, 14323, 200", row.group(0), "on the nearest Slip'kik")
        self.assertNotRegex(row.group(0), r"\b(22856|179512)\b", "no Ice Lock, no Fixed Trap summon on the turn-in")

    def test_a_yield_gives_the_template_npcflags_back_where_he_stands(self):
        """5528 starts and ends at Kreeg: his yielded state restores the template npcflags, quest giver included."""
        self.assertIn("henchman->ReplaceAllNpcFlags(NPCFlags(tmpl->npcflag))", self.kit)
        self.assertIn("henchman->SetFaction(kFactionFriendly)", self.kit)

    def test_the_king_script_turns_chorush_friendly_once_the_king_is_done(self):
        self.assertRegex(self.king, r"if \(SlotState\(DireMaulInstance\(me\), BOSS_GORDOK\) != DONE \|\| "
                                    r"me->IsEngaged\(\)\)\s*return;\s*if \(me->GetFaction\(\) != 35\)\s*"
                                    r"me->SetFaction\(35\);")


class TestItems(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations
                     if e["id"].startswith("dmaulq_") or e["id"] == "qr_18491"}

    def test_the_five_declarations_in_choice_order(self):
        self.assertEqual(sorted(self.decls), sorted(CHOICE_ORDER))
        self.assertEqual([k for k in self.decls if k.startswith("dmaulq_")], list(NEW_ITEMS),
                         "declaration order is the mint order")

    def test_the_new_items(self):
        for key, (name, like, primary, secondary) in NEW_ITEMS.items():
            d = self.decls[key]
            self.assertEqual((d.name, d.like, d.primary, d.secondary), (name, like, primary, secondary), key)
            self.assertEqual((d.quality, d.ilvl, d.required_level, d.primary_share), (EPIC, 60, 0, 6000), key)
            self.assertEqual(d.ladder.name, "quest_reward", key)
            self.assertIsNone(d.base, key)

    def test_lorespinner_is_the_stock_dagger_made_epic(self):
        d = self.decls["qr_18491"]
        self.assertEqual((d.base, d.quality, d.ilvl, d.required_level), (LORESPINNER, EPIC, 60, 0))
        self.assertEqual((d.primary, d.secondary, d.primary_share), ("Intellect (Solo)", "Haste/Mastery", 6000))
        self.assertEqual(d.ladder.name, "quest_reward")
        self.assertFalse(d.keep_spells, "the stock stat spells fold into the budget, as the lock line said")

    def test_one_choice_per_role_and_per_slot(self):
        slots = {key: LIKE_SLOT[NEW_ITEMS[key][1]][1] for key in NEW_ITEMS}
        self.assertEqual(sorted(slots.values()), ["back", "feet", "one-hand", "shield"])
        primaries = [self.decls[k].primary.split()[0] for k in CHOICE_ORDER]
        self.assertEqual(primaries, ["Intellect", "Spirit", "Strength", "Agility", "Strength"],
                         "caster, healer, tank, Agility melee, Strength melee")

    def test_ruling_24_no_tank_stat_on_a_cloak_dagger_or_spirit_boots(self):
        for key in ("qr_18491", "dmaulq_weavers_slippers", "dmaulq_strand_of_the_web"):
            for word in ("Dodge", "Parry", "Block"):
                self.assertNotIn(word, self.decls[key].secondary, key)
        self.assertEqual(self.decls["dmaulq_webbreaker_bulwark"].secondary, "Parry/Mastery",
                         "G18 A and ruling 130: Strength and Parry, for tanks")

    def test_the_healer_piece_is_cloth(self):
        self.assertEqual(LIKE_SLOT[self.decls["dmaulq_weavers_slippers"].like][0], "cloth")
        self.assertEqual(self.decls["dmaulq_weavers_slippers"].primary, "Spirit (Solo)")

    def test_the_item_level_is_the_stock_60_and_the_quest_level_gap_is_ruled(self):
        # "at its stock item level 60" (the walkthrough); quest level 57 + 5 would be 62, above the blue cap of 60
        self.assertGreater(QUEST_LEVEL + 5, 60)
        for key, d in self.decls.items():
            self.assertEqual(d.ilvl, 60, key)

    def test_every_stat_rounds_to_a_point(self):
        stats = materialized_tier_stats(self.decls)
        self.assertEqual(sorted(stats), sorted(CHOICE_ORDER))
        for key, tiers in stats.items():
            for tier, got in tiers.items():
                for stat, value in got.items():
                    self.assertGreaterEqual(value, 1, f"{key} {tier}: stat {stat} rounds to 0 ({got})")
                self.assertGreaterEqual(len(got), 3, f"{key} {tier}: a primary and two secondaries ({got})")

    def test_names_are_unique_across_the_declarations(self):
        names = [e["_decl"].name for e in self.reg.item_declarations if e["_decl"].name]
        for key, (name, *_rest) in NEW_ITEMS.items():
            self.assertEqual(names.count(name), 1, f"{key}: the name {name!r} is declared once")


class TestLocks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.lines = {}
        for line in LOCK.read_text(encoding="utf-8").splitlines():
            if line and not line.startswith("#"):
                fields = line.split("#")[0].split()
                cls.lines[int(fields[0])] = fields

    def test_lorespinners_line_is_gone_and_its_neighbours_stay(self):
        self.assertNotIn(LORESPINNER, self.lines, "one owner per entry: the declaration owns it now")
        for entry, fields in {18473: ["18473", "60", "3", "62", "82", "34", "6000", "-"],
                              18535: ["18535", "60", "3", "60", "71", "65", "6000", "all"],
                              18536: ["18536", "60", "3", "60", "24", "50", "6000", "-"]}.items():
            self.assertEqual(self.lines[entry], fields, entry)

    def test_the_id_lock_keeps_the_stock_dagger_under_its_old_key(self):
        text = ID_LOCK.read_text(encoding="utf-8")
        self.assertRegex(text, r"(?m)^18491 qr_18491 normal base$")

    def test_the_new_items_are_not_lock_lines(self):
        self.assertEqual(set(self.lines) & set(_minted().values()), set())

    def test_the_four_ids_are_the_next_mint_ids_in_declaration_order(self):
        """Before the write run: the SQL's literals are consecutive, in the order the declarations mint."""
        text = SQL.read_text(encoding="utf-8")
        got = [int(v) for _, v in re.findall(r"`RewardChoiceItemID([2-5])` = (\d+)", _code(text))][:4]
        self.assertEqual(got, list(range(got[0], got[0] + 4)))

    def test_the_predicted_ids_follow_the_gears_last_id(self):
        """generate.py --check: the gear's 513 ids are 75604-76116 and the file sorts after dire_maul_west.py.

        The sort position matters only until the write run has minted the ids; after that item_ids.lock holds them
        and the load order no longer moves them, so the neighbor asserts run only while nothing is minted.
        """
        got = [int(v) for _, v in re.findall(r"`RewardChoiceItemID([2-5])` = (\d+)", _code(SQL.read_text("utf-8")))][:4]
        self.assertEqual(got, [76117, 76118, 76119, 76120])
        if _minted():
            return
        items = TOOL_ROOT / "source" / "items"
        names = sorted(p.name for p in items.glob("*.py") if not p.name.startswith("_"))
        i = names.index("dire_maul_x_quest_rewards.py")
        self.assertEqual(names[i - 1], "dire_maul_west.py", "sorts right after the gear's last file")
        self.assertTrue(names[i + 1].startswith("gnomeregan"))

    def test_the_choices_are_the_minted_ids(self):
        minted = _minted()
        if not minted and os.environ.get("DMAULQ_REQUIRE_MINTED"):
            self.fail("DMAULQ_REQUIRE_MINTED is set and item_ids.lock has no dmaulq_ line: run the write run first")
        if not minted:
            self.skipTest("item_ids.lock has no dmaulq_ line yet: the write run has not minted the quest rewards")
        self.assertEqual(sorted(minted), sorted(NEW_ITEMS))
        got = [int(v) for _, v in re.findall(r"`RewardChoiceItemID([2-5])` = (\d+)", _code(SQL.read_text("utf-8")))][:4]
        self.assertEqual(got, [minted[k] for k in NEW_ITEMS],
                         "deploy step: set the ids of item_ids.lock into the SQL (and its name guards)")


if __name__ == "__main__":
    unittest.main()
