"""
Zul'Gurub build WP-D8, The Edge of Madness: source/npcs/zul_gurub/edge.py (the champions' columns, the heroic bodies
301473-301475, the Illusion 301476, the cloud stalker 301477, the spells 216040-216070),
data/sql/updates/pending_db_world/rev_edge_of_madness_zul_gurub.sql (the lines, the brazier's ScriptName) and the
C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/EdgeOfMadnessLogic.h and
boss_edge_of_madness_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_edge.py
"""

from __future__ import annotations

import ast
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
from source.npcs.zul_gurub import _common as common  # noqa: E402
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "edge.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "EdgeOfMadnessLogic.h"
SCRIPT = MDB / "boss_edge_of_madness_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_edge_of_madness_zul_gurub.sql"

FIRST, COUNT = 216040, 31
SLICE = range(216040, 216120)
CREATURES = (301473, 301474, 301475, 301476, 301477)
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_PAA, EFFECT_WEAPON_PCT = 2, 3, 6, 27, 31
AURA_DUMMY, AURA_MOD_STUN, AURA_MOD_ROOT, AURA_MOD_SCALE = 4, 12, 26, 61
AURA_DONE, AURA_TAKEN = 79, 87
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
RESOLVE = "spell_boss_mechanics_resolve"
RESOLVES = ("SPELL_TREMOR_HIT", "SPELL_BLADES_HIT", "SPELL_AMBUSH_HIT", "SPELL_CLOUD_TICK", "SPELL_FORKED_HIT")
CUSTOM_HITS = ("SPELL_CATCH_HIT", "SPELL_ILLUSION_HIT", "SPELL_CHAIN_HIT", "SPELL_BLADES_STRIKE",
               "SPELL_AMBUSH_STRIKE")


