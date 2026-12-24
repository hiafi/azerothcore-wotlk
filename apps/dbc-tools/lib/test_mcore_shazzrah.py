"""
Molten Core build D5, Shazzrah: source/npcs/molten_core/shazzrah.py (spells 225240-225258, creatures 302295 and
302296, the binding of 12264) and data/sql/updates/pending_db_world/rev_shazzrah_molten_core.sql against the C++ they
must agree with (modules/mod-dungeon-bosses src/MoltenCore/ShazzrahLogic.h, boss_shazzrah_rework.cpp and
PortalPairs.h). The slices and the registered script names are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_shazzrah.py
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
from source.npcs.molten_core import _common as common  # noqa: E402
from source.npcs.molten_core import _visuals as visuals  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "molten_core"
FILE = PACKAGE / "shazzrah.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_shazzrah_molten_core.sql"

SPELLS = range(225240, 225259)
CREATURES = range(302295, 302297)
EFFECT_INTERRUPT_CAST = 68
AURA_DUMMY, AURA_ROOT, AURA_TRANSFORM, AURA_PACIFY_SILENCE, AURA_TAKEN = 4, 26, 56, 60, 87
AURA_IS_DEBUFF = 0x04000000
IS_CHANNELED = 0x4
NON_ATTACKABLE, NOT_SELECTABLE = 0x2, 0x02000000
ARCANE = 1 << 6

EMOTES = [
    common.boss_emote(0, "%s begins to gather the room's arcane power!"),
    common.boss_emote(1, "%s begins to pour a stream of missiles into a gate!"),
    common.boss_emote(2, "%s begins to hurl an orb into a gate!"),
    common.boss_emote(3, "%s begins to step through a gate!"),
    common.boss_emote(4, "%s begins to ward off every spell!"),
    common.boss_emote(5, "%s begins to swing the stream to the other gate!"),
]


def _constants() -> SimpleNamespace:
    """shazzrah.py's top-level literals (the module itself only loads inside the registry)."""
    values = {}
    for node in ast.parse(FILE.read_text(encoding="utf-8")).body:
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


def _statements(sql: str) -> list[str]:
    return [" ".join(s.split()) for s in re.sub(r"^--.*$", "", sql, flags=re.M).split(";\n") if s.strip()]


class ShazzrahDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.models = {int(e["CreatureID"]): int(e["CreatureDisplayID"]) for e in reg.creature_template_models
                      if int(e["CreatureID"]) in CREATURES}
        cls.logic = (MDB / "ShazzrahLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_shazzrah_rework.cpp").read_text(encoding="utf-8")
        cls.portals = (MDB / "PortalPairs.h").read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(dt, name)]

    def _raw(self, name: str) -> dict:
        return self._spell(name)["raw_overrides"]

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D5:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(sorted(ids.values()), sorted([*SPELLS, *CREATURES]))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                if name.startswith("SPELL_") and name != "SPELL_ENTER":     # the click's, by the rev
                    self.assertIn(name, self.cpp)
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertEqual(sorted(self.creatures), list(CREATURES))

    def test_the_bindings(self):
        self.assertIn("creature_template_columns(SHAZZRAH, **boss_binding(SHAZZRAH))", FILE.read_text(encoding="utf-8"))
        self.assertIn(f'kPortalScript[] = "{dt.SCRIPT_PORTAL}";', self.portals)
        self.assertEqual(self.creatures[dt.NPC_GATE]["ScriptName"], dt.SCRIPT_PORTAL)

    def test_a_portal_is_clicked_never_fought(self):
        gate = self.creatures[dt.NPC_GATE]
        self.assertEqual((int(gate["unit_flags"]), int(gate["faction"])), (0, 35))
        self.assertEqual(self.models[dt.NPC_GATE], visuals.SHA_CDI_PORTAL_BLUE)
        self.assertEqual(int(self.creatures[dt.NPC_UNSEEN]["unit_flags"]), NON_ATTACKABLE | NOT_SELECTABLE)
        self.assertEqual(self.models[dt.NPC_UNSEEN], visuals.CDI_INVISIBLE_STALKER)
        for row in self.creatures.values():
            self.assertEqual((float(row["DamageModifier"]), int(row["lootid"])), (0.0, 0))

    def test_the_hits_are_resolve_copies(self):
        hits = {"SPELL_EXPLOSION_HIT", "SPELL_TORRENT_HIT", "SPELL_PULSE_HIT", "SPELL_ORB_HIT", "SPELL_LAND_HIT",
                "SPELL_CURSE_BURST"}
        self.assertEqual({s for s, script in self.scripts if script == RESOLVE_SCRIPT},
                         {getattr(dt, name) for name in hits})
        # The curse doubles Arcane, so every hit of his must be it.
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row["school"]), ARCANE)

    def test_the_clocks(self):
        for name, constant in (("SPELL_COUNTER_LOCK", "kCounterLockMs"), ("SPELL_CURSE", "kCurseMs"),
                               ("SPELL_GROUNDING", "kWardMs"), ("SPELL_TRANSIT", "kTransitMs"),
                               ("SPELL_SHELTER", "kTransitMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), self._number(constant))
        for name, constant in (("SPELL_EXPLOSION_CAST", "kCastMs"), ("SPELL_COUNTER_CAST", "kCounterCastMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["cast_time_ms"]), self._number(constant))
        self.assertGreater(int(self._spell("SPELL_TRANSIT")["duration_ms"]), self._number("kCastMs"))
        self.assertGreater(int(self._spell("SPELL_ORB_MET")["duration_ms"]), self._number("kOrbMs"))
        self.assertEqual(self._raw("SPELL_ORB_FLIGHT")["Speed"], self._number("kOrbSpeed"))

    def test_no_kick_stops_him(self):
        for name in ("SPELL_EXPLOSION_CAST", "SPELL_COUNTER_CAST"):
            with self.subTest(spell=name):
                raw = self._raw(name)
                self.assertEqual((raw["InterruptFlags"], raw["PreventionType"], raw["DefenseType"]), (0, 0, 0))

    def test_the_dispels(self):
        dispels = {dt.SPELL_CURSE: 2, dt.SPELL_GROUNDING: 1}
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row.get("dispel") or 0), dispels.get(spell_id, 0))

    def test_the_percents(self):
        for name, constant, misc in (("SPELL_CURSE", "kCurseTakenPct", 64), ("SPELL_GROUNDING", "kWardTakenPct", 126)):
            with self.subTest(spell=name):
                effect = self._spell(name)["effect1"]
                self.assertEqual((effect["apply_aura"], _amount(effect), int(effect["misc_value"])),
                                 (AURA_TAKEN, self._number(constant), misc))
        # A purge takes a buff, a decurse a debuff.
        self.assertTrue(int(self._spell("SPELL_CURSE")["attributes"]) & AURA_IS_DEBUFF)
        self.assertFalse(int(self._spell("SPELL_GROUNDING")["attributes"]) & AURA_IS_DEBUFF)

    def test_the_transit(self):
        row = self._spell("SPELL_TRANSIT")
        self.assertEqual([row[f"effect{i}"]["apply_aura"] for i in (1, 2, 3)],
                         [AURA_ROOT, AURA_PACIFY_SILENCE, AURA_TRANSFORM])
        self.assertEqual(int(row["effect3"]["misc_value"]), dt.NPC_UNSEEN)
        shelter = self._spell("SPELL_SHELTER")["effect1"]
        self.assertEqual((shelter["apply_aura"], _amount(shelter), int(shelter["misc_value"])), (AURA_TAKEN, -100, 127))

    def test_the_lockout(self):
        self.assertEqual(int(self._spell("SPELL_COUNTER_LOCK")["effect1"]["type"]), EFFECT_INTERRUPT_CAST)

    def test_the_click_reaches_past_the_script(self):
        self.assertGreater(float(self._spell("SPELL_ENTER")["range_yards"]), self._number("kUseYd"))
        self.assertEqual(self._raw("SPELL_ENTER")["PreventionType"], 0)

    def test_every_targeted_spell_has_a_range(self):
        for spell_id, row in self.spells.items():
            if int(row["effect1"].get("implicit_target_a") or 0) in (common.TARGET_UNIT_TARGET_ANY, 6):
                with self.subTest(spell=spell_id):
                    self.assertGreater(float(row["range_yards"]), 0)

    def test_the_rev(self):
        texts = common.creature_text_sql(dt.SHAZZRAH, EMOTES, "Molten Core D5 Shazzrah")
        self.assertIn(texts, self.sql)
        self.assertEqual(_statements(self.sql.replace(texts, "")), [
            f"DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = {dt.NPC_GATE}",
            "INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES "
            f"({dt.NPC_GATE}, {dt.SPELL_ENTER}, 1, 0)"])
        for group, name in enumerate(("EMOTE_EXPLOSION", "EMOTE_TORRENT", "EMOTE_ORB", "EMOTE_GATE", "EMOTE_COUNTER",
                                      "EMOTE_SWING")):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")

    def test_the_looks(self):
        for name, visual in (("SPELL_EXPLOSION_CAST", visuals.SHA_SV_EXPLOSION),
                             ("SPELL_NOVA_LOOK", visuals.SHA_SV_EXPLOSION), ("SPELL_BEAM", visuals.SHA_SV_BEAM),
                             ("SPELL_ORB_FLIGHT", visuals.SHA_SV_ORB_MISSILE),
                             ("SPELL_ORB_HIT", visuals.SHA_SV_ORB_IMPACT), ("SPELL_GATE_LOOK", visuals.SHA_SV_GATE),
                             ("SPELL_COUNTER_LOCK", visuals.SHA_SV_COUNTERSPELL),
                             ("SPELL_CURSE", visuals.SHA_SV_CURSE),
                             ("SPELL_GROUNDING", visuals.SHA_SV_MAGIC_GROUNDING)):
            with self.subTest(spell=name):
                self.assertEqual(self._raw(name)["SpellVisualID_1"], visual)
        self.assertTrue(self._raw("SPELL_BEAM")["AttributesEx"] & IS_CHANNELED)
        self.assertEqual(self._spell("SPELL_BEAM")["effect1"]["apply_aura"], AURA_DUMMY)
        kit = (MDB / "MoltenCoreKitIds.h").read_text(encoding="utf-8")
        for constant, display in (("kDisplayPortalBlue", visuals.SHA_CDI_PORTAL_BLUE),
                                  ("kDisplayPortalGold", visuals.SHA_CDI_PORTAL_GOLD)):
            self.assertRegex(kit, rf"\b{constant} = {display};")


if __name__ == "__main__":
    unittest.main()
