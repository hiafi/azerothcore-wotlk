"""
T1 world bosses build WP-W2, Lord Kazzak: source/npcs/world_bosses_t1/lord_kazzak.py (his columns, the shades 301315 and
301316, the infernal 301317, the rift stalker 301318 and the spells 215290-215319), the W2 rev (his SmartAI, AIName,
the creature_immunities row and his texts), and the C++ they must agree with (modules/mod-dungeon-bosses
src/WorldBosses/KazzakLogic.h and boss_lord_kazzak_rework.cpp).

With BM_SRC set to mod-boss-mechanics' src, the Logic header's tags are diffed against WorldBossesDrillTags.h (LESSONS
U10); without it that test is skipped.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_world_bosses_t1_kazzak.py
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
from lib.dsl import registry  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "world_bosses_t1"
DT_FILE = PACKAGE / "lord_kazzak.py"
VISUALS_FILE = PACKAGE / "_visuals.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WorldBosses"
LOGIC = MDB / "KazzakLogic.h"
SCRIPT = MDB / "boss_lord_kazzak_rework.cpp"
CONTRACT = MDB / "WorldBossesRework.h"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_1796255881190112979.sql"

FIRST = 215290
SLICE = range(215290, 215370)
NAMES = ("SPELL_SUPREME_MODE", "SPELL_CLOCK_VOLLEY", "SPELL_SHADOW_BOLT_VOLLEY", "SPELL_TWISTED_REFLECTION",
         "SPELL_TWISTED_HEAL", "SPELL_MARK_OF_KAZZAK", "SPELL_MARK_BURST", "SPELL_BRAND", "SPELL_BRAND_BURST",
         "SPELL_LEGIONS_SCAR", "SPELL_FRENZY", "SPELL_FRENZY_VOLLEY", "SPELL_VOID_BOLT", "SPELL_VOIDBOUND",
         "SPELL_THUNDERCLAP", "SPELL_SOUL_HARVEST", "SPELL_CAPTURE_SOUL", "SPELL_DEATH_SOUL", "SPELL_FEL_RIFT",
         "SPELL_INFERNO", "SPELL_INFERNAL_LANDING", "SPELL_IMMOLATION", "SPELL_IMMOLATION_ZONE",
         "SPELL_SIPHONED_SOUL_MARK", "SPELL_SIPHONED_SOUL", "SPELL_MARK_CARRIER_BURST", "SPELL_IMMOLATION_BURN",
         "SPELL_FEL_RIFT_GROUND", "SPELL_SOUL_STREAK", "SPELL_SOUL_RELEASE")
IDS = dict(zip(NAMES, range(FIRST, FIRST + len(NAMES))))
LORD_KAZZAK = 12397
UNITS = {"NPC_HARVESTED_SOUL": 301315, "NPC_DEATH_SHADE": 301316, "NPC_KAZZAK_INFERNAL": 301317,
         "NPC_FEL_RIFT": 301318}
# Doom Lord Kazzak 18728's set and his own stock rows: never declared (s7 #7 A, rule 15).
STOCK = {31779, 36706, 32963, 32964, 21063, 21064, 21066, 21056, 21058, 21053, 21054, 30354}
# VR / s3.10 "never wired": Immolation 19483 (SV 0) and the Manastorm ground as a registry look.
WRONG_VISUALS = {0, 10386}

EFFECT_SCHOOL_DAMAGE, EFFECT_HEAL, EFFECT_APPLY_AURA = 2, 10, 6
AURA_DUMMY, AURA_PERIODIC_MANA_LEECH, AURA_MOD_DAMAGE_PERCENT_DONE = 4, 64, 79
AURA_MOD_DAMAGE_PERCENT_TAKEN, AURA_MOD_MELEE_HASTE = 87, 138
SCHOOL_SHADOW, SCHOOL_FIRE, SCHOOL_NATURE = 32, 4, 8
IGNORE_CASTER_MODIFIERS = 0x20000000
NO_IMMUNITIES = 0x20000000
NO_REFLECTION = 0x80
NO_REDIRECTION = 0x8
GRIP_BIT = 1 << 6
STOCK_KAZZAK_MECHANICS = 1301708470     # creature_immunities -346 (SELECT 2026-12-02)


def _dt_constants() -> SimpleNamespace:
    """lord_kazzak.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


