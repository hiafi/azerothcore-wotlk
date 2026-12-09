"""
The Wailing Caverns list item effects (the Wailing Caverns gear stage, WCG-FX): source/items/wailing_caverns_effects.py,
Ripclaw in source/npcs/wailing_caverns/items.py and the scripts in modules/mod-dungeon-bosses
(src/WailingCaverns/wailing_caverns_items.cpp, WailingCavernsItemsLogic.h). The items that carry them are the two
LIST files (wailing_caverns_pit.py, wailing_caverns_chasm.py); their own tests check the lists.

Checks:
  - the ids: 218560-218570 in the reservation's list slice (218560-218589), below the set bonuses (218590) and the
    build's `wailing_caverns` block (219400); Ripclaw 301360; the C++ header names the same ids; every scripted_by()
    name is a script wailing_caverns_items.cpp registers (prefix `spell_wc_item_`);
  - each effect's item carries it with the right trigger and scale (skipped for an item whose LIST file has not
    landed);
  - the numbers and triggers of the six effects (proc flags, types, phases, hit masks, chances, internal cooldowns,
    durations, cooldowns, potencies and their kinds, the rating);
  - triggered spells have a range, payouts never proc, the proc rows pass the spell_proc lint (`--only items` skips
    it), item spells pass the triggered-cast rules, potency is live (DefenseType), Venom Shot reads ranged attack
    power, tooltips expanded, visible buffs are not passive, Uses are off the GCD;
  - the scripts: one roll per cast, the payout filter, the damage and heal cast checks, the Collar's refusal, Ripclaw's
    leap and the deferred pounce;
  - Ripclaw is a look only (not selectable or attackable, faction 35, no loot or XP, DamageModifier 0, the red raptor
    display 2573);
  - the tier copies: potency on the primary ratio, the Horn's Haste rating on the secondary-curve ratio; durations,
    chances, cooldowns stay (per-tier values pinned below, from the replayed itemization tables), and the Normal
    tier's values at the levels that wear it (20-28).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_effects.py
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

EFFECTS_FILE = TOOL_ROOT / "source" / "items" / "wailing_caverns_effects.py"
NPC_FILE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns" / "items.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = MODULE_DIR / "WailingCavernsItemsLogic.h"
SCRIPT = MODULE_DIR / "wailing_caverns_items.cpp"

(ROD, LIGHTNING, VIPER, VENOM, BELLOW, COLLAR, POUNCE, VENOMSTRIKE, VENOM_SHOT, DREAMCATCHER,
 DREAM) = range(218560, 218571)
DECLARED = range(ROD, DREAM + 1)
SLICE = range(218560, 218590)
RIPCLAW = 301360

SCHOOL_DAMAGE = 2
DUMMY_EFFECT = 3
PERIODIC_DAMAGE = 3
PERIODIC_HEAL = 8
PROC_TRIGGER_SPELL = 42
MOD_RATING = 189
PASSIVE = 0x40
USES_RANGED_SLOT = 0x2
NO_ACTIVE_DEFENSE = 0x00200000
IGNORE_LINE_OF_SIGHT = 0x4
SUPPRESS_CASTER_PROCS = 0x00010000
HASTE_RATING_MASK = (1 << 17) | (1 << 18) | (1 << 19)
DISPEL_MAGIC = 1
DISPEL_POISON = 4

# spell -> (trigger on its item, scale, the item key the LIST files use)
ITEM_SPELLS = {
    ROD: (SpellTrigger.ON_EQUIP, "budget", "wc_pythass_lightning_rod"),
    VIPER: (SpellTrigger.ON_EQUIP, "budget", "wc_stinging_viper"),
    BELLOW: (SpellTrigger.USE, "budget", "wc_thunder_lizards_horn"),
    COLLAR: (SpellTrigger.USE, "budget", "wc_ripclaws_collar"),
    VENOMSTRIKE: (SpellTrigger.ON_EQUIP, "budget", "wc_venomstrike"),
    DREAMCATCHER: (SpellTrigger.ON_EQUIP, "budget", "wc_naralexs_dreamcatcher"),
}

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-08 (see `_assert_generator_ratios`): tier -> (ilvl, quality, primary,
# secondary). The slot multiplier cancels. Normal is each item's own level, Rare (HANDOFF 1.3, 1.4).
TIER_RATIOS = {
    "normal_22": (22, 3, 0.1731, 0.1615),       # Thunder Lizard's Horn
    "normal_24": (24, 3, 0.2077, 0.1846),       # the Rod, Stinging Viper, Ripclaw's Collar, Venomstrike
    "normal_28": (28, 3, 0.225, 0.2077),        # Naralex's Dreamcatcher (G1 A or B: the item level is 28 either way)
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}
# root effect spell -> its Normal tier
NORMAL_TIER = {ROD: "normal_24", VIPER: "normal_24", BELLOW: "normal_22", COLLAR: "normal_24",
               VENOMSTRIKE: "normal_24", DREAMCATCHER: "normal_28"}
# tier -> the Horn's Haste rating (rounded, the copies' amount)
EXPECTED_HASTE = {"normal": 16, "empowered_1": 135, "empowered_2": 183, "empowered_3": 249}
# payout -> (its root, the declared potency field, the Heroic number)
POTENCIES = {
    LIGHTNING: (ROD, "base_potency", 350.0),
    VENOM: (VIPER, "ap_potency", 3.0),
    POUNCE: (COLLAR, "base_potency", 1400.0),
    VENOM_SHOT: (VENOMSTRIKE, "ap_potency", 25.0),
    DREAM: (DREAMCATCHER, "sp_potency", 6.0),
}


def _load(path: Path):
    return registry.load_class_file(path, ids_cfg=id_blocks.IDS, existing_group_ids=id_blocks._AnySet(),
                                    existing_creature_rows=id_blocks._AnyRows(),
                                    creature_columns=id_blocks.spell_tables.CREATURE_TEMPLATE_COLUMNS,
                                    creature_defaults=id_blocks.spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class WailingCavernsListEffectsTest(unittest.TestCase):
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
                row["Chance"], row["Cooldown"], row["Charges"], row["ProcsPerMinute"])

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns_items", {"spell": set(self.spells)}), [])
        self.assertLess(max(DECLARED), 218590)      # the set bonuses (SETS) start there
        self.assertLess(max(DECLARED), 219400)      # the build's `wailing_caverns` starts there
        self.assertEqual(set(self.procs), {ROD, VIPER, VENOMSTRIKE, DREAMCATCHER})

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        self.assertEqual({k: v for k, v in named.items() if v in SLICE}, {
            "SPELL_PYTHASS_LIGHTNING_ROD": ROD, "SPELL_CALLED_LIGHTNING": LIGHTNING, "SPELL_STINGING_VIPER": VIPER,
            "SPELL_STINGING_VENOM": VENOM, "SPELL_THUNDEROUS_BELLOW": BELLOW, "SPELL_CALL_RIPCLAW": COLLAR,
            "SPELL_RIPCLAWS_POUNCE": POUNCE, "SPELL_VENOMSTRIKE": VENOMSTRIKE, "SPELL_VENOM_SHOT": VENOM_SHOT,
            "SPELL_NARALEXS_DREAMCATCHER": DREAMCATCHER, "SPELL_PLEASANT_DREAM": DREAM,
        })
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertIn(f"NPC_RIPCLAW                     = {RIPCLAW}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            ROD: "Pythas's Lightning Rod", LIGHTNING: "Called Lightning", VIPER: "Stinging Viper",
            VENOM: "Stinging Venom", BELLOW: "Thunderous Bellow", COLLAR: "Call Ripclaw", POUNCE: "Ripclaw's Pounce",
            VENOMSTRIKE: "Venomstrike", VENOM_SHOT: "Venom Shot", DREAMCATCHER: "Naralex's Dreamcatcher",
            DREAM: "Pleasant Dream",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names}
        self.assertEqual(bound, {
            (ROD, "spell_wc_item_pythass_lightning_rod"), (VIPER, "spell_wc_item_stinging_viper"),
            (COLLAR, "spell_wc_item_ripclaws_collar"), (VENOMSTRIKE, "spell_wc_item_venomstrike"),
            (DREAMCATCHER, "spell_wc_item_naralexs_dreamcatcher"),
        })
        self.assertEqual({name for _, name in bound}, registered)
        self.assertTrue(all(name.startswith("spell_wc_item_") for name in registered))
        self.assertIn("void AddSC_wailing_caverns_items()", self.source)

    def test_items_carry_their_spell(self):
        """Each effect sits on exactly one item of the LIST files, with its trigger and scale."""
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
        for spell_id in (LIGHTNING, VENOM, POUNCE, VENOM_SHOT, DREAM):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 40.0, spell_id)
        self.assertEqual(self.spells[COLLAR]["range_yards"], 30.0)       # the Use: G6 A's 30 yd

    def test_lints_on_the_declarations(self):
        # generate's spell lints run only on the full path (not under --only items): a phase mask on TAKEN flags
        # logs "won't be used" at boot (Dire Maul R m1); a unit-targeted spell with no range never lands.
        from lib import lint  # noqa: PLC0415
        entries = list(self.reg.spells)
        self.assertEqual(lint.check_spell_proc_rows(list(self.reg.spell_procs), {}, allow={}), [])
        self.assertEqual(lint.check_zero_range_unit_target(entries), [])
        self.assertEqual(lint.check_range_on_nonself_helpers(entries), [])
        self.assertEqual(lint.check_custom_equipped_item_class(entries), [])
        self.assertEqual(lint.check_potency_defense_type(entries, set()), [])

    def test_payouts_never_proc(self):
        for spell_id in (LIGHTNING, VENOM, BELLOW, COLLAR, POUNCE, VENOM_SHOT, DREAM):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)
        for row in self.procs.values():
            self.assertFalse(int(row["AttributesMask"]) & 0x2, row["SpellId"])     # no TRIGGERED_CAN_PROC
            self.assertEqual(row["ProcsPerMinute"], 0, row["SpellId"])             # flat chances (Systems.md 5)
            self.assertGreater(row["Cooldown"], 0, row["SpellId"])                 # every proc has a throttle

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, entry in self.spells.items():
            raw = entry["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
            self.assertNotIn("$n", raw["Description_Lang_enUS"], spell_id)            # never renders in game
        for spell_id in (ROD, VIPER, VENOMSTRIKE, DREAMCATCHER):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (VENOM, BELLOW, DREAM):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)  # visible
        for spell_id in (LIGHTNING, VENOM, VENOM_SHOT, DREAM):
            self.assertEqual(int(self._raw(spell_id)["DefenseType"]), 1, spell_id)    # potency is live
        self.assertEqual(int(self._raw(POUNCE)["DefenseType"]), 2)
        for spell_id in (BELLOW, COLLAR):                                               # Uses: off the GCD
            self.assertEqual((self._raw(spell_id)["StartRecoveryTime"], self._raw(spell_id)["StartRecoveryCategory"]),
                             (0, 0), spell_id)
            self.assertEqual(self.spells[spell_id]["cooldown_ms"], 120000, spell_id)
        # Every damage and heal number is shown through its potency text, every aura amount through $s1.
        self.assertIn("$s1", self._description(BELLOW))
        self.assertIn("$218563t1", self._description(VIPER))
        self.assertIn("$218570d", self._description(DREAMCATCHER))

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_pythass_lightning_rod(self):
        self.assertEqual(self._proc(ROD), (0x11000, 0x1, 0x2, 0x3, 0, 20.0, 15000, 0, 0))  # U12 A: damage only
        aura = self._effect(ROD, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"], aura["implicit_target_a"]),
                         (PROC_TRIGGER_SPELL, LIGHTNING, 1))
        strike = self.spells[LIGHTNING]
        self.assertEqual(int(strike["school"]), int(School.NATURE))
        self.assertEqual((self._effect(LIGHTNING, 1)["type"], self._effect(LIGHTNING, 1)["implicit_target_a"]),
                         (SCHOOL_DAMAGE, 6))
        declared = self._declared(LIGHTNING)
        self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency, declared.potency_kind),
                         (350.0, 0, 0, "direct"))                      # G5 A: flat
        rod = self._script("spell_wc_item_pythass_lightning_rod")
        for rule in ("LightningRodCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo)",
                     "StateOf(wearer, eventInfo.GetActionTarget())", "FirstRollOfCast(_rolled,"):
            self.assertIn(rule, rod)
        self.assertNotIn("CastSpell", rod)                     # the data triggers the strike

    def test_stinging_viper(self):
        self.assertEqual(self._proc(VIPER), (0x14, 0x1, 0x2, 0x3, 0, 15.0, 15000, 0, 0))
        aura = self._effect(VIPER, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, VENOM))
        poison = self.spells[VENOM]
        tick = self._effect(VENOM, 1)
        self.assertEqual((int(poison["school"]), poison["duration_ms"], tick["apply_aura"], tick["amplitude"],
                          tick["implicit_target_a"]), (int(School.NATURE), 15000, PERIODIC_DAMAGE, 3000, 6))
        self.assertEqual(int(self._raw(VENOM)["DispelType"]), DISPEL_POISON)
        self.assertFalse(int(self._raw(VENOM).get("CumulativeAura") or 0))     # a new one replaces the old
        declared = self._declared(VENOM)
        self.assertEqual((declared.ap_potency, declared.sp_potency, declared.potency_kind), (3.0, 0, "periodic"))
        script = self._script("spell_wc_item_stinging_viper")
        for rule in ("WeaponProcCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget()))",
                     "FirstRollOfCast(_rolled, eventInfo.GetProcSpell())"):
            self.assertIn(rule, script)

    def test_thunder_lizards_horn(self):
        use = self.spells[BELLOW]
        self.assertEqual((use["duration_ms"], use["cooldown_ms"]), (15000, 120000))
        buff = self._effect(BELLOW, 1)
        self.assertEqual((buff["apply_aura"], buff["misc_value"], self._amount(BELLOW, 1), buff["implicit_target_a"]),
                         (MOD_RATING, HASTE_RATING_MASK, 100, 1))
        self.assertNotIn(BELLOW, self.procs)
        self.assertNotIn(BELLOW, {int(r["spell_id"]) for r in self.reg.spell_script_names})   # pure data

    def test_ripclaws_collar(self):
        use = self.spells[COLLAR]
        dummy = self._effect(COLLAR, 1)
        self.assertEqual((dummy["type"], dummy["implicit_target_a"]), (DUMMY_EFFECT, 6))     # enemy-targeted
        self.assertFalse(int(self._raw(COLLAR).get("DefenseType") or 0))                        # no hit roll
        self.assertEqual(use["duration_ms"], 0)
        pounce = self.spells[POUNCE]
        self.assertEqual(int(pounce["school"]), int(School.NORMAL))
        self.assertTrue(int(pounce["attributes"]) & NO_ACTIVE_DEFENSE)
        self.assertTrue(int(self._raw(POUNCE)["AttributesEx2"]) & IGNORE_LINE_OF_SIGHT)        # the script checks it
        declared = self._declared(POUNCE)
        self.assertEqual((declared.base_potency, declared.sp_potency, declared.ap_potency), (1400.0, 0, 0))
        self.assertEqual(self._effect(POUNCE, 1)["implicit_target_a"], 6)
        self.assertNotIn(COLLAR, self.procs)
        script = self._script("spell_wc_item_ripclaws_collar")
        for rule in ("CollarAccepts(StateOf(wearer, target))", "SPELL_FAILED_BAD_TARGETS",
                     "SendRipclaw(wearer, target, TierSpell(GetSpellInfo(), SPELL_RIPCLAWS_POUNCE))",
                     "OnCheckCast", "SPELL_EFFECT_DUMMY"):
            self.assertIn(rule, script)
        send = self.source.split("static void SendRipclaw", 1)[1].split("\n}\n", 1)[0]
        for rule in ("DismissRipclaw(wearer)", "GetFirstCollisionPosition(kRipclawSpawnDistance, kRipclawSpawnAngle)",
                     "RipclawStrikeMs(RipclawLeapMs(", "TEMPSUMMON_TIMED_DESPAWN", "RipclawStayMs(strikeMs)",
                     "SetReactState(REACT_PASSIVE)", "MoveJump(landing, kRipclawLeapSpeedXY, kRipclawLeapSpeedZ)",
                     "m_Events.AddEventAtOffset(",
                     "RipclawStrikes(wearer->IsAlive(), StateOf(wearer, victim), inSight)",
                     "IsWithinLOSInMap(victim)", "wearer->GetMapId() != mapId", "Milliseconds(strikeMs)"):
            self.assertIn(rule, send)

    def test_venomstrike(self):
        self.assertEqual(self._proc(VENOMSTRIKE), (0x140, 0x1, 0x2, 0x3, 0, 20.0, 10000, 0, 0))
        aura = self._effect(VENOMSTRIKE, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, VENOM_SHOT))
        shot = self.spells[VENOM_SHOT]
        self.assertEqual(int(shot["school"]), int(School.NATURE))
        self.assertTrue(int(shot["attributes"]) & USES_RANGED_SLOT)    # ranged attack power (module docstring)
        declared = self._declared(VENOM_SHOT)
        self.assertEqual((declared.ap_potency, declared.sp_potency, declared.potency_kind), (25.0, 0, "direct"))
        self.assertIn("$RAP", self._description(VENOM_SHOT))
        from lib.dsl.model import uses_ranged_attack_power  # noqa: PLC0415
        self.assertTrue(uses_ranged_attack_power(int(shot["attributes"]), self._raw(VENOM_SHOT)))
        self.assertIn("WeaponProcCounts(CastOf(wearer, eventInfo), StateOf(wearer, eventInfo.GetActionTarget()))",
                      self._script("spell_wc_item_venomstrike"))

    def test_naralexs_dreamcatcher(self):
        self.assertEqual(self._proc(DREAMCATCHER), (0x4400, 0x6, 0x2, 0x3, 0, 25.0, 10000, 0, 0))
        aura = self._effect(DREAMCATCHER, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, DREAM))
        dream = self.spells[DREAM]
        tick = self._effect(DREAM, 1)
        self.assertEqual((dream["duration_ms"], tick["apply_aura"], tick["amplitude"], tick["implicit_target_a"]),
                         (6000, PERIODIC_HEAL, 2000, 21))
        self.assertEqual(int(self._raw(DREAM)["DispelType"]), DISPEL_MAGIC)
        self.assertFalse(int(self._raw(DREAM).get("CumulativeAura") or 0))     # refresh, no stack
        declared = self._declared(DREAM)
        self.assertEqual((declared.sp_potency, declared.potency_kind), (6.0, "heal_periodic"))
        script = self._script("spell_wc_item_naralexs_dreamcatcher")
        for rule in ("DreamcatcherCounts(CastOf(wearer, eventInfo), EffectsOf(spellInfo), healed->IsAlive())",
                     "FirstRollOfCast(_rolled, eventInfo.GetProcSpell())"):
            self.assertIn(rule, script)
        effects = self.source.split("static CastEffects EffectsOf", 1)[1].split("\n}\n", 1)[0]
        for rule in ("SPELL_EFFECT_HEAL)", "SPELL_EFFECT_HEAL_PCT", "SPELL_AURA_PERIODIC_HEAL",
                     "SPELL_EFFECT_SCHOOL_DAMAGE", "SPELL_AURA_PERIODIC_DAMAGE)"):
            self.assertIn(rule, effects)

    def test_the_scripts_cast_nothing_inside_a_callback(self):
        # Only the Collar's deferred pounce casts, from the wearer's event queue; the procs are data.
        self.assertEqual(self.source.count("->CastSpell("), 1)
        self.assertIn("playerSide = PlayerSide(victim)", self.source)
        self.assertNotIn("AfterEffectRemove", self.source)

    # --- Ripclaw ---------------------------------------------------------------------------------------------------

    def test_ripclaw_is_a_look(self):
        reg = _load(NPC_FILE)
        rows = {int(r["entry"]): r for r in reg.creature_templates}
        self.assertEqual(set(rows), {RIPCLAW})
        self.assertEqual(id_blocks.out_of_reservation("wailing_caverns_items", {"creature": set(rows)}), [])
        ripclaw = rows[RIPCLAW]
        self.assertEqual((ripclaw["name"], ripclaw["faction"], ripclaw["unit_flags"] & 0x02000002,
                          ripclaw["flags_extra"] & 0x40, ripclaw["DamageModifier"], ripclaw["lootid"],
                          ripclaw["ScriptName"], ripclaw["type"]),
                         ("Ripclaw", 35, 0x02000002, 0x40, 0.0, 0, "", 1))
        models = [(int(m["CreatureID"]), int(m["CreatureDisplayID"]), float(m["DisplayScale"]))
                  for m in reg.creature_template_models]
        self.assertEqual(models, [(RIPCLAW, 2573, 1.0)])                 # the build's red raptor, unscaled

    # --- tier copies ---------------------------------------------------------------------------------------------

    def _copies(self, item_spell_copies, index, root, tier):
        name = NORMAL_TIER[root] if tier == "normal" else tier
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        ratio, rating_ratio = TIER_RATIOS[name][2], TIER_RATIOS[name][3]
        return item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test", rating_ratio), ratio

    def test_scaled_tiers(self):
        """The copy families and what grows: potency on the primary ratio, the Horn's Haste rating on the
        secondary-curve ratio; durations, chances and cooldowns stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(sorted(index.family(ROD)), [ROD, LIGHTNING])
        self.assertEqual(sorted(index.family(VIPER)), [VIPER, VENOM])
        self.assertEqual(index.family(BELLOW), [BELLOW])
        self.assertEqual(sorted(index.family(COLLAR)), [COLLAR, POUNCE])
        self.assertEqual(sorted(index.family(VENOMSTRIKE)), [VENOMSTRIKE, VENOM_SHOT])
        self.assertEqual(sorted(index.family(DREAMCATCHER)), [DREAMCATCHER, DREAM])
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        for tier, haste in EXPECTED_HASTE.items():
            bellow, _ = self._copies(item_spell_copies, index, BELLOW, tier)
            self.assertEqual(bellow[BELLOW].effects[0].base_points + 1, haste, tier)
            self.assertEqual((bellow[BELLOW].duration_ms, bellow[BELLOW].cooldown_ms), (15000, 120000), tier)
            for payout, (root, field, heroic) in POTENCIES.items():
                copies, ratio = self._copies(item_spell_copies, index, root, tier)
                self.assertAlmostEqual(getattr(copies[payout].effects[0], field), heroic * ratio, msg=(tier, payout))
                self.assertEqual(copies[root].effects[0].trigger_spell if root != COLLAR else remap[payout],
                                 remap[payout], (tier, root))              # each tier triggers its own payout
                self.assertEqual(copies[payout].duration_ms, self.spells[payout]["duration_ms"], (tier, payout))

    def test_normal_values_at_the_levels_that_wear_them(self):
        """The Normal tier's numbers where it drops (HANDOFF 4: the leveling caveat), from lib/potency at the
        copies' potency: small, and about the same share of a level 20-28 player's output as the Heroic tier's of a
        level 60 player's (the STAGE-WCG-FX report)."""
        from lib import potency  # noqa: PLC0415

        def average(effect, level):
            resolved = potency.resolve(effect, 1)
            roll = 1.0 + resolved.variance_pct / 200.0
            return potency.simulate_value(resolved, level, 1, roll)

        rod_n = 350.0 * TIER_RATIOS["normal_24"][2]
        pounce_n = 1400.0 * TIER_RATIOS["normal_24"][2]
        rod = potency.PotencyEffect(base_potency=rod_n, kind="direct", t_ms=1500)
        pounce = potency.PotencyEffect(base_potency=pounce_n, kind="direct", t_ms=1500, base_side="ap")
        self.assertAlmostEqual(average(rod, 20), 17.2, delta=1.0)
        self.assertAlmostEqual(average(rod, 24), 19.4, delta=1.0)
        self.assertAlmostEqual(average(pounce, 20), 101.7, delta=2.0)
        self.assertAlmostEqual(average(pounce, 24), 115.2, delta=2.0)
        # The Heroic numbers at 60 for comparison (the declared spells).
        self.assertAlmostEqual(average(potency.PotencyEffect(base_potency=350.0, kind="direct", t_ms=1500), 60),
                               449.4, delta=2.0)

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
