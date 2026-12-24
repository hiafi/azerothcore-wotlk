"""
Molten Core build D7, Sulfuron Harbinger: source/npcs/molten_core/sulfuron.py (spells 225400-225424, creatures
302320-302323, the bindings of 12098 and 11662) and data/sql/updates/pending_db_world/rev_sulfuron_molten_core.sql
against the C++ they must agree with (modules/mod-dungeon-bosses src/MoltenCore/SulfuronLogic.h and
boss_sulfuron_rework.cpp). The slices and the registered script names are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_sulfuron.py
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
FILE = PACKAGE / "sulfuron.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_sulfuron_molten_core.sql"

SPELLS = range(225400, 225425)
CREATURES = range(302320, 302324)
AURA_PERIODIC, AURA_DUMMY, AURA_CAST_SPEED, AURA_DONE, AURA_TAKEN = 3, 4, 65, 79, 87
AURA_HEALING_PCT, AURA_MELEE_HASTE = 118, 138
EFFECT_HEAL = 10
NON_ATTACKABLE, NOT_SELECTABLE = 0x2, 0x02000000
IGNORE_CASTER_MODIFIERS = 0x20000000
NORMAL, FIRE, SHADOW = 1, 1 << 2, 1 << 5

EMOTES = [
    common.boss_emote(0, "%s begins to hurl a flaming spear!"),
    common.boss_emote(1, "%s begins to raise his spear!"),
    common.boss_emote(2, "%s begins to rally the flamewakers!"),
    common.boss_emote(3, "%s begins to turn on his own guard!"),
    common.boss_emote(4, "%s begins to shake the spears loose!"),
]


def _constants() -> SimpleNamespace:
    """sulfuron.py's top-level literals (the module itself only loads inside the registry)."""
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


class SulfuronDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SPELLS}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.models = {int(e["CreatureID"]): int(e["CreatureDisplayID"]) for e in reg.creature_template_models
                      if int(e["CreatureID"]) in CREATURES}
        cls.logic = (MDB / "SulfuronLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_sulfuron_rework.cpp").read_text(encoding="utf-8")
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
        self.assertIn("Molten Core build D7:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        self.assertEqual(ids.pop("SPELL_STOCK_DARK_STRIKE"), 19777)
        self.assertEqual(sorted(ids.values()), sorted([*SPELLS, *CREATURES]))
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                if name.startswith("SPELL_"):
                    self.assertIn(name, self.cpp)       # every spell is used
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertEqual(sorted(self.creatures), list(CREATURES))

    def test_the_bindings(self):
        self.assertIn(f"RegisterDungeonReworkCreatureAI({dt.SCRIPT_PRIEST},", self.cpp)
        source = FILE.read_text(encoding="utf-8")
        self.assertIn("creature_template_columns(SULFURON, **boss_binding(SULFURON))", source)
        self.assertIn("creature_template_columns(FLAMEWAKER_PRIEST, **add_binding(SCRIPT_PRIEST))", source)

    def test_the_standards_are_clicked_never_fought(self):
        for entry in (dt.NPC_STANDARD_FIRE, dt.NPC_STANDARD_SHADOW, dt.NPC_STANDARD_FORCE):
            with self.subTest(entry=entry):
                row = self.creatures[entry]
                self.assertEqual((int(row["unit_flags"]), int(row["faction"])), (0, 35))
                self.assertEqual(self.models[entry], visuals.SUL_CDI_STANDARD)
        self.assertEqual(int(self.creatures[dt.NPC_FORCE_GROUND]["unit_flags"]), NON_ATTACKABLE | NOT_SELECTABLE)
        self.assertEqual(self.models[dt.NPC_FORCE_GROUND], visuals.SUL_CDI_FORCE_GROUND)
        for row in self.creatures.values():
            self.assertEqual((float(row["DamageModifier"]), int(row["lootid"])), (0.0, 0))

    def test_the_hits_are_resolve_copies(self):
        hits = {"SPELL_SPEAR_HIT": FIRE, "SPELL_STANDARD_BURN": FIRE, "SPELL_PULL_HIT": FIRE,
                "SPELL_SHOUT_HIT": NORMAL, "SPELL_HAND_HIT": FIRE, "SPELL_IMPALE_HIT": NORMAL}
        for name, school in hits.items():
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
        self.assertEqual({s for s, script in self.scripts if script == RESOLVE_SCRIPT},
                         {getattr(dt, name) for name in hits})

    def test_the_clocks(self):
        for name, constant in (("SPELL_INSPIRED", "kInspireLingerMs"), ("SPELL_PIERCED_PRIEST", "kPiercedMs"),
                               ("SPELL_PIERCED_HIM", "kPiercedMs"), ("SPELL_PAIN", "kPainMs"),
                               ("SPELL_IMPALED", "kImpaledMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["duration_ms"]), self._number(constant))
        for name, constant in (("SPELL_PULL", "kPullMs"), ("SPELL_SHOUT_CAST", "kShoutCastMs"),
                               ("SPELL_HAND_CAST", "kHandCastMs"), ("SPELL_DARK_MENDING", "kMendCastMs"),
                               ("SPELL_IMPALE_CAST", "kImpaleCastMs")):
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["cast_time_ms"]), self._number(constant))
        # A lodged spear's auras outlast it: the script takes them off.
        for name in ("SPELL_PIERCED_PRIEST_H", "SPELL_SHADOWED", "SPELL_FORCED", "SPELL_VOICE_BOUND"):
            self.assertGreater(int(self._spell(name)["duration_ms"]), 3 * self._number("kLodgedMs"))

    def test_cast_speed_reaches_dark_mending_only(self):
        # WorldObject::ModSpellCastTime: only DefenseType Magic follows the cast speed.
        self.assertEqual(self._raw("SPELL_DARK_MENDING")["DefenseType"], 1)
        for name in ("SPELL_SHOUT_CAST", "SPELL_HAND_CAST", "SPELL_IMPALE_CAST", "SPELL_PULL"):
            with self.subTest(spell=name):
                self.assertEqual(self._raw(name)["DefenseType"], 0)

    def test_the_kick(self):
        mend = self._spell("SPELL_DARK_MENDING")
        self.assertEqual(int(mend["effect1"]["type"]), EFFECT_HEAL)
        self.assertEqual((mend["raw_overrides"]["InterruptFlags"], mend["raw_overrides"]["PreventionType"]), (15, 1))
        for name in ("SPELL_SHOUT_CAST", "SPELL_HAND_CAST", "SPELL_IMPALE_CAST"):
            with self.subTest(spell=name):
                self.assertEqual((self._raw(name)["InterruptFlags"], self._raw(name)["PreventionType"]), (0, 0))

    def test_the_dispel(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row.get("dispel") or 0), 1 if spell_id == dt.SPELL_PAIN else 0)
        pain = self._spell("SPELL_PAIN")
        self.assertEqual((int(pain["school"]), pain["effect1"]["apply_aura"]), (SHADOW, AURA_PERIODIC))
        self.assertEqual(int(pain["effect1"]["amplitude"]), self._number("kPainTickMs"))
        self.assertTrue(pain["raw_overrides"]["AttributesEx3"] & IGNORE_CASTER_MODIFIERS)   # Inspire is the script's

    def test_the_auras_on_flamewakers(self):
        inspire = self._spell("SPELL_INSPIRED")
        self.assertEqual([(e["apply_aura"], _amount(e)) for e in (inspire["effect1"], inspire["effect2"],
                                                                 inspire["effect3"])],
                         [(AURA_MELEE_HASTE, 100), (AURA_CAST_SPEED, 100), (AURA_DONE, 25)])
        self.assertEqual(self._number("kInspireDamagePct"), 25)
        for name, aura, amount in (("SPELL_PIERCED_PRIEST", AURA_TAKEN, 50), ("SPELL_PIERCED_HIM", AURA_TAKEN, 10),
                                   ("SPELL_PIERCED_PRIEST_H", AURA_TAKEN, 25),
                                   ("SPELL_SHADOWED", AURA_HEALING_PCT, -100),
                                   ("SPELL_FORCED", AURA_MELEE_HASTE, -100)):
            with self.subTest(spell=name):
                effect = self._spell(name)["effect1"]
                self.assertEqual((effect["apply_aura"], _amount(effect)), (aura, amount))
        for name in ("SPELL_PIERCED_HIM", "SPELL_PIERCED_PRIEST_H"):
            self.assertEqual(self._raw(name)["CumulativeAura"], self._number("kPiercedCeiling"))

    def test_the_click(self):
        pull = self._spell("SPELL_PULL")
        self.assertEqual(pull["effect1"]["apply_aura"], AURA_DUMMY)         # the marker the job polls
        self.assertEqual(pull["raw_overrides"]["InterruptFlags"], 13)
        self.assertGreater(float(pull["range_yards"]), 0)

    def test_every_targeted_spell_has_a_range(self):
        for spell_id, row in self.spells.items():
            if int(row["effect1"].get("implicit_target_a") or 0) == common.TARGET_UNIT_TARGET_ANY:
                with self.subTest(spell=spell_id):
                    self.assertGreater(float(row["range_yards"]), 0)

    def test_the_rev(self):
        clicks = ", ".join(f"({entry}, {dt.SPELL_PULL}, 1, 0)" for entry in (
            dt.NPC_STANDARD_FIRE, dt.NPC_STANDARD_SHADOW, dt.NPC_STANDARD_FORCE))
        texts = common.creature_text_sql(dt.SULFURON, EMOTES, "Molten Core D7 Sulfuron Harbinger")
        self.assertIn(texts, self.sql)
        self.assertEqual(_statements(self.sql.replace(texts, "")), [
            "DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` IN (302320, 302321, 302322)",
            "INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) VALUES "
            + clicks])
        for group, name in enumerate(("EMOTE_SPEAR", "EMOTE_HAND", "EMOTE_SHOUT", "EMOTE_IMPALE", "EMOTE_FALL")):
            self.assertRegex(self.logic, rf"\b{name}\s*=\s*{group},")

    def _function(self, head: str) -> str:
        start = self.cpp.index(f"        void {head}")
        return self.cpp[start:self.cpp.index("\n        }\n", start)]

    def test_impale_lands_at_any_distance(self):
        body = self._function("ImpaleLands()")
        self.assertNotIn("MeleeRange", body)
        self.assertIn("if (!tank)\n", body)

    def test_the_spear_emote_needs_a_spear(self):
        body = self._function("Volley(")
        self.assertEqual(body.count("Talk(EMOTE_SPEAR)"), 1)
        self.assertLess(body.index(".Throw(me, target)"), body.index("Talk(EMOTE_SPEAR)"))

    def test_the_shout_leaves_out_who_does_not_fight(self):
        self.assertIn("if (!OutOfPlay(p) || me->IsInCombatWith(p))", self._function("ShoutLands()"))

    def test_the_parks_are_for_tanks(self):
        # Without the role every other bot sees the circle as ground to leave; who parks never asks it.
        parks = re.findall(r"\.Park\([^;]*;", self.cpp)
        self.assertTrue(parks)
        for park in parks:
            self.assertIn(".Eligible(tanks)", park)

    def test_the_looks(self):
        for name, visual in (("SPELL_INSPIRED", visuals.SUL_SV_INSPIRE),
                             ("SPELL_SHOUT_CAST", visuals.SUL_SV_RALLYING_SHOUT),
                             ("SPELL_HAND_HIT", visuals.SUL_SV_HAND), ("SPELL_FORCE_PULSE", visuals.SUL_SV_HAND),
                             ("SPELL_PAIN", visuals.SUL_SV_SHADOW_WORD_PAIN),
                             ("SPELL_DARK_MENDING", visuals.SUL_SV_DARK_MENDING),
                             ("SPELL_STANDARD_FIRE", visuals.SUL_SV_STANDARD_FIRE),
                             ("SPELL_SHADOW_GROUND", visuals.SUL_SV_SHADOW_GROUND),
                             ("SPELL_SHADOW_FLIGHT", visuals.SUL_SV_SHADOW)):
            with self.subTest(spell=name):
                self.assertEqual(self._raw(name)["SpellVisualID_1"], visual)
        kit_h = (MDB / "MoltenCoreKit.h").read_text(encoding="utf-8")
        speed = re.search(r"flightSpeed = ([\d.]+)f;", kit_h)
        self.assertEqual(self._raw("SPELL_SHADOW_FLIGHT")["Speed"], float(speed.group(1)))


if __name__ == "__main__":
    unittest.main()