def _visuals() -> SimpleNamespace:
    tree = ast.parse(VISUALS_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    # the aliases of other names (KZ_SIPHONED = SV_SIPHONED_SOUL ...)
    for node in tree.body:
        if isinstance(node, ast.Assign) and isinstance(node.value, ast.Name) and node.value.id in values:
            values[node.targets[0].id] = values[node.value.id]
    return SimpleNamespace(**values)


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
        shapeshift_index={}, existing_creature_rows=t._AnyRows(),
        creature_columns=t.spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=t.spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=t.spell_tables.dsl_live_data(
            {}, t.spell_tables.load_live_item_template_rows,
            lambda: t.state.load_existing_rows(t.dbcfmt.SKILLLINEABILITY),
            lambda: t.state.load_stock_rows(t.dbcfmt.CHRCLASSES),
            lambda: t.state.load_stock_rows(t.dbcfmt.SKILLLINEABILITY),
        ),
    )


def _shown(effect: dict) -> int:
    """The effect's shown value (EffectBasePoints + 1 for DieSides 1, the kit's EffectShownValue)."""
    die = int(effect.get("die_sides", 1))
    return int(effect["base_points"]) + (1 if die >= 1 else (-1 if die <= -1 else 0))


kz = _dt_constants()
vis = _visuals()


class KazzakTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spell_ids = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.procs = {int(e["SpellId"]): e for e in reg.spell_procs if int(e["SpellId"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.sql = SQL.read_text(encoding="utf-8")
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.contract = CONTRACT.read_text(encoding="utf-8")
        cls.tune = cls.logic[cls.logic.index("namespace Tune"):cls.logic.index("struct DoomClock")]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.tune)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ------------------------------------------------------------------------------------------------------

    def test_the_spells_sit_in_the_w2_slice(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + len(NAMES))))
        self.assertEqual(id_blocks.out_of_reservation("world_bosses_t1", {"spell": list(self.spells)}), [])
        self.assertIn("kSpellsKazzak{ 215290, 215369 }", self.contract)
        self.assertRegex(self.logic, rf"kSpellCount = {len(NAMES)};")
        # no stock row of his or of Doom Lord Kazzak's is declared (copies only)
        self.assertFalse(STOCK & self.all_spell_ids)

    def test_the_cpp_names_the_same_ids(self):
        for offset, name in enumerate(NAMES):
            self.assertRegex(self.logic, rf"{name}\s*=\s*kSpellSlice\.first \+ {offset},", name)
        for name, entry in UNITS.items():
            self.assertRegex(self.logic, rf"{name}\s*=\s*{entry},", name)
            self.assertIn(entry, self.creatures)
        self.assertEqual((kz.HARVESTED_SOUL, kz.DEATH_SHADE, kz.KAZZAK_INFERNAL, kz.FEL_RIFT),
                         tuple(UNITS.values()))
        self.assertEqual(id_blocks.out_of_reservation("world_bosses_t1", {"creature": list(UNITS.values())}), [])

    def test_the_tags_are_the_drills(self):
        tags = dict(re.findall(r"^\s+(TAG_\w+)\s*=\s*(\d+),", self.logic, re.M))
        self.assertEqual({k: int(v) for k, v in tags.items()},
                         {"TAG_MARK_OF_KAZZAK": 50, "TAG_BRAND": 51, "TAG_FEL_RIFT": 52, "TAG_IMMOLATION": 53})
        bm = os.environ.get("BM_SRC")
        header = Path(bm) / "WorldBossesDrillTags.h" if bm else None
        if not header or not header.is_file():
            self.skipTest("BM_SRC not set (mod-boss-mechanics src with WorldBossesDrillTags.h)")
        drill = dict(re.findall(r"constexpr std::uint32_t (kWbTag\w+) = (\d+);", header.read_text()))
        self.assertEqual(int(drill["kWbTagMarkOfKazzak"]), 50)
        self.assertEqual(int(drill["kWbTagBrand"]), 51)
        self.assertEqual(int(drill["kWbTagFelRift"]), 52)
        self.assertEqual(int(drill["kWbTagImmolation"]), 53)

    # --- the hits ---------------------------------------------------------------------------------------------------

    def test_every_percent_hit_matches_the_header(self):
        refflat = {"SPELL_CLOCK_VOLLEY": ("kClockVolleyPct", "30.f"),
                   "SPELL_SHADOW_BOLT_VOLLEY": ("kVolleyPct", "15.f"),
                   "SPELL_MARK_CARRIER_BURST": ("kMarkCarrierPct", "25.f"),
                   "SPELL_VOID_BOLT": ("kVoidBoltTankPct", "60.f"), "SPELL_THUNDERCLAP": ("kThunderclapPct", "15.f"),
                   "SPELL_IMMOLATION_BURN": ("kImmolationPct", "10.f")}
        for name, (tune, value) in refflat.items():
            with self.subTest(spell=name):
                spell = self.spells[IDS[name]]
                self.assertEqual(self._tune(tune), value)
                self.assertEqual(_shown(spell["effect1"]), int(float(value[:-2]) * 100))
                self.assertIn((IDS[name], "spell_dungeon_refflat_damage"), self.scripts)
        # the Frenzy volley carries the +30% in its percent
        self.assertEqual(_shown(self.spells[IDS["SPELL_FRENZY_VOLLEY"]]["effect1"]), kz.FRENZY_VOLLEY_PCT)
        self.assertEqual(kz.FRENZY_VOLLEY_PCT, kz.VOLLEY_PCT * (100 + kz.FRENZY_DAMAGE_PCT) // 100)

    def test_his_area_hits_land_only_on_his_fight(self):
        # s3.5 rule 27
        for name in ("SPELL_CLOCK_VOLLEY", "SPELL_SHADOW_BOLT_VOLLEY", "SPELL_FRENZY_VOLLEY", "SPELL_THUNDERCLAP"):
            self.assertIn((IDS[name], "spell_kazzak_fight_only"), self.scripts, name)
        self.assertIn("RegisterSpellScript(spell_kazzak_fight_only)", self.script)
        self.assertIn("WorldBossKit::InFight(boss, u)", self.script)

    def test_every_hit_ignores_his_modifiers(self):
        # rule 2: custom damage ignores caster modifiers; script hits are never redirected or reflected
        for name in ("SPELL_CLOCK_VOLLEY", "SPELL_SHADOW_BOLT_VOLLEY", "SPELL_FRENZY_VOLLEY", "SPELL_BRAND_BURST",
                     "SPELL_VOID_BOLT", "SPELL_THUNDERCLAP", "SPELL_MARK_CARRIER_BURST", "SPELL_IMMOLATION_BURN",
                     "SPELL_MARK_BURST", "SPELL_INFERNAL_LANDING", "SPELL_IMMOLATION_ZONE"):
            with self.subTest(spell=name):
                raw = self.spells[IDS[name]]["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
        for name in ("SPELL_MARK_BURST", "SPELL_INFERNAL_LANDING", "SPELL_IMMOLATION_ZONE"):
            self.assertIn((IDS[name], "spell_boss_mechanics_resolve"), self.scripts, name)
        # schools: Shadow, Thunderclap Nature, the infernal's Fire
        for name in ("SPELL_SHADOW_BOLT_VOLLEY", "SPELL_BRAND_BURST", "SPELL_VOID_BOLT", "SPELL_MARK_BURST"):
            self.assertEqual(self.spells[IDS[name]]["school"], SCHOOL_SHADOW, name)
        self.assertEqual(self.spells[IDS["SPELL_THUNDERCLAP"]]["school"], SCHOOL_NATURE)
        for name in ("SPELL_INFERNAL_LANDING", "SPELL_IMMOLATION_ZONE", "SPELL_IMMOLATION_BURN"):
            self.assertEqual(self.spells[IDS[name]]["school"], SCHOOL_FIRE, name)
        # rule 16: .TankDamage on every registry hit that can reach the tank
        self.assertGreaterEqual(self.script.count(".TankDamage("), 3)
        # rule 21: no Weakened anywhere on Kazzak
        self.assertNotIn(".Weakened()", self.script)

    def test_the_kick_table(self):
        # he is interrupt immune; Void Bolt's 1.5 s bar must land; nothing else has a bar
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                if spell_id != IDS["SPELL_VOID_BOLT"]:
                    self.assertEqual(spell["cast_time_ms"], 0)
        self.assertEqual(self.spells[IDS["SPELL_VOID_BOLT"]]["cast_time_ms"], kz.VOID_BOLT_CAST_MS)
        self.assertEqual(self._tune("kVoidBoltCastMs"), str(kz.VOID_BOLT_CAST_MS))
        self.assertNotIn("d.interrupts", self.script)

    # --- the auras --------------------------------------------------------------------------------------------------

    def test_twisted_reflection(self):
        spell = self.spells[IDS["SPELL_TWISTED_REFLECTION"]]
        self.assertEqual(spell["dispel"], 1)                        # Magic, expected
        self.assertEqual(spell["duration_ms"], kz.TWISTED_MS)
        self.assertEqual(self._tune("kTwistedMs"), str(kz.TWISTED_MS))
        self.assertEqual(spell["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertFalse(spell["attributes"] & NO_IMMUNITIES)
        self.assertIn((IDS["SPELL_TWISTED_REFLECTION"], "spell_kazzak_twisted_reflection"), self.scripts)
        proc = self.procs[IDS["SPELL_TWISTED_REFLECTION"]]
        self.assertEqual(proc["ProcFlags"], 664232)                 # the stock 21063's taken mask
        self.assertTrue(proc["AttributesMask"] & 0x2)               # his triggered hits proc it
        # R-1 SIM m-7: TAKEN flags never read a phase; a SpellPhaseMask logs a boot ERROR (SpellMgr::LoadSpellProcs)
        self.assertEqual(proc["SpellPhaseMask"], 0)
        heal = self.spells[IDS["SPELL_TWISTED_HEAL"]]
        self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
        self.assertEqual(_shown(heal["effect1"]), kz.TWISTED_HEAL)
        self.assertEqual(self._tune("kTwistedHeal"), str(kz.TWISTED_HEAL))
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_TWISTED_REFLECTION), uint8(2))", self.script)
        # RF-1 n3: the fight's end strips it from the whole seen set too, not only within 200 yd of the pull point,
        # so a stale one never heals a re-pull.
        end = self.script[self.script.index("void OnFightEnd("):]
        end = end[:end.index("LogKz(\"summary\"")]
        self.assertIn("SPELL_TWISTED_REFLECTION", end[:end.index("StripPlayerAuras(")])
        self.assertIn("record->book.SeenPlayers()", end)
        self.assertIn("p->RemoveAurasDueToSpell(spell);", end)

    def test_mark_of_kazzak(self):
        spell = self.spells[IDS["SPELL_MARK_OF_KAZZAK"]]
        self.assertEqual(spell["dispel"], 2)                        # Curse, a reward
        self.assertEqual(spell["duration_ms"], kz.MARK_AURA_MS)
        self.assertEqual(self._tune("kMarkAuraMs"), "kMarkFuseMs+1000")
        effect = spell["effect1"]
        self.assertEqual((effect["apply_aura"], effect["amplitude"]), (AURA_PERIODIC_MANA_LEECH, 1000))
        self.assertIn((IDS["SPELL_MARK_OF_KAZZAK"], "spell_kazzak_mark_of_kazzak"), self.scripts)
        self.assertIn("SPELL_AURA_PERIODIC_MANA_LEECH", self.script)
        self.assertIn("d.dispels.emplace_back(uint32(SPELL_MARK_OF_KAZZAK), uint8(1))", self.script)
        # never a tank: his victim or the off tank (ruling 34, design batch 8 A)
        self.assertIn("return !IsTank(c) && std::find(wave.brands", self.logic)
        self.assertNotIn("return !c.currentTank &&", self.logic)

    def test_the_undispellable_debuffs(self):
        # rule 25: Brand, Scar, Voidbound, Siphoned Soul and its mark: not dispellable, NO_IMMUNITIES
        for name in ("SPELL_BRAND", "SPELL_LEGIONS_SCAR", "SPELL_VOIDBOUND", "SPELL_SIPHONED_SOUL",
                     "SPELL_SIPHONED_SOUL_MARK", "SPELL_SOUL_HARVEST"):
            with self.subTest(spell=name):
                spell = self.spells[IDS[name]]
                self.assertEqual(spell["dispel"], 0)
                self.assertTrue(spell["attributes"] & NO_IMMUNITIES)
        self.assertEqual(self.spells[IDS["SPELL_LEGIONS_SCAR"]]["duration_ms"], kz.SCAR_MS)
        self.assertEqual(self.spells[IDS["SPELL_BRAND"]]["duration_ms"], kz.BRAND_AURA_MS)
        voidbound = self.spells[IDS["SPELL_VOIDBOUND"]]
        self.assertEqual(voidbound["duration_ms"], kz.VOIDBOUND_MS)
        self.assertEqual(voidbound["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(voidbound["effect1"]["misc_value"], SCHOOL_SHADOW)
        self.assertEqual(_shown(voidbound["effect1"]), kz.VOIDBOUND_TAKEN_PCT)
        siphoned = self.spells[IDS["SPELL_SIPHONED_SOUL"]]
        self.assertEqual(siphoned["duration_ms"], kz.SIPHONED_MS)
        self.assertEqual(siphoned["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(siphoned["effect1"]), -kz.SIPHONED_DONE_PCT)
        self.assertEqual(self.spells[IDS["SPELL_SIPHONED_SOUL_MARK"]]["duration_ms"], 15 * 60 * 1000)
        # the frame's lockout pair is these two
        self.assertIn("spec.lockoutMark = SPELL_SIPHONED_SOUL_MARK;", self.script)
        self.assertIn("spec.lockoutEffect = SPELL_SIPHONED_SOUL;", self.script)
        self.assertIn("d.tauntSwaps.emplace_back(NPC_LORD_KAZZAK, uint32(SPELL_VOIDBOUND), uint8(1));", self.script)

    def test_a_missed_swap_is_capped(self):
        # design batch 9 A: a Void Bolt on a tank still Voidbound hits for at most 75% of max health
        self.assertEqual(self._tune("kMissedSwapCapPct"), str(kz.MISSED_SWAP_CAP_PCT))
        self.assertEqual(kz.MISSED_SWAP_CAP_PCT, 75)
        self.assertIn((IDS["SPELL_VOID_BOLT"], "spell_kazzak_void_bolt"), self.scripts)
        self.assertIn((IDS["SPELL_VOID_BOLT"], "spell_dungeon_refflat_damage"), self.scripts)
        self.assertIn("OnEffectHitTarget += SpellEffectFn(spell_kazzak_void_bolt::Cap", self.script)
        self.assertIn(f"at most {kz.MISSED_SWAP_CAP_PCT}% of your maximum health",
                      self.spells[IDS["SPELL_VOIDBOUND"]]["raw_overrides"]["AuraDescription_Lang_enUS"])

    def test_the_brand_soak_keeps_the_ineligible_out(self):
        # F-1b: Twisted Reflection bearers, Mark carriers and the other Brand's bearer keep out of each share
        self.assertIn("ref.Eligible(who).OneClaimPerBot().KeepOutIneligible()", self.script)
        self.assertIn("BrandFizzles(present, present && CountsAsPlayer(bearer))", self.script)

    def test_the_clock_frenzy_and_thunderclap(self):
        clock = self.spells[IDS["SPELL_SUPREME_MODE"]]
        self.assertEqual(clock["duration_ms"], kz.CLOCK_MS)
        self.assertEqual(self._tune("kClockMs"), str(kz.CLOCK_MS))
        self.assertEqual(clock["dispel"], 0)
        frenzy = self.spells[IDS["SPELL_FRENZY"]]
        self.assertEqual(frenzy["duration_ms"], kz.FRENZY_MS)
        self.assertEqual(frenzy["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(frenzy["effect1"]), kz.FRENZY_DAMAGE_PCT)
        self.assertEqual(len([e for e in (frenzy.get("effect2"), frenzy.get("effect3")) if e]), 0)
        clap = self.spells[IDS["SPELL_THUNDERCLAP"]]
        self.assertEqual(clap["dispel"], 0)                         # ruling 39: not Magic
        self.assertEqual(clap["effect2"]["apply_aura"], AURA_MOD_MELEE_HASTE)
        self.assertEqual(_shown(clap["effect2"]), -kz.THUNDERCLAP_SLOW_PCT)
        self.assertEqual(clap["duration_ms"], kz.THUNDERCLAP_SLOW_MS)
        self.assertEqual(clap["effect1"]["radius_yards"], kz.THUNDERCLAP_YD)

    def test_the_heals(self):
        for name, amount, tune in (("SPELL_CAPTURE_SOUL", kz.CAPTURE_SOUL_HEAL, "kCaptureSoulHeal"),
                                   ("SPELL_DEATH_SOUL", kz.DEATH_SOUL_HEAL, "kDeathSoulHeal")):
            spell = self.spells[IDS[name]]
            self.assertEqual(spell["effect1"]["type"], EFFECT_HEAL)
            self.assertEqual(_shown(spell["effect1"]), amount)
            self.assertTrue(spell["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)

    def test_healing_reduction_cuts_his_heals(self):
        # design batch 11 A: Twisted Reflection's and the souls' heals are plain SPELL_EFFECT_HEAL casts on himself, so
        # Spell::EffectHeal runs them through Unit::SpellHealingBonusTaken (SPELL_AURA_MOD_HEALING_PCT: Mortal Strike
        # style reductions); no effect script and no direct health write bypasses it
        for name in ("SPELL_TWISTED_HEAL", "SPELL_CAPTURE_SOUL", "SPELL_DEATH_SOUL"):
            with self.subTest(spell=name):
                spell = self.spells[IDS[name]]
                self.assertEqual(spell["effect1"]["type"], EFFECT_HEAL)
                self.assertEqual(spell["effect1"]["implicit_target_a"], 1)     # TARGET_UNIT_CASTER
                self.assertFalse(spell.get("effect2") or spell.get("effect3"))
                self.assertFalse({n for s, n in self.scripts if s == IDS[name]})
                self.assertIn(f"me->CastSpell(me, {name}, true);", self.script)
        for direct in ("SetHealth(", "ModifyHealth(", "HealBySpell(", "DealHeal("):
            self.assertNotIn(direct, self.script, direct)
        self.assertEqual(self._tune("kCaptureSoulHeal"), str(kz.CAPTURE_SOUL_HEAL))
        self.assertEqual(self._tune("kDeathSoulHeal"), "kCaptureSoulHeal/2")
        self.assertEqual(kz.DEATH_SOUL_HEAL * 2, kz.CAPTURE_SOUL_HEAL)

    # --- looks ------------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_approved_picks(self):
        picks = {"SPELL_SUPREME_MODE": vis.KZ_CLOCK, "SPELL_SHADOW_BOLT_VOLLEY": vis.KZ_VOLLEY,
                 "SPELL_CLOCK_VOLLEY": vis.KZ_VOLLEY, "SPELL_FRENZY_VOLLEY": vis.KZ_VOLLEY,
                 "SPELL_TWISTED_REFLECTION": vis.KZ_TWISTED, "SPELL_TWISTED_HEAL": vis.KZ_TWISTED_END,
                 "SPELL_MARK_OF_KAZZAK": vis.KZ_MARK_FUSE, "SPELL_MARK_CARRIER_BURST": vis.KZ_MARK_BURST,
                 "SPELL_BRAND": vis.SHIPPED_BRAND_RING, "SPELL_BRAND_BURST": vis.KZ_BRAND_BURST,
                 "SPELL_FRENZY": vis.KZ_FRENZY, "SPELL_VOID_BOLT": vis.KZ_VOID_BOLT,
                 "SPELL_THUNDERCLAP": vis.KZ_THUNDERCLAP, "SPELL_SOUL_HARVEST": vis.KZ_HARVEST_TEAR,
                 "SPELL_CAPTURE_SOUL": vis.KZ_CAPTURE_HEAL, "SPELL_DEATH_SOUL": vis.KZ_CAPTURE_HEAL,
                 "SPELL_FEL_RIFT": vis.KZ_RIFT, "SPELL_FEL_RIFT_GROUND": vis.SV_FEL_RIFT_GROUND,
                 "SPELL_INFERNO": vis.KZ_INFERNO, "SPELL_IMMOLATION": vis.KZ_IMMOLATION,
                 "SPELL_SIPHONED_SOUL": vis.SV_SIPHONED_SOUL, "SPELL_SOUL_STREAK": vis.KZ_CAPTURE_STREAK,
                 "SPELL_SOUL_RELEASE": vis.KZ_SHADE_ARRIVE}
        for name, visual in picks.items():
            self.assertEqual(self.spells[IDS[name]]["raw_overrides"]["SpellVisualID_1"], visual, name)
        wired = {self.spells[s]["raw_overrides"].get("SpellVisualID_1") for s in self.spells} - {None}
        self.assertFalse(wired & (WRONG_VISUALS - {0}))
        self.assertEqual(self.spells[IDS["SPELL_SUPREME_MODE"]]["spell_icon_id"], vis.KZ_CLOCK_ICON)
        # never teal, white or black at Kazzak (V)
        for color in ("Teal", "White", "Black"):
            self.assertNotIn(f"Color::{color}", self.script)

    # --- the creatures ----------------------------------------------------------------------------------------------

    def test_his_columns(self):
        edit = self.edits[LORD_KAZZAK]
        self.assertEqual(edit["ScriptName"], "boss_lord_kazzak_rework")
        self.assertEqual(edit["AIName"], "")
        self.assertEqual(edit["CreatureImmunitiesId"], kz.IMMUNITY_KAZZAK)
        self.assertNotIn("HealthModifier", edit)                    # the raid count sets his health

    def test_the_units(self):
        for entry, display, scale in ((kz.HARVESTED_SOUL, vis.DISPLAY_SHADE, vis.SHADE_SCALE),
                                      (kz.DEATH_SHADE, vis.DISPLAY_SHADE, vis.DEATH_SHADE_SCALE),
                                      (kz.KAZZAK_INFERNAL, vis.DISPLAY_INFERNAL, 1.0),
                                      (kz.FEL_RIFT, vis.DISPLAY_RIFT_STALKER, vis.RIFT_SCALE)):
            with self.subTest(entry=entry):
                model = self.models[entry]
                self.assertEqual(model["CreatureDisplayID"], display)
                self.assertAlmostEqual(model["DisplayScale"], scale)
        for entry in (kz.HARVESTED_SOUL, kz.DEATH_SHADE):
            row = self.creatures[entry]
            self.assertEqual(row["ScriptName"], "npc_kazzak_shade")
            self.assertEqual(row["CreatureImmunitiesId"], 0)        # ruling 42: stuns, roots, slows work
            self.assertEqual(row["speed_walk"], 1.0)                # 2.5 yd/s: 30 yd in 12 s
            self.assertEqual(row["DamageModifier"], 0.0)            # never attacks
        infernal = self.creatures[kz.KAZZAK_INFERNAL]
        self.assertEqual(infernal["ScriptName"], "npc_kazzak_infernal")
        self.assertEqual(infernal["CreatureImmunitiesId"], 1972)
        for name in ("npc_kazzak_shade", "npc_kazzak_infernal", "boss_lord_kazzak_rework"):
            self.assertIn(f"RegisterCreatureAI({name})", self.script)
        rift = self.creatures[kz.FEL_RIFT]
        self.assertEqual(rift["unit_flags"], 0x2 | 0x02000000)      # a helper nobody targets
        self.assertEqual(self._tune("kShadeHealth"), str(kz.SHADE_HEALTH))
        self.assertEqual(self._tune("kInfernalHealth"), str(kz.INFERNAL_HEALTH))
        self.assertEqual(self._tune("kShadeScale"), f"{kz.SHADE_SCALE:g}.0f")
        self.assertEqual(self._tune("kDeathShadeScale"), f"{kz.DEATH_SHADE_SCALE:g}f")

    # --- the W2 rev -------------------------------------------------------------------------------------------------

    def test_the_rev(self):
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 12397;", self.sql)
        self.assertIn("UPDATE `creature_template` SET `AIName` = '' WHERE `entry` = 12397 AND `AIName` = 'SmartAI';",
                      self.sql)
        # s7 #26 A: -346 plus GRIP under a new positive id
        self.assertEqual(kz.IMMUNITY_KAZZAK_MECHANICS, STOCK_KAZZAK_MECHANICS | GRIP_BIT)
        self.assertIn(f"({kz.IMMUNITY_KAZZAK}, 0, 0, {kz.IMMUNITY_KAZZAK_MECHANICS},", self.sql)
        self.assertIn(f"DELETE FROM `creature_immunities` WHERE `ID` = {kz.IMMUNITY_KAZZAK};", self.sql)
        # the texts: groups 8-13, emotes type 41 at TextRange 2, the moved stock lines with their broadcast ids
        rows = re.findall(r"\(12397, (\d+), 0, '([^']*)', (\d+), 0, 100, 0, 0, (\d+), (\d+), (\d+),", self.sql)
        groups = {int(g): (text, int(t), int(bc), int(rng)) for g, text, t, _s, bc, rng in rows}
        self.assertEqual(sorted(groups), [8, 9, 10, 11, 12, 13])
        for g in (8, 9):
            self.assertEqual((groups[g][1], groups[g][3]), (41, 2))
        self.assertEqual(groups[11][2], 20081)
        self.assertEqual(groups[12][2], 20079)
        self.assertEqual(groups[13][2], 20082)
        for name, group in (("EMOTE_SOUL_HARVEST", 8), ("EMOTE_MARKS", 9), ("SAY_CLOCK_ZERO", 10),
                            ("SAY_SOUL_ARRIVES", 11), ("SAY_RIFTS", 12), ("SAY_PLAYER_KILL", 13)):
            self.assertRegex(self.logic, rf"{name}\s*=\s*{group},")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 12397 AND `GroupID` BETWEEN 8 AND 13;",
                      self.sql)

    def test_every_script_name_is_registered(self):
        for _spell, name in self.scripts:
            if name in ("spell_dungeon_refflat_damage", "spell_boss_mechanics_resolve"):
                continue
            self.assertIn(f"RegisterSpellScript({name})", self.script, name)


if __name__ == "__main__":
    unittest.main()
