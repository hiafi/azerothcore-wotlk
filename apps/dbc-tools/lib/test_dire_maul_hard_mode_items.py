"""
The Dire Maul hard mode items (the Dire Maul gear stage, DMG-HM1: Alzzin the Wildshaper's and Immol'thar's three;
DMG-HM2: King Gordok's three): source/items/dire_maul_hard_mode.py, their effects in
source/items/dire_maul_hard_mode_effects.py, the Fel-ripe Seed's look in source/npcs/dire_maul/hard_mode_items.py and
the scripts in modules/mod-dungeon-bosses (src/DireMaul/dire_maul_hard_mode_items.cpp, DireMaulHardModeItemsLogic.h).

Checks:
  - the list: the dungeon doc's hard mode rows (docs/dungeons/dire-maul-rework.md ## Loot, "Hard mode lists"; the
    tables are copied below because docs/ is not in every checkout: set DIRE_MAUL_GEAR_DOCS_DIR to a docs/ checkout
    to compare them from a worktree), all new on the hard mode ladder, Bind on Pickup, unique-equipped, a stock look
    of the doc's type and slot, the doc's primary and secondaries, the sockets (G12 A: one red, trinkets none), the
    two-hander's declared multipliers, and every shape stat on every materialized tier;
  - the effect spells and the seed sit in the `dire_maul_items` reservation's HM-1 slice, the C++ header names the
    same ids, every scripted_by() name is a script dire_maul_hard_mode_items.cpp registers (`spell_dmaul_item_`);
  - each item carries its spell with the right trigger; the Seed, the Hide, the Scythe and the Eye scaled
    ("budget"), Link of the Binding Chain and the Cuffs one spell for every tier;
  - damage and healing come from potency, every triggered spell has a range, every tooltip placeholder is expanded,
    EquippedItemClass -1, payouts never proc, every proc aura has an explicit spell_proc row;
  - the numbers (G9, G13-G15 A) and the scripts' rules (one roll per cast, payouts on enemies in combat only, nothing
    cast or despawned inside an engine callback);
  - the tier copies: the bloom, the vine and the gaze on the primary ratio, the shape's haste rating on the secondary
    curve, the shape's speed, every DUMMY number, duration and radius stay;
  - the sizing (the Zul'Gurub G-1 C method): every payout is worth HARD_MODE_EFFECT_BUDGET (1.5) times the stat
    budget its 0.7 discount removed, within 10%.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_hard_mode_items.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "DireMaulHardModeItemsLogic.h"
SCRIPT = MODULE_DIR / "dire_maul_hard_mode_items.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "dire_maul"
DOCS_DIR = Path(os.environ.get("DIRE_MAUL_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "dire-maul-rework.md"
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "dire_maul_hard_mode_effects.py"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))

(SEED, BLOOM, HIDE, SHAPE, SCYTHE, VINE, LINK, CHAIN, EYE, GAZE, GAZE_HIT, CUFFS) = range(217090, 217102)
# DMG-HM2, King Gordok, Da Court
(GAVEL, ORDER, DA_COURT, LASH, PAULDRONS, DEFIANCE, SPENT) = range(217120, 217127)
DECLARED_HM1 = range(SEED, CUFFS + 1)
DECLARED_HM2 = range(GAVEL, SPENT + 1)
DECLARED = list(DECLARED_HM1) + list(DECLARED_HM2)
HM1_SLICE = range(217090, 217120)
HM2_SLICE = range(217120, 217140)
HM_SLICES = set(HM1_SLICE) | set(HM2_SLICE)
RESERVATION = range(217040, 217160)
SEED_NPC = 301356
CREATURES = range(301355, 301360)

SCHOOL_DAMAGE = 2
HEAL = 10
APPLY_AURA = 6
DUMMY_EFFECT = 3
DUMMY_AURA = 4
PERIODIC_DAMAGE = 3
SCHOOL_ABSORB = 69
MOD_INCREASE_SPEED = 31
PERIODIC_DUMMY = 226
MOD_RATING = 189
MOD_DAMAGE_PERCENT_TAKEN = 87
HASTE_RATING_MASK = 917504
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
NO_AURA_CANCEL = 0x80000000
NO_REFLECTION = 0x00000080
NO_ACTIVE_DEFENSE = 0x00200000
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000

# dire-maul-rework.md ## Loot, "Hard mode: Alzzin the Wildshaper, The Nightmare Grove" and "Hard mode: Immol'thar,
# Chain Him Yourselves" (hub ruling 117), copied: key -> (name, item_template class, subclass, InventoryType, the doc's
# stats in order (Stamina left out)).
DOC_LIST = {
    "dmaul_hm_fel_ripe_seed": ("Fel-ripe Seed", 4, 0, 12, ("Spirit", "Mastery")),
    "dmaul_hm_wildshapers_hide": ("Wildshaper's Hide", 4, 2, 5, ("Agility", "Crit", "Proc Chance")),
    "dmaul_hm_felvine_scythe": ("Felvine Scythe", 2, 6, 17, ("Agility", "Mastery")),
    "dmaul_hm_link_of_the_binding_chain": ("Link of the Binding Chain", 4, 0, 12, ("Strength", "Dodge")),
    "dmaul_hm_eye_of_immolthar": ("Eye of Immol'thar", 4, 0, 23, ("Intellect", "Crit", "Proc Chance")),
    "dmaul_hm_summoners_severed_cuffs": ("Summoner's Severed Cuffs", 4, 1, 9, ("Spirit", "Haste", "Cooldown Haste")),
    # "Hard mode: King Gordok, Da Court" (DMG-HM2)
    "dmaul_hm_chorushs_gavel": ("Cho'Rush's Gavel", 2, 4, 13, ("Intellect", "Haste", "Cooldown Haste")),
    "dmaul_hm_chain_of_da_court": ("Chain of Da Court", 4, 0, 2, ("Versatility", "Mastery")),
    "dmaul_hm_kingslayers_pauldrons": ("Kingslayer's Pauldrons", 4, 4, 3, ("Strength", "Dodge", "Parry")),
}
DOC_TABLES = ("**Hard mode: Alzzin the Wildshaper, The Nightmare Grove**", "**Hard mode: Immol'thar, Chain Him "
              "Yourselves**", "**Hard mode: King Gordok, Da Court**")
# the doc's words -> the shape names' words
SHAPE_WORDS = {"Proc Chance": "Proc", "Cooldown Haste": "CDH"}
TRINKETS = {"dmaul_hm_fel_ripe_seed", "dmaul_hm_link_of_the_binding_chain"}
JEWELRY = {"dmaul_hm_chain_of_da_court"}             # no primary (the shared Loot lists rule)
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "dmaul_hm_fel_ripe_seed": (SEED, SpellTrigger.USE, "budget"),
    "dmaul_hm_wildshapers_hide": (HIDE, SpellTrigger.ON_EQUIP, "budget"),
    "dmaul_hm_felvine_scythe": (SCYTHE, SpellTrigger.ON_EQUIP, "budget"),
    "dmaul_hm_link_of_the_binding_chain": (LINK, SpellTrigger.USE, None),
    "dmaul_hm_eye_of_immolthar": (EYE, SpellTrigger.ON_EQUIP, "budget"),
    "dmaul_hm_summoners_severed_cuffs": (CUFFS, SpellTrigger.ON_EQUIP, None),
    "dmaul_hm_chorushs_gavel": (GAVEL, SpellTrigger.ON_EQUIP, "budget"),
    "dmaul_hm_chain_of_da_court": (DA_COURT, SpellTrigger.ON_EQUIP, "budget"),
    "dmaul_hm_kingslayers_pauldrons": (PAULDRONS, SpellTrigger.ON_EQUIP, None),
}
SCRIPTS = {
    (SEED, "spell_dmaul_item_fel_ripe_seed"), (HIDE, "spell_dmaul_item_wildshapers_hide"),
    (SHAPE, "spell_dmaul_item_wildshapers_shape"), (SCYTHE, "spell_dmaul_item_felvine_scythe"),
    (VINE, "spell_dmaul_item_felvine"), (LINK, "spell_dmaul_item_link_of_the_binding_chain"),
    (CHAIN, "spell_dmaul_item_binding_chain"), (EYE, "spell_dmaul_item_eye_of_immolthar"),
    (GAZE, "spell_dmaul_item_gaze_of_immolthar"), (GAZE_HIT, "spell_dmaul_item_gaze_of_immolthar_hit"),
    (CUFFS, "spell_dmaul_item_summoners_severed_cuffs"),
    (DA_COURT, "spell_dmaul_item_chain_of_da_court"), (PAULDRONS, "spell_dmaul_item_kingslayers_pauldrons"),
}
# The Gavel's interrupt hooks: a module AllSpellScript (no spell_script_names row).
GAVEL_HOOKS = "spell_dmaul_item_chorushs_gavel_interrupts"
# The payouts: spells the scripts cast at others or on the wearer.
PAYOUTS = (BLOOM, SHAPE, VINE, CHAIN, GAZE, GAZE_HIT, ORDER, LASH, DEFIANCE, SPENT)
# The triggered spells cast at another unit: each needs a range (a null range is near zero and fails silently).
TRIGGERED_AT_OTHERS = (BLOOM, VINE, GAZE, GAZE_HIT, LASH)

# The sizing method (the Zul'Gurub STAGE-ZGG-FX1 report, G-1 C): 0.3 x the 71 Epic item's full stat points (84 at 81
# over the hard mode ladder's primary ratio 1.0545: 79.66) x the slot multiplier x 0.1% of output per point x the
# reference output, times HARD_MODE_EFFECT_BUDGET; payouts valued at 2,500 attack power and 1,160 spell power, level 60.
SIZING_AP, SIZING_SP = 2500.0, 1160.0
FULL_POINTS_71 = 84 / 1.0545
MAJOR, MINOR = 1.0, 0.5625          # chest, two-hander / trinket, wrist, held off-hand
DPS, HPS = 2700.0, 4000.0
SIZING_TOLERANCE = 0.10
# Attempts a second that roll each proc, one roll per cast (the Zul'Gurub rates): landed weapon hits, damaging spells.
ATTEMPTS = {"weapon": 1.3, "spell": 2 / 3}
INJURED_ALLIES = 3                  # injured allies a group heal finds, on average (the Zul'Gurub Blessed Ground's)
RATING_PER_PCT = 10.0               # level 60 rating per 1% (0.1% of output per point)
INTERRUPT_EVERY_S = 40.0            # one landed interrupt every 40 s over a dungeon (pulls with nothing to stop too)
CHAIN_POTENCY = 165.0               # HM2-Q2 B (user 2026-12-07): ruling 117's flat strike, sized to the neck's budget


def _budget(slot: float, ref: float) -> float:
    return HARD_MODE_EFFECT_BUDGET * 0.3 * FULL_POINTS_71 * slot * 0.001 * ref


def _shape_words(name: str | None) -> tuple:
    return () if name is None else tuple(name.replace(" (Solo)", "").split("/"))


def _doc_words(stats: tuple) -> tuple:
    return tuple(SHAPE_WORDS.get(s, s) for s in stats)


class DireMaulHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in DECLARED}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in HM_SLICES}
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

    def _amount(self, spell_id: int, index: int) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _decl_effect(self, spell_id: int, n: int = 1):
        return self.spells[spell_id]["_spell"].effects[n - 1]

    # --- the list ------------------------------------------------------------------------------------------------

    def test_the_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "vanilla_hard_mode", key)
            self.assertIsNone(decl.base, key)                       # all new
            self.assertIsNotNone(decl.like, key)                    # a stock look
            self.assertIsNot(decl.unique_equip, False, key)         # unique-equipped (automatic for an effect item)
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup

    def test_doc_stats(self):
        for key, (_, _, _, _, stats) in DOC_LIST.items():
            decl = self.decls[key]
            words = _doc_words(stats)
            if key in JEWELRY:                                      # no primary: every stat is a secondary
                self.assertIsNone(decl.primary, key)
                self.assertEqual(set(_shape_words(decl.secondary)), set(words), key)
                continue
            self.assertEqual(_shape_words(decl.primary), words[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(words[1:]), key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout (set DIRE_MAUL_GEAR_DOCS_DIR)")
    def test_the_doc_table(self):
        """The copied tables above equal the dungeon doc's hard mode rows (names and stats, in order)."""
        text = DOC.read_text()
        rows = {}
        for title in DOC_TABLES:
            section = text.split(title, 1)[1].split("\n\n", 2)[1]
            for line in section.splitlines():
                cells = [c.strip() for c in line.strip().strip("|").split("|")]
                if len(cells) >= 4 and cells[0].startswith("**"):
                    rows[cells[0].strip("*")] = tuple(s.strip() for s in cells[3].split(","))
        self.assertEqual(rows, {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    def test_type_and_slot_follow_the_look(self):
        # like= copies class, subclass and InventoryType: every look donor is of the doc's type and slot.
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        # the Blackrock Depths hard mode two-hander constants (a socketed physical two-hander with an effect)
        self.assertEqual(declared, {"dmaul_hm_felvine_scythe": (0.5537, 0.0695),
                                    "dmaul_hm_chorushs_gavel": (0.6, None)})     # HM_SOCKETED_THIN_MULT
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, {
            "dmaul_hm_wildshapers_hide": ((Socket.RED,), 2874),
            "dmaul_hm_felvine_scythe": ((Socket.RED,), 3267),
            "dmaul_hm_eye_of_immolthar": ((Socket.RED,), 2874),
            "dmaul_hm_summoners_severed_cuffs": ((Socket.RED,), 3267),
            "dmaul_hm_chorushs_gavel": ((Socket.RED,), 3267),
            "dmaul_hm_kingslayers_pauldrons": ((Socket.BLUE,), 2871),               # tank gear: blue, +4 Dodge
        })
        for key in TRINKETS | JEWELRY:
            self.assertIsNone(self.decls[key].sockets, key)         # trinkets never
            self.assertIsNone(self.decls[key].socket_bonus, key)

    def test_every_shape_stat_is_on_every_tier(self):
        """The materialized rows: every doc stat has at least one point on every tier."""
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        mine = sorted(int(e["id"]) for e in self.reg.spells if int(e["id"]) in HM_SLICES)
        self.assertEqual(mine, list(DECLARED))
        self.assertTrue(set(DECLARED_HM2) <= set(HM2_SLICE))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul_items", {"spell": set(self.spells)}), [])
        self.assertTrue(set(DECLARED) <= set(RESERVATION))

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, {
            "SPELL_FEL_RIPE_SEED": SEED, "SPELL_FEL_RIPE_BLOOM": BLOOM, "SPELL_WILDSHAPERS_HIDE": HIDE,
            "SPELL_WILDSHAPERS_SHAPE": SHAPE, "SPELL_FELVINE_SCYTHE": SCYTHE, "SPELL_FELVINE": VINE,
            "SPELL_LINK_OF_THE_BINDING_CHAIN": LINK, "SPELL_BINDING_CHAIN": CHAIN, "SPELL_EYE_OF_IMMOLTHAR": EYE,
            "SPELL_GAZE_OF_IMMOLTHAR": GAZE, "SPELL_GAZE_OF_IMMOLTHAR_HIT": GAZE_HIT,
            "SPELL_SUMMONERS_SEVERED_CUFFS": CUFFS, "NPC_FEL_RIPE_SEED": SEED_NPC,
            "SPELL_CHORUSHS_GAVEL": GAVEL, "SPELL_ORDER_IN_DA_COURT": ORDER, "SPELL_CHAIN_OF_DA_COURT": DA_COURT,
            "SPELL_CHAIN_LASH": LASH, "SPELL_KINGSLAYERS_PAULDRONS": PAULDRONS,
            "SPELL_KINGSLAYERS_DEFIANCE": DEFIANCE, "SPELL_DEFIANCE_SPENT": SPENT,
        })
        self.assertIn(f"kSpellsDireMaulItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsHardModeHm1{{ {HM1_SLICE.start}, {HM1_SLICE.stop - 1} }}", self.header)
        self.assertIn(f"{{ {DECLARED_HM1.start}, {DECLARED_HM1.stop - 1} }},     // DMG-HM1", self.header)
        self.assertIn(f"{{ {DECLARED_HM2.start}, {DECLARED_HM2.stop - 1} }},     // DMG-HM2", self.header)
        self.assertIn(f"kSpellsHardModeHm2{{ {HM2_SLICE.start}, {HM2_SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kCreaturesDireMaulItems{{ {CREATURES.start}, {CREATURES.stop - 1} }}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            SEED: "Fel-ripe Seed", BLOOM: "Fel-ripe Bloom", HIDE: "Wildshaper's Hide", SHAPE: "Wildshaper's Shape",
            SCYTHE: "Felvine Scythe", VINE: "Felvine", LINK: "Link of the Binding Chain", CHAIN: "Binding Chain",
            EYE: "Eye of Immol'thar", GAZE: "Gaze of Immol'thar", GAZE_HIT: "Gaze of Immol'thar",
            CUFFS: "Summoner's Severed Cuffs", GAVEL: "Cho'Rush's Gavel", ORDER: "Order in Da Court",
            DA_COURT: "Chain of Da Court", LASH: "Chain Lash", PAULDRONS: "Kingslayer's Pauldrons",
            DEFIANCE: "Kingslayer's Defiance", SPENT: "Defiance Spent",
        })

    def test_the_seed(self):
        """One look in the reservation: untargetable, friendly, passive, no damage, no script, a small Thornling."""
        declared = id_blocks.declared_ids(NPCS)
        self.assertIn(SEED_NPC, set(declared["creature"]))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul_items", {"creature": {SEED_NPC}}), [])
        text = (NPCS / "hard_mode_items.py").read_text()
        self.assertEqual(re.findall(r"creature_template\((\d+), '([^']+)'", text), [(str(SEED_NPC), "Fel-ripe Seed")])
        self.assertIn("_DISPLAY_THORNLING = 14392", text)       # creature_template_model 14362 (Thornling)
        self.assertIn("_SEED_SCALE = 0.5", text)
        self.assertIn("creature_model(301356, display_id=_DISPLAY_THORNLING, scale=_SEED_SCALE, idx=0)", text)
        for column in ("unit_flags=0x2 | 0x02000000", "faction=35", "ScriptName=''", "DamageModifier=0.0",
                       "flags_extra=0x40"):
            self.assertIn(column, text)
        seed = self._script("spell_dmaul_item_fel_ripe_seed")
        for rule in ("SetReactState(REACT_PASSIVE)", "SetControlled(true, UNIT_STATE_ROOT)", "TEMPSUMMON_TIMED_DESPAWN",
                     "NPC_FEL_RIPE_SEED", "GetFirstCollisionPosition(kSeedDistance, 0.0f)", "kSeedTailMs"):
            self.assertIn(rule, seed)
        remove = seed.split("void HandleRemove", 1)[1]
        self.assertIn("m_Events.AddEventAtOffset", remove)          # never despawned inside the removal
        self.assertIn("seed->DespawnOrUnsummon()", remove)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in DECLARED}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_dmaul_item_") for name in registered))
        self.assertIn("void AddSC_dire_maul_hard_mode_items()", self.source)
        # the spells with no script: the plain payouts, and the Gavel (its hooks are an AllSpellScript)
        self.assertEqual(set(DECLARED) - {spell_id for spell_id, _ in bound},
                         {BLOOM, GAVEL, ORDER, LASH, DEFIANCE, SPENT})
        self.assertIn(f'AllSpellScript("{GAVEL_HOOKS}"', self.source)
        self.assertIn(f"new {GAVEL_HOOKS}();", self.source.split("void AddSC_dire_maul_hard_mode_items()", 1)[1])
        self.assertTrue(GAVEL_HOOKS.startswith("spell_dmaul_item_"))

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_damage_and_healing_come_from_potency(self):
        for spell_id, kind, school in ((BLOOM, "heal", School.NATURE), (VINE, "periodic", School.NATURE),
                                       (GAZE_HIT, "direct", School.SHADOW)):
            effect = self._decl_effect(spell_id)
            self.assertEqual(effect.potency_kind, kind, spell_id)
            self.assertTrue(self._effect(spell_id).get("_potency"), spell_id)
            self.assertEqual(int(self.spells[spell_id]["school"]), int(school), spell_id)
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)   # magic: spell crit
        self.assertEqual((self._decl_effect(BLOOM).sp_potency, self._decl_effect(BLOOM).ap_potency or 0), (17.0, 0))
        self.assertEqual((self._decl_effect(VINE).ap_potency, self._decl_effect(VINE).sp_potency or 0), (20.0, 0))
        self.assertEqual((self._decl_effect(GAZE_HIT).sp_potency, self._decl_effect(GAZE_HIT).ap_potency or 0),
                         (5.0, 0))
        self.assertEqual((self._effect(BLOOM)["type"], self._effect(GAZE_HIT)["type"]), (HEAL, SCHOOL_DAMAGE))
        self.assertEqual(self._effect(VINE)["apply_aura"], PERIODIC_DAMAGE)

    def test_payouts_never_proc(self):
        for spell_id in PAYOUTS + (SEED, LINK):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in (VINE, GAZE, GAZE_HIT, LASH):              # every payout that hits an enemy
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)

    def test_triggered_spells_have_a_range(self):
        for spell_id in TRIGGERED_AT_OTHERS:
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)
        # the bloom's sight is checked from the seed, the vine's jump from the corpse, the gaze from the eye
        for spell_id in (BLOOM, VINE, GAZE_HIT):
            self.assertTrue(int(self._raw(spell_id).get("AttributesEx2", 0)) & IGNORE_LINE_OF_SIGHT, spell_id)

    def test_tooltips(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        self.assertIn("After $s2 sec it blooms, healing up to $i injured allies within $a1 yd", self._description(SEED))
        self.assertIn("for $s3 sec", self._description(SEED))
        self.assertIn("$217093d", self._description(HIDE))
        self.assertIn("haste rating by $217093s1 and your movement speed by $217093s2%", self._description(HIDE))
        self.assertIn("A look only", self._description(HIDE))
        self.assertIn("every $217095t1 sec for $217095d", self._description(SCYTHE))
        self.assertIn("within $217095a2 yd", self._description(SCYTHE))
        self.assertIn("$s2% of each damaging hit", self._description(LINK))
        self.assertIn("over the next $s3 sec", self._description(LINK))
        self.assertIn("can kill", self._description(LINK))
        self.assertIn("for $217099d", self._description(EYE))
        self.assertIn("within $s1 yd of your target", self._description(CUFFS))
        self.assertIn("once every $s2 sec", self._description(CUFFS))
        self.assertIn("haste rating is increased by $217121s1 for $217121d", self._description(GAVEL))
        self.assertIn("Every $s1th melee or ranged hit in a row on one target", self._description(DA_COURT))
        self.assertIn("below $s1% health", self._description(PAULDRONS))
        self.assertIn("reduced by $217125s1% for $217125d", self._description(PAULDRONS))
        self.assertIn("cannot occur again for $217126d", self._description(PAULDRONS))
        # the unscaled spells name no spell a copy would replace
        for spell_id in (LINK, CHAIN, CUFFS, DEFIANCE, SPENT):
            for text in (self._description(spell_id), self._raw(spell_id).get("AuraDescription_Lang_enUS", "")):
                self.assertNotRegex(text, r"\$2170\d\d")

    # --- the numbers -------------------------------------------------------------------------------------------------

    def test_fel_ripe_seed(self):
        s = self.spells[SEED]
        self.assertEqual((s["duration_ms"], s["cooldown_ms"], self._raw(SEED)["StartRecoveryTime"],
                          self._raw(SEED)["StartRecoveryCategory"], self._raw(SEED)["MaxTargets"]),
                         (12000, 120000, 0, 0, 5))                  # G13 A: at most 5 a tick
        self.assertFalse(int(s.get("attributes") or 0) & PASSIVE)
        tick = self._effect(SEED, 1)
        self.assertEqual((tick["apply_aura"], tick["amplitude"], tick["implicit_target_a"]), (PERIODIC_DUMMY, 1000, 1))
        self.assertEqual((self._amount(SEED, 2), self._amount(SEED, 3)), (4, 8))   # grow 4 sec, bloom 8 sec
        self.assertEqual(s["duration_ms"], (4 + 8) * 1000)
        self.assertEqual(self._effect(BLOOM)["implicit_target_a"], 21)
        seed = self._script("spell_dmaul_item_fel_ripe_seed")
        for rule in ("SeedHeals(aurEff->GetTickNumber(), grow->GetAmount(), bloom->GetAmount())",
                     "ForEachGroupUnit(wearer, true,", "unit->GetExactDist(&_spot) > radius",
                     "unit->IsWithinLOS(_spot.GetPositionX()", "MostInjured(pick.allies, "
                     "int32(GetSpellInfo()->MaxAffectedTargets))", "TierSpell(GetSpellInfo(), SPELL_FEL_RIPE_BLOOM)",
                     "TierIdsOf(SPELL_FEL_RIPE_SEED"):
            self.assertIn(rule, seed)

    def test_wildshapers_hide(self):
        self.assertTrue(int(self.spells[HIDE]["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(HIDE)["apply_aura"], DUMMY_AURA)
        s = self.spells[SHAPE]
        self.assertEqual(s["duration_ms"], 10000)
        haste, speed = self._effect(SHAPE, 1), self._effect(SHAPE, 2)
        self.assertEqual((haste["apply_aura"], haste["misc_value"], haste["base_points"] + 1),
                         (MOD_RATING, HASTE_RATING_MASK, 100))
        self.assertEqual((speed["apply_aura"], speed["base_points"] + 1), (MOD_INCREASE_SPEED, 10))  # G9 A
        shape = self._script("spell_dmaul_item_wildshapers_shape")
        for rule in ("ShowWildshape(wearer->GetShapeshiftForm() != FORM_NONE, "
                     "wearer->HasAuraType(SPELL_AURA_TRANSFORM),", "wearer->IsMounted()",
                     "SetDisplayId(kWildshapeDisplayId)", "UndoWildshape(_shown, wearer->GetDisplayId())",
                     "RestoreDisplayId()"):
            self.assertIn(rule, shape)
        self.assertIn("kWildshapeDisplayId = 20180", self.header)

    def test_felvine(self):
        s = self.spells[VINE]
        tick, jump = self._effect(VINE, 1), self._effect(VINE, 2)
        self.assertEqual((s["duration_ms"], tick["amplitude"], tick["implicit_target_a"]), (8000, 2000, 6))
        self.assertEqual((jump["apply_aura"], jump["implicit_target_a"]), (DUMMY_AURA, 6))
        self.assertEqual(self._decl_effect(VINE, 2).radius_yards, 8.0)     # the jump's reach
        vine = self._script("spell_dmaul_item_felvine")
        for rule in ("AURA_REMOVE_BY_DEATH", "VineJumps(died,", "m_Events.AddEventAtOffset",
                     "Effects[EFFECT_1].CalcRadius"):
            self.assertIn(rule, vine)
        jumper = self.source.split("void JumpVine(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer)", "HasBreakableByDamageCrowdControlAura",
                     "PlayerSide(enemy)", "HasTierAura(enemy, SPELL_FELVINE", "NearestEligible(candidates, radius)",
                     "vine->SetMaxDuration(remainingMs)", "vine->SetDuration(remainingMs)",
                     "wearer->GetInstanceId() != instanceId"):
            self.assertIn(rule, jumper)

    def test_link_and_the_spread(self):
        s = self.spells[LINK]
        self.assertEqual((s["duration_ms"], s["cooldown_ms"], self._raw(LINK)["StartRecoveryTime"]), (10000, 120000, 0))
        absorb = self._effect(LINK, 1)
        self.assertEqual((absorb["apply_aura"], absorb["misc_value"]), (SCHOOL_ABSORB, 127))
        self.assertEqual((self._amount(LINK, 2), self._amount(LINK, 3)), (30, 6))    # G9 A, G14 A
        chain = self.spells[CHAIN]
        self.assertEqual(chain["duration_ms"], self._amount(LINK, 3) * 1000)
        self.assertEqual((self._effect(CHAIN)["apply_aura"], self._effect(CHAIN)["amplitude"]), (PERIODIC_DUMMY, 1000))
        for flag in (AURA_IS_DEBUFF, NO_IMMUNITIES, NO_AURA_CANCEL):
            self.assertTrue(int(chain["attributes"]) & flag, hex(flag))
        self.assertFalse(int(self._raw(CHAIN).get("DispelType", 0)))  # not dispellable
        link = self._script("spell_dmaul_item_link_of_the_binding_chain")
        for rule in ("amount = -1;", "SpreadTakes(KindOf(dmgInfo.GetDamageType()), dmgInfo.GetAttacker() == wearer)",
                     "SpreadPart(dmgInfo.GetDamage(), share->GetAmount())", "AfterEffectAbsorb",
                     "m_Events.AddEventAtOffset"):
            self.assertIn(rule, link)
        spread = self._script("spell_dmaul_item_binding_chain")
        for rule in ("SpreadTickAmount(_spread, last)", "AfterTick(_spread, amount)", "SELF_DAMAGE",
                     "SendSpellNonMeleeDamageLog"):
            self.assertIn(rule, spread)
        self.assertIn('GetScript<spell_dmaul_item_binding_chain>("spell_dmaul_item_binding_chain")', self.source)

    def test_eye_of_immolthar(self):
        self.assertTrue(int(self.spells[EYE]["attributes"]) & PASSIVE)
        s = self.spells[GAZE]
        tick = self._effect(GAZE)
        self.assertEqual((s["duration_ms"], tick["apply_aura"], tick["amplitude"], tick["implicit_target_a"]),
                         (8000, PERIODIC_DUMMY, 1000, 6))           # a dummy: haste adds no gaze
        growth = self._effect(GAZE_HIT, 2)
        self.assertEqual((growth["type"], growth["base_points"] + 1), (DUMMY_EFFECT, 1))
        gaze = self._script("spell_dmaul_item_gaze_of_immolthar")
        for rule in ("GazeGrowth(aurEff->GetTickNumber(), ticks)", "GazeLands(", "CastCustomSpell(target, "
                     "TierSpell(GetSpellInfo(), SPELL_GAZE_OF_IMMOLTHAR_HIT), nullptr, &growth,"):
            self.assertIn(rule, gaze)
        hit = self._script("spell_dmaul_item_gaze_of_immolthar_hit")
        self.assertIn("SetHitDamage(GetHitDamage() * _growth)", hit)

    def test_summoners_severed_cuffs(self):
        self.assertTrue(int(self.spells[CUFFS]["attributes"]) & PASSIVE)
        self.assertEqual((self._amount(CUFFS, 1), self._amount(CUFFS, 2)), (10, 20))  # G15 A
        cuffs = self._script("spell_dmaul_item_summoners_severed_cuffs")
        for rule in ("CuffsReady(NowMs(), _readyAtMs)", "spell->IsTriggered()", "spell->m_CastItem != nullptr",
                     "HasAura(SPELL_AURA_PERIODIC_HEAL)", "eventInfo.GetActor() == wearer",
                     "ForEachGroupUnit(wearer, false,", "first->IsWithinDistInMap(unit, reach)",
                     "first->IsWithinLOSInMap(unit)", "unit->HasAura(hot->Id, wearer->GetGUID())",
                     "CuffsPick(pick.allies)", "wearer->AddAura(hot, healMask, ally)",
                     "hot->Effects[i].IsAura(SPELL_AURA_PERIODIC_HEAL)",
                     "_readyAtMs = CuffsReadyAt(NowMs(), cooldownEff->GetAmount())"):
            self.assertIn(rule, cuffs)

    def test_payouts_reach_only_enemies_in_combat(self):
        for name, mark in (("spell_dmaul_item_felvine_scythe", "SPELL_FELVINE"),
                           ("spell_dmaul_item_eye_of_immolthar", "SPELL_GAZE_OF_IMMOLTHAR")):
            check = self._script(name).split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
            self.assertIn("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", check, name)
            self.assertIn(f"PayoutReaches(StateOf(wearer, victim, {mark}))", check, name)
            # the roll stamp comes first: a refused later target never rolls
            self.assertLess(check.index("FirstRollOfCast"), check.index("PayoutReaches"), name)
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("victim->IsInCombat()", "HasBreakableByDamageCrowdControlAura(wearer)", "PlayerSide(victim)",
                     "HasTierAura(victim, markBaseId, wearer->GetGUID())", "wearer->IsValidAttackTarget(victim)"):
            self.assertIn(rule, state)
        hide = self._script("spell_dmaul_item_wildshapers_hide")
        self.assertIn("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", hide)
        # every scaled family is cast by its tier's copy
        for base in ("SPELL_FEL_RIPE_BLOOM", "SPELL_WILDSHAPERS_SHAPE", "SPELL_FELVINE", "SPELL_GAZE_OF_IMMOLTHAR",
                     "SPELL_GAZE_OF_IMMOLTHAR_HIT"):
            self.assertIn(f"TierSpell(GetSpellInfo(), {base})", self.source)
        self.assertNotRegex(self.source, r"TierSpell\([^)]*\bSPELL_BINDING_CHAIN\)")
        self.assertEqual(self.source.count("LOG_DEBUG(kLog, \"dmaul-hm-items "), 11)
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_CHAIN_LASH)", self.source)
        self.assertIn("ItemSpellCopies::Resolve(gavel, SPELL_ORDER_IN_DA_COURT)", self.source)
        self.assertNotRegex(self.source, r"TierSpell\([^)]*\bSPELL_(KINGSLAYERS_DEFIANCE|DEFIANCE_SPENT)\)")

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {HIDE, SCYTHE, EYE, CUFFS, DA_COURT, PAULDRONS})
        want = {
            HIDE: (0x154, 0x1, 0x2, 0x3, 10.0, 20000),
            SCYTHE: (0x154, 0x1, 0x2, 0x3, 15.0, 10000),
            EYE: (0x11000, 0x1, 0x2, 0x3, 15.0, 14000),
            CUFFS: (0x4400, 0x7, 0x2, 0x3, 100.0, 0),
            DA_COURT: (0x154, 0x1, 0x2, 0x3, 100.0, 0),
            PAULDRONS: (0x100000, 0x0, 0x0, 0x0, 100.0, 0),     # any damage taken (the Eye of the Demon's row)
        }
        for spell_id, row in self.procs.items():
            got = (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["Chance"],
                   row["Cooldown"])
            self.assertEqual(got, want[spell_id], spell_id)
            self.assertEqual((row["SpellFamilyName"], row["Charges"]), (0, 0), spell_id)
            # the Spell.dbc columns say the same
            self.assertEqual((self._raw(spell_id)["ProcTypeMask"], self._raw(spell_id)["ProcChance"]),
                             (want[spell_id][0], int(want[spell_id][4])), spell_id)
        # the Gavel's aura procs on nothing (its hooks are global): no proc mask, no default proc entry
        self.assertEqual((self._raw(GAVEL)["ProcTypeMask"], self._raw(GAVEL)["ProcChance"]), (0, 0))

    # --- King Gordok, Da Court (DMG-HM2) ------------------------------------------------------------------------------

    def test_chorushs_gavel(self):
        gavel = self.spells[GAVEL]
        self.assertTrue(int(gavel["attributes"]) & PASSIVE)
        self.assertEqual(self._effect(GAVEL)["apply_aura"], DUMMY_AURA)
        order = self.spells[ORDER]
        self.assertFalse(int(order.get("attributes") or 0) & PASSIVE)            # a visible buff
        haste = self._effect(ORDER)
        self.assertEqual((order["duration_ms"], haste["apply_aura"], haste["misc_value"], haste["base_points"] + 1,
                          haste["implicit_target_a"]), (8000, MOD_RATING, HASTE_RATING_MASK, 100, 1))
        self.assertEqual(order["cooldown_ms"], 0)                                # no internal cooldown (G11 A)
        hooks = self.source.split(f"class {GAVEL_HOOKS} ", 1)[1].split("\n};\n", 1)[0]
        for rule in ("ALLSPELLHOOK_ON_CAST_CANCEL", "ALLSPELLHOOK_ON_CAST }", "if (bySelf || !caster || !spellInfo)",
                     "SPELL_PREVENTION_TYPE_SILENCE", "SPELL_INTERRUPT_FLAG_INTERRUPT",
                     "CHANNEL_INTERRUPT_FLAG_INTERRUPT", "cast.playerSide = PlayerSide(caster)",
                     "StampsInterrupt(cast)", "!caster->IsPlayer()", "HasEffect(SPELL_EFFECT_INTERRUPT_CAST)",
                     "GavelTierOf(caster)", "SpendStampOfHitTarget(spell, caster, NowMs())", "GavelCredits(credit)"):
            self.assertIn(rule, hooks)
        spend = self.source.split("bool SpendStampOfHitTarget(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("info.missCondition != SPELL_MISS_NONE", "StampedThisTick(data->stamp, nowMs)",
                     "data->stamp = InterruptStamp{}"):
            self.assertIn(rule, spend)
        self.assertIn('kInterruptStampKey = "dmaul_gavel"', self.source)
        self.assertLessEqual(len("dmaul_gavel"), 15)                             # the small-string buffer

    def test_chain_of_da_court(self):
        self.assertTrue(int(self.spells[DA_COURT]["attributes"]) & PASSIVE)
        self.assertEqual(self._amount(DA_COURT, 1), 5)                           # every fifth hit
        lash = self.spells[LASH]
        self.assertEqual(int(lash["school"]), int(School.NORMAL))
        self.assertEqual(int(self._raw(LASH)["DefenseType"]), 2)                 # melee: armor applies
        self.assertTrue(int(lash["attributes"]) & NO_ACTIVE_DEFENSE)             # no dodge, parry or block
        self.assertEqual((self._decl_effect(LASH).potency_kind, self._effect(LASH)["type"]), ("direct", SCHOOL_DAMAGE))
        self.assertEqual(self._effect(LASH)["implicit_target_a"], 6)
        chain = self._script("spell_dmaul_item_chain_of_da_court")
        for rule in ("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", "PlayerSide(victim)",
                     "CountChainHit(_count, victim->GetGUID().GetRawValue(), aurEff->GetAmount())",
                     "TierSpell(GetSpellInfo(), SPELL_CHAIN_LASH)", "wearer->IsValidAttackTarget(victim)"):
            self.assertIn(rule, chain)
        check = chain.split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
        self.assertNotIn("CountChainHit", check)                                 # counted on the proc, not the check

    def test_kingslayers_pauldrons(self):
        self.assertTrue(int(self.spells[PAULDRONS]["attributes"]) & PASSIVE)
        self.assertEqual(self._amount(PAULDRONS, 1), 30)                         # G17 A: the 30% line
        guard = self.spells[DEFIANCE]
        dr = self._effect(DEFIANCE)
        self.assertEqual((guard["duration_ms"], dr["apply_aura"], dr["base_points"] + 1, dr["misc_value"]),
                         (8000, MOD_DAMAGE_PERCENT_TAKEN, -20, 127))              # 20% on every tier (G9 A)
        self.assertFalse(int(guard.get("attributes") or 0) & PASSIVE)
        spent = self.spells[SPENT]
        self.assertEqual(spent["duration_ms"], 120000)                           # the 2 min lockout
        for flag in (AURA_IS_DEBUFF, NO_IMMUNITIES):
            self.assertTrue(int(spent["attributes"]) & flag, hex(flag))
        self.assertFalse(int(self._raw(SPENT).get("DispelType", 0)))
        # kept through death, the same rule as the Eye of the Demon's Closed Eye 217072 (DMG-R n3)
        self.assertTrue(int(self._raw(SPENT)["AttributesEx3"]) & ATTR3_ALLOW_AURA_WHILE_DEAD)
        pauldrons = self._script("spell_dmaul_item_kingslayers_pauldrons")
        for rule in ("PauldronsTrigger(wearer->GetHealth(), damage->GetDamage(), wearer->GetMaxHealth(), "
                     "line->GetAmount(),", "wearer->HasAura(SPELL_DEFIANCE_SPENT)",
                     "CastSpell(wearer, SPELL_KINGSLAYERS_DEFIANCE,"):
            self.assertIn(rule, pauldrons)
        handle = pauldrons.split("void HandleProc", 1)[1]
        # the lockout only once the guard landed
        self.assertLess(handle.index("if (!wearer->HasAura(SPELL_KINGSLAYERS_DEFIANCE))"),
                        handle.index("CastSpell(wearer, SPELL_DEFIANCE_SPENT,"))

    # --- the tiers ---------------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The copy families: the bloom, the vine and the gaze grow on the primary ratio, the shape's haste rating on
        the secondary curve; the speed, every DUMMY number, duration and radius stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        families = {SEED: [SEED, BLOOM], HIDE: [HIDE, SHAPE], SCYTHE: [SCYTHE, VINE], EYE: [EYE, GAZE, GAZE_HIT],
                    GAVEL: [GAVEL, ORDER], DA_COURT: [DA_COURT, LASH]}
        for root, family in families.items():
            self.assertEqual(index.family(root), family, root)
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self.assertTrue(item_spell_copies.is_secondary_curve_rating(self._decl_effect(SHAPE)))
        self.assertTrue(item_spell_copies.is_secondary_curve_rating(self._decl_effect(ORDER)))
        # Kingslayer's Pauldrons is no family: one spell for every tier
        self.assertEqual(self.decls["dmaul_hm_kingslayers_pauldrons"].spells[0].scale, None)
        # the hard mode ladder's ratios (the Uldaman test's, from the replayed itemization tables)
        tiers = ((1.0545, 1.3667, 137), (1.1091, 1.8444, 184), (1.2545, 2.5111, 251))
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, 1)}
        for ratio, rating_ratio, rating in tiers:
            copies = {}
            for root, family in families.items():
                copies.update(item_spell_copies.build_copies(index, family, remap, ratio, "test", rating_ratio))
            self.assertAlmostEqual(copies[BLOOM].effects[0].sp_potency, 17.0 * ratio)
            self.assertAlmostEqual(copies[VINE].effects[0].ap_potency, 20.0 * ratio)
            self.assertAlmostEqual(copies[GAZE_HIT].effects[0].sp_potency, 5.0 * ratio)
            shape = [e.base_points + 1 for e in copies[SHAPE].effects if e]
            self.assertEqual(shape, [rating, 10], ratio)                       # the speed stays (G9 A)
            self.assertEqual([e.base_points + 1 for e in copies[SEED].effects if e], [1, 4, 8])
            self.assertEqual(copies[GAZE_HIT].effects[1].base_points + 1, 1)  # the growth's default
            for base in (SEED, SHAPE, VINE, GAZE):
                self.assertEqual(copies[base].duration_ms, self.spells[base]["duration_ms"], base)
            self.assertEqual(copies[VINE].effects[1].radius_yards, 8.0)
            self.assertEqual(copies[SEED].effects[0].radius_yards, 8.0)
            # DMG-HM2: the Gavel's haste on the secondary curve, the Chain's strike on the primary ratio, the count
            # and the 8 s stay
            self.assertEqual([e.base_points + 1 for e in copies[ORDER].effects if e], [rating], ratio)
            self.assertEqual(copies[ORDER].duration_ms, 8000)
            self.assertAlmostEqual(copies[LASH].effects[0].base_potency, CHAIN_POTENCY * ratio)
            self.assertEqual([e.base_points + 1 for e in copies[DA_COURT].effects if e], [5])

    # --- the sizing --------------------------------------------------------------------------------------------------

    def _value(self, spell_id: int, n: int = 1, ap: float = SIZING_AP, sp: float = SIZING_SP) -> float:
        """One payout at level 60 and the sizing stats (the Zul'Gurub method: the 5% roll average on a direct hit)."""
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(spell_id, n)
        kind = effect.potency_kind
        t_ms = effect.amplitude if kind in ("periodic", "heal_periodic") else effect.time_basis_ms
        resolved = potency.resolve(potency.PotencyEffect(sp_potency=effect.sp_potency or 0,
                                                         ap_potency=effect.ap_potency or 0, kind=kind, t_ms=t_ms), 60)
        roll = 1.05 if kind == "direct" else 1.0
        return resolved.level60_value * roll + resolved.sp_coefficient * sp + resolved.ap_coefficient * ap

    def _every(self, aura: int, attempts: float) -> float:
        """The seconds between procs of an aura: its internal cooldown, then the wait at its chance."""
        return self.procs[aura]["Cooldown"] / 1000 + 1.0 / (self.procs[aura]["Chance"] / 100 * attempts)

    def _sizing(self) -> list:
        """(name, average value per second, slot multiplier, reference output) for every sized payout."""
        s = self.spells
        blooms = self._amount(SEED, 3) * 1000 // self._effect(SEED, 1)["amplitude"]
        seed = blooms * INJURED_ALLIES * self._value(BLOOM) / (s[SEED]["cooldown_ms"] / 1000)
        uptime = s[SHAPE]["duration_ms"] / 1000 / self._every(HIDE, ATTEMPTS["weapon"])
        hide = self._amount(SHAPE, 1) / RATING_PER_PCT * 0.01 * uptime * DPS
        vine_ticks = s[VINE]["duration_ms"] // self._effect(VINE)["amplitude"]
        vine = vine_ticks * self._value(VINE) / self._every(SCYTHE, ATTEMPTS["weapon"])
        gazes = s[GAZE]["duration_ms"] // self._effect(GAZE)["amplitude"]
        total = gazes * (gazes + 1) // 2                            # tick n deals n times the first
        eye = total * self._value(GAZE_HIT) / self._every(EYE, ATTEMPTS["spell"])
        gavel = self._amount(ORDER, 1) / RATING_PER_PCT * 0.01 * (s[ORDER]["duration_ms"] / 1000 / INTERRUPT_EVERY_S) \
            * DPS
        return [
            ("Fel-ripe Seed (bloom)", seed, MINOR, HPS),
            ("Wildshaper's Hide (shape)", hide, MAJOR, DPS),
            ("Felvine Scythe (vine, one target)", vine, MAJOR, DPS),
            ("Eye of Immol'thar (gaze)", eye, MINOR, DPS),
            ("Cho'Rush's Gavel (haste)", gavel, MINOR, DPS),
        ]

    def test_hard_mode_sizing(self):
        """G-1 C: every sized payout, recomputed from its potency, chance and internal cooldown, is worth
        HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within 10%."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        for name, got, slot, ref in self._sizing():
            want = _budget(slot, ref)
            self.assertLessEqual(abs(got / want - 1.0), SIZING_TOLERANCE, f"{name}: {got:.1f} against {want:.1f}")

    def _lash_per_second(self) -> float:
        """Chain of Da Court: one strike every `every` landed hits, its base potency at level 60 (the 5% roll average),
        before armor."""
        from lib import potency  # noqa: PLC0415

        effect = self._decl_effect(LASH)
        resolved = potency.resolve(potency.PotencyEffect(base_potency=effect.base_potency, kind=effect.potency_kind,
                                                         t_ms=effect.time_basis_ms), 60)
        return ATTEMPTS["weapon"] / self._amount(DA_COURT, 1) * resolved.level60_value * 1.05

    def test_chain_of_da_court_meets_the_budget(self):
        """Hub ruling 117's flat strike (no attack or spell power), sized by HM2-Q2 B (user 2026-12-07) to 165 potency:
        the G-1 C budget on the neck before armor, within the sizing tolerance (ruling 117's 100 was 0.61 of it)."""
        lash = self._decl_effect(LASH)
        self.assertEqual((lash.base_potency, lash.sp_potency or 0, lash.ap_potency or 0), (CHAIN_POTENCY, 0, 0))
        share = self._lash_per_second() / _budget(MINOR, DPS)
        self.assertLessEqual(abs(share - 1.0), SIZING_TOLERANCE, f"{share:.2f} of the budget")

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3 and no rating stack below +10."""
        for spell_id in DECLARED:
            for effect in self.spells[spell_id]["_spell"].effects:
                if effect is None:
                    continue
                for value in (effect.ap_potency, effect.sp_potency):
                    if value:
                        self.assertGreaterEqual(value, 3.0, spell_id)
        self.assertGreaterEqual(self._amount(SHAPE, 1), 10)
        self.assertGreaterEqual(self._amount(ORDER, 1), 10)


if __name__ == "__main__":
    unittest.main()
