"""
Wailing Caverns build WP-D3: Lord Cobrahn's declarations (source/npcs/wailing_caverns/lord_cobrahn.py) against his C++
(modules/mod-dungeon-bosses src/WailingCaverns/CobrahnLogic.h, WailingCavernsRework.h kSpellsCobrahn) and the rulings:
the kick table (s7 #28 A: Healing Touch kickable, Lightning Bolt, Druid's Slumber and the rear never; rule 26: the
Slumber's school apart from the kick's; Venom Poison, the terrors not dispellable), the percent DoTs on the kit's
refflat script, the looks (s3.10: never SV 12437, 15199 and the other WRONG ones), the slice and the two helpers.

lord_cobrahn.py is loaded alone (a temporary package of _common.py, _visuals.py and lord_cobrahn.py), so the other boss
files never break it.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_cobrahn.py
"""

from __future__ import annotations

import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
LOGIC = MODULE_DIR / "CobrahnLogic.h"
REWORK = MODULE_DIR / "WailingCavernsRework.h"
REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_lord_cobrahn_wailing_caverns.sql"

_SCHOOL_NATURE = 8
_SCHOOL_SHADOW = 32
_EFFECT_HEAL = 10
_EFFECT_APPLY_AURA = 6
_AURA_PERIODIC_DAMAGE = 3
_AURA_MOD_DAMAGE_PERCENT_DONE = 79
_AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
_DISPEL_POISON = 4
_ATTR0_NO_IMMUNITIES = 0x20000000
_NEVER_VISUALS = {12437, 10713, 4999, 1445, 829, 3942, 6859, 201, 15199}     # handoff s3.10 "WRONG, never wired"


