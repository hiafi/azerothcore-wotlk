"""
Zul'Gurub build WP-D2, High Priest Venoxis: source/npcs/zul_gurub/venoxis.py (his columns, the cobra, serpent and
stalker 301410-301412, the spells 215500-215519), data/sql/updates/pending_db_world/rev_venoxis_zul_gurub.sql (his
texts, the four stock cobras' removal) and the C++ they must agree with (modules/mod-dungeon-bosses src/ZulGurub/
VenoxisLogic.h and boss_venoxis_rework.cpp).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_venoxis.py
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
DT_FILE = PACKAGE / "venoxis.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "ZulGurub"
LOGIC = MDB / "VenoxisLogic.h"
SCRIPT = MDB / "boss_venoxis_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_venoxis_zul_gurub.sql"

FIRST, COUNT = 215500, 20
SLICE = range(215500, 215570)
VENOXIS, COBRA, SERPENT, GROUND = 14507, 301410, 301411, 301412
EFFECT_SCHOOL_DAMAGE, EFFECT_DUMMY, EFFECT_APPLY_AURA, EFFECT_HEAL = 2, 3, 6, 10
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_PERIODIC_HEAL, AURA_TRANSFORM, AURA_MOD_DAMAGE_PERCENT_DONE = 3, 4, 8, 56, 79
SCHOOL_HOLY, SCHOOL_NATURE = 2, 8
IGNORE_CASTER_MODIFIERS, NO_REFLECTION, NO_REDIRECTION = 0x20000000, 0x80, 0x8
RESOLVE, REFFLAT, REFFLAT_PERIODIC = "spell_boss_mechanics_resolve", "spell_dungeon_refflat_damage", \
    "spell_dungeon_refflat_periodic"
REFFLAT_HITS = ("SPELL_VENOM_SPIT", "SPELL_HOLY_NOVA_HIT", "SPELL_POISON_NOVA_HIT", "SPELL_CONSECRATED_HIT")
RESOLVES = {"SPELL_HOLY_FIRE_HIT": SCHOOL_HOLY, "SPELL_POISON_CLOUD_TICK": SCHOOL_NATURE}


def _dt_constants() -> SimpleNamespace:
    """venoxis.py's top-level literal constants (the module itself only loads inside the registry)."""
    tree = ast.parse(DT_FILE.read_text(encoding="utf-8"))
    values = {}
    for node in tree.body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


vx = _dt_constants()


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


