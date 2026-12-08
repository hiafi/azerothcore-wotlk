"""
Dire Maul build WP-D4H, The Nightmare Grove: source/npcs/dire_maul/alzzin_hard_mode.py against its C++ (modules/
mod-dungeon-bosses src/DireMaul/AlzzinHardModeLogic.h, alzzin_hard_mode.cpp) and its SQL rev.

Checks:
  - the spells sit in D4H's slice (217500-217511 of 217500-217599) and AlzzinHardModeLogic.h names the same ids and
    count; the creatures sit in 301650-301654 and the header names them;
  - the registry hits are resolve copies (Fel Seep Fire, Thorn Blades Physical); the script-valued hits take no
    caster modifiers and never miss;
  - Corruption stacks to the header's 100, is a debuff with no dispel type, through immunities, off on a map change;
  - the Gift is +50% damage and healing for 20 s (the header's numbers), cannot be cancelled, no dispel type;
  - the ward, the mark, Bonds and the Fel Seep look last the header's times;
  - the looks carry WP-V's AZ_ ids; the bloom wears the nature disc at disc_scale(6);
  - the SQL rev writes Ironbark's line (301651 group 0, a yell), the id the header names.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_alzzin_hard_mode.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
HEADER = MODULE_DIR / "AlzzinHardModeLogic.h"
SCRIPT = MODULE_DIR / "alzzin_hard_mode.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_alzzin_hard_mode_dire_maul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "dire_maul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(217500, 217600)
(CORRUPTION, FEL_SEEP, FEL_SEEP_LOOK, SATYRS_GIFT, IRONBARKS_DREAM, THORN_BLADES, THORN_MARK, BONDS, BONDS_DAMAGE,
 FEL_METEOR, METEOR_LOOK, LASH) = range(217500, 217512)
DREAM_BLOOM, IRONBARK_VOICE, FEL_SEEP_STALKER, FEL_METEOR_STALKER = 301650, 301651, 301652, 301653
CREATURES = (DREAM_BLOOM, IRONBARK_VOICE, FEL_SEEP_STALKER, FEL_METEOR_STALKER)

RESOLVE = "spell_boss_mechanics_resolve"
AURA_DUMMY = 4
AURA_DONE, AURA_HEALING_DONE_PCT = 79, 136
EFFECT_SCHOOL_DAMAGE = 2
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR0_CANT_CANCEL = 0x80000000
ATTR1_NO_REDIRECTION = 0x00000008
ATTR1_NO_REFLECTION = 0x00000080
ATTR3_ALWAYS_HIT = 0x00040000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
SCHOOL_PHYSICAL, SCHOOL_FIRE, SCHOOL_NATURE, SCHOOL_SHADOW = 1, 4, 8, 32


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


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?[;,]", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    aliases = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_][A-Z_0-9]*)\b", text, re.M))
    while name in aliases:
        name = aliases[name]
    return int(values[name])


def _invisible_stalker() -> int:
    match = re.search(r"^DISPLAY_INVISIBLE_STALKER\s*=\s*(\d+)", (PACKAGE / "_common.py").read_text(encoding="utf-8"),
                      re.M)
    assert match
    return int(match.group(1))


def _disc_quad_radius() -> float:
    match = re.search(r"^DISC_QUAD_RADIUS\s*=\s*([\d.]+)", VISUALS.read_text(encoding="utf-8"), re.M)
    assert match
    return float(match.group(1))


class NightmareGroveDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates if int(e["entry"]) in CREATURES}
        cls.models = {int(e["CreatureID"]): e for e in reg.creature_template_models
                      if int(e["CreatureID"]) in CREATURES}
        cls.cpp = SCRIPT.read_text(encoding="utf-8")

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(CORRUPTION, LASH + 1)))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"spell": mine}), [])
        header_ids = {int(v) for v in re.findall(r"SPELL_\w+\s*=\s*(2175\d\d),", _header())}
        self.assertEqual(header_ids, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))

    def test_creatures(self):
        self.assertEqual(sorted(self.creatures), list(CREATURES))
        self.assertEqual(id_blocks.out_of_reservation("dire_maul", {"creature": list(CREATURES)}), [])
        for entry, name in ((DREAM_BLOOM, "NPC_DREAM_BLOOM"), (IRONBARK_VOICE, "NPC_IRONBARK_VOICE"),
                            (FEL_SEEP_STALKER, "NPC_FEL_SEEP"), (FEL_METEOR_STALKER, "NPC_FEL_METEOR")):
            self.assertEqual(int(_header_number(name)), entry)
            c = self.creatures[entry]
            self.assertEqual(int(c["lootid"]), 0)
            self.assertEqual(int(c["unit_flags"]) & 0x02000002, 0x02000002)     # not selectable, not attackable
            self.assertEqual(c["ScriptName"], "")
        self.assertEqual(self.creatures[IRONBARK_VOICE]["name"], "Ironbark the Redeemed")
        bloom = self.models[DREAM_BLOOM]
        self.assertEqual(int(bloom["CreatureDisplayID"]), _visual("DISPLAY_DREAM_DISC"))
        radius = _header_number("kDreamRadiusYd")
        self.assertAlmostEqual(float(bloom["DisplayScale"]), radius / _disc_quad_radius(), places=3)
        for entry in (IRONBARK_VOICE, FEL_SEEP_STALKER, FEL_METEOR_STALKER):
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), _invisible_stalker())

    def test_registry_hits(self):
        self.assertIn((FEL_SEEP, RESOLVE), self.scripts)
        self.assertIn((THORN_BLADES, RESOLVE), self.scripts)
        self.assertEqual(self.spells[FEL_SEEP]["school"], SCHOOL_FIRE)
        self.assertEqual(self.spells[THORN_BLADES]["school"], SCHOOL_PHYSICAL)
        self.assertIn(".Spell(SPELL_FEL_SEEP)", self.cpp)
        self.assertIn(".Spell(SPELL_THORN_BLADES)", self.cpp)

    def test_script_valued_hits(self):
        for spell_id, school in ((BONDS_DAMAGE, SCHOOL_NATURE), (FEL_METEOR, SCHOOL_FIRE), (LASH, SCHOOL_NATURE)):
            s = self.spells[spell_id]
            self.assertEqual(s["school"], school, spell_id)
            self.assertEqual(s["effect1"]["type"], EFFECT_SCHOOL_DAMAGE, spell_id)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS, spell_id)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_ALWAYS_HIT, spell_id)
            ex1 = _raw(s, "AttributesEx")
            self.assertEqual(ex1 & (ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION),
                             ATTR1_NO_REDIRECTION | ATTR1_NO_REFLECTION, spell_id)
            self.assertEqual(s["dispel"], 0, spell_id)

    def test_corruption(self):
        c = self.spells[CORRUPTION]
        self.assertEqual(c["effect1"]["apply_aura"], AURA_DUMMY)
        self.assertEqual(_raw(c, "CumulativeAura"), int(_header_number("kCorruptionMax")))
        self.assertTrue(c["attributes"] & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(c["attributes"] & ATTR0_NO_IMMUNITIES)
        self.assertEqual(c["dispel"], 0)
        self.assertEqual(c["duration_ms"], -1)
        self.assertEqual(c["school"], SCHOOL_SHADOW)
        self.assertEqual(_raw(c, "AuraInterruptFlags"), AURA_INTERRUPT_CHANGE_MAP)
        self.assertEqual(_raw(c, "SpellVisualID_1"), _visual("AZ_CORRUPTION"))

    def test_gift(self):
        g = self.spells[SATYRS_GIFT]
        pct = round(_header_number("kGiftPct"))
        self.assertEqual(g["effect1"]["apply_aura"], AURA_DONE)
        self.assertEqual(g["effect1"]["misc_value"], 127)
        self.assertEqual(g["effect2"]["apply_aura"], AURA_HEALING_DONE_PCT)
        self.assertEqual(g["effect1"]["base_points"], pct)
        self.assertEqual(g["effect2"]["base_points"], pct)
        self.assertEqual(g["duration_ms"], int(_header_number("kGiftMs")))
        self.assertFalse(g["attributes"] & ATTR0_AURA_IS_DEBUFF)
        self.assertTrue(g["attributes"] & ATTR0_CANT_CANCEL)
        self.assertEqual(g["dispel"], 0)
        self.assertEqual(_raw(g, "SpellVisualID_1"), _visual("AZ_GIFT"))

    def test_durations(self):
        self.assertEqual(self.spells[IRONBARKS_DREAM]["duration_ms"], int(_header_number("kDreamWardMs")))
        self.assertFalse(self.spells[IRONBARKS_DREAM]["attributes"] & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(self.spells[THORN_MARK]["duration_ms"],
                         int(_header_number("kBladesMarkMs")) + int(_header_number("kBladesLockMs")))
        self.assertEqual(self.spells[BONDS]["duration_ms"], int(_header_number("kBondsEveryMs")))
        self.assertEqual(self.spells[FEL_SEEP_LOOK]["duration_ms"],
                         int(_header_number("kSeepWarnMs")) + int(_header_number("kSeepLifeMs")))
        for spell_id in (THORN_MARK, BONDS, CORRUPTION):
            self.assertTrue(self.spells[spell_id]["attributes"] & ATTR0_AURA_IS_DEBUFF, spell_id)

    def test_looks(self):
        looks = {
            CORRUPTION: "AZ_CORRUPTION", FEL_SEEP_LOOK: "AZ_FEL_SEEP", SATYRS_GIFT: "AZ_GIFT",
            THORN_MARK: "AZ_MARK", BONDS: "AZ_BOND", METEOR_LOOK: "AZ_METEOR",
        }
        for spell_id, name in looks.items():
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), spell_id)
        # The stock look rows the visuals survey ruled out are never wired.
        for spell_id, s in self.spells.items():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), (8629, 8372, 7597), spell_id)

    def test_bonds_pick_two_random_players(self):
        # AZ17 (R-1-E MINOR-7): two random players, the tank included; the tank anchors only when picked.
        body = self.cpp[self.cpp.index("bool StartBonds(AlzzinFight& fight"):]
        body = body[:body.index("\n        }\n")]
        self.assertNotIn("Player* a = tank;", body)
        self.assertIn("Player* a = pool[RandBelow(pool.size())];", body)
        self.assertIn("BondsAnchor(a == tank, b == tank)", body)

    def test_sql_rev(self):
        sql = SQL_REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 301651;", sql)
        lines = re.findall(r"\((\d+), (\d+), 0, '((?:[^']|'')*)', (\d+),", sql)
        self.assertEqual(lines, [("301651", "0", "Root yourselves, little ones. I will hold the rot.", "14")])
        self.assertEqual(int(_header_number("kSayIronbarkDream")), 0)
        self.assertNotIn("11492", re.sub(r"--.*", "", sql))     # Alzzin's own lines are D4's


if __name__ == "__main__":
    unittest.main()
