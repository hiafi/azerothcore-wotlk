"""
Molten Core build D1, Lucifron: source/npcs/molten_core/lucifron.py (spells 224900-224925, creatures 302265-302268) and
data/sql/updates/pending_db_world/rev_lucifron_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/LucifronLogic.h, boss_lucifron_rework.cpp). Reads files only, so it passes
before and after a write run. The slices and the shared rules are lib/test_mcore_npcs.py's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_lucifron.py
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
FILE = PACKAGE / "lucifron.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lucifron_molten_core.sql"

SPELLS = range(224900, 224926)
CREATURES = range(302265, 302269)
DUMMY, PERIODIC_HEAL, STUN, SLOW, DONE, TAKEN, MELEE_HASTE = 4, 8, 12, 33, 79, 87, 138
MAGIC, CURSE = 1, 2
FIRE, SHADOW, PHYSICAL, HOLY = 1 << 2, 1 << 5, 1 << 0, 1 << 1
IGNORE_CASTER_MODIFIERS, CHANGE_MAP, KICKABLE = 0x20000000, 0x00080000, 0x4

LINES = [
    common.boss_emote(0, "%s begins to weave a curse over the raid!"),
    common.boss_emote(1, "%s begins to send his captives against the raid!"),
    common.boss_emote(2, "%s begins to bind his captives anew!"),
    common.boss_emote(3, "%s begins to loose a hunter on the cursed!"),
]


def _constants() -> SimpleNamespace:
    """lucifron.py's top-level literals (the module itself only loads inside the registry)."""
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


class LucifronDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.edits = {int(e["entry"]): e for e in reg.creature_template_edits}
        cls.models = {int(e["CreatureID"]): int(e["CreatureDisplayID"]) for e in reg.creature_template_models
                      if int(e["CreatureID"]) in CREATURES}
        cls.logic = (MDB / "LucifronLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_lucifron_rework.cpp").read_text(encoding="utf-8")
        cls.sql = SQL.read_text(encoding="utf-8")

    def _spell(self, name: str) -> dict:
        return self.spells[getattr(dt, name)]

    def _raw(self, name: str) -> dict:
        return self._spell(name)["raw_overrides"]

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _effects(self, name: str) -> list[dict]:
        entry = self._spell(name)
        return [entry[k] for k in ("effect1", "effect2", "effect3") if entry.get(k)]

    def _auras(self, name: str) -> list[tuple[int, int]]:
        return [(int(e["apply_aura"]), _amount(e)) for e in self._effects(name) if e.get("apply_aura")]

    # --- ids and creatures

    def test_the_file_names_its_owner(self):
        self.assertIn("Molten Core build D1:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(sorted(ids.values()), sorted([*SPELLS, *CREATURES]))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertEqual(sorted(self.creatures), list(CREATURES))

    def test_every_spell_is_used(self):
        for name in re.findall(r"\b(SPELL_[A-Z_]+)\s*=", self.logic):
            with self.subTest(name=name):
                self.assertRegex(self.cpp, rf"\b{name}\b")

    def test_the_bindings(self):
        boss = self.edits[dt.LUCIFRON]
        self.assertEqual((boss["ScriptName"], boss["AIName"]), ("boss_lucifron_rework", ""))
        self.assertEqual(self.edits[dt.PROTECTOR]["AIName"], "")
        self.assertIn(f'kCaptiveScript[] = "{dt.SCRIPT_CAPTIVE}"', self.logic)
        for script in ("boss_lucifron_rework", dt.SCRIPT_CAPTIVE):
            self.assertRegex(self.cpp, rf"(?m)^\s*RegisterDungeonReworkCreatureAI\({script},")

    def test_the_captives(self):
        self.assertEqual(self.models, {dt.NPC_CAPTIVE_WARRIOR: 1504, dt.NPC_CAPTIVE_MAGE: 3292,
                                       dt.NPC_CAPTIVE_PRIEST: 1495, dt.NPC_CAPTIVE_ROGUE: 5907})
        for entry in CREATURES:
            row = self.creatures[entry]
            with self.subTest(entry=entry):
                self.assertEqual(row["ScriptName"], dt.SCRIPT_CAPTIVE)
                self.assertEqual(int(row["type"]), common.TYPE_HUMANOID)
                self.assertEqual(int(row["unit_flags"]), 0)     # the script flags the kneeling ones
                self.assertEqual(int(row["flags_extra"]), 0x06000040)
                self.assertEqual((int(row["lootid"]), int(row["RegenHealth"])), (0, 0))
        still = {dt.NPC_CAPTIVE_MAGE, dt.NPC_CAPTIVE_PRIEST}
        self.assertEqual({e for e in CREATURES if float(self.creatures[e]["DamageModifier"]) == 0.0}, still)

    # --- spells

    def test_only_the_registry_hits_are_resolve_copies(self):
        hits = {"SPELL_LEAP_HIT": PHYSICAL, "SPELL_FLAMESTRIKE_HIT": FIRE, "SPELL_FLAMESTRIKE_BURN": FIRE}
        for name, school in hits.items():
            self.assertEqual(int(self._spell(name)["school"]), school, name)
        self.assertEqual(self.scripts, {(getattr(dt, n), RESOLVE_SCRIPT) for n in hits})

    def test_the_script_amounts(self):
        for name, school in (("SPELL_DOOM_HIT", SHADOW), ("SPELL_SHADOW_SHOCK", SHADOW), ("SPELL_AMBUSH", PHYSICAL),
                             ("SPELL_THUNDER_CLAP_HIT", PHYSICAL), ("SPELL_HEAL_AMOUNT", HOLY), ("SPELL_RENEW", HOLY)):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
                self.assertEqual(_amount(self._effects(name)[0]), 0)
                self.assertTrue(int(self._raw(name)["AttributesEx3"]) & IGNORE_CASTER_MODIFIERS)

    def test_the_dispels(self):
        curses = {"SPELL_CURSE_OF_DOOM", "SPELL_CURSE_OF_ELEMENTS", "SPELL_CURSE_OF_ELEMENTS_TANK",
                  "SPELL_CURSE_OF_EXHAUSTION", "SPELL_CURSE_OF_RECKLESSNESS"}
        want = {**{getattr(dt, n): CURSE for n in curses}, dt.SPELL_RENEW: MAGIC}
        self.assertEqual({i: int(s["dispel"]) for i, s in self.spells.items() if int(s.get("dispel") or 0)}, want)
        for name in curses:
            self.assertEqual(int(self._raw(name)["AuraInterruptFlags"]), CHANGE_MAP, name)

    def test_the_auras(self):
        self.assertEqual(self._auras("SPELL_WEAKNESS"), [(TAKEN, self._number("kWeaknessPct"))])
        self.assertEqual(int(self._raw("SPELL_WEAKNESS")["CumulativeAura"]), self._number("kWeaknessMax"))
        self.assertEqual(self._auras("SPELL_CURSE_OF_EXHAUSTION"), [(SLOW, -self._number("kExhaustionPct"))])
        reckless = self._number("kRecklessPct")
        self.assertEqual(self._auras("SPELL_CURSE_OF_RECKLESSNESS"), [(DONE, reckless), (TAKEN, reckless)])
        self.assertEqual(self._auras("SPELL_EMPOWERED"), [(DONE, 100 * self._number("kEmpowerFactor") - 100)])
        self.assertEqual(self._auras("SPELL_THUNDER_CLAP_HIT"), [(MELEE_HASTE, -self._number("kClapSlowPct"))])
        self.assertEqual(self._auras("SPELL_KNOCKDOWN"), [(STUN, 0)])
        self.assertEqual(self._auras("SPELL_RENEW"), [(PERIODIC_HEAL, 0)])
        for name in ("SPELL_CURSE_OF_DOOM", "SPELL_CURSE_OF_ELEMENTS", "SPELL_CURSE_OF_ELEMENTS_TANK", "SPELL_BOUND",
                     "SPELL_HUNTED", "SPELL_FLAMESTRIKE_GROUND"):
            self.assertEqual([aura for aura, _ in self._auras(name)], [DUMMY], name)

    def test_the_marks_end_with_the_map(self):
        """The core drops these at a logout, before it saves, and at a login: a mark without an end cannot stay."""
        for name in ("SPELL_CURSE_OF_DOOM", "SPELL_CURSE_OF_ELEMENTS", "SPELL_WEAKNESS", "SPELL_CURSE_OF_EXHAUSTION",
                     "SPELL_CURSE_OF_RECKLESSNESS", "SPELL_HUNTED"):
            self.assertTrue(self._raw(name)["AuraInterruptFlags"] & 0x00080000, name)

    def test_inspire_reaches_every_hit(self):
        """R-1-3 m-4: no percent hit reads the brand's aura (HANDOFF 3.5 rule 3)."""
        brands = (PACKAGE / "brands.py").read_text(encoding="utf-8")
        self.assertEqual(self._number("kInspiredPct"),
                         int(re.search(r"^INSPIRE_DAMAGE_PCT = (\d+)", brands, re.M).group(1)))
        self.assertEqual(self.cpp.count("HitPct("), self.cpp.count("HitPct(Tune::"))
        for call in re.findall(r"HitPct\(Tune::.*?;", self.cpp):
            self.assertRegex(call, "[Ii]nspired")
        for call in re.findall(r"Hit\((?:me|warrior|rogue), .*?;", self.cpp):
            self.assertRegex(call, r"HitPct\(|, pct\);")

    def test_the_clocks(self):
        self.assertEqual(int(self._spell("SPELL_CURSE_OF_DOOM")["duration_ms"]),
                         self._number("kDoomMs") + self._number("kDoomSlackMs"))
        for name, constant in (("SPELL_CURSE_OF_ELEMENTS", "kCurseMs"), ("SPELL_CURSE_OF_ELEMENTS_TANK", "kCurseMs"),
                               ("SPELL_CURSE_OF_EXHAUSTION", "kCurseMs"), ("SPELL_CURSE_OF_RECKLESSNESS", "kCurseMs"),
                               ("SPELL_KNOCKDOWN", "kKnockdownMs"), ("SPELL_THUNDER_CLAP_HIT", "kClapSlowMs"),
                               ("SPELL_RENEW", "kRenewMs")):
            self.assertEqual(int(self._spell(name)["duration_ms"]), self._number(constant), name)
        self.assertGreater(int(self._spell("SPELL_WEAKNESS")["duration_ms"]), self._number("kCurseMs"))
        for name in ("SPELL_BOUND", "SPELL_EMPOWERED", "SPELL_HUNTED", "SPELL_FLAMESTRIKE_GROUND"):
            self.assertEqual(int(self._spell(name)["duration_ms"]), -1, name)
        self.assertEqual(int(self._effects("SPELL_RENEW")[0]["amplitude"]), self._number("kRenewTickMs"))
        self.assertEqual(int(self._spell("SPELL_FLAMESTRIKE")["cast_time_ms"]), self._number("kStrikeCastMs"))
        self.assertEqual(int(self._spell("SPELL_HEAL")["cast_time_ms"]), self._number("kHealCastMs"))

    def test_the_heal_is_the_only_interrupt(self):
        casts = {i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)}
        self.assertEqual(casts, {dt.SPELL_FLAMESTRIKE, dt.SPELL_HEAL})
        self.assertTrue(int(self._raw("SPELL_HEAL")["InterruptFlags"]) & KICKABLE)
        self.assertEqual(int(self._raw("SPELL_HEAL")["PreventionType"]), 1)
        self.assertEqual(int(self._raw("SPELL_FLAMESTRIKE")["InterruptFlags"]), 0)
        self.assertEqual(int(self._raw("SPELL_FLAMESTRIKE")["PreventionType"]), 0)

    def test_the_looks(self):
        for name, visual in (("SPELL_CURSE_OF_DOOM", visuals.LUC_SV_DOOM), ("SPELL_BOUND", visuals.LUC_SV_KNEEL),
                             ("SPELL_CURSE_OF_ELEMENTS", visuals.LUC_SV_CURSE), ("SPELL_LEAP", visuals.LUC_SV_LEAP),
                             ("SPELL_FLAMESTRIKE_GROUND", visuals.LUC_SV_FLAMESTRIKE),
                             ("SPELL_HUNTED", visuals.BRAND_SV_MARKER_YELLOW)):
            self.assertEqual(int(self._raw(name)["SpellVisualID_1"]), visual, name)

    # --- the rev

    def test_the_texts(self):
        self.assertIn(common.creature_text_sql(dt.LUCIFRON, LINES, "Molten Core D1: Lucifron"), self.sql)
        groups = {int(v) for v in re.findall(r"\bEMOTE_[A-Z_]+\s*=\s*(\d+),", self.logic)}
        self.assertEqual(groups, {line["group"] for line in LINES})

    def test_the_protectors_and_the_patrol_go(self):
        for statement in (
                "DELETE FROM `creature` WHERE `guid` IN (56606, 56607) AND `id` = 12119;",
                "DELETE FROM `creature_addon` WHERE `guid` IN (56606, 56607);",
                "DELETE FROM `smart_scripts` WHERE `entryorguid` = 12119 AND `source_type` = 0;",
                "DELETE FROM `creature_formations` WHERE `leaderGUID` = 56605 AND `memberGUID` IN (56605, 56606, "
                "56607);",
                "UPDATE `creature_addon` SET `path_id` = 0 WHERE `guid` = 56605;",
                "DELETE FROM `waypoint_data` WHERE `id` = 566050;"):
            self.assertIn(statement, self.sql)
        code = "\n".join(line for line in self.sql.splitlines() if not line.startswith("--"))
        self.assertEqual(len(re.findall(r"(?m)^INSERT INTO", code)), 1)


if __name__ == "__main__":
    unittest.main()