def _load():
    t = id_blocks
    with tempfile.TemporaryDirectory() as tmp:
        pkg = Path(tmp) / "wailing_caverns"
        pkg.mkdir()
        for name in ("_common.py", "_visuals.py", "lord_cobrahn.py"):
            shutil.copy(PACKAGE / name, pkg / name)
        return registry.load_class_package(
            pkg, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _cpp_enum(name: str) -> dict[str, int]:
    text = LOGIC.read_text(encoding="utf-8")
    body = text[text.index(f"enum {name}"):]
    body = body[:body.index("};")]
    return {k: int(v) for k, v in re.findall(r"(\w+)\s*=\s*(\d+),", body)}


def _cpp_const(name: str) -> str:
    found = re.findall(rf"\b{name} = ([^;]+);", LOGIC.read_text(encoding="utf-8"))
    assert len(found) == 1, name
    return found[0].strip()


def _school(s) -> int:
    return int(s.school)


class WailingCavernsCobrahnTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = _load()
        cls.spells = {int(s["id"]): s["_spell"] for s in cls.reg.spells}
        cls.text = (PACKAGE / "lord_cobrahn.py").read_text(encoding="utf-8")

    def test_spell_ids_match_the_header(self):
        cpp = _cpp_enum("CobrahnSpells")
        self.assertEqual(len(cpp), 19)
        self.assertEqual(set(self.spells), set(cpp.values()))
        found = re.findall(r"IdSlice constexpr kSpellsCobrahn\{ (\d+), (\d+) \};", REWORK.read_text(encoding="utf-8"))
        self.assertEqual(found, [("219560", "219619")])
        for spell_id in self.spells:
            self.assertTrue(219560 <= spell_id <= 219619, spell_id)
        for name, value in cpp.items():
            self.assertRegex(self.text, rf"\n{name} = {value}\n", name)

    def test_helpers_match_the_header(self):
        self.assertEqual(_cpp_enum("CobrahnCreatures"), {"NPC_DREAM_SERPENT": 301770, "NPC_WAKING_LIGHT": 301771})
        self.assertEqual(_cpp_enum("CobrahnGameObjects"), {"GO_WAKING_LIGHT": 301547})
        self.assertIn("(301547, 10, 90071, 'Waking Light'", REV.read_text(encoding="utf-8"))
        creatures = {int(c["entry"]): c for c in self.reg.creature_templates}
        serpent = creatures[301770]
        self.assertEqual(serpent["ScriptName"], "npc_wc_dream_serpent")
        self.assertIn('"npc_wc_dream_serpent"', LOGIC.read_text(encoding="utf-8"))
        self.assertEqual(serpent["RegenHealth"], 0)
        self.assertEqual(serpent["DamageModifier"], 0.0)
        self.assertEqual(serpent["CreatureImmunitiesId"], 1972)
        self.assertEqual(serpent["HealthModifier"], 73.91)     # the pool mirrors his percent (s3.6)
        self.assertEqual(serpent["faction"], 270)
        self.assertFalse(serpent["flags_extra"] & 0x1)          # never INSTANCE_BIND
        self.assertEqual(int(_cpp_const("kDisplaySerpent").split()[0]), 4435)

    def test_numbers_match_the_header(self):
        pairs = {
            "kVenomBiteHundredths": ("VENOM_BITE_HUNDREDTHS", 100), "kVenomBiteMs": ("VENOM_BITE_MS", 10000),
            "kVenomBiteCap": ("VENOM_BITE_CAP", 5), "kVenomStrikeHundredths": ("VENOM_STRIKE_HUNDREDTHS", 500),
            "kVenomStrikeMs": ("VENOM_STRIKE_MS", 10000), "kTerrorHundredths": ("TERROR_HUNDREDTHS", 100),
            "kTerrorCeiling": ("TERROR_CEILING", 255), "kSoulCeiling": ("SOUL_CEILING", 20),
            "kRearMs": ("REAR_MS", 3000), "kRecoilMs": ("RECOIL_MS", 6000), "kRecoilPct": ("RECOIL_PCT", 25),
            "kHealCastMs": ("HEAL_CAST_MS", 2500), "kBoltCastMs": ("BOLT_CAST_MS", 3000),
            "kSlumberCastMs": ("SLUMBER_CAST_MS", 2500),
        }
        for cpp, (py, value) in pairs.items():
            self.assertEqual(int(_cpp_const(cpp).split()[0]), value, cpp)
            self.assertRegex(self.text, rf"\n{py} = {value}\b", py)

    def test_kick_table(self):
        bar = self.spells[219572]
        self.assertEqual(bar.raw_overrides["InterruptFlags"], 15)
        self.assertEqual(bar.raw_overrides["PreventionType"], 1)
        self.assertEqual(bar.cast_time_ms, 2500)
        self.assertEqual(_school(bar), _SCHOOL_NATURE)
        self.assertEqual(int(self.spells[219573].effects[0].type), _EFFECT_HEAL)
        for spell_id, cast in ((219574, 3000), (219576, 2500), (219561, 3000)):
            s = self.spells[spell_id]
            self.assertEqual(s.raw_overrides["InterruptFlags"], 0, spell_id)
            self.assertEqual(s.raw_overrides["PreventionType"], 0, spell_id)
            self.assertEqual(s.cast_time_ms, cast, spell_id)
        # rule 26 / 83: Druid's Slumber never shares the kick's school
        self.assertNotEqual(_school(self.spells[219576]), _school(bar))
        self.assertEqual(_school(self.spells[219576]), _SCHOOL_SHADOW)

    def test_dots_and_auras(self):
        for spell_id, hundredths, duration, stacks, dispel in ((219564, 100, 10000, 5, _DISPEL_POISON),
                                                               (219565, 500, 10000, 0, _DISPEL_POISON),
                                                               (219566, 100, -1, 255, 0), (219567, 100, -1, 255, 0)):
            s = self.spells[spell_id]
            e = s.effects[0]
            self.assertEqual(int(e.apply_aura), _AURA_PERIODIC_DAMAGE, spell_id)
            self.assertEqual(e.base_points + 1, hundredths, spell_id)
            self.assertEqual(e.amplitude, 1000, spell_id)
            self.assertEqual(s.duration_ms, duration, spell_id)
            self.assertEqual(s.raw_overrides["CumulativeAura"], stacks, spell_id)
            self.assertEqual(s.dispel, dispel, spell_id)
            self.assertIn("spell_dungeon_refflat_periodic", self.text)
        # the terrors: not dispellable and NO_IMMUNITIES (rule 27); Shadow (rule 2: per-stack damage never Physical)
        for spell_id in (219566, 219567):
            self.assertTrue(self.spells[spell_id].attributes & _ATTR0_NO_IMMUNITIES)
            self.assertEqual(_school(self.spells[spell_id]), _SCHOOL_SHADOW)
        recoil = self.spells[219562].effects[0]
        self.assertEqual(int(recoil.apply_aura), _AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(recoil.base_points, 25)
        self.assertEqual(self.spells[219562].duration_ms, 6000)
        soul = self.spells[219571]
        self.assertEqual(int(soul.effects[0].apply_aura), _AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(soul.effects[0].base_points, 10)
        self.assertEqual(soul.raw_overrides["CumulativeAura"], 20)

    def test_looks(self):
        for spell_id, s in self.spells.items():
            self.assertNotIn(s.raw_overrides.get("SpellVisualID_1", 0), _NEVER_VISUALS, spell_id)
        expected = {219562: 90554, 219563: 813, 219564: 10683, 219566: 90554, 219567: 94007, 219569: 8083,
                    219570: 344, 219571: 90554, 219572: 58, 219573: 58, 219574: 173, 219576: 87, 219577: 7402,
                    219578: 14991}
        for spell_id, visual in expected.items():
            self.assertEqual(self.spells[spell_id].raw_overrides["SpellVisualID_1"], visual, spell_id)

    def test_rev_texts(self):
        rev = REV.read_text(encoding="utf-8")
        self.assertIn("DELETE FROM `creature_text` WHERE `CreatureID` = 3669 AND `GroupID` BETWEEN 1 AND 6;", rev)
        for line in ("opens a door into the dream. Something vast is coiled inside!",
                     "The air shimmers as something strikes from the dream!",
                     "The Dream Serpent reels, and %s recoils with it!", "Enough! See what I truly am!",
                     "One half of %s still lives. The other stirs again!", "The dreamer... sleeps on..."):
            self.assertIn(line, rev)
        # boss emotes are type 41 (rule 2), the yells 14
        self.assertEqual(len(re.findall(r"\(3669, [1235], 0, '[^']*(?:''[^']*)*', 41,", rev)), 4)
        self.assertEqual(len(re.findall(r"\(3669, [46], 0, '[^']*', 14,", rev)), 2)


if __name__ == "__main__":
    unittest.main()
