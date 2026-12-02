"""
Uldaman build WP-D2, the Lost Dwarves: source/npcs/uldaman/lost_dwarves.py (the three bindings with s7 #12 A's faction
and Baelog's start gossip, the spells 214780-214802), data/sql/updates/pending_db_world/rev_lost_dwarves_uldaman.sql
(their texts, the gossip menu, its option and npc_text), and the C++ they must agree with (modules/mod-dungeon-bosses
src/Uldaman/LostDwarvesLogic.h and boss_lost_dwarves_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's drill tag table and the Guard's numbers are diffed
against MechanicDrill.h (LESSONS A.3 #4, WP-G1's shared-file request 3); without it that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_uldaman_dwarves.py
"""

from __future__ import annotations

import ast
import os
import re
import sys
import unittest
from pathlib import Path
from types import SimpleNamespace

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib import test_uldaman_npcs as skeleton  # noqa: E402
from source.npcs.uldaman import _visuals as visuals  # noqa: E402

MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Uldaman"
LOGIC = MDB / "LostDwarvesLogic.h"
SCRIPT = MDB / "boss_lost_dwarves_rework.cpp"
HEADER = MDB / "UldamanRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lost_dwarves_uldaman.sql"
DT_FILE = TOOL_ROOT / "source" / "npcs" / "uldaman" / "lost_dwarves.py"


