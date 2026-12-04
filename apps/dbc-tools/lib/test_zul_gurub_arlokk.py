"""
Zul'Gurub build WP-D5, High Priestess Arlokk: source/npcs/zul_gurub/arlokk.py (her columns and troll display, the
prowler, clone and burst 301445-301447, the spells 215800-215824), data/sql/updates/pending_db_world/
rev_arlokk_zul_gurub.sql (her texts, the floor gong, the stock gong's ScriptName, the prowler's walking chase) and the
C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/ArlokkLogic.h and boss_arlokk_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_arlokk.py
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
from source.npcs.zul_gurub import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
DT_FILE = PACKAGE / "arlokk.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "ArlokkLogic.h"
SCRIPT = MDB / "boss_arlokk_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_arlokk_zul_gurub.sql"

FIRST, COUNT = 215800, 25
SLICE = range(215800, 215870)
ARLOKK, PROWLER, CLONE, BURST = 14515, 301445, 301446, 301447
GONG_FLOOR, GONG_STOCK, GONG_GUID = 301425, 180526, 3014250
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA = 2, 3, 6
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_MOD_STUN, AURA_TRANSFORM = 3, 4, 12, 56
AURA_MOD_DAMAGE_PERCENT_DONE, AURA_MOD_RESISTANCE_PCT = 79, 101
SCHOOL_PHYSICAL, SCHOOL_NATURE, SCHOOL_SHADOW = 1, 8, 32
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
CU_IGNORE_ARMOR = 0x00008000
RESOLVE, REFFLAT, REFFLAT_PERIODIC = "spell_boss_mechanics_resolve", "spell_dungeon_refflat_damage", \
    "spell_dungeon_refflat_periodic"


def _dt_constants() -> SimpleNamespace:
    """arlokk.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


ar = _dt_constants()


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


class ArlokkTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.custom = {int(e["spell_id"]): int(e["attributes"]) for e in reg.custom_attrs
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
        return self.spells[getattr(ar, name)]

    def _tune(self, name: str) -> str:
        match = re.search(rf"\b{name}\s*=\s*([^;]+);", self.logic)
        self.assertIsNotNone(match, name)
        return match.group(1).replace(" ", "")

    # --- ids ----------------------------------------------------------------------------------------------------------

