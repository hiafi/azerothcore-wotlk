"""
Classless enchants W11 WP1, the cat forms of Serpent Form and Curse of Arugal: `mystic_enchants_kit.cat_form` and
`form_gate` (the C++ side is `src/server/game/Entities/Player/EnchantFormGate.h`).
"""

from __future__ import annotations

import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import mystic_enchants_kit as kit  # noqa: E402
from lib import build, source  # noqa: E402
from lib.dsl import registry  # noqa: E402
from lib.mystic_enchants_w11 import curse_of_arugal, serpent_form  # noqa: E402
from lib.reuse import ReuseContext  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
CORE = TOOL_ROOT.parents[1]
FORMS = (
    ("serpent_form", serpent_form.SPELL_SERPENT_FORM_AURA, serpent_form.SPELL_SERPENT_FORM, kit.NPC_SERPENT_LOOK),
    ("curse_of_arugal", curse_of_arugal.SPELL_CURSE_OF_ARUGAL_AURA, curse_of_arugal.SPELL_WORGEN_FORM,
     kit.NPC_WORGEN_LOOK),
)
# Cat Form 768 as it is live (its third effect does nothing; the forms have their look there).
CAT_FORM = {
    "AttributesEx": 0x18000, "AttributesEx4": 0x200000, "ShapeshiftExclude": 0x40000002, "ShapeshiftMask": 0,
    "CastingTimeIndex": 1, "RangeIndex": 1, "BaseLevel": 20, "SpellLevel": 20, "ManaCostPct": 35, "ManaCost": 0,
    "EffectAura_1": 36, "EffectMiscValue_1": kit.FORM_CAT, "EffectAura_2": 77, "EffectMiscValue_2": 17,
    "ImplicitTargetA_1": 1, "ImplicitTargetA_2": 1, "SpellVisualID_1": 4228, "ActiveIconID": 122, "StanceBarOrder": 2,
    "StartRecoveryCategory": 133, "StartRecoveryTime": 1500, "SpellClassSet": 7, "SpellClassMask_1": 0x80000000,
    "SchoolMask": 1, "EquippedItemClass": -1, "NameSubtext_Lang_enUS": "Shapeshift",
}


class FormGateTest(unittest.TestCase):
    def test_the_forms_are_cat_form_with_a_look(self):
        for stem, aura, form, look in FORMS:
            with self.subTest(stem):
                reg = registry.load_class_file(TOOL_ROOT / f"source/world/mystic_enchants_{stem}.py", ids_cfg=IDS)
                spell = next(s for s in reg.spells if s["id"] == form)
                row = build.build_spell_row(spell, ReuseContext({}, IDS))
                self.assertEqual({c: row[c] for c in CAT_FORM}, CAT_FORM)
                self.assertEqual(row["Attributes"], kit.CAT_FORM_ATTR0 | kit.ATTR0_NO_IMMUNITIES)
                self.assertEqual((row["EffectAura_3"], row["EffectMiscValue_3"]), (56, look))
                bound = {(r["spell_id"], r["ScriptName"]) for r in reg.spell_script_names}
                self.assertLessEqual({(form, kit.FORM_SCRIPT), (form, kit.FORM_AURA_SCRIPT),
                                      (aura, kit.FORM_GATE_SCRIPT)}, bound)

    def test_the_scripts_are_registered(self):
        scripts = CORE / "src/server/scripts/Custom"
        cpp = (scripts / "custom_enchant_form_gate.cpp").read_text(encoding="utf-8")
        for name in (kit.FORM_SCRIPT, kit.FORM_AURA_SCRIPT, kit.FORM_GATE_SCRIPT):
            self.assertIn(f"RegisterSpellScript({name})", cpp)
        self.assertIn("    AddSC_custom_enchant_form_gate();",
                      (scripts / "custom_script_loader.cpp").read_text(encoding="utf-8"))
        # Without a listener a form cannot be cast.
        for stem, *_ in FORMS:
            self.assertIn("FormGate::Register(",
                          (scripts / f"custom_enchant_{stem}.cpp").read_text(encoding="utf-8"))


if __name__ == "__main__":
    unittest.main()
