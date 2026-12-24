"""
Molten Core build D10, Ragnaros: source/npcs/molten_core/ragnaros.py and
data/sql/updates/pending_db_world/rev_ragnaros_molten_core.sql against the C++ they must agree with
(modules/mod-dungeon-bosses src/MoltenCore/RagnarosLogic.h and boss_ragnaros_rework.cpp). The slices, the script names
and the skeleton's rev are lib/test_mcore_npcs.py's.

Reads files only, so it passes before and after a write run.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_mcore_ragnaros.py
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

from lib import test_mcore_npcs as npcs  # noqa: E402
from lib.dsl.dungeon_kit import RESOLVE_SCRIPT  # noqa: E402
from source.npcs.molten_core import _visuals as visuals  # noqa: E402

FILE = npcs.PACKAGE / "ragnaros.py"
LOGIC = npcs.MODULE_DIR / "RagnarosLogic.h"
CPP = npcs.MODULE_DIR / "boss_ragnaros_rework.cpp"
SQL = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_ragnaros_molten_core.sql"

RAGNAROS, SON_OF_FLAME = 11502, 12143
SPELLS = range(225680, 225718)
AURA_PERIODIC_DAMAGE, AURA_DUMMY, AURA_TAKEN = 3, 4, 87
FIRE = 1 << 2


def _constants(path: Path) -> SimpleNamespace:
    """A declaration file's top-level literals (the module itself only loads inside the registry)."""
    values = {}
    for node in ast.parse(path.read_text(encoding="utf-8")).body:
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name):
            try:
                values[node.targets[0].id] = ast.literal_eval(node.value)
            except ValueError:
                continue
    return SimpleNamespace(**values)


dt = _constants(FILE)

HITS = (dt.SPELL_SMASH_HIT, dt.SPELL_WAVE_HIT, dt.SPELL_TRAP_HIT, dt.SPELL_WRATH_HIT, dt.SPELL_HAND_HIT,
        dt.SPELL_LAVA_LANDING, dt.SPELL_SPLIT_HIT, dt.SPELL_SUPERNOVA_HIT, dt.SPELL_FLAMES_HIT, dt.SPELL_MAGMA_BLAST,
        dt.SPELL_SEED_HIT, dt.SPELL_METEOR_HIT)


def _amount(effect: dict) -> int:
    return int(effect["base_points"]) + int(effect.get("die_sides") or 0)


class RagnarosDataTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = npcs.load_package()
        cls.common = npcs.load_common()
        cls.spells = {int(e["id"]): e for e in reg.spells if 225680 <= int(e["id"]) <= 225799}
        cls.scripts = {int(e["spell_id"]): e["ScriptName"] for e in reg.spell_script_names
                       if int(e["spell_id"]) in SPELLS}
        cls.edits = {int(r["entry"]): r for r in reg.creature_template_edits}
        cls.minted = {int(r["entry"]): r for r in reg.creature_templates if 302355 <= int(r["entry"]) <= 302374}
        cls.logic = LOGIC.read_text(encoding="utf-8")
        cls.cpp = CPP.read_text(encoding="utf-8")
        cls.rev = npcs.statements(SQL)

    def _number(self, name: str) -> float:
        found = re.findall(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", self.logic)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _visual(self, spell_id: int) -> int:
        return int(self.spells[spell_id]["raw_overrides"].get("SpellVisualID_1") or 0)

    def _duration(self, spell_id: int) -> int:
        return int(self.spells[spell_id]["duration_ms"])

    def test_the_file_parses_and_names_its_owner(self):
        self.assertIn("Molten Core build D10:", ast.get_docstring(ast.parse(FILE.read_text(encoding="utf-8"))))

    def test_the_header_names_the_same_ids(self):
        ids = {n: int(v) for n, v in re.findall(r"\b(SPELL_[A-Z_]+)\s*=\s*(225[67]\d\d),", self.logic)}
        self.assertEqual(sorted(ids.values()), list(SPELLS))
        self.assertEqual(sorted(self.spells), list(SPELLS))
        self.assertIn(f"kSpellLast = {SPELLS[-1]};", self.logic)
        bands = ("SPELL_FLAMES_NEAR", "SPELL_FLAMES_MIDDLE", "SPELL_FLAMES_FAR")
        for name, value in ids.items():
            with self.subTest(name=name):
                self.assertEqual(getattr(dt, name), value)
                if name not in bands:
                    self.assertRegex(self.cpp, rf"\b{name}\b")
        # The script reaches the band looks through the header, near first.
        self.assertEqual([ids[name] for name in bands], [225704, 225705, 225706])
        self.assertIn("return SPELL_FLAMES_NEAR + static_cast<std::uint32_t>(band);", self.logic)
        self.assertIn("SpellOfBand(", self.cpp)

    def test_the_creatures(self):
        self.assertEqual(self.edits[RAGNAROS]["ScriptName"], "boss_ragnaros_rework")
        self.assertEqual(self.edits[SON_OF_FLAME]["ScriptName"], dt.SCRIPT_ADD)
        for entry in (RAGNAROS, SON_OF_FLAME):
            self.assertEqual(self.edits[entry]["AIName"], "")
        self.assertEqual(sorted(self.minted), [dt.NPC_LIVING_METEOR, dt.NPC_MOLTEN_ELEMENTAL])
        self.assertEqual(self.minted[dt.NPC_LIVING_METEOR]["ScriptName"], dt.SCRIPT_ADD)
        self.assertEqual(self.minted[dt.NPC_MOLTEN_ELEMENTAL]["ScriptName"], dt.SCRIPT_ELEMENTAL)
        # Players may kill the elemental, and never target the meteor.
        self.assertEqual(int(self.minted[dt.NPC_MOLTEN_ELEMENTAL]["unit_flags"]), 0)
        self.assertEqual(int(self.minted[dt.NPC_LIVING_METEOR]["unit_flags"]), 0x2 | 0x02000000)
        self.assertRegex(self.logic, rf"NPC_LIVING_METEOR\s*=\s*{dt.NPC_LIVING_METEOR},")
        self.assertRegex(self.logic, rf"NPC_MOLTEN_ELEMENTAL\s*=\s*{dt.NPC_MOLTEN_ELEMENTAL},")
        self.assertIn(f'kAddScript[] = "{dt.SCRIPT_ADD}"', self.logic)
        self.assertIn(f'kElementalScript[] = "{dt.SCRIPT_ELEMENTAL}"', self.logic)
        for script in (dt.SCRIPT_ADD, dt.SCRIPT_ELEMENTAL):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script},", self.cpp)

    def test_the_hits_are_resolve_copies(self):
        self.assertEqual(self.scripts, {**{spell: RESOLVE_SCRIPT for spell in HITS},
                                        dt.SPELL_BURNING_WOUND: dt.SCRIPT_REFFLAT})
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertEqual(int(row["school"]), FIRE)

    def test_no_hit_applies_weakened(self):
        # s7 #21 A: every hit is 50% and up but the Wrath, the Hand and the trap, which are exempt.
        self.assertNotRegex(self.cpp, r"[Ww]eakened\s*=\s*true|\.Weakened\(\)|\.Weakened\(true\)")

    def test_the_bars_and_marks_last_as_the_script_waits(self):
        smash = self._number("kSmashFollowMs") + self._number("kSmashLockMs")
        self.assertEqual(int(self.spells[dt.SPELL_SMASH_BAR]["cast_time_ms"]), smash)
        self.assertEqual(self._duration(dt.SPELL_SMASH_MARK), smash)
        self.assertEqual(int(self.spells[dt.SPELL_SPLIT_BAR]["cast_time_ms"]), self._number("kSplitRaiseMs"))
        self.assertEqual(self._duration(dt.SPELL_WRATH_MARK), self._number("kWrathMs"))
        self.assertEqual(self._duration(dt.SPELL_HAMMER_GLOW), self._number("kHammerMs"))
        for spell_id in (dt.SPELL_SEED_MARK, dt.SPELL_SEED_LOOK):
            self.assertEqual(self._duration(spell_id), self._number("kSeedsMs"))
        for spell_id in (dt.SPELL_WAVE_LOOK, dt.SPELL_TRAP_LOOK, dt.SPELL_METEOR_TRAIL, dt.SPELL_METEOR_MARK):
            self.assertEqual(self._duration(spell_id), -1)

    def test_the_hammer_window(self):
        effect = self.spells[dt.SPELL_HAMMER_IN_FLOOR]["effect1"]
        self.assertEqual((effect["apply_aura"], _amount(effect), effect["misc_value"]),
                         (AURA_TAKEN, self._number("kHammerTakenPct"), 127))
        self.assertEqual(self._duration(dt.SPELL_HAMMER_IN_FLOOR), self._number("kHammerMs"))

    def test_burning_wound(self):
        row = self.spells[dt.SPELL_BURNING_WOUND]
        effect = row["effect1"]
        self.assertEqual((effect["apply_aura"], _amount(effect), effect["amplitude"]),
                         (AURA_PERIODIC_DAMAGE, self._number("kWoundHundredths"), self._number("kWoundTickMs")))
        self.assertEqual(row["raw_overrides"]["EffectMiscValueB_1"], self._number("kWoundHundredths"))
        self.assertEqual(row["raw_overrides"]["CumulativeAura"], self._number("kWoundCeiling"))
        self.assertEqual(self._duration(dt.SPELL_BURNING_WOUND), self._number("kWoundMs"))

    def test_nothing_can_be_dispelled(self):
        for spell_id, row in self.spells.items():
            with self.subTest(spell=spell_id):
                self.assertFalse(int(row.get("dispel") or 0))

    def test_the_looks(self):
        v = visuals
        looks = {
            dt.SPELL_SMASH_MARK: v.RAG_SV_SMASH_MARK, dt.SPELL_SMASH_LOOK: v.RAG_SV_SMASH_IMPACT,
            dt.SPELL_WAVE_LOOK: v.RAG_SV_WAVE_EMBERS, dt.SPELL_HAMMER_GLOW: v.RAG_SV_HAMMER_GLOW,
            dt.SPELL_TRAP_LOOK: v.RAG_SV_TRAP, dt.SPELL_TRAP_BURST: v.RAG_SV_TRAP_BURST,
            dt.SPELL_WRATH_LOOK: v.RAG_SV_WRATH, dt.SPELL_HAND_LOOK: v.RAG_SV_HAND,
            dt.SPELL_BURNING_WOUND: v.RAG_SV_BURNING_WOUND, dt.SPELL_SONS_RISE: v.RAG_SV_SONS_RISE,
            dt.SPELL_SUPERNOVA_LOOK: v.RAG_SV_SUPERNOVA, dt.SPELL_FLAMES_NEAR: v.RAG_SV_WALL[0],
            dt.SPELL_FLAMES_MIDDLE: v.RAG_SV_WALL[1], dt.SPELL_FLAMES_FAR: v.RAG_SV_WALL[2],
            dt.SPELL_MAGMA_BLAST: v.RAG_SV_MAGMA_BLAST, dt.SPELL_SEED_LOOK: v.RAG_SV_SEED,
            dt.SPELL_SEED_BURST: v.RAG_SV_SEED_BURST, dt.SPELL_ELEMENTAL_RISE: v.RAG_SV_MOLTEN_ELEMENTAL,
            dt.SPELL_METEOR_FALL: v.RAG_SV_METEOR_FALL, dt.SPELL_METEOR_TRAIL: v.RAG_SV_METEOR_TRAIL,
            dt.SPELL_METEOR_TOUCH: v.RAG_SV_METEOR_TOUCH, dt.SPELL_METEOR_MARK: v.RAG_SV_SMASH_MARK,
        }
        self.assertEqual({s: self._visual(s) for s in SPELLS if self._visual(s)}, looks)

    def test_the_rev(self):
        c = self.common
        texts = {n: int(v) for n, v in re.findall(r"\b((?:SAY|EMOTE)_[A-Z_]+)\s*=\s*(\d+),", self.logic)}
        lines = [c.boss_emote(texts["EMOTE_SMASH"], "%s begins to raise Sulfuras over $n!"),
                 c.boss_emote(texts["EMOTE_SPLIT"], "%s begins to bury Sulfuras!"),
                 c.boss_emote(texts["EMOTE_FLAMES"], "%s begins to set the floor alight!"),
                 c.boss_emote(texts["EMOTE_SEEDS"], "%s begins to sow molten seeds!"),
                 c.boss_emote(texts["EMOTE_METEORS"], "%s begins to call down living meteors!")]
        rendered = [" ".join(s.split()) for s in
                    c.creature_text_sql(RAGNAROS, lines, "Ragnaros - raid emote").split(";\n") if s]
        self.assertEqual(self.rev[0], "UPDATE `creature_text` SET `TextRange` = 3 WHERE `CreatureID` = 11502 AND "
                                      "`GroupID` IN (1, 3, 4, 5, 6, 7, 8, 9, 10)")
        self.assertEqual(self.rev[1:3], rendered)
        self.assertEqual(self.rev[3],
                         "UPDATE `creature_template_addon` SET `auras` = '' WHERE `entry` = 11502")
        self.assertEqual(sorted(v for n, v in texts.items() if n.startswith("SAY_")), [4, 5, 6, 7, 8, 9, 10])
        self.assertEqual(len(self.rev), 7)

    def test_the_buried_hammer(self):
        entry = int(re.search(r"GO_BURIED_SULFURAS = (\d+);", self.logic).group(1))
        template = self.rev[4]
        head, _, tail = template.partition(" VALUES ")
        columns = re.findall(r"`(\w+)`", head.split("(", 1)[1])
        row = ast.literal_eval(tail.split(" ON DUPLICATE")[0])
        self.assertEqual(len(columns), len(row))
        values = dict(zip(columns, row))
        self.assertEqual((values["entry"], values["type"], values["displayId"]), (entry, 5, visuals.RAG_GODI_HAMMER))
        self.assertEqual(self.rev[5], f"DELETE FROM `gameobject_template_addon` WHERE `entry` = {entry}")


if __name__ == "__main__":
    unittest.main()
