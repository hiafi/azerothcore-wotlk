"""
Stormwind Stockade build WP-D2: Bruegal Ironknuckle (1720), source/npcs/stormwind_stockade/bruegal_ironknuckle.py
against modules/mod-dungeon-bosses src/Stockade/BruegalLogic.h (the spell ids, the cast and aura timings, the Shank's
hundredths) and D2's SQL rev (the moved spawn, his lines).

Checks:
  - the file declares exactly the header's eleven spells, inside his slice, and keeps S0's binding;
  - the two bars are not interruptible and last the header's times; the cuff auras are undispellable, NO_IMMUNITIES
    debuffs of the cuffs' 12 s; the chain is SV 12156 (never SV 68 or 8371, s3.10); the three hits are Physical resolve
    copies bound to the registry's resolve script; the Shank is an armor-free bleed of 2% a second (both difficulties)
    bound to the kit's refflat periodic;
  - the rev moves only guid 79090 to the header's kSpawn and writes groups 0-6 of creature_text 1720 (yells 14,
    emotes 41) as the header's text enum names them.

Run directly:

    apps/dbc-tools/.venv/bin/python -m pytest apps/dbc-tools/lib/test_stormwind_stockade_bruegal.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_stormwind_stockade_npcs as skeleton  # noqa: E402
from lib.dsl import registry  # noqa: E402

LOGIC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade" / "BruegalLogic.h"
SCRIPT = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "Stockade" / "boss_bruegal_ironknuckle_rework.cpp"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_bruegal_ironknuckle_stormwind_stockade.sql"
FILE = "bruegal_ironknuckle.py"
FIRST, LAST = 216640, 216689

ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_IMMUNITIES = 0x20000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
SCHOOL_MASK_NORMAL = 1
AURA_DUMMY = 4
AURA_PERIODIC_DAMAGE = 3
MECHANIC_BLEED = 15
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"
REFFLAT_SCRIPT = "spell_dungeon_refflat_periodic"
SV_CHAIN = 12156
WRONG_CHAINS = (68, 8371)


class BruegalDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        registry.record_provenance()
        try:
            reg = skeleton._load()
            cls.spells = {int(s["id"]): s for s in reg.spells
                          if Path(registry.declared_in(s) or "").name == FILE}
        finally:
            registry.stop_provenance()
        cls.scripts = {(int(r["spell_id"]), r["ScriptName"]) for r in reg.spell_script_names}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.cpp = SCRIPT.read_text(encoding="utf-8")
        cls.rev = skeleton._statements(REV)

    def _enum(self, name: str) -> int:
        found = re.findall(rf"\b{name}\s*=\s*kSpellSlice\.first \+ (\d+),", self.logic)
        self.assertEqual(len(found), 1, name)
        return FIRST + int(found[0])

    def _tune(self, name: str) -> int:
        found = re.findall(rf"\b{name} = (\d+);", self.logic)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def test_the_ids(self):
        names = re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*kSpellSlice\.first \+ \d+,", self.logic)
        ids = {self._enum(n) for n in names}
        self.assertEqual(len(ids), 11)
        self.assertEqual(set(self.spells), ids)
        for sid in ids:
            self.assertTrue(FIRST <= sid <= LAST, sid)

    def test_the_binding_stays(self):
        row = self.edits[1720]
        self.assertEqual(row["ScriptName"], "boss_bruegal_ironknuckle_rework")
        self.assertEqual(row["AIName"], "")
        self.assertEqual(row["CreatureImmunitiesId"], 1972)

    def test_the_bars(self):
        for name, tune in (("SPELL_SLAP_ON_THE_CUFFS", "kCuffCastMs"), ("SPELL_HAYMAKER_CAST", "kHaymakerCastMs")):
            with self.subTest(spell=name):
                s = self.spells[self._enum(name)]
                self.assertEqual(s["cast_time_ms"], self._tune(tune))
                self.assertGreaterEqual(s["cast_time_ms"], 1500)
                self.assertEqual(s["raw_overrides"]["InterruptFlags"], 0)
                self.assertEqual(s["raw_overrides"]["PreventionType"], 0)

    def test_the_cuff_auras(self):
        for name in ("SPELL_CUFFED", "SPELL_CUFF_CHAIN"):
            with self.subTest(spell=name):
                s = self.spells[self._enum(name)]
                self.assertEqual(s["effect1"]["apply_aura"], AURA_DUMMY)
                self.assertEqual(s["dispel"], 0)
                self.assertTrue(s["attributes"] & ATTR0_AURA_IS_DEBUFF)
                self.assertTrue(s["attributes"] & ATTR0_NO_IMMUNITIES)
                self.assertEqual(s["duration_ms"], self._tune("kCuffMs"))
        chain = self.spells[self._enum("SPELL_CUFF_CHAIN")]["raw_overrides"]["SpellVisualID_1"]
        self.assertEqual(chain, SV_CHAIN)
        for s in self.spells.values():
            if s["id"] != self._enum("SPELL_SLAP_ON_THE_CUFFS"):
                self.assertNotIn(s["raw_overrides"].get("SpellVisualID_1", 0), WRONG_CHAINS, s["id"])

    def test_the_hits(self):
        for name in ("SPELL_SNAPPED_TAUT", "SPELL_HAYMAKER", "SPELL_RATTLE_THE_CHAIN"):
            with self.subTest(spell=name):
                sid = self._enum(name)
                self.assertEqual(self.spells[sid]["school"], SCHOOL_MASK_NORMAL)
                self.assertIn((sid, RESOLVE_SCRIPT), self.scripts)
                self.assertTrue(self.spells[sid]["raw_overrides"]["AttributesEx3"] & ATTR3_IGNORE_CASTER_MODIFIERS)

    def test_the_shank(self):
        sid = self._enum("SPELL_PRISON_SHANK")
        s = self.spells[sid]
        e = s["effect1"]
        self.assertEqual(e["apply_aura"], AURA_PERIODIC_DAMAGE)
        self.assertEqual(s["mechanic"], MECHANIC_BLEED)
        self.assertEqual(e["mechanic"], MECHANIC_BLEED)
        self.assertEqual(s["school"], SCHOOL_MASK_NORMAL)
        self.assertEqual(s["dispel"], 0)
        self.assertEqual(e["base_points"], self._tune("kShankTickHundredths"))
        self.assertEqual(s["raw_overrides"]["EffectMiscValueB_1"], self._tune("kShankTickHundredths"))
        self.assertEqual(e["amplitude"], self._tune("kShankTickMs"))
        self.assertEqual(s["duration_ms"], self._tune("kShankMs"))
        self.assertTrue(s["raw_overrides"]["AttributesEx3"] & ATTR3_IGNORE_CASTER_MODIFIERS)
        self.assertIn((sid, REFFLAT_SCRIPT), self.scripts)

    def test_the_script_keeps_the_rules(self):
        # rule 47 (RB-71): full health on a reset and an evade (R-1-A M2)
        self.assertEqual(self.cpp.count("me->SetFullHealth();    // rule 47 (RB-71)"), 2)
        # BR4: a refresh keeps the bleed's tick phase (R-1-A n2)
        self.assertIn("TriggerCastFlags(TRIGGERED_FULL_MASK | TRIGGERED_NO_PERIODIC_RESET)", self.cpp)

    def test_the_spawn_move(self):
        found = re.findall(r"Point3 kSpawn\{ ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f \};", self.logic)
        self.assertEqual(len(found), 1)
        x, y, z, o = (float(v) for v in found[0])
        updates = [s for s in self.rev if s.startswith("UPDATE `creature`")]
        self.assertEqual(len(updates), 1)
        m = re.search(r"`position_x` = ([-\d.]+), `position_y` = ([-\d.]+), `position_z` = ([-\d.]+), "
                      r"`orientation` = ([-\d.]+) WHERE `id` = 1720 AND `guid` = 79090$", updates[0])
        self.assertIsNotNone(m, updates[0])
        self.assertEqual(tuple(float(v) for v in m.groups()), (x, y, z, o))
        self.assertFalse([s for s in self.rev if s.startswith(("DELETE FROM `creature` ", "INSERT INTO `creature` "))])

    def test_the_lines(self):
        groups = dict(re.findall(r"\b(SAY_[A-Z_]+|EMOTE_[A-Z_]+)\s*=\s*(\d+),", self.logic))
        self.assertEqual(len(groups), 7)
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 1720", self.rev)
        inserts = [s for s in self.rev if s.startswith("INSERT INTO `creature_text`")]
        self.assertEqual(len(inserts), 1)
        rows = re.findall(r"\(1720, (\d+), 0, '((?:[^']|'')*)', (\d+), 0, 100,", inserts[0])
        by_group = {int(g): (text, int(kind)) for g, text, kind in rows}
        self.assertEqual(sorted(by_group), list(range(7)))
        for name, group in groups.items():
            with self.subTest(text=name):
                text, kind = by_group[int(group)]
                self.assertEqual(kind, 41 if name.startswith("EMOTE_") else 14)
                if name.startswith("EMOTE_"):
                    self.assertTrue(text.startswith("%s "), text)
        self.assertIn("$n", by_group[int(groups["EMOTE_HAYMAKER"])][0])


if __name__ == "__main__":
    unittest.main()
