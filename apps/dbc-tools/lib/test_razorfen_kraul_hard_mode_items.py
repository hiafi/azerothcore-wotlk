"""
The Razorfen Kraul hard mode items (the Razorfen Kraul gear stage, RKG-HM: Charlga Razorflank's three, The Plagued
Well): source/items/razorfen_kraul_hard_mode.py, their effects in source/items/razorfen_kraul_hard_mode_effects.py and
the scripts in modules/mod-dungeon-bosses (src/RazorfenKraul/razorfen_kraul_hard_mode_items.cpp,
RazorfenKraulHardModeItemsLogic.h). No creature (the well is a ground look; 301365 stays spare).

Checks:
  - the list: the dungeon doc's hard mode rows (docs/dungeons/razorfen-kraul-rework.md ## Loot, "Hard mode: Charlga
    Razorflank, The Plagued Well"; copied below because docs/ is not in every checkout: set
    RAZORFEN_KRAUL_GEAR_DOCS_DIR to a docs/ checkout to compare them from a worktree), the tracker
    (docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul") agrees, all new on the hard mode ladder, Bind on
    Pickup, unique-equipped, a stock look of the doc's type and slot, the doc's primary and secondaries, the names free
    in item_template (our own minted entries and the build's not equippable trigger Vial excepted), the sockets (G15 A:
    red on the Jawbone, blue on the Bulwark), the declared multipliers, and every shape stat on every materialized tier;
  - the effect spells sit in the `razorfen_kraul_items` reservation's hard mode slice, the C++ header names the same
    ids, every scripted_by() name is a script razorfen_kraul_hard_mode_items.cpp registers (`spell_rfk_item_`);
  - each item carries its spell with the right trigger; the Jawbone scaled ("budget"), the Bulwark and the Vial one
    spell for every tier;
  - damage comes from potency, every triggered spell has a range, every tooltip placeholder is expanded,
    EquippedItemClass -1, payouts never proc, every proc aura has an explicit spell_proc row that passes the
    spell_proc lint (generate's spell lints do not run under --only items), the Jawbone reads "your damaging spells"
    as the Volatile Flask does (U12 A: the same type and phase masks, once FX's file is on hand);
  - the Vial's Use is a positive spell the bots press (no debuff attribute, no negative effect, nothing naming the
    burn) and its burn cannot be dodged (no dispel type, NO_IMMUNITIES, NO_AURA_CANCEL, its own aura);
  - the numbers (G9, G12, G15, G16 A) and the scripts' rules (one roll per cast before the payout rule, payouts on
    enemies in combat only, the well's sight from the well, the one-well rule written after the well opened, the burn
    cast from the wearer's event queue, never inside the aura callback);
  - the tier copies: the well's tick grows on the primary ratio; its duration, tick, radius stay;
  - the sizing (the Zul'Gurub G-1 C method): the well and Swollen worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat
    budget their 0.7 discount removed, within 10%; the Vial between 1.0 and 1.3 of it (the burn's premium).

Every check passes before and after the write run (RB-109): nothing reads a minted id, a copy id or a lock's tail.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_hard_mode_items.py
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

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, School  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "RazorfenKraulHardModeItemsLogic.h"
SCRIPT = MODULE_DIR / "razorfen_kraul_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "razorfen_kraul_hard_mode_items_test.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
DOCS_DIR = Path(os.environ.get("RAZORFEN_KRAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "razorfen-kraul-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "razorfen_kraul_hard_mode_effects.py"
ITEM_LOCK = TOOL_ROOT / "source" / "items" / "item_ids.lock"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(JAWBONE, WELL, BULWARK, SWOLLEN, VIAL, BURN) = range(218690, 218696)
DECLARED = range(JAWBONE, BURN + 1)
HM_SLICE = range(218690, 218720)
FX_SLICE = range(218660, 218690)
RESERVATION = range(218660, 218760)

SCHOOL_DAMAGE = 2
APPLY_AURA = 6
TRIGGER_SPELL = 64
PERSISTENT_AREA_AURA = 27
DUMMY_AURA = 4
PERIODIC_DAMAGE = 3
PROC_TRIGGER_SPELL_AURA = 42
MOD_SCALE = 61
MOD_DAMAGE_PERCENT_DONE = 79
MOD_DAMAGE_PERCENT_TAKEN = 87
PERIODIC_DAMAGE_PERCENT = 89
TARGET_UNIT_CASTER = 1
TARGET_DEST_DYNOBJ_ENEMY = 28
TARGET_DEST_DEST = 87
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
CANT_CRIT = 0x20000000
SUPPRESS_CASTER_PROCS = 0x00010000
SUPPRESS_TARGET_PROCS = 0x00020000

HM_TITLE = "**Hard mode: Charlga Razorflank, The Plagued Well**"
# razorfen-kraul-rework.md ## Loot, the hard mode table, copied: key -> (name, item_template class, subclass,
# InventoryType, the doc's stats in order (Stamina left out)).
DOC_LIST = {
    "rfk_hm_jawbone_of_the_risen_crone": ("Jawbone of the Risen Crone", 2, 10, 17, ("Intellect", "Crit", "Haste")),
    "rfk_hm_bulwark_of_the_boar_god": ("Bulwark of the Boar God", 4, 6, 14, ("Strength", "Block", "Mastery")),
    "rfk_hm_vial_of_tainted_blood": ("Vial of Tainted Blood", 4, 0, 12, ("Crit", "Haste")),
}
# the doc's words -> the shape names' words
SHAPE_WORDS = {"Proc Chance": "Proc", "Cooldown Haste": "CDH"}
NO_PRIMARY = {"rfk_hm_vial_of_tainted_blood"}       # a generic trinket: the list gives it no primary
# key -> (sockets, bonus): G15 A, red +4 Crit on the Jawbone, blue +4 Block on the Bulwark, none on the Vial
SOCKETS = {
    "rfk_hm_jawbone_of_the_risen_crone": ((Socket.RED,), 2874),
    "rfk_hm_bulwark_of_the_boar_god": ((Socket.BLUE,), 2972),
}
# key -> (budget_mult, extra_dps): the Blackrock / Scarlet Monastery hard mode constants
MULTIPLIERS = {
    "rfk_hm_jawbone_of_the_risen_crone": (0.5537, None),    # HM_CASTER_TWO_HAND_MULT
    "rfk_hm_bulwark_of_the_boar_god": (0.6, None),          # HM_SOCKETED_THIN_MULT
}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "rfk_hm_jawbone_of_the_risen_crone": (JAWBONE, SpellTrigger.ON_EQUIP, "budget"),
    "rfk_hm_bulwark_of_the_boar_god": (BULWARK, SpellTrigger.ON_EQUIP, None),
    "rfk_hm_vial_of_tainted_blood": (VIAL, SpellTrigger.USE, None),
}
SCRIPTS = {
    (JAWBONE, "spell_rfk_item_jawbone_of_the_risen_crone"), (WELL, "spell_rfk_item_tainted_well"),
    (VIAL, "spell_rfk_item_vial_of_tainted_blood"),
}
# The payouts: spells cast by a proc or a script, at others or on the wearer, and the Use itself.
PAYOUTS = (WELL, SWOLLEN, VIAL, BURN)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Dire Maul and Wailing Caverns hard mode tests'
# constants): 0.3 x the 71 Epic item's full stat points (84 at 81 over the hard mode ladder's primary ratio 1.0545:
# 79.66) x the slot multiplier x 0.1% of output per point x the reference output, times HARD_MODE_EFFECT_BUDGET;
# payouts valued at 1,160 spell power, level 60.
SIZING_SP = 1160.0
FULL_POINTS_71 = 84 / 1.0545
MAJOR, MINOR = 1.0, 0.5625          # the staff / the shield and the trinket
DPS = 2700.0
SIZING_TOLERANCE = 0.10
SPELL_ATTEMPTS = 2 / 3              # damaging spells a second (the Zul'Gurub rate)
BLOCKS_PER_S = 0.3                  # a level 60 shield tank's blocks a second over a dungeon (boss swings and packs)
VIAL_PREMIUM = (1.0, 1.3)           # the Vial against its budget: the burn buys a premium (module docstring, Sizing)


def _budget_share(slot: float) -> float:
    """The G-1 C budget as a share of output (0.036 on a two-hander, 0.020 on a minor slot)."""
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").split("/"))


def _doc_words(stats: tuple) -> tuple:
    return tuple(SHAPE_WORDS.get(s, s) for s in stats)


def _hard_mode_rows(text: str) -> dict:
    """{item name: (type, slot, stats, effect)} of the hard mode table under HM_TITLE in `text`."""
    section = text.split(HM_TITLE, 1)[1].split("\n\n", 2)[1]
    rows = {}
    for line in section.splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) >= 5 and cells[0].startswith("**"):
            rows[cells[0].strip("*")] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")), cells[4])
    return rows


def _own_minted_entries() -> set:
    """The entries item_ids.lock holds for DOC_LIST's keys (none before the write run)."""
    return {int(f[0]) for f in (line.split() for line in ITEM_LOCK.read_text().splitlines())
            if len(f) > 1 and f[0].isdigit() and f[1] in DOC_LIST}


class RazorfenKraulHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in HM_SLICE}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICE}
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

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("rfk_hm_")}
        self.assertEqual(all_hm, set(DOC_LIST))                 # exactly the three
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "vanilla_hard_mode", key)
            self.assertIsNone(decl.base, key)                   # all new
            self.assertIsNotNone(decl.like, key)                # a stock look
            self.assertIsNot(decl.unique_equip, False, key)     # unique-equipped (automatic for an effect item)
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup

    def test_doc_stats(self):
        for key, (_, _, _, _, stats) in DOC_LIST.items():
            decl = self.decls[key]
            words = _doc_words(stats)
            if key in NO_PRIMARY:                               # no primary: every stat is a secondary
                self.assertIsNone(decl.primary, key)
                self.assertEqual(decl.primary_share, 0, key)
                self.assertEqual(set(_shape_words(decl.secondary)), set(words), key)
                continue
            self.assertEqual(_shape_words(decl.primary), words[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(words[1:]), key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set RAZORFEN_KRAUL_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied table above equals the dungeon doc's hard mode rows (names and stats, in order)."""
        rows = _hard_mode_rows(DOC.read_text())
        self.assertEqual({name: row[2] for name, row in rows.items()},
                         {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set RAZORFEN_KRAUL_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Razorfen Kraul hard mode table equals the hub's, row for row."""
        section = TRACKER.read_text().split("### Razorfen Kraul", 1)[1]     # this dungeon's section and after
        rows = _hard_mode_rows(section)
        if DOC.is_file():
            self.assertEqual(rows, _hard_mode_rows(DOC.read_text()))
        self.assertEqual(set(rows), {name for name, *_ in DOC_LIST.values()})

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_the_bulwarks_look_is_no_altered_item(self):
        # m3 A (user, 2026-12-10): Savage Boar's Guard 10767 is an Alter in the Razorfen Downs design, so its altered
        # shield and this one would look alike; the Bulwark takes Bristlebark Buckler 15894 instead.
        like = self.decls["rfk_hm_bulwark_of_the_boar_god"].like
        self.assertNotEqual(like, 10767)
        self.assertEqual(like, 15894)

    def test_names_are_free(self):
        """No other equippable item carries the three names. After the write run the pending SQL holds our own rows:
        the entries the lock mints for DOC_LIST are left out. The build's heroic trigger Vial of Tainted Blood (its own
        entry, not equippable) is a name twin by design (HANDOFF section 4)."""
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        own = _own_minted_entries()
        taken = {str(r.get("name", "")) for entry, r in rows.items()
                 if int(entry) not in own and int(r.get("InventoryType", 0)) != 0
                 and int(r.get("class", 0)) in (2, 4)}
        for name, *_ in DOC_LIST.values():
            self.assertNotIn(name, taken, name)
        # the name twin tolerance covers only a not equippable item
        twins = [r for entry, r in rows.items() if int(entry) not in own
                 and str(r.get("name", "")) == "Vial of Tainted Blood"]
        for row in twins:
            self.assertTrue(int(row.get("class", 0)) != 4 or int(row.get("InventoryType", 0)) == 0, row)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, MULTIPLIERS)
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        vial = self.decls["rfk_hm_vial_of_tainted_blood"]
        self.assertIsNone(vial.sockets)                         # trinkets never
        self.assertIsNone(vial.socket_bonus)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        # no creature: 301365 stays spare, and this WP writes no npcs file
        self.assertFalse((NPCS / "hard_mode_items.py").exists())
        self.assertNotIn("NPC_", self.header)

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_JAWBONE_OF_THE_RISEN_CRONE": JAWBONE, "SPELL_TAINTED_WELL": WELL,
            "SPELL_BULWARK_OF_THE_BOAR_GOD": BULWARK, "SPELL_SWOLLEN": SWOLLEN, "SPELL_VIAL_OF_TAINTED_BLOOD": VIAL,
            "SPELL_TAINTED_BLOOD": BURN,
        })
        self.assertIn(f"kSpellsRazorfenKraulItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsHardMode{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kDeclaredSpells{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertIn("kCreaturesRazorfenKraulItems{ 301365, 301369 }", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            JAWBONE: "Jawbone of the Risen Crone", WELL: "Tainted Well", BULWARK: "Bulwark of the Boar God",
            SWOLLEN: "Swollen", VIAL: "Vial of Tainted Blood", BURN: "Tainted Blood",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in HM_SLICE}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_rfk_item_") for name in registered))
        self.assertIn("void AddSC_razorfen_kraul_hard_mode_items()", self.source)
        # the spells with no script: Swollen's proc and buff (pure data) and the burn
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound}, {BULWARK, SWOLLEN, BURN})
        self.assertNotIn("SPELL_SWOLLEN", self.source)
        self.assertNotIn("SPELL_BULWARK_OF_THE_BOAR_GOD", self.source)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_damage_comes_from_potency(self):
        well = self._decl_effect(WELL)
        self.assertEqual((well.potency_kind, well.sp_potency, well.ap_potency or 0), ("periodic", 30.0, 0))
        self.assertTrue(self._effect(WELL).get("_potency"))
        self.assertEqual(int(self._raw(WELL)["DefenseType"]), 1)       # magic: the coefficient applies
        self.assertEqual(int(self.spells[WELL]["school"]), int(School.SHADOW))     # the doc: Shadow damage
        # the burn is a share of health, out of potency by design
        self.assertTrue(self._decl_effect(BURN).potency_excluded)
        self.assertFalse(self._effect(BURN).get("_potency"))

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        self.assertTrue(int(self._raw(BURN)["AttributesEx3"]) & SUPPRESS_TARGET_PROCS)  # no taken proc feeds on it
        self.assertTrue(int(self._raw(WELL)["AttributesEx"]) & NO_REFLECTION)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])  # no TRIGGERED_CAN_PROC

    def test_triggered_spells_have_a_range(self):
        self.assertGreaterEqual(self.spells[WELL]["range_yards"], 100.0)         # cast at a spot
        for spell_id in (SWOLLEN, VIAL, BURN):
            self.assertEqual(self.spells[spell_id]["range_yards"], RANGE_SELF, spell_id)  # a range row, on the wearer

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertIn("Tainted Well under the target for $218691d", self._description(JAWBONE))
        self.assertIn("every $218691t1 sec to enemies in combat within $218691a1 yd", self._description(JAWBONE))
        self.assertIn("by $218693s1% for $218693d", self._description(BULWARK))
        self.assertIn("by $s1% and size by $s2% for $d", self._description(SWOLLEN))
        self.assertIn("damage done by $s1% for $d", self._description(VIAL))
        self.assertIn("$218695s1% of your maximum health every $218695t1 sec", self._description(VIAL))
        self.assertIn("$s1% of your maximum health every $t1 sec for $d", self._description(BURN))
        # typed numbers never: every amount is a token
        for spell_id in DECLARED:
            self.assertNotRegex(self._description(spell_id), r"(?<![$\w.])\d+(?: sec| yd|%)", spell_id)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {JAWBONE, BULWARK})
        want = {
            JAWBONE: (0x11000, 0x1, 0x2, 0x3, 20.0, 10000),    # landed harmful spells, no periodic tick (U12 A)
            BULWARK: (0x28, 0x0, 0x0, 0x40, 20.0, 5000),       # taken melee, blocks; no phase mask (Dire Maul R m1)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)
        # the Jawbone's cooldown outlasts the well: at most one open per wearer
        self.assertGreater(self.procs[JAWBONE]["Cooldown"], self.spells[WELL]["duration_ms"])
        # the Bulwark's cooldown sits under Swollen's duration: a block can refresh it
        self.assertLess(self.procs[BULWARK]["Cooldown"], self.spells[SWOLLEN]["duration_ms"])

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags logs
        # "won't be used" at boot (Dire Maul R m1). The Jawbone's row is DONE with the hit phase, the Bulwark's TAKEN
        # with none.
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 2)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    def test_damaging_spells_read_as_the_volatile_flask(self):
        """U12 A: "your damaging spells" means hits that deal damage, on the Jawbone and on FX's Volatile Flask: both
        proc rows carry the same type and phase masks (the damage type at the hit phase). Skipped until FX's file
        declares the Flask."""
        flask = [int(e["id"]) for e in self.reg.spells if int(e["id"]) in FX_SLICE and e["name"] == "Volatile Flask"]
        rows = [r for r in self.reg.spell_procs if int(r["SpellId"]) in flask]
        if not rows:
            self.skipTest("razorfen_kraul_effects.py declares no Volatile Flask proc row yet (RKG-FX)")
        jawbone = self.procs[JAWBONE]
        for row in rows:
            self.assertEqual((row["SpellTypeMask"], row["SpellPhaseMask"]),
                             (jawbone["SpellTypeMask"], jawbone["SpellPhaseMask"]), row["SpellId"])
            self.assertEqual(row["ProcFlags"] & 0x11000, jawbone["ProcFlags"] & 0x11000, row["SpellId"])

    # --- the numbers -------------------------------------------------------------------------------------------------

    def test_jawbone_of_the_risen_crone(self):
        self.assertTrue(int(self.spells[JAWBONE]["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(JAWBONE)["apply_aura"], DUMMY_AURA)
        well = self.spells[WELL]
        area = self._effect(WELL)
        self.assertEqual((well["duration_ms"], area["type"], area["apply_aura"], area["amplitude"],
                          area["implicit_target_a"], area["implicit_target_b"]),
                         (8000, PERSISTENT_AREA_AURA, PERIODIC_DAMAGE, 1000, TARGET_DEST_DEST,
                          TARGET_DEST_DYNOBJ_ENEMY))
        self.assertEqual(self._decl_effect(WELL).radius_yards, 5.0)          # G16 A: 5 yd
        self.assertTrue(int(self._raw(WELL)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)  # the well's sight decides
        jawbone = self._script("spell_rfk_item_jawbone_of_the_risen_crone")
        check = jawbone.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        self.assertIn("JawboneRolls(_rolled, StampOf(eventInfo.GetProcSpell()), NowMs(), _wellEndsMs, "
                      "StateOf(wearer, victim))", check)
        # the filters run first, as the Flask's: a refused target never spends the cast's one roll (RKG-R m2); the
        # host test's TestJawboneRollsOnce proves it on the pure rule
        rolls = self.header.split("constexpr bool JawboneRolls(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("MayOpenWell(nowMs, lastWellEndsMs)", "PayoutReaches(victim)", "TakeRoll(rolled, now)"):
            self.assertIn(rule, rolls)
        self.assertLess(rolls.index("MayOpenWell"), rolls.index("TakeRoll"))
        self.assertLess(rolls.index("PayoutReaches"), rolls.index("TakeRoll"))
        self.assertNotIn("FirstRollOfCast", self.source)
        handle = jawbone.split("void HandleProc", 1)[1]
        for rule in ("TierSpell(GetSpellInfo(), SPELL_TAINTED_WELL)",
                     "WellSpot const spot{ victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ() }",
                     "wearer->CastSpell(spot.x, spot.y, spot.z, well, true, nullptr, aurEff)",
                     "if (!wearer->GetDynObject(well))", "_wellEndsMs = WellEndsAt(NowMs(),"):
            self.assertIn(rule, handle)
        # the one-well rule is written only after the well opened
        self.assertLess(handle.index("CastSpell(spot.x"), handle.index("GetDynObject(well)"))
        self.assertLess(handle.index("GetDynObject(well)"), handle.index("_wellEndsMs = "))
        well_script = self._script("spell_rfk_item_tainted_well")
        for rule in ("GetDynobjOwner()", "WellHolds(StateOf(wearer, target), well->IsWithinLOSInMap(target))",
                     "DoCheckAreaTarget"):
            self.assertIn(rule, well_script)
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n}\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)

    def test_bulwark_of_the_boar_god(self):
        self.assertTrue(int(self.spells[BULWARK]["attributes"]) & PASSIVE)
        proc = self._effect(BULWARK)
        self.assertEqual((proc["apply_aura"], proc["trigger_spell"], proc["implicit_target_a"]),
                         (PROC_TRIGGER_SPELL_AURA, SWOLLEN, TARGET_UNIT_CASTER))
        swollen = self.spells[SWOLLEN]
        damage, scale = self._effect(SWOLLEN, 1), self._effect(SWOLLEN, 2)
        self.assertEqual((swollen["duration_ms"], damage["apply_aura"], self._amount(SWOLLEN, 1),
                          damage["misc_value"], damage["implicit_target_a"]),
                         (10000, MOD_DAMAGE_PERCENT_DONE, 5, 127, TARGET_UNIT_CASTER))
        self.assertEqual((scale["apply_aura"], self._amount(SWOLLEN, 2), scale["implicit_target_a"]),
                         (MOD_SCALE, 20, TARGET_UNIT_CASTER))
        self.assertFalse(self._raw(SWOLLEN).get("CumulativeAura"))          # no stack: a proc refreshes it
        self.assertFalse(int(swollen.get("attributes") or 0) & (PASSIVE | AURA_IS_DEBUFF))  # a visible buff

    def test_vial_of_tainted_blood(self):
        vial, raw = self.spells[VIAL], self._raw(VIAL)
        self.assertEqual((vial["cooldown_ms"], vial["duration_ms"], raw["StartRecoveryTime"],
                          raw["StartRecoveryCategory"]), (120000, 20000, 0, 0))   # 2 min, off the GCD
        effects = self._effects(VIAL)
        self.assertEqual(len(effects), 1)
        buff = self._effect(VIAL)
        self.assertEqual((buff["type"], buff["apply_aura"], self._amount(VIAL), buff["misc_value"],
                          buff["implicit_target_a"]),
                         (APPLY_AURA, MOD_DAMAGE_PERCENT_DONE, 15, 127, TARGET_UNIT_CASTER))

    def test_the_vials_use_is_positive_and_bots_press_it(self):
        """SpellInfo::_IsPositiveEffect: no AURA_IS_DEBUFF attribute, every effect an APPLY_AURA on the caster whose
        aura reads positive with its amount (MOD_DAMAGE_PERCENT_DONE > 0), no TRIGGER_SPELL (a negative triggered
        spell would make the Use negative), nothing naming the burn. UseTrinketAction::UseTrinket presses a positive
        Use with an APPLY_AURA effect; a tank skips one with a damage taken increase, and this one has none (G13 A)."""
        vial = self.spells[VIAL]
        self.assertFalse(int(vial.get("attributes") or 0) & (AURA_IS_DEBUFF | PASSIVE))
        positive_auras = {MOD_DAMAGE_PERCENT_DONE: lambda amount: amount > 0}
        for n, effect in enumerate(self._effects(VIAL), 1):
            entry = self._effect(VIAL, n)
            self.assertEqual(entry["type"], APPLY_AURA, n)
            self.assertNotEqual(entry["type"], TRIGGER_SPELL, n)
            self.assertIn(entry["apply_aura"], positive_auras, n)
            self.assertTrue(positive_auras[entry["apply_aura"]](self._amount(VIAL, n)), n)
            self.assertEqual(entry["implicit_target_a"], TARGET_UNIT_CASTER, n)
            self.assertNotEqual(entry["apply_aura"], MOD_DAMAGE_PERCENT_TAKEN, n)
            self.assertFalse(entry.get("trigger_spell"), n)

    def test_the_burn_cannot_be_dodged(self):
        burn = self.spells[BURN]
        attributes = int(burn["attributes"])
        self.assertEqual(attributes & (AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL),
                         AURA_IS_DEBUFF | NO_IMMUNITIES | NO_AURA_CANCEL)
        self.assertEqual(int(burn["_spell"].dispel), 0)                     # no dispel type
        self.assertTrue(int(self._raw(BURN)["AttributesEx2"]) & CANT_CRIT)
        # physical (RKG-R M1): no partial resist roll and no school ward shrinks the tick (Unit::CalcAbsorbResist
        # rolls resists for magic schools only); the percent tick runs no armor step
        self.assertEqual(int(burn["school"]), int(School.NORMAL))
        tick = self._effect(BURN)
        self.assertEqual((burn["duration_ms"], tick["apply_aura"], tick["amplitude"], self._amount(BURN),
                          tick["implicit_target_a"]),
                         (20000, PERIODIC_DAMAGE_PERCENT, 2000, 2, TARGET_UNIT_CASTER))
        self.assertEqual(burn["duration_ms"], self.spells[VIAL]["duration_ms"])   # the buff's whole time
        self.assertEqual(burn["duration_ms"] // tick["amplitude"] * self._amount(BURN), 20)  # 20% of max health
        # its own aura: the Use names it in text only, never as an effect
        self.assertFalse(any(int(self._effect(VIAL, n).get("trigger_spell") or 0) == BURN
                             for n in range(1, len(self._effects(VIAL)) + 1)))
        vial = self._script("spell_rfk_item_vial_of_tainted_blood")
        apply = vial.split("void AfterApply", 1)[1].split("void Register", 1)[0]
        for rule in ("wearer->m_Events.AddEventAtOffset(", "BurnLands(start, now)",
                     "wearer->CastSpell(wearer, SPELL_TAINTED_BLOOD, true)", "now.wearerInstanceId = "):
            self.assertIn(rule, apply)
        # the burn is cast inside the queued event, never in the aura callback itself
        self.assertLess(apply.index("m_Events.AddEventAtOffset"), apply.index("CastSpell(wearer, SPELL_TAINTED_BLOOD"))
        self.assertIn("AfterEffectApply += AuraEffectApplyFn(spell_rfk_item_vial_of_tainted_blood::AfterApply, "
                      "EFFECT_0,\n            SPELL_AURA_MOD_DAMAGE_PERCENT_DONE, AURA_EFFECT_HANDLE_REAL)", vial)

    # --- the tiers ---------------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The Jawbone's copy family: the well's tick grows on the primary ratio; its duration, tick and circle stay.
        The Bulwark and the Vial are no family: one spell each for every tier."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        family = [JAWBONE, WELL]
        self.assertEqual(index.family(JAWBONE), family)
        self.assertEqual(item_spell_copies.family_problems(index, index.family(JAWBONE), {
            "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [])
        self.assertIsNone(self.decls["rfk_hm_bulwark_of_the_boar_god"].spells[0].scale)
        self.assertIsNone(self.decls["rfk_hm_vial_of_tainted_blood"].spells[0].scale)
        # the hard mode ladder's ratios (the Uldaman, Dire Maul and Wailing Caverns tests', from the replayed
        # itemization tables)
        tiers = ((1.0545, 1.3667), (1.1091, 1.8444), (1.2545, 2.5111))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio in tiers:
            copies = item_spell_copies.build_copies(index, family, remap, ratio, "test", rating_ratio)
            self.assertAlmostEqual(copies[WELL].effects[0].sp_potency, 30.0 * ratio)
            self.assertEqual((copies[WELL].duration_ms, copies[WELL].effects[0].amplitude,
                              copies[WELL].effects[0].radius_yards), (8000, 1000, 5.0), ratio)

    # --- the sizing --------------------------------------------------------------------------------------------------

    def _tick_value(self, spell_id: int) -> float:
        """One tick at level 60 and the sizing spell power (periodic: no roll)."""
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id)
        resolved = potency.resolve(potency.PotencyEffect(sp_potency=effect.sp_potency or 0,
                                                         ap_potency=effect.ap_potency or 0, kind=effect.potency_kind,
                                                         t_ms=effect.amplitude), 60)
        return resolved.level60_value + resolved.sp_coefficient * SIZING_SP

    def _swollen_uptime(self) -> float:
        """Swollen's uptime: after each proc the internal cooldown, then an exponential wait at the block rate; a proc
        inside the 10 sec refreshes it (E[min(interval, D)] / E[interval])."""
        icd = self.procs[BULWARK]["Cooldown"] / 1000
        duration = self.spells[SWOLLEN]["duration_ms"] / 1000
        rate = self.procs[BULWARK]["Chance"] / 100 * BLOCKS_PER_S
        covered = icd + (1 - math.exp(-rate * (duration - icd))) / rate
        return covered / (icd + 1 / rate)

    def test_hard_mode_sizing(self):
        """G-1 C: the well (one target) and Swollen are worth HARD_MODE_EFFECT_BUDGET times the stat budget their 0.7
        discount removed, within 10%; the Vial between 1.0 and 1.3 of it (the burn's premium)."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        every = self.procs[JAWBONE]["Cooldown"] / 1000 + 1 / (self.procs[JAWBONE]["Chance"] / 100 * SPELL_ATTEMPTS)
        ticks = self.spells[WELL]["duration_ms"] // self._effect(WELL)["amplitude"]
        well_dps = ticks * self._tick_value(WELL) / every
        swollen = self._amount(SWOLLEN, 1) / 100 * self._swollen_uptime()
        for name, got, want in (("Jawbone of the Risen Crone (well, one target)", well_dps, _budget_share(MAJOR) * DPS),
                                ("Bulwark of the Boar God (Swollen)", swollen, _budget_share(MINOR))):
            self.assertLessEqual(abs(got / want - 1.0), SIZING_TOLERANCE, f"{name}: {got:.4f} against {want:.4f}")
        vial = self._amount(VIAL) / 100 * self.spells[VIAL]["duration_ms"] / self.spells[VIAL]["cooldown_ms"]
        share = vial / _budget_share(MINOR)
        self.assertGreaterEqual(share, VIAL_PREMIUM[0], f"Vial: {share:.2f} of the budget")
        self.assertLessEqual(share, VIAL_PREMIUM[1], f"Vial: {share:.2f} of the budget")

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3; visible percents in multiples of 5 (mem: round visible numbers),
        the burn's small share excepted."""
        for spell_id in DECLARED:
            for effect in self._effects(spell_id):
                for value in (effect.ap_potency, effect.sp_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)
        for spell_id, n in ((SWOLLEN, 1), (SWOLLEN, 2), (VIAL, 1)):
            self.assertEqual(self._amount(spell_id, n) % 5, 0, (spell_id, n))

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestTierIds", "TestOneRollPerCast", "TestPayoutTarget", "TestJawboneRollsOnce",
                     "TestWellFilter", "TestOneWell", "TestSwollen", "TestBurn"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
