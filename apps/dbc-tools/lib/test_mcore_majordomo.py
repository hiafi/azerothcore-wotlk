"""
Molten Core build D9, Majordomo Executus: source/npcs/molten_core/majordomo.py (spells 225560-225601, creatures 302340
and 302341) and data/sql/updates/pending_db_world/rev_majordomo_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/MajordomoLogic.h, boss_majordomo_rework.cpp). Reads files only, so it passes
before and after a write run. The slices and the shared rules are lib/test_mcore_npcs.py's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_majordomo.py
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
FILE = PACKAGE / "majordomo.py"
MDB = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "MoltenCore"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_majordomo_molten_core.sql"

SPELLS = range(225560, 225602)
CREATURES = range(302340, 302342)
DUMMY, PERIODIC_DAMAGE, PERIODIC_HEAL, SCALE, DONE, HASTE_ALL = 4, 3, 8, 61, 79, 193
MAGIC = 1
FIRE, SHADOW, PHYSICAL, HOLY = 1 << 2, 1 << 5, 1 << 0, 1 << 1
IGNORE_CASTER_MODIFIERS, CHANGE_MAP, KICKABLE = 0x20000000, 0x00080000, 0x4

LINES = [
    common.boss_emote(12, "%s begins to trade the wing shields!"),
    common.boss_emote(13, "%s begins to hurl a mortal into the coals!"),
    common.boss_emote(14, "%s begins to pass a fallen guard's duty to the living!"),
]


def _constants() -> SimpleNamespace:
    """majordomo.py's top-level literals (the module itself only loads inside the registry)."""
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