def _dt_constants() -> SimpleNamespace:
    """lost_dwarves.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


ld = _dt_constants()

FIRST = 214780
SLICE = range(214780, 214820)
NAMES = ("SPELL_SWITCH_VIKING", "SPELL_STRIKE_HEROIC", "SPELL_SHIELD_SLAM_HEROIC", "SPELL_ARROW_VOLLEY_HIT",
         "SPELL_ARROW_VOLLEY_LOOK", "SPELL_HEADBUTT_LAPS_HIT", "SPELL_HEADBUTT_CHARGE_LOOK",
         "SPELL_HEADBUTT_IMPACT_LOOK", "SPELL_OLAFS_GUARD", "SPELL_GUARD_RAISE_LOOK", "SPELL_SHIELD_BASH",
         "SPELL_SHIELDED_OFF", "SPELL_CALL_SHIELD_BOUNCE", "SPELL_CALL_OVER_THE_TOP", "SPELL_CALL_PIN_AND_CHARGE",
         "SPELL_DAZED", "SPELL_SHIELD_BOUNCE_HIT", "SPELL_SHIELD_BOUNCE_LOOK", "SPELL_OVER_THE_TOP_HIT",
         "SPELL_OVER_THE_TOP_LOOK", "SPELL_PIN", "SPELL_PIN_HIT", "SPELL_CHARGE_HIT")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
RESOLVE_HITS = ("SPELL_ARROW_VOLLEY_HIT", "SPELL_HEADBUTT_LAPS_HIT", "SPELL_SHIELD_BOUNCE_HIT",
                "SPELL_OVER_THE_TOP_HIT", "SPELL_CHARGE_HIT")
SCRIPT_HITS = ("SPELL_STRIKE_HEROIC", "SPELL_SHIELD_SLAM_HEROIC", "SPELL_SHIELD_BASH", "SPELL_PIN_HIT")
CALLS = ("SPELL_CALL_SHIELD_BOUNCE", "SPELL_CALL_OVER_THE_TOP", "SPELL_CALL_PIN_AND_CHARGE")
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_DUMMY, AURA_MOD_STUN, AURA_MOD_ROOT, AURA_MOD_DAMAGE_PERCENT_TAKEN = 4, 12, 26, 87
SCHOOL_PHYSICAL, SCHOOL_ARCANE = 1, 64
BAELOG, ERIC, OLAF = 6906, 6907, 6908
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
# V / s3.10 "never wired".
WRONG_VISUALS = {5600, 13341, 10658, 13125, 13035, 13069, 13128, 6944, 12851, 861, 9248, 10942, 1506, 11147}


class LostDwarvesTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = skeleton._load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.new_creatures = [int(e["entry"]) for e in reg.creature_templates
                             if 301205 <= int(e["entry"]) <= 301299]
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.header = HEADER.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("// Pure rules")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*(?:=\s*|\{{)([^;}}]+?)\s*(?:;|\}};)", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- the spells ---------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_d2_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsLostDwarves{ 214780, 214819 }", self.header)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)

    def test_the_registry_hits_are_physical_resolve_copies(self):
        for name in RESOLVE_HITS:
            spell = self.spells[IDS[name]]
            with self.subTest(spell=name):
                self.assertEqual(spell["school"], SCHOOL_PHYSICAL)     # SP: every Lost Dwarves hit is Physical
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertIn((IDS[name], "spell_boss_mechanics_resolve"), self.scripts)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertIn(f".Spell({name})", self.script)
        # rule 17: every registry hit carries the tank row too
        self.assertEqual(self.script.count(".TankDamage("), len(RESOLVE_HITS))

    def test_the_script_hits_take_the_scripts_number(self):
        for name in SCRIPT_HITS:
            spell = self.spells[IDS[name]]
            with self.subTest(spell=name):
                self.assertEqual(spell["school"], SCHOOL_PHYSICAL)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(int(spell["effect1"].get("base_points", 0)), 0)
                self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertNotIn((IDS[name], "spell_boss_mechanics_resolve"), self.scripts)
                self.assertRegex(self.script, rf"{name}, CastSpellExtraArgs\((true)?\)\.AddSpellBP0\(")
        # rule 2 / 17: the number is a percent of the reference row through RefFlatOn (the tank row on the tank)
        self.assertEqual(self.script.count("DungeonKit::RefFlatOn(me, "), len(SCRIPT_HITS))
        slam = self.spells[IDS["SPELL_SHIELD_SLAM_HEROIC"]]
        self.assertEqual(slam["effect2"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(slam["duration_ms"], ld.SHIELD_SLAM_STUN_MS)
        # normal casts the stock kit (rule 16: never edited)
        for stock in ("SPELL_STOCK_STRIKE = 14516", "SPELL_STOCK_SHIELD_SLAM = 8242",
                      "SPELL_STOCK_RUSHING_CHARGE = 6268"):
            self.assertIn(stock, self.logic)

    def test_only_the_play_calls_can_be_kicked(self):
        # s7 #9 A: the three calls are the kicks and the only Arcane spells; nothing else has a cast time.
        calls = {IDS[n] for n in CALLS}
        for spell_id, spell in self.spells.items():
            raw = spell["raw_overrides"]
            with self.subTest(spell=spell_id):
                if spell_id in calls:
                    self.assertEqual((raw["InterruptFlags"], raw["PreventionType"]), (15, 1))
                    self.assertEqual(spell["school"], SCHOOL_ARCANE)
                    self.assertEqual(spell["cast_time_ms"], ld.CALL_CAST_MS)
                else:
                    self.assertEqual(int(raw.get("InterruptFlags", 0)), 0)
                    self.assertEqual(spell["cast_time_ms"], 0)
                    self.assertNotEqual(spell["school"], SCHOOL_ARCANE)
        self.assertEqual(self._tune("kCallCastMs"), str(ld.CALL_CAST_MS))
        self.assertIn("caller->CastSpell(caller, spell, false)", self.script)
        self.assertEqual(self.script.count("d.interrupts.emplace_back("), 1)    # one per play, heroic only
        self.assertIn("if (_heroic)\n            for (Dwarf active : kRotation)", self.script)

    def test_their_own_auras_are_dummy_or_damage_taken(self):
        # rule 8: nothing their stun immunity would refuse.
        for name, taken in (("SPELL_SWITCH_VIKING", 0), ("SPELL_OLAFS_GUARD", 0), ("SPELL_DAZED", ld.DAZED_TAKEN_PCT)):
            spell = self.spells[IDS[name]]
            with self.subTest(spell=name):
                self.assertEqual(spell["dispel"], 0)
                self.assertEqual(spell["effect1"]["type"], EFFECT_APPLY_AURA)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN if taken else AURA_DUMMY)
                self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(self.spells[IDS["SPELL_DAZED"]]["duration_ms"], ld.DAZED_MS)
        self.assertEqual(self._tune("kDazedMs"), str(ld.DAZED_MS))
        self.assertEqual(self._tune("kDazedTakenPct"), str(ld.DAZED_TAKEN_PCT))

    def test_the_players_debuffs_cannot_be_dispelled(self):
        # rule 27, kick and dispel table: the Pin is Physical, not dispellable; the Guard's tell neither.
        pin = self.spells[IDS["SPELL_PIN"]]
        self.assertEqual(pin["effect1"]["apply_aura"], AURA_MOD_ROOT)
        self.assertEqual((pin["dispel"], pin["mechanic"]), (0, 0))
        self.assertTrue(pin["attributes"] & NO_IMMUNITIES)
        self.assertEqual(pin["duration_ms"], ld.PIN_MS)
        self.assertEqual(self._tune("kPinMs"), str(ld.PIN_MS))
        off = self.spells[IDS["SPELL_SHIELDED_OFF"]]
        self.assertEqual((off["dispel"], off["effect1"]["apply_aura"]), (0, AURA_DUMMY))
        self.assertEqual(off["duration_ms"], ld.SHIELDED_OFF_MS)
        self.assertEqual(self._tune("kShieldedOffMs"), str(ld.SHIELDED_OFF_MS))
        # every player aura goes at every end (rule 6)
        self.assertIn("{ uint32(SPELL_PIN), uint32(SPELL_SHIELDED_OFF) }", self.script)

    def test_the_header_numbers_are_the_specs(self):
        self.assertEqual(self._tune("kSwapEveryMs"), "20000,15000")
        self.assertEqual(self._tune("kVolleyPct"), "35.f,45.f")
        self.assertEqual(self._tune("kLapsPct"), "30.f,45.f")
        self.assertEqual(self._tune("kGuardBashPct"), "15.f,25.f")
        self.assertEqual(self._tune("kBouncePct"), "45.f")
        self.assertEqual(self._tune("kOverTopPct"), "60.f")
        self.assertEqual(self._tune("kPinHitPct"), "30.f")
        self.assertEqual(self._tune("kChargePct"), "45.f")
        self.assertEqual(self._tune("kHeroicTankHitPct"), "10.f")
        self.assertEqual(self._tune("kGuardCutPct"), "75")
        self.assertEqual(self._tune("kPlayFirstMs"), "12000")
        self.assertEqual(self._tune("kPlayEveryMs"), "25000")

    def test_the_looks_are_the_approved_picks(self):
        for name, visual in (("SPELL_ARROW_VOLLEY_LOOK", visuals.LD_VOLLEY),
                             ("SPELL_OVER_THE_TOP_LOOK", visuals.LD_VOLLEY),
                             ("SPELL_HEADBUTT_CHARGE_LOOK", visuals.LD_CHARGE),
                             ("SPELL_HEADBUTT_IMPACT_LOOK", visuals.LD_IMPACT),
                             ("SPELL_PIN_HIT", visuals.LD_IMPACT),
                             ("SPELL_OLAFS_GUARD", visuals.LD_SHIELD_GUARD),
                             ("SPELL_GUARD_RAISE_LOOK", visuals.LD_SHIELD_START),
                             ("SPELL_SHIELD_BASH", visuals.LD_BASH),
                             ("SPELL_SHIELD_BOUNCE_LOOK", visuals.LD_BOUNCE),
                             ("SPELL_PIN", visuals.LD_PIN),
                             ("SPELL_DAZED", visuals.LD_DAZED)):
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells}
        self.assertFalse(wired & WRONG_VISUALS)
        # the lasting shield is the State (8024), the one-shot (345) only at a turn (V)
        self.assertNotEqual(visuals.LD_SHIELD_GUARD, visuals.LD_SHIELD_START)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_bindings_and_the_faction(self):
        for entry, script in ((BAELOG, "boss_baelog_rework"), (ERIC, "boss_eric_rework"), (OLAF, "boss_olaf_rework")):
            row = self.edits[entry]
            with self.subTest(entry=entry):
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(float(row["HealthModifier"]), ld.HEALTH_MODIFIER)
                self.assertEqual(int(row["faction"]), ld.FACTION_IDLE)      # s7 #12 A: friendly to both
                self.assertNotIn("DamageModifier", row)     # the stock 2.4 (s3.6)
                self.assertIn(f"RegisterDungeonReworkCreatureAI({script}, UldamanRework::kInstanceScriptName);",
                              self.script)
        baelog = self.edits[BAELOG]
        self.assertEqual((int(baelog["npcflag"]), int(baelog["gossip_menu_id"])), (ld.NPCFLAG_BAELOG, ld.GOSSIP_MENU))
        for entry in (ERIC, OLAF):
            self.assertNotIn("npcflag", self.edits[entry])  # the stock 2 (the heroic copy must match it)
        self.assertIn(f"float constexpr kLostDwarves = {ld.HEALTH_MODIFIER}f;", self.header)
        self.assertIn(f"kFactionIdle = {ld.FACTION_IDLE};", self.logic)
        self.assertIn(f"kGossipMenuStart = {ld.GOSSIP_MENU};", self.logic)
        self.assertIn(f"kNpcTextStart = {ld.NPC_TEXT};", self.logic)
        self.assertIn("kFactionFight = 14;", self.logic)
        # the Guard's own invisible stalker from the shared spares 301205-301209 (F-1 queue: not D1's 301211)
        self.assertEqual(ld.GUARD_STALKER, 301205)
        self.assertIn(f"uint32 constexpr kGuardStalkerEntry = {ld.GUARD_STALKER};", self.script)
        self.assertNotIn("NPC_WILD_SPARK", self.script)
        self.assertEqual(DT_FILE.read_text(encoding="utf-8").count("creature_template("), 1)
        helper = self.creatures[ld.GUARD_STALKER]
        self.assertEqual(helper["name"], "Olaf's Guard Stalker")
        self.assertEqual(helper.get("ScriptName", ""), "")
        self.assertEqual(int(helper["unit_flags"]), 0x2 | 0x02000000)
        self.assertEqual(int(helper["flags_extra"]), 0x40)
        self.assertEqual(int(self.models[ld.GUARD_STALKER]["CreatureDisplayID"]), 11686)   # the stalker skin
        self.assertEqual(id_blocks.out_of_reservation("uldaman", {"creature": [ld.GUARD_STALKER]}), [])
        self.assertIn(ld.GUARD_STALKER, self.new_creatures)

    # --- the texts and the gossip -------------------------------------------------------------------------------------

    def test_the_texts(self):
        rows = re.findall(r"\((690[678]), (\d), 0, '((?:[^']|'')*)', (\d+),", self.sql)
        by_unit = {}
        for unit, group, text, kind in rows:
            by_unit.setdefault(int(unit), []).append((int(group), text, int(kind)))
        self.assertEqual([g for g, _t, _k in by_unit[OLAF]], [0, 1, 2, 3])
        self.assertEqual([g for g, _t, _k in by_unit[BAELOG]], [0, 1, 2, 3])
        self.assertEqual([g for g, _t, _k in by_unit[ERIC]], [0, 1, 2])
        for unit, lines in by_unit.items():
            for group, text, kind in lines:
                self.assertEqual(kind, 41 if text == "%s is dazed!" else 14, (unit, group))
        texts = {(u, g): t for u, lines in by_unit.items() for g, t, _k in lines}
        self.assertEqual(texts[(OLAF, 0)], "We found it first! Get your own!")
        self.assertEqual(texts[(OLAF, 1)], "Your turn, Baelog!")
        self.assertEqual(texts[(BAELOG, 0)], "Your turn, Eric!")
        self.assertEqual(texts[(ERIC, 0)], "Your turn, Olaf!")
        self.assertEqual(texts[(ERIC, 1)], "Pin ''im, Baelog! I''m going in!")
        self.assertEqual(texts[(BAELOG, 3)], "Lost... again...")
        for name, group in (("SAY_OLAF_AGGRO", 0), ("SAY_OLAF_SWAP", 1), ("SAY_OLAF_CALL", 2), ("EMOTE_OLAF_DAZED", 3),
                            ("SAY_BAELOG_SWAP", 0), ("SAY_BAELOG_CALL", 1), ("EMOTE_BAELOG_DAZED", 2),
                            ("SAY_BAELOG_DEATH", 3), ("SAY_ERIC_SWAP", 0), ("SAY_ERIC_CALL", 1),
                            ("EMOTE_ERIC_DAZED", 2)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},", name)

    def test_the_start_gossip(self):
        self.assertIn(f"DELETE FROM `gossip_menu` WHERE `MenuID` = {ld.GOSSIP_MENU};", self.sql)
        self.assertIn(f"({ld.GOSSIP_MENU}, {ld.NPC_TEXT});", self.sql)
        self.assertIn(f"DELETE FROM `npc_text` WHERE `ID` = {ld.NPC_TEXT};", self.sql)
        self.assertIn(f"({ld.GOSSIP_MENU}, 0, 0, 'We came for that Medallion.', 0, 1, 1, 0, 0, 0, 0, '', 0, 0);",
                      self.sql)
        self.assertIn("kGossipOptionStart = 0;", self.logic)
        self.assertIn("menuId != kGossipMenuStart || gossipListId != kGossipOptionStart", self.script)
        # every INSERT has its DELETE (the SQL lint)
        for table in ("creature_text", "npc_text", "gossip_menu", "gossip_menu_option"):
            self.assertIn(f"DELETE FROM `{table}`", self.sql)

    # --- the drill ----------------------------------------------------------------------------------------------------

    def test_the_drill_tags_and_guard_match_bm(self):
        bm_src = os.environ.get("BM_SRC")
        drill = Path(bm_src) / "MechanicDrill.h" if bm_src else None
        if not drill or not drill.is_file():
            self.skipTest("BM_SRC is not set to mod-boss-mechanics' src")
        text = drill.read_text(encoding="utf-8")
        bm = dict((name, int(value)) for name, value in re.findall(r"constexpr std::uint32_t (kUlTag\w+) = (\d+);",
                                                                   text))
        table = re.findall(r"\{ (TAG_\w+), \"(kUlTag\w+)\" \}", self.logic)
        self.assertEqual(len(table), 9)
        for tag_name, drill_name in table:
            value = int(re.search(rf"\b{tag_name}\s*=\s*(\d+),", self.logic).group(1))
            self.assertEqual(bm.get(drill_name), value, drill_name)
        # WP-G1 request 3: the Guard's numbers and the swap mirror the drill's
        floats = dict(re.findall(r"constexpr float (kUl\w+) = (-?[\d.]+)f;", text))
        ints = dict(re.findall(r"constexpr std::uint32_t (kUl\w+) = (\d+);", text))
        self.assertEqual(float(floats["kUlGuardDeg"]), float(self._tune("kGuardDeg").rstrip("f").rstrip(".")))
        self.assertEqual(float(floats["kUlGuardYd"]), float(self._tune("kGuardYd").rstrip("f").rstrip(".")))
        self.assertEqual(ints["kUlGuardTurnEveryMs"], self._tune("kGuardTurnEveryMs"))
        self.assertEqual(ints["kUlGuardTurnMs"], self._tune("kGuardTurnMs"))
        self.assertEqual(ints["kUlGuardPulseMs"], self._tune("kGuardPulseMs"))
        self.assertEqual(ints["kUlSwapMs"], self._tune("kSwapEveryMs").split(",")[1])
        self.assertEqual(float(floats["kUlVolleyYd"]), float(self._tune("kVolleyYd").rstrip("f").rstrip(".")))
        self.assertEqual(float(floats["kUlBounceYd"]), float(self._tune("kBounceYd").rstrip("f").rstrip(".")))
        self.assertEqual(float(floats["kUlShadowYd"]), float(self._tune("kShadowYd").rstrip("f").rstrip(".")))
        self.assertEqual(float(floats["kUlShadowBehindYd"]),
                         float(self._tune("kShadowBehindYd").rstrip("f").rstrip(".")))


if __name__ == "__main__":
    unittest.main()
