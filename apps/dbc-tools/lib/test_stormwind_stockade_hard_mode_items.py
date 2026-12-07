"""
The Stormwind Stockade hard mode items and their effects (the Stockade gear stage, SG-HM):
source/items/stormwind_stockade_hard_mode.py, source/items/stormwind_stockade_hard_mode_effects.py, the Whistle's guard
in source/npcs/stormwind_stockade/hard_mode_items.py and the scripts in modules/mod-dungeon-bosses
(src/Stockade/stockade_items.cpp, StockadeItemsLogic.h).

Checks:
  - the list: the three items of the dungeon doc's hard mode list (docs/dungeons/stormwind-stockade-rework.md ## Loot,
    rulings 41 and 47; the table is copied below because docs/ is not in every checkout), all new on the hard mode
    ladder, Bind on Pickup, a stock look of the doc's type and slot, the doc's primary and secondaries, the socket
    picks (one red +4 Crit on the Lantern and the Blade, none on the trinket), no declared multiplier, every shape stat
    on every materialized tier;
  - the effect spells and the guard sit in the reservation's hard mode slice, the C++ header names the same ids, every
    scripted_by() name is a script stockade_items.cpp registers, all prefixed `spell_stockade_item_`;
  - each item carries its spell: the Blade scaled ("budget"), the Lantern and the Whistle one spell for every tier;
  - the numbers (the Lantern's 3 min, 10 sec, 8 yd, 10% and 3 min Night Blind; the Whistle's 3 min, 15 sec, 2 guards
    and its 2 sec hold; the Blade's 15%, 10 sec, 2 sec mark and AP potency 120 with no dodge, parry or block), the
    triggered spells' ranges, the in-combat and boss rules in the scripts, the Night Blind gate, the guards' hold and
    lifetime, nothing cast inside an aura removal;
  - the tier copies: the strike grows on the hard mode ladder's primary ratios, the mark's 2 sec and the proc row stay.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_stormwind_stockade_hard_mode_items.py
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade"
HEADER = MODULE_DIR / "StockadeItemsLogic.h"
SCRIPT = MODULE_DIR / "stockade_items.cpp"
NPCS = TOOL_ROOT / "source" / "npcs" / "stormwind_stockade"
# the docs repo's checkout (a worktree has none: set STOCKADE_GEAR_DOCS_DIR, as the list test reads it)
DOCS_DIR = Path(os.environ.get("STOCKADE_GEAR_DOCS_DIR") or REPO_ROOT / "docs")
DOC = DOCS_DIR / "dungeons" / "stormwind-stockade-rework.md"

(LANTERN, LIGHT, NIGHT_BLIND, LANTERN_LOOK, WHISTLE, RIOT_TAUNT, BLADE, MARK, STRIKE,
 RIOT_STRIKE) = range(216520, 216530)
DECLARED = range(LANTERN, RIOT_STRIKE + 1)
SLICE = range(216520, 216540)
RESERVATION = range(216500, 216540)
GUARD = 301350
CREATURES = range(301350, 301355)

SCHOOL_DAMAGE = 2
APPLY_AURA = 6
PERSISTENT_AREA_AURA = 27
ATTACK_ME = 114
DUMMY_AURA = 4
MOD_TAUNT = 11
MOD_DAMAGE_PERCENT_TAKEN = 87
PERIODIC_DUMMY = 226
PASSIVE = 0x40
NO_ACTIVE_DEFENSE = 0x00200000
AURA_IS_DEBUFF = 0x04000000
NO_IMMUNITIES = 0x20000000
SUPPRESS_CASTER_PROCS = 0x00010000
ALLOW_AURA_WHILE_DEAD = 0x00100000
IGNORE_LINE_OF_SIGHT = 0x00000004   # AttributesEx2

# stormwind-stockade-rework.md ## Loot, "Hard mode: Bazil Thredd, Storm the Room" (approved 2026-11-30), copied:
# key -> (name, item_template class, subclass, InventoryType, the doc's stats in order).
DOC_LIST = {
    "stockade_hm_stockade_guards_lantern": ("Stockade Guard's Lantern", 4, 0, 23, ("Spirit", "Crit", "Versatility")),
    "stockade_hm_riot_leaders_whistle": ("Riot Leader's Whistle", 4, 0, 12, ("Strength", "Dodge")),
    "stockade_hm_blade_left_in_the_dark": ("Blade Left in the Dark", 2, 15, 13, ("Agility", "Crit", "Proc Chance")),
}
TRINKETS = {"stockade_hm_riot_leaders_whistle"}
# key -> (spell, trigger, scale)
ITEM_SPELLS = {
    "stockade_hm_stockade_guards_lantern": (LANTERN, SpellTrigger.USE, None),
    "stockade_hm_riot_leaders_whistle": (WHISTLE, SpellTrigger.USE, "budget"),  # G3 B + C
    "stockade_hm_blade_left_in_the_dark": (BLADE, SpellTrigger.ON_EQUIP, "budget"),
}
_STAT_WORDS = {"Proc": "Proc Chance"}


def _shape_words(name: str | None) -> tuple:
    if name is None:
        return ()
    return tuple(_STAT_WORDS.get(w, w) for w in name.replace(" (Solo)", "").split("/"))


class StockadeHardModeItemsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load_items_registry()
        cls.spells = {int(e["id"]): e for e in cls.reg.spells if int(e["id"]) in DECLARED}
        cls.decls = {e["id"]: e["_decl"] for e in cls.reg.item_declarations if e["id"] in DOC_LIST}
        cls.procs = {int(r["SpellId"]): r for r in cls.reg.spell_procs if int(r["SpellId"]) in SLICE}
        cls.source = SCRIPT.read_text()
        cls.header = HEADER.read_text()

    def _raw(self, spell_id: int) -> dict:
        return self.spells[spell_id]["raw_overrides"]

    def _description(self, spell_id: int) -> str:
        return self._raw(spell_id)["Description_Lang_enUS"]

    def _script(self, name: str) -> str:
        return self.source.split(f"class {name} ", 1)[1].split("\n};\n", 1)[0]

    def _effect(self, spell_id: int, index: int) -> dict:
        return self.spells[spell_id][f"effect{index}"]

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
            self.assertEqual(_shape_words(decl.primary), stats[:1], key)
            self.assertEqual(set(_shape_words(decl.secondary)), set(stats[1:]), key)

    @unittest.skipUnless(DOC.is_file(), "docs/ is not in this checkout")
    def test_the_doc_table(self):
        """The copied table above equals the dungeon doc's hard mode rows (names and stats, in order)."""
        text = DOC.read_text()
        section = text.split("**Hard mode: Bazil Thredd, Storm the Room**", 1)[1].split("**Script counts**", 1)[0]
        rows = {}
        for line in section.splitlines():
            cells = [c.strip() for c in line.strip().strip("|").split("|")]
            if len(cells) >= 4 and cells[3].startswith("**"):
                rows[cells[3].strip("*")] = tuple(s.strip() for s in cells[2].split(","))
        self.assertEqual(rows, {name: stats for name, _, _, _, stats in DOC_LIST.values()})

    def test_type_and_slot_follow_the_look(self):
        rows = id_blocks.spell_tables.load_live_item_template_rows()
        for key, (_, item_class, subclass, inventory_type, _) in DOC_LIST.items():
            donor = rows[self.decls[key].like]
            got = (int(donor["class"]), int(donor["subclass"]), int(donor["InventoryType"]))
            self.assertEqual(got, (item_class, subclass, inventory_type), key)

    def test_declared_multipliers_and_sockets(self):
        declared = {k: (d.budget_mult, d.extra_dps) for k, d in self.decls.items()
                    if d.budget_mult is not None or d.extra_dps is not None}
        self.assertEqual(declared, {"stockade_hm_blade_left_in_the_dark": (0.6, None)})  # HM_SOCKETED_THIN_MULT
        socketed = {k: (d.sockets, d.socket_bonus) for k, d in self.decls.items() if d.sockets}
        self.assertEqual(socketed, {
            "stockade_hm_stockade_guards_lantern": ((Socket.RED,), 2874),
            "stockade_hm_blade_left_in_the_dark": ((Socket.RED,), 2874),
        })
        for key in TRINKETS:
            self.assertIsNone(self.decls[key].sockets, key)
            self.assertIsNone(self.decls[key].socket_bonus, key)

    def test_every_shape_stat_is_on_every_tier(self):
        assert_shape_stats_on_every_tier(self, self.decls)

    # --- the effects ---------------------------------------------------------------------------------------------

    def test_ids_sit_in_their_slice(self):
        self.assertEqual(sorted(self.spells), list(DECLARED))
        self.assertEqual(sorted(int(e["id"]) for e in self.reg.spells if int(e["id"]) in SLICE), list(DECLARED))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade_items", {"spell": set(self.spells)}), [])

    def test_the_cpp_header_names_the_same_ids(self):
        named = {name: int(value) for name, value in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+)", self.header)}
        hard_mode = {k: v for k, v in named.items() if v in SLICE or v in CREATURES}
        self.assertEqual(hard_mode, {
            "SPELL_LANTERN": LANTERN, "SPELL_LANTERN_LIGHT": LIGHT, "SPELL_LANTERN_NIGHT_BLIND": NIGHT_BLIND,
            "SPELL_LANTERN_LOOK": LANTERN_LOOK, "SPELL_WHISTLE": WHISTLE, "SPELL_WHISTLE_RIOT_TAUNT": RIOT_TAUNT,
            "SPELL_BLADE": BLADE, "SPELL_BLADE_MARK": MARK, "SPELL_BLADE_STRIKE": STRIKE,
            "SPELL_WHISTLE_RIOT_STRIKE": RIOT_STRIKE,
            "NPC_WHISTLE_RIOT_GUARD": GUARD,
        })
        self.assertIn(f"kSpellsStockadeItems{{ {RESERVATION.start}, {RESERVATION.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsHardModeEffects{{ {SLICE.start}, {SLICE.stop - 1} }}", self.header)
        self.assertIn(f"kSpellsHardModeDeclared{{ {DECLARED.start}, {DECLARED.stop - 1} }}", self.header)
        self.assertIn(f"kCreaturesStockadeItems{{ {CREATURES.start}, {CREATURES.stop - 1} }}", self.header)
        self.assertEqual({i: s["name"] for i, s in self.spells.items()}, {
            LANTERN: "Stockade Guard's Lantern", LIGHT: "Lantern Light", NIGHT_BLIND: "Night Blind",
            LANTERN_LOOK: "Stockade Guard's Lantern", WHISTLE: "Riot Leader's Whistle", RIOT_TAUNT: "Riot Taunt",
            BLADE: "Blade Left in the Dark", MARK: "Left in the Dark", STRIKE: "Strike from the Shadows",
            RIOT_STRIKE: "Riot Strike",
        })

    def test_the_guard(self):
        """One creature in the reservation: the stock Stockade Guard's look, killable (G3 C), scripted."""
        declared = id_blocks.declared_ids(NPCS)
        self.assertTrue({GUARD} <= set(declared["creature"]))
        self.assertEqual(id_blocks.out_of_reservation("stormwind_stockade_items", {"creature": {GUARD}}), [])
        text = (NPCS / "hard_mode_items.py").read_text()
        self.assertEqual(re.findall(r"creature_template\((\d+), '([^']+)'", text), [(str(GUARD), "Stockade Guard")])
        self.assertIn("_STOCKADE_GUARD_DISPLAYS = (2989, 2990, 2991, 2992)", text)
        for column in ("unit_flags=0,", "DamageModifier=0.0", "RegenHealth=0,", "flags_extra=0x40", "lootid=0",
                       "ScriptName='npc_stockade_item_riot_guard'", "minlevel=60, maxlevel=60"):
            self.assertIn(column, text)
        self.assertIn("RegisterCreatureAI(npc_stockade_item_riot_guard)", self.source)
        guard = self.source.split("struct npc_stockade_item_riot_guard", 1)[1].split("\n};\n", 1)[0]
        self.assertNotIn("DamageTaken", guard)                                      # G3 C: killable
        for rule in ("SetReactState(REACT_PASSIVE)", "void EnterEvadeMode", "MoveFollow(wearer"):
            self.assertIn(rule, guard)

    def test_every_binding_is_a_registered_script(self):
        registered = set(re.findall(r"RegisterSpellScript\((\w+)\)", self.source))
        registered |= set(re.findall(r"RegisterSpellAndAuraScriptPair\((\w+),", self.source))
        bound = {(int(r["spell_id"]), r["ScriptName"]) for r in self.reg.spell_script_names
                 if int(r["spell_id"]) in DECLARED}
        self.assertEqual(bound, {
            (LANTERN, "spell_stockade_item_guards_lantern"),
            (LANTERN_LOOK, "spell_stockade_item_guards_lantern_look"),
            (WHISTLE, "spell_stockade_item_riot_leaders_whistle"),
            (BLADE, "spell_stockade_item_blade_left_in_the_dark"),
            (MARK, "spell_stockade_item_left_in_the_dark"),
        })
        self.assertTrue({name for _, name in bound} <= registered)
        self.assertTrue(all(name.startswith("spell_stockade_item_") for name in registered))
        self.assertIn("void AddSC_stockade_items()", self.source)

    def test_items_carry_their_spell(self):
        for key, (spell_id, trigger, scale) in ITEM_SPELLS.items():
            decl = self.decls[key]
            self.assertEqual(len(decl.spells), 1, key)
            item_spell = decl.spells[0]
            self.assertEqual((item_spell.spell_id, item_spell.trigger, item_spell.scale), (spell_id, trigger, scale),
                             key)
            self.assertEqual(item_spell.cooldown, -1, key)  # the spell's own cooldown

    def test_triggered_spells_have_a_range(self):
        for spell_id in (LIGHT, NIGHT_BLIND, LANTERN_LOOK, RIOT_TAUNT, MARK, STRIKE, RIOT_STRIKE):
            self.assertGreaterEqual(self.spells[spell_id]["range_yards"], 100.0, spell_id)
        for spell_id, spell in self.spells.items():
            self.assertEqual(spell["raw_overrides"]["EquippedItemClass"], -1, spell_id)
            self.assertNotIn("{pot", spell["raw_overrides"]["Description_Lang_enUS"], spell_id)

    def test_wearer_cast_payouts_ignore_line_of_sight(self):
        """The wearer casts the light, Night Blind and Riot Strike; the lantern's spot and the guard's reach are the
        sight checks, so the wearer's own line of sight never fails them (SG-R m1)."""
        for spell_id in (LIGHT, NIGHT_BLIND, RIOT_STRIKE):
            self.assertTrue(int(self._raw(spell_id).get("AttributesEx2") or 0) & IGNORE_LINE_OF_SIGHT, spell_id)

    def test_payouts_never_proc(self):
        for spell_id in (LANTERN, LIGHT, LANTERN_LOOK, WHISTLE, RIOT_TAUNT, MARK, STRIKE, RIOT_STRIKE):
            self.assertTrue(int(self._raw(spell_id)["AttributesEx3"]) & SUPPRESS_CASTER_PROCS, spell_id)

    def test_the_lantern(self):
        use = self.spells[LANTERN]
        self.assertEqual((use["cooldown_ms"], use["duration_ms"], self._raw(LANTERN)["StartRecoveryTime"],
                          self._raw(LANTERN)["StartRecoveryCategory"]), (180000, 10000, 0, 0))
        pulse = self._effect(LANTERN, 1)
        self.assertEqual((pulse["apply_aura"], pulse["amplitude"], pulse["radius_yards"]), (PERIODIC_DUMMY, 1000, 8.0))
        light = self._effect(LIGHT, 1)
        self.assertEqual((light["apply_aura"], light["base_points"] + 1, light["misc_value"]),
                         (MOD_DAMAGE_PERCENT_TAKEN, -10, 127))
        self.assertFalse(self.spells[LIGHT]["_spell"].effects[0].scale_amount)   # G5 A: 10% on every tier
        self.assertEqual(self.spells[LIGHT]["duration_ms"], 2000)
        blind = self.spells[NIGHT_BLIND]
        self.assertEqual(blind["duration_ms"], 180000)
        self.assertEqual(int(blind["attributes"]) & (AURA_IS_DEBUFF | NO_IMMUNITIES), AURA_IS_DEBUFF | NO_IMMUNITIES)
        self.assertTrue(int(self._raw(NIGHT_BLIND)["AttributesEx3"]) & ALLOW_AURA_WHILE_DEAD)
        look = self._effect(LANTERN_LOOK, 1)
        self.assertEqual((look["type"], look["apply_aura"], look["implicit_target_a"], look["implicit_target_b"],
                          look["radius_yards"]), (PERSISTENT_AREA_AURA, DUMMY_AURA, 87, 29, 8.0))
        # Night Blind is one spell for every tier: no tooltip names its id
        for spell_id in DECLARED:
            self.assertNotIn(f"${NIGHT_BLIND}", self._description(spell_id))
        self.assertIn("for 3 min", self._description(LANTERN))
        script = self._script("spell_stockade_item_guards_lantern")
        for rule in ("CanLight(unit->HasAura(SPELL_LANTERN_NIGHT_BLIND), ours)", "_memory.Remember(id)",
                     "SPELL_LANTERN_NIGHT_BLIND, true", "SPELL_LANTERN_LIGHT, true", "IsWithinLOS(",
                     "GetExactDist(&_spot) > radius", "LanternUnits(wearer)"):
            self.assertIn(rule, script)
        # a unit is remembered only after its Night Blind landed (a failed one never opens it to a second lantern)
        first = script.split("if (!ours)", 1)[1]
        self.assertLess(first.index("SPELL_LANTERN_NIGHT_BLIND, true"),
                        first.index("HasAura(SPELL_LANTERN_NIGHT_BLIND, wearer->GetGUID())"))
        self.assertLess(first.index("HasAura(SPELL_LANTERN_NIGHT_BLIND, wearer->GetGUID())"),
                        first.index("_memory.Remember(id)"))
        # the look's ground aura admits nobody (no empty icon on lit allies)
        self.assertIn("return false;", self._script("spell_stockade_item_guards_lantern_look"))
        units = self.source.split("std::vector<Unit*> LanternUnits(", 1)[1].split("\n    }\n", 1)[0]
        self.assertIn("GetPet()", units)
        self.assertIn("GetFirstMember()", units)

    def test_the_whistle(self):
        use = self.spells[WHISTLE]
        self.assertEqual((use["cooldown_ms"], use["duration_ms"], self._raw(WHISTLE)["StartRecoveryTime"]),
                         (180000, 15000, 0))
        self.assertFalse(int(use.get("attributes") or 0) & PASSIVE)  # a visible positive aura: the bots press it
        pulse, count, health = self._effect(WHISTLE, 1), self._effect(WHISTLE, 2), self._effect(WHISTLE, 3)
        self.assertEqual((pulse["apply_aura"], pulse["amplitude"]), (PERIODIC_DUMMY, 1000))
        self.assertEqual((count["apply_aura"], count["base_points"] + 1), (DUMMY_AURA, 2))
        self.assertEqual((health["apply_aura"], health["base_points"] + 1), (DUMMY_AURA, 50))   # G3 C, % of wearer's
        # G3 B: the guards' real damage is the wearer's Riot Strike (potency, melee class, no dodge, parry or block)
        blow = self.spells[RIOT_STRIKE]
        declared = blow["_spell"].effects[0]
        self.assertEqual((self._effect(RIOT_STRIKE, 1)["type"], declared.ap_potency, declared.sp_potency),
                         (SCHOOL_DAMAGE, 40.0, 0))
        self.assertEqual(int(self._raw(RIOT_STRIKE)["DefenseType"]), 2)
        self.assertTrue(int(blow["attributes"]) & NO_ACTIVE_DEFENSE)
        self.assertIn("$s3% of your maximum health", self._description(WHISTLE))
        taunt1, taunt2 = self._effect(RIOT_TAUNT, 1), self._effect(RIOT_TAUNT, 2)
        self.assertEqual((taunt1["type"], taunt2["apply_aura"]), (ATTACK_ME, MOD_TAUNT))
        self.assertEqual(self.spells[RIOT_TAUNT]["duration_ms"], 2000)
        self.assertFalse(any(e and e.get("_potency") for e in (taunt1, taunt2)))    # no damage
        check = self._script("spell_stockade_item_riot_leaders_whistle")
        self.assertIn("SPELL_FAILED_NO_VALID_TARGETS", check)                       # G11 A
        self.assertIn("AnyHoldable(GuardCandidates(wearer))", check)
        aura = self._script("spell_stockade_item_riot_leaders_whistle_aura")
        for rule in ("AssignHolds(_holds, GuardCandidates(wearer, _guards), active)", "SPELL_WHISTLE_RIOT_TAUNT",
                     "SetFaction(", "GuardHealth(wearer->GetMaxHealth()", "SetCreateHealth(health)",
                     "SetStatFlatModifier(UNIT_MOD_HEALTH, BASE_VALUE", "GetFirstCollisionPosition(",
                     "RiotStrikeThisTick(",
                     "TierSpell(GetSpellInfo(), SPELL_WHISTLE_RIOT_STRIKE)", "IsWithinMeleeRange(enemy)",
                     "TEMPSUMMON_TIMED_DESPAWN", "guard->DespawnOrUnsummon()"):
            self.assertIn(rule, aura)
        self.assertIn("guard->DespawnOrUnsummon()", aura.split("void HandleRemove", 1)[1].split("void Hold", 1)[0])
        # a dead or missing guard is inactive: it holds nothing (SG-R M1)
        hold = aura.split("void Hold(", 1)[1]
        self.assertLess(hold.index("guard->IsAlive()"), hold.index("AssignHolds("))
        picker = self.source.split("std::vector<GuardCandidate> GuardCandidates(", 1)[1].split("\n    }\n", 1)[0]
        self.assertIn("IsHoldable(HoldSignsOf(wearer, unit, ownGuards))", picker)
        signs = self.source.split("HoldSigns HoldSignsOf(", 1)[1].split("\n    }\n", 1)[0]
        for rule in ("IsCreature()", "IsInCombatWith(wearer)", "IsValidAttackTarget(unit)",
                     "IsBoss(BossSignsOf(unit))", "HasBreakableByDamageCrowdControlAura(wearer)",
                     "IsControlledByPlayer()", "UNIT_FLAG_IMMUNE_TO_NPC", "CanHaveThreatList()",
                     "IsImmunedToSpellEffect(taunt, EFFECT_0)", "IsImmunedToSpellEffect(taunt, EFFECT_1)",
                     "HeldByAnotherWhistle(unit, ownGuards)"):
            self.assertIn(rule, signs)
        signs = self.source.split("BossSigns BossSignsOf(", 1)[1].split("\n    }\n", 1)[0]
        for sign in ("isWorldBoss()", "IsDungeonBoss()", "CREATURE_FLAG_EXTRA_INSTANCE_BIND",
                     "dynamic_cast<BossAI const*>"):
            self.assertIn(sign, signs)

    def test_the_blade(self):
        aura = self.spells[BLADE]
        self.assertTrue(int(aura["attributes"]) & PASSIVE)
        mark = self.spells[MARK]
        self.assertEqual(mark["duration_ms"], 2000)
        self.assertTrue(int(mark["attributes"]) & AURA_IS_DEBUFF)
        strike = self._effect(STRIKE, 1)
        self.assertEqual(strike["type"], SCHOOL_DAMAGE)
        declared = self.spells[STRIKE]["_spell"].effects[0]
        self.assertEqual((declared.ap_potency, declared.sp_potency), (120.0, 0))
        self.assertEqual(int(self.spells[STRIKE]["school"]), int(School.NORMAL))
        self.assertEqual(int(self._raw(STRIKE)["DefenseType"]), 2)                  # melee class (G12 A)
        self.assertTrue(int(self.spells[STRIKE]["attributes"]) & NO_ACTIVE_DEFENSE)  # no dodge, parry or block
        script = self._script("spell_stockade_item_blade_left_in_the_dark")
        for rule in ("FirstRollOfCast(_rolled, eventInfo.GetProcSpell())", "PayoutReaches(StateOf(wearer, victim))",
                     "!HasAnyTier(victim, SPELL_BLADE_MARK)", "TierSpell(GetSpellInfo(), SPELL_BLADE_MARK)"):
            self.assertIn(rule, script)
        remove = self._script("spell_stockade_item_left_in_the_dark")
        self.assertIn("MarkStrikes(EndOf(GetTargetApplication()->GetRemoveMode())", remove)
        self.assertIn("m_Events.AddEventAtOffset(", remove)                        # never inside the removal
        self.assertIn("TierSpell(GetSpellInfo(), SPELL_BLADE_STRIKE)", remove)

    def test_proc_rows(self):
        self.assertEqual(set(self.procs), {BLADE})
        row = self.procs[BLADE]
        self.assertEqual((row["ProcFlags"], row["SpellTypeMask"], row["SpellPhaseMask"], row["HitMask"],
                          row["Chance"], row["Cooldown"], row["AttributesMask"], row["ProcsPerMinute"]),
                         (0x14, 0x1, 0x2, 0x3, 15.0, 10000, 0, 0.0))
        self.assertEqual((self._raw(BLADE)["ProcTypeMask"], self._raw(BLADE)["ProcChance"]), (0x14, 15))

    def test_scaled_tiers(self):
        """The Blade's family (aura, mark, strike) and the Whistle's (aura, Riot Strike; G3 B + C) are copied per
        tier; the strikes grow on the hard mode ladder's primary ratios (1.0545 / 1.1091 / 1.2545, dbc-tools.md IV10),
        the mark's 2 sec, the guard count and the health percent stay."""
        from lib import item_spell_copies  # noqa: PLC0415

        spells = [{**entry, "_source_class": item_spell_copies.SOURCE_CLASS} for entry in self.reg.spells]
        index = item_spell_copies.SpellIndex.build({"spells": spells, "linked_spells": self.reg.linked_spells})
        self.assertEqual(sorted(index.family(BLADE)), [BLADE, MARK, STRIKE])
        self.assertEqual(sorted(index.family(WHISTLE)), [WHISTLE, RIOT_STRIKE])
        self.assertEqual(index.family(LANTERN), [LANTERN, LIGHT])   # declared, but the Lantern is not scaled
        remap = {BLADE: 1, MARK: 2, STRIKE: 3, WHISTLE: 4, RIOT_STRIKE: 5}
        for ratio in (1.0545, 1.1091, 1.2545):
            copies = item_spell_copies.build_copies(index, index.family(BLADE), remap, ratio, "test")
            copies.update(item_spell_copies.build_copies(index, index.family(WHISTLE), remap, ratio, "test"))
            self.assertAlmostEqual(copies[STRIKE].effects[0].ap_potency, 120.0 * ratio)
            self.assertEqual(copies[MARK].duration_ms, 2000)
            self.assertAlmostEqual(copies[RIOT_STRIKE].effects[0].ap_potency, 40.0 * ratio)
            self.assertEqual([e.base_points + 1 for e in copies[WHISTLE].effects if e][1:], [2, 50])


if __name__ == "__main__":
    unittest.main()
