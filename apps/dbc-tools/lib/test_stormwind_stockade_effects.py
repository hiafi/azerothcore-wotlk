"""
The Stormwind Stockade list item effects (the Stockade gear stage, SG-HM): source/items/stormwind_stockade_effects.py
and the scripts in modules/mod-dungeon-bosses (src/Stockade/stockade_items.cpp, StockadeItemsLogic.h). The items that
carry them are stormwind_stockade.py (SG-LIST; its own test checks the list).

Checks:
  - the ids: 216500-216509 in the reservation's list slice (216500-216519), the C++ header names the same ids, every
    scripted_by() name is a script stockade_items.cpp registers (prefix `spell_stockade_item_`);
  - each effect's item carries it with the right trigger, scaled ("budget");
  - the numbers: Token of the Reprieve (heals and ticks, 30% before the heal, 50% once per cast, 30 sec internal
    cooldown, Crit rating 60 for 10 sec), Morbent's Last Draught (Intellect 80 for 15 sec, 2 min, off the GCD), Thandol
    Span Charge (weapon hits 15%, 10 sec, a 3 sec fuse, Fire 5 yd AP potency 100, castable while dead), Thredd's Last
    Smoke Bomb (2 min, 8 sec, 5 yd, 10% less hit chance on enemies, a positive Use), Prison Shank (2 procs a minute on
    melee hits, a 12 sec Physical bleed, AP potency 6 a tick every 3 sec);
  - triggered spells have a range, payouts never proc, item spells pass the triggered-cast rules, tooltips expanded;
  - the scripts: one roll per cast, the in-combat and crowd control filter, one fuse per target, the fuse's blast and
    nothing cast inside an aura removal, the heal threshold read before the heal;
  - the tier copies: damage on the primary ratio, the Reprieve's Crit rating on the secondary-curve ratio, the
    Draught's Intellect on the primary ratio, the Smoke Bomb's 10%, the Token's threshold and chance and every
    duration stay (per-tier values pinned below, from the replayed itemization tables).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_effects.py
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
from lib.dsl import School  # noqa: E402
from lib.dsl.items import SpellTrigger  # noqa: E402
from lib.test_hard_mode_item_effects import _load_items_registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "StockadeItemsLogic.h"
SCRIPT = MODULE_DIR / "stockade_items.cpp"

(TOKEN, REPRIEVE, DRAUGHT, CHARGE, FUSE, BLAST, SMOKE_BOMB, SMOKE, SHANK, BLEED) = range(216500, 216510)
DECLARED = range(TOKEN, BLEED + 1)
SLICE = range(216500, 216520)

SCHOOL_DAMAGE = 2
PERSISTENT_AREA_AURA = 27
DUMMY_AURA = 4
PERIODIC_DAMAGE = 3
MOD_STAT = 29
MOD_HIT_CHANCE = 54
MOD_RATING = 189
PROC_TRIGGER_SPELL = 42
PASSIVE = 0x40
ALLOW_CAST_WHILE_DEAD = 0x00800000
AURA_IS_DEBUFF = 0x04000000
SUPPRESS_CASTER_PROCS = 0x00010000
ALWAYS_AOE_LINE_OF_SIGHT = 0x04000000
CRIT_RATING_MASK = 1792
MECHANIC_BLEED = 15

# spell -> (trigger on its item)
ITEM_SPELLS = {
    TOKEN: SpellTrigger.ON_EQUIP,
    DRAUGHT: SpellTrigger.USE,
    CHARGE: SpellTrigger.ON_EQUIP,
    SMOKE_BOMB: SpellTrigger.USE,
    SHANK: SpellTrigger.ON_EQUIP,
}

# The per-tier ratios item_spell_copies gives a `vanilla_dungeon` item (reference Heroic 66 Epic), read from the
# replayed itemization tables 2026-12-05 (see `_assert_generator_ratios`): (tier, ilvl, quality, primary, secondary).
# The slot multiplier cancels, so a trinket and a one-hand share them. Normal is 27 Rare (26 Rare for Prison Shank).
TIER_RATIOS = {
    "normal_27": (27, 3, 0.225, 0.2077),
    "normal_26": (26, 3, 0.2077, 0.1846),
    "empowered_1": (76, 4, 1.0962, 1.3462),
    "empowered_2": (86, 4, 1.1346, 1.8333),
    "empowered_3": (96, 4, 1.2308, 2.4872),
}


class StockadeListEffectsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in DECLARED}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in SLICE}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _effect(self, spell_id: int, index: int) -> dict:
        return self.spells[spell_id][f"effect{index}"]

    def _amount(self, spell_id: int, index: int) -> int:
        return self._effect(spell_id, index)["base_points"] + 1

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    # --- ids and bindings ----------------------------------------------------------------------------------------

    def test_ids_sit_in_the_list_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(sorted(int(e["id"]) for e in self.reg.spells if int(e["id"]) in SLICE), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade_items", {"spell": set(self.spells)}), [])
        self.assertLess(max(DECLARED), 216540)      # the build's `stormwind_stockade` starts there

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        listed = {k: v for k, v in named.items() if v in SLICE}
        self.assertEqual(listed, {
            "SPELL_REPRIEVE_TOKEN": TOKEN, "SPELL_REPRIEVE": REPRIEVE, "SPELL_MORBENTS_DRAUGHT": DRAUGHT,
            "SPELL_THANDOL_CHARGE": CHARGE, "SPELL_THANDOL_FUSE": FUSE, "SPELL_THANDOL_BLAST": BLAST,
            "SPELL_SMOKE_BOMB": SMOKE_BOMB, "SPELL_SMOKE_BOMB_ZONE": SMOKE, "SPELL_PRISON_SHANK": SHANK,
            "SPELL_PRISON_SHANK_BLEED": BLEED,
        })
        self.assertIn(f"kSpellsListEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsListDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            TOKEN: "Token of the Reprieve", REPRIEVE: "Reprieve", DRAUGHT: "Morbent's Last Draught",
            CHARGE: "Thandol Span Charge", FUSE: "Thandol Fuse", BLAST: "Thandol Blast",
            SMOKE_BOMB: "Thredd's Last Smoke Bomb", SMOKE: "Smoke Bomb", SHANK: "Prison Shank", BLEED: "Prison Shank",
        })

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in DECLARED}
        self.assertEqual(bound, {
            (TOKEN, "spell_stockade_item_token_of_the_reprieve"),
            (CHARGE, "spell_stockade_item_thandol_span_charge"), (FUSE, "spell_stockade_item_thandol_fuse"),
            (BLAST, "spell_stockade_item_thandol_blast"), (SMOKE_BOMB, "spell_stockade_item_smoke_bomb"),
            (SMOKE, "spell_stockade_item_smoke_bomb_zone"), (SHANK, "spell_stockade_item_prison_shank"),
        })
        self.assertTrue({name for _, name in bound} <= registered)

    def test_items_carry_their_spell(self):
        """Each effect sits on exactly one item, with its trigger, scaled with the tier, the spell's own cooldown."""
        carriers = {}
        for entry in self.reg.item_declarations:
            for item_spell in entry["_decl"].spells or ():
                if item_spell.spell_id in DECLARED:
                    carriers.setdefault(item_spell.spell_id, []).append((entry["id"], item_spell))
        self.assertEqual(set(carriers), set(ITEM_SPELLS))
        for spell_id, trigger in ITEM_SPELLS.items():
            self.assertEqual(len(carriers[spell_id]), 1, spell_id)
            key, item_spell = carriers[spell_id][0]
            self.assertTrue(key.startswith("stockade_"), key)
            self.assertEqual((item_spell.trigger, item_spell.scale), (trigger, "budget"), key)
            self.assertEqual(item_spell.cooldown, -1, key)

    # --- rules every effect follows ------------------------------------------------------------------------------

    def test_triggered_spells_have_a_range(self):
        for spell_id in (FUSE, BLAST, SMOKE, BLEED):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)

    def test_payouts_never_proc(self):
        for spell_id in (REPRIEVE, DRAUGHT, FUSE, BLAST, SMOKE_BOMB, SMOKE, BLEED):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)

    def test_tooltips_and_item_spell_rules(self):
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            self.assertEqual(raw["EquippedItemClass"], -1, spell_id)
            self.assertEqual(raw["SpellClassSet"], 0, spell_id)
            self.assertNotIn("{pot", raw["Description_Lang_enUS"], spell_id)
            self.assertNotIn("{pot", raw.get("AuraDescription_Lang_enUS", ""), spell_id)
        for spell_id in (TOKEN, CHARGE, SHANK):
            self.assertTrue(int(self.spells[spell_id]["attributes"]) & PASSIVE, spell_id)
        for spell_id in (REPRIEVE, DRAUGHT, SMOKE_BOMB):
            self.assertFalse(int(self.spells[spell_id].get("attributes") or 0) & PASSIVE, spell_id)  # visible

    # --- each effect ---------------------------------------------------------------------------------------------

    def test_token_of_the_reprieve(self):
        self.assertEqual((self._amount(TOKEN, 1), self._amount(TOKEN, 2)), (30, 50))  # threshold %, chance %
        row = self.procs[TOKEN]
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["Chance"], row["Cooldown"], row["AttributesMask"]),
                         (0x44400, 0x2, 0x2, 0x3, 100.0, 30000, 0x2))
        buff = self._effect(REPRIEVE, 1)
        self.assertEqual((buff["apply_aura"], buff["misc_value"], buff["base_points"] + 1),
                         (MOD_RATING, CRIT_RATING_MASK, 60))
        self.assertEqual(self.spells[REPRIEVE]["duration_ms"], 10000)
        self.assertIn("below $s1% health have a $s2% chance", self._description(TOKEN))
        check = self._script("spell_stockade_item_token_of_the_reprieve").split("bool CheckProc", 1)[1]
        check = check.split("void HandleProc", 1)[0]
        for rule in ("eventInfo.GetActor() != wearer", "IsFriendlyTo(heal->GetTarget())",
                     "SPELL_ATTR3_IGNORE_CASTER_MODIFIERS", "spell->m_CastItem",
                     "WasBelowThreshold(healed->GetHealth(), heal->GetEffectiveHeal(), healed->GetMaxHealth()",
                     "FirstRollOfCast(_rolled, spell)", "roll_chance_i(chance->GetAmount())"):
            self.assertIn(rule, check)
        # the threshold comes before the roll: a cast rolls for its first qualifying target only
        self.assertLess(check.index("WasBelowThreshold"), check.index("FirstRollOfCast"))
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_REPRIEVE)", self._script(
            "spell_stockade_item_token_of_the_reprieve"))

    def test_morbents_last_draught(self):
        s = self.spells[DRAUGHT]
        self.assertEqual((s["duration_ms"], s["cooldown_ms"], self._raw(DRAUGHT)["StartRecoveryTime"],
                          self._raw(DRAUGHT)["StartRecoveryCategory"]), (15000, 120000, 0, 0))
        buff = self._effect(DRAUGHT, 1)
        self.assertEqual((buff["apply_aura"], buff["misc_value"], buff["base_points"] + 1), (MOD_STAT, 3, 80))
        self.assertNotIn(DRAUGHT, self.procs)

    def test_thandol_span_charge(self):
        row = self.procs[CHARGE]
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["Chance"], row["Cooldown"]), (0x154, 0x1, 0x2, 0x3, 15.0, 10000))
        self.assertEqual((self._raw(CHARGE)["ProcTypeMask"], self._raw(CHARGE)["ProcChance"]), (0x154, 15))
        fuse = self.spells[FUSE]
        self.assertEqual((fuse["duration_ms"], self._effect(FUSE, 1)["apply_aura"]), (3000, DUMMY_AURA))
        self.assertTrue(int(fuse["attributes"]) & AURA_IS_DEBUFF)
        blast = self.spells[BLAST]
        effect = self._effect(BLAST, 1)
        self.assertEqual((effect["type"], effect["implicit_target_a"], effect["implicit_target_b"],
                          effect["radius_yards"]), (SCHOOL_DAMAGE, 87, 16, 5.0))
        declared = blast["_spell"].effects[0]
        self.assertEqual((declared.ap_potency, declared.sp_potency), (100.0, 0))   # G8 A: attack power
        self.assertEqual(int(blast["school"]), int(School.FIRE))
        self.assertTrue(int(blast["attributes"]) & ALLOW_CAST_WHILE_DEAD)
        self.assertTrue(int(self._raw(BLAST)["AttributesEx5"]) & ALWAYS_AOE_LINE_OF_SIGHT)
        self.assertEqual(int(self._raw(BLAST)["DefenseType"]), 1)                    # potency is live
        charge = self._script("spell_stockade_item_thandol_span_charge")
        for rule in ("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", "PayoutReaches(StateOf(wearer, victim))",
                     "!HasAnyTier(victim, SPELL_THANDOL_FUSE)", "TierSpell(GetSpellInfo(), SPELL_THANDOL_FUSE)"):
            self.assertIn(rule, charge)
        fuse_script = self._script("spell_stockade_item_thandol_fuse")
        for rule in ("FuseBlasts(EndOf(GetTargetApplication()->GetRemoveMode()))", "m_Events.AddEventAtOffset(",
                     "TierSpell(GetSpellInfo(), SPELL_THANDOL_BLAST)", "GetInstanceId() != instanceId"):
            self.assertIn(rule, fuse_script)
        self.assertIn("PayoutReaches(StateOf(wearer, unit))", self._script("spell_stockade_item_thandol_blast"))

    def test_thredds_last_smoke_bomb(self):
        use = self.spells[SMOKE_BOMB]
        self.assertEqual((use["duration_ms"], use["cooldown_ms"], self._raw(SMOKE_BOMB)["StartRecoveryTime"]),
                         (8000, 120000, 0))
        self.assertEqual(self._effect(SMOKE_BOMB, 1)["implicit_target_a"], 1)       # a self buff: the bots press it
        zone = self._effect(SMOKE, 1)
        self.assertEqual((zone["type"], zone["apply_aura"], zone["base_points"] + 1, zone["implicit_target_a"],
                          zone["implicit_target_b"], zone["radius_yards"]),
                         (PERSISTENT_AREA_AURA, MOD_HIT_CHANCE, -10, 18, 28, 5.0))
        self.assertEqual(self.spells[SMOKE]["duration_ms"], 8000)
        self.assertFalse(self.spells[SMOKE]["_spell"].effects[0].scale_amount)     # 10% on every tier
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_SMOKE_BOMB_ZONE)",
                      self._script("spell_stockade_item_smoke_bomb"))
        zone_script = self._script("spell_stockade_item_smoke_bomb_zone")
        self.assertIn("DoCheckAreaTarget", zone_script)
        self.assertIn("PayoutReaches(StateOf(wearer, target))", zone_script)

    def test_prison_shank(self):
        aura = self._effect(SHANK, 1)
        self.assertEqual((aura["apply_aura"], aura["trigger_spell"]), (PROC_TRIGGER_SPELL, BLEED))
        row = self.procs[SHANK]
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["ProcsPerMinute"], row["Cooldown"]), (0x14, 0x1, 0x2, 0x3, 2.0, 0))
        bleed = self.spells[BLEED]
        tick = self._effect(BLEED, 1)
        self.assertEqual((bleed["duration_ms"], tick["apply_aura"], tick["amplitude"]), (12000, PERIODIC_DAMAGE, 3000))
        self.assertEqual(int(self._raw(BLEED)["Mechanic"]), MECHANIC_BLEED)          # ignores armor
        self.assertEqual(int(bleed["school"]), int(School.NORMAL))
        declared = bleed["_spell"].effects[0]
        self.assertEqual((declared.ap_potency, declared.potency_kind), (6.0, "periodic"))
        shank = self._script("spell_stockade_item_prison_shank")
        self.assertIn("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", shank)
        self.assertIn("PayoutReaches(StateOf(wearer, victim))", shank)

    # --- tier copies ---------------------------------------------------------------------------------------------

    def test_scaled_tiers(self):
        """The copy families and what grows: damage potency and the Draught's Intellect on the primary ratio, the
        Reprieve's Crit rating on the secondary-curve ratio; the Token's threshold and chance, the Smoke Bomb's 10%,
        durations, radii and proc rows stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(sorted(index.family(TOKEN)), [TOKEN, REPRIEVE])
        self.assertEqual(index.family(DRAUGHT), [DRAUGHT])
        self.assertEqual(sorted(index.family(CHARGE)), [CHARGE, FUSE, BLAST])
        self.assertEqual(sorted(index.family(SMOKE_BOMB)), [SMOKE_BOMB, SMOKE])
        self.assertEqual(sorted(index.family(SHANK)), [SHANK, BLEED])
        self._assert_generator_ratios(item_spell_copies)
        remap = {spell_id: n for n, spell_id in enumerate(DECLARED, start=1)}
        expected = {  # tier: (Reprieve Crit rating, Draught Intellect)
            "normal_27": (12, 18), "empowered_1": (81, 88), "empowered_2": (110, 91), "empowered_3": (149, 98),
        }
        for tier, (crit, intellect) in expected.items():
            _, _, ratio, rating_ratio = TIER_RATIOS[tier]
            copies = {}
            for root in (TOKEN, DRAUGHT, CHARGE, SMOKE_BOMB, SHANK):
                copies.update(item_spell_copies.build_copies(index, index.family(root), remap, ratio, "test",
                                                             rating_ratio))
            self.assertEqual(copies[REPRIEVE].effects[0].base_points + 1, crit, tier)
            self.assertEqual(copies[DRAUGHT].effects[0].base_points + 1, intellect, tier)
            self.assertEqual([e.base_points + 1 for e in copies[TOKEN].effects if e], [30, 50], tier)
            self.assertEqual(copies[SMOKE].effects[0].base_points + 1, -10, tier)
            self.assertAlmostEqual(copies[BLAST].effects[0].ap_potency, 100.0 * ratio)
            self.assertEqual((copies[FUSE].duration_ms, copies[SMOKE].duration_ms), (3000, 8000))
        _, _, ratio, _ = TIER_RATIOS["normal_26"]
        copies = item_spell_copies.build_copies(index, index.family(SHANK), remap, ratio, "test")
        self.assertAlmostEqual(copies[BLEED].effects[0].ap_potency, 6.0 * ratio)
        self.assertEqual(copies[SHANK].effects[0].trigger_spell, remap[BLEED])       # the copy triggers its own bleed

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
