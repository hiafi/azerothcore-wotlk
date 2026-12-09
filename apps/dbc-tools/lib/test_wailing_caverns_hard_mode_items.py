"""
The Wailing Caverns hard mode items (the Wailing Caverns gear stage, WCG-HM: Mutanus the Devourer's three, Wake Him
All at Once): source/items/wailing_caverns_hard_mode.py, their effects in
source/items/wailing_caverns_hard_mode_effects.py and the scripts in modules/mod-dungeon-bosses
(src/WailingCaverns/wailing_caverns_hard_mode_items.cpp, WailingCavernsHardModeItemsLogic.h). No creature (G10 A).

Checks:
  - the list: the dungeon doc's hard mode rows (docs/dungeons/wailing-caverns-rework.md ## Loot, "Hard mode: Mutanus
    the Devourer, Wake Him All at Once"; copied below because docs/ is not in every checkout: set
    WAILING_CAVERNS_GEAR_DOCS_DIR to a docs/ checkout to compare them from a worktree), the tracker
    (docs/dungeons/dungeon-loot-vanilla.md "### Wailing Caverns") agrees, all new on the hard mode ladder, Bind on
    Pickup, unique-equipped, a stock look of the doc's type and slot, the doc's primary and secondaries, the names free
    in item_template, the socket (G13 A: one blue on the Maw), the Maw's declared multiplier, and every shape stat on
    every materialized tier;
  - the effect spells sit in the `wailing_caverns_items` reservation's hard mode slice, the C++ header names the same
    ids, every scripted_by() name is a script wailing_caverns_hard_mode_items.cpp registers (`spell_wc_item_`);
  - each item carries its spell with the right trigger; the Fragment and the Maw scaled ("budget"), Waking Light one
    spell for every tier;
  - damage and healing come from potency, every triggered spell has a range, every tooltip placeholder is expanded,
    EquippedItemClass -1, payouts never proc, every proc aura has an explicit spell_proc row that passes the
    spell_proc lint (generate's spell lints do not run under --only items);
  - the numbers (G9-G12 A) and the scripts' rules (one roll per cast before the payout rule, payouts on enemies in
    combat only, the burst's sight from the spot, nothing cast inside an engine callback);
  - the tier copies: the burst and Devour on the primary ratio, Fed's percent, every duration, radius and stack cap
    stay;
  - the sizing (the Zul'Gurub G-1 C method): the Fragment's burst is worth HARD_MODE_EFFECT_BUDGET (1.5) times the
    stat budget its 0.7 discount removed, Devour half the heal budget (Fed is the other half, a percent), within 10%.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_hard_mode_items.py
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

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import School  # noqa: E402
from lib.dsl.items import Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = MODULE_DIR / "WailingCavernsHardModeItemsLogic.h"
SCRIPT = MODULE_DIR / "wailing_caverns_hard_mode_items.cpp"
HOST_TEST = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "tests" / "wailing_caverns_hard_mode_items_test.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
DOCS_DIR = Path(os.environ.get("WAILING_CAVERNS_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "wailing-caverns-rework.md"
TRACKER = DOCS_DIR / "dungeons" / "dungeon-loot-vanilla.md"
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "wailing_caverns_hard_mode_effects.py"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(FRAGMENT, LOOK, BURST, MAW, DEVOUR, FED, WAKING) = range(218605, 218612)
DECLARED = range(FRAGMENT, WAKING + 1)
HM_SLICE = range(218605, 218635)
RESERVATION = range(218560, 218660)
SPARE_CREATURE = 301361         # kept for a fragment creature; unused (G10 A: a ground look)

SCHOOL_DAMAGE = 2
HEAL = 10
DISPEL = 38
APPLY_AURA = 6
PERSISTENT_AREA_AURA = 27
DUMMY_AURA = 4
MOD_DAMAGE_PERCENT_DONE = 79
TARGET_UNIT_CASTER = 1
TARGET_UNIT_DEST_AREA_ENEMY = 16
TARGET_UNIT_TARGET_ALLY = 21
TARGET_DEST_DYNOBJ_ENEMY = 28
TARGET_DEST_DEST = 87
DISPEL_ALL = 7
PASSIVE = 0x40
ALLOW_CAST_WHILE_DEAD = 0x00800000
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
NO_CASTER_AURA_ICON = 0x08000000

HM_TITLE = "**Hard mode: Mutanus the Devourer, Wake Him All at Once**"
# wailing-caverns-rework.md ## Loot, the hard mode table, copied: key -> (name, item_template class, subclass,
# InventoryType, the doc's stats in order (Stamina left out)).
DOC_LIST = {
    "wc_hm_fragment_of_nightmare": ("Fragment of Nightmare", 4, 0, 12, ("Intellect", "Crit")),
    "wc_hm_the_devourers_maw": ("The Devourer's Maw", 2, 7, 13, ("Strength", "Parry")),
    "wc_hm_waking_light": ("Waking Light", 4, 0, 2, ("Crit", "Cooldown Haste")),
}
# the doc's words -> the shape names' words
SHAPE_WORDS = {"Proc Chance": "Proc", "Cooldown Haste": "CDH"}
JEWELRY = {"wc_hm_waking_light"}                    # no primary (the shared Loot lists rule)
UNSOCKETED = {"wc_hm_fragment_of_nightmare", "wc_hm_waking_light"}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "wc_hm_fragment_of_nightmare": (FRAGMENT, SpellTrigger.ON_EQUIP, "budget"),
    "wc_hm_the_devourers_maw": (MAW, SpellTrigger.ON_EQUIP, "budget"),
    "wc_hm_waking_light": (WAKING, SpellTrigger.USE, None),
}
SCRIPTS = {
    (FRAGMENT, "spell_wc_item_fragment_of_nightmare"), (LOOK, "spell_wc_item_fragment_of_nightmare_look"),
    (BURST, "spell_wc_item_nightmare_burst"), (MAW, "spell_wc_item_devourers_maw"),
}
# The payouts: spells the scripts cast at others or on the wearer.
PAYOUTS = (LOOK, BURST, DEVOUR, FED)
# Triggered spells cast at a spot or another unit: each needs a range (a null range is near zero and fails silently).
TRIGGERED_AWAY = (LOOK, BURST)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C; the Dire Maul hard mode test's constants): 0.3 x the 71
# Epic item's full stat points (84 at 81 over the hard mode ladder's primary ratio 1.0545: 79.66) x the slot multiplier
# x 0.1% of output per point x the reference output, times HARD_MODE_EFFECT_BUDGET; payouts valued at 2,500 attack
# power and 1,160 spell power, level 60.
SIZING_AP, SIZING_SP = 2500.0, 1160.0
FULL_POINTS_71 = 84 / 1.0545
MINOR = 0.5625                      # trinket, one-hander, neck
DPS, HPS = 2700.0, 4000.0
SIZING_TOLERANCE = 0.10
ATTEMPTS = {"weapon": 1.3, "spell": 2 / 3}  # landed weapon hits, damaging spells a second (the Zul'Gurub rates)
DEVOUR_HEAL_SHARE = 0.5             # Devour is half the heal budget; Fed (a percent, G11 A) the other half


def _budget(slot: float, ref: float) -> float:
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001 * ref


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").split("/"))


def _doc_words(stats: tuple) -> tuple:
    return tuple(SHAPE_WORDS.get(s, s) for s in stats)


def _hard_mode_rows(path: Path) -> dict:
    """{item name: (type, slot, stats, effect)} of the hard mode table under HM_TITLE in `path`."""
    section = path.read_text().split(HM_TITLE, 1)[1].split("\n\n", 2)[1]
    rows = {}
    for line in section.splitlines():
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) >= 5 and cells[0].startswith("**"):
            rows[cells[0].strip("*")] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")), cells[4])
    return rows


class WailingCavernsHardModeItemsTest(unittest.TestCase):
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

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        all_hm = {e["id"] for e in self.reg.item_declarations if e["id"].startswith("wc_hm_")}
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
            if key in JEWELRY:                                  # no primary: every stat is a secondary
                self.assertIsNone(decl.primary, key)
                self.assertEqual(set(_shape_words(decl.secondary)), set(words), key)
                continue
            self.assertEqual(_shape_words(decl.primary), words[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(words[1:]), key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set WAILING_CAVERNS_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied table above equals the dungeon doc's hard mode rows (names and stats, in order)."""
        rows = _hard_mode_rows(DOC)
        self.assertEqual({name: row[2] for name, row in rows.items()},
                         {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    @unittest.skipUnless(TRACKER.is_file(), "docs/ is not in this checkout (set WAILING_CAVERNS_GEAR_DOCS_DIR)")
    def test_the_tracker_agrees(self):
        """dungeon-loot-vanilla.md's Wailing Caverns hard mode table equals the hub's, row for row."""
        section = TRACKER.read_text().split("### Wailing Caverns", 1)[1]    # this dungeon's section only
        rows = {}
        table = section.split(HM_TITLE, 1)[1].split("\n\n", 2)[1]
        for line in table.splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) >= 5 and cells[0].startswith("**"):
                rows[cells[0].strip("*")] = (cells[1], cells[2], tuple(s.strip() for s in cells[3].split(",")),
                                             cells[4])
        if DOC.is_file():
            self.assertEqual(rows, _hard_mode_rows(DOC))
        self.assertEqual(set(rows), {name for name, *_ in DOC_LIST.values()})

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_names_are_free(self):
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        # After the write run the pending SQL holds our own rows: exclude the entries the lock mints for DOC_LIST.
        lock = Path(__file__).resolve().parents[1] / "source" / "items" / "item_ids.lock"
        own = {int(f[0]) for f in (line.split() for line in lock.read_text().splitlines())
               if len(f) > 1 and f[0].isdigit() and f[1] in DOC_LIST}
        taken = {str(r.get("name", "")) for entry, r in rows.items() if int(entry) not in own}
        for name, *_ in DOC_LIST.values():
            self.assertNotIn(name, taken, name)

    def test_declared_multiplier_and_socket(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, {"wc_hm_the_devourers_maw": (0.6, None)})   # HM_SOCKETED_THIN_MULT
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, {"wc_hm_the_devourers_maw": ((Socket.BLUE,), 2871)})  # G13 A: blue, +4 Dodge
        for key in UNSOCKETED:
            self.assertIsNone(self.decls[key].sockets, key)
            self.assertIsNone(self.decls[key].socket_bonus, key)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))
        # no creature: 301361 stays spare, and this WP writes no npcs file
        self.assertFalse((NPCS / "hard_mode_items.py").exists())
        self.assertNotIn("NPC_", self.header)

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_FRAGMENT_OF_NIGHTMARE": FRAGMENT, "SPELL_FRAGMENT_LOOK": LOOK, "SPELL_NIGHTMARE_BURST": BURST,
            "SPELL_DEVOURERS_MAW": MAW, "SPELL_DEVOUR": DEVOUR, "SPELL_FED": FED, "SPELL_WAKING_LIGHT": WAKING,
        })
        self.assertIn(f"kSpellsWailingCavernsItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsHardMode{{ {HM_SLICE.start}, {HM_SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kDeclaredSpells{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertIn("kCreaturesWailingCavernsItems{ 301360, 301364 }", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            FRAGMENT: "Fragment of Nightmare", LOOK: "Fragment of Nightmare", BURST: "Nightmare Burst",
            MAW: "The Devourer's Maw", DEVOUR: "Devour", FED: "Fed", WAKING: "Waking Light",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in DECLARED}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_wc_item_") for name in registered))
        self.assertIn("void AddSC_wailing_caverns_hard_mode_items()", self.source)
        # the spells with no script: the plain payouts and Waking Light (pure data)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound}, {DEVOUR, FED, WAKING})
        self.assertNotIn("SPELL_WAKING_LIGHT", self.source)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_damage_and_healing_come_from_potency(self):
        burst, devour = self._decl_effect(BURST), self._decl_effect(DEVOUR)
        self.assertEqual((burst.potency_kind, burst.sp_potency, burst.ap_potency or 0), ("direct", 90.0, 0))
        self.assertEqual((devour.potency_kind, devour.ap_potency, devour.sp_potency or 0), ("heal", 18.0, 0))
        self.assertEqual((self._effect(BURST)["type"], self._effect(DEVOUR)["type"]), (SCHOOL_DAMAGE, HEAL))
        for spell_id in (BURST, DEVOUR):
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)  # magic: the coefficient applies
        self.assertEqual(int(self.spells[BURST]["school"]), int(School.SHADOW))      # the doc: Shadow damage

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + (WAKING,):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        self.assertTrue(int(self._raw(BURST)["AttributesEx"]) & NO_REFLECTION)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])  # no TRIGGERED_CAN_PROC

    def test_triggered_spells_have_a_range(self):
        for spell_id in TRIGGERED_AWAY:
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)
        self.assertEqual(self.spells[WAKING]["range_yards"], 40.0)

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertIn("After $218606d it bursts", self._description(FRAGMENT))
        self.assertIn("within $218607a1 yd", self._description(FRAGMENT))
        self.assertIn("all enemies in combat", self._description(FRAGMENT))
        self.assertIn("increased by $218610s1% for $218610d, stacking up to $218610u times", self._description(MAW))
        self.assertIn("Stacks up to $u times", self._description(FED))
        self.assertIn("Magic, Curse, Disease and Poison", self._description(WAKING))
        # typed numbers never: every amount is a token
        for spell_id in (FRAGMENT, MAW, FED):
            self.assertNotRegex(self._description(spell_id), r"(?<![$\w.])\d+(?: sec| yd|%)")
        # the unscaled spell names no spell a copy would replace
        self.assertNotRegex(self._description(WAKING), r"\$2186\d\d")

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {FRAGMENT, MAW})
        want = {
            FRAGMENT: (0x11000, 0x1, 0x2, 0x3, 20.0, 10000),   # landed harmful spells, no periodic tick
            MAW: (0x14, 0x1, 0x2, 0x3, 25.0, 5000),            # landed melee swings and abilities
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"], row["ProcsPerMinute"]), (0, 0, 0.0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)
        # the fragment's cooldown outlasts the fragment: at most one out at a time
        self.assertGreater(self.procs[FRAGMENT]["Cooldown"], self.spells[LOOK]["duration_ms"])

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags logs
        # "won't be used" at boot (Dire Maul R m1). Both rows here are DONE flags with the hit phase.
        from lib import lint  # noqa: PLC0415
        mine = [r for r in self.reg.spell_procs if int(r["SpellId"]) in HM_SLICE]
        self.assertEqual(len(mine), 2)
        self.assertEqual(lint.check_spell_proc_rows(mine, {}, allow={}), [])

    # --- the numbers -------------------------------------------------------------------------------------------------

    def test_fragment_of_nightmare(self):
        self.assertTrue(int(self.spells[FRAGMENT]["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(FRAGMENT)["apply_aura"], DUMMY_AURA)
        look, burst = self.spells[LOOK], self.spells[BURST]
        area = self._effect(LOOK)
        self.assertEqual((look["duration_ms"], area["type"], area["apply_aura"], area["implicit_target_a"],
                          area["implicit_target_b"]),
                         (3000, PERSISTENT_AREA_AURA, DUMMY_AURA, TARGET_DEST_DEST, TARGET_DEST_DYNOBJ_ENEMY))
        self.assertTrue(int(self._raw(LOOK)["AttributesEx5"]) & NO_CASTER_AURA_ICON)
        hit = self._effect(BURST)
        self.assertEqual((hit["implicit_target_a"], hit["implicit_target_b"]),
                         (TARGET_DEST_DEST, TARGET_UNIT_DEST_AREA_ENEMY))
        self.assertEqual(self._decl_effect(BURST).radius_yards, 6.0)        # the doc's 6 yd
        self.assertEqual(self._decl_effect(LOOK).radius_yards, 6.0)         # the look draws the same circle
        self.assertTrue(int(burst["attributes"]) & ALLOW_CAST_WHILE_DEAD)   # bursts after the wearer died
        self.assertTrue(int(self._raw(BURST)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)  # the spot's sight decides
        fragment = self._script("spell_wc_item_fragment_of_nightmare")
        check = fragment.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        self.assertIn("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", check)
        self.assertIn("PayoutReaches(StateOf(wearer, victim))", check)
        self.assertLess(check.index("FirstRollOfCast"), check.index("PayoutReaches"))  # a refused target never rolls
        handle = fragment.split("void HandleProc", 1)[1]
        for rule in ("TierSpell(GetSpellInfo(), SPELL_FRAGMENT_LOOK)",
                     "TierSpell(GetSpellInfo(), SPELL_NIGHTMARE_BURST)",
                     "FragmentWaitMs(lookInfo ? lookInfo->GetDuration() : 0)",
                     "FragmentSpot{ victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ() }",
                     "wearer->m_Events.AddEventAtOffset(", "FragmentBursts(fuse, end)",
                     "wearer->CastSpell(fuse.spot.x, fuse.spot.y, fuse.spot.z, burst, true)",
                     "end.wearerInstanceId = wearer->GetInstanceId()"):
            self.assertIn(rule, handle)
        # the burst's cast sits inside the queued event, never in the proc itself
        self.assertLess(handle.index("m_Events.AddEventAtOffset"), handle.index("burst, true)"))
        look_script = self._script("spell_wc_item_fragment_of_nightmare_look")
        self.assertIn("return false;", look_script.split("bool CheckAreaTarget", 1)[1])
        burst_script = self._script("spell_wc_item_nightmare_burst")
        for rule in ("GetExplTargetDest()", "BurstHits(StateOf(wearer, unit), unit->IsWithinLOS(x, y, z))",
                     "TARGET_UNIT_DEST_AREA_ENEMY"):
            self.assertIn(rule, burst_script)
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "wearer->IsValidAttackTarget(victim)", "victim->IsAlive()"):
            self.assertIn(rule, state)

    def test_devourers_maw(self):
        self.assertTrue(int(self.spells[MAW]["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(MAW)["apply_aura"], DUMMY_AURA)
        self.assertEqual(self._effect(DEVOUR)["implicit_target_a"], TARGET_UNIT_CASTER)
        fed = self.spells[FED]
        aura = self._effect(FED)
        self.assertEqual((fed["duration_ms"], aura["apply_aura"], aura["base_points"] + 1, aura["misc_value"],
                          aura["implicit_target_a"]), (10000, MOD_DAMAGE_PERCENT_DONE, 2, 127, TARGET_UNIT_CASTER))
        self.assertEqual(self._raw(FED)["CumulativeAura"], 3)               # up to 3 stacks (6%)
        self.assertFalse(int(fed.get("attributes") or 0) & PASSIVE)         # a visible buff
        maw = self._script("spell_wc_item_devourers_maw")
        check = maw.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        self.assertIn("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", check)
        self.assertIn("roll.victimPlayerSide = PlayerSide(victim)", check)
        self.assertIn("DevourMayRoll(roll)", check)
        self.assertLess(check.index("FirstRollOfCast"), check.index("DevourMayRoll"))
        for rule in ("TierSpell(GetSpellInfo(), SPELL_DEVOUR)", "TierSpell(GetSpellInfo(), SPELL_FED)",
                     "FedStacksAfterDevour(before,", "wearer->CastSpell(wearer, fed, true, nullptr, aurEff)"):
            self.assertIn(rule, maw)

    def test_waking_light(self):
        s = self.spells[WAKING]
        raw = self._raw(WAKING)
        self.assertEqual((s["cooldown_ms"], raw["StartRecoveryTime"], raw["StartRecoveryCategory"]), (180000, 0, 0))
        dispel = self._effect(WAKING)
        self.assertEqual((dispel["type"], dispel["misc_value"], dispel["implicit_target_a"]),
                         (DISPEL, DISPEL_ALL, TARGET_UNIT_TARGET_ALLY))
        self.assertGreaterEqual(self._amount(WAKING), 100)                  # every dispellable effect it finds
        self.assertEqual([e for e in s["_spell"].effects if e is not None][1:], [])  # only the dispel: the engine
        # refuses it on a clean target ("Nothing to dispel"), so the 3 min is never spent for nothing
        self.assertFalse(int(s.get("attributes") or 0) & PASSIVE)

    # --- the tiers ---------------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The copy families: the burst and Devour grow on the primary ratio; the wait, the circle, Fed's 2% and its
        stack cap stay. Waking Light is no family: one spell for every tier."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        families = {FRAGMENT: [FRAGMENT, LOOK, BURST], MAW: [MAW, DEVOUR, FED]}
        for root, family in families.items():
            self.assertEqual(index.family(root), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self.assertIsNone(self.decls["wc_hm_waking_light"].spells[0].scale)
        # the hard mode ladder's ratios (the Uldaman and Dire Maul tests', from the replayed itemization tables)
        tiers = ((1.0545, 1.3667), (1.1091, 1.8444), (1.2545, 2.5111))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio in tiers:
            copies = {}
            for root, family in families.items():
                copies.update(item_spell_copies.build_copies(index, family, remap, ratio, "test", rating_ratio))
            self.assertAlmostEqual(copies[BURST].effects[0].sp_potency, 90.0 * ratio)
            self.assertAlmostEqual(copies[DEVOUR].effects[0].ap_potency, 18.0 * ratio)
            self.assertEqual(copies[FED].effects[0].base_points + 1, 2, ratio)         # G9 A: 2% on every tier
            self.assertEqual(copies[FED].raw_overrides["CumulativeAura"], 3, ratio)
            self.assertEqual((copies[FED].duration_ms, copies[LOOK].duration_ms), (10000, 3000), ratio)
            self.assertEqual((copies[BURST].effects[0].radius_yards, copies[LOOK].effects[0].radius_yards), (6.0, 6.0))

    # --- the sizing --------------------------------------------------------------------------------------------------

    def _value(self, spell_id: int, ap: float = SIZING_AP, sp: float = SIZING_SP) -> float:
        """One payout at level 60 and the sizing stats (the Zul'Gurub method: the 5% roll average on a direct hit)."""
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id)
        resolved = potency.resolve(potency.PotencyEffect(sp_potency=effect.sp_potency or 0,
                                                         ap_potency=effect.ap_potency or 0, kind=effect.potency_kind,
                                                         t_ms=effect.time_basis_ms), 60)
        roll = 1.05 if effect.potency_kind == "direct" else 1.0
        return resolved.level60_value * roll + resolved.sp_coefficient * sp + resolved.ap_coefficient * ap

    def _every(self, aura: int, attempts: float) -> float:
        """The seconds between procs of an aura: its internal cooldown, then the wait at its chance."""
        return self.procs[aura]["Cooldown"] / 1000 + 1.0 / (self.procs[aura]["Chance"] / 100 * attempts)

    def test_hard_mode_sizing(self):
        """G-1 C: the burst (one target) is worth HARD_MODE_EFFECT_BUDGET times the stat budget the trinket's 0.7
        discount removed; Devour half the one-hander's heal budget (Fed, a percent, is the other half). Within 10%."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        fragment = self._value(BURST) / self._every(FRAGMENT, ATTEMPTS["spell"])
        devour = self._value(DEVOUR) / self._every(MAW, ATTEMPTS["weapon"])
        for name, got, want in (("Fragment of Nightmare (burst, one target)", fragment, _budget(MINOR, DPS)),
                                ("The Devourer's Maw (Devour)", devour, DEVOUR_HEAL_SHARE * _budget(MINOR, HPS))):
            self.assertLessEqual(abs(got / want - 1.0), SIZING_TOLERANCE, f"{name}: {got:.1f} against {want:.1f}")

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3."""
        for spell_id in DECLARED:
            for effect in self.spells[spell_id]["_spell"].effects:
                if effect is None:
                    continue
                for value in (effect.ap_potency, effect.sp_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)

    def test_host_test_covers_the_rules(self):
        text = HOST_TEST.read_text()
        for name in ("TestIds", "TestOneRollPerCast", "TestPayoutTarget", "TestBurstPicker", "TestFragmentFuse",
                     "TestDevourRoll", "TestFed"):
            self.assertIn(f"    {name}();", text, name)


if __name__ == "__main__":
    unittest.main()
