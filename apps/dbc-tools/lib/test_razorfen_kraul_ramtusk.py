"""
Razorfen Kraul build WP-D4, Overlord Ramtusk: source/npcs/razorfen_kraul/overlord_ramtusk.py against its C++
(modules/mod-dungeon-bosses src/RazorfenKraul/RamtuskLogic.h, boss_overlord_ramtusk_rework.cpp) and its SQL rev.

Checks:
  - the spells sit in Ramtusk's slice (220590-220618 of 220590-220649) and RamtuskLogic.h names the same ids at the
    same offsets and the same count; the creatures are the shared header's 301885-301887;
  - the held banners are positive, endless, cancellable dummy auras with WP-V's RA_HELD / RA_HELD_CURSED; the Mark
    stacks to the header's ceiling, survives a death and cannot be cancelled; Rally and the planted aura are the
    header's percents;
  - Reclaim and Thunderclap must land (InterruptFlags 0) at the header's cast times; Healing Wave and the bandage are
    kickable; the click is the header's 1 s; the spear, the axe and the clap are resolve copies; the script hits
    ignore caster modifiers, are never Physical and are not resolve-bound; Off Balance and the slow match the header;
    the looks carry WP-V's RA_ ids;
  - the boss's binding is S0's (no faction, no DamageModifier); the Spearhide carries S0's script, level 26,
    HealthModifier 5.3333 (the shared header's 4,000 on the level 26 warrior base 750) and both assist flags; the new
    creatures carry their scripts, displays and level 60 health (40,000), the banner friendly and scriptless;
  - the SQL rev writes creature_text_sql(4420, TEXTS, TEXT_COMMENT) (whitespace aside), keeps group 0, adds the one
    npc_spellclick_spells row and touches no spawn, faction, path or SmartAI.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_kraul_ramtusk.py
"""

from __future__ import annotations

import importlib
import re
import shutil
import sys
import tempfile
import types
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenKraul"
HEADER = MODULE_DIR / "RamtuskLogic.h"
SHARED_HEADER = MODULE_DIR / "RazorfenKraulRework.h"
SCRIPT = MODULE_DIR / "boss_overlord_ramtusk_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_overlord_ramtusk_razorfen_kraul.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_kraul"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(220590, 220650)
(PLANT_LOOK, SHOUT_LOOK, WAR_BANNER, BANNER_MEND, TEAR_OUT, HELD, HELD_CURSED, RALLY, MARK, BURN, RECLAIM, WAR_CRY,
 CHARGE_LOOK, RECLAIM_HIT, OFF_BALANCE, SPEAR_HIT, SPEAR_LOOK, CLAP_BAR, CLAP_HIT, CLAP_SLOW, HEALING_WAVE,
 HEALING_WAVE_HEAL, BANDAGE, BANDAGE_HEAL, AXE_LOOK, AXE_HIT, FRENZY, FIXATE_LOOK, BERSERKER_SWING) = range(220590,
                                                                                                          220619)
RAMTUSK = 4420
SPEARHIDE = 4438
BANNER = 301885
TOTEMIC = 301886
BERSERKER = 301887
SPEARHIDE_BASE_HEALTH = 750         # creature_classlevelstats warrior 26 basehp0 (SELECT 2026-12-10)
WARRIOR_60_BASE_HEALTH = 3052
PALADIN_60_BASE_HEALTH = 2442

