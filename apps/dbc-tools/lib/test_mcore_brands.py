"""
Molten Core build WP KT-MC: source/npcs/molten_core/brands.py (spells 224820-224844, creatures 302254-302258) and
data/sql/updates/pending_db_world/rev_brands_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/MoltenCoreKitIds.h, BrandsLogic.h, MoltenCoreKit.h, the .cpp files).

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_brands.py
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
from lib.dsl.dungeon_kit import RESOLVE_SCRIPT  # noqa: E402
from source.npcs.molten_core import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "molten_core"
DT_FILE = PACKAGE / "brands.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_brands_molten_core.sql"

SPELLS = range(224820, 224845)
CREATURES = range(302254, 302259)
AURA_DUMMY, AURA_HEALING_PCT, AURA_TAKEN = 4, 118, 87
AURA_MELEE_HASTE, AURA_CAST_SPEED, AURA_DONE = 138, 65, 79
CHANNELED, NON_ATTACKABLE, NOT_SELECTABLE = 0x4, 0x2, 0x02000000
MOVES_WHILE_CHANNELING = 0x1     # AttributesEx5, SPELL_ATTR5_ALLOW_ACTION_DURING_CHANNEL
CHANGE_MAP = 0x00080000
FIRE, ARCANE = 1 << 2, 1 << 6


def _constants() -> SimpleNamespace:
    """brands.py's top-level literals (the module itself only loads inside the registry)."""
    values = {}
    for node in ast.parse(DT_FILE.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


dt = _constants()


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


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides") or 0)


class MoltenCoreBrandsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models
                      if int(e["CreatureID"]) in CREATURES}
        cls.ids_h = (MDB / "MoltenCoreKitIds.h").read_text(encoding="utf-8")
        cls.logic = (MDB / "BrandsLogic.h").read_text(encoding="utf-8")
        cls.kit_logic = (MDB / "MoltenCoreKitLogic.h").read_text(encoding="utf-8")
        cls.kit_h = (MDB / "MoltenCoreKit.h").read_text(encoding="utf-8")
        cls.cpp = "".join((MDB / f).read_text(encoding="utf-8")
                          for f in ("Brands.cpp", "MoltenCoreKit.cpp", "Trash.cpp"))
        cls.sql = SQL.read_text(encoding="utf-8")

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(dt, name)]

    def _number(self, name: str, text: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", text)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    # --- ids

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+),", self.ids_h)}
        self.assertEqual(sorted(ids.values()), sorted([*SPELLS, *CREATURES]))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertEqual(sorted(self.creatures), list(CREATURES))
        self.assertEqual(id_blocks.out_of_reservation(
            "molten_core", {"spell": list(SPELLS), "creature": list(CREATURES)}), [])

    # --- creatures

    def test_the_scripts_are_registered(self):
        named = {entry: row["ScriptName"] for entry, row in self.creatures.items() if row.get("ScriptName")}
        self.assertEqual(named, {dt.NPC_BRAND_FIRESWORN: dt.SCRIPT_FIRESWORN, dt.NPC_PACK_OWNER: dt.SCRIPT_PACK_OWNER})
        for script in (dt.SCRIPT_FIRESWORN, dt.SCRIPT_PACK_OWNER):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.cpp)
            self.assertIn(f'"{script}"', self.ids_h)
        self.assertIn((dt.SPELL_BRAND_CURSE, dt.SCRIPT_CURSE), self.scripts)
        self.assertIn(f"RegisterSpellScript({dt.SCRIPT_CURSE})", self.cpp)

    def test_who_can_be_targeted(self):
        for entry in (dt.NPC_KIT_STALKER, dt.NPC_PACK_OWNER, dt.NPC_BRAND_PORTAL):
            with self.subTest(entry=entry):
                self.assertEqual(int(self.creatures[entry]["unit_flags"]), NON_ATTACKABLE | NOT_SELECTABLE)
        for entry in (dt.NPC_BRAND_FIRESWORN, dt.NPC_BRAND_STANDARD):
            with self.subTest(entry=entry):
                self.assertEqual(int(self.creatures[entry]["unit_flags"]), 0)
        self.assertEqual(int(self.creatures[dt.NPC_BRAND_STANDARD]["faction"]), 35)     # clicked, never attacked
        for row in self.creatures.values():
            self.assertEqual(float(row["DamageModifier"]), 0.0)
            self.assertEqual(int(row["lootid"]), 0)

    def test_the_displays(self):
        shown = {entry: int(row["CreatureDisplayID"]) for entry, row in self.models.items()}
        self.assertEqual(shown, {
            dt.NPC_KIT_STALKER: visuals.CDI_INVISIBLE_STALKER, dt.NPC_PACK_OWNER: visuals.CDI_INVISIBLE_STALKER,
            dt.NPC_BRAND_FIRESWORN: visuals.GAR_CDI_FIRESWORN, dt.NPC_BRAND_STANDARD: visuals.BRAND_CDI_KORO_STANDARD,
            dt.NPC_BRAND_PORTAL: visuals.BRAND_CDI_MAZJ_PORTAL_BLUE,
        })
        self.assertEqual(self._number("kDisplayPortalBlue", self.ids_h), visuals.BRAND_CDI_MAZJ_PORTAL_BLUE)
        self.assertEqual(self._number("kDisplayPortalGold", self.ids_h), visuals.BRAND_CDI_MAZJ_PORTAL_GOLD)

    # --- spells

    def test_the_hits_are_resolve_copies(self):
        hits = {"SPELL_BRAND_KINDLING_BURN": FIRE, "SPELL_BRAND_FIRESWORN_BURST": FIRE, "SPELL_BRAND_BOMB_BLAST": FIRE,
                "SPELL_BRAND_BOMB_SELF": FIRE, "SPELL_BRAND_GATE_BURST": ARCANE, "SPELL_BRAND_SPEAR_HIT": FIRE,
                "SPELL_BRAND_STANDARD_BURN": FIRE, "SPELL_BRAND_SPEAR_PULL_HIT": FIRE, "SPELL_BRAND_CHAIN_HIT": FIRE}
        for name, school in hits.items():
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
                self.assertIn((getattr(dt, name), RESOLVE_SCRIPT), self.scripts)
                self.assertIn(name, self.cpp)
        self.assertEqual({s for s, script in self.scripts if script == RESOLVE_SCRIPT},
                         {getattr(dt, name) for name in hits})

    def test_the_clocks(self):
        for name, ms, constant, text in (
                ("SPELL_BRAND_KINDLING_MARK", dt.KINDLING_MARK_MS, "kKressMarkMs", self.logic),
                ("SPELL_BRAND_BOMB", dt.BOMB_MS, "kZethFuseMs", self.logic),
                ("SPELL_BRAND_GATE_MARK", dt.GATE_MARK_MS, "kMazjMarkMs", self.logic),
                ("SPELL_BRAND_CHAIN_BOND", dt.CHAIN_MS, "kTheriLifeMs", self.logic),
                ("SPELL_FIRESWORN_CHANNEL", dt.FIRESWORN_CHANNEL_MS, "channelMs", self.kit_logic),
                ("SPELL_FIRESWORN_KNEEL", dt.FIRESWORN_KNEEL_MS, "kneelMs", self.kit_logic),
                ("SPELL_BRAND_INSPIRE", dt.INSPIRE_MS, "inspireLingerMs", self.kit_h)):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), ms)
                self.assertEqual(self._number(constant, text), ms)
        self.assertEqual(int(self._spell("SPELL_BRAND_PIERCED")["duration_ms"]), 10000)

    def test_the_curse(self):
        curse = self._spell("SPELL_BRAND_CURSE")
        self.assertEqual(int(curse["dispel"]), 2)
        self.assertEqual(curse["effect1"]["apply_aura"], AURA_HEALING_PCT)
        self.assertEqual(_amount(curse["effect1"]), self._number("kMohnHealingPct", self.logic))
        self.assertEqual(curse["raw_overrides"]["CumulativeAura"], self._number("kMohnCap", self.logic))
        self.assertGreater(int(curse["duration_ms"]), 0)                    # it must run out if a script ever fails
        self.assertTrue(curse["raw_overrides"]["AuraInterruptFlags"] & CHANGE_MAP)

    def test_nothing_else_can_be_dispelled(self):
        for spell_id, row in self.spells.items():
            if spell_id != dt.SPELL_BRAND_CURSE:
                with self.subTest(spell=spell_id):
                    self.assertFalse(int(row.get("dispel") or 0))

    def test_inspire_and_pierced(self):
        inspire = self._spell("SPELL_BRAND_INSPIRE")
        self.assertEqual([(e["apply_aura"], _amount(e)) for e in (inspire["effect1"], inspire["effect2"],
                                                                 inspire["effect3"])],
                         [(AURA_MELEE_HASTE, 100), (AURA_CAST_SPEED, 100), (AURA_DONE, 25)])
        pierced = self._spell("SPELL_BRAND_PIERCED")
        self.assertEqual((pierced["effect1"]["apply_aura"], _amount(pierced["effect1"])), (AURA_TAKEN, 10))
        self.assertIn("spear.piercedMax = 1;", self.cpp)

    def test_the_click(self):
        pull = self._spell("SPELL_BRAND_SPEAR_PULL")
        self.assertEqual(int(pull["cast_time_ms"]), self._number("pullMs", self.kit_h))
        self.assertEqual(pull["effect1"]["apply_aura"], AURA_DUMMY)         # the marker the job polls
        self.assertEqual(pull["raw_overrides"]["InterruptFlags"], 13)
        code = re.sub(r"^--.*$", "", self.sql, flags=re.M)
        self.assertEqual([" ".join(s.split()) for s in code.split(";") if s.strip()], [
            f"DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = {dt.NPC_BRAND_STANDARD}",
            "INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES "
            f"({dt.NPC_BRAND_STANDARD}, {dt.SPELL_BRAND_SPEAR_PULL}, 1, 0)"])

    def test_the_looks(self):
        for name, visual in (("SPELL_POOL_LOOK", visuals.BRAND_SV_KRESS_POOL),
                             ("SPELL_BRAND_CURSE", visuals.BRAND_SV_MOHN_CURSE),
                             ("SPELL_FIRESWORN_RISE", visuals.BRAND_SV_BLAZ_SPAWN),
                             ("SPELL_FIRESWORN_CHANNEL", visuals.GAR_SV_SELF_DESTRUCT),
                             ("SPELL_FIRESWORN_KNEEL", visuals.GAR_SV_KNEEL),
                             ("SPELL_BRAND_BOMB", visuals.BRAND_SV_ZETH_BOMB),
                             ("SPELL_SPEAR_FLIGHT", visuals.BRAND_SV_KORO_SPEAR),
                             ("SPELL_CHAIN_LOOK", visuals.BRAND_SV_THERI_CHAIN),
                             ("SPELL_CHAIN_LOOK_COLD", dt._SV_CHAIN_COLD)):
            with self.subTest(spell=name):
                self.assertEqual(self._spell(name)["raw_overrides"]["SpellVisualID_1"], visual)
        for name in ("SPELL_CHAIN_LOOK", "SPELL_CHAIN_LOOK_COLD", "SPELL_FIRESWORN_CHANNEL"):
            self.assertTrue(self._spell(name)["raw_overrides"]["AttributesEx"] & CHANNELED)
        # The chain's caster follows its unit while it channels, or the line stays where it was cast.
        for name in ("SPELL_CHAIN_LOOK", "SPELL_CHAIN_LOOK_COLD"):
            self.assertEqual(self._spell(name)["raw_overrides"]["AttributesEx5"], MOVES_WHILE_CHANNELING)
        self.assertEqual(self._spell("SPELL_SPEAR_FLIGHT")["raw_overrides"]["Speed"],
                         self._number("flightSpeed", self.kit_h))


if __name__ == "__main__":
    unittest.main()
