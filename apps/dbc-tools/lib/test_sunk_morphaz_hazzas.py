"""
Sunken Temple build D3, Morphaz and Hazzas: source/npcs/sunken_temple/morphaz_hazzas.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/MorphazHazzasLogic.h, boss_morphaz_hazzas_rework.cpp) and its SQL rev
(rev_morphaz_hazzas_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 5719, 5722 once each through boss_binding (S0's bindings alone), every id it
    names in the reservation's spell or creature range sits in its slice (223760-223859, 302135-302144), _common.py
    names its entries;
  - the seventeen spells sit in the slice and MorphazHazzasLogic.h names the same ids at the same count;
  - the bars at the header's lengths, not kickable; the registry's hits resolve copies of their schools; the tank's
    breath a script hit; Dreaming the phase aura (misc 2) and the bonus, outliving the kit's clock (rule 146), not
    cancelable, broken by a map change; the overlay its screen effect; On Fire!! the dream's length; Nightmare's Fury
    the header's percent and ceiling; the looks lasting self auras wearing V's picks;
  - the fire's stalker: invisible, not selectable, no script, no heroic entry; the dream body the _visuals pick;
  - the texts the spec's, in the header's groups; the SQL rev the smart_scripts deletes and creature_text_sql's
    output, nothing else (no spawn rows: S0 moves them, the script sets the phase).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_morphaz_hazzas.py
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
from lib.test_sunk_npcs import PACKAGE, load_common  # noqa: E402

FILE = PACKAGE / "morphaz_hazzas.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "MorphazHazzasLogic.h"
CPP = MODULE_DIR / "boss_morphaz_hazzas_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_morphaz_hazzas_sunken_temple.sql"

ENTRIES = {"MORPHAZ": 5719, "HAZZAS": 5722}
MORPHAZ, HAZZAS = 5719, 5722
SPELLS = (223760, 223859)
CREATURES = (302135, 302144)
GAMEOBJECTS = None
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)
SLICE = range(SPELLS[0], SPELLS[1] + 1)
(DREAMING, DREAM_OVERLAY, DREAM_WAKE, LUCID, ON_FIRE, BREATH_BAR, BREATH, BREATH_TANK, FLAME, FLAME_FIRE, FLAME_LOOK,
 SLUMBER_BAR, SHELL, BURST, ROCKS, SLEEPER_BREATH, FURY) = range(223760, 223777)
ANIMATE_FLAME = 302135

SCHOOL_PHYSICAL = 1
SCHOOL_FIRE = 4
SCHOOL_NATURE = 8
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
AURA_DUMMY = 4
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_SCREEN_EFFECT = 260
AURA_PHASE = 261
ATTR0_NO_AURA_CANCEL = 0x80000000
ATTR0_DO_NOT_DISPLAY = 0x00000080
AURA_INTERRUPT_CHANGE_MAP = 0x00080000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
UNIT_FLAG_NON_ATTACKABLE = 0x2
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"

# The spec's lines; (text, type): 14 yell, 41 boss emote.
SPEC_TEXTS = {
    HAZZAS: {0: ("You should not be awake.", 14),
             1: ("Sleep. The Dreamer wills it.", 14),
             2: ("%s sings you to sleep. Stand in fire to stay awake!", 41),
             3: ("The Dreamer... will remember you...", 14)},
    MORPHAZ: {0: ("%s begins Eternal Slumber. Break his shell!", 41),
              1: ("No! This dream is not yours!", 14),
              2: ("Sleep, and do not wake.", 14)},
}
HEADER_TEXTS = {
    HAZZAS: {"TEXT_HAZZAS_AGGRO": 0, "TEXT_HAZZAS_LUCID": 1, "TEXT_HAZZAS_LUCID_EMOTE": 2, "TEXT_HAZZAS_DEATH": 3},
    MORPHAZ: {"TEXT_MORPHAZ_SLUMBER": 0, "TEXT_MORPHAZ_SHELL_BROKEN": 1, "TEXT_MORPHAZ_SLUMBER_DONE": 2},
}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "morphaz_hazzas.py"):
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


def _texts():
    """The DT file's text lists, read from its source (the file needs the registry to import)."""
    common = load_common()
    src = FILE.read_text(encoding="utf-8")
    start = src.index("TEXT_COMMENT =")
    end = src.index("\n\n", start)
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str):
    """A constant of the package's _visuals.py (no relative imports)."""
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d3", PACKAGE / "_visuals.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return getattr(module, name)


def _dt_number(name: str) -> float:
    match = re.search(rf"^{name} = (-?[\d.]+)", FILE.read_text(encoding="utf-8"), flags=re.M)
    assert match, name
    return float(match.group(1))


def _raw(spell: dict, column: str):
    return (spell.get("raw_overrides") or {}).get(column, 0) or 0