class MajordomoDataTest(unittest.TestCase):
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
        cls.logic = (MDB / "MajordomoLogic.h").read_text(encoding="utf-8")
        cls.cpp = (MDB / "boss_majordomo_rework.cpp").read_text(encoding="utf-8")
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
        self.assertIn("Molten Core build D9:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b((?:SPELL|NPC)_[A-Z_]+)\s*=\s*(\d{6}),", self.logic)}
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
        boss = self.edits[dt.MAJORDOMO]
        self.assertEqual((boss["ScriptName"], boss["AIName"]), ("boss_majordomo_rework", ""))
        for entry in (dt.FLAMEWAKER_HEALER, dt.FLAMEWAKER_ELITE):
            row = self.edits[entry]
            self.assertEqual((row["ScriptName"], row["AIName"]), (dt.SCRIPT_GUARD, ""))
            self.assertEqual(int(row["CreatureImmunitiesId"]), 1981)
        self.assertIn(f'kGuardScript[] = "{dt.SCRIPT_GUARD}"', self.logic)
        for script in ("boss_majordomo_rework", dt.SCRIPT_GUARD):
            self.assertRegex(self.cpp, rf"(?m)^\s*RegisterDungeonReworkCreatureAI\({script},")

    def test_the_new_kinds(self):
        self.assertEqual(self.models, {dt.NPC_FLAME_CASTER: visuals.MAJ_CDI_CASTER,
                                       dt.NPC_SHADOW_WEAVER: visuals.MAJ_CDI_WEAVER})
        for entry in CREATURES:
            row = self.creatures[entry]
            with self.subTest(entry=entry):
                self.assertEqual(row["ScriptName"], dt.SCRIPT_GUARD)
                self.assertEqual(int(row["type"]), common.TYPE_HUMANOID)
                self.assertEqual(int(row["faction"]), common.FACTION_MOLTEN_CORE)
                self.assertEqual(int(row["CreatureImmunitiesId"]), 1981)
                self.assertEqual(float(row["DamageModifier"]), 0.0)
                self.assertGreater(float(row["detection_range"]), 0.0)      # they pull like any guard
                self.assertEqual(int(row["flags_extra"]), 0x06000040)
                self.assertEqual(int(row["lootid"]), 0)

    # --- spells

    def test_only_the_registry_hits_are_resolve_copies(self):
        hits = {"SPELL_COAL_BURN": FIRE, "SPELL_FLAME_STRIKE_HIT": FIRE, "SPELL_FLAME_STRIKE_BURN": FIRE,
                "SPELL_SHADOW_CRASH_HIT": SHADOW, "SPELL_WHIRLWIND_HIT": PHYSICAL, "SPELL_HOLY_NOVA_HIT": HOLY}
        for name, school in hits.items():
            self.assertEqual(int(self._spell(name)["school"]), school, name)
        self.assertEqual(self.scripts, {(getattr(dt, n), RESOLVE_SCRIPT) for n in hits})

    def test_the_script_amounts(self):
        amounts = {"SPELL_RETURN_WHITE": HOLY, "SPELL_RETURN_PURPLE": SHADOW, "SPELL_RETURN_WARD": HOLY,
                   "SPELL_COAL_CARRY_BURN": FIRE, "SPELL_THUNDER_CLAP_HIT": PHYSICAL, "SPELL_VOLLEY_HIT": SHADOW,
                   "SPELL_RENEW": HOLY, "SPELL_FIREBALL_HIT": FIRE, "SPELL_SHADOW_BOLT_HIT": SHADOW,
                   "SPELL_HOLY_FIRE_HIT": HOLY, "SPELL_HOLY_FIRE_BURN": HOLY, "SPELL_IGNITE": FIRE,
                   "SPELL_HOLY_NOVA_HEAL": HOLY}
        for name, school in amounts.items():
            with self.subTest(spell=name):
                self.assertEqual(int(self._spell(name)["school"]), school)
                self.assertEqual(_amount(self._effects(name)[0]), 0)
                self.assertTrue(int(self._raw(name)["AttributesEx3"]) & IGNORE_CASTER_MODIFIERS)

    def test_the_dispels(self):
        self.assertEqual({i: int(s["dispel"]) for i, s in self.spells.items() if int(s.get("dispel") or 0)},
                         {dt.SPELL_RENEW: MAGIC, dt.SPELL_HOLY_FIRE_BURN: MAGIC})
        for name in ("SPELL_COAL_CARRIED", "SPELL_HOLY_FIRE_BURN", "SPELL_IGNITE"):
            self.assertEqual(int(self._raw(name)["AuraInterruptFlags"]), CHANGE_MAP, name)

    def test_the_interrupts(self):
        """A kick stops the Volley, the Ward and Holy Fire; the bars the ground or the pace owns ignore it."""
        casts = {i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)}
        kicks = {dt.SPELL_VOLLEY, dt.SPELL_WARD_CAST, dt.SPELL_HOLY_FIRE}
        bars = {dt.SPELL_FLAME_STRIKE, dt.SPELL_FIREBALL, dt.SPELL_SHADOW_BOLT}
        self.assertEqual(casts, kicks | bars)
        for spell_id in casts:
            raw = self.spells[spell_id]["raw_overrides"]
            self.assertEqual(bool(int(raw["InterruptFlags"]) & KICKABLE), spell_id in kicks, spell_id)
            self.assertEqual(int(raw["PreventionType"]), 1 if spell_id in kicks else 0, spell_id)

    def test_the_auras(self):
        self.assertEqual(self._auras("SPELL_THUNDER_CLAP_HIT"), [(HASTE_ALL, -self._number("kClapSlowPct"))])
        self.assertEqual(self._auras("SPELL_ENCOURAGEMENT"), [(DONE, self._number("kEncouragePct"))])
        self.assertEqual(int(self._raw("SPELL_ENCOURAGEMENT")["CumulativeAura"]), self._number("kEncourageMax"))
        self.assertEqual(self._auras("SPELL_CHAMPION"), [(SCALE, self._number("kChampionScalePct"))])
        self.assertEqual(self._auras("SPELL_RENEW"), [(PERIODIC_HEAL, 0)])
        for name in ("SPELL_HOLY_FIRE_BURN", "SPELL_IGNITE"):
            self.assertEqual(self._auras(name), [(PERIODIC_DAMAGE, 0)], name)
        for name in ("SPELL_SHIELD_WHITE", "SPELL_SHIELD_PURPLE", "SPELL_WARD", "SPELL_BURNED_GUARD",
                     "SPELL_COAL_CARRIED", "SPELL_WHIRLWIND", "SPELL_FLAME_STRIKE_GROUND"):
            self.assertEqual([aura for aura, _ in self._auras(name)], [DUMMY], name)

    def test_the_clocks(self):
        for name, constant in (("SPELL_COAL_CARRIED", "kCarryMs"), ("SPELL_BURNED_GUARD", "kBurnedMs"),
                               ("SPELL_THUNDER_CLAP_HIT", "kClapSlowMs"), ("SPELL_WARD", "kWardMs"),
                               ("SPELL_RENEW", "kRenewMs"), ("SPELL_HOLY_FIRE_BURN", "kHolyBurnMs"),
                               ("SPELL_IGNITE", "kIgniteMs"), ("SPELL_WHIRLWIND", "kWhirlMs")):
            self.assertEqual(int(self._spell(name)["duration_ms"]), self._number(constant), name)
        for name in ("SPELL_SHIELD_WHITE", "SPELL_SHIELD_PURPLE", "SPELL_CHAMPION", "SPELL_ENCOURAGEMENT",
                     "SPELL_FLAME_STRIKE_GROUND"):
            self.assertEqual(int(self._spell(name)["duration_ms"]), -1, name)
        for name, constant in (("SPELL_RENEW", "kRenewTickMs"), ("SPELL_HOLY_FIRE_BURN", "kHolyBurnTickMs"),
                               ("SPELL_IGNITE", "kIgniteTickMs")):
            self.assertEqual(int(self._effects(name)[0]["amplitude"]), self._number(constant), name)
        for name, constant in (("SPELL_FLAME_STRIKE", "kStrikeWarnMs"), ("SPELL_VOLLEY", "kVolleyCastMs"),
                               ("SPELL_WARD_CAST", "kWardCastMs"), ("SPELL_FIREBALL", "kBoltCastMs"),
                               ("SPELL_SHADOW_BOLT", "kBoltCastMs"), ("SPELL_HOLY_FIRE", "kBoltCastMs")):
            self.assertEqual(int(self._spell(name)["cast_time_ms"]), self._number(constant), name)
        self.assertEqual(float(self._raw("SPELL_COAL_FLIGHT")["Speed"]), self._number("kFlightSpeed"))

    def test_the_looks(self):
        for name, visual in (("SPELL_SHIELD_WHITE", visuals.MAJ_SV_SHIELD_WHITE),
                             ("SPELL_SHIELD_PURPLE", visuals.MAJ_SV_SHIELD_PURPLE), ("SPELL_WARD", visuals.MAJ_SV_WARD),
                             ("SPELL_COAL_CARRIED", visuals.MAJ_SV_COAL_CARRIED),
                             ("SPELL_BURNED_GUARD", visuals.MAJ_SV_BURNED_GUARD),
                             ("SPELL_FLAME_STRIKE_GROUND", visuals.MAJ_SV_FLAME_STRIKE),
                             ("SPELL_WHIRLWIND", visuals.MAJ_SV_WHIRL),
                             ("SPELL_SHADOW_CRASH_LANDS", visuals.MAJ_SV_SHADOW_CRASH)):
            self.assertEqual(int(self._raw(name)["SpellVisualID_1"]), visual, name)

    # --- the rev

    def test_the_texts(self):
        self.assertIn(common.creature_text_sql(dt.MAJORDOMO, LINES, "Molten Core D9: Majordomo Executus"), self.sql)
        groups = {int(v) for v in re.findall(r"\bEMOTE_[A-Z_]+\s*=\s*(\d+),", self.logic)}
        self.assertEqual(groups, {line["group"] for line in LINES})

    def test_the_stock_household_goes(self):
        for statement in (
                "DELETE FROM `smart_scripts` WHERE `entryorguid` IN (11663, 11664) AND `source_type` = 0;",
                "DELETE FROM `creature_summon_groups` WHERE `summonerId` = 12018 AND `summonerType` = 0 AND "
                "`groupId` = 1;",
                "UPDATE `gameobject_template` SET `Data3` = 0 WHERE `entry` = 178164;"):
            self.assertIn(statement, self.sql)
        code = "\n".join(line for line in self.sql.splitlines() if not line.startswith("--"))
        self.assertEqual(len(re.findall(r"(?m)^INSERT INTO", code)), 1)


if __name__ == "__main__":
    unittest.main()