def _dt_constants() -> SimpleNamespace:
    """edge.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


em = _dt_constants()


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
    return int(effect["base_points"]) + int(effect["die_sides"])


class EdgeOfMadnessTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.script = SCRIPT.read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")
        offsets = re.findall(r"(SPELL_[A-Z_0-9]+)\s*=\s*kSpellSlice\.first \+ (\d+),", cls.logic)
        cls.ids = {name: FIRST + int(off) for name, off in offsets}

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(em, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)
        self.assertEqual(common.SPELL_SLICES["edge"], (SLICE.start, SLICE.stop - 1))

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(em, name), spell_id)
        names = ("NPC_HAZZARAH_H", "NPC_RENATAKI_H", "NPC_WUSHOOLAY_H", "NPC_ILLUSION", "NPC_CLOUD")
        for offset, (name, entry) in enumerate(zip(names, CREATURES)):
            with self.subTest(creature=name):
                self.assertRegex(self.logic, rf"{name}\s*=\s*kCreatureRange\.first \+ {offset},")
                self.assertEqual(getattr(em, name), entry)
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": list(CREATURES)}), [])
        lo, hi = common.CREATURE_RANGES["edge"]
        self.assertTrue(all(lo <= c <= hi for c in CREATURES))

    def test_the_credit_spell_is_declared(self):
        # Df-17: DT-RH repointed encounter 788 and its heroic copy 1129 to 216040; it must exist in this run.
        credit = self.spells[common.SPELL_EDGE_CREDIT]
        self.assertEqual(em.SPELL_CREDIT, common.SPELL_EDGE_CREDIT)
        self.assertEqual(credit["effect1"]["type"], EFFECT_DUMMY)
        self.assertIn("SPELL_CREDIT            = kSpellSlice.first + 0,", self.logic)
        # The instance sends it; this script never does.
        self.assertNotIn("SPELL_EDGE_CREDIT", self.script)
        self.assertNotIn("CreditEncounterBySpell", self.script)

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_the_champions_bind_with_wave_2(self):
        for entry in (15082, 15083, 15084, 15085):
            with self.subTest(entry=entry):
                if common.BIND_WAVE_2:
                    edit = self.edits[entry]
                    self.assertEqual(edit["ScriptName"], em.SCRIPT_BOSS)
                    self.assertNotIn("flags_extra", edit)     # s7 #1 B: INSTANCE_BIND stays
                else:
                    self.assertNotIn(entry, self.edits)
        if common.BIND_WAVE_2:
            # Df-12: Gri'lek is tauntable (-273 is -274 without the taunt bits).
            self.assertEqual(int(self.edits[15082]["CreatureImmunitiesId"]), -273)
        self.assertEqual(em.IMMUNITY_TAUNTABLE, -273)
        self.assertIn("kHealthPerPlayer = 310000;", self.logic)
        self.assertIn("kHeroicHealthPerPlayer = 89000;", self.logic)

    def test_the_heroic_bodies_and_the_adds(self):
        for entry, name, display in ((em.NPC_HAZZARAH_H, "Hazza'rah", visuals.DISPLAY_HAZZARAH),
                                     (em.NPC_RENATAKI_H, "Renataki", visuals.DISPLAY_RENATAKI),
                                     (em.NPC_WUSHOOLAY_H, "Wushoolay", visuals.DISPLAY_WUSHOOLAY)):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(row["ScriptName"], em.SCRIPT_CHAMPION)
                self.assertEqual(int(row["minlevel"]), 63)
                self.assertEqual(int(row["rank"]), 3)
                self.assertEqual(int(row["faction"]), 37)
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(int(row["CreatureImmunitiesId"]), -273)
                self.assertFalse(int(row["flags_extra"]) & 0x1)      # no bind: the kill is Gri'lek's body's
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
        illusion = self.creatures[em.NPC_ILLUSION]
        self.assertEqual(illusion["ScriptName"], em.SCRIPT_ILLUSION)
        self.assertEqual(float(illusion["DamageModifier"]), 0.0)
        cloud = self.creatures[em.NPC_CLOUD]
        self.assertTrue(int(cloud["unit_flags"]) & 0x02000000)
        self.assertEqual(self.models[em.NPC_CLOUD]["CreatureDisplayID"], visuals.DISPLAY_INVISIBLE_STALKER)
        for script in (em.SCRIPT_CHAMPION, em.SCRIPT_ILLUSION, em.SCRIPT_BRAZIER, em.SCRIPT_CHAIN_BURN):
            self.assertIn(script, self.script)
        # The Illusions' four looks: the C++ table is _visuals.py's.
        looks = (visuals.DISPLAY_ILLUSION_FELGUARD, visuals.DISPLAY_ILLUSION_LASHER, visuals.DISPLAY_ILLUSION_WIGHT,
                 visuals.DISPLAY_ILLUSION_TREX)
        self.assertIn("kIllusionDisplays = { { " + ", ".join(str(v) for v in looks) + " } };", self.logic)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_custom_hits_ignore_caster_modifiers(self):
        for name in CUSTOM_HITS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertIn(name, self.script)

    def test_registry_hits_are_resolve_copies(self):
        for name in RESOLVES:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)

    def test_thousand_blades_never_uses_the_wrench(self):
        # VR flag 5: S 24649's SV 7305 is a thrown wrench; the fan of knives SV 90376 instead.
        for name in ("SPELL_BLADES_HIT", "SPELL_BLADES_STRIKE"):
            self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visuals.EM_BLADES)
        self.assertEqual(visuals.EM_BLADES, 90376)

    def test_only_chain_burn_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                flags = int(spell["raw_overrides"].get("InterruptFlags", 0))
                if spell_id == em.SPELL_CHAIN_BURN:
                    self.assertEqual(flags, 15)
                    self.assertEqual(spell["cast_time_ms"], em.CHAIN_BURN_CAST_MS)
                else:
                    self.assertEqual(flags, 0)
        self.assertIn((em.SPELL_CHAIN_BURN, em.SCRIPT_CHAIN_BURN), self.scripts)
        self.assertEqual(self._tune("kChainBurnCastMs"), str(em.CHAIN_BURN_CAST_MS))
        self.assertEqual(self._spell("SPELL_FORKED_BAR")["cast_time_ms"], em.FORKED_CAST_MS)
        self.assertEqual(self._tune("kForkedWarnMs"), str(em.FORKED_CAST_MS))

    def test_control_effects(self):
        roots = self._spell("SPELL_ROOTS")
        self.assertEqual(roots["effect1"]["apply_aura"], AURA_MOD_ROOT)
        self.assertEqual(roots["dispel"], 1)                     # Magic: the bots' dispel
        for name, ms in (("SPELL_TREMOR_STUN", em.TREMOR_STUN_MS), ("SPELL_GOUGE", em.GOUGE_MS),
                         ("SPELL_SLEEP", em.SLEEP_MS)):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["apply_aura"], AURA_MOD_STUN)
                self.assertEqual(spell["duration_ms"], ms)
        self.assertEqual(self._tune("kGougeMs"), str(em.GOUGE_MS))
        self.assertEqual(self._tune("kSleepMs"), str(em.SLEEP_MS))
        # Sleep: damage does not wake it (only the Lucid).
        self.assertEqual(int(self._spell("SPELL_SLEEP")["raw_overrides"]["AuraInterruptFlags"]) & 0x2, 0)
        self.assertLessEqual(em.TREMOR_STUN_MS, 2000)            # rule 15

    def test_the_auras_match_the_numbers(self):
        cases = (("SPELL_SHARED_MADNESS", AURA_DONE, em.SHARED_PCT, "kSharedPct"),
                 ("SPELL_MADNESS", AURA_DONE, em.MADNESS_PCT, "kMadnessPct"),
                 ("SPELL_HARD_ENRAGE", AURA_DONE, em.ENRAGE_PCT, "kEnragePct"),
                 ("SPELL_IRON_BLOOD", AURA_TAKEN, -em.IRON_BLOOD_PCT, "kIronBloodPct"))
        for name, aura, amount, tune in cases:
            with self.subTest(spell=name):
                effect = self._spell(name)["effect1"]
                self.assertEqual(effect["apply_aura"], aura)
                self.assertEqual(_shown(effect), amount)
                self.assertEqual(self._tune(tune), f"{abs(amount)}.f")
        self.assertEqual(self._spell("SPELL_MADNESS")["raw_overrides"]["CumulativeAura"], em.MADNESS_MAX_STACKS)
        self.assertEqual(self._tune("kMadnessMaxStacks"), str(em.MADNESS_MAX_STACKS))
        sweep = self._spell("SPELL_SWEEP")["effect1"]
        self.assertEqual(sweep["type"], EFFECT_WEAPON_PCT)
        self.assertEqual(_shown(sweep), em.SWEEP_WEAPON_PCT)

    def test_the_cloud_look(self):
        look = self._spell("SPELL_CLOUD_LOOK")
        self.assertEqual(look["effect1"]["type"], EFFECT_PAA)
        self.assertEqual(float(look["effect1"]["radius_yards"]), em.CLOUD_RADIUS_YD)
        self.assertEqual(look["duration_ms"], em.CLOUD_LIFE_MS)
        self.assertEqual(look["raw_overrides"]["SpellVisualID_1"], visuals.EM_CLOUD)
        self.assertEqual(self._tune("kCloudRadiusYd"), f"{int(em.CLOUD_RADIUS_YD)}.f")
        self.assertEqual(self._tune("kCloudLifeMs"), str(em.CLOUD_LIFE_MS))

    # --- the SQL ------------------------------------------------------------------------------------------------------

    def test_the_lines_and_the_brazier(self):
        self.assertIn("SET `ScriptName` = 'go_zg_edge_brazier' WHERE `entry` = 180327;", self.sql)
        groups = dict(re.findall(r"(TEXT_[A-Z_]+)\s*=\s*(\d+),", self.logic))
        rows = set(re.findall(r"^\((\d+), (\d+), 0, '", self.sql, re.M))
        expect = {
            "TEXT_BRAZIER": (15082,), "TEXT_FORM": (15082, 15083, 15084, 15085), "TEXT_CHASE": (15082,),
            "TEXT_SLEEP": (15083, 301473), "TEXT_ENRAGE": (15082, 15083, 15084, 15085),
            "TEXT_DEATH": (15082, 301473, 301474, 301475), "TEXT_BRAZIER_DREAM": (15082,),
        }
        for name, entries in expect.items():
            for entry in entries:
                with self.subTest(text=name, entry=entry):
                    self.assertIn((str(entry), groups[name]), rows)
        self.assertNotIn("—", self.sql)
        for line in self.sql.splitlines():
            self.assertLessEqual(len(line), 120)


if __name__ == "__main__":
    unittest.main()
