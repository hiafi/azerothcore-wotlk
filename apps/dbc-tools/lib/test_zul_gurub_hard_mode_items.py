"""
The Zul'Gurub item effects (the Zul'Gurub gear stage, ZGG-FX1 and ZGG-FX2): the list effects in
source/items/zul_gurub_effects.py, the hard mode items in source/items/zul_gurub_hard_mode.py and their effects in
source/items/zul_gurub_hard_mode_effects.py, the look-only helpers in source/npcs/zul_gurub/hard_mode_items.py and the
scripts in modules/mod-dungeon-bosses (src/ZulGurub/hard_mode_items.cpp, ZulGurubHardModeItemsLogic.h). The 112 list
items themselves are ZGG-LIST's (lib/test_zul_gurub_items.py).

Checks (FX-1: the list effects; Jeklik, Venoxis and Mar'li's hard mode items; FX-2: Thekal, Arlokk and Hakkar's):
  - the hard mode list: the spec's items (docs/dungeons/zul-gurub-rework.md ## Loot, the "Hard mode" tables; copied
    below because docs/ is not in every checkout), all new on the one-tier hard mode ladder, Bind on Pickup, not
    unique-equipped (Z15 A), a stock look, the doc's type, slot and stats, the sockets of GEAR-FACTS section 5, and
    every shape stat on the materialized row;
  - every effect spell and helper creature sits in the `zul_gurub_items` reservation, the C++ header names the same
    ids, every scripted_by() name is a script hard_mode_items.cpp registers;
  - each hard mode item carries its spell with the right trigger and no scale (one tier); the list effects' families,
    copies and ratios (damage and healing by potency, the Reel and the Vial on the secondary curve, Thousand Cuts and
    the mana by the primary ratio);
  - damage and healing come from potency (never DmgClass NONE), every triggered spell has a range, every tooltip
    placeholder is expanded, EquippedItemClass -1, payouts never proc, every proc aura has an explicit spell_proc row;
  - the scripts' rules: one roll per cast, payouts only on enemies in combat, the ground heals players only;
    Corrupted Blood never reaches a player, never outlives the fight and spreads linearly with a cap;
  - ZGG-FX3 (the designer rulings G-1 to G-19): every hard mode payout sized at HARD_MODE_EFFECT_BUDGET (1.5) times
    the removed budget, recomputed from the data (`SIZING`), no potency below 3 and no rating stack below +10; the
    Fang's one roll per cleave; the dive's line; Tiger's Rend's release; the Shroud's fixed clock; Zin'rokh's Chance
    on hit; the Staff's two payouts.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_hard_mode_items.py
"""

from __future__ import annotations

import math
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import RANGE_SELF, School  # noqa: E402
from lib.dsl.registry import pot_text  # noqa: E402
from lib.dsl.items import EFFECT_BUDGET_MULT, Socket, SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import (  # noqa: E402
    _load_items_registry, assert_shape_stats_on_every_tier, materialized_tier_stats,
)

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
HEADER = MODULE_DIR / "ZulGurubHardModeItemsLogic.h"
SCRIPT = MODULE_DIR / "hard_mode_items.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DOC = REPO_ROOT / "docs" / "dungeons" / "zul-gurub-rework.md"

RESERVATION = range(216400, 216500)
EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "zul_gurub_hard_mode_effects.py"
# G-1 C: the one sizing constant, read from the effects module's source (importing it outside a registry load would
# declare its spells twice).
HARD_MODE_EFFECT_BUDGET = float(re.search(r"^HARD_MODE_EFFECT_BUDGET = ([0-9.]+)$", EFFECTS_FILE.read_text(),
                                          re.M).group(1))
CREATURES = range(301340, 301350)

# --- the list effects (216400-216419) --------------------------------------------------------------------------------
(DRAIN, CRUSH, SLICE, DECAP, BOLT, BRAIN, REEL, CUTS, CUTS_BUFF, TIDE, DRAIN_HEAL, DECAP_STRIKE) = (
    216400, 216401, 216402, 216403, 216404, 216405, 216406, 216407, 216408, 216409, 216410, 216411)
LIST_EFFECTS = (DRAIN, CRUSH, SLICE, DECAP, BOLT, BRAIN, REEL, CUTS, CUTS_BUFF, TIDE, DRAIN_HEAL, DECAP_STRIKE)
# The names ZGG-LIST imports from source/items/zul_gurub_effects.py (HANDOFF section 5.1), and what carries them.
LIST_NAMES = {
    "hakkari_drain_life_216400": DRAIN, "jekliks_crushing_blow_216401": CRUSH, "zulian_slice_216402": SLICE,
    "decapitate_216403": DECAP, "arlokks_shadow_bolt_216404": BOLT, "brain_boost_216405": BRAIN,
    "broken_reel_216406": REEL, "renatakis_thousand_cuts_216407": CUTS, "low_tide_216409": TIDE,
}

# --- the hard mode effects (FX-1: 216420-216449) ---------------------------------------------------------------------
(SCREECH, WINGS, DIVE, FANG, VENOM, CENSER, CLEANSE, GROUND, GROUND_HEAL, SPINNERET, SILK, BITE,
 GROUND_PULSE) = range(216420, 216433)
FX1_EFFECTS = tuple(range(216420, 216433))
SPIDERLING = 301340

# --- the hard mode effects (FX-2: 216450-216499) ---------------------------------------------------------------------
(OATH, BLESSING, REND, BLEED, SHROUD, STALK, AMBUSH, MARK, MARK_DOT, ZINROKH_RETIRED, DRINK, DRINK_HEAL, HEARTSPIKE,
 BLOOD, BLOOD_SPREAD, LONGBOW, WOUND, PLEDGE, FAVOR, BULWARK, AID_TIGER, AID_PANTHER, AID_SERPENT, AID_BAT, AID_SPIDER,
 POUNCE, SCEPTER, SIPHON, SIPHON_HEAL, FURY, AMBUSH_RANGED, FAVOR_HEAL) = range(216450, 216482)
# 216459 (Zin'rokh's Equip aura) retired by G-18 B: the sword is a Chance on hit carrying DRINK itself.
FX2_EFFECTS = tuple(i for i in range(216450, 216482) if i != ZINROKH_RETIRED)
LOA_AIDS = (AID_TIGER, AID_PANTHER, AID_SERPENT, AID_BAT, AID_SPIDER)
PANTHER = 301341
LOA = (301342, 301343, 301344, 301345, 301346)
HELPERS = {SPIDERLING: "Broodmother's Spiderling", PANTHER: "Shadow Panther", 301342: "Shirvallah", 301343: "Bethekk",
           301344: "Hethiss", 301345: "Hir'eek", 301346: "Shadra"}

SCHOOL_DAMAGE = 2
HEAL = 10
APPLY_AURA = 6
DUMMY_AURA = 4
PERIODIC_DAMAGE = 3
MOD_RATING = 189
NO_REFLECTION = 0x00000080
IGNORE_LINE_OF_SIGHT = 0x00000004
SUPPRESS_CASTER_PROCS = 0x00010000
PASSIVE = 0x00000040