def _effect(spell: dict, index: int = 0) -> dict:
    return spell[f"effect{index + 1}"]


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class SunkMorphazHazzasStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES))
        for const, entry in ENTRIES.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const},", self.text)), 1)
                self.assertIn(f"boss_binding({const}", self.text)
                self.assertIn(entry, self.common.SCRIPT_NAMES)
                self.assertIn(entry, self.common.HEALTH_MODIFIER)
                self.assertIn(entry, self.common.IMMUNITY)

    def test_ids_stay_in_the_slice(self):
        for value in (int(v) for v in re.findall(r"\b(\d{6})\b", self.text)):
            if value in S0_UNITS:
                continue
            if RESERVATION_SPELLS[0] <= value <= RESERVATION_SPELLS[1]:
                self.assertTrue(SPELLS[0] <= value <= SPELLS[1], value)
            if RESERVATION_CREATURES[0] <= value <= RESERVATION_CREATURES[1]:
                self.assertTrue(CREATURES[0] <= value <= CREATURES[1], value)
            if RESERVATION_GAMEOBJECTS[0] <= value <= RESERVATION_GAMEOBJECTS[1]:
                self.assertIsNotNone(GAMEOBJECTS, value)
                self.assertTrue(GAMEOBJECTS[0] <= value <= GAMEOBJECTS[1], value)


class MorphazHazzasDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spells = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(DREAMING, FURY + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"\bSPELL_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_dt_number("SPELLS_USED")), len(mine))
        self.assertIn(f"NPC_ANIMATE_FLAME           = kCreatureSlice.first + {ANIMATE_FLAME - CREATURES[0]},",
                      _header())
        for stock in (12882, 12884, 35383, 12098, 70766):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_the_bars(self):
        for spell_id, py, cpp in ((BREATH_BAR, "BREATH_CAST_MS", "kBreathCastMs"),
                                  (LUCID, "LUCID_CAST_MS", "kLucidCastMs"),
                                  (SLUMBER_BAR, "SLUMBER_CAST_MS", "kSlumberCastMs")):
            with self.subTest(spell=spell_id):
                bar = self.spells[spell_id]
                self.assertEqual(int(bar["cast_time_ms"]), int(_header_number(cpp)))
                self.assertEqual(int(bar["cast_time_ms"]), int(_dt_number(py)))
                self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)  # rule 7
                self.assertEqual(_raw(bar, "InterruptFlags"), 0)
                self.assertEqual(_raw(bar, "PreventionType"), 0)
                self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)
        self.assertEqual(_raw(self.spells[BREATH_BAR], "SpellVisualID_1"), _visual("MH_BREATH"))
        self.assertEqual(_raw(self.spells[LUCID], "SpellVisualID_1"), _visual("MH_LUCID"))

    def test_the_registry_hits(self):
        for spell_id, school in ((BREATH, SCHOOL_NATURE), (FLAME, SCHOOL_FIRE), (FLAME_FIRE, SCHOOL_FIRE),
                                 (BURST, SCHOOL_NATURE), (ROCKS, SCHOOL_PHYSICAL), (SLEEPER_BREATH, SCHOOL_NATURE)):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["school"]), school)
                self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(_raw(self.spells[FLAME], "SpellVisualID_1"), _visual("MH_BURST"))
        self.assertEqual(_raw(self.spells[ROCKS], "SpellVisualID_1"), _visual("MH_CAVE_IN"))

    def test_the_tank_breath_is_a_script_hit(self):
        hit = self.spells[BREATH_TANK]
        self.assertEqual(int(hit["school"]), SCHOOL_NATURE)
        effect = _effect(hit)
        self.assertEqual(int(effect["type"]), EFFECT_SCHOOL_DAMAGE)
        self.assertEqual(int(effect["base_points"]), 0)
        self.assertEqual(int(effect["implicit_target_a"]), TARGET_UNIT_TARGET_ENEMY)
        self.assertNotIn((BREATH_TANK, RESOLVE_SCRIPT), self.scripts)
        self.assertIn("SPELL_CORRUPTED_BREATH_TANK", CPP.read_text(encoding="utf-8"))

    def test_dreaming(self):
        aura = self.spells[DREAMING]
        dream_ms = int(_header_number("kDreamMs"))
        self.assertIn("kDreamAuraMs = kDreamMs + 1000;", _header())
        self.assertEqual(int(aura["duration_ms"]), dream_ms + 1000)       # rule 146
        self.assertEqual(int(_dt_number("DREAM_MS")), dream_ms)
        phase, bonus = _effect(aura, 0), _effect(aura, 1)
        self.assertEqual(int(phase["apply_aura"]), AURA_PHASE)
        self.assertEqual(int(phase["misc_value"]), 2)                       # DungeonKit::kDreamPhase
        self.assertEqual(int(phase["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(int(bonus["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(bonus["base_points"]), int(_header_number("kDreamBonusPct")))
        self.assertEqual(int(bonus["misc_value"]), 127)
        self.assertTrue(int(aura["attributes"]) & ATTR0_NO_AURA_CANCEL)
        self.assertEqual(_raw(aura, "AuraInterruptFlags"), AURA_INTERRUPT_CHANGE_MAP)
        self.assertEqual(_raw(aura, "SpellVisualID_1"), _visual("MH_DREAM_STATE"))
        self.assertEqual(int(aura["dispel"]), 0)

        overlay = self.spells[DREAM_OVERLAY]
        self.assertEqual(int(overlay["duration_ms"]), dream_ms)       # the visible timer is the clock
        self.assertEqual(int(_effect(overlay)["apply_aura"]), AURA_SCREEN_EFFECT)
        self.assertEqual(int(_effect(overlay)["misc_value"]), _visual("MH_SCREEN_EFFECT_LIT"))
        self.assertFalse(int(overlay["attributes"]) & ATTR0_DO_NOT_DISPLAY)
        self.assertEqual(_raw(overlay, "AuraInterruptFlags"), AURA_INTERRUPT_CHANGE_MAP)

        self.assertEqual(_raw(self.spells[DREAM_WAKE], "SpellVisualID_1"), _visual("MH_WAKE"))

    def test_on_fire_and_fury(self):
        on_fire = self.spells[ON_FIRE]
        self.assertEqual(int(on_fire["duration_ms"]), int(_header_number("kDreamMs")))   # kOnFireMs = kDreamMs
        self.assertIn("kOnFireMs = kDreamMs;", _header())
        self.assertEqual(int(_effect(on_fire)["apply_aura"]), AURA_DUMMY)

        fury = self.spells[FURY]
        effect = _effect(fury)
        self.assertEqual(int(effect["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(effect["base_points"]), int(_header_number("kFuryPct")))
        self.assertEqual(int(effect["misc_value"]), 127)
        self.assertEqual(_raw(fury, "CumulativeAura"), int(_header_number("kFuryCeiling")))
        self.assertEqual(int(fury["duration_ms"]), -1)

    def test_the_looks(self):
        flame = self.spells[FLAME_LOOK]
        self.assertEqual(_raw(flame, "SpellVisualID_1"), _visual("MH_FLAME"))
        self.assertEqual(int(flame["duration_ms"]), -1)                     # the stalker despawns with the fire
        shell = self.spells[SHELL]
        self.assertEqual(_raw(shell, "SpellVisualID_1"), _visual("MH_SHELL"))
        self.assertEqual(int(shell["duration_ms"]), int(_header_number("kSlumberCastMs")) + 1000)
        for look in (flame, shell):
            self.assertEqual(int(_effect(look)["apply_aura"]), AURA_DUMMY)
            self.assertEqual(int(_effect(look)["implicit_target_a"]), TARGET_UNIT_CASTER)

    def test_the_dream_body(self):
        self.assertEqual(int(_header_number("kDreamBodyDisplay")), _visual("MH_DREAM_BODY_CDI"))
        self.assertAlmostEqual(_header_number("kDreamBodyScale"), _visual("MH_DREAM_BODY_SCALE"))

    def test_the_stalker(self):
        stalker = self.creatures[ANIMATE_FLAME]
        self.assertEqual(sorted(e for e in self.creatures if CREATURES[0] <= e <= CREATURES[1]), [ANIMATE_FLAME])
        self.assertTrue(int(stalker["unit_flags"]) & UNIT_FLAG_NOT_SELECTABLE)
        self.assertTrue(int(stalker["unit_flags"]) & UNIT_FLAG_NON_ATTACKABLE)
        self.assertTrue(int(stalker["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        self.assertFalse(stalker.get("ScriptName"))
        self.assertFalse(int(stalker.get("difficulty_entry_1") or 0))
        self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models[ANIMATE_FLAME]],
                         [_visual("DISPLAY_INVISIBLE_STALKER")])


class MorphazHazzasTextsAndSqlTest(unittest.TestCase):
    def test_texts_are_the_specs_in_the_headers_groups(self):
        _, namespace = _texts()
        header = _header()
        for entry, name in ((HAZZAS, "TEXTS_HAZZAS"), (MORPHAZ, "TEXTS_MORPHAZ")):
            with self.subTest(entry=entry):
                lines = namespace[name]
                got = {line["group"]: (line["text"], line["type"]) for line in lines}
                self.assertEqual(got, SPEC_TEXTS[entry])
                for const, group in HEADER_TEXTS[entry].items():
                    self.assertRegex(header, rf"\b{const}\s*=\s*{group},")

    def test_the_rev_is_the_sai_deletes_and_the_texts(self):
        common, namespace = _texts()
        statements = _statements(SQL_REV)
        expected = [
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5719 AND `id` BETWEEN 0 AND 2",
            "DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 5722 AND `id` BETWEEN 0 AND 2",
        ]
        for entry, name in ((HAZZAS, "TEXTS_HAZZAS"), (MORPHAZ, "TEXTS_MORPHAZ")):
            rendered = common.creature_text_sql(entry, namespace[name], namespace["TEXT_COMMENT"])
            expected += [" ".join(s.split()) for s in rendered.split(";") if s.strip()]
        self.assertEqual(statements, expected)
        for statement in statements:
            self.assertNotIn("`creature` ", statement)                     # S0 moves the spawns
            self.assertNotIn("phaseMask", statement)                       # the script sets the dream phase


if __name__ == "__main__":
    unittest.main()