    def test_the_spells_fill_the_slice_from_its_start(self):
        self.assertEqual(sorted(self.spells), list(range(FIRST, FIRST + COUNT)))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"spell": list(self.spells)}), [])
        self.assertIn(f"kSpellCount = {COUNT};", self.logic)

    def test_the_cpp_names_the_same_ids(self):
        self.assertEqual(len(self.ids), COUNT)
        for name, spell_id in self.ids.items():
            with self.subTest(spell=name):
                self.assertEqual(getattr(ar, name), spell_id)
        self.assertIn("NPC_PROWLER     = kCreatureRange.first + 0,", self.logic)
        self.assertIn("NPC_CLONE       = kCreatureRange.first + 1,", self.logic)
        self.assertIn("NPC_BURST       = kCreatureRange.first + 2,", self.logic)
        self.assertEqual((ar.NPC_PROWLER, ar.NPC_CLONE, ar.NPC_BURST), (PROWLER, CLONE, BURST))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [PROWLER, CLONE, BURST]}), [])

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_arlokk_is_bound_to_the_rework_on_her_troll_copy(self):
        edit = self.edits[ARLOKK]
        self.assertEqual(edit["ScriptName"], "boss_arlokk_rework")
        self.assertEqual(edit["AIName"], "")
        self.assertNotIn("flags_extra", edit)             # s7 #1 B: INSTANCE_BIND stays
        self.assertEqual(self.models[ARLOKK]["CreatureDisplayID"], visuals.DISPLAY_ARLOKK)
        self.assertEqual(visuals.DISPLAY_ARLOKK, visuals.DISPLAY_ARLOKK_TROLL)   # Df-26: never CDI 15218
        self.assertIn("kHealthPerPlayer = 225000;", self.logic)
        self.assertIn("kHeroicHealthPerPlayer = 255000;", self.logic)

    def test_the_prowler(self):
        row = self.creatures[PROWLER]
        self.assertEqual(row["name"], "Zulian Prowler")
        self.assertEqual(row["ScriptName"], ar.SCRIPT_PROWLER)
        self.assertEqual(int(row["faction"]), 28)
        self.assertEqual(int(row["minlevel"]), 60)
        self.assertEqual(int(row["lootid"]), 0)
        self.assertEqual(float(row["DamageModifier"]), ar.PROWLER_DAMAGE_MODIFIER)
        self.assertEqual(int(row["BaseAttackTime"]), ar.PROWLER_ATTACK_TIME)
        self.assertEqual(self.models[PROWLER]["CreatureDisplayID"], visuals.DISPLAY_PROWLER)
        self.assertIn(f"RegisterDungeonReworkCreatureAI({ar.SCRIPT_PROWLER},", self.script)
        self.assertIn("kProwlerHealth = 15000;", self.logic)
        # The walking chase (the rev's creature_template_movement row: Chase CanWalk).
        self.assertIn("(301445, 1, 1, 0, 0, 1, 0, NULL)", self.sql)

    def test_the_clone_and_the_burst_are_never_targeted(self):
        for entry, name, display in ((CLONE, "Shadow of Arlokk", visuals.DISPLAY_CLONE),
                                     (BURST, "Shadow Burst", visuals.DISPLAY_INVISIBLE_STALKER)):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertTrue(int(row["unit_flags"]) & 0x02000000)    # not selectable
                self.assertTrue(int(row["unit_flags"]) & 0x2)           # not attackable
                self.assertEqual(int(row["faction"]), 14)
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
        self.assertEqual(visuals.DISPLAY_CLONE, visuals.DISPLAY_ARLOKK_CLONE)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_SCATTER_HIT": (ar.SCATTER_HUNDREDTHS, ar.SCATTER_HEROIC_HUNDREDTHS, "kScatterPct",
                                     "kHeroicScatterPct"),
               "SPELL_POUNCE_HIT": (ar.POUNCE_HUNDREDTHS, ar.POUNCE_HEROIC_HUNDREDTHS, "kPouncePct",
                                    "kHeroicPouncePct"),
               "SPELL_AMBUSH": (ar.AMBUSH_HUNDREDTHS, ar.AMBUSH_HEROIC_HUNDREDTHS, "kAmbushPct", "kHeroicAmbushPct"),
               "SPELL_STRIKE_MARK_HIT": (ar.STRIKE_MARK_HUNDREDTHS, 0, "kStrikeMarkPct", None),
               "SPELL_BITE": (ar.BITE_HUNDREDTHS, 0, "kBitePct", None),
               "SPELL_SHADOW_POUNCE_HIT": (ar.SHADOW_POUNCE_HUNDREDTHS, 0, "kShadowPouncePct", None)}
        for name, (normal, heroic, tune, heroic_tune) in pct.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), normal)
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
                self.assertEqual(self._tune(tune), f"{normal // 100}.f")
                if heroic:
                    self.assertEqual(raw["EffectMiscValueB_1"], heroic)
                    self.assertEqual(self._tune(heroic_tune), f"{heroic // 100}.f")
                else:
                    self.assertNotIn("EffectMiscValueB_1", raw)
                # A Physical percent ignores armor (the percent is exact on cloth and plate).
                if spell["school"] == SCHOOL_PHYSICAL:
                    self.assertTrue(self.custom.get(spell["id"], 0) & CU_IGNORE_ARMOR)
        self.assertEqual(self._spell("SPELL_SHADOW_POUNCE_HIT")["school"], SCHOOL_SHADOW)

    def test_the_ravage_is_a_custom_split(self):
        ravage = self._spell("SPELL_RAVAGE_HIT")
        self.assertEqual(ravage["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
        self.assertNotIn((ravage["id"], REFFLAT), self.scripts)
        self.assertTrue(self.custom.get(ravage["id"], 0) & CU_IGNORE_ARMOR)
        self.assertTrue(ravage["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
        self.assertIn("CastCustomSpell(p, SPELL_RAVAGE_HIT", self.script)
        self.assertEqual(self._tune("kRavagePctPerPlayer"), "15.f")
        self.assertEqual(self._tune("kRavageRadiusYd"), "8.f")

    def test_registry_hits_are_resolve_copies(self):
        for name, school in (("SPELL_LEAP_HIT", SCHOOL_PHYSICAL), ("SPELL_BURST_HIT", SCHOOL_SHADOW)):
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], school)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)
        self.assertTrue(self.custom.get(ar.SPELL_LEAP_HIT, 0) & CU_IGNORE_ARMOR)
        self.assertEqual(self._tune("kLeapPct"), "70.f")
        self.assertEqual(self._tune("kBurstPct"), "40.f")
        self.assertIn(".Rider(SPELL_LEAP_BLEED)", self.script)

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
                self.assertEqual(spell["cast_time_ms"], 0)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_the_mark_lasts_the_cycle(self):
        mark = self._spell("SPELL_MARK")
        self.assertEqual(mark["duration_ms"], ar.MARK_MS)
        self.assertEqual(mark["dispel"], 0)
        self.assertEqual(mark["effect1"]["apply_aura"], AURA_DUMMY)     # no stock threat pull (24211)
        self.assertIsNone(mark.get("effect2"))
        self.assertEqual(self._tune("kMarkAuraMs"), "kCycleMs+1000")
        self.assertEqual(int(self._tune("kCycleMs")) + 1000, ar.MARK_MS)
        self.assertIn("excludeAuras = { SPELL_MARK }", self.script)

    def test_the_panther(self):
        form = self._spell("SPELL_PANTHER_FORM")
        self.assertEqual(form["effect1"]["apply_aura"], AURA_TRANSFORM)
        self.assertEqual(form["effect1"]["misc_value"], 14968)
        self.assertEqual(form["duration_ms"], -1)

    def test_gouge_and_exposed(self):
        gouge = self._spell("SPELL_GOUGE")
        self.assertEqual(gouge["effect1"]["apply_aura"], AURA_MOD_STUN)
        self.assertEqual(gouge["duration_ms"], ar.GOUGE_MS)
        self.assertEqual(self._tune("kGougeStunMs"), str(ar.GOUGE_MS))
        exposed = self._spell("SPELL_EXPOSED")
        self.assertEqual(exposed["effect1"]["apply_aura"], AURA_MOD_RESISTANCE_PCT)
        self.assertEqual(_shown(exposed["effect1"]), -ar.EXPOSED_ARMOR_PCT)
        self.assertEqual(exposed["effect1"]["misc_value"], 1)
        self.assertEqual(exposed["duration_ms"], ar.EXPOSED_MS)
        self.assertEqual(self._tune("kExposedMs"), str(ar.EXPOSED_MS))
        self.assertEqual(self._tune("kExposedArmorPct"), f"{ar.EXPOSED_ARMOR_PCT}.f")
        self.assertIn("d.tauntSwaps.emplace_back(uint32(kEntry), uint32(SPELL_EXPOSED), uint8(0));", self.script)
        self.assertIn("Mechanic::TauntSwapNow(me)", self.script)

    def test_the_leap_bleed(self):
        bleed = self._spell("SPELL_LEAP_BLEED")
        self.assertEqual(bleed["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(_shown(bleed["effect1"]), ar.LEAP_BLEED_TICK_HUNDREDTHS)
        self.assertEqual(bleed["effect1"]["amplitude"], ar.LEAP_BLEED_TICK_MS)
        self.assertEqual(bleed["duration_ms"], ar.LEAP_BLEED_MS)
        self.assertEqual(bleed["mechanic"], 15)
        self.assertIn((bleed["id"], REFFLAT_PERIODIC), self.scripts)
        self.assertEqual(self._tune("kLeapBleedTickPct"), f"{ar.LEAP_BLEED_TICK_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kLeapBleedMs"), str(ar.LEAP_BLEED_MS))

    def test_the_hard_enrage(self):
        enrage = self._spell("SPELL_HARD_ENRAGE")
        self.assertEqual(enrage["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(enrage["effect1"]), ar.ENRAGE_PCT)
        self.assertEqual(enrage["effect1"]["misc_value"], 127)
        self.assertEqual(self._tune("kEnragePct"), f"{ar.ENRAGE_PCT}.f")
        self.assertEqual(self._tune("kEnrageMs"), "390000")

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_MARK": visuals.AR_MARK, "SPELL_VANISH_LOOK": visuals.AR_VANISH,
                 "SPELL_FOUND_LOOK": visuals.AR_FOUND, "SPELL_POSE_RAVAGE": visuals.AR_RAVAGE,
                 "SPELL_POSE_SCATTER": visuals.AR_SCATTER, "SPELL_POSE_POUNCE": visuals.AR_POUNCE,
                 "SPELL_GOUGE": visuals.AR_GOUGE, "SPELL_EXPOSED": visuals.AR_EXPOSED,
                 "SPELL_GONG_REVEAL": visuals.AR_GONG, "SPELL_CLONE_LOOK": visuals.AR_BURST_SWELL,
                 "SPELL_LEAP_BLEED": visuals.AR_REND, "SPELL_LEAP_LOOK": visuals.AR_LEAP,
                 "SPELL_BURST_SWELL": visuals.AR_BURST_SWELL, "SPELL_BURST_LOOK": visuals.AR_BURST}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_texts(self):
        groups = {"TEXT_PULL": 3, "TEXT_MARK": 4, "TEXT_VANISH": 5, "TEXT_FOUND_RAVAGE": 6, "TEXT_FOUND_SCATTER": 7,
                  "TEXT_FOUND_POUNCE": 8, "TEXT_STRIKE_DARK": 9, "TEXT_GONG": 10, "TEXT_CLONES": 11,
                  "TEXT_HARD_ENRAGE": 12, "TEXT_DEATH": 13}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertRegex(self.logic, rf"\b{name}\s*= {group},")
                self.assertRegex(self.sql, rf"\(14515, {group}, 0, '[^']+', (14|41), 0, 100, 0, 0, \d+, \d+, 3,")
        self.assertIn("8416, 10461, 3", self.sql)      # the stock pull line's sound and broadcast text
        self.assertIn("0, 10472, 3", self.sql)         # the stock Mark line's
        self.assertIn("8412, 10450, 3", self.sql)      # the stock death line's
        self.assertIn("`GroupID` BETWEEN 3 AND 13", self.sql)
        self.assertNotRegex(self.sql, r"`GroupID` (=|IN|BETWEEN) *\(?(0|1|2)\b")

    def test_the_gongs(self):
        # The floor gong (s7 #18 A): a goober on the stock gong's model, bound to the rework's gong script.
        self.assertIn(f"({GONG_FLOOR}, 10, {visuals.GODI_GONG}, 'Gong of Bethekk',", self.sql)
        self.assertIn("'go_zg_gong_of_bethekk', 0)", self.sql)
        self.assertIn('kGongScriptName[] = "go_zg_gong_of_bethekk";', self.logic)
        self.assertIn("RegisterDungeonReworkGameObjectAI(go_zg_gong_of_bethekk,", self.script)
        self.assertIn(f"kGongFloorGuid = {GONG_GUID};", self.logic)
        self.assertRegex(self.sql, rf"\({GONG_GUID}, {GONG_FLOOR}, 309, 0, 0, 5, 1, -11516\.2, -1648\.1, 41\.5,")
        self.assertIn("kGongFloor{ -11516.2f, -1648.1f, 41.5f,", self.logic)
        # The stock gong answers to the rework.
        self.assertIn(f"SET `ScriptName` = 'go_zg_gong_of_bethekk' WHERE `entry` = {GONG_STOCK};", self.sql)
        self.assertEqual(self._tune("kGongCooldownMs"), "120000")
        self.assertEqual(self._tune("kGongRevealMs"), "5000")


if __name__ == "__main__":
    unittest.main()
