"""
Embrace of the Viper, stock ItemSet 162 restated (source/items/wailing_caverns_sets.py; the scripts in
modules/mod-dungeon-bosses src/DungeonSets/wailing_caverns_set_bonuses.cpp and WailingCavernsSetLogic.h; the gear
HANDOFF section 4.2; QUESTIONS G2 B as amended by the user 2026-12-08, G16 A, G17 A).

Checks on the sets file alone (always):
  - the set: stock id 162 (no new ItemSet id), no name= (the stock name stays), the five Fang keys in the stock
    ItemSet.dbc item order, the bonuses exactly (3, Viper's Bite) and (5, Embrace of the Viper); against the stock
    ItemSet.dbc row when var/extractors/dbc/ItemSet.dbc is present (the name, the item list, the four stock bonuses
    none of which survives);
  - the spells: exactly the four ids, in the SETS slice 218590-218604 and mirrored by WailingCavernsSetLogic.h; every
    scripted_by() name registered in the C++ and every registered name bound; every spell has a range row; the payouts
    suppress caster procs;
  - Viper's Bite: a passive DUMMY with one explicit spell_proc row (landed melee and ranged hits, hit phase, normal or
    critical, the chance and internal cooldown from the numbers block; never PROC_FLAG_DONE_PERIODIC), clean under
    lint.check_spell_proc_rows, the C++ proc flags equal to it; the poison: Nature, periodic damage every 2 s for 6 s
    on attack power potency, dispel type Poison, family 0 and no mechanic (no rogue poison, no bleed);
  - Embrace of the Viper (user ruling 2026-12-08): the 5 piece is a passive DUMMY marker with no ProcTypeMask and no
    spell_proc row (no event, a tick included, reaches it); the haste is aura 193 (all haste) at 5%, a visible buff as
    long as the Bite, in **no** spell_group row anywhere in source/; the Bite's script grants it from an
    AfterEffectApply hook registered for AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK on the periodic damage effect, and
    the script has no periodic, proc or removal hook on the Bite;
  - the numbers block is complete and the spell data follows it.

Checks on the pieces (once the LIST files load with the whole source/items package; skipped with the reason
otherwise): each Fang key is declared once, as its stock entry (`base=`), with no `itemset` column or tier override
that would move it off 162, and the five sit in no other item_set().

The rows the set expands to (every built tier carries itemset 162, the restated ItemSet row) are checked by
generate.py --check (lib/item_sets.py) against the live item rows.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_sets.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import item_sets, lint  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.dsl.sets import PIECE_SLOTS, ItemSetDecl  # noqa: E402

SOURCE = TOOL_ROOT / "source" / "items" / "wailing_caverns_sets.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DungeonSets"
HEADER = MODULE_DIR / "WailingCavernsSetLogic.h"
SCRIPT = MODULE_DIR / "wailing_caverns_set_bonuses.cpp"
STOCK_DBC_DIR = REPO_ROOT / "var" / "extractors" / "dbc"
SLICE = range(218590, 218605)

SET_ID = 162
SET_NAME = "Embrace of the Viper"
# The stock ItemSet.dbc 162 item order: (key, stock entry, InventoryType).
PIECES = (
    ("wc_belt_of_the_fang", 10412, 6),
    ("wc_footpads_of_the_fang", 10411, 8),
    ("wc_gloves_of_the_fang", 10413, 10),
    ("wc_leggings_of_the_fang", 10410, 7),
    ("wc_armor_of_the_fang", 6473, 5),
)
STOCK_BONUSES = {41740, 41739, 41644, 41741}  # 2 Nature spell power, 3 expertise, 4 spell power, 5 Intellect

BITE, BITE_DOT, EMBRACE, EMBRACE_HASTE = 218590, 218591, 218592, 218593
SPELLS = {
    BITE: "spell_wc_set_vipers_bite",
    BITE_DOT: "spell_wc_set_vipers_bite_dot",
    EMBRACE: None,
    EMBRACE_HASTE: None,
}
HEADER_NAMES = {
    "SPELL_VIPERS_BITE": BITE, "SPELL_VIPERS_BITE_DOT": BITE_DOT,
    "SPELL_EMBRACE_OF_THE_VIPER": EMBRACE, "SPELL_EMBRACE_OF_THE_VIPER_HASTE": EMBRACE_HASTE,
}

APPLY_AURA = 6
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_HASTE_ALL = 3, 4, 193
ATTR0_PASSIVE, ATTR0_AURA_IS_DEBUFF = 0x40, 0x04000000
ATTR3_SUPPRESS_CASTER_PROCS = 0x00010000
SCHOOL_NATURE = 8
DISPEL_POISON = 4
WEAPON_HITS_DONE = 0x4 | 0x10 | 0x40 | 0x100
DONE_PERIODIC = 0x00040000
TYPE_DAMAGE, PHASE_HIT, HIT_NORMAL, HIT_CRIT = 0x1, 0x2, 0x1, 0x2


def _header_int(text: str, name: str) -> int:
    match = re.search(rf"\b{name}\s*=\s*(0x[0-9A-Fa-f]+|\d+)", text) or re.search(rf"\b{name}\{{\s*(\d+)", text)
    if match is None:
        raise AssertionError(f"{name} not found in {HEADER.name}")
    return int(match.group(1), 0)


def _class_body(text: str, name: str) -> str:
    """The text of `class <name> : public AuraScript { ... };` (up to the next top-level `};`)."""
    start = text.index(f"class {name} : public AuraScript")
    return text[start:text.index("\n};", start)]


@unittest.skipUnless(SOURCE.is_file(), "source/items/wailing_caverns_sets.py is missing")
class WailingCavernsSetsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = registry.load_class_file(SOURCE, ids_cfg=id_blocks.IDS)
        cls.reg = reg
        cls.sets = {d["_decl"].set_id: d["_decl"] for d in reg.item_set_declarations
                    if isinstance(d["_decl"], ItemSetDecl)}
        cls.spells = {int(e["id"]): e for e in reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in reg.spell_procs}
        cls.scripts = {int(r["spell_id"]): r["ScriptName"] for r in reg.spell_script_names}
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.numbers = cls._numbers()

    @staticmethod
    def _numbers() -> dict:
        """The "Set bonus numbers" block: every UPPER_CASE int or float constant before the first spell."""
        text = SOURCE.read_text(encoding="utf-8")
        block = text.split("# Set bonus numbers", 1)[1].split("# ====", 1)[0]
        return {m.group(1): float(m.group(2)) for m in re.finditer(r"^([A-Z_]+) = ([0-9.]+)", block, re.M)}

    def spell(self, spell_id: int) -> dict:
        return self.spells[spell_id]

    def raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    # --- the set -----------------------------------------------------------------------------------------------------

    def test_set_declaration(self):
        self.assertEqual(set(self.sets), {SET_ID})
        decl = self.sets[SET_ID]
        self.assertIsNone(decl.name)  # a stock id keeps its stock name
        self.assertEqual(decl.items, tuple(key for key, _, _ in PIECES))
        self.assertEqual(decl.bonuses, ((3, BITE), (5, EMBRACE)))
        self.assertFalse({spell for _, spell in decl.bonuses} & STOCK_BONUSES)
        for _key, _entry, inventory_type in PIECES:
            self.assertIn(inventory_type, PIECE_SLOTS)
        # Five different armor slots: no piece can count twice, so none needs a unique flag.
        self.assertEqual(len({inventory_type for _, _, inventory_type in PIECES}), len(PIECES))
        # No new ItemSet id: 162 is a stock id, below ids.yaml's item_set block.
        self.assertLess(SET_ID, id_blocks.IDS["item_set"]["start"])

    @unittest.skipUnless((STOCK_DBC_DIR / "ItemSet.dbc").is_file(), "no stock ItemSet.dbc in var/extractors/dbc")
    def test_stock_row(self):
        stock = item_sets.stock_set_rows(STOCK_DBC_DIR)[SET_ID]
        self.assertEqual(stock["Name_Lang_enUS"], SET_NAME)
        self.assertEqual([stock[f"ItemID_{n}"] for n in range(1, 6)], [entry for _, entry, _ in PIECES])
        self.assertEqual(stock["ItemID_6"], 0)
        self.assertEqual({stock[f"SetSpellID_{n}"] for n in range(1, 9)} - {0}, STOCK_BONUSES)

    # --- the spells --------------------------------------------------------------------------------------------------

    def test_ids_in_the_slice_and_mirrored(self):
        self.assertEqual(set(self.spells), set(SPELLS))
        self.assertTrue(all(i in SLICE for i in self.spells))
        for name, spell_id in HEADER_NAMES.items():
            self.assertEqual(_header_int(self.header, name), spell_id, name)
        self.assertEqual(_header_int(self.header, "kSpellsWailingCavernsSet"), SLICE.start)
        self.assertIn(f"{SLICE.stop - 1} }}", self.header)

    def test_scripts_bound_and_registered(self):
        expected = {i: n for i, n in SPELLS.items() if n}
        self.assertEqual(self.scripts, expected)
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.script))
        self.assertEqual(registered, set(expected.values()))
        for name in expected.values():
            self.assertIn(f"class {name} : public AuraScript", self.script)
        self.assertIn("void AddSC_wailing_caverns_set_bonuses()", self.script)

    def test_every_spell_has_a_range(self):
        for spell_id, entry in self.spells.items():
            self.assertIsNotNone(entry["range_yards"], spell_id)

    def test_payouts_suppress_caster_procs(self):
        for spell_id in (BITE_DOT, EMBRACE_HASTE):
            self.assertTrue(self.raw(spell_id)["AttributesEx3"] & ATTR3_SUPPRESS_CASTER_PROCS, spell_id)

    def test_bonuses_are_passive_dummies(self):
        for bonus in (BITE, EMBRACE):
            entry = self.spell(bonus)
            self.assertTrue(entry["attributes"] & ATTR0_PASSIVE, bonus)
            self.assertEqual((entry["effect1"]["type"], entry["effect1"]["apply_aura"]), (APPLY_AURA, AURA_DUMMY))
            self.assertEqual(entry["duration_ms"], -1)

    # --- Viper's Bite (3 pieces) -------------------------------------------------------------------------------------

    def test_vipers_bite_proc_row(self):
        n = self.numbers
        self.assertEqual(set(self.procs), {BITE})  # explicit proc data on the one proc aura, none on the 5 piece
        row = self.procs[BITE]
        self.assertEqual(
            (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
             row["Cooldown"], row["ProcsPerMinute"], row["AttributesMask"]),
            (WEAPON_HITS_DONE, TYPE_DAMAGE, PHASE_HIT, HIT_NORMAL | HIT_CRIT, n["VIPERS_BITE_CHANCE_PCT"],
             int(n["VIPERS_BITE_COOLDOWN_S"]) * 1000, 0.0, 0))
        self.assertFalse(row["ProcFlags"] & DONE_PERIODIC)  # a tick (its own included) never rolls a Bite
        self.assertEqual(self.raw(BITE)["ProcTypeMask"], row["ProcFlags"])
        # The C++ mirror of the flags (WailingCavernsSetLogic.h; the .cpp static_asserts the engine values).
        for name, value in (("kProcDoneMeleeAutoAttack", 0x4), ("kProcDoneSpellMeleeDmgClass", 0x10),
                            ("kProcDoneRangedAutoAttack", 0x40), ("kProcDoneSpellRangedDmgClass", 0x100),
                            ("kProcDonePeriodic", DONE_PERIODIC)):
            self.assertEqual(_header_int(self.header, name), value, name)
        self.assertRegex(self.header, r"kVipersBiteProcFlags = kProcDoneMeleeAutoAttack \| kProcDoneSpellMeleeDmgClass"
                                      r" \|\s+kProcDoneRangedAutoAttack \| kProcDoneSpellRangedDmgClass;")

    def test_proc_rows_lint_clean(self):
        # --check --only items skips the spell lints (Dire Maul R m1): run the spell_proc lint over this file's rows.
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_vipers_bite_poison(self):
        n = self.numbers
        dot = self.spell(BITE_DOT)
        effect = dot["effect1"]
        self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, AURA_PERIODIC_DAMAGE))
        self.assertEqual(effect["amplitude"], n["VIPERS_BITE_TICK_S"] * 1000)
        self.assertEqual(dot["duration_ms"], n["VIPERS_BITE_DURATION_S"] * 1000)
        potency = effect["_potency"]
        self.assertEqual((potency["total_potency"], potency["kind"], potency["sp_coefficient"]),
                         (n["VIPERS_BITE_AP_POTENCY"], "periodic", 0.0))
        self.assertGreater(potency["ap_coefficient"], 0.0)  # attack power potency (ruling 65)
        self.assertEqual(potency["ticks"], 3)
        self.assertEqual(dot["school"], SCHOOL_NATURE)
        self.assertEqual(dot["dispel"], DISPEL_POISON)  # G16 A: a cleanse removes it
        self.assertTrue(dot["attributes"] & ATTR0_AURA_IS_DEBUFF)
        self.assertFalse(dot["attributes"] & ATTR0_PASSIVE)
        raw = self.raw(BITE_DOT)
        self.assertEqual(raw["DefenseType"], 1)  # MAGIC: potency and done-% mods apply
        self.assertEqual(raw["EquippedItemClass"], -1)
        # No rogue poison (Rogue::IsRoguePoisonDamage needs the rogue family) and no bleed (no mechanic): Shadowcraft's
        # Wraith Venom and Grave Rot never count its ticks.
        self.assertEqual(raw["SpellClassSet"], 0)
        self.assertEqual(effect["mechanic"], 0)
        self.assertEqual(raw.get("Mechanic", 0), 0)
        self.assertNotIn("StackAmount", raw)  # one per target per wearer: a new Bite refreshes it
        text = self.raw(BITE)["Description_Lang_enUS"]
        self.assertIn("$AP", text)  # the potency total, shown from attack power
        self.assertIn("$218591d", text)
        self.assertIn(f"once every {int(n['VIPERS_BITE_COOLDOWN_S'])} sec", text)

    # --- Embrace of the Viper (5 pieces), user ruling 2026-12-08 -----------------------------------------------------

    def test_embrace_is_no_proc(self):
        self.assertNotIn(EMBRACE, self.procs)
        self.assertEqual(self.raw(EMBRACE).get("ProcTypeMask", 0), 0)
        self.assertEqual(self.raw(EMBRACE).get("ProcChance", 0), 0)
        self.assertEqual(_header_int(self.header, "kEmbraceProcFlags"), 0)
        self.assertIn("$218593s1%", self.raw(EMBRACE)["Description_Lang_enUS"])

    def test_embrace_haste(self):
        n = self.numbers
        buff = self.spell(EMBRACE_HASTE)
        effect = buff["effect1"]
        self.assertEqual((effect["type"], effect["apply_aura"], effect["base_points"] + effect["die_sides"]),
                         (APPLY_AURA, AURA_HASTE_ALL, n["EMBRACE_HASTE_PCT"]))
        self.assertEqual(effect["implicit_target_a"], 1)  # on the wearer
        self.assertFalse(buff["attributes"] & ATTR0_PASSIVE)  # a visible buff
        # As long as the Bite (the script then sets it to the applied Bite's own duration).
        self.assertEqual(buff["duration_ms"], self.spell(BITE_DOT)["duration_ms"])
        self.assertIn("$s1%", self.raw(EMBRACE_HASTE)["AuraDescription_Lang_enUS"])

    def test_embrace_in_no_haste_group(self):
        # G2 B amended: outside every haste group, so no spell_group row names it, in this file or anywhere in source/.
        self.assertEqual(list(self.reg.spell_groups), [])
        self.assertEqual(list(self.reg.spell_group_rules), [])
        hits = []
        for path in sorted((TOOL_ROOT / "source").rglob("*.py")):
            if path == SOURCE:
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            if str(EMBRACE_HASTE) in text or "embrace_of_the_viper_haste" in text:
                hits.append(str(path.relative_to(TOOL_ROOT)))
        self.assertEqual(hits, [])

    def test_embrace_trigger_is_the_bites_application(self):
        body = _class_body(self.script, "spell_wc_set_vipers_bite_dot")
        # One apply hook, on the periodic damage effect, for the application and the reapplication only.
        self.assertEqual(
            re.findall(r"AfterEffectApply \+= AuraEffectApplyFn\(spell_wc_set_vipers_bite_dot::(\w+), EFFECT_0,\s+"
                       r"SPELL_AURA_PERIODIC_DAMAGE, (\w+)\);", body),
            [("AfterApply", "AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK")])
        # No tick, proc or removal hook on the Bite: nothing else can grant or extend the haste.
        for hook in ("OnEffectPeriodic", "OnEffectUpdatePeriodic", "OnEffectProc", "AfterEffectProc", "DoCheckProc",
                     "OnEffectRemove", "AfterEffectRemove", "OnEffectApply"):
            self.assertNotIn(hook, body, hook)
        self.assertIn("GrantsEmbrace(mode)", body)
        # The pure mask mirrors the engine's (static_assert in the .cpp).
        self.assertIn("kEmbraceHandleMask == AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK", self.script)
        self.assertIn("kEmbraceHandleMask = kHandleReal | kHandleReapply;", self.header)

    # --- the numbers -------------------------------------------------------------------------------------------------

    def test_numbers_block_is_complete(self):
        self.assertEqual(set(self.numbers), {
            "VIPERS_BITE_CHANCE_PCT", "VIPERS_BITE_COOLDOWN_S", "VIPERS_BITE_DURATION_S", "VIPERS_BITE_TICK_S",
            "VIPERS_BITE_AP_POTENCY", "EMBRACE_HASTE_PCT",
        })
        # Visible numbers rounded: the chance and the haste are multiples of 5.
        self.assertEqual(self.numbers["VIPERS_BITE_CHANCE_PCT"] % 5, 0)
        self.assertEqual(self.numbers["EMBRACE_HASTE_PCT"] % 5, 0)

    # --- the pieces (once the whole source/items package loads) -----------------------------------------------------

    def test_pieces(self):
        try:
            from lib.test_hard_mode_item_effects import _load_items_registry

            reg = _load_items_registry()
        except Exception as exc:  # a LIST file not written or not loading yet: the declarations above still checked
            self.skipTest(f"source/items does not load as a whole yet ({type(exc).__name__}: {exc})")
        decls = {e["id"]: e["_decl"] for e in reg.item_declarations}
        for key, entry, _inventory_type in PIECES:
            with self.subTest(key=key):
                self.assertIn(key, decls)
                decl = decls[key]
                self.assertEqual(decl.base, entry)  # the stock row: its itemset 162 is kept on every tier
                self.assertIn(dict(decl.columns).get("itemset", SET_ID), (SET_ID,))
                for tier in decl.ladder.tiers:
                    self.assertNotIn("itemset", decl.override_columns(tier.name), tier.name)
        sets = [e["_decl"] for e in reg.item_set_declarations if isinstance(e["_decl"], ItemSetDecl)]
        self.assertEqual([d.set_id for d in sets if d.set_id == SET_ID], [SET_ID])
        keys = {key for key, _, _ in PIECES}
        self.assertEqual([d.set_id for d in sets if set(d.items) & keys], [SET_ID])


if __name__ == "__main__":
    unittest.main()
