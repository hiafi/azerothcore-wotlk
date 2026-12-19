"""
The caster and melee trinket effects (dps trinket effects stage 1, 2026-12-10; .agents/plans/dps-trinket-effects/,
user pick A for all thirteen): the spells in the dungeons' effects files (source/items/gnomeregan_effects.py,
ragefire_chasm_effects.py, scarlet_monastery_effects.py, zul_farrak_effects.py, uldaman_effects.py,
blackrock_spire_effects.py, stratholme_effects.py; dps_trinket_kit.py has the shared rules), the Crimson Cannon look
(source/npcs/stratholme/items.py), scripted in modules/mod-dungeon-bosses src/DpsTrinkets/dps_trinkets.cpp (ids
mirrored in DpsTrinketsLogic.h).

Checks:
  - the ids sit in their dungeons' `<dungeon>_items` reservations; the C++ header names every id; every scripted_by()
    name is a script dps_trinkets.cpp registers, and the loader calls it; the copies fit the existing pools (no
    new range: the Razorfen Kraul build takes spells from 220400, right after `item_copies_2`);
  - each effect's item carries it with the right trigger and scale, and no item keeps its stock spell;
  - the proc rows;
  - every damage payout is base potency only, rebase exempt (user rule 2026-12-10), never misses (ALWAYS_HIT), procs
    nothing (SUPPRESS_CASTER_PROCS), never reflects; the numbers the report gives;
  - the tier copies: what scales (potency, Strength, ratings, the Backup share) and what stays (the page's 10 lines,
    the chances, the durations), and the one-spell-for-every-tier helpers are in no copy family;
  - the tooltips show every number and the Uses are off the GCD; the lints pass.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dps_trinket_effects.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

import yaml

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import potency  # noqa: E402
from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

ITEMS_DIR = TOOL_ROOT / "source" / "items"
NPC_FILE = TOOL_ROOT / "source" / "npcs" / "stratholme" / "items.py"
MODULE_SRC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
HEADER = MODULE_SRC / "DpsTrinkets" / "DpsTrinketsLogic.h"
SCRIPT = MODULE_SRC / "DpsTrinkets" / "dps_trinkets.cpp"
LOADER = MODULE_SRC / "dungeon_bosses_loader.cpp"

BACKUP_DRIVE, BACKUP_REPLAY, CAPACITOR, DISCHARGE = 214251, 214252, 214253, 214254
TALISMAN, SEAR, EARTHBORER, ERUPTION = 213510, 213511, 213512, 213513
PAGE, LINE, PAGE_FIRE, MEDAL, PROVEN = 212028, 212029, 212030, 212031, 212032
VESSEL, SOULMARK, LOST_SOUL, RELEASE, SOUL_BOLT, HEADS, TAILS = range(213810, 213817)
DIRECTIVE, ERADICATE = 214687, 214688
WYRMTHALAK, FLAME_LASH, SMOLDERWEB = 206814, 206815, 206816
RAMSTEIN, PULSE, RUNNER, CANNON_FIRE, CANNONBALL = range(205673, 205678)
CANNON_NPC = 300470

FILES = {
    "gnomeregan_effects.py": ("gnomeregan_items", {BACKUP_DRIVE, BACKUP_REPLAY, CAPACITOR, DISCHARGE}),
    "ragefire_chasm_effects.py": ("ragefire_chasm_items", {TALISMAN, SEAR, EARTHBORER, ERUPTION}),
    "scarlet_monastery_effects.py": ("scarlet_monastery_items", {PAGE, LINE, PAGE_FIRE, MEDAL, PROVEN}),
    "zul_farrak_effects.py": ("zul_farrak_items", {VESSEL, SOULMARK, LOST_SOUL, RELEASE, SOUL_BOLT, HEADS, TAILS}),
    "uldaman_effects.py": ("uldaman_items", {DIRECTIVE, ERADICATE}),
    "blackrock_spire_effects.py": ("blackrock_spire_items", {WYRMTHALAK, FLAME_LASH, SMOLDERWEB}),
    "stratholme_effects.py": ("stratholme_items", {RAMSTEIN, PULSE, RUNNER, CANNON_FIRE, CANNONBALL}),
}
ALL = set().union(*(ids for _, ids in FILES.values()))

# spell -> (trigger on its item, scale, item key, the normal tier's item level)
ITEM_SPELLS = {
    BACKUP_DRIVE: (SpellTrigger.USE, "budget", "gnomer_backup_drive", 26),
    CAPACITOR: (SpellTrigger.ON_EQUIP, "budget", "gnomer_6000_volt_capacitor", 34),
    TALISMAN: (SpellTrigger.ON_EQUIP, "budget", "rfc_searing_blade_talisman", 18),
    EARTHBORER: (SpellTrigger.ON_EQUIP, "budget", "rfc_eye_of_the_earthborer", 18),
    PAGE: (SpellTrigger.ON_EQUIP, "budget", "sm_burning_page", 37),
    MEDAL: (SpellTrigger.USE, "budget", "sm_medal_of_the_proving_ground", 41),
    VESSEL: (SpellTrigger.ON_EQUIP, None, "zf_vessel_of_lost_souls", 47),
    RELEASE: (SpellTrigger.USE, "budget", "zf_vessel_of_lost_souls", 47),
    HEADS: (SpellTrigger.USE, "budget", "zf_ill_gotten_coin", 49),
    DIRECTIVE: (SpellTrigger.USE, "budget", "uldaman_directive_core", 45),
    WYRMTHALAK: (SpellTrigger.ON_EQUIP, "budget", "brs_heart_of_wyrmthalak", 61),
    SMOLDERWEB: (SpellTrigger.USE, "budget", "brs_smolderwebs_eye", 60),
    RAMSTEIN: (SpellTrigger.USE, "budget", "strat_ramsteins_lightning_bolts", 60),
    RUNNER: (SpellTrigger.USE, "budget", "strat_cannonball_runner", 61),
}
SCRIPTS = {
    BACKUP_DRIVE: "spell_gnomer_item_backup_drive",
    CAPACITOR: "spell_gnomer_item_6000_volt_capacitor",
    DISCHARGE: "spell_gnomer_item_volt_discharge",
    TALISMAN: "spell_rfc_item_searing_blade_talisman",
    EARTHBORER: "spell_rfc_item_eye_of_the_earthborer",
    PAGE: "spell_sm_item_burning_page",
    MEDAL: "spell_sm_item_medal_of_the_proving_ground",
    VESSEL: "spell_zf_item_vessel_of_lost_souls_equip",
    SOULMARK: "spell_zf_item_vessel_soulmark",
    RELEASE: "spell_zf_item_vessel_of_lost_souls",
    HEADS: "spell_zf_item_ill_gotten_coin",
    DIRECTIVE: "spell_uldaman_item_directive_core",
    WYRMTHALAK: "spell_brs_item_heart_of_wyrmthalak",
    SMOLDERWEB: "spell_brs_item_smolderwebs_eye",
    PULSE: "spell_strat_item_ramsteins_lightning_bolts",
    RUNNER: "spell_strat_item_cannonball_runner",
}
HEADER_IDS = {
    "SPELL_BACKUP_DRIVE": BACKUP_DRIVE, "SPELL_BACKUP_REPLAY": BACKUP_REPLAY, "SPELL_6000_VOLT_CAPACITOR": CAPACITOR,
    "SPELL_VOLT_DISCHARGE": DISCHARGE, "SPELL_SEARING_BLADE_TALISMAN": TALISMAN, "SPELL_SEARING_BLADE": SEAR,
    "SPELL_EYE_OF_THE_EARTHBORER": EARTHBORER, "SPELL_EARTHBORER_ERUPTION": ERUPTION, "SPELL_BURNING_PAGE": PAGE,
    "SPELL_WRITTEN_LINE": LINE, "SPELL_PAGE_FIRE": PAGE_FIRE, "SPELL_MEDAL_OF_THE_PROVING_GROUND": MEDAL,
    "SPELL_PROVEN": PROVEN, "SPELL_VESSEL_OF_LOST_SOULS": VESSEL, "SPELL_SOULMARK": SOULMARK,
    "SPELL_LOST_SOUL": LOST_SOUL, "SPELL_RELEASE_SOULS": RELEASE, "SPELL_SOUL_BOLT": SOUL_BOLT,
    "SPELL_ILL_GOTTEN_COIN": HEADS, "SPELL_TAILS": TAILS, "SPELL_DIRECTIVE_CORE": DIRECTIVE,
    "SPELL_ERADICATE": ERADICATE, "SPELL_HEART_OF_WYRMTHALAK": WYRMTHALAK, "SPELL_FLAME_LASH": FLAME_LASH,
    "SPELL_SMOLDERWEBS_EYE": SMOLDERWEB, "SPELL_RAMSTEINS_LIGHTNING_BOLTS": RAMSTEIN,
    "SPELL_RAMSTEINS_PULSE": PULSE, "SPELL_CANNONBALL_RUNNER": RUNNER, "SPELL_CANNON_FIRE": CANNON_FIRE,
    "SPELL_CANNONBALL": CANNONBALL,
}

# payout -> (school mask, base potency, periodic)
PAYOUTS = {
    DISCHARGE: (8, 110.0, False),
    SEAR: (4, 45.0, True),
    ERUPTION: (1, 235.0, False),
    PAGE_FIRE: (4, 125.0, False),
    SOUL_BOLT: (32, 100.0, False),
    ERADICATE: (64, 80.0, False),
    FLAME_LASH: (4, 160.0, False),
    SMOLDERWEB: (8, 150.0, True),
    PULSE: (8, 333.0, False),            # user ruling M2 = A: sized for 3 targets
    CANNONBALL: (4, 200.0, False),
}
# the payout's average at level 60 on the Heroic tier (the report's numbers)
PAYOUT_AVERAGES = {
    DISCHARGE: 294.25, ERUPTION: 628.6, PAGE_FIRE: 334.4, SOUL_BOLT: 267.5, ERADICATE: 214.0, FLAME_LASH: 428.0,
    PULSE: 890.8, CANNONBALL: 535.0,
}

# the copy families (the declared root first)
FAMILIES = {
    BACKUP_DRIVE: [BACKUP_DRIVE], CAPACITOR: [CAPACITOR, DISCHARGE], TALISMAN: [TALISMAN, SEAR],
    EARTHBORER: [EARTHBORER, ERUPTION], PAGE: [PAGE, PAGE_FIRE], MEDAL: [MEDAL, PROVEN], RELEASE: [RELEASE, SOUL_BOLT],
    HEADS: [HEADS, TAILS], DIRECTIVE: [DIRECTIVE, ERADICATE], WYRMTHALAK: [WYRMTHALAK, FLAME_LASH],
    SMOLDERWEB: [SMOLDERWEB], RAMSTEIN: [RAMSTEIN, PULSE], RUNNER: [RUNNER, CANNONBALL],
}
ONE_SPELL_FOR_EVERY_TIER = {BACKUP_REPLAY, LINE, VESSEL, SOULMARK, LOST_SOUL, CANNON_FIRE}

# item level (normal tier: Rare) -> (budget ratio, secondary-curve rating ratio) against the Heroic 66 Epic reference
NORMAL_RATIOS = {
    18: (0.1212, 0.1154), 26: (0.2077, 0.1846), 34: (0.3115, 0.2885), 37: (0.3462, 0.3115), 41: (0.3808, 0.3462),
    45: (0.4673, 0.4269), 47: (0.4673, 0.4269), 49: (0.4673, 0.4269), 60: (0.8135, 0.75), 61: (0.8481, 0.7731),
}
EMPOWERED_RATIOS = {"empowered_1": (76, 1.0962, 1.3462), "empowered_2": (86, 1.1346, 1.8333),
                    "empowered_3": (96, 1.2308, 2.4872)}

PROC_FLAG_MELEE_ABILITY = 0x10
MELEE_HITS = 0x14
WEAPON_HITS = 0x154
HARMFUL_SPELLS = 0x11000
ALL_DAMAGE = 0x51154
PROC_FLAG_KILL = 0x2
BACKUP_RECORDS = 0x51000
TRIGGERED_CAN_PROC = 0x2
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_HIT = 0x00040000
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_REFLECTION = 0x80
PASSIVE = 0x40
AURA_IS_DEBUFF = 0x04000000
APPLY_AURA = 6
SCHOOL_DAMAGE = 2
DUMMY = 3
AURA_DUMMY = 4
PERIODIC_DAMAGE = 3
MOD_STAT = 29
PERIODIC_TRIGGER_SPELL = 23
PERIODIC_DUMMY = 226
PROC_TRIGGER_SPELL = 42
MOD_RATING = 189
CRIT_RATING = (1 << 8) | (1 << 9) | (1 << 10)
HASTE_RATING = (1 << 17) | (1 << 18) | (1 << 19)


def _load(path: Path):
    from lib.dsl import registry  # noqa: PLC0415

    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class DpsTrinketEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.regs = {name: _load(ITEMS_DIR / name) for name in FILES}
        cls.spells, cls.procs, cls.bound, cls.bonus = {}, {}, set(), set()
        for reg in cls.regs.values():
            cls.spells.update({int(e["id"]): e for e in reg.spells})
            cls.procs.update({int(r["SpellId"]): r for r in reg.spell_procs})
            cls.bound |= {(int(r["spell_id"]), r["ScriptName"]) for r in reg.spell_script_names}
            cls.bonus |= {int(r["entry"]) for r in reg.spell_bonus_data}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int = 1) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _declared(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"])

    # --- ids, bindings and the copy pool -------------------------------------------------------------------------

    def test_ids_sit_in_their_reservations(self):
        for name, (reservation, ids) in FILES.items():
            declared = {int(e["id"]) for e in self.regs[name].spells}
            self.assertTrue(ids <= declared, name)
            self.assertEqual(id_blocks.out_of_reservation(reservation, {"spell": sorted(ids)}), [], name)
        self.assertEqual(id_blocks.out_of_reservation("stratholme_items", {"creature": [CANNON_NPC]}), [])

    def test_the_cpp_header_names_every_id(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z0-9_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual(named, HEADER_IDS)
        self.assertIn(f"NPC_CRIMSON_CANNON          = {CANNON_NPC}", self.header)

    def test_every_binding_is_a_registered_script(self):
        ours = {(i, n) for i, n in self.bound if i in ALL}
        self.assertEqual(ours, set(SCRIPTS.items()))
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r"RegisterSpellAndAuraScriptPair\((\w+), \w+\)", self.source))
        registered |= set(re.findall(r"RegisterSpellScriptWithArgs\(\w+, \"(\w+)\"\)", self.source))
        self.assertEqual(registered, set(SCRIPTS.values()))
        self.assertIn("void AddSC_dps_trinkets()", self.source)
        loader = LOADER.read_text()
        self.assertIn("void AddSC_dps_trinkets();", loader)
        self.assertIn("    AddSC_dps_trinkets();", loader)

    def test_the_copy_pool(self):
        # the trinkets added no range: the Razorfen Kraul build takes spells from 220400, right after `item_copies_2`;
        # the 112 trinket copies fit what was left of `item_copies` and `item_copies_2`. `item_copies_3` (223200-223599)
        # is the Sunken Temple gear stage's, past the Maraudon build
        ids = yaml.safe_load((TOOL_ROOT / "source" / "ids.yaml").read_text())
        more = [(r["start"], r["end"]) for r in ids["item_spell_copy"]["more"]]
        self.assertEqual(more[:2], [(219000, 219399), (220000, 220399)])
        self.assertTrue(all(low > 220999 for low, _high in more[2:]), more)

    def test_the_cannon_look(self):
        reg = _load(NPC_FILE)
        rows = {int(r["entry"]): r for r in reg.creature_templates}
        self.assertEqual(set(rows), {CANNON_NPC})
        cannon = rows[CANNON_NPC]
        self.assertEqual((cannon["name"], int(cannon["faction"]), float(cannon["DamageModifier"])),
                         ("Crimson Cannon", 35, 0.0))
        self.assertEqual(int(cannon["unit_flags"]) & 0x02000002, 0x02000002)    # not selectable, not attackable
        models = [r for r in reg.creature_template_models if int(r["CreatureID"]) == CANNON_NPC]
        self.assertEqual([int(r["CreatureDisplayID"]) for r in models], [10753])

    def test_items_carry_their_spell(self):
        from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

        reg = _load_items_registry()
        decls = {entry["id"]: entry["_decl"] for entry in reg.item_declarations}
        carriers = {}
        for key, decl in decls.items():
            for item_spell in decl.spells or ():
                if item_spell.spell_id in ITEM_SPELLS:
                    carriers.setdefault(item_spell.spell_id, []).append((key, item_spell))
        self.assertEqual(set(carriers), set(ITEM_SPELLS))
        for spell_id, (trigger, scale, key, _) in ITEM_SPELLS.items():
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            carrier, item_spell = carriers[spell_id][0]
            self.assertEqual(carrier, key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, scale), key)
            self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown
            self.assertFalse(decls[key].keep_spells, key)       # the stock 27656, 17330, 17668 and 6251 are gone
        self.assertEqual(len(decls["zf_vessel_of_lost_souls"].spells), 2)

    # --- the proc rows -------------------------------------------------------------------------------------------

    def test_proc_rows(self):
        landed = (0x2, 0x3)                              # hit phase, normal or critical
        self.assertEqual(self._proc(BACKUP_DRIVE), (BACKUP_RECORDS, 0x1, *landed, TRIGGERED_CAN_PROC, 100.0, 0))
        self.assertEqual(self._proc(CAPACITOR), (MELEE_HITS, 0x1, *landed, 0, 20.0, 10000))
        self.assertEqual(self._proc(TALISMAN), (HARMFUL_SPELLS, 0x1, 0x2, 0x2, 0, 100.0, 15000))   # crits only
        self.assertEqual(self._proc(EARTHBORER), (WEAPON_HITS, 0x1, 0x2, 0x2, 0, 50.0, 15000))
        self.assertEqual(self._proc(PAGE), (HARMFUL_SPELLS, 0x5, *landed, 0, 100.0, 0))
        self.assertEqual(self._proc(MEDAL), (PROC_FLAG_MELEE_ABILITY, 0x5, *landed, 0, 100.0, 0))
        self.assertEqual(self._proc(VESSEL), (ALL_DAMAGE | PROC_FLAG_KILL, 0x1, *landed, 0, 100.0, 0))
        self.assertEqual(self._proc(DIRECTIVE), (PROC_FLAG_MELEE_ABILITY, 0x5, *landed, 0, 100.0, 0))
        self.assertEqual(self._proc(WYRMTHALAK), (MELEE_HITS, 0x1, *landed, 0, 15.0, 15000))
        self.assertEqual(set(self.procs) & ALL,
                         {BACKUP_DRIVE, CAPACITOR, TALISMAN, EARTHBORER, PAGE, MEDAL, VESSEL, DIRECTIVE, WYRMTHALAK})

    def test_lints_on_the_declarations(self):
        from lib import lint  # noqa: PLC0415

        for name, reg in self.regs.items():
            entries = list(reg.spells)
            self.assertEqual(lint.check_spell_proc_rows(list(reg.spell_procs), {}, allow={}), [], name)
            self.assertEqual(lint.check_zero_range_unit_target(entries), [], name)
            self.assertEqual(lint.check_range_on_nonself_helpers(entries), [], name)
            self.assertEqual(lint.check_potency_defense_type(entries, set()), [], name)

    # --- the payouts ---------------------------------------------------------------------------------------------

    def test_payouts_are_flat_per_item_level(self):
        """User rule 2026-12-10: base potency only (no spell power or attack power coefficient), rebase exempt, so a
        payout's size is the tier copy's base potency alone; it never misses, never reflects, procs nothing."""
        for spell_id, (school, base, periodic) in PAYOUTS.items():
            declared = self._declared(spell_id)
            self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency), (base, 0.0, 0.0),
                             spell_id)
            self.assertTrue(declared.rebase_exempt, spell_id)
            self.assertEqual(int(self.spells[spell_id]["school"]), school, spell_id)
            effect = self._effect(spell_id)
            if periodic:
                self.assertEqual((effect["type"], effect["apply_aura"]), (APPLY_AURA, PERIODIC_DAMAGE), spell_id)
            else:
                self.assertEqual(effect["type"], SCHOOL_DAMAGE, spell_id)
            raw = self._raw(spell_id)
            self.assertEqual(raw["EffectBonusMultiplier_1"], 0.0, spell_id)
            self.assertNotIn(spell_id, self.bonus, spell_id)
            self.assertEqual(int(raw["AttributesEx3"]) & (ALWAYS_HIT | SUPPRESS_CASTER_PROCS),
                             ALWAYS_HIT | SUPPRESS_CASTER_PROCS, spell_id)
            self.assertTrue(int(raw["AttributesEx"]) & NO_REFLECTION, spell_id)

    def test_payout_sizes(self):
        """The report's Heroic tier averages at level 60 (rebase exempt, so a = 1; the baked minimum is / 1.05)."""
        for spell_id, average in PAYOUT_AVERAGES.items():
            declared = self._declared(spell_id)
            resolved = potency.PotencyEffect(base_potency=declared.base_potency, kind=potency.KIND_DIRECT,
                                             rebase_exempt=True)
            got = potency.resolve(resolved, spell_level=1).level60_value * potency.DIRECT_MIN_DIVISOR
            self.assertAlmostEqual(got, average, delta=0.5, msg=spell_id)

    def test_backup_drive(self):
        drive = self.spells[BACKUP_DRIVE]
        self.assertEqual((drive["cooldown_ms"], drive["duration_ms"]), (120000, 10000))
        share = self._declared(BACKUP_DRIVE)
        self.assertEqual((share.apply_aura, share.base_points + 1), (AURA_DUMMY, 15))
        self.assertTrue(share.scale_amount)
        replay = self._declared(BACKUP_REPLAY)
        self.assertTrue(replay.potency_excluded)
        self.assertEqual(int(self._raw(BACKUP_REPLAY)["AttributesEx3"]) & IGNORE_CASTER_MODIFIERS,
                         IGNORE_CASTER_MODIFIERS)
        self.assertEqual(int(self._raw(BACKUP_REPLAY)["DefenseType"]), 0)
        self.assertIn("$s1%", self._description(BACKUP_DRIVE))
        # user ruling M1 = A: only damage to the target locked at the start counts, and the tooltip says so
        self.assertIn("Only damage to that target counts.", self._description(BACKUP_DRIVE))
        self.assertIn("RegisterSpellAndAuraScriptPair(spell_gnomer_item_backup_drive, "
                      "spell_gnomer_item_backup_drive_aura)", self.source)

    def test_burning_page(self):
        lines = self._effect(PAGE)
        self.assertEqual((lines["apply_aura"], lines["base_points"] + 1), (AURA_DUMMY, 10))
        self.assertTrue(int(self.spells[PAGE]["attributes"]) & PASSIVE)
        self.assertEqual(int(self._raw(LINE)["CumulativeAura"]), 10)
        self.assertEqual(self.spells[LINE]["duration_ms"], 30000)

    def test_medal_of_the_proving_ground(self):
        medal = self.spells[MEDAL]
        self.assertEqual((medal["cooldown_ms"], medal["duration_ms"]), (120000, 15000))
        self.assertEqual((self._effect(MEDAL)["apply_aura"], self._declared(MEDAL).trigger_spell),
                         (PROC_TRIGGER_SPELL, PROVEN))
        proven = self._effect(PROVEN)
        self.assertEqual((proven["apply_aura"], proven["misc_value"], proven["base_points"] + 1), (MOD_STAT, 0, 20))
        self.assertEqual(int(self._raw(PROVEN)["CumulativeAura"]), 5)
        self.assertEqual(self.spells[PROVEN]["duration_ms"], 15000)

    def test_vessel_of_lost_souls(self):
        self.assertEqual((self._effect(VESSEL)["apply_aura"], self._declared(VESSEL).trigger_spell),
                         (PROC_TRIGGER_SPELL, SOULMARK))
        self.assertTrue(int(self.spells[SOULMARK]["attributes"]) & AURA_IS_DEBUFF)
        self.assertEqual(self.spells[SOULMARK]["duration_ms"], 5000)
        self.assertEqual(int(self._raw(LOST_SOUL)["CumulativeAura"]), 5)
        self.assertEqual(self.spells[LOST_SOUL]["duration_ms"], 120000)
        release = self.spells[RELEASE]
        self.assertEqual((release["cooldown_ms"], int(self._raw(RELEASE)["CasterAuraSpell"])), (60000, LOST_SOUL))
        self.assertEqual(self._effect(RELEASE)["type"], DUMMY)
        # review L2: a reflected or missed release would spend the souls or the cooldown for nothing
        self.assertTrue(int(self._raw(RELEASE)["AttributesEx"]) & NO_REFLECTION)
        self.assertTrue(int(self._raw(RELEASE)["AttributesEx3"]) & ALWAYS_HIT)
        self.assertTrue(int(self._raw(RELEASE)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS)

    def test_ill_gotten_coin(self):
        heads, tails = self._effect(HEADS), self._effect(TAILS)
        self.assertEqual((heads["apply_aura"], heads["misc_value"], heads["base_points"] + 1),
                         (MOD_RATING, CRIT_RATING, 100))
        self.assertEqual((tails["apply_aura"], tails["misc_value"], tails["base_points"] + 1),
                         (MOD_RATING, HASTE_RATING, 100))
        self.assertEqual((self.spells[HEADS]["duration_ms"], self.spells[TAILS]["duration_ms"]), (15000, 15000))
        self.assertIn(f"${TAILS}s1", self._description(HEADS))

    def test_stratholme_uses(self):
        ramstein = self._effect(RAMSTEIN)
        self.assertEqual((ramstein["apply_aura"], ramstein["amplitude"], self.spells[RAMSTEIN]["duration_ms"]),
                         (PERIODIC_TRIGGER_SPELL, 1000, 1000))         # one pulse
        self.assertEqual(self._declared(PULSE).radius_yards, 10.0)
        # user ruling M2 = A: at most 5 enemies in combat, and both tooltips say so
        self.assertEqual(int(self._raw(PULSE)["MaxTargets"]), 5)
        self.assertIn("up to $i enemies in combat", self._description(PULSE))
        self.assertIn("up to 5 enemies in combat", self._description(RAMSTEIN))
        runner = self._effect(RUNNER)
        self.assertEqual((runner["apply_aura"], runner["amplitude"], self.spells[RUNNER]["duration_ms"]),
                         (PERIODIC_DUMMY, 2000, 10000))                # five shots

    # --- tier copies ---------------------------------------------------------------------------------------------

    def test_tier_copies(self):
        """What the generator's copies scale and keep: every payout's base potency, the Medal's Strength, the Coin's
        ratings (on the secondary curve) and the Backup share grow by the tier's ratio; the page's 10 lines, the
        durations and the rebase exemption stay; the one-spell-for-every-tier helpers are in no family."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS}
                  for reg in self.regs.values() for entry in reg.spells]
        linked = [row for reg in self.regs.values() for row in reg.linked_spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": linked})
        for root, family in FAMILIES.items():
            self.assertEqual(index.family(root), family, root)
            self.assertFalse(set(family) & ONE_SPELL_FOR_EVERY_TIER, root)
        self.assertEqual(sum(len(f) for f in FAMILIES.values()) * 4, 96)     # the copies the write run mints
        self._assert_generator_ratios(item_spell_copies)

        remap = {spell_id: 900000 + spell_id % 10000 for spell_id in ALL}
        tiers = [(f"normal {ilvl}", ilvl, ratio, rating) for ilvl, (ratio, rating) in NORMAL_RATIOS.items()]
        tiers += [(name, ilvl, ratio, rating) for name, (ilvl, ratio, rating) in EMPOWERED_RATIOS.items()]
        for root, (_, scale, _, normal_ilvl) in ITEM_SPELLS.items():
            if scale is None:
                continue
            for tier, ilvl, ratio, rating in tiers:
                if tier.startswith("normal") and ilvl != normal_ilvl:
                    continue
                copies = item_spell_copies.build_copies(index, FAMILIES[root], remap, ratio, "test", rating)
                for base, copy in copies.items():
                    self.assertEqual(copy.duration_ms, self.spells[base]["_spell"].duration_ms, (tier, base))
                    if base in PAYOUTS:
                        effect = copy.effects[0]
                        self.assertAlmostEqual(effect.base_potency, PAYOUTS[base][1] * ratio, msg=(tier, base))
                        self.assertEqual((effect.sp_potency, effect.ap_potency), (0.0, 0.0), (tier, base))
                        self.assertTrue(effect.rebase_exempt, (tier, base))
                        self.assertTrue(int(copy.raw_overrides["AttributesEx3"]) & ALWAYS_HIT, (tier, base))
                    trigger = self._declared(base).trigger_spell
                    if trigger:
                        self.assertEqual(copy.effects[0].trigger_spell, remap[trigger], (tier, base))
                if root == PAGE:
                    self.assertEqual(copies[PAGE].effects[0].base_points + 1, 10, tier)   # the threshold stays
                if root == MEDAL:
                    self.assertEqual(copies[PROVEN].effects[0].base_points + 1, round(20 * ratio), tier)
                if root == HEADS:
                    for spell_id in (HEADS, TAILS):
                        self.assertEqual(copies[spell_id].effects[0].base_points + 1, round(100 * rating), tier)
                if root == BACKUP_DRIVE:
                    self.assertEqual(copies[BACKUP_DRIVE].effects[0].base_points + 1, round(15 * ratio), tier)

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        trinket, rare, epic = 12, 3, 4
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, 66, epic, 60, False, None, {}, {})

        def ratios(ilvl, quality):
            other = item_variants.ResolvedTier("k", "b", "b", 0, False, ilvl, quality, 60, False, None, {}, {})
            return (copies_lib.tier_ratio(tables, reference, other, trinket),
                    copies_lib.tier_rating_ratio(tables, reference, other, trinket))

        for ilvl, expected in NORMAL_RATIOS.items():
            self.assertEqual(ratios(ilvl, rare), expected, ilvl)
        for tier, (ilvl, ratio, rating) in EMPOWERED_RATIOS.items():
            self.assertEqual(ratios(ilvl, epic), (ratio, rating), tier)

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_payouts_never_proc(self):
        # every spell the effects cast or apply carries SUPPRESS_CASTER_PROCS: all but the Equip auras
        for spell_id in ALL - {CAPACITOR, TALISMAN, EARTHBORER, PAGE, VESSEL, WYRMTHALAK}:
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)

    def test_tooltips(self):
        for spell_id in ALL:
            raw = self._raw(spell_id)
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("colour", raw["Description_Lang_enUS"].lower(), spell_id)
        for spell_id in (BACKUP_DRIVE, MEDAL, RELEASE, HEADS, DIRECTIVE, SMOLDERWEB, RAMSTEIN, RUNNER):  # off the GCD
            self.assertEqual((self._raw(spell_id)["StartRecoveryTime"], self._raw(spell_id)["StartRecoveryCategory"]),
                             (0, 0), spell_id)
            self.assertEqual(self.spells[spell_id]["cooldown_ms"], 60000 if spell_id == RELEASE else 120000, spell_id)
        for spell_id in (CAPACITOR, TALISMAN, EARTHBORER, WYRMTHALAK):
            self.assertRegex(self._description(spell_id), r"once every 1[05] sec\.$", spell_id)
        # every scaled number shows in the item's own tooltip (rendered potency or a $ token of its family)
        for spell_id in (CAPACITOR, TALISMAN, EARTHBORER, PAGE, RELEASE, DIRECTIVE, WYRMTHALAK, RAMSTEIN, RUNNER):
            self.assertIn("$max(", self._description(spell_id), spell_id)
        self.assertIn("$212032s1", self._description(MEDAL))


if __name__ == "__main__":
    unittest.main()
