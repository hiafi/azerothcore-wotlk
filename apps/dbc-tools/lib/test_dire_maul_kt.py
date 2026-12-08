"""
Dire Maul build WP-KT-DM, the kit's data: source/npcs/dire_maul/kit.py against the kit's C++
(modules/mod-dungeon-bosses src/DireMaul/DireMaulKitLogic.h, DireMaulKit.cpp).

Checks:
  - kit.py's ids equal DireMaulKitLogic.h's (Turned, Forge the Chain, its marker, the Dwell Point) and sit in the kit
    slice / the shared creature range of _common.py;
  - Turned is one aura carrying the charm, the 90% damage-taken cut and the satyr's look, lasting until removed and
    ending on a map change; Forge the Chain is a 5 s breakable self cast that triggers the hidden marker; the marker is
    a short hidden DUMMY aura; the Dwell Point is a kit helper;
  - DireMaulKit.cpp registers go_dm_dwell_object (the script name the header gives the job objects).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_dire_maul_kt.py
"""

from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_dire_maul_kit as skeleton  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "DireMaul"
LOGIC = MODULE_DIR / "DireMaulKitLogic.h"

_AURA_MOD_CHARM = 6
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_AURA_TRANSFORM = 56
_AURA_DUMMY = 4
_EFFECT_APPLY_AURA = 6
_EFFECT_TRIGGER_SPELL = 64


def _logic_int(name: str) -> int:
    found = re.findall(rf"\b{name}\s*=\s*(\d+);", LOGIC.read_text())
    assert len(found) == 1, (name, found)
    return int(found[0])


def _field(effect, name):
    return effect[name] if isinstance(effect, dict) else getattr(effect, name)


def _effects(row) -> list:
    return [row[k] for k in ("effect1", "effect2", "effect3") if row.get(k)]


class DireMaulKitDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.common = skeleton._common()
        cls.reg = skeleton._load()
        cls.spells = {int(s["id"]): s for s in cls.reg.spells}
        cls.creatures = {int(r["entry"]) for r in cls.reg.creature_templates}
        cls.kit_src = (skeleton.PACKAGE / "kit.py").read_text()

    def _kit_int(self, name: str) -> int:
        found = re.findall(rf"^{name} = (\d+)", self.kit_src, re.M)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def test_ids_agree_and_sit_in_the_slice(self):
        first, last = self.common.SPELL_SLICES["kit"]
        for name in ("SPELL_KIT_TURNED", "SPELL_KIT_FORGE", "SPELL_KIT_FORGED"):
            with self.subTest(name=name):
                value = self._kit_int(name)
                self.assertEqual(value, _logic_int(name))
                self.assertTrue(first <= value <= last)
                self.assertIn(value, self.spells)
        npc = self._kit_int("NPC_KIT_DWELL_POINT")
        self.assertEqual(npc, _logic_int("NPC_KIT_DWELL_POINT"))
        low, high = self.common.CREATURE_SHARED
        self.assertTrue(low <= npc <= high)
        self.assertNotEqual(npc, self.common.NPC_FEL_RIPE_GLOW)
        self.assertIn(npc, self.creatures)
        self.assertEqual(self._kit_int("FORGE_CAST_MS"), _logic_int("kForgeDwellMs"))

    def test_turned(self):
        row = self.spells[self._kit_int("SPELL_KIT_TURNED")]
        auras = [int(_field(e, "apply_aura")) for e in _effects(row)]
        self.assertEqual(auras, [_AURA_MOD_CHARM, _AURA_MOD_DAMAGE_PERCENT_TAKEN, _AURA_TRANSFORM])
        cut = _effects(row)[1]
        self.assertEqual(int(_field(cut, "base_points")) + 1, -90, "90% less damage taken")
        self.assertEqual(int(_field(cut, "misc_value")), 127, "every school")
        self.assertEqual(int(_field(_effects(row)[2], "misc_value")), 11451, "the Wildspawn Satyr")
        self.assertEqual(int(row["duration_ms"]), -1)
        self.assertEqual(int(row["dispel"]), 0)
        self.assertEqual(int(row["mechanic"]), 0)
        self.assertEqual(int(row["raw_overrides"]["AuraInterruptFlags"]) & 0x00080000, 0x00080000)

    def test_forge_and_marker(self):
        forge = self.spells[self._kit_int("SPELL_KIT_FORGE")]
        self.assertEqual(int(forge["cast_time_ms"]), 5000)
        self.assertEqual(int(forge["raw_overrides"]["InterruptFlags"]) & 1, 1, "moving breaks it")
        eff = _effects(forge)[0]
        self.assertEqual(int(_field(eff, "type")), _EFFECT_TRIGGER_SPELL)
        self.assertEqual(int(_field(eff, "trigger_spell")), self._kit_int("SPELL_KIT_FORGED"))
        marker = self.spells[self._kit_int("SPELL_KIT_FORGED")]
        self.assertTrue(0 < int(marker["duration_ms"]) <= 3000)
        self.assertEqual(int(_field(_effects(marker)[0], "type")), _EFFECT_APPLY_AURA)
        self.assertEqual(int(_field(_effects(marker)[0], "apply_aura")), _AURA_DUMMY)
        self.assertEqual(int(marker["attributes"]) & 0x80, 0x80, "hidden")

    def test_the_object_script_is_registered(self):
        kit = (MODULE_DIR / "DireMaulKit.cpp").read_text()
        self.assertIn('kDwellObjectScript[] = "go_dm_dwell_object"', LOGIC.read_text())
        self.assertIn("RegisterDungeonReworkGameObjectAI(go_dm_dwell_object,", kit)
        self.assertIn("DungeonKit::AddSC_dungeon_kit_turned();", kit)


if __name__ == "__main__":
    unittest.main()
