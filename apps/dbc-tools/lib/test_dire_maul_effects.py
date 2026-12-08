"""
The Dire Maul list item effects (the Dire Maul gear stage, DMG-FX1): source/items/dire_maul_effects.py, the imp in
source/npcs/dire_maul/items.py and the scripts in modules/mod-dungeon-bosses (src/DireMaul/dire_maul_items.cpp,
DireMaulItemsLogic.h). The items that carry them are the four LIST files (dire_maul_east.py, dire_maul_west.py,
dire_maul_north_1.py, dire_maul_north_2.py); their own tests check the lists.

Checks:
  - the ids: 217040-217052 in the reservation's list slice (217040-217069), below the set bonuses (217070) and the
    build's `dire_maul` block (217160); the imp 301355; the C++ header names the same ids; every scripted_by() name is
    a script dire_maul_items.cpp registers (prefix `spell_dmaul_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not landed);
  - the numbers and triggers of the seven effects (proc flags, phases, hit masks, chances, internal cooldowns,
    charges, durations, cooldowns, potencies, amounts);
  - triggered spells have a range, payouts never proc, item spells pass the triggered-cast rules, potency is live
    (DefenseType), tooltips expanded, visible buffs are not passive;
  - the scripts: one roll per cast, the in-combat / crowd control / player-side filter, the imp's target pick and stay
    rule, nothing cast inside the removal, the mana power check, the Last Call charge rule;
  - the imp is a look only (not selectable or attackable, faction 35, no loot or XP, DamageModifier 0, Pimgib's
    display);
  - the tier copies: damage and heal potency and the mana amounts on the primary ratio, Vigilance's Dodge rating on the
    secondary-curve ratio; durations, chances, cooldowns, charges and the Bell's percent stay (per-tier values pinned
    below, from the replayed itemization tables).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_effects.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import School, registry  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "dire_maul_effects.py"
NPC_FILE = TOOL_ROOT / "source" / "npcs" / "dire_maul" / "items.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "DireMaulItemsLogic.h"
SCRIPT = MODULE_DIR / "dire_maul_items.cpp"

(COLLAR, IMP, FIREBOLT, MINDTAP_TALISMAN, MINDTAP, VIGILANCE, BREW, LAST_CALL, LODESTONE, COUNTER, COUNTER_STRIKE,
 RAZOR, RAZOR_THORNS) = range(217040, 217053)
DECLARED = range(COLLAR, RAZOR_THORNS + 1)
SLICE = range(217040, 217070)
IMP_CREATURE = 301355

SCHOOL_DAMAGE = 2
APPLY_AURA = 6
DUMMY_AURA = 4
PERIODIC_HEAL = 8
PERIODIC_ENERGIZE = 24
PROC_TRIGGER_SPELL = 42
MOD_CASTING_SPEED_NOT_STACK = 65
MOD_RATING = 189
PERIODIC_DUMMY = 226
PASSIVE = 0x40
NO_ACTIVE_DEFENSE = 0x00200000
SUPPRESS_CASTER_PROCS = 0x00010000
DODGE_RATING_MASK = 1 << 2

# spell -> (trigger on its item, scale, the item key the LIST files use)
ITEM_SPELLS = {
    COLLAR: (SpellTrigger.ON_EQUIP, "budget", "dmaul_pimgibs_collar"),
    MINDTAP_TALISMAN: (SpellTrigger.ON_EQUIP, "budget", "dmaul_mindtap_talisman"),
    VIGILANCE: (SpellTrigger.USE, "budget", "dmaul_vigilance_charm"),
    BREW: (SpellTrigger.USE, "budget", "dmaul_kreegs_mug"),
    LAST_CALL: (SpellTrigger.USE, None, "dmaul_last_call_bell"),
    LODESTONE: (SpellTrigger.ON_EQUIP, "budget", "dmaul_counterattack_lodestone"),
    RAZOR: (SpellTrigger.ON_EQUIP, "budget", "dmaul_razor_gauntlets"),
}

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-07 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels. Normal is each item's own stock level, Rare (HANDOFF 1.3, 1.4).
TIER_RATIOS = {
    "normal_59": (59, 3, 0.675, 0.6231),        # Razor Gauntlets
    "normal_60": (60, 3, 0.8135, 0.75),         # Pimgib's Collar, Kreeg's Mug
    "normal_61": (61, 3, 0.8481, 0.7731),       # Mindtap Talisman
    "normal_62": (62, 3, 0.8654, 0.7962),       # Vigilance Charm
    "normal_63": (63, 3, 0.8827, 0.8192),       # Counterattack Lodestone
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
# root effect spell -> its Normal tier
NORMAL_TIER = {COLLAR: "normal_60", MINDTAP_TALISMAN: "normal_61", VIGILANCE: "normal_62", BREW: "normal_60",
               LODESTONE: "normal_63", RAZOR: "normal_59"}

# tier -> (Vigilance Dodge rating, Mindtap mana a tick, Brew mana a tick): the rounded amounts the copies carry.
EXPECTED_AMOUNTS = {
    "normal": (80, 10, 16),
    "empowered_1": (135, 13, 22),
    "empowered_2": (183, 14, 23),
    "empowered_3": (249, 15, 25),
}


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class DireMaulListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(EFFECTS_FILE)
        cls.spells = {int(e["id"]): e for e in cls.reg.spells}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _declared(self, spell_id: int, index: int = 0):
        return self.spells[spell_id]["_spell"].effects[index]

    def _amount(self, spell_id: int, index: int) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _proc(self, spell_id: int) -> tuple:
        row = self.procs[spell_id]
        return (row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"], row["AttributesMask"],
                row["Chance"], row["Cooldown"], row["Charges"])

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul_items", {"spell": set(self.spells)}), [])
        self.assertLess(max(DECLARED), 217070)      # the set bonuses (SETS) start there
        self.assertLess(max(DECLARED), 217160)      # the build's `dire_maul` starts there
        self.assertEqual(set(self.procs), {COLLAR, MINDTAP_TALISMAN, LAST_CALL, LODESTONE, COUNTER, RAZOR})

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual({k: v for k, v in named.items() if v in SLICE}, {
            "SPELL_PIMGIBS_COLLAR": COLLAR, "SPELL_PIMGIBS_IMP": IMP, "SPELL_PIMGIBS_FIREBOLT": FIREBOLT,
            "SPELL_MINDTAP_TALISMAN": MINDTAP_TALISMAN, "SPELL_MINDTAP": MINDTAP, "SPELL_VIGILANCE": VIGILANCE,
            "SPELL_KREEGS_BREW": BREW, "SPELL_LAST_CALL": LAST_CALL, "SPELL_COUNTERATTACK_LODESTONE": LODESTONE,
            "SPELL_COUNTERATTACK": COUNTER, "SPELL_COUNTERATTACK_STRIKE": COUNTER_STRIKE,
            "SPELL_RAZOR_GAUNTLETS": RAZOR, "SPELL_RAZOR_THORNS": RAZOR_THORNS,
        })
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertIn(f"NPC_PIMGIBS_IMP                 = {IMP_CREATURE}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            COLLAR: "Pimgib's Collar", IMP: "Pimgib's Imp", FIREBOLT: "Firebolt",
            MINDTAP_TALISMAN: "Mindtap Talisman", MINDTAP: "Mindtap", VIGILANCE: "Vigilance", BREW: "Kreeg's Brew",
            LAST_CALL: "Last Call", LODESTONE: "Counterattack Lodestone", COUNTER: "Counterattack",
            COUNTER_STRIKE: "Counterattack", RAZOR: "Razor Gauntlets", RAZOR_THORNS: "Razor Thorns",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, {
            (COLLAR, "spell_dmaul_item_pimgibs_collar"), (IMP, "spell_dmaul_item_pimgibs_imp"),
            (MINDTAP_TALISMAN, "spell_dmaul_item_mindtap_talisman"), (LAST_CALL, "spell_dmaul_item_last_call"),
        })
        self.assertEqual({name for _, name in bound}, registered)
        self.assertIn("void AddSC_dire_maul_items()", self.source)

    def test_items_carry_their_spell(self):
        """Each effect sits on exactly one item of the LIST files, with its trigger and scale (the Bell unscaled)."""
        try:
            from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: PLC0415

            reg = _load_items_registry()
        except Exception as error:  # noqa: BLE001 - a LIST file mid-edit must not hide the other checks
            self.skipTest(f"source/items does not load yet: {error}")
        carriers = {}
        for entry in reg.item_declarations:
            for item_spell in entry["_decl"].spells or ():
                if item_spell.spell_id in DECLARED:
                    carriers.setdefault(item_spell.spell_id, []).append((entry["id"], item_spell))
        self.assertTrue(set(carriers) <= set(ITEM_SPELLS), sorted(carriers))
        missing = []
        for spell_id, (trigger, scale, key) in ITEM_SPELLS.items():
            if spell_id not in carriers:
                missing.append(key)
                continue
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            carrier, item_spell = carriers[spell_id][0]
            self.assertEqual(carrier, key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, scale), key)
            self.assertEqual(item_spell.cooldown, -1, key)      # the spell's own cooldown
        if missing:
            self.skipTest(f"not declared yet (LIST WPs): {missing}")

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in (FIREBOLT, COUNTER_STRIKE, RAZOR_THORNS):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)

    def test_proc_rows_pass_the_spell_proc_lint(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags
        # logs "won't be used" at boot (DMG-R m1, 217048 and 217051).
        from lib import lint  # noqa: PLC0415
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])

    def test_payouts_never_proc(self):
        for spell_id in (IMP, FIREBOLT, MINDTAP, VIGILANCE, BREW, LAST_CALL, COUNTER, COUNTER_STRIKE, RAZOR_THORNS):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])     # no TRIGGERED_CAN_PROC

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("$n", raw["Description_Lang_enUS"], spell_id)            # never renders in game
        for spell_id in (COLLAR, MINDTAP_TALISMAN, LODESTONE, RAZOR):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (IMP, MINDTAP, VIGILANCE, BREW, LAST_CALL, COUNTER):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)  # visible
        for spell_id in (FIREBOLT, BREW, RAZOR_THORNS):
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)    # potency is live
        self.assertEqual(int(self._raw(COUNTER_STRIKE)["DefenseType"]), 2)
        for spell_id in (VIGILANCE, BREW, LAST_CALL):                                   # Uses: off the GCD
            self.assertEqual((self._raw(spell_id)["StartRecoveryTime"], self._raw(spell_id)["StartRecoveryCategory"]),
                             (0, 0), spell_id)

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_pimgibs_collar(self):
        self.assertEqual(self._proc(COLLAR), (0x11000, 0x1, 0x2, 0x3, 0, 20.0, 25000, 0))
        imp = self.spells[IMP]
        tick = self._effect(IMP, 1)
        self.assertEqual((imp["duration_ms"], tick["apply_aura"], tick["amplitude"], tick["implicit_target_a"]),
                         (10000, PERIODIC_DUMMY, 2000, 1))
        bolt = self.spells[FIREBOLT]
        self.assertEqual(int(bolt["school"]), int(School.FIRE))
        self.assertEqual(self._effect(FIREBOLT, 1)["implicit_target_a"], 6)
        declared = self._declared(FIREBOLT)
        self.assertEqual((declared.sp_potency, declared.ap_potency, declared.potency_kind), (20.0, 0, "direct"))
        self.assertEqual(bolt["range_yards"], 40.0)
        self.assertIn("$217041d", self._description(COLLAR))
        collar = self._script("spell_dmaul_item_pimgibs_collar")
        for rule in ("CollarCounts(eventInfo.GetActor() == wearer, wearer->IsAlive(), CastFromItem(spell)",
                     "StateOf(wearer, victim)", "FirstRollOfCast(_rolled, spell)",
                     "TierSpell(GetSpellInfo(), SPELL_PIMGIBS_IMP)", "imp->Called(victim->GetGUID())"):
            self.assertIn(rule, collar)
        imp_script = self._script("spell_dmaul_item_pimgibs_imp")
        for rule in ("ImpStays(wearer->IsAlive(), wearer->IsInCombat())", "SetDuration(0)",
                     "PickImpTarget(CandidateOf(wearer, selected), CandidateOf(wearer, fallback))",
                     "TierSpell(GetSpellInfo(), SPELL_PIMGIBS_FIREBOLT)", "summon->SetTimer(stayMs)",
                     "SetReactState(REACT_PASSIVE)", "GetFirstCollisionPosition(", "GetUnitOwner()"):
            self.assertIn(rule, imp_script)
        removal = imp_script.split("void HandleRemove", 1)[1].split("void Register", 1)[0]
        self.assertNotIn("CastSpell", removal)                  # nothing cast inside the removal (K1)
        self.assertIn("DespawnOrUnsummon()", removal)           # the engine's deferred despawn
        self.assertIn("playerSide = PlayerSide(victim)", self.source)

    def test_mindtap_talisman(self):
        self.assertEqual(self._proc(MINDTAP_TALISMAN), (0x15400, 0, 0x1, 0, 0x4, 50.0, 10000, 0))
        aura = self._effect(MINDTAP_TALISMAN, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, MINDTAP))
        restore = self._effect(MINDTAP, 1)
        self.assertEqual((restore["apply_aura"], restore["misc_value"], restore["amplitude"], self._amount(MINDTAP, 1),
                          restore["implicit_target_a"]), (PERIODIC_ENERGIZE, 0, 1000, 12, 1))
        self.assertEqual(self.spells[MINDTAP]["duration_ms"], 3000)
        self.assertTrue(self._declared(MINDTAP).scale_amount)
        self.assertIn("CostsMana(spellInfo->PowerType, spellInfo->ManaCost, spellInfo->ManaCostPercentage",
                      self._script("spell_dmaul_item_mindtap_talisman"))

    def test_vigilance_charm(self):
        use = self.spells[VIGILANCE]
        self.assertEqual((use["duration_ms"], use["cooldown_ms"]), (15000, 120000))
        buff = self._effect(VIGILANCE, 1)
        self.assertEqual((buff["apply_aura"], buff["misc_value"], self._amount(VIGILANCE, 1),
                          buff["implicit_target_a"]),
                         (MOD_RATING, DODGE_RATING_MASK, 100, 1))
        self.assertNotIn(VIGILANCE, self.procs)

    def test_kreegs_mug(self):
        use = self.spells[BREW]
        self.assertEqual((use["duration_ms"], use["cooldown_ms"]), (6000, 120000))
        heal, mana = self._effect(BREW, 1), self._effect(BREW, 2)
        self.assertEqual((heal["apply_aura"], heal["amplitude"]), (PERIODIC_HEAL, 1000))
        declared = self._declared(BREW, 0)
        self.assertEqual((declared.sp_potency, declared.potency_kind), (30.0, "heal_periodic"))
        self.assertEqual((mana["apply_aura"], mana["misc_value"], mana["amplitude"], self._amount(BREW, 2)),
                         (PERIODIC_ENERGIZE, 0, 1000, 20))
        self.assertTrue(self._declared(BREW, 1).scale_amount)
        raw = self._raw(BREW)
        self.assertFalse(int(raw.get("AuraInterruptFlags") or 0))       # not broken by damage or movement
        self.assertFalse(int(raw.get("InterruptFlags") or 0))
        self.assertFalse(int(raw.get("ChannelInterruptFlags") or 0))
        self.assertEqual(use["cast_time_ms"], 0)                         # usable in combat, no channel, no sitting

    def test_last_call_bell(self):
        use = self.spells[LAST_CALL]
        self.assertEqual((use["duration_ms"], use["cooldown_ms"]), (20000, 90000))
        haste = self._effect(LAST_CALL, 1)
        self.assertEqual((haste["apply_aura"], self._amount(LAST_CALL, 1)), (MOD_CASTING_SPEED_NOT_STACK, 30))
        self.assertEqual(self._proc(LAST_CALL), (0x4400, 0, 0x1, 0, 0, 100.0, 0, 3))
        self.assertEqual(int(self._raw(LAST_CALL)["ProcCharges"]), 3)
        self.assertIn("Your next 3 heals", self._description(LAST_CALL))
        check = self._script("spell_dmaul_item_last_call")
        for rule in ("SPELL_EFFECT_HEAL", "SPELL_AURA_PERIODIC_HEAL", "spell->GetCastTime()",
                     "spellInfo->IsChanneled()", "spell->IsTriggered()", "SpendsLastCallCharge(cast)"):
            self.assertIn(rule, check)

    def test_counterattack_lodestone(self):
        aura = self._effect(LODESTONE, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                         (PROC_TRIGGER_SPELL, COUNTER, 1))
        self.assertEqual(self._proc(LODESTONE), (0x28, 0x7, 0, 0x20, 0, 100.0, 0, 0))     # parries taken, no phase
        buff = self._effect(COUNTER, 1)
        self.assertEqual((buff["apply_aura"], buff["trigger_spell"]), (PROC_TRIGGER_SPELL, COUNTER_STRIKE))
        self.assertEqual(self.spells[COUNTER]["duration_ms"], 10000)
        self.assertEqual(self._proc(COUNTER), (0x154, 0x1, 0x2, 0x3, 0, 100.0, 0, 1))     # one charge
        self.assertEqual(int(self._raw(COUNTER)["ProcCharges"]), 1)
        strike = self.spells[COUNTER_STRIKE]
        self.assertEqual(int(strike["school"]), int(School.NORMAL))
        self.assertTrue(int(strike["attributes"]) & NO_ACTIVE_DEFENSE)
        declared = self._declared(COUNTER_STRIKE)
        self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency), (200.0, 0, 0))
        self.assertEqual(self._effect(COUNTER_STRIKE, 1)["implicit_target_a"], 6)

    def test_razor_gauntlets(self):
        aura = self._effect(RAZOR, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, RAZOR_THORNS))
        self.assertEqual(self._proc(RAZOR), (0x28, 0x7, 0, 0x3, 0, 100.0, 2000, 0))      # no phase
        thorns = self.spells[RAZOR_THORNS]
        self.assertEqual(int(thorns["school"]), int(School.ARCANE))
        declared = self._declared(RAZOR_THORNS)
        self.assertEqual((declared.ap_potency, declared.sp_potency), (5.0, 0))
        self.assertNotEqual(self._effect(RAZOR, 1)["apply_aura"], 15)    # not a DAMAGE_SHIELD (docstring)

    # --- the imp -------------------------------------------------------------------------------------------------

    def test_the_imp_is_a_look(self):
        reg = _load(NPC_FILE)
        rows = {int(r["entry"]): r for r in reg.creature_templates}
        self.assertEqual(set(rows), {IMP_CREATURE})
        self.assertEqual(id_blocks.out_of_reservation("dire_maul_items", {"creature": set(rows)}), [])
        imp = rows[IMP_CREATURE]
        self.assertEqual((imp["name"], imp["faction"], imp["unit_flags"] & 0x02000002, imp["flags_extra"] & 0x40,
                          imp["DamageModifier"], imp["lootid"], imp["ScriptName"]),
                         ("Pimgib's Imp", 35, 0x02000002, 0x40, 0.0, 0, ""))
        models = [(int(m["CreatureID"]), int(m["CreatureDisplayID"])) for m in reg.creature_template_models]
        self.assertEqual(models, [(IMP_CREATURE, 14380)])                # Pimgib's display (creature 14349)

    # --- tier copies ---------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The copy families and what grows: potency and the mana amounts on the primary ratio, Vigilance's Dodge on
        the secondary-curve ratio; durations, chances, cooldowns and charges stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(sorted(index.family(COLLAR)), [COLLAR, IMP, FIREBOLT])
        self.assertEqual(sorted(index.family(MINDTAP_TALISMAN)), [MINDTAP_TALISMAN, MINDTAP])
        self.assertEqual(index.family(VIGILANCE), [VIGILANCE])
        self.assertEqual(index.family(BREW), [BREW])
        self.assertEqual(sorted(index.family(LODESTONE)), [LODESTONE, COUNTER, COUNTER_STRIKE])
        self.assertEqual(sorted(index.family(RAZOR)), [RAZOR, RAZOR_THORNS])
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier, (dodge, mindtap, brew_mana) in EXPECTED_AMOUNTS.items():
            def ratios(root, tier=tier):
                name = NORMAL_TIER[root] if tier == "normal" else tier
                return TIER_RATIOS[name][2], TIER_RATIOS[name][3]

            def copies_of(root):
                ratio, rating_ratio = ratios(root)
                return item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test", rating_ratio)

            self.assertEqual(copies_of(VIGILANCE)[VIGILANCE].effects[0].base_points + 1, dodge, tier)
            self.assertEqual(copies_of(MINDTAP_TALISMAN)[MINDTAP].effects[0].base_points + 1, mindtap, tier)
            brew = copies_of(BREW)[BREW]
            self.assertEqual(brew.effects[1].base_points + 1, brew_mana, tier)
            self.assertAlmostEqual(brew.effects[0].sp_potency, 30.0 * ratios(BREW)[0])
            collar = copies_of(COLLAR)
            self.assertAlmostEqual(collar[FIREBOLT].effects[0].sp_potency, 20.0 * ratios(COLLAR)[0])
            self.assertEqual((collar[IMP].duration_ms, collar[IMP].effects[0].amplitude), (10000, 2000))
            lodestone = copies_of(LODESTONE)
            self.assertAlmostEqual(lodestone[COUNTER_STRIKE].effects[0].base_potency, 200.0 * ratios(LODESTONE)[0])
            self.assertEqual(lodestone[LODESTONE].effects[0].trigger_spell, remap[COUNTER])  # its own buff
            self.assertEqual(lodestone[COUNTER].effects[0].trigger_spell, remap[COUNTER_STRIKE])
            razor = copies_of(RAZOR)
            self.assertAlmostEqual(razor[RAZOR_THORNS].effects[0].ap_potency, 5.0 * ratios(RAZOR)[0])
            self.assertEqual(razor[RAZOR].effects[0].trigger_spell, remap[RAZOR_THORNS])

    def _assert_generator_ratios(self, copies_lib):
        """The ratios above are the generator's own on the replayed itemization tables (skipped on a bare checkout)."""
        from lib import item_variants  # noqa: PLC0415

        try:
            tables, _ = item_variants.load_itemization_tables()
        except Exception:  # noqa: BLE001 - the replay needs the repo's SQL; the literals above still pin the copies
            return
        trinket, epic = 12, 4
        reference = item_variants.ResolvedTier("k", "a", "a", 1, False, 66, epic, 60, False, None, {}, {})
        for tier, (ilvl, quality, ratio, rating_ratio) in TIER_RATIOS.items():
            other = item_variants.ResolvedTier("k", "b", "b", 0, False, ilvl, quality, 60, False, None, {}, {})
            self.assertEqual((copies_lib.tier_ratio(tables, reference, other, trinket),
                              copies_lib.tier_rating_ratio(tables, reference, other, trinket)), (ratio, rating_ratio),
                             tier)


if __name__ == "__main__":
    unittest.main()
