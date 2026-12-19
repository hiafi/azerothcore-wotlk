"""
The Sunken Temple hard mode items (the Sunken Temple gear stage, STG-HM: the Shade of Eranikus, Wake the Dreamer's
three and Atal'alarion, The Wardens Return's four): source/items/sunken_temple_hard_mode.py, their effects in
source/items/sunken_temple_hard_mode_effects.py, the look-only whelp in source/npcs/sunken_temple/hard_mode_items.py and
the scripts in modules/mod-dungeon-bosses (src/SunkenTemple/sunken_temple_hard_mode_items.cpp,
SunkenTempleHardModeItemsLogic.h, STG-FX's SunkenTempleItemsCommon.h and SunkenTempleItemsEngine.h).

Checks:
  - the list: the hub's two hard mode tables (docs/dungeons/sunken-temple-rework.md; copied below because docs/ is not
    in every checkout: set SUNKEN_TEMPLE_GEAR_DOCS_DIR to a docs/ root to compare them from a worktree; the test
    appends dungeons/ itself), the tracker (docs/dungeons/dungeon-loot-vanilla.md "### Sunken Temple") agrees, all new
    keys on the hard mode ladder (G3 A), Bind on Pickup, the doc's stats, the names free in item_template (our own
    minted entries excepted), the sockets (G25 A), the staff's multiplier, every shape stat on every tier;
  - the look donors: a stock item of the doc's type and slot, never another declaration's base or look, a quest reward
    alter, one of this stage's stock entries, a crafted set's look, the two BWL ids on the T2 donor checklist, or an
    item an unbuilt design's doc names (skipped without docs/);
  - the effect spells and the whelp sit in the `sunken_temple_items` reservation's hard mode slice, the C++ header
    names the same ids, every scripted_by() name is a script sunken_temple_hard_mode_items.cpp registers;
  - each item carries its spell with the right trigger, scaled ("budget") or one spell for every tier (G22 A, G23);
  - damage from base potency only (rebase exempt, G12 A), the ward on spell power potency (absorb kind, not rebase
    exempt), every triggered spell has a range, every tooltip placeholder is expanded, payouts never proc, every proc
    aura has an explicit spell_proc row that passes the spell_proc lint (generate's spell lints do not run under
    --only items);
  - The Dreamer's Lid's Use is positive with an APPLY_AURA effect (bots press it, G21 A), off the GCD, one spell;
  - per item: the triggers, the masks, the thresholds, the lockouts, the steps, the bleed's mechanic;
  - the tier copies: the potencies grow; the percents, the step, the stacks and the durations stay;
  - the sizing (the Zul'Gurub G-1 C method): each effect worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat budget its
    0.7 discount removed, within 10%.

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail; the
name check leaves out the entries item_ids.lock mints for these keys.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunken_temple_hard_mode_items.py
"""

from __future__ import annotations