AURA_DUMMY = 4
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_DAMAGE_PERCENT_TAKEN = 87
AURA_MOD_DECREASE_SPEED = 33
AURA_MOD_MELEE_HASTE = 138
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_HEAL = 10
SCHOOL_NORMAL = 0
RESOLVE = "spell_boss_mechanics_resolve"
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR0_NO_AURA_CANCEL = 0x80000000
ATTR2_ALLOW_DEAD_TARGET = 0x00000001
ATTR3_ALLOW_AURA_WHILE_DEAD = 0x00100000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_kraul"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "overlord_ramtusk.py"):
            if (PACKAGE / name).exists():
                shutil.copy(PACKAGE / name, package / name)
        t = id_blocks
        return registry.load_class_package(
            package, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _module(name: str):
    """A package module with its relative imports, as a throwaway package `rfk_d4`."""
    if "rfk_d4" not in sys.modules:
        pkg = types.ModuleType("rfk_d4")
        pkg.__path__ = [str(PACKAGE)]
        sys.modules["rfk_d4"] = pkg
    return importlib.import_module(f"rfk_d4.{name}")


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    if not match:
        match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*(\d+)", text, re.M))
    if name not in values:
        alias = re.search(rf"^{name}\s*=\s*([A-Z_0-9]+)", text, re.M)
        return int(values[alias.group(1)])
    return int(values[name])


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _attrs(spell: dict) -> int:
    return int(spell.get("attributes") or 0) & 0xFFFFFFFF


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class RamtuskDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(c["entry"]): c for c in reg.creature_templates}
        cls.models = {int(m["CreatureID"] if "CreatureID" in m else m["entry"]): m
                      for m in reg.creature_template_models}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(PLANT_LOOK, BERSERKER_SWING + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_kraul", {"spell": mine}), [])
        names = dict(re.findall(r"(SPELL_RT_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({PLANT_LOOK + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = PACKAGE.joinpath("overlord_ramtusk.py").read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {PLANT_LOOK + int(offset)}\b", name)
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsRamtusk{ 220590, 220649 }", shared)
        for name, entry in (("NPC_WAR_BANNER", BANNER), ("NPC_TOTEMIC", TOTEMIC), ("NPC_BERSERKER", BERSERKER)):
            self.assertRegex(shared, rf"{name}\s*=\s*{entry},")
            self.assertRegex(dt, rf"\b{name} = {entry}\b")

    def test_banner_auras(self):
        for spell_id, visual in ((HELD, "RA_HELD"), (HELD_CURSED, "RA_HELD_CURSED")):
            s = self.spells[spell_id]
            self.assertEqual(int(s["duration_ms"]), -1)
            self.assertEqual(int(_effect(s)["apply_aura"]), AURA_DUMMY)
            self.assertFalse(_attrs(s) & ATTR0_AURA_IS_DEBUFF)      # positive: the client may cancel it
            self.assertFalse(_attrs(s) & ATTR0_NO_AURA_CANCEL)      # the cancel is the human throw
            self.assertEqual(_raw(s, "SpellVisualID_1"), _visual(visual))
        mark = self.spells[MARK]
        self.assertEqual(int(mark["duration_ms"]), -1)
        self.assertEqual(_raw(mark, "CumulativeAura"), int(_header_number("kMarkCeiling")))
        self.assertTrue(_raw(mark, "AttributesEx3") & ATTR3_ALLOW_AURA_WHILE_DEAD)
        self.assertTrue(_raw(mark, "AttributesEx2") & ATTR2_ALLOW_DEAD_TARGET)   # R-1-A n1: a holder who just died
        self.assertTrue(_attrs(mark) & ATTR0_NO_AURA_CANCEL)
        self.assertEqual(_raw(mark, "SpellVisualID_1"), _visual("RA_MARKS"))
        rally = _effect(self.spells[RALLY])
        self.assertEqual(int(rally["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(rally["base_points"]), int(_header_number("kRallyPct")))
        planted = _effect(self.spells[WAR_BANNER])
        self.assertEqual(int(planted["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(planted["base_points"]), int(_header_number("kPlantedDamagePct")))

    def test_bars(self):
        for spell_id, cast in ((RECLAIM, "kReclaimCastMs"), (CLAP_BAR, "kClapWarnMs")):
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(cast)))
            self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
            self.assertEqual(_raw(bar, "InterruptFlags"), 0)
            self.assertEqual(_raw(bar, "PreventionType"), 0)
        for spell_id, cast in ((HEALING_WAVE, "kWaveCastMs"), (BANDAGE, "kBandageCastMs")):
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(cast)))
            self.assertEqual(_raw(bar, "InterruptFlags"), 15)
            self.assertEqual(_raw(bar, "PreventionType"), 1)
        # the kick table (R-1-A m1): his must-land bars never share a school with his kickable bandage, so a kick on
        # it never locks Reclaim or Thunderclap (Healing Wave is the Totemic's, a different caster)
        kickable = {int(self.spells[BANDAGE]["school"])}
        for spell_id in (RECLAIM, CLAP_BAR):
            self.assertNotIn(int(self.spells[spell_id]["school"]), kickable, spell_id)
        click = self.spells[TEAR_OUT]
        self.assertEqual(int(click["cast_time_ms"]), int(_header_number("kTearOutMs")))
        self.assertEqual(int(_effect(click)["apply_aura"]), AURA_DUMMY)
        self.assertGreater(int(click["duration_ms"]), 250)        # the job polls every 250 ms

    def test_hits(self):
        for spell_id in (SPEAR_HIT, CLAP_HIT, AXE_HIT):
            self.assertIn((spell_id, RESOLVE), self.scripts)
        for spell_id in (BURN, WAR_CRY, RECLAIM_HIT, BERSERKER_SWING):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_SCHOOL_DAMAGE)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
            self.assertNotEqual(int(s["school"]), SCHOOL_NORMAL)     # armor never bends a script percent
            self.assertNotIn((spell_id, RESOLVE), self.scripts)
        for spell_id in (BANNER_MEND, HEALING_WAVE_HEAL, BANDAGE_HEAL):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["type"]), EFFECT_HEAL)
            self.assertTrue(_raw(s, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)

    def test_auras_and_looks(self):
        off = self.spells[OFF_BALANCE]
        self.assertEqual(int(off["duration_ms"]), int(_header_number("kOffBalanceMs")))
        self.assertEqual(int(off.get("mechanic") or 0), 0)          # never a stun his immunity strips
        self.assertEqual(int(_effect(off)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_TAKEN)
        self.assertEqual(int(_effect(off)["base_points"]), int(_header_number("kOffBalancePct")))
        slow = self.spells[CLAP_SLOW]
        self.assertEqual(int(slow["duration_ms"]), int(_header_number("kSlowMs")))
        self.assertEqual(int(_effect(slow)["apply_aura"]), AURA_MOD_DECREASE_SPEED)
        self.assertEqual(int(slow.get("dispel") or 0), 0)           # no dispel list
        frenzy = _effect(self.spells[FRENZY])
        self.assertEqual(int(frenzy["apply_aura"]), AURA_MOD_MELEE_HASTE)
        self.assertEqual(int(frenzy["base_points"]) + int(frenzy["die_sides"]),
                         int(_header_number("kFrenzyHastePct")))
        for spell_id, name in ((PLANT_LOOK, "RA_PLANT"), (SHOUT_LOOK, "RA_SHOUT"), (CHARGE_LOOK, "RA_CHARGE"),
                               (OFF_BALANCE, "RA_OFF_BALANCE"), (SPEAR_LOOK, "RA_SPEAR"), (CLAP_BAR, "RA_CLAP"),
                               (HEALING_WAVE, "RA_HEAL"), (BANDAGE, "RA_HEAL"), (AXE_LOOK, "RA_SPEAR_ALT_2"),
                               (FRENZY, "RA_FRENZY"), (FIXATE_LOOK, "RA_FIXATE")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        # never wire SV 6801 or 862 (V: WRONG), never SV 519 as a charge
        for s in self.spells.values():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), (6801, 862, 519))

    def test_bindings(self):
        self.assertEqual(len(self.edits[RAMTUSK]), 1)
        boss = self.edits[RAMTUSK][0]
        self.assertEqual(boss.get("ScriptName"), "boss_overlord_ramtusk_rework")
        self.assertEqual(boss.get("AIName"), "")
        self.assertNotIn("faction", boss)
        self.assertNotIn("DamageModifier", boss)
        self.assertEqual(len(self.edits[SPEARHIDE]), 1)
        add = self.edits[SPEARHIDE][0]
        self.assertEqual(add.get("ScriptName"), "npc_rfk_spearhide_rework")
        self.assertEqual(add.get("AIName"), "")
        self.assertNotIn("faction", add)
        self.assertEqual(int(add["minlevel"]), 26)
        self.assertEqual(int(add["maxlevel"]), 26)
        normal = int(re.search(r"kSpearhide\{ (\d+), \d+ \}", SHARED_HEADER.read_text(encoding="utf-8")).group(1))
        self.assertEqual(round(float(add["HealthModifier"]) * SPEARHIDE_BASE_HEALTH), normal)
        self.assertEqual(int(add["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)

    def test_new_creatures(self):
        banner = self.creatures[BANNER]
        self.assertEqual(int(banner["faction"]), 35)
        self.assertEqual(banner.get("ScriptName") or "", "")
        self.assertEqual(float(banner["DamageModifier"]), 0.0)
        self.assertEqual(int(banner["unit_flags"]), 0)              # selectable: the click
        self.assertTrue(int(banner["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        script = SCRIPT.read_text(encoding="utf-8")
        for entry, script_name, base, cls in ((TOTEMIC, "npc_rfk_war_band_totemic_rework", PALADIN_60_BASE_HEALTH, 2),
                                              (BERSERKER, "npc_rfk_war_band_berserker_rework",
                                               WARRIOR_60_BASE_HEALTH, 1)):
            c = self.creatures[entry]
            self.assertEqual(c["ScriptName"], script_name)
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script_name},", script)
            self.assertEqual(int(c["minlevel"]), 60)
            self.assertEqual(int(c["maxlevel"]), 60)
            self.assertEqual(int(c["unit_class"]), cls)
            self.assertAlmostEqual(float(c["HealthModifier"]) * base, 40000, delta=5)
            self.assertEqual(int(c["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)
        self.assertEqual(float(self.creatures[BERSERKER]["DamageModifier"]), 0.0)   # the swing is the script's
        displays = {k: int(m.get("CreatureDisplayID") or m.get("display_id") or 0) for k, m in self.models.items()}
        self.assertEqual(displays.get(BANNER), _visual("DISPLAY_BANNER"))
        self.assertEqual(displays.get(TOTEMIC), _visual("DISPLAY_TOTEMIC"))
        self.assertEqual(displays.get(BERSERKER), _visual("DISPLAY_BERSERKER"))


class RamtuskSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = SQL_REV.read_text(encoding="utf-8")
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_block(self):
        # The DT file builds creature rows at import (it needs generate's column list), so its TEXTS are read back
        # from the source and rendered with the shared helper.
        common = _module("_common")
        source = PACKAGE.joinpath("overlord_ramtusk.py").read_text(encoding="utf-8")
        block = re.search(r"^TEXTS = \[\n(.*?)^\]", source, re.M | re.S).group(1)
        lines = [getattr(common, kind)(int(group), text.replace("\\'", "'"))
                 for kind, group, text in re.findall(r"^\s+(yell|boss_emote|say)\((\d+), '((?:[^'\\]|\\.)*)'\),",
                                                     block, re.M)]
        self.assertEqual(len(lines), len(re.findall(r"^\s+\w+\(\d+,", block, re.M)))
        self.assertEqual(sorted(line["group"] for line in lines), list(range(1, int(_header_number("kTextCount")))))
        comment = re.search(r"^TEXT_COMMENT = '(.*)'$", source, re.M).group(1)
        rendered = [" ".join(s.split()) for s in
                    common.creature_text_sql(RAMTUSK, lines, comment).split(";") if s.strip()]
        for statement in rendered:
            self.assertIn(statement, self.statements)
        texts = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(texts, rendered)
        self.assertNotIn("`GroupID` IN (0", " ".join(texts))     # the stock "Victory!" stays

    def test_spellclick(self):
        self.assertIn("DELETE FROM `npc_spellclick_spells` WHERE `npc_entry` = 301885", self.statements)
        self.assertIn("INSERT INTO `npc_spellclick_spells` (`npc_entry`, `spell_id`, `cast_flags`, `user_type`) "
                      f"VALUES ({BANNER}, {TEAR_OUT}, 1, 0)", self.statements)

    def test_touches_nothing_else(self):
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "movementtype", "creature_template",
                     "spawnmask", "update `creature`"):
            self.assertNotIn(word, body, word)
        self.assertEqual(len(self.statements), 2 + 2)


if __name__ == "__main__":
    unittest.main()
