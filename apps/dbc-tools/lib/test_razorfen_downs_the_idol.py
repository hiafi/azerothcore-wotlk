"""
Razorfen Downs build WP-D1, The Idol and Plaguemaw: source/npcs/razorfen_downs/the_idol.py against its C++
(modules/mod-dungeon-bosses src/RazorfenDowns/IdolLogic.h, boss_the_idol_rework.cpp) and its SQL rev.

Checks:
  - the twenty-eight spells sit in the slice (221600-221627 of 221600-221699) and IdolLogic.h names the same ids at
    the same offsets and the same count; the wave units and the idol triggers are 301970-301975 on both sides;
  - the kick table: Flame Strike, Stoke the Oven and Bloodlust are kickable (InterruptFlags 15, PreventionType 1);
    the Chef's two bars and Putrid Belch must land (0 and 0), and no must-land bar of a unit shares a school with
    that unit's kickable bars (rule 124); the bars' lengths are the header's;
  - the registry hits are resolve copies of the right school; Oven Heat is the refflat periodic at the header's
    hundredths and tick, stacking with no design cap; Glutted, Battle Command and Bloodlust carry the header's values;
    Putrid Stench is a Disease and Bloodlust is Magic (the cure and purge lists); the marks outlast their warnings;
  - the looks carry WP-V's ids and never the WRONG stock ones (SV 1483, 8989, 118);
  - the wave units carry the wave script (registered in the boss file), no XP, no loot, both assist flags and V's
    displays; the triggers are not-selectable, not-attackable helpers; the mouth carries the mouth script;
  - Plaguemaw's edit is S0's binding plus the subname; Belnistrasz's is S0's alone;
  - the SQL rev writes the four creature_text_sql blocks (whitespace aside) and nothing else; Belnistrasz's groups
    are the header's (10-17: his stock 0-7 stay); no text says "cancel" (LS N21).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_razorfen_downs_the_idol.py
"""

from __future__ import annotations

import importlib.util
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

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "RazorfenDowns"
HEADER = MODULE_DIR / "IdolLogic.h"
BOSS_FILE = MODULE_DIR / "boss_the_idol_rework.cpp"
SHARED_HEADER = MODULE_DIR / "RazorfenDownsRework.h"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_the_idol_razorfen_downs.sql"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "razorfen_downs"
DT_FILE = PACKAGE / "the_idol.py"
VISUALS = PACKAGE / "_visuals.py"

SLICE = range(221600, 221700)
FIRST = 221600
(OVEN_HEAT, FLAME_SPIT, SPIT_FAT, STRIKE_BAR, STRIKE, BREATH, BREATH_LOOK, BREATH_MARK, BATTLE_COMMAND, COMMANDED,
 HOOK_BAR, HOOK, HOOK_LOOK, CLEAVER_BAR, CLEAVER, DEVOUR_LOOK, GLUTTED, BELCH_BAR, BELCH, STENCH, BELCH_MARK,
 STOKE_BAR, LUST_BAR, LUST, HUNGRY, OVEN_FLARE, SPIT_LOOK, BELCH_BURST) = range(221600, 221628)
CREATURES = range(301970, 301976)
PATRON, FLAMECALLER, CAPTAIN, CHEF, OVEN, MOUTH = CREATURES
WAVE = (PATRON, FLAMECALLER, CAPTAIN, CHEF)
PLAGUEMAW = 7356
BELNISTRASZ = 8516
WAVE_SCRIPT = "npc_rfd_idol_wave_rework"
MOUTH_SCRIPT = "npc_rfd_idol_mouth_rework"

SCHOOL_PHYSICAL = 1                 # the spell row keeps the school mask
SCHOOL_FIRE = 4
SCHOOL_NATURE = 8
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_PERIODIC_DAMAGE = 3
AURA_MOD_CASTING_SPEED_NOT_STACK = 65
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_TOTAL_STAT_PERCENTAGE = 137
AURA_MOD_MELEE_HASTE = 138
DISPEL_MAGIC = 1
DISPEL_DISEASE = 3
RESOLVE = "spell_boss_mechanics_resolve"
REFFLAT = "spell_dungeon_refflat_periodic"
FLAGS_EXTRA_NO_XP = 0x40
FLAGS_EXTRA_ASSIST = 0x02000000 | 0x04000000
UNIT_FLAGS_HELPER = 0x2 | 0x02000000
ATTR2_DO_NOT_RESET_COMBAT_TIMERS = 0x00020000
CU_AURA_CANNOT_BE_SAVED = 0x01000000   # SpellInfo.h SPELL_ATTR0_CU_AURA_CANNOT_BE_SAVED
WRONG_SVS = (1483, 8989, 118)       # VR: Flame Breath unscaled, Flame Strike unscaled, Slime Pool
DISPLAY_INVISIBLE_STALKER = 30844


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "razorfen_downs"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "the_idol.py"):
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


