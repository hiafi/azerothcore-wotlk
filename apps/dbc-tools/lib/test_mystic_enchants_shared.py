"""
Classless enchants: the rows no single enchant owns, `source/world/mystic_enchants_shared.py`.
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import source, spell_tables  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
WORLD = TOOL_ROOT / "source" / "world"
FIRST, LAST = 228340, 228379
UNIT_FLAGS_UNTARGETABLE = 0x2 | 0x02000000
EFFECT_DUMMY, EFFECT_APPLY_AURA, AURA_DUMMY = 3, 6, 4


class _AnyRows(dict):
    """Every creature entry counts as known: the loader only checks that it is declared."""

    def __contains__(self, key):
        return True

    def get(self, key, default=None):
        return super().get(key, {})


def _load(path: Path):
    return registry.load_class_file(
        path, ids_cfg=IDS, existing_creature_rows=_AnyRows(), creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS)


class SharedRowsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load(WORLD / "mystic_enchants_shared.py")
        cls.spells = {s["id"]: s for s in cls.reg.spells}

    def test_the_ids(self):
        self.assertEqual(set(self.spells), {228340, 228341})
        for spell_id in self.spells:
            self.assertTrue(FIRST <= spell_id <= LAST, spell_id)

    def test_nothing_belongs_to_a_class(self):
        # Class set 0: no talent or proc of any class reads these rows.
        for spell_id, row in self.spells.items():
            self.assertEqual(row["raw_overrides"]["SpellClassSet"], 0, spell_id)

    def test_the_throw_is_only_a_look(self):
        row = self.spells[228341]
        self.assertEqual((row["effect1"]["type"], row["effect2"], row["effect3"]), (EFFECT_DUMMY, None, None))
        raw = row["raw_overrides"]
        self.assertEqual(raw["AttributesEx"] & 0x400, 0x400)            # no threat
        self.assertEqual(raw["AttributesEx3"] & 0x30000, 0x30000)       # no procs on either side
        self.assertGreater(raw["Speed"], 0)

    def test_the_tint_lasts(self):
        row = self.spells[228340]
        self.assertEqual((row["effect1"]["type"], row["effect1"]["apply_aura"]), (EFFECT_APPLY_AURA, AURA_DUMMY))
        self.assertIsNone(row["effect2"])
        self.assertEqual(row["raw_overrides"]["DurationIndex"], 21)

    def test_the_shadow_cannot_be_targeted(self):
        creature = next(c for c in self.reg.creature_templates if c["entry"] == 300390)
        self.assertEqual(creature["unit_flags"], UNIT_FLAGS_UNTARGETABLE)
        self.assertEqual([m["CreatureID"] for m in self.reg.creature_template_models], [300390, 300391, 300392])

    def test_the_form_looks(self):
        # Stage W11. ObjectMgr::ChooseDisplayId gives a trigger creature the invisible model.
        looks = {c["entry"]: c for c in self.reg.creature_templates if c["entry"] != 300390}
        self.assertEqual({kit.NPC_SERPENT_LOOK, kit.NPC_WORGEN_LOOK}, set(looks))
        self.assertTrue(all(c["flags_extra"] == 0 for c in looks.values()))
        displays = {m["CreatureID"]: m["CreatureDisplayID"] for m in self.reg.creature_template_models}
        self.assertEqual((displays[300391], displays[300392]), (90330, 26789))
        # The display's row comes first: one file name sorts before the other.
        pending = TOOL_ROOT.parents[1] / "data/sql/updates/pending_db_world"
        display, info = (pending / f"rev_visuals_serpent_form{end}.sql" for end in ("", "_model_info"))
        self.assertLess(display.name, info.name)
        self.assertIn("\n(90330, 90330, ", display.read_text(encoding="utf-8"))
        self.assertIn("90330", info.read_text(encoding="utf-8"))

    def test_the_kit_scripts_exist(self):
        # A name in spell_script_names without its C++ class is only a line in the server's log.
        scripts = TOOL_ROOT.parents[1] / "src" / "server" / "scripts" / "Custom"
        for name, file in ((kit.RECHARGE_SCRIPT, "custom_enchant_charges.cpp"),
                           (kit.ALLY_MARK_SCRIPT, "custom_enchant_ally_marks.cpp"),
                           (kit.FORM_SCRIPT, "custom_enchant_form_gate.cpp"),
                           (kit.FORM_AURA_SCRIPT, "custom_enchant_form_gate.cpp"),
                           (kit.FORM_GATE_SCRIPT, "custom_enchant_form_gate.cpp")):
            self.assertIn(f"RegisterSpellScript({name});", (scripts / file).read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