class VenoxisTest(unittest.TestCase):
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
        return self.spells[getattr(vx, name)]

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
                self.assertEqual(getattr(vx, name), spell_id)
        self.assertIn("NPC_COBRA       = kCreatureRange.first + 0,", self.logic)
        self.assertIn("NPC_SERPENT     = kCreatureRange.first + 1,", self.logic)
        self.assertIn("NPC_GROUND      = kCreatureRange.first + 2,", self.logic)
        self.assertEqual((vx.NPC_COBRA, vx.NPC_SERPENT, vx.NPC_GROUND), (COBRA, SERPENT, GROUND))
        self.assertEqual(id_blocks.out_of_reservation("zul_gurub", {"creature": [COBRA, SERPENT, GROUND]}), [])

    # --- the creatures ------------------------------------------------------------------------------------------------

    def test_venoxis_is_bound_to_the_rework(self):
        edit = self.edits[VENOXIS]
        self.assertEqual(edit["ScriptName"], "boss_venoxis_rework")
        self.assertEqual(edit["AIName"], "")
        self.assertNotIn("flags_extra", edit)             # s7 #1 B: INSTANCE_BIND stays
        self.assertIn(f"kHealthPerPlayer = {291000};", self.logic)
        self.assertIn(f"kHeroicHealthPerPlayer = {300000};", self.logic)

    def test_the_adds(self):
        for entry, name, display in ((COBRA, "Razzashi Cobra", visuals.DISPLAY_COBRA),
                                     (SERPENT, "Parasitic Serpent", visuals.DISPLAY_PARASITIC_SERPENT)):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual(row["name"], name)
                self.assertEqual(row["ScriptName"], vx.SCRIPT_ADD)
                self.assertEqual(int(row["faction"]), 28)
                self.assertEqual(int(row["minlevel"]), 60)
                self.assertEqual(int(row["lootid"]), 0)
                self.assertEqual(self.models[entry]["CreatureDisplayID"], display)
                self.assertIn(vx.SCRIPT_ADD, self.script)
        self.assertEqual(float(self.creatures[COBRA]["DamageModifier"]), vx.COBRA_DAMAGE_MODIFIER)
        self.assertEqual(int(self.creatures[COBRA]["rank"]), 1)
        ground = self.creatures[GROUND]
        self.assertTrue(int(ground["unit_flags"]) & 0x02000000)    # not selectable
        self.assertEqual(int(ground["faction"]), 14)
        self.assertIn("kCobraHealth = 60000;", self.logic)
        self.assertIn("kSerpentHealth = 15000;", self.logic)

    # --- the hits -----------------------------------------------------------------------------------------------------

    def test_percent_hits_use_the_kit_and_ignore_caster_modifiers(self):
        pct = {"SPELL_VENOM_SPIT": vx.SPIT_HUNDREDTHS, "SPELL_HOLY_NOVA_HIT": vx.NOVA_HUNDREDTHS,
               "SPELL_POISON_NOVA_HIT": vx.POISON_NOVA_HUNDREDTHS, "SPELL_CONSECRATED_HIT": vx.CONSECRATED_HUNDREDTHS}
        for name in REFFLAT_HITS:
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["effect1"]["type"], EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(_shown(spell["effect1"]), pct[name])
                self.assertIn((spell["id"], REFFLAT), self.scripts)
                raw = spell["raw_overrides"]
                self.assertTrue(raw["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)
                self.assertTrue(raw["AttributesEx"] & NO_REFLECTION and raw["AttributesEx"] & NO_REDIRECTION)
        # The C++ percents agree (hundredths = percent x 100).
        self.assertEqual(self._tune("kSpitPct"), f"{vx.SPIT_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kNovaPct"), f"{vx.NOVA_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kHeroicNovaPct"), f"{vx.NOVA_HEROIC_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kPoisonNovaPct"), f"{vx.POISON_NOVA_HUNDREDTHS // 100}.f")
        self.assertEqual(self._tune("kConsecratedPct"), f"{vx.CONSECRATED_HUNDREDTHS // 100}.f")
        # Heroic Holy Nova: 40% through EffectMiscValueB.
        self.assertEqual(self._spell("SPELL_HOLY_NOVA_HIT")["raw_overrides"]["EffectMiscValueB_1"],
                         vx.NOVA_HEROIC_HUNDREDTHS)

    def test_registry_hits_are_resolve_copies(self):
        for name, school in RESOLVES.items():
            with self.subTest(spell=name):
                spell = self._spell(name)
                self.assertEqual(spell["school"], school)
                self.assertIn((spell["id"], RESOLVE), self.scripts)
                self.assertIn(f".Spell({name})", self.script)
        self.assertEqual(self._tune("kFirePct"), "50.f")
        self.assertEqual(self._tune("kCloudPct"), "10.f")

    def test_nothing_is_kickable(self):
        for spell_id, spell in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(spell["raw_overrides"].get("InterruptFlags", 0)), 0)
        bar = self._spell("SPELL_HOLY_NOVA_BAR")
        self.assertEqual(bar["cast_time_ms"], vx.NOVA_CAST_MS)
        self.assertEqual(bar["school"], SCHOOL_HOLY)
        self.assertEqual(self._tune("kNovaCastMs"), str(vx.NOVA_CAST_MS))
        self.assertIn("SPELL_HOLY_NOVA_BAR, kBarCastFlags", self.script)

    # --- the auras ----------------------------------------------------------------------------------------------------

    def test_venom_stacks_ticks_and_is_a_poison(self):
        venom = self._spell("SPELL_VENOM")
        self.assertEqual(venom["dispel"], 4)
        self.assertEqual(venom["duration_ms"], -1)
        self.assertEqual(venom["effect1"]["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(venom["effect1"]["amplitude"], vx.VENOM_TICK_MS)
        self.assertEqual(_shown(venom["effect1"]), vx.VENOM_TICK_HUNDREDTHS)
        self.assertEqual(venom["raw_overrides"]["CumulativeAura"], vx.VENOM_MAX_STACKS)
        self.assertIn((venom["id"], REFFLAT_PERIODIC), self.scripts)
        self.assertIn((venom["id"], "spell_zg_venoxis_venom"), self.scripts)
        self.assertEqual(self._tune("kVenomTickMs"), str(vx.VENOM_TICK_MS))
        self.assertEqual(self._tune("kVenomMaxStacks"), str(vx.VENOM_MAX_STACKS))
        self.assertEqual(self._tune("kVenomTickPct"), f"{vx.VENOM_TICK_HUNDREDTHS // 100}.f")
        self.assertIn("RegisterSpellScript(spell_zg_venoxis_venom);", self.script)

    def test_caustic_fire(self):
        caustic = self._spell("SPELL_CAUSTIC_FIRE")
        self.assertEqual(caustic["dispel"], 0)
        self.assertEqual(caustic["duration_ms"], vx.CAUSTIC_MS)
        self.assertEqual(caustic["effect1"]["amplitude"], 1000)
        self.assertEqual(_shown(caustic["effect1"]), vx.CAUSTIC_TICK_HUNDREDTHS)
        self.assertIn((caustic["id"], REFFLAT_PERIODIC), self.scripts)
        self.assertIn((caustic["id"], "spell_zg_venoxis_caustic_fire"), self.scripts)
        self.assertEqual(self._tune("kCausticMs"), str(vx.CAUSTIC_MS))
        self.assertEqual(self._tune("kCausticTickPct"), f"{vx.CAUSTIC_TICK_HUNDREDTHS // 100}.f")

    def test_renew_is_magic_and_scripted(self):
        renew = self._spell("SPELL_RENEW")
        self.assertEqual(renew["dispel"], 1)
        self.assertEqual(renew["duration_ms"], vx.RENEW_MS)
        self.assertEqual(renew["effect1"]["apply_aura"], AURA_PERIODIC_HEAL)
        self.assertEqual(renew["effect1"]["amplitude"], vx.RENEW_TICK_MS)
        self.assertIn((renew["id"], "spell_zg_venoxis_renew"), self.scripts)
        self.assertEqual(vx.RENEW_MS // vx.RENEW_TICK_MS, int(self._tune("kRenewTicks")))
        self.assertIn("d.purges.emplace_back(kEntry, SPELL_RENEW, 1);", self.script)

    def test_the_snake_has_no_hidden_damage(self):
        form = self._spell("SPELL_SNAKE_FORM")
        self.assertEqual(form["effect1"]["apply_aura"], AURA_TRANSFORM)
        self.assertEqual(form["effect1"]["misc_value"], 14877)
        self.assertIsNone(form.get("effect2"))           # stock 23849's +75% damage done is gone

    def test_the_hard_enrage(self):
        enrage = self._spell("SPELL_HARD_ENRAGE")
        self.assertEqual(enrage["effect1"]["apply_aura"], AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(_shown(enrage["effect1"]), vx.ENRAGE_PCT)
        self.assertEqual(enrage["effect1"]["misc_value"], 127)
        self.assertEqual(self._tune("kEnragePct"), f"{vx.ENRAGE_PCT}.f")
        self.assertEqual(self._tune("kEnrageMs"), "390000")

    def test_the_heal_is_a_custom_value(self):
        heal = self._spell("SPELL_HOLY_NOVA_HEAL")
        self.assertEqual(heal["effect1"]["type"], EFFECT_HEAL)
        self.assertIn("CastCustomSpell(me, SPELL_HOLY_NOVA_HEAL", self.script)

    def test_the_mark_lasts_the_mark_and_the_landing(self):
        mark = self._spell("SPELL_HOLY_FIRE_MARK")
        self.assertEqual(mark["duration_ms"], vx.FIRE_MARK_MS)
        self.assertEqual(int(self._tune("kFireMarkMs")) + int(self._tune("kFireLandMs")), vx.FIRE_MARK_MS)
        self.assertEqual(mark["dispel"], 0)

    # --- the looks ----------------------------------------------------------------------------------------------------

    def test_the_looks_are_the_visuals_constants(self):
        looks = {"SPELL_VENOM": visuals.VX_VENOM_STATE, "SPELL_VENOM_SPIT": visuals.VX_VENOM_STATE,
                 "SPELL_HOLY_NOVA_BAR": visuals.VX_NOVA, "SPELL_HOLY_FIRE_MARK": visuals.VX_FIRE_MARK,
                 "SPELL_HOLY_FIRE_HIT": visuals.VX_FIRE, "SPELL_POISON_CLOUD_LOOK": visuals.VX_CLOUD,
                 "SPELL_SNAKE_FORM": visuals.VX_MOLT, "SPELL_POISON_NOVA": visuals.VX_POISON_NOVA,
                 "SPELL_CAUSTIC_FIRE": visuals.VX_CAUSTIC, "SPELL_CONSECRATED_LOOK": visuals.VX_CONSECRATED_ALT,
                 "SPELL_CONSECRATED_LOOK_8": visuals.VX_CONSECRATED, "SPELL_VENOM_SPILL": visuals.VX_SPILL}
        for name, visual in looks.items():
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)

    # --- the SQL rev --------------------------------------------------------------------------------------------------

    def test_the_rev_retires_the_stock_cobras(self):
        for guid in (52323, 52324, 52325, 52326):
            with self.subTest(guid=guid):
                self.assertIn(str(guid), self.sql)
        self.assertIn("DELETE FROM `creature` WHERE `id` = 11373 AND `guid` IN (52323, 52324, 52325, 52326)", self.sql)
        self.assertIn("DELETE FROM `linked_respawn`", self.sql)
        self.assertIn("DELETE FROM `creature_formations`", self.sql)

    def test_the_rev_texts(self):
        groups = {"TEXT_PULL": 3, "TEXT_HOLY_NOVA": 4, "TEXT_HOLY_FIRE": 5, "TEXT_SNAKE": 6, "TEXT_DEATH": 7,
                  "TEXT_HARD_ENRAGE": 8}
        for name, group in groups.items():
            with self.subTest(text=name):
                self.assertIn(f"{name}{' ' * (20 - len(name))}= {group},", self.logic)
                self.assertRegex(self.sql, rf"\(14507, {group}, 0, ")
        self.assertIn("10026", self.sql)       # the stock snake line's broadcast text
        self.assertIn("10460", self.sql)       # the stock death line's
        self.assertIn("`GroupID` BETWEEN 3 AND 8", self.sql)
        self.assertNotRegex(self.sql, r"`GroupID` (=|IN|BETWEEN) *\(?(1|2)\b")


if __name__ == "__main__":
    unittest.main()