def _common():
    """_common.py alone (no relative imports), for creature_text_sql."""
    spec = importlib.util.spec_from_file_location("rfd_d1_common", PACKAGE / "_common.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def _texts():
    """the_idol.py's text blocks (entry -> (lines, comment)), read from its source (importing the file needs the
    registry's columns)."""
    common = _common()
    src = DT_FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT_BELNISTRASZ =")
    end = src.index("\n\n\n", start)
    namespace = {"yell": common.yell, "say": common.say, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    blocks = {
        BELNISTRASZ: (namespace["TEXTS_BELNISTRASZ"], namespace["TEXT_COMMENT_BELNISTRASZ"]),
        MOUTH: (namespace["TEXTS_MOUTH"], namespace["TEXT_COMMENT_MOUTH"]),
        PLAGUEMAW: (namespace["TEXTS_PLAGUEMAW"], namespace["TEXT_COMMENT_PLAGUEMAW"]),
        CHEF: (namespace["TEXTS_CHEF"], namespace["TEXT_COMMENT_CHEF"]),
    }
    return common, blocks


def _raw(spell: dict, column: str) -> int:
    return int((spell.get("raw_overrides") or {}).get(column, 0) or 0)


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _header_nh(name: str) -> tuple[float, float]:
    match = re.search(rf"\b{name}\{{\s*(-?[\d.]+)f?,\s*(-?[\d.]+)f?\s*\}};", _header())
    assert match, name
    return float(match.group(1)), float(match.group(2))


def _visual(name: str) -> int:
    text = VISUALS.read_text(encoding="utf-8")
    values = dict(re.findall(r"^([A-Z_0-9]+)\s*=\s*([A-Z_0-9.]+)", text, re.M))
    value = values[name]
    while not value.isdigit():          # an alias (ID_STRIKE = SV_STRIKE)
        value = values[value]
    return int(value)


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _school(spell: dict) -> int:
    return int(spell["school"])


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class IdolDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {int(r["CreatureID"]): r for r in reg.creature_template_models}
        cls.custom_attrs = {int(e["spell_id"]): int(e["attributes"]) for e in reg.custom_attrs
                            if int(e["spell_id"]) in SLICE}

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(OVEN_HEAT, BELCH_BURST + 1)))
        self.assertEqual(id_blocks.out_of_reservation("razorfen_downs",
                                                      {"spell": mine, "creature": list(CREATURES)}), [])
        names = dict(re.findall(r"(SPELL_\w+)\s*=\s*kSpellSlice\.first \+ (\d+)", _header()))
        self.assertEqual({FIRST + int(n) for n in names.values()}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        dt = DT_FILE.read_text(encoding="utf-8")
        for name, offset in names.items():
            self.assertRegex(dt, rf"\b{name} = {FIRST + int(offset)}\b", name)
        self.assertRegex(dt, rf"\bSPELLS_USED = {len(mine)}\b")
        shared = SHARED_HEADER.read_text(encoding="utf-8")
        self.assertIn("kSpellsIdol{ 221600, 221699 }", shared)
        self.assertIn("kCreaturesIdol{ 301970, 301975 }", shared)
        for name, entry in (("NPC_PATRON", PATRON), ("NPC_FLAMECALLER", FLAMECALLER), ("NPC_CAPTAIN", CAPTAIN),
                            ("NPC_CHEF", CHEF), ("NPC_IDOL_OVEN_TRIGGER", OVEN), ("NPC_IDOL_MOUTH_TRIGGER", MOUTH)):
            self.assertRegex(shared, rf"\b{name}\s*=\s*{entry}\b", name)
        for name, entry in (("NPC_PATRON", PATRON), ("NPC_FLAMECALLER", FLAMECALLER), ("NPC_CAPTAIN", CAPTAIN),
                            ("NPC_CHEF", CHEF), ("NPC_OVEN", OVEN), ("NPC_MOUTH", MOUTH)):
            self.assertRegex(dt, rf"\b{name} = {entry}\b", name)

    def test_kick_table(self):
        kickable = {STRIKE_BAR: "kStrikeCastMs", STOKE_BAR: "kStokeCastMs", LUST_BAR: "kLustCastMs"}
        must_land = {HOOK_BAR: "kHookWindMs", CLEAVER_BAR: "kCleaverWindMs", BELCH_BAR: "kBelchCastMs"}
        for spell_id, length in {**kickable, **must_land}.items():
            bar = self.spells[spell_id]
            self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(length)), spell_id)
            self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
            self.assertEqual(int(_effect(bar)["type"]), 3, spell_id)          # DUMMY: the script lands it
        for spell_id in kickable:
            self.assertEqual(_raw(self.spells[spell_id], "InterruptFlags"), 15, spell_id)
            self.assertEqual(_raw(self.spells[spell_id], "PreventionType"), 1, spell_id)
        for spell_id in must_land:
            self.assertEqual(_raw(self.spells[spell_id], "InterruptFlags"), 0, spell_id)
            self.assertEqual(_raw(self.spells[spell_id], "PreventionType"), 0, spell_id)
        # Every bar leaves the caster's swing timer alone (R-1-A M3: the must-land bars too).
        for spell_id in {**kickable, **must_land}:
            self.assertTrue(_raw(self.spells[spell_id], "AttributesEx2") & ATTR2_DO_NOT_RESET_COMBAT_TIMERS, spell_id)
        # Every bar of the slice is one of the six.
        self.assertEqual(sorted(i for i, s in self.spells.items() if int(s.get("cast_time_ms") or 0)),
                         sorted({**kickable, **must_land}))
        # Rule 124 by unit: the Flamecaller (Fire kicks only), the Captain (Nature kick only), the Chef (Physical
        # must-land only), Plaguemaw (Nature must-land only).
        self.assertEqual(_school(self.spells[STRIKE_BAR]), SCHOOL_FIRE)
        self.assertEqual(_school(self.spells[STOKE_BAR]), SCHOOL_FIRE)
        self.assertEqual(_school(self.spells[LUST_BAR]), SCHOOL_NATURE)
        self.assertEqual(_school(self.spells[HOOK_BAR]), SCHOOL_PHYSICAL)
        self.assertEqual(_school(self.spells[CLEAVER_BAR]), SCHOOL_PHYSICAL)
        self.assertEqual(_school(self.spells[BELCH_BAR]), SCHOOL_NATURE)

    def test_hits(self):
        hits = {FLAME_SPIT: SCHOOL_FIRE, SPIT_FAT: SCHOOL_FIRE, STRIKE: SCHOOL_FIRE, BREATH: SCHOOL_FIRE,
                HOOK: SCHOOL_PHYSICAL, CLEAVER: SCHOOL_PHYSICAL, BELCH: SCHOOL_NATURE}
        for spell_id, school in hits.items():
            self.assertIn((spell_id, RESOLVE), self.scripts)
            self.assertEqual(_school(self.spells[spell_id]), school, spell_id)
        self.assertEqual({i for i, name in self.scripts if name == RESOLVE}, set(hits))

    def test_oven_heat(self):
        heat = self.spells[OVEN_HEAT]
        e = _effect(heat)
        self.assertEqual((int(e["type"]), int(e["apply_aura"])), (EFFECT_APPLY_AURA, AURA_PERIODIC_DAMAGE))
        # The stored value + 1 is the hundredths (base point 49, die 1: 50 = 0.5%).
        self.assertEqual(int(e["base_points"]) + int(e.get("die_sides") or 0), int(_header_number("kHeatHundredths")))
        self.assertEqual(int(e["amplitude"]), int(_header_number("kHeatTickMs")))
        # R-1-A M1: a finite aura the controller refreshes, never saved; the user's #8 B: at most 10 stacks.
        self.assertEqual(int(heat["duration_ms"]), int(_header_number("kHeatAuraMs")))
        self.assertGreater(int(heat["duration_ms"]), int(_header_number("kTickMs")))
        self.assertEqual(_raw(heat, "CumulativeAura"), int(_header_number("kHeatCap")))
        self.assertEqual(_raw(heat, "CumulativeAura"), 10)
        self.assertEqual(self.custom_attrs, {OVEN_HEAT: CU_AURA_CANNOT_BE_SAVED})
        self.assertEqual(_school(heat), SCHOOL_FIRE)
        self.assertEqual(int(heat.get("dispel") or 0), 0)
        self.assertIn((OVEN_HEAT, REFFLAT), self.scripts)

    def test_buffs_and_debuffs(self):
        glutted = self.spells[GLUTTED]
        self.assertEqual(int(_effect(glutted)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_effect(glutted)["base_points"]), int(_header_number("kGluttedPct")))
        self.assertEqual(_raw(glutted, "CumulativeAura"), 255)          # heroic: no cap (the script's cap on normal)
        commanded = self.spells[COMMANDED]
        self.assertEqual(int(_effect(commanded)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_effect(commanded)["base_points"]), int(_header_nh("kCommandPct")[0]))
        self.assertEqual(int(commanded["duration_ms"]), int(_header_number("kCommandAuraMs")))
        self.assertGreater(int(commanded["duration_ms"]), int(_header_number("kCommandPulseMs")))
        lust = self.spells[LUST]
        self.assertEqual({int(_effect(lust, i)["apply_aura"]) for i in (0, 1)},
                         {AURA_MOD_MELEE_HASTE, AURA_MOD_CASTING_SPEED_NOT_STACK})
        for i in (0, 1):
            self.assertEqual(int(_effect(lust, i)["base_points"]), int(_header_number("kLustHastePct")))
        self.assertEqual(int(lust["dispel"]), DISPEL_MAGIC)
        stench = self.spells[STENCH]
        self.assertEqual(int(stench["dispel"]), DISPEL_DISEASE)
        self.assertEqual(int(stench["duration_ms"]), int(_header_number("kStenchMs")))
        for i in (0, 1):
            self.assertEqual(int(_effect(stench, i)["apply_aura"]), AURA_MOD_TOTAL_STAT_PERCENTAGE)
            self.assertEqual(int(_effect(stench, i)["base_points"]), -int(_header_number("kStenchStatPct")))
        self.assertEqual({int(_effect(stench, i).get("misc_value") or 0) for i in (0, 1)}, {0, 1})
        # Only the cure and purge lists' auras are dispellable.
        self.assertEqual(sorted(i for i, s in self.spells.items() if int(s.get("dispel") or 0)), [STENCH, LUST])
        for s in self.spells.values():
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotRegex(str((s.get("raw_overrides") or {}).get(column, "")), r"[0-9$]")

    def test_marks(self):
        self.assertGreater(int(self.spells[BREATH_MARK]["duration_ms"]), int(_header_number("kBreathWarnMs")))
        self.assertGreater(int(self.spells[BELCH_MARK]["duration_ms"]), int(_header_number("kBelchCastMs")))
        for spell_id in (BREATH_MARK, BELCH_MARK, HUNGRY):
            s = self.spells[spell_id]
            self.assertEqual(int(_effect(s)["apply_aura"]), AURA_DUMMY, spell_id)      # harmless
            self.assertEqual(int(s.get("dispel") or 0), 0)

    def test_looks(self):
        for spell_id, name in ((BREATH_LOOK, "ID_BREATH"), (BATTLE_COMMAND, "ID_CAPTAIN_FLAG"),
                               (COMMANDED, "ID_PATRON_GLOW"), (HOOK_LOOK, "ID_HOOK"), (DEVOUR_LOOK, "ID_DEVOUR"),
                               (BELCH_BAR, "ID_BELCH"), (BELCH_BURST, "ID_BELCH_BURST"), (STRIKE, "ID_STRIKE"),
                               (LUST, "ID_BLOODLUST"), (LUST_BAR, "ID_BLOODLUST"), (SPIT_LOOK, "ID_FLAME_SPIT")):
            self.assertEqual(_raw(self.spells[spell_id], "SpellVisualID_1"), _visual(name), name)
        self.assertEqual(_visual("ID_STRIKE"), 94140)
        self.assertEqual(_visual("ID_BREATH"), 94141)
        self.assertEqual(int(_effect(self.spells[SPIT_LOOK])["implicit_target_a"]), 87)       # TARGET_DEST_DEST
        self.assertEqual(float(_raw(self.spells[SPIT_LOOK], "Speed")), float(_header_number("kSpitMissileSpeed")))
        for s in self.spells.values():
            self.assertNotIn(_raw(s, "SpellVisualID_1"), WRONG_SVS)

    def test_no_cancel_text(self):
        # LS N21: player-facing text never says "cancel".
        for s in self.spells.values():
            raw = s.get("raw_overrides") or {}
            for column in ("Description_Lang_enUS", "AuraDescription_Lang_enUS"):
                self.assertNotIn("cancel", str(raw.get(column, "")).lower())
        _, blocks = _texts()
        for lines, _ in blocks.values():
            for line in lines:
                self.assertNotIn("cancel", line["text"].lower())

    def test_creatures(self):
        boss = BOSS_FILE.read_text(encoding="utf-8")
        for script in (WAVE_SCRIPT, MOUTH_SCRIPT):
            self.assertIn(f"RegisterDungeonReworkCreatureAI({script}, RazorfenDownsRework::kInstanceScriptName)",
                          boss)
            self.assertIn(f'"{script}"', _header())
        displays = {PATRON: _visual("DISPLAY_PATRON"), FLAMECALLER: _visual("DISPLAY_FLAMECALLER"),
                    CAPTAIN: _visual("DISPLAY_CAPTAIN"), CHEF: _visual("DISPLAY_CHEF")}
        for entry in WAVE:
            unit = self.creatures[entry]
            self.assertEqual(unit["ScriptName"], WAVE_SCRIPT)
            self.assertEqual(int(unit["faction"]), 152)
            self.assertTrue(int(unit["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(unit["flags_extra"]) & FLAGS_EXTRA_ASSIST, FLAGS_EXTRA_ASSIST)
            self.assertEqual(int(unit.get("lootid") or 0), 0)
            self.assertEqual(int(unit.get("unit_flags") or 0) & UNIT_FLAGS_HELPER, 0)
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), displays[entry])
        self.assertEqual(int(self.creatures[CHEF]["CreatureImmunitiesId"]), 1977)     # stun immune (Build spec)
        for entry in (PATRON, FLAMECALLER, CAPTAIN):
            self.assertEqual(int(self.creatures[entry].get("CreatureImmunitiesId") or 0), 0)  # controllable
        for entry in (OVEN, MOUTH):
            helper = self.creatures[entry]
            self.assertEqual(int(helper["unit_flags"]) & UNIT_FLAGS_HELPER, UNIT_FLAGS_HELPER)
            self.assertTrue(int(helper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
            self.assertEqual(int(helper["faction"]), 14)          # hostile: the registry owner's hits land
            self.assertEqual(int(self.models[entry]["CreatureDisplayID"]), DISPLAY_INVISIBLE_STALKER)
        self.assertEqual(self.creatures[MOUTH]["ScriptName"], MOUTH_SCRIPT)
        self.assertEqual(self.creatures[OVEN]["ScriptName"], "")
        # Plaguemaw: V's display at x1.4 (R-1-LOOT Minor 1).
        self.assertEqual(int(self.models[PLAGUEMAW]["CreatureDisplayID"]), _visual("DISPLAY_PLAGUEMAW"))
        self.assertAlmostEqual(float(self.models[PLAGUEMAW]["DisplayScale"]), 1.4)

    def test_bindings(self):
        self.assertEqual(len(self.edits[PLAGUEMAW]), 1)
        plaguemaw = self.edits[PLAGUEMAW][0]
        self.assertEqual(plaguemaw.get("ScriptName"), "boss_plaguemaw_rework")
        self.assertEqual(plaguemaw.get("subname"), "the Gourmand")
        for column in ("faction", "DamageModifier", "minlevel", "rank"):
            self.assertNotIn(column, plaguemaw)
        self.assertEqual(len(self.edits[BELNISTRASZ]), 1)
        self.assertEqual(self.edits[BELNISTRASZ][0].get("ScriptName"), "npc_belnistrasz_rework")
        self.assertEqual(int(self.edits[BELNISTRASZ][0].get("gossip_menu_id")), int(_header_number("kGossipMenu")))


class IdolSqlRevTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)

    def test_texts_are_the_rendered_blocks(self):
        common, blocks = _texts()
        rendered = []
        for entry, (lines, comment) in blocks.items():
            rendered += [" ".join(s.split()) for s in common.creature_text_sql(entry, lines, comment).split(";")
                         if s.strip()]
        found = [s for s in self.statements if "creature_text" in s]
        self.assertEqual(sorted(found), sorted(rendered))
        # Belnistrasz: the header's groups 10-17 (his stock 0-7 stay).
        groups = [int(g) for g in re.findall(r"SAY_\w+\s*=\s*(\d+),", _header())]
        lines, _ = blocks[BELNISTRASZ]
        self.assertEqual(sorted(groups), sorted(line["group"] for line in lines))
        self.assertTrue(all(line["group"] >= 10 for line in lines))
        self.assertEqual(blocks[MOUTH][0][0]["type"], 41)
        self.assertEqual(blocks[MOUTH][0][0]["text"], "%s's mouth turns toward $N!")
        self.assertEqual(blocks[PLAGUEMAW][0][0]["text"], "%s smells the oven and comes to eat.")
        self.assertEqual(blocks[CHEF][0][0]["type"], 14)

    def test_touches_nothing_else(self):
        self.assertEqual(len(self.statements), 8)
        body = " ".join(self.statements).lower()
        for word in ("faction", "smart_scripts", "creature_addon", "waypoint", "creature_template", "update",
                     "gossip"):
            self.assertNotIn(word, body, word)


if __name__ == "__main__":
    unittest.main()