import glob
import math
import os
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, registry  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "SunkenTempleHardModeItemsLogic.h"
COMMON = MODULE_DIR / "SunkenTempleItemsCommon.h"
SCRIPT = MODULE_DIR / "sunken_temple_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "sunken_temple_hard_mode_items_test.cpp"
CREATURES_FILE = TOOL_ROOT / "source" / "npcs" / "sunken_temple" / "hard_mode_items.py"
DOCS_DIR = Path(os.environ.get("SUNKEN_TEMPLE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DUNGEONS_DIR = DOCS_DIR / "dungeons"
DOC = DUNGEONS_DIR / "sunken-temple-rework.md"
TRACKER = DUNGEONS_DIR / "dungeon-loot-vanilla.md"
# the unbuilt designs whose named items no look may borrow (HANDOFF section 3.4, rule b)
UNBUILT_DESIGN_GLOBS = ("sunken-temple-rework.md", "molten-core-*.md", "raid-loot-t1.md", "raid-sets-t1.md")
BWL_T2_DONORS = {19339, 19342}      # the T2 donor checklist's two BWL ids (rule b)
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "sunken_temple_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
QUEST_REWARDS_LOCK = TOOL_ROOT / "source" / "items" / "quest_rewards.lock"
CRAFTED_SETS = TOOL_ROOT / "lib" / "crafting_sets_data.py"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(LID, AWAKE, NIGHTMARE, CLOCK, BOLT, BOLT_LOOK, SHROUD, FADE, DREAM_SPENT, SEAL, LASH, CHAIN, BAND, UNBOUND,
 BOUND_AGAIN, TORC, WARD, FETISH, BLEED) = range(223140, 223159)
DECLARED = range(LID, BLEED + 1)
HM_SLICE = range(223140, 223180)
LIST_SLICE = range(223100, 223140)
RESERVATION = range(223100, 223200)
WHELP = 301386

APPLY_AURA = 6
DUMMY_EFFECT = 3
SCHOOL_DAMAGE = 2
AURA_DUMMY = 4
AURA_PERIODIC_DAMAGE = 3
AURA_MOD_STUN = 12
AURA_PROC_TRIGGER_SPELL = 42
AURA_SCHOOL_ABSORB = 69
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_HEALING_DONE_PERCENT = 136
AURA_PERIODIC_DUMMY = 226
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ALLY = 21
TARGET_UNIT_TARGET_ANY = 25
PASSIVE = 0x40
NO_ACTIVE_DEFENSE = 0x00200000
AURA_IS_DEBUFF = 0x04000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
DEFENSE_MAGIC, DEFENSE_MELEE = 1, 2
MECHANIC_BLEED = 15
SCHOOL_MASK_ALL = 127

DOC_TITLES = ("**Hard mode: Shade of Eranikus, Wake the Dreamer**", "**Hard mode: Atal'alarion, The Wardens Return**")
# the doc's stat words for the shapes' short ones
DOC_WORDS = {"CDH": "Cooldown Haste", "Proc": "Proc Chance"}
# sunken-temple-rework.md's two hard mode tables, copied: key -> (name, item_template class, subclass, InventoryType,
# the doc's primary (None on the rings and the necks), the doc's secondaries (Stamina left out)).
DOC_LIST = {
    "sunk_hm_the_dreamers_lid": ("The Dreamer's Lid", 4, 0, 12, "Intellect", ("Cooldown Haste",)),
    "sunk_hm_waking_nightmare": ("Waking Nightmare", 2, 10, 17, "Intellect", ("Crit",)),
    "sunk_hm_shroud_of_the_green_flight": ("Shroud of the Green Flight", 4, 1, 16, "Agility", ("Mastery",)),
    "sunk_hm_seal_of_the_first_chain": ("Seal of the First Chain", 4, 0, 11, None, ("Haste", "Mastery")),
    "sunk_hm_band_of_the_banished": ("Band of the Banished", 4, 0, 11, None, ("Versatility", "Cooldown Haste")),
    "sunk_hm_jailers_torc": ("Jailer's Torc", 4, 0, 2, None, ("Haste", "Cooldown Haste")),
    "sunk_hm_bloodletters_fetish": ("Bloodletter's Fetish", 4, 0, 2, None, ("Crit", "Proc Chance")),
}
# key -> (sockets, bonus): G25 A, one red socket on all but the trinket
SOCKETS = {
    "sunk_hm_waking_nightmare": ((Socket.RED,), 2874),              # +4 Crit
    "sunk_hm_shroud_of_the_green_flight": ((Socket.RED,), 3267),    # +4 Haste
    "sunk_hm_seal_of_the_first_chain": ((Socket.RED,), 3267),       # +4 Haste
    "sunk_hm_band_of_the_banished": ((Socket.RED,), 2874),          # +4 Crit
    "sunk_hm_jailers_torc": ((Socket.RED,), 3267),                  # +4 Haste
    "sunk_hm_bloodletters_fetish": ((Socket.RED,), 2874),           # +4 Crit
}
# key -> (budget_mult, extra_dps): HM_CASTER_TWO_HAND_MULT on the staff
MULTIPLIERS = {"sunk_hm_waking_nightmare": (0.5537, None)}
# key -> the look donor (verified live by test_type_and_slot_follow_the_look)
DONORS = {
    "sunk_hm_the_dreamers_lid": 13968,              # Eye of the Beast
    "sunk_hm_waking_nightmare": 1607,               # Soulkeeper
    "sunk_hm_shroud_of_the_green_flight": 20579,    # Green Dragonskin Cloak
    "sunk_hm_seal_of_the_first_chain": 12038,       # Lagrave's Seal
    "sunk_hm_band_of_the_banished": 17000,          # Band of the Wraith
    "sunk_hm_jailers_torc": 12025,                  # Selenium Chain
    "sunk_hm_bloodletters_fetish": 16309,           # Drakefire Amulet
}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "sunk_hm_the_dreamers_lid": (LID, SpellTrigger.USE, None),
    "sunk_hm_waking_nightmare": (NIGHTMARE, SpellTrigger.ON_EQUIP, "budget"),
    "sunk_hm_shroud_of_the_green_flight": (SHROUD, SpellTrigger.ON_EQUIP, None),
    "sunk_hm_seal_of_the_first_chain": (SEAL, SpellTrigger.ON_EQUIP, "budget"),
    "sunk_hm_band_of_the_banished": (BAND, SpellTrigger.ON_EQUIP, None),
    "sunk_hm_jailers_torc": (TORC, SpellTrigger.ON_EQUIP, "budget"),
    "sunk_hm_bloodletters_fetish": (FETISH, SpellTrigger.ON_EQUIP, "budget"),
}
SCRIPTS = {
    (LID, "spell_sunk_item_the_dreamers_lid"), (NIGHTMARE, "spell_sunk_item_waking_nightmare"),
    (CLOCK, "spell_sunk_item_waking_nightmare_whelp"), (SHROUD, "spell_sunk_item_shroud_of_the_green_flight"),
    (SEAL, "spell_sunk_item_seal_of_the_first_chain"), (LASH, "spell_sunk_item_lash_of_the_first_chain"),
    (BAND, "spell_sunk_item_band_of_the_banished"), (TORC, "spell_sunk_item_jailers_torc"),
    (WARD, "spell_sunk_item_jailers_ward"), (FETISH, "spell_sunk_item_bloodletters_fetish"),
}
# The payouts: spells a proc, a Use's end or a script casts.
PAYOUTS = (AWAKE, CLOCK, BOLT, BOLT_LOOK, FADE, DREAM_SPENT, LASH, CHAIN, UNBOUND, BOUND_AGAIN, WARD, BLEED)
# The damage payouts (the kit's payout_raw: never reflected, never miss).
DAMAGE = (BOLT, LASH, BLEED)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Maraudon hard mode test's constants): 0.3 x the 71
# Epic item's full stat points (84 at 81 over the hard mode ladder's primary ratio 1.0545: 79.66) x the slot multiplier
# x 0.1% of output per point, times HARD_MODE_EFFECT_BUDGET; heals and absorbs valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
FULL_POINTS_71 = 84 / 1.0545
MINOR = 0.5625                      # the trinket, the cloak, the rings and the necks
STAFF = 1.0                         # a two-hander
DPS = 2700.0
HPS = 4000.0
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
MELEE_ATTEMPTS = 1.3                # landed attacks a second ("attacks and damaging spells": the Maraudon Khan's)
HELPFUL_ATTEMPTS = 0.65             # landed helpful spells a second (the healer trinket pass)
CRIT_CHANCE = 0.20                  # the Rimeblade precedent


def _budget_share(slot: float) -> float:
    """The G-1 C budget as a share of output (0.020 on a minor slot, 0.036 on the staff)."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001


def _shape_words(name: str | None) -> tuple:
    if name is None:
        return ()
    return tuple(DOC_WORDS.get(word, word) for word in name.replace(" (Solo)", "").replace(" (Any)", "").split("/"))


def _table_rows(text: str, title: str) -> dict:
    """{item name: (type, slot, stats)} of the first table after `title` in `text` (bold or plain names)."""
    lines = text.split(title, 1)[1].splitlines()
    start = next(i for i, line in enumerate(lines) if line.startswith("|"))
    rows = {}
    for line in lines[start:]:
        if not line.startswith("|"):
            break
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 5 or cells[0] in ("Item", "---"):
            continue
        name = re.sub(r"\s*\(\d+\)$", "", cells[0].strip("*"))
        rows[name] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")))
    return rows


def _both_tables(text: str) -> dict:
    rows = {}
    for title in DOC_TITLES:
        rows.update(_table_rows(text, title))
    return rows


def _own_minted_entries() -> set:
    """The entries item_ids.lock holds for DOC_LIST's keys (none before the write run)."""
    return {int(f[0]) for f in (line.split() for line in ITEM_LOCK.read_text().splitlines())
            if len(f) > 1 and f[0].isdigit() and f[1] in DOC_LIST}


def _quest_reward_alters() -> set:
    return {int(line.split()[0]) for line in QUEST_REWARDS_LOCK.read_text().splitlines()
            if line[:1].isdigit()}


class SunkenTempleHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.others = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] not in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICE}
        cls.creatures = registry.load_class_file(
            CREATURES_FILE, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
            existing_creature_rows=id_blocks._AnyRows(),
            creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _amount(self, spell_id: int, index: int = 1) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _decl_effect(self, spell_id: int, n: int = 1):
        return self.spells[spell_id]["_spell"].effects[n - 1]

    def _effects(self, spell_id: int) -> list:
        return [e for e in self.spells[spell_id]["_spell"].effects if e is not None]

    def _attributes(self, spell_id: int) -> int:
        return int(self.spells[spell_id].get("attributes") or 0)

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("sunk_hm_")}
        self.assertEqual(all_hm, set(DOC_LIST))                 # exactly the seven
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "vanilla_hard_mode", key)     # G3 A
            self.assertIsNone(decl.base, key)                   # all new
            self.assertEqual(decl.like, DONORS[key], key)       # a stock look
            self.assertIsNot(decl.unique_equip, False, key)     # unique-equipped (automatic for an effect item)
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup
            self.assertNotIn("InventoryType", dict(decl.columns), key)   # the donor's slot

    def test_doc_stats(self):
        for key, (*_, primary, secondaries) in DOC_LIST.items():
            decl = self.decls[key]
            self.assertEqual(_shape_words(decl.primary), () if primary is None else (primary,), key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(secondaries), key)
            if primary is None:
                self.assertEqual(decl.primary_share, 0, key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set SUNKEN_TEMPLE_GEAR_DOCS_DIR)")
    def test_the_doc_tables(self):
        """The copied list above equals the hub's two hard mode tables (names and stats)."""
        rows = _both_tables(DOC.read_text())
        want = {name: tuple(([primary] if primary else []) + list(secondaries))
                for name, _, _, _, primary, secondaries in DOC_LIST.values()}
        self.assertEqual({name: row[2] for name, row in rows.items()}, want)

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set SUNKEN_TEMPLE_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Sunken Temple hard mode tables name the hub's seven with the same type, slot and
        stats."""
        rows = _both_tables(TRACKER.read_text().split("### Sunken Temple", 1)[1])
        self.assertEqual(set(rows), {name for name, *_ in DOC_LIST.values()})
        if DOC.is_file():
            self.assertEqual(rows, _both_tables(DOC.read_text()))

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            self.assertEqual((int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"])),
                             (item_class, subclass, inventory_type), key)

    def test_look_donors_are_free(self):
        """HANDOFF section 3.4: one look per item; never another declaration's base or look (every file of
        source/items: lists A, B and C included), a quest reward alter, one of this stage's stock entries, a crafted
        set's look, or one of the two BWL ids on the T2 donor checklist."""
        donors = set(DONORS.values())
        self.assertEqual(len(donors), len(DONORS))
        taken = {entry for d in self.others.values() for entry in (d.like, d.base) if entry is not None}
        self.assertFalse(donors & taken, "a donor another declaration looks like or owns")
        self.assertFalse(donors & _quest_reward_alters(), "a donor a quest reward alters")
        stage_stock = {d.base for key, d in self.others.items() if key.startswith("sunk_") and d.base is not None}
        self.assertFalse(donors & stage_stock, "a donor of the stage's stock entries")
        self.assertFalse(donors & BWL_T2_DONORS, "a BWL id on the T2 donor checklist")
        crafted = CRAFTED_SETS.read_text(encoding="utf-8")
        for donor in donors:
            self.assertNotRegex(crafted, rf"\b{donor}\b", donor)

    def test_look_donors_are_no_unbuilt_designs_item(self):
        """HANDOFF section 3.4 rule b: no donor is an item an unbuilt design keeps or uses as a donor (by name or
        entry); skipped without docs/."""
        docs = [Path(p) for pattern in UNBUILT_DESIGN_GLOBS for p in glob.glob(str(DUNGEONS_DIR / pattern))]
        if len(docs) < len(UNBUILT_DESIGN_GLOBS):
            self.skipTest("docs/ is not in this checkout (set SUNKEN_TEMPLE_GEAR_DOCS_DIR)")
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for path in docs:
            text = path.read_text(encoding="utf-8")
            for key, donor in DONORS.items():
                self.assertNotIn(str(rows[donor]["name"]).lower(), text.lower(), f"{key}: {path.name}")
                self.assertNotRegex(text, rf"\b{donor}\b", f"{key}: {path.name}")

    def test_names_are_free(self):
        """No other item carries the seven names. After the write run the pending SQL holds our own rows: the entries
        the lock mints for DOC_LIST are left out."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        own = _own_minted_entries()
        carriers = {}
        for entry, row in rows.items():
            if int(entry) not in own:
                carriers.setdefault(str(row.get("name", "")), set()).add(int(entry))
        for name, *_ in DOC_LIST.values():
            self.assertEqual(carriers.get(name, set()), set(), name)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, MULTIPLIERS)
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        self.assertNotIn("sunk_hm_the_dreamers_lid", socketed)     # trinkets never

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        self.assertFalse(set(DECLARED) & set(LIST_SLICE))
        self.assertEqual([int(c["entry"]) for c in self.creatures.creature_templates], [WHELP])
        self.assertEqual(self.creatures.spells, [])
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple_items", {"creature": {WHELP}}), [])

    def test_the_whelp_is_a_look(self):
        """301386: a look only (the Stratholme helper's columns), no script, no loot, no damage; the stock Nightmare
        Whelp's display (G14 A)."""
        row = self.creatures.creature_templates[0]
        self.assertEqual((row["name"], row["type"]), ("Nightmare Whelp", 2))
        self.assertEqual((row["lootid"], row["ScriptName"], row["AIName"], row["DamageModifier"]), (0, "", "", 0.0))
        self.assertTrue(int(row["unit_flags"]) & 0x2)               # NON_ATTACKABLE
        self.assertTrue(int(row["unit_flags"]) & 0x02000000)        # NOT_SELECTABLE
        self.assertEqual(int(row["faction"]), 35)
        models = {int(m["CreatureID"]): int(m["CreatureDisplayID"]) for m in self.creatures.creature_template_models}
        self.assertEqual(models, {WHELP: 621})

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_THE_DREAMERS_LID": LID, "SPELL_WIDE_AWAKE": AWAKE, "SPELL_WAKING_NIGHTMARE": NIGHTMARE,
            "SPELL_WAKING_NIGHTMARE_WHELP": CLOCK, "SPELL_NIGHTMARE_BOLT": BOLT, "SPELL_NIGHTMARE_BOLT_LOOK": BOLT_LOOK,
            "SPELL_SHROUD_OF_THE_GREEN_FLIGHT": SHROUD, "SPELL_FADE_INTO_THE_DREAM": FADE,
            "SPELL_DREAM_SPENT": DREAM_SPENT, "SPELL_SEAL_OF_THE_FIRST_CHAIN": SEAL,
            "SPELL_LASH_OF_THE_FIRST_CHAIN": LASH, "SPELL_FIRST_CHAIN": CHAIN, "SPELL_BAND_OF_THE_BANISHED": BAND,
            "SPELL_UNBOUND": UNBOUND, "SPELL_BOUND_AGAIN": BOUND_AGAIN, "SPELL_JAILERS_TORC": TORC,
            "SPELL_JAILERS_WARD": WARD, "SPELL_BLOODLETTERS_FETISH": FETISH, "SPELL_BLOODLETTING": BLEED,
            "NPC_NIGHTMARE_WHELP": WHELP,
        })
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        common = COMMON.read_text()
        self.assertIn(f"kSpellsSunkenTempleItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", common)
        self.assertIn(f"kSpellsHardModeEffects{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", common)
        self.assertIn(f"kCreaturesHardModeEffects{{ {WHELP}, {WHELP} }}", common)
        self.assertIn('#include "SunkenTempleItemsCommon.h"', self.header)     # the shared rules, not a copy
        for copied in ("struct CastStamp", "constexpr bool TakeRoll(", "struct PayoutTarget", "struct AllyTarget",
                       "struct HelpfulCast", "struct Place"):
            self.assertNotIn(copied, self.header, copied)
        # the one engine glue header (FX's): no file-static copies of its helpers
        self.assertIn('#include "SunkenTempleItemsEngine.h"', self.source)
        for glue in ("StateOf(", "AllyOf(", "CastOf(", "StampOf(", "NowMs(", "TierSpell(", "PlaceOf(", "StillThere(",
                     "SummonHelper(", "StrikeWithHelper(", "HelpfulOf("):
            self.assertNotRegex(self.source, rf"\n(static |inline )?\w[\w:<>]* {re.escape(glue)}", glue)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            LID: "The Dreamer's Lid", AWAKE: "Wide Awake", NIGHTMARE: "Waking Nightmare", CLOCK: "Waking Nightmare",
            BOLT: "Nightmare Bolt", BOLT_LOOK: "Nightmare Bolt", SHROUD: "Shroud of the Green Flight",
            FADE: "Fade into the Dream", DREAM_SPENT: "Dream Spent", SEAL: "Seal of the First Chain",
            LASH: "Lash of the First Chain", CHAIN: "First Chain", BAND: "Band of the Banished", UNBOUND: "Unbound",
            BOUND_AGAIN: "Bound Again", TORC: "Jailer's Torc", WARD: "Jailer's Ward", FETISH: "Bloodletter's Fetish",
            BLEED: "Bloodletting",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r'RegisterSpellScriptWithArgs\(\w+, "(\w+)"', self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_sunk_item_") for name in registered))
        self.assertIn("void AddSC_sunken_temple_hard_mode_items()", self.source)
        # the Shroud and the Band: one class, each with its own cut and lockout (G20 A)
        self.assertIn('RegisterSpellScriptWithArgs(spell_sunk_item_below_a_third, '
                      '"spell_sunk_item_shroud_of_the_green_flight",\n        SPELL_FADE_INTO_THE_DREAM, '
                      'SPELL_DREAM_SPENT);', self.source)
        self.assertIn('RegisterSpellScriptWithArgs(spell_sunk_item_below_a_third, '
                      '"spell_sunk_item_band_of_the_banished", SPELL_UNBOUND,\n        SPELL_BOUND_AGAIN);',
                      self.source)
        # no list effect script name is reused here
        fx_names = {r["ScriptName"] for r in self.reg.spell_script_names if int(r["spell_id"]) in LIST_SLICE}
        self.assertFalse(fx_names & registered)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_damage_and_absorb_come_from_potency(self):
        """G12 A: the bolt, the lash and the bleed a flat amount per item level (base potency only, rebase exempt, no
        spell power or attack power); the ward on spell power potency (absorb kind, not rebase exempt: the level's
        base line rides along)."""
        for spell_id, kind, potency in ((BOLT, "direct", 210.0), (LASH, "direct", 70.0), (BLEED, "periodic", 50.0)):
            effect = self._decl_effect(spell_id)
            self.assertEqual((effect.potency_kind, effect.base_potency, effect.sp_potency or 0, effect.ap_potency or 0),
                             (kind, potency, 0, 0), spell_id)
            self.assertTrue(effect.rebase_exempt, spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
        ward = self._decl_effect(WARD)
        self.assertEqual((ward.potency_kind, ward.sp_potency, ward.ap_potency or 0, ward.base_potency or 0),
                         ("absorb", 40.0, 0, 0))
        self.assertFalse(ward.rebase_exempt)
        # no other damage, heal or absorb
        for spell_id in DECLARED:
            if spell_id not in (BOLT, LASH, BLEED, WARD):
                for effect in self._effects(spell_id):
                    self.assertNotEqual(int(effect.type), SCHOOL_DAMAGE, spell_id)
                    self.assertNotIn(int(effect.apply_aura or 0), (AURA_PERIODIC_DAMAGE, AURA_SCHOOL_ABSORB), spell_id)
        # the defense types: the bolt magic, the lash and the bleed melee class
        self.assertEqual({spell_id: int(self._raw(spell_id)["DefenseType"]) for spell_id in DAMAGE},
                         {BOLT: DEFENSE_MAGIC, LASH: DEFENSE_MELEE, BLEED: DEFENSE_MELEE})

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + (LID,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in DAMAGE:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & ALWAYS_HIT, spell_id)
        # the hit procs take no triggered spells (Blizzard's ticks roll nothing); the TAKEN rows take a boss's
        # triggered hits (TRIGGERED_CAN_PROC)
        for spell_id, row in self.procs.items():
            want = 0x2 if spell_id in (SHROUD, BAND) else 0
            self.assertEqual(int(row["AttributesMask"]), want, spell_id)

    def test_triggered_spells_have_a_range(self):
        for spell_id in (BOLT, BOLT_LOOK, LASH, WARD, BLEED):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)   # at another unit
        for spell_id in (LID, AWAKE, NIGHTMARE, CLOCK, SHROUD, FADE, DREAM_SPENT, SEAL, CHAIN, BAND, UNBOUND,
                         BOUND_AGAIN, TORC, FETISH):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)   # on the wearer

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw.get("Description_Lang_enUS", ""), spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertEqual(self._description(LID), "You fall asleep for $d, taking $s1% less damage. When you wake, your "
                         "damage and healing done are increased by $223141s1% for $223141d.")
        self.assertIn("Your damaging spells have a chance to call a Nightmare Whelp that attacks your target for",
                      self._description(NIGHTMARE))
        self.assertIn("Shadow damage every $223143t1 sec for $223143d.", self._description(NIGHTMARE))
        self.assertTrue(self._description(SHROUD).startswith("When a hit leaves you below $s1% health, you fade into "
                                                             "the Dream, taking $223147s1% less damage for $223147d."))
        self.assertIn("Your attacks and damaging spells have a chance to lash the target with a chain for",
                      self._description(SEAL))
        self.assertIn("Each lash within $223151d of the last hits $223151s1% harder, up to 3 times.",
                      self._description(SEAL))
        self.assertTrue(self._description(BAND).startswith("When a hit leaves you below $s1% health, you become "
                                                           "Unbound, taking $223153s1% less damage for $223153d."))
        self.assertIn("Your helpful spells have a chance to bind the target in a ward that absorbs",
                      self._description(TORC))
        self.assertIn("Your critical hits make the target bleed for", self._description(FETISH))
        self.assertIn("every $223158t1 sec for $223158d. It does not stack.", self._description(FETISH))
        # typed numbers never, except the caps (a CumulativeAura column has no token) and the lockout's minutes
        for spell_id in DECLARED:
            self.assertNotRegex(self._raw(spell_id).get("Description_Lang_enUS", ""), r"(?<![$\w.])\d+(?: sec| yd|%)",
                                spell_id)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {NIGHTMARE, SHROUD, SEAL, BAND, TORC, FETISH})
        want = {
            NIGHTMARE: (0x11000, 0x1, 0x2, 0x3, 20.0, 20000),       # landed damaging spells (U12 A)
            SHROUD: (0x100000, 0x0, 0x0, 0x0, 100.0, 0),            # any damage taken, no phase mask
            SEAL: (0x11154, 0x1, 0x2, 0x3, 20.0, 3000),             # landed attacks and damaging spells
            BAND: (0x100000, 0x0, 0x0, 0x0, 100.0, 0),
            TORC: (0x4400, 0x6, 0x2, 0x3, 20.0, 10000),             # landed helpful spells (G8 A)
            FETISH: (0x11154, 0x1, 0x2, 0x2, 100.0, 6000),          # landed critical attacks and spells (G18 A)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items).
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 6)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    # --- the items -----------------------------------------------------------------------------------------------

    def test_the_dreamers_lid_is_positive_and_bots_press_it(self):
        """G21 A: a self Use, off the GCD, 2 min, positive with an APPLY_AURA effect (SpellInfo::_IsPositiveEffect: no
        AURA_IS_DEBUFF; MOD_DAMAGE_PERCENT_TAKEN with a negative amount reads positive; a MOD_STUN reads negative only
        as a lone effect 1, and here it is effect 2), so UseTrinketAction considers it; the damage-taken cut makes
        IsDefensiveTankEffect class it defensive, so a bot presses it at or below LowHealth only (HM-Q1 A, user
        2026-12-18). The sleep: no mechanic (no
        diminishing return, no immunity), NO_AURA_CANCEL; one spell for every tier (G23). The raise on waking from the
        event queue, after an expiry only."""
        lid = self.spells[LID]
        self.assertFalse(self._attributes(LID) & (AURA_IS_DEBUFF | PASSIVE))
        self.assertTrue(self._attributes(LID) & NO_AURA_CANCEL)
        effects = self._effects(LID)
        self.assertEqual(len(effects), 2)
        self.assertTrue(all(int(e.type) == APPLY_AURA for e in effects))
        cut, sleep = self._effect(LID, 1), self._effect(LID, 2)
        self.assertEqual((cut["apply_aura"], self._amount(LID, 1), cut["misc_value"], cut["implicit_target_a"]),
                         (AURA_MOD_DAMAGE_PERCENT_TAKEN, -90, SCHOOL_MASK_ALL, TARGET_UNIT_CASTER))
        self.assertEqual((sleep["apply_aura"], sleep["implicit_target_a"], sleep["mechanic"]),
                         (AURA_MOD_STUN, TARGET_UNIT_CASTER, 0))
        self.assertEqual(int(lid.get("mechanic") or 0), 0)
        self.assertEqual(int(lid.get("dispel") or 0), 0)     # an enemy cannot purge it
        raw = self._raw(LID)
        self.assertEqual((raw["StartRecoveryTime"], raw["StartRecoveryCategory"], lid["cooldown_ms"],
                          lid["duration_ms"]), (0, 0, 120000, 2000))
        awake = self.spells[AWAKE]
        self.assertEqual(awake["duration_ms"], 10000)
        done, healing = self._effect(AWAKE, 1), self._effect(AWAKE, 2)
        self.assertEqual((done["apply_aura"], self._amount(AWAKE, 1), done["misc_value"]),
                         (AURA_MOD_DAMAGE_PERCENT_DONE, 45, SCHOOL_MASK_ALL))
        self.assertEqual((healing["apply_aura"], self._amount(AWAKE, 2)), (AURA_MOD_HEALING_DONE_PERCENT, 45))
        self.assertFalse(self._attributes(AWAKE) & AURA_IS_DEBUFF)
        script = self._script("spell_sunk_item_the_dreamers_lid")
        for rule in ("GetRemoveMode() != AURA_REMOVE_BY_EXPIRE", "wearer->m_Events.AddEventAtOffset(",
                     "LidRaises(true, wearer->IsAlive(), StillThere(wearer, place))",
                     "wearer->CastSpell(wearer, SPELL_WIDE_AWAKE, true)", "AfterEffectRemove",
                     "SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN, AURA_EFFECT_HANDLE_REAL"):
            self.assertIn(rule, script)
        # the raise is never cast inside the removal (build LESSONS K1): only from the event queue
        self.assertLess(script.index("AddEventAtOffset"), script.index("CastSpell"))

    def test_waking_nightmare(self):
        """G14 A: a flat chance with an internal cooldown longer than the whelp's life; the clock on the wearer every
        2 sec for 10 sec; the whelp (301386) a look on FX's helper engine; the bolt the wearer's."""
        self.assertTrue(self._attributes(NIGHTMARE) & PASSIVE)
        trigger = self._effect(NIGHTMARE)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (AURA_PROC_TRIGGER_SPELL, CLOCK))
        clock = self._effect(CLOCK)
        self.assertEqual((self.spells[CLOCK]["duration_ms"], clock["apply_aura"], clock["amplitude"],
                          clock["implicit_target_a"]), (10000, AURA_PERIODIC_DUMMY, 2000, TARGET_UNIT_CASTER))
        self.assertGreater(self.procs[NIGHTMARE]["Cooldown"], self.spells[CLOCK]["duration_ms"])
        self.assertEqual((self._effect(BOLT)["type"], self._effect(BOLT)["implicit_target_a"]),
                         (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual((self._effect(BOLT_LOOK)["type"], self._effect(BOLT_LOOK)["implicit_target_a"]),
                         (DUMMY_EFFECT, TARGET_UNIT_TARGET_ANY))
        self.assertEqual(float(self._raw(BOLT)["Speed"]), float(self._raw(BOLT_LOOK)["Speed"]))  # land together
        self.assertEqual(int(self.spells[BOLT]["school"]), 32)          # Shadow
        check = self._script("spell_sunk_item_waking_nightmare")
        for rule in ("EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),",
                     "StateOf(wearer, eventInfo.GetActionTarget())", "PreventDefaultAction()",
                     "TierSpell(GetSpellInfo(), SPELL_WAKING_NIGHTMARE_WHELP)",
                     "GetScript<spell_sunk_item_waking_nightmare_whelp>(kWhelpScript)", "script->Call()"):
            self.assertIn(rule, check)
        whelp = self._script("spell_sunk_item_waking_nightmare_whelp")
        for rule in ("SummonHelper(wearer, NPC_NIGHTMARE_WHELP, HelperLifeMs(GetMaxDuration()))",
                     "StrikeWithHelper(GetTarget(), _whelp, _place, SPELL_NIGHTMARE_BOLT_LOOK,",
                     "TierSpell(GetSpellInfo(), SPELL_NIGHTMARE_BOLT)", "SPELL_AURA_PERIODIC_DUMMY"):
            self.assertIn(rule, whelp)
        rule = self.header.split("constexpr bool EnemyHitRolls(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("WearersOwnCast(cast)", "PayoutReaches(victim)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("PayoutReaches"), rule.index("TakeRoll"))   # filters first (RKG-R m2)

    def test_below_a_third(self):
        """The Shroud and the Band (G20 A): a passive DUMMY whose amount is the 33% threshold; each its own cut and its
        own 2 min lockout, a visible debuff nobody can cancel or dispel; one class, the cut and the lockout as
        arguments."""
        for equip, cut, cut_pct, cut_ms, lockout in ((SHROUD, FADE, -80, 3000, DREAM_SPENT),
                                                     (BAND, UNBOUND, -40, 6000, BOUND_AGAIN)):
            self.assertTrue(self._attributes(equip) & PASSIVE, equip)
            threshold = self._effect(equip)
            self.assertEqual((threshold["apply_aura"], self._amount(equip), threshold["implicit_target_a"]),
                             (AURA_DUMMY, 33, TARGET_UNIT_CASTER), equip)
            effect = self._effect(cut)
            self.assertEqual((effect["apply_aura"], self._amount(cut), effect["misc_value"],
                              effect["implicit_target_a"], self.spells[cut]["duration_ms"]),
                             (AURA_MOD_DAMAGE_PERCENT_TAKEN, cut_pct, SCHOOL_MASK_ALL, TARGET_UNIT_CASTER, cut_ms), cut)
            self.assertFalse(self._attributes(cut) & AURA_IS_DEBUFF, cut)          # a visible buff
            self.assertEqual(self.spells[lockout]["duration_ms"], 120000, lockout)
            self.assertTrue(self._attributes(lockout) & AURA_IS_DEBUFF, lockout)
            self.assertTrue(self._attributes(lockout) & NO_AURA_CANCEL, lockout)
            self.assertEqual(int(self.spells[lockout].get("dispel") or 0), 0, lockout)
        script = self._script("spell_sunk_item_below_a_third")
        for rule in ("GetEffect(EFFECT_0)", "HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), "
                     "threshold->GetAmount())", "wearer->HasAura(_lockoutId)", "BelowAThirdFires(state)",
                     "PreventDefaultAction()", "wearer->CastSpell(wearer, _lockoutId, true)",
                     "wearer->CastSpell(wearer, _cutId, true, nullptr, aurEff)", "EFFECT_0, SPELL_AURA_DUMMY"):
            self.assertIn(rule, script)
        self.assertLess(script.index("_lockoutId, true)"), script.index("_cutId, true,"))

    def test_seal_of_the_first_chain(self):
        """G19 A: chance plus internal cooldown on attacks and damaging spells; the lash Physical (armor applies), a
        melee class hit with no active defense; the step a visible buff on the wearer, 10 sec, 3 stacks, +50% a
        step."""
        self.assertTrue(self._attributes(SEAL) & PASSIVE)
        trigger = self._effect(SEAL)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (AURA_PROC_TRIGGER_SPELL, LASH))
        hit, beam = self._effect(LASH, 1), self._effect(LASH, 2)
        self.assertEqual((hit["type"], hit["implicit_target_a"]), (SCHOOL_DAMAGE, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual((beam["type"], beam["apply_aura"], beam["implicit_target_a"]),
                         (APPLY_AURA, AURA_DUMMY, TARGET_UNIT_TARGET_ENEMY))
        self.assertEqual(int(self.spells[LASH]["school"]), 1)           # Physical
        self.assertEqual(int(self.spells[LASH].get("mechanic") or 0), 0)    # no bleed: armor applies
        self.assertTrue(self._attributes(LASH) & NO_ACTIVE_DEFENSE)
        self.assertNotEqual(int(self._raw(LASH)["SpellVisualID_1"]), 12293)  # not the build's Spear Chain Beam
        step = self._effect(CHAIN)
        self.assertEqual((self.spells[CHAIN]["duration_ms"], step["apply_aura"], self._amount(CHAIN),
                          step["implicit_target_a"], int(self._raw(CHAIN)["CumulativeAura"])),
                         (10000, AURA_DUMMY, 50, TARGET_UNIT_CASTER, 3))
        self.assertFalse(self._attributes(CHAIN) & AURA_IS_DEBUFF)
        seal = self._script("spell_sunk_item_seal_of_the_first_chain")
        for rule in ("EnemyHitRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),",
                     "AfterEffectProc", "TierSpell(GetSpellInfo(), SPELL_FIRST_CHAIN)"):
            self.assertIn(rule, seal)
        self.assertNotIn("PreventDefaultAction", seal)          # the data's lash lands first
        lash = self._script("spell_sunk_item_lash_of_the_first_chain")
        for rule in ("BeforeCast", "GetStackAmount()", "chain->GetEffect(EFFECT_0)", "StackAmount",
                     "SetHitDamage(LashDamage(GetHitDamage(), SealBonusPct(_stacks, _stepPct, _maxStacks)))"):
            self.assertIn(rule, lash)

    def test_jailers_torc(self):
        """G8 A: "your helpful spells" with the ally filter, then one roll; the ward on the ally, every school, 10 sec,
        the spell power part added by the script (the engine adds none to an absorb)."""
        self.assertTrue(self._attributes(TORC) & PASSIVE)
        trigger = self._effect(TORC)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (AURA_PROC_TRIGGER_SPELL, WARD))
        ward = self._effect(WARD)
        self.assertEqual((ward["type"], ward["apply_aura"], ward["misc_value"], ward["implicit_target_a"],
                          self.spells[WARD]["duration_ms"]),
                         (APPLY_AURA, AURA_SCHOOL_ABSORB, SCHOOL_MASK_ALL, TARGET_UNIT_TARGET_ALLY, 10000))
        self.assertEqual(int(self.spells[WARD].get("dispel") or 0), 0)
        self.assertGreater(self._effect(WARD)["_potency"]["sp_coefficient"], 0)
        check = self._script("spell_sunk_item_jailers_torc")
        self.assertIn("WardRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(wearer, eventInfo),", check)
        self.assertIn("AllyOf(wearer, eventInfo.GetActionTarget())", check)
        rule = self.header.split("constexpr bool WardRolls(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("IsHelpfulCast(helpful)", "AllyReaches(ally)", "TakeRoll(rolled, now)"):
            self.assertIn(part, rule)
        self.assertLess(rule.index("AllyReaches"), rule.index("TakeRoll"))
        ward_script = self._script("spell_sunk_item_jailers_ward")
        for rule in ("canBeRecalculated = false", "WardAbsorb(amount, spellInfo->Effects[aurEff->GetEffIndex()]."
                     "BonusMultiplier,", "wearer->SpellBaseHealingBonusDone(spellInfo->GetSchoolMask())",
                     "EFFECT_0,\n            SPELL_AURA_SCHOOL_ABSORB"):
            self.assertIn(rule, ward_script)

    def test_bloodletters_fetish(self):
        """G18 A: landed critical direct hits of attacks and damaging spells, 100% with an internal cooldown; the bleed
        Physical with the bleed mechanic (no armor on its ticks), every 2 sec for 6 sec, no stacks (a new one
        refreshes)."""
        self.assertTrue(self._attributes(FETISH) & PASSIVE)
        trigger = self._effect(FETISH)
        self.assertEqual((trigger["apply_aura"], trigger["trigger_spell"]), (AURA_PROC_TRIGGER_SPELL, BLEED))
        bleed = self.spells[BLEED]
        effect = self._effect(BLEED)
        self.assertEqual((effect["apply_aura"], effect["amplitude"], effect["mechanic"], effect["implicit_target_a"],
                          bleed["duration_ms"], int(bleed["mechanic"]), int(bleed["school"])),
                         (AURA_PERIODIC_DAMAGE, 2000, MECHANIC_BLEED, TARGET_UNIT_TARGET_ENEMY, 6000, MECHANIC_BLEED,
                          1))
        self.assertEqual(int(self._raw(BLEED).get("CumulativeAura", 0) or 0), 0)
        self.assertEqual(int(bleed.get("dispel") or 0), 0)
        self.assertEqual(self.procs[FETISH]["Cooldown"], bleed["duration_ms"])    # one bleed never overlaps the next
        check = self._script("spell_sunk_item_bloodletters_fetish")
        self.assertIn("FetishRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),", check)
        self.assertIn("eventInfo.GetHitMask())", check)
        rule = self.header.split("constexpr bool FetishRolls(", 1)[1].split("\n    }\n", 1)[0]
        self.assertLess(rule.index("IsCriticalHit(hitMask)"), rule.index("EnemyHitRolls("))

    def test_the_haunting_mark_skip(self):
        """The Seal's lash is a direct melee class hit; IsItemSpell names it (and every tier copy) for INT's skip in
        haunted_set_bonuses.cpp."""
        rule = self.header.split("constexpr bool IsItemSpell(", 1)[1].split("\n    }\n", 1)[0]
        for part in ("IsDeclared(spellId)", "ItemSpellCopies::kCopies", "IsDeclared(copy.base)"):
            self.assertIn(part, rule)

    # --- the tiers -----------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The four scaled families: the potencies grow on the primary ratio; the step, the stacks, the durations and
        the internal cooldowns stay. The Lid, the Shroud and the Band are not scaled (G22 A, G23): no copies."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        families = {NIGHTMARE: {NIGHTMARE, CLOCK, BOLT}, SEAL: {SEAL, LASH, CHAIN}, TORC: {TORC, WARD},
                    FETISH: {FETISH, BLEED}}
        for root, family in families.items():
            self.assertEqual(set(index.family(root)), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        # the hard mode ladder's ratios (the Maraudon test's, from the replayed itemization tables)
        tiers = ((1.0545, 1.3667), (1.1091, 1.8444), (1.2545, 2.5111))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio in tiers:
            copies = {}
            for root in families:
                copies.update(item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test",
                                                             rating_ratio))
            self.assertAlmostEqual(copies[BOLT].effects[0].base_potency, 210.0 * ratio)
            self.assertEqual(copies[NIGHTMARE].effects[0].trigger_spell, remap[CLOCK])
            self.assertEqual((copies[CLOCK].duration_ms, copies[CLOCK].effects[0].amplitude), (10000, 2000), ratio)
            self.assertAlmostEqual(copies[LASH].effects[0].base_potency, 70.0 * ratio)
            self.assertEqual(copies[SEAL].effects[0].trigger_spell, remap[LASH])
            self.assertEqual((copies[CHAIN].effects[0].base_points + 1, copies[CHAIN].duration_ms), (50, 10000), ratio)
            self.assertAlmostEqual(copies[WARD].effects[0].sp_potency, 40.0 * ratio)
            self.assertEqual(copies[WARD].duration_ms, 10000, ratio)
            self.assertEqual(copies[TORC].effects[0].trigger_spell, remap[WARD])
            self.assertAlmostEqual(copies[BLEED].effects[0].base_potency, 50.0 * ratio)
            self.assertEqual((copies[BLEED].duration_ms, copies[BLEED].effects[0].amplitude), (6000, 2000), ratio)
            self.assertEqual(copies[FETISH].effects[0].trigger_spell, remap[BLEED])
        for root in (LID, SHROUD, BAND):
            self.assertIsNone(self.decls[next(k for k, v in ITEM_SPELLS.items() if v[0] == root)].spells[0].scale)

    # --- the sizing ----------------------------------------------------------------------------------------------

    def _value(self, spell_id: int) -> float:
        """The level 60 value of the spell's first effect (an absorb at SIZING_SP spell power)."""
        resolved = self._effect(spell_id)["_potency"]
        return resolved["level60_value"] + resolved["sp_coefficient"] * SIZING_SP

    def _every(self, spell_id: int, attempts: float) -> float:
        row = self.procs[spell_id]
        return row["Cooldown"] / 1000 + 1 / (row["Chance"] / 100 * attempts)

    def test_hard_mode_sizing(self):
        """G-1 C: each effect worth HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within
        10% (the effects module docstring, Sizing)."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        minor, staff = _budget_share(MINOR), _budget_share(STAFF)
        # the Lid: 2 sec of output lost asleep, then the raise for its duration, every cooldown (the cut not counted)
        use_s = self.spells[LID]["cooldown_ms"] / 1000
        lid = (self._amount(AWAKE) / 100 * self.spells[AWAKE]["duration_ms"] / 1000
               - self.spells[LID]["duration_ms"] / 1000) / use_s
        # Waking Nightmare: 5 bolts a whelp
        bolts = self.spells[CLOCK]["duration_ms"] // self._effect(CLOCK)["amplitude"]
        self.assertEqual(bolts, 5)
        nightmare = bolts * self._value(BOLT) / self._every(NIGHTMARE, SPELL_ATTEMPTS) / DPS
        # the Shroud and the Band: the cut's share of the damage taken, if it rings every lockout
        shroud = -self._amount(FADE) / 100 * (self.spells[FADE]["duration_ms"] / 1000) / 120
        band = -self._amount(UNBOUND) / 100 * (self.spells[UNBOUND]["duration_ms"] / 1000) / 120
        # the Seal: the steps' steady state (a lash within the step's 10 sec of the last adds one, else back to none)
        every = self._every(SEAL, MELEE_ATTEMPTS)
        gap = self.spells[CHAIN]["duration_ms"] / 1000 - self.procs[SEAL]["Cooldown"] / 1000
        chained = 1 - math.exp(-gap * self.procs[SEAL]["Chance"] / 100 * MELEE_ATTEMPTS)
        stacks = int(self._raw(CHAIN)["CumulativeAura"])
        shares = [(1 - chained) * chained ** s for s in range(stacks)] + [chained ** stacks]
        self.assertAlmostEqual(sum(shares), 1.0)
        mean = sum(share * (1 + self._amount(CHAIN) / 100 * s) for s, share in enumerate(shares))
        seal = self._value(LASH) * mean / every / DPS
        # the Torc: a ward every so often, fully spent
        torc = self._value(WARD) / self._every(TORC, HELPFUL_ATTEMPTS) / HPS
        # the Fetish: 3 ticks a bleed; crits are 20% of the landed attacks
        ticks = self.spells[BLEED]["duration_ms"] // self._effect(BLEED)["amplitude"]
        self.assertEqual(ticks, 3)
        fetish = ticks * self._value(BLEED) / self._every(FETISH, MELEE_ATTEMPTS * CRIT_CHANCE) / DPS
        for name, got, share in (("The Dreamer's Lid", lid, minor), ("Waking Nightmare (5 bolts)", nightmare, staff),
                                 ("Shroud of the Green Flight", shroud, minor),
                                 ("Seal of the First Chain (the steps)", seal, minor),
                                 ("Band of the Banished", band, minor), ("Jailer's Torc", torc, minor),
                                 ("Bloodletter's Fetish", fetish, minor)):
            self.assertLessEqual(abs(got / share - 1.0), SIZING_TOLERANCE, f"{name}: {got:.4f} against {share:.4f}")

    def test_round_visible_numbers(self):
        """Chances, cuts, the raise and the step in multiples of 5; no potency below 3."""
        for row in self.procs.values():
            self.assertEqual(row["Chance"] % 5, 0, row["SpellId"])
        for spell_id in (LID, AWAKE, FADE, UNBOUND, CHAIN):
            self.assertEqual(self._amount(spell_id) % 5, 0, spell_id)
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency, effect.base_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestIsItemSpell", "TestEnemyHitRolls", "TestLidSleepThenRaise", "TestBelowAThird",
                     "TestSealSteps", "TestWardRolls", "TestFetishRolls"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