# zul-gurub-rework.md ## Loot, the "Hard mode" tables, copied (FX-1's three priests): key -> (name, item_template
# class, subclass, InventoryType, the doc's stats in order (Stamina left out)).
DOC_LIST = {
    "zghm_hireeks_screech": ("Hir'eek's Screech", 4, 0, 12, ("Intellect", "Haste")),
    "zghm_wings_of_vengeance": ("Wings of Vengeance", 4, 1, 16, ("Agility", "Haste", "Proc")),
    "zghm_hethiss_shed_fang": ("Hethiss's Shed Fang", 2, 15, 13, ("Agility", "Mastery")),
    "zghm_censer_of_serenity": ("Censer of Serenity", 4, 0, 23, ("Spirit", "Mastery", "CDH")),
    "zghm_shadras_spinneret": ("Shadra's Spinneret", 4, 0, 12, ("Dodge", "Versatility")),
    "zghm_broodmothers_silk_leggings": ("Broodmother's Silk Leggings", 4, 1, 7, ("Intellect", "Crit", "Mastery")),
    # FX-2
    "zghm_shirvallahs_oath": ("Shirvallah's Oath", 4, 0, 11, ("Mastery", "Proc")),
    "zghm_tigers_rend": ("Tiger's Rend", 2, 13, 21, ("Agility", "Haste")),
    "zghm_bethekks_shroud": ("Bethekk's Shroud", 4, 2, 1, ("Agility", "Crit", "Versatility")),
    "zghm_mark_of_arlokk": ("Mark of Arlokk", 4, 0, 2, ("Crit", "Mastery")),
    "zghm_zinrokh_devourer_of_worlds": ("Zin'rokh, Devourer of Worlds", 2, 8, 17, ("Strength", "Crit", "Haste")),
    "zghm_heartspike_of_the_blood_god": ("Heartspike of the Blood God", 2, 15, 21, ("Intellect", "Versatility")),
    "zghm_bloodletters_longbow": ("Bloodletter's Longbow", 2, 2, 15, ("Agility", "Proc")),
    "zghm_staff_of_the_blood_pledge": ("Staff of the Blood Pledge", 2, 10, 17, ("Intellect", "Mastery", "Proc")),
    "zghm_bulwark_of_the_five_loa": ("Bulwark of the Five Loa", 4, 6, 14, ("Strength", "Dodge", "Parry")),
    "zghm_scepter_of_the_soulflayer": ("Scepter of the Soulflayer", 2, 4, 21, ("Spirit", "Haste")),
}
NO_PRIMARY = {"zghm_shadras_spinneret", "zghm_shirvallahs_oath", "zghm_mark_of_arlokk"}
TRINKETS = {"zghm_hireeks_screech", "zghm_shadras_spinneret"}
JEWELRY = {"zghm_shirvallahs_oath", "zghm_mark_of_arlokk"}
# key -> (spell, trigger)
ITEM_SPELLS = {
    "zghm_hireeks_screech": (SCREECH, SpellTrigger.USE),
    "zghm_wings_of_vengeance": (WINGS, SpellTrigger.ON_EQUIP),
    "zghm_hethiss_shed_fang": (FANG, SpellTrigger.ON_EQUIP),
    "zghm_censer_of_serenity": (CENSER, SpellTrigger.ON_EQUIP),
    "zghm_shadras_spinneret": (SPINNERET, SpellTrigger.USE),
    "zghm_broodmothers_silk_leggings": (SILK, SpellTrigger.ON_EQUIP),
    "zghm_shirvallahs_oath": (OATH, SpellTrigger.ON_EQUIP),
    "zghm_tigers_rend": (REND, SpellTrigger.ON_EQUIP),
    "zghm_bethekks_shroud": (SHROUD, SpellTrigger.ON_EQUIP),
    "zghm_mark_of_arlokk": (MARK, SpellTrigger.ON_EQUIP),
    "zghm_zinrokh_devourer_of_worlds": (DRINK, SpellTrigger.CHANCE_ON_HIT),   # G-18 B
    "zghm_heartspike_of_the_blood_god": (HEARTSPIKE, SpellTrigger.ON_EQUIP),
    "zghm_bloodletters_longbow": (LONGBOW, SpellTrigger.ON_EQUIP),
    "zghm_staff_of_the_blood_pledge": (PLEDGE, SpellTrigger.ON_EQUIP),
    "zghm_bulwark_of_the_five_loa": (BULWARK, SpellTrigger.ON_EQUIP),
    "zghm_scepter_of_the_soulflayer": (SCEPTER, SpellTrigger.ON_EQUIP),
}
# GEAR-FACTS section 5: one socket on all but the trinkets, the ring and the neck.
SOCKETS = {
    "zghm_wings_of_vengeance": ((Socket.RED,), 3267),
    "zghm_hethiss_shed_fang": ((Socket.RED,), 2874),
    "zghm_censer_of_serenity": ((Socket.RED,), 2874),
    "zghm_broodmothers_silk_leggings": ((Socket.RED,), 2874),
    "zghm_tigers_rend": ((Socket.RED,), 3267),
    "zghm_bethekks_shroud": ((Socket.RED,), 2874),
    "zghm_zinrokh_devourer_of_worlds": ((Socket.RED,), 2874),
    "zghm_heartspike_of_the_blood_god": ((Socket.RED,), 2874),
    "zghm_bloodletters_longbow": ((Socket.RED,), 2874),
    "zghm_staff_of_the_blood_pledge": ((Socket.RED,), 2874),
    "zghm_bulwark_of_the_five_loa": ((Socket.BLUE,), 2871),     # tank gear: blue, +4 Dodge
    "zghm_scepter_of_the_soulflayer": ((Socket.RED,), 3267),
}
SCRIPTS = {
    (WINGS, "spell_zg_item_wings_of_vengeance"), (DIVE, "spell_zg_item_vengeful_dive"),
    (FANG, "spell_zg_item_wound_on_hit"), (CENSER, "spell_zg_item_censer_of_serenity"),
    (GROUND_PULSE, "spell_zg_item_blessed_ground"), (SILK, "spell_zg_item_broodmothers_silk_leggings"),
    (BITE, "spell_zg_item_spiderling_bite"),
    (OATH, "spell_zg_item_one_roll_per_cast"), (PLEDGE, "spell_zg_item_staff_of_the_blood_pledge"),
    (REND, "spell_zg_item_tigers_rend"), (LONGBOW, "spell_zg_item_wound_on_hit"),
    (SHROUD, "spell_zg_item_bethekks_shroud"),
    (MARK, "spell_zg_item_mark_of_arlokk"), (MARK_DOT, "spell_zg_item_shadow_panther"),
    (HEARTSPIKE, "spell_zg_item_heartspike"), (BLOOD, "spell_zg_item_corrupted_blood"),
    (BLOOD_SPREAD, "spell_zg_item_corrupted_blood"), (BULWARK, "spell_zg_item_bulwark_of_the_five_loa"),
    (SCEPTER, "spell_zg_item_scepter_of_the_soulflayer"), (SIPHON, "spell_zg_item_soul_siphon"),
} | {(aid, "spell_zg_item_loa_aid") for aid in LOA_AIDS}
# spell_proc HitMask: landed normal or critical hits unless named here
HIT_MASKS = {OATH: 0x2, BULWARK: 0x40}

# The sizing method (STAGE-ZGG-FX1 report; G-1 C): 0.3 x the 81 Epic item's full stat points (84 x the slot
# multiplier) x 0.1% of output per point x the reference output, times HARD_MODE_EFFECT_BUDGET; payouts valued at
# 2,500 attack power and 1,160 spell power (the potency R parity), level 60.
SIZING_AP, SIZING_SP = 2500.0, 1160.0
MAJOR, MINOR = 1.0, 0.5625          # legs, head, two-handers / cloak, one-handers, off-hands, neck, bow, shield
DPS, HPS = 2700.0, 4000.0
SIZING_TOLERANCE = 0.10
# Attempts a second that roll each proc, one roll per cast (the FX-1 and FX-2 sizing's rates): landed melee hits,
# melee and ranged hits, damaging spells, direct heals, the Mark's attacks and spells, a tank's blocks.
ATTEMPTS = {"melee": 1.2, "weapon": 1.3, "spell": 2 / 3, "heal": 2 / 3, "mark": 10 / 3, "block": 0.5}
INJURED_ALLIES = 3                  # injured allies a group heal finds, on average (Blessed Ground, Soul Siphon)
AMBUSH_LAND_S = 0.5                 # the wait for the next landed attack once the stalk is up


def _budget(slot: float, ref: float) -> float:
    return HARD_MODE_EFFECT_BUDGET * 0.3 * 84 * slot * 0.001 * ref


def _dot_stacks(rate: float, duration_s: float, cap: int = 1, procs: int = 1) -> float:
    """The average stacks of a damage over time that a proc at `rate` a second applies and refreshes (the duration
    restarts, the tick timer keeps: a lapse is lost time). One proc a stack: P(at least k stacks) = (1 - e^(-rate x
    duration))^k, summed to `cap`. `procs` > 1 (one stack, a new one replaces the old; Savage Rend's Gathering Fury):
    the uptime is E[min(Erlang(procs), duration)] / E[Erlang(procs)], the sum over j < procs of P(Poisson(rate x
    duration) > j), divided by `procs`."""
    x = rate * duration_s
    if procs == 1:
        return sum((1.0 - math.exp(-x)) ** k for k in range(1, cap + 1))
    assert cap == 1, "a multi-proc application never stacks"
    pmf, cdf, covered = math.exp(-x), 0.0, 0.0
    for j in range(procs):
        cdf += pmf
        covered += 1.0 - cdf
        pmf *= x / (j + 1)
    return covered / procs


def _shape_words(name: str | None) -> tuple:
    if not name:
        return ()
    name = re.sub(r" \((Solo|Any)(, Any)?\)", "", name)
    return tuple(name.split("/"))


class ZulGurubItemEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in RESERVATION}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in RESERVATION}
        cls.source = SCRIPT.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _effect(self, spell_id: int, n: int = 1) -> dict:
        return self.spells[spell_id][f"effect{n}"]

    def _decl_effect(self, spell_id: int, n: int = 1):
        return self.spells[spell_id]["_spell"].effects[n - 1]

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_their_reservation(self):
        self.assertEqual(sorted(self.spells), sorted(LIST_EFFECTS + FX1_EFFECTS + FX2_EFFECTS))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub_items", {"spell": set(self.spells)}), [])
        # source/npcs/zul_gurub/ is shared with the raid build's boss files (their creatures sit in the `zul_gurub`
        # reservation and are pinned by test_zul_gurub_kit.py): this file's helpers are the package's creatures inside
        # the `zul_gurub_items` reservation, and nothing else of the package lands there.
        items = id_blocks.RESERVATIONS["zul_gurub_items"]["creature"]
        declared = {e for e in id_blocks.declared_ids(NPCS)["creature"] if items["start"] <= e <= items["end"]}
        self.assertEqual(declared, set(HELPERS))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub_items", {"creature": set(HELPERS)}), [])

    def test_the_list_names_exist(self):
        """The names ZGG-LIST imports (HANDOFF section 5.1) are declared with their ids."""
        text = (TOOL_ROOT / "source" / "items" / "zul_gurub_effects.py").read_text()
        for name, spell_id in LIST_NAMES.items():
            self.assertRegex(text, rf"\n{name} = [_a-z]+\(\s*(id=)?{spell_id}\b", name)

    def test_the_cpp_header_names_the_same_ids(self):
        text = HEADER.read_text()
        named = {name: int(value) for name, value in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+)", text)}
        self.assertEqual(named, {
            "SPELL_HIREEKS_SCREECH": SCREECH, "SPELL_WINGS_OF_VENGEANCE": WINGS, "SPELL_VENGEFUL_DIVE": DIVE,
            "SPELL_HETHISS_SHED_FANG": FANG, "SPELL_HETHISS_VENOM": VENOM, "SPELL_CENSER_OF_SERENITY": CENSER,
            "SPELL_SERENE_CLEANSE": CLEANSE, "SPELL_BLESSED_GROUND": GROUND, "SPELL_BLESSED_GROUND_HEAL": GROUND_HEAL,
            "SPELL_SHADRAS_SPINNERET": SPINNERET, "SPELL_BROODMOTHERS_SILK_LEGGINGS": SILK,
            "SPELL_SPIDERLING_BITE": BITE, "SPELL_BLESSED_GROUND_PULSE": GROUND_PULSE,
            "NPC_BROODMOTHERS_SPIDERLING": SPIDERLING,
            "SPELL_SHIRVALLAHS_OATH": OATH, "SPELL_TIGERS_BLESSING": BLESSING, "SPELL_TIGERS_REND": REND,
            "SPELL_SAVAGE_REND": BLEED, "SPELL_BETHEKKS_SHROUD": SHROUD, "SPELL_BETHEKKS_STALK": STALK,
            "SPELL_BETHEKKS_AMBUSH": AMBUSH, "SPELL_MARK_OF_ARLOKK": MARK, "SPELL_MARK_OF_ARLOKK_MARK": MARK_DOT,
            "SPELL_BLOOD_DRINK": DRINK, "SPELL_BLOOD_DRINK_HEAL": DRINK_HEAL,
            "SPELL_HEARTSPIKE": HEARTSPIKE, "SPELL_CORRUPTED_BLOOD": BLOOD,
            "SPELL_CORRUPTED_BLOOD_SPREAD": BLOOD_SPREAD,
            "SPELL_BLOODLETTERS_LONGBOW": LONGBOW, "SPELL_BLOODLETTERS_WOUND": WOUND,
            "SPELL_STAFF_OF_THE_BLOOD_PLEDGE": PLEDGE, "SPELL_HAKKARS_FAVOR": FAVOR,
            "SPELL_BULWARK_OF_THE_FIVE_LOA": BULWARK, "SPELL_SHIRVALLAHS_AID": AID_TIGER,
            "SPELL_BETHEKKS_AID": AID_PANTHER, "SPELL_HETHISS_AID": AID_SERPENT, "SPELL_HIREEKS_AID": AID_BAT,
            "SPELL_SHADRAS_AID": AID_SPIDER, "SPELL_TIGERS_POUNCE": POUNCE,
            "SPELL_SCEPTER_OF_THE_SOULFLAYER": SCEPTER, "SPELL_SOUL_SIPHON": SIPHON,
            "SPELL_SOUL_SIPHON_HEAL": SIPHON_HEAL, "SPELL_GATHERING_FURY": FURY,
            "SPELL_BETHEKKS_AMBUSH_RANGED": AMBUSH_RANGED, "SPELL_HAKKARS_FAVOR_HEAL": FAVOR_HEAL,
            "NPC_SHADOW_PANTHER": PANTHER, "NPC_LOA_SHIRVALLAH": LOA[0],
            "NPC_LOA_BETHEKK": LOA[1], "NPC_LOA_HETHISS": LOA[2], "NPC_LOA_HIREEK": LOA[3], "NPC_LOA_SHADRA": LOA[4],
        })
        self.assertIn(f"kSpellsZulGurubItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", text)
        self.assertIn(f"kCreaturesZulGurubItems{{ {CREATURES.start}, {CREATURES.stop - 1} }}", text)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in RESERVATION}
        self.assertEqual(bound, SCRIPTS)
        self.assertEqual({name for _, name in bound}, registered)
        for _, name in bound:
            self.assertTrue(name.startswith("spell_zg_item_"), name)  # the build's boss scripts use spell_zg_
        self.assertIn("void AddSC_zg_hard_mode_items()", self.source)

    def test_the_helpers(self):
        text = (NPCS / "hard_mode_items.py").read_text()
        names = {int(i): double or single for i, double, single
                 in re.findall(r"creature_template\((\d+), (?:\"([^\"]+)\"|'([^']+)')", text)}
        self.assertEqual(names, HELPERS)
        models = re.findall(r"creature_model\((\d+), display_id=([_A-Z]+), scale=([_A-Z0-9.]+)", text)
        self.assertEqual(sorted(int(m[0]) for m in models), sorted(HELPERS))    # one stock model each
        self.assertEqual(text.count("**_HELPER)"), len(HELPERS))                 # every one look-only
        header = HEADER.read_text()
        panther_stay = int(re.search(r"kPantherStayMs = (\d+)", header).group(1))
        self.assertGreater(panther_stay, self.spells[MARK_DOT]["duration_ms"])
        loa_stay = int(re.search(r"kLoaStayMs = (\d+)", header).group(1))
        for aid in LOA_AIDS:
            self.assertGreater(loa_stay, self.spells[aid]["duration_ms"], aid)
        self.assertIn("_DISPLAY_SPAWN_OF_MARLI = 15136", text)      # the stock Spawn of Mar'li (15041)
        self.assertIn("_SPIDERLING_SCALE = 0.5", text)
        for column in ("unit_flags=0x2 | 0x02000000", "faction=35", "DamageModifier=0.0", "flags_extra=0x40",
                       "lootid=0", "ScriptName=''"):
            self.assertIn(column, text)
        self.assertNotIn("import", text.split("from lib.dsl.registry import", 1)[1].split("\n", 1)[1])  # self-contained
        stay = int(re.search(r"kSpiderlingStayMs = (\d+)", HEADER.read_text()).group(1))
        self.assertGreater(stay, self.spells[BITE]["duration_ms"])

    # --- the hard mode items -------------------------------------------------------------------------------------

    def test_the_hard_mode_list(self):
        self.assertEqual(set(self.decls), set(DOC_LIST))
        for key, decl in self.decls.items():
            self.assertEqual(decl.name, DOC_LIST[key][0], key)
            self.assertEqual(decl.ladder.name, "raid_t1_hard_mode", key)
            self.assertEqual([t.name for t in decl.ladder.tiers], ["heroic_hm"], key)
            self.assertIsNone(decl.base, key)                       # all new
            self.assertIsNotNone(decl.like, key)                    # a stock look
            self.assertIs(decl.unique_equip, False, key)            # Z15 A
            self.assertEqual(dict(decl.columns).get("bonding"), 1, key)  # Bind on Pickup

    def test_doc_stats(self):
        for key, (_, _, _, _, stats) in DOC_LIST.items():
            decl = self.decls[key]
            if key in NO_PRIMARY:
                self.assertIsNone(decl.primary, key)
                self.assertEqual(set(_shape_words(decl.secondary)), set(stats), key)
                continue
            self.assertEqual(_shape_words(decl.primary), stats[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(stats[1:]), key)

    def test_doc_table_matches(self):
        """The copied rows against the spec itself, when docs/ is present."""
        if not DOC.is_file():
            self.skipTest("no docs/ in this checkout")
        text = DOC.read_text()
        for _, (name, _, _, _, stats) in DOC_LIST.items():
            row = re.search(rf"\| \*\*{re.escape(name)}\*\* \|[^|]*\|[^|]*\| ([^|]+) \|", text)
            self.assertIsNotNone(row, name)
            words = tuple(w.strip().replace("Proc Chance", "Proc").replace("Cooldown Haste", "CDH")
                          for w in row.group(1).split(","))
            self.assertEqual(words, stats, name)

    def test_type_and_slot_follow_the_look(self):
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_sockets(self):
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, SOCKETS)
        for key in TRINKETS | JEWELRY:
            self.assertIsNone(self.decls[key].sockets, key)

    def test_every_shape_stat_is_on_the_row(self):
        assert_shape_stats_on_every_tier(self, self.decls)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, None),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown
            # G-18 B: Zin'rokh is the one Chance on hit, at the Jeklik's Crusher two-hander rate
            self.assertEqual(item_spell.ppm, 3.0 if key == "zghm_zinrokh_devourer_of_worlds" else 0.0, key)

    # --- every effect spell ----------------------------------------------------------------------------------------

    def test_damage_and_healing_come_from_potency(self):
        for spell_id, spell in self.spells.items():
            for n in (1, 2, 3):
                effect = spell.get(f"effect{n}")
                if not effect:
                    continue
                damage = effect["type"] in (SCHOOL_DAMAGE, HEAL) or (
                    effect["type"] == APPLY_AURA and effect["apply_aura"] in (PERIODIC_DAMAGE, 8))
                if damage:
                    self.assertTrue(effect.get("_potency"), (spell_id, n))
                    self.assertIn(int(self._raw(spell_id)["DefenseType"]), (1, 2, 3), spell_id)

    def test_triggered_spells_have_a_range(self):
        """A range-less triggered spell gets near-zero range and fails silently (memory rule): every spell aimed at a
        unit other than the caster has a real range."""
        for spell_id, spell in self.spells.items():
            targets = {spell[f"effect{n}"]["implicit_target_a"] for n in (1, 2, 3) if spell.get(f"effect{n}")}
            if targets - {1}:
                self.assertNotEqual(spell["range_yards"], RANGE_SELF, spell_id)
                self.assertGreaterEqual(spell["range_yards"], 30.0, spell_id)

    def test_tooltips_and_item_class(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)

    def test_payouts_never_proc(self):
        for spell_id in (DRAIN, CRUSH, SLICE, BOLT, DRAIN_HEAL, DECAP_STRIKE, BRAIN, REEL, CUTS_BUFF, TIDE, SCREECH,
                         DIVE, VENOM, CLEANSE, GROUND, GROUND_HEAL, SPINNERET, BITE, BLESSING, BLEED, STALK,
                         AMBUSH, MARK_DOT, DRINK, DRINK_HEAL, BLOOD, BLOOD_SPREAD, WOUND, FAVOR, POUNCE, SIPHON,
                         SIPHON_HEAL, FURY, AMBUSH_RANGED, FAVOR_HEAL) + LOA_AIDS:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for spell_id in (DRAIN, CRUSH, SLICE, BOLT, DECAP_STRIKE, DIVE, VENOM, BITE, BLEED, AMBUSH, MARK_DOT, DRINK,
                         BLOOD, BLOOD_SPREAD, WOUND, POUNCE, SIPHON, AMBUSH_RANGED, FAVOR):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx"]) & NO_REFLECTION, spell_id)

    def test_every_proc_aura_has_an_explicit_row(self):
        """Auto proc entries OR every trigger effect's mask (memory rule): every aura with a ProcTypeMask declares its
        spell_proc row."""
        with_mask = {i for i, s in self.spells.items() if int(s["raw_overrides"].get("ProcTypeMask") or 0)}
        self.assertEqual(with_mask, {DECAP, CUTS, WINGS, FANG, CENSER, SILK, OATH, REND, SHROUD, MARK, HEARTSPIKE,
                                     LONGBOW, PLEDGE, BULWARK, SCEPTER})
        self.assertEqual(set(self.procs), with_mask)
        for spell_id in with_mask:
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
            self.assertEqual(self.procs[spell_id]["ProcFlags"], int(self._raw(spell_id)["ProcTypeMask"]), spell_id)
            self.assertEqual(self.procs[spell_id]["SpellFamilyName"], 0, spell_id)
            self.assertEqual(self.procs[spell_id]["HitMask"], HIT_MASKS.get(spell_id, 0x3), spell_id)
            # The hit phase, except on taken-hit flags (Bulwark), where LoadSpellProcs ignores a phase mask and logs
            # "won't be used" at boot (R-LOOT m2).
            self.assertEqual(self.procs[spell_id]["SpellPhaseMask"], 0 if spell_id == BULWARK else 0x2, spell_id)
            self.assertEqual(self.procs[spell_id]["AttributesMask"], 0, spell_id)  # triggered spells never proc

    # --- the list effects ------------------------------------------------------------------------------------------

    def test_list_effect_shapes(self):
        s = self.spells
        self.assertEqual(s[SLICE]["spell_icon_id"], 68)  # G-7 B: the stock poison icon, not the blank stock 1
        for spell_id, school, potency in ((CRUSH, School.NORMAL, 80.0), (SLICE, School.NATURE, 110.0),
                                          (BOLT, School.SHADOW, 75.0), (DECAP_STRIKE, School.NORMAL, 160.0),
                                          (DRAIN, School.SHADOW, 65.0)):
            self.assertEqual(int(s[spell_id]["school"]), int(school), spell_id)
            self.assertEqual(self._effect(spell_id)["type"], SCHOOL_DAMAGE, spell_id)
            self.assertEqual(self._decl_effect(spell_id).ap_potency, potency, spell_id)  # weapon procs: attack power
            self.assertFalse(self._decl_effect(spell_id).sp_potency, spell_id)
        self.assertEqual((self._effect(DRAIN, 2)["type"], self._effect(DRAIN, 2)["trigger_spell"]), (64, DRAIN_HEAL))
        self.assertEqual((self._effect(DRAIN_HEAL)["type"], self._effect(DRAIN_HEAL)["implicit_target_a"]), (HEAL, 1))
        self.assertEqual(self._decl_effect(DRAIN_HEAL).ap_potency, 50.0)
        # Decapitate keeps the stock 25669 shape: a proc aura on melee swings and abilities at 1 ppm
        self.assertEqual((self._effect(DECAP)["apply_aura"], self._effect(DECAP)["trigger_spell"]), (42, DECAP_STRIKE))
        self.assertEqual((self.procs[DECAP]["ProcFlags"], self.procs[DECAP]["ProcsPerMinute"],
                          self.procs[DECAP]["Chance"]), (0x14, 1.0, 0.0))
        # the Uses: the stock cooldowns, off the GCD
        for spell_id, cooldown, duration in ((BRAIN, 180000, 30000), (REEL, 75000, 15000), (TIDE, 120000, 20000)):
            self.assertEqual((s[spell_id]["cooldown_ms"], s[spell_id]["duration_ms"]), (cooldown, duration), spell_id)
            self.assertEqual(self._raw(spell_id)["StartRecoveryTime"], 0, spell_id)
        self.assertEqual((self._effect(BRAIN)["apply_aura"], self._effect(BRAIN)["amplitude"],
                          self._effect(BRAIN)["base_points"] + 1), (24, 5000, 60))
        self.assertEqual((self._effect(REEL)["apply_aura"], self._effect(REEL)["misc_value"],
                          self._effect(REEL)["base_points"] + 1), (MOD_RATING, 917504, 65))
        self.assertEqual((self._effect(TIDE)["apply_aura"], self._effect(TIDE)["misc_value"],
                          self._effect(TIDE)["base_points"] + 1), (MOD_RATING, 1 << 20, 75))
        # Renataki: 10%, 45 sec internal cooldown, Agility +60 for 10 sec
        self.assertEqual((self.procs[CUTS]["Chance"], self.procs[CUTS]["Cooldown"], self.procs[CUTS]["ProcFlags"]),
                         (10.0, 45000, 0x154))
        self.assertEqual((self._effect(CUTS_BUFF)["apply_aura"], self._effect(CUTS_BUFF)["misc_value"],
                          self._effect(CUTS_BUFF)["base_points"] + 1, s[CUTS_BUFF]["duration_ms"]), (29, 1, 60, 10000))
        self.assertFalse(int(s[CUTS_BUFF].get("attributes") or 0) & PASSIVE)  # a buff the player sees

    def test_list_effect_copies(self):
        """The copy families and what a Normal (66 Epic) copy scales: potency and stat auras by the primary ratio,
        the haste and mastery ratings by the secondary curve's, the mana restore (scale_amount) too."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(index.family(DRAIN), [DRAIN, DRAIN_HEAL])
        self.assertEqual(index.family(DECAP), [DECAP, DECAP_STRIKE])
        self.assertEqual(index.family(CUTS), [CUTS, CUTS_BUFF])
        for root in (CRUSH, SLICE, BOLT, BRAIN, REEL, TIDE):
            self.assertEqual(index.family(root), [root], root)
        for root in (DRAIN, DECAP, CUTS, CRUSH, SLICE, BOLT, BRAIN, REEL, TIDE):
            self.assertEqual(item_spell_copies.family_problems(index, index.family(root), {
                "spell_bonus_data": self.reg.spell_bonus_data}, "test"), [], root)
        self.assertTrue(item_spell_copies.is_secondary_curve_rating(self._decl_effect(REEL)))
        self.assertTrue(item_spell_copies.is_secondary_curve_rating(self._decl_effect(TIDE)))
        primary, secondary = round(52 / 57, 4), round(78 / 105, 4)  # budget(66 Epic) / budget(76 Epic), both curves
        remap = {spell_id: n for n, spell_id in enumerate(LIST_EFFECTS, 1)}
        copies = {}
        for root in (DRAIN, DECAP, CUTS, CRUSH, BRAIN, REEL, TIDE):
            copies.update(item_spell_copies.build_copies(index, index.family(root), remap, primary, "test",
                                                         rating_ratio=secondary))
        self.assertAlmostEqual(copies[DRAIN].effects[0].ap_potency, 65.0 * primary)
        self.assertEqual(copies[DRAIN].effects[1].trigger_spell, remap[DRAIN_HEAL])
        self.assertAlmostEqual(copies[DRAIN_HEAL].effects[0].ap_potency, 50.0 * primary)
        self.assertAlmostEqual(copies[DECAP_STRIKE].effects[0].ap_potency, 160.0 * primary)
        self.assertEqual(copies[DECAP].effects[0].trigger_spell, remap[DECAP_STRIKE])
        self.assertAlmostEqual(copies[CRUSH].effects[0].ap_potency, 80.0 * primary)
        self.assertEqual(copies[BRAIN].effects[0].base_points + 1, round(60 * primary))      # 55 mana a tick
        self.assertEqual(copies[CUTS_BUFF].effects[0].base_points + 1, round(60 * primary))  # 55 Agility
        self.assertEqual(copies[REEL].effects[0].base_points + 1, round(65 * secondary))     # 48 haste rating
        self.assertEqual(copies[TIDE].effects[0].base_points + 1, round(75 * secondary))     # 56 mastery rating

    # --- the hard mode effects -------------------------------------------------------------------------------------

    def test_hard_mode_effect_shapes(self):
        s = self.spells
        # Hir'eek's Screech: 10 sec of interrupt and pushback immunity, 2 min, off the GCD
        self.assertEqual((self._effect(SCREECH)["apply_aura"], self._effect(SCREECH)["misc_value"]), (77, 26))
        self.assertEqual((self._effect(SCREECH, 2)["apply_aura"], self._effect(SCREECH, 2)["base_points"] + 1),
                         (149, 100))
        # Shadra's Spinneret: 6 sec of 40% less damage taken
        self.assertEqual((self._effect(SPINNERET)["apply_aura"], self._effect(SPINNERET)["misc_value"],
                          self._effect(SPINNERET)["base_points"] + 1), (87, 127, -40))
        for spell_id, duration in ((SCREECH, 10000), (SPINNERET, 6000)):
            self.assertEqual((s[spell_id]["cooldown_ms"], s[spell_id]["duration_ms"],
                              self._raw(spell_id)["StartRecoveryTime"]), (120000, duration, 0), spell_id)
        # Wings: a Physical dive, attack power potency; G-9 B: the target's spot and an 8 yd area the script narrows
        # to a line, at most 5 in all
        self.assertEqual(self._decl_effect(DIVE).ap_potency, 50.0)
        self.assertEqual((self.procs[WINGS]["Chance"], self.procs[WINGS]["Cooldown"]), (10.0, 5000))
        self.assertEqual((self._effect(DIVE)["implicit_target_a"], self._effect(DIVE)["implicit_target_b"],
                          self._effect(DIVE)["radius_yards"], self._raw(DIVE)["MaxTargets"]), (53, 16, 8.0, 5))
        self.assertIn("split evenly among up to $216422i enemies in combat", self._raw(WINGS)["Description_Lang_enUS"])
        # Hethiss: G-11 B and G-1 C: 20% on melee hits, a 2-stack Nature damage over time, potency 3 every 4 sec for
        # 16 sec (ZGG-R2 m2)
        self.assertEqual((self._effect(FANG)["apply_aura"], self._effect(FANG)["trigger_spell"]), (42, VENOM))
        self.assertEqual((self.procs[FANG]["ProcFlags"], self.procs[FANG]["Chance"], self.procs[FANG]["Cooldown"]),
                         (0x14, 20.0, 0))
        self.assertEqual((self._raw(VENOM)["CumulativeAura"], self._effect(VENOM)["amplitude"],
                          s[VENOM]["duration_ms"], self._decl_effect(VENOM).ap_potency), (2, 4000, 16000, 3.0))
        # Censer: direct heals only (no periodic tick), 20%, an internal cooldown longer than the 7 sec circle
        self.assertEqual((self.procs[CENSER]["ProcFlags"], self.procs[CENSER]["SpellTypeMask"]), (0x4400, 0x2))
        self.assertGreater(self.procs[CENSER]["Cooldown"], s[GROUND]["duration_ms"])
        self.assertEqual((self._effect(CLEANSE)["type"], self._effect(CLEANSE)["misc_value"]), (38, 4))
        self.assertEqual((self._effect(GROUND)["type"], self._effect(GROUND)["implicit_target_a"],
                          self._effect(GROUND)["radius_yards"]), (27, 29, 8.0))
        # ZGG-R M1: the circle has one effect; the pulse is its own spell on the wearer, 2 heals in 6 sec. ZGG-R2 m1:
        # the circle (a dynobject, aged on the map's update step) outlives the pulse by more than one update window,
        # so the last pulse still finds it
        self.assertEqual(len(self.spells[GROUND]["_spell"].effects), 1)
        self.assertEqual((self._effect(GROUND_PULSE)["apply_aura"], self._effect(GROUND_PULSE)["implicit_target_a"],
                          self._effect(GROUND_PULSE)["amplitude"], self._effect(GROUND_PULSE)["base_points"] + 1,
                          s[GROUND_PULSE]["duration_ms"]), (226, 1, 3000, 5, 6000))
        self.assertGreaterEqual(s[GROUND]["duration_ms"] - s[GROUND_PULSE]["duration_ms"], 1000)
        for spell_id in (CENSER, GROUND):     # the tooltips name the pulse's 6 sec, not the circle's 7
            self.assertIn("for $216432d", self._raw(spell_id)["Description_Lang_enUS"], spell_id)
        self.assertEqual(len(self.spells[GROUND_PULSE]["_spell"].effects), 1)
        self.assertTrue(int(self._raw(GROUND_HEAL)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)
        self.assertEqual(self._decl_effect(GROUND_HEAL).sp_potency, 5.0)       # G-1 C: 2 pulses of about 240
        # Silk Leggings: damaging spells (no tick), 15%, an internal cooldown as long as the bite
        self.assertEqual((self.procs[SILK]["ProcFlags"], self.procs[SILK]["Chance"]), (0x11000, 15.0))
        self.assertGreaterEqual(self.procs[SILK]["Cooldown"], s[BITE]["duration_ms"])
        self.assertEqual((self._effect(BITE)["apply_aura"], self._effect(BITE)["amplitude"], s[BITE]["duration_ms"]),
                         (PERIODIC_DAMAGE, 2000, 10000))
        self.assertEqual(self._decl_effect(BITE).sp_potency, 30.0)
        self.assertEqual(self.procs[SILK]["Cooldown"], 11000)

    def test_the_scripts_follow_the_rules(self):
        # one roll per cast, recorded in DoCheckProc (before the engine's roll)
        for name in ("spell_zg_item_wings_of_vengeance", "spell_zg_item_censer_of_serenity",
                     "spell_zg_item_broodmothers_silk_leggings"):
            check = self._script(name).split("bool CheckProc", 1)[1].split("void HandleProc", 1)[0]
            self.assertIn("FirstRollOfCast(_rolled, ", check, name)
        # damage payouts only on enemies in combat (the dive at once, the bites later: no breakable crowd control)
        # ZGG-R m1: every payout, the dive and the ambush included, skips an enemy under breakable crowd control
        self.assertNotIn("PayoutReaches(StateOf(wearer, victim), false)", self.source)
        self.assertIn("PayoutReaches(StateOf(wearer, victim), true)", self._script("spell_zg_item_wings_of_vengeance"))
        self.assertIn("PayoutReaches(StateOf(wearer, victim), true)",
                      self._script("spell_zg_item_broodmothers_silk_leggings"))
        state = self.source.split("PayoutTarget StateOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("victim->IsInCombat()", "wearer->IsValidAttackTarget(victim)",
                     "HasBreakableByDamageCrowdControlAura"):
            self.assertIn(rule, state)
        # the ground heals players in the wearer's group, in the circle and its sight, most injured first
        allies = self.source.split("std::vector<Ally> AlliesAround(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("GetGroup()", "IsWithinDistInMap(member, radius)", "IsWithinLOSInMap(member)"):
            self.assertIn(rule, allies)
        self.assertIn("MostInjured(AlliesAround(", self._script("spell_zg_item_blessed_ground"))
        # one circle and one spiderling per wearer
        censer = self._script("spell_zg_item_censer_of_serenity")
        self.assertIn("RemoveDynObject(SPELL_BLESSED_GROUND)", censer)
        self.assertIn("RemoveAurasDueToSpell(SPELL_BLESSED_GROUND_PULSE)", censer)
        self.assertIn("CastSpell(wearer, SPELL_BLESSED_GROUND_PULSE", censer)
        ground = self._script("spell_zg_item_blessed_ground")
        self.assertIn("GetDynObject(SPELL_BLESSED_GROUND)", ground)
        self.assertIn("HandlePulse, EFFECT_0,", ground)
        # ZGG-R m2: the heal procs roll on the health restored, so a full overheal never rolls
        for name in ("spell_zg_item_censer_of_serenity", "spell_zg_item_scepter_of_the_soulflayer"):
            self.assertIn("event.amount = heal->GetEffectiveHeal();", self._script(name), name)
        self.assertNotIn("heal->GetHeal()", self.source)
        self.assertIn("RemoveAura(SPELL_SPIDERLING_BITE, wearer->GetGUID())",
                      self._script("spell_zg_item_broodmothers_silk_leggings"))
        # the bite ends with the wearer's death or combat and sends the spiderling away
        bite = self._script("spell_zg_item_spiderling_bite")
        self.assertIn("SpiderlingStays(", bite)
        self.assertIn("DespawnOrUnsummon()", bite)
        self.assertIn("SetReactState(REACT_PASSIVE)", bite)
        # one tier: the scripts never resolve a per-tier copy
        self.assertNotIn("ItemSpellCopies", self.source)

    # --- the hard mode effects, FX-2 (Thekal, Arlokk, Hakkar) -------------------------------------------------------

    def test_fx2_effect_shapes(self):
        s, p = self.spells, self.procs
        # Shirvallah's Oath: crits (melee, ranged, spells, heals; no tick) stack Haste rating, 3 x 10 (G-1 C), 10 sec
        self.assertEqual((self._effect(OATH)["apply_aura"], self._effect(OATH)["trigger_spell"]), (42, BLESSING))
        self.assertEqual((p[OATH]["ProcFlags"], p[OATH]["SpellTypeMask"], p[OATH]["Chance"], p[OATH]["Cooldown"]),
                         (0x15554, 0x3, 100.0, 0))
        self.assertEqual((self._effect(BLESSING)["apply_aura"], self._effect(BLESSING)["misc_value"],
                          self._effect(BLESSING)["base_points"] + 1, self._raw(BLESSING)["CumulativeAura"],
                          s[BLESSING]["duration_ms"]), (MOD_RATING, 917504, 10, 3, 10000))
        # Tiger's Rend (G-12 B): 20% on melee hits stacks Gathering Fury on the wearer (3, 20 sec, visible); the third
        # unleashes one bleed (no armor, no stacks) every 3 sec for 18 sec (ZGG-R2 m2)
        self.assertEqual((p[REND]["ProcFlags"], p[REND]["Chance"], p[REND]["Cooldown"]), (0x14, 20.0, 0))
        self.assertEqual((self._effect(REND)["type"], self._effect(REND)["apply_aura"]), (APPLY_AURA, DUMMY_AURA))
        self.assertEqual((self._raw(FURY)["CumulativeAura"], s[FURY]["duration_ms"]), (3, 20000))
        self.assertFalse(int(s[FURY].get("attributes") or 0) & PASSIVE)
        self.assertEqual((self._raw(BLEED)["Mechanic"], self._effect(BLEED)["amplitude"], s[BLEED]["duration_ms"],
                          self._decl_effect(BLEED).ap_potency), (15, 3000, 18000, 7.0))
        self.assertNotIn("CumulativeAura", self._raw(BLEED))
        # Bethekk's Shroud (G-13 B): landed attacks, a 1 sec pulse, 20 sec between ambushes; a visible stalk
        self.assertEqual((p[SHROUD]["ProcFlags"], p[SHROUD]["SpellTypeMask"], p[SHROUD]["Chance"]),
                         (0x11154, 0x1, 100.0))
        self.assertEqual((self._effect(SHROUD, 2)["apply_aura"], self._effect(SHROUD, 2)["amplitude"],
                          self._effect(SHROUD, 2)["base_points"] + 1), (226, 1000, 20))
        self.assertFalse(int(s[STALK].get("attributes") or 0) & PASSIVE)
        self.assertEqual(s[STALK]["duration_ms"], -1)
        # G-13 C: two ambushes, the same number, one on melee and one on ranged attack power
        for spell_id, defense in ((AMBUSH, 2), (AMBUSH_RANGED, 3)):
            self.assertEqual((int(s[spell_id]["school"]), self._decl_effect(spell_id).ap_potency,
                              int(self._raw(spell_id)["DefenseType"])), (int(School.SHADOW), 145.0, defense), spell_id)
            self.assertTrue(int(s[spell_id]["attributes"]) & 0x00200000, spell_id)   # NO_ACTIVE_DEFENSE
        self.assertTrue(int(self._raw(AMBUSH_RANGED)["EquippedItemSubclass"]) & (1 << 2))
        self.assertTrue(int(self._raw(AMBUSH_RANGED)["AttributesEx6"]) & 0x20)     # ZGG-R2 n4: takes no ammo
        self.assertNotIn("EquippedItemSubclass", self._raw(AMBUSH))
        # Mark of Arlokk: 15%, an internal cooldown at least twice the 10 sec mark, hybrid potency
        self.assertEqual((p[MARK]["ProcFlags"], p[MARK]["Chance"], p[MARK]["Cooldown"]), (0x11154, 15.0, 25000))
        self.assertGreaterEqual(p[MARK]["Cooldown"], 2 * s[MARK_DOT]["duration_ms"])
        self.assertEqual((self._decl_effect(MARK_DOT).ap_potency, self._decl_effect(MARK_DOT).sp_potency),
                         (15.0, 15.0))
        self.assertEqual((self._effect(MARK_DOT)["amplitude"], s[MARK_DOT]["duration_ms"]), (2000, 10000))
        # Zin'rokh (G-18 B): no Equip aura; the Chance on hit's drink heals the wearer
        self.assertNotIn(ZINROKH_RETIRED, s)
        self.assertEqual((self._effect(DRINK, 2)["type"], self._effect(DRINK, 2)["trigger_spell"]), (64, DRINK_HEAL))
        self.assertEqual((self._decl_effect(DRINK).ap_potency, self._decl_effect(DRINK_HEAL).ap_potency),
                         (140.0, 110.0))
        self.assertEqual(self._effect(DRINK_HEAL)["implicit_target_a"], 1)
        # ZGG-R2 n1: the Chance on hit line shows the heal number too
        self.assertIn("and heals you for " + pot_text(self.spells[DRINK_HEAL]["_spell"]),
                      self._raw(DRINK)["Description_Lang_enUS"])
        # Heartspike: 15% on damaging spells (no tick), 10 sec internal cooldown; the first infection carries the jump
        # cap and radius, a spread copy has no jump effect (linear)
        self.assertEqual((p[HEARTSPIKE]["ProcFlags"], p[HEARTSPIKE]["Chance"], p[HEARTSPIKE]["Cooldown"]),
                         (0x11000, 15.0, 10000))
        self.assertEqual((self._effect(BLOOD, 2)["apply_aura"], self._effect(BLOOD, 2)["base_points"] + 1,
                          self._effect(BLOOD, 2)["radius_yards"]), (DUMMY_AURA, 3, 8.0))
        self.assertIsNone(s[BLOOD_SPREAD].get("effect2"))
        for spell_id in (BLOOD, BLOOD_SPREAD):
            self.assertEqual((int(s[spell_id]["school"]), self._decl_effect(spell_id).sp_potency,
                              self._effect(spell_id)["amplitude"], s[spell_id]["duration_ms"]),
                             (int(School.SHADOW), 16.0, 2000, 10000), spell_id)
            self.assertTrue(int(self._raw(spell_id)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT, spell_id)
        text = self._raw(HEARTSPIKE)["Description_Lang_enUS"]
        self.assertIn("never reaches a player", text)
        self.assertIn("leave combat", text)
        self.assertIn("fighting you or your group", text)
        # Bloodletter's Longbow: 20% on ranged hits, a 12 sec bleed on ranged attack power, refreshed (no stacks)
        self.assertEqual((p[LONGBOW]["ProcFlags"], p[LONGBOW]["Chance"], p[LONGBOW]["Cooldown"]), (0x140, 20.0, 0))
        self.assertEqual((int(self._raw(WOUND)["DefenseType"]), self._raw(WOUND)["Mechanic"],
                          s[WOUND]["duration_ms"], self._effect(WOUND)["amplitude"]), (3, 15, 12000, 2000))
        self.assertTrue(int(self._raw(WOUND)["EquippedItemSubclass"]) & (1 << 2))   # a ranged weapon spell: RAP
        self.assertNotIn("CumulativeAura", self._raw(WOUND))
        self.assertEqual(self._decl_effect(WOUND).ap_potency, 6.0)
        # Staff of the Blood Pledge (G-19 B): 20%, 10 sec internal cooldown; a Shadow burst or a heal, both potency
        self.assertEqual((p[PLEDGE]["ProcFlags"], p[PLEDGE]["SpellTypeMask"], p[PLEDGE]["Chance"],
                          p[PLEDGE]["Cooldown"]), (0x15400, 0x3, 20.0, 10000))
        self.assertEqual((self._effect(PLEDGE)["apply_aura"]), DUMMY_AURA)
        self.assertEqual((self._effect(FAVOR)["type"], int(s[FAVOR]["school"]), self._decl_effect(FAVOR).sp_potency,
                          self._effect(FAVOR)["implicit_target_a"]), (SCHOOL_DAMAGE, int(School.SHADOW), 165.0, 6))
        self.assertEqual((self._effect(FAVOR_HEAL)["type"], self._decl_effect(FAVOR_HEAL).sp_potency,
                          self._effect(FAVOR_HEAL)["implicit_target_a"]), (HEAL, 75.0, 21))
        for spell_id in (FAVOR, FAVOR_HEAL):
            self.assertEqual(s[spell_id]["duration_ms"], 0, spell_id)   # a payout, not a buff
        # Bulwark: blocks only, 20%, an internal cooldown longer than an aid (one loa at a time); five 10 sec aids,
        # each with the 2 sec pulse
        self.assertEqual((p[BULWARK]["ProcFlags"], p[BULWARK]["Chance"]), (0x2A8, 20.0))
        for aid in LOA_AIDS:
            self.assertEqual(s[aid]["duration_ms"], 10000, aid)
            self.assertGreater(p[BULWARK]["Cooldown"], s[aid]["duration_ms"], aid)
            self.assertEqual((self._effect(aid, 2)["apply_aura"], self._effect(aid, 2)["amplitude"]), (226, 2000), aid)
            self.assertFalse(int(s[aid].get("attributes") or 0) & PASSIVE, aid)
        # G-1 C: every aid at 1.5 x the FX-2 number (80 rating, 10%, potency 20)
        budget = HARD_MODE_EFFECT_BUDGET
        self.assertEqual((self._effect(AID_PANTHER)["misc_value"], self._effect(AID_PANTHER)["base_points"] + 1),
                         (1 << 2, round(80 * budget)))
        self.assertEqual((self._effect(AID_BAT)["misc_value"], self._effect(AID_BAT)["base_points"] + 1),
                         (917504, round(80 * budget)))
        self.assertEqual((self._effect(AID_SPIDER)["apply_aura"], self._effect(AID_SPIDER)["base_points"] + 1),
                         (87, -round(10 * budget)))
        self.assertEqual((self._effect(AID_SERPENT)["apply_aura"], self._decl_effect(AID_SERPENT).ap_potency),
                         (8, 20.0 * budget))
        self.assertEqual(self._decl_effect(POUNCE).ap_potency, 20.0 * budget)
        # Scepter: direct heals, 20%, 15 sec; 5 allies within 30 yd (data the script reads)
        self.assertEqual((p[SCEPTER]["ProcFlags"], p[SCEPTER]["SpellTypeMask"], p[SCEPTER]["Chance"],
                          p[SCEPTER]["Cooldown"]), (0x4400, 0x2, 20.0, 15000))
        self.assertEqual((self._effect(SCEPTER)["base_points"] + 1, self._effect(SCEPTER)["radius_yards"]), (5, 30.0))
        self.assertEqual((self._decl_effect(SIPHON).sp_potency, self._decl_effect(SIPHON_HEAL).sp_potency),
                         (15.0, 18.0))

    def test_fx2_scripts_follow_the_rules(self):
        # one roll per cast on every cast-triggered proc
        for name in ("spell_zg_item_one_roll_per_cast", "spell_zg_item_wound_on_hit", "spell_zg_item_mark_of_arlokk",
                     "spell_zg_item_heartspike", "spell_zg_item_scepter_of_the_soulflayer",
                     "spell_zg_item_tigers_rend", "spell_zg_item_staff_of_the_blood_pledge"):
            check = self._script(name).split("bool CheckProc", 1)[1].split("\n    }\n", 1)[0]
            self.assertIn("FirstRollOfCast(_rolled, ", check, name)
        # payouts on the enemy hit: in combat, no breakable crowd control (a later tick)
        for name in ("spell_zg_item_wound_on_hit", "spell_zg_item_mark_of_arlokk", "spell_zg_item_tigers_rend"):
            self.assertIn("PayoutReaches(StateOf(wearer, victim), true)", self._script(name), name)
        # Corrupted Blood: the first infection never lands on a player side unit; every tick ends it outside the
        # fight; only the first infection jumps (linear), up to its data cap, picking from the data radius
        self.assertIn("BloodTakes(StateOf(wearer, victim), PlayerSide(victim))",
                      self._script("spell_zg_item_heartspike"))
        blood = self._script("spell_zg_item_corrupted_blood")
        for rule in ("BloodStays(", "carrier->IsInCombat(), PlayerSide(carrier))", "SetDuration(0)",
                     "BloodJumps(GetId(), _jumps, cap->GetAmount())",
                     "Effects[EFFECT_1].CalcRadius(", "PickNearestEnemy(wearer, carrier, radius, true)",
                     "SPELL_CORRUPTED_BLOOD_SPREAD"):
            self.assertIn(rule, blood)
        pick = self.source.split("Unit* PickNearestEnemy(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer)", "PlayerSide(enemy)",
                     "IsWithinLOSInMap(enemy)", "HasBreakableByDamageCrowdControlAura", "NearestEligible("):
            self.assertIn(rule, pick)
        side = self.source.split("bool PlayerSide(", 1)[1].split("\n    }\n", 1)[0]
        self.assertIn("IsPlayer()", side)
        self.assertIn("IsControlledByPlayer()", side)
        # the Shroud (G-13 B and C): a fixed clock from the last ambush, the stalk in combat only, a landed hit spends
        # it on the better attack power, taking the Shroud off removes the stalk
        shroud = self._script("spell_zg_item_bethekks_shroud")
        for rule in ("_lastAmbushMs = NowMs()", "LandedHit(eventInfo.GetHitMask())",
                     "StalkArms(inCombat, NowMs(), _lastAmbushMs, aurEff->GetAmount())", "IsInCombat()",
                     "AmbushFor(wearer->GetTotalAttackPowerValue(BASE_ATTACK)",
                     "GetTotalAttackPowerValue(RANGED_ATTACK)", "RemoveAurasDueToSpell(SPELL_BETHEKKS_STALK)",
                     "AfterEffectRemove"):
            self.assertIn(rule, shroud)
        self.assertNotIn("_lastAttackMs", shroud)        # no pause clock any more
        # ZGG-R m4: the Scepter's heal waits for the siphon to land (an effect hit, never on a miss or an immunity)
        scepter = self._script("spell_zg_item_scepter_of_the_soulflayer")
        self.assertNotIn("SPELL_SOUL_SIPHON_HEAL, true", scepter)
        siphon = self._script("spell_zg_item_soul_siphon")
        for rule in ("OnEffectHitTarget += SpellEffectFn(spell_zg_item_soul_siphon::HandleHit, EFFECT_0, "
                     "SPELL_EFFECT_SCHOOL_DAMAGE)", "GetAuraEffect(SPELL_SCEPTER_OF_THE_SOULFLAYER, EFFECT_0)",
                     "MostInjured(AlliesAround(wearer, wearer, radius), scepter->GetAmount())",
                     "CastSpell(ally, SPELL_SOUL_SIPHON_HEAL, true"):
            self.assertIn(rule, siphon)
        # one mark per wearer; the panther and the loa are passive and leave with their aura
        self.assertIn("RemoveAura(SPELL_MARK_OF_ARLOKK_MARK, wearer->GetGUID())",
                      self._script("spell_zg_item_mark_of_arlokk"))
        for name, rule in (("spell_zg_item_shadow_panther", "PantherStays("), ("spell_zg_item_loa_aid", "LoaStays(")):
            script = self._script(name)
            for need in (rule, "SetReactState(REACT_PASSIVE)", "DespawnOrUnsummon()"):
                self.assertIn(need, script, name)
        self.assertIn("LoaAidForRoll(urand(0, kLoaCount - 1))", self._script("spell_zg_item_bulwark_of_the_five_loa"))
        # the Scepter: the Censer's heal rule, the nearest engaged enemy, the most injured group players
        scepter = self._script("spell_zg_item_scepter_of_the_soulflayer")
        for rule in ("SoulflayerRolls(", "PickNearestEnemy(wearer, wearer, radius, false)",
                     "CastSpell(enemy, SPELL_SOUL_SIPHON, true"):
            self.assertIn(rule, scepter)

    # --- ZGG-FX3: the designer rulings ----------------------------------------------------------------------------

    def test_the_fang_rolls_once_per_cleave(self):
        """ZGG-R m3: Hethiss's Shed Fang goes through spell_zg_item_wound_on_hit, so a cleave, a Whirlwind or a Blade
        Flurry poisons one enemy per cast (Systems.md section 5), and the poison only lands on an enemy in combat."""
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertIn((FANG, "spell_zg_item_wound_on_hit"), bound)
        check = self._script("spell_zg_item_wound_on_hit").split("bool CheckProc", 1)[1].split("\n    }\n", 1)[0]
        stamp = check.index("FirstRollOfCast(_rolled, ")
        reach = check.index("PayoutReaches(StateOf(wearer, victim), true)")
        self.assertLess(stamp, reach)   # the stamp is taken before the target rules: later targets never roll
        self.assertIn("one roll per cast", self.spells[FANG]["notes"])

    def test_the_dive_line(self):
        """G-9 B: the dive keeps the target and the engaged enemies in a line behind it, at most MaxTargets, and splits
        the damage evenly, so the total stays the one-target payout."""
        dive = self._script("spell_zg_item_vengeful_dive")
        for rule in ("OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn("
                     "spell_zg_item_vengeful_dive::SelectLine, EFFECT_0,", "TARGET_UNIT_DEST_AREA_ENEMY",
                     "Engagement::IsEngagedWithOwnerOrGroup(enemy, wearer)",
                     "PlayerSide(enemy)", "HasBreakableByDamageCrowdControlAura", "EnemyEligible(", "BehindInLine(",
                     "DiveTargets(", "GetSpellInfo()->MaxAffectedTargets", "Effects[EFFECT_0].CalcRadius(",
                     "SetHitDamage(DiveShare(GetHitDamage(), _hits))", "OnHit += SpellHitFn("):
            self.assertIn(rule, dive)
        header = HEADER.read_text()
        self.assertIn("float constexpr kDiveHalfWidth = 2.5f;", header)

    def test_the_rend_and_the_staff_scripts(self):
        rend = self._script("spell_zg_item_tigers_rend")
        for rule in ("CastSpell(wearer, SPELL_GATHERING_FURY", "RendReleases(fury->GetStackAmount(), "
                     "fury->GetSpellInfo()->StackAmount)", "RemoveAurasDueToSpell(SPELL_GATHERING_FURY)",
                     "CastSpell(victim, SPELL_SAVAGE_REND"):
            self.assertIn(rule, rend)
        staff = self._script("spell_zg_item_staff_of_the_blood_pledge")
        for rule in ("PledgeHealRolls(event)", "heal->GetEffectiveHeal()", "PledgeStrikes(StateOf(wearer, target), "
                     "PlayerSide(target))", "SPELL_HAKKARS_FAVOR_HEAL : SPELL_HAKKARS_FAVOR"):
            self.assertIn(rule, staff)

    def test_hard_mode_sizing(self):
        """G-1 C and G-8 B: every hard mode payout, recomputed from its potency, chance and internal cooldown, is worth
        HARD_MODE_EFFECT_BUDGET times the stat budget its 0.7 discount removed, within 10%."""
        self.assertEqual(HARD_MODE_EFFECT_BUDGET, 1.5)
        for name, got, slot, ref in self._sizing():
            want = _budget(slot, ref)
            self.assertLessEqual(abs(got / want - 1.0), SIZING_TOLERANCE, f"{name}: {got:.1f} against {want:.1f}")

    def test_no_tiny_visible_numbers(self):
        """G-1 C: no hard mode potency below 3 and no rating stack below +10."""
        for spell_id in FX1_EFFECTS + FX2_EFFECTS:
            for effect in self.spells[spell_id]["_spell"].effects:
                for potency in (effect.ap_potency, effect.sp_potency):
                    if potency:
                        self.assertGreaterEqual(potency, 3.0, spell_id)
        self.assertGreaterEqual(self._effect(BLESSING)["base_points"] + 1, 10)

    def _value(self, spell_id: int, n: int = 1, ap: float = SIZING_AP, sp: float = SIZING_SP) -> float:
        """One payout at level 60 and the sizing stats (the FX-1 method: the 5% roll average on a direct hit)."""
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
        """(name, average value per second, slot multiplier, reference output) for every hard mode payout."""
        s = self.spells

        def ticks(spell_id):
            return s[spell_id]["duration_ms"] // self._effect(spell_id)["amplitude"]

        def seconds(ms):
            return ms / 1000

        def per_second(spell_id, sp=SIZING_SP):
            return self._value(spell_id, sp=sp) / seconds(self._effect(spell_id)["amplitude"])
        zinrokh = self.decls["zghm_zinrokh_devourer_of_worlds"].spells[0]
        loa_uptime = s[AID_TIGER]["duration_ms"] / 1000 / self._every(BULWARK, ATTEMPTS["block"])
        # n3: the ring's removed budget as rating, from its materialized stat lines and the 0.7 effect discount
        (oath_stats,) = materialized_tier_stats({"oath": self.decls["zghm_shirvallahs_oath"]})["oath"].values()
        oath_removed = sum(oath_stats.values()) * (1 - EFFECT_BUDGET_MULT) / EFFECT_BUDGET_MULT
        # m2: the expiring damage over time at its real uptime (refresh semantics, a lapse is lost time)
        venom = _dot_stacks(1 / self._every(FANG, ATTEMPTS["melee"]), seconds(s[VENOM]["duration_ms"]),
                            cap=self._raw(VENOM)["CumulativeAura"])
        rend = _dot_stacks(1 / self._every(REND, ATTEMPTS["melee"]), seconds(s[BLEED]["duration_ms"]),
                           procs=self._raw(FURY)["CumulativeAura"])
        wound = _dot_stacks(1 / self._every(LONGBOW, ATTEMPTS["weapon"]), seconds(s[WOUND]["duration_ms"]))
        return [
            ("Vengeful Dive (one target)", self._value(DIVE) / self._every(WINGS, ATTEMPTS["weapon"]), MINOR, DPS),
            ("Hethiss's Venom (average stacks)", venom * per_second(VENOM), MINOR, DPS),
            ("Blessed Ground", ticks(GROUND_PULSE) * INJURED_ALLIES * self._value(GROUND_HEAL)
             / self._every(CENSER, ATTEMPTS["heal"]), MINOR, HPS),
            ("Spiderling Bite", ticks(BITE) * self._value(BITE) / self._every(SILK, ATTEMPTS["spell"]), MAJOR, DPS),
            ("Savage Rend (uptime)", rend * per_second(BLEED), MINOR, DPS),
            ("Bethekk's Ambush", self._value(AMBUSH) / (self._effect(SHROUD, 2)["base_points"] + 1 + AMBUSH_LAND_S),
             MAJOR, DPS),
            ("Bethekk's Ambush (ranged)",
             self._value(AMBUSH_RANGED) / (self._effect(SHROUD, 2)["base_points"] + 1 + AMBUSH_LAND_S), MAJOR, DPS),
            ("Mark of Arlokk (melee)", ticks(MARK_DOT) * self._value(MARK_DOT, sp=0)
             / self._every(MARK, ATTEMPTS["mark"]), MINOR, DPS),
            ("Blood Drink (3 ppm)", self._value(DRINK) * zinrokh.ppm / 60, MAJOR, DPS),
            ("Corrupted Blood (one target)", ticks(BLOOD) * self._value(BLOOD) / self._every(HEARTSPIKE,
                                                                                             ATTEMPTS["spell"]),
             MINOR, DPS),
            ("Bloodletter's Wound (uptime)", wound * per_second(WOUND), MINOR, DPS),
            ("Hakkar's Favor (damage)", self._value(FAVOR) / self._every(PLEDGE, ATTEMPTS["spell"]), MAJOR, DPS),
            ("Hakkar's Favor (heal)", self._value(FAVOR_HEAL) / self._every(PLEDGE, ATTEMPTS["heal"]), MAJOR, HPS),
            ("Tiger's Pounce", loa_uptime * self._value(POUNCE) / seconds(self._effect(AID_TIGER, 2)["amplitude"]),
             MINOR, DPS),
            ("Hethiss's Aid", loa_uptime * self._value(AID_SERPENT) / seconds(self._effect(AID_SERPENT)["amplitude"]),
             MINOR, HPS),
            # the siphon's own damage is a small extra on a healer's item, outside the heal budget
            ("Soul Siphon (the injured allies)", min(self._effect(SCEPTER)["base_points"] + 1, INJURED_ALLIES)
             * self._value(SIPHON_HEAL) / self._every(SCEPTER, ATTEMPTS["heal"]), MINOR, HPS),
            ("Tiger's Blessing (rating held)", self._raw(BLESSING)["CumulativeAura"]
             * (self._effect(BLESSING)["base_points"] + 1) / oath_removed * _budget(MINOR, DPS)
             / HARD_MODE_EFFECT_BUDGET, MINOR, DPS),
        ]

if __name__ == "__main__":
    unittest.main()
