"""
Sunken Temple build D5, the Avatar of Hakkar: source/npcs/sunken_temple/avatar_of_hakkar.py against its C++
(modules/mod-dungeon-bosses src/SunkenTemple/AvatarOfHakkarLogic.h, boss_avatar_of_hakkar_rework.cpp) and its SQL rev
(rev_avatar_of_hakkar_sunken_temple.sql).

Checks:
  - the stub's rules: the file binds 8443 once through boss_binding (plus unit_flags 0), the four stock units once each
    (SmartAI off, nothing else), every id it names in the reservation's spell, creature or GameObject range sits in
    its slice (spells 223960-224059, creatures 302150-302159, GOs 301620-301622), _common.py names the boss;
  - the seventeen spells sit in the slice and the header names the same ids at the same count;
  - the bar at the header's length, not kickable; the registry hits resolve copies (Shadow); the script hits exact
    amounts (Shadow); the heals script amounts on the caster; Corrupted Blood a lasting, undispellable debuff; Drained
    -100% healing at the header's length; Fed Flame stacking to the heroic ceiling; the heroic flame spells at the
    header's lengths; Cause Insanity MOD_FACTION to the header's faction, Magic, a debuff (section 7 #1 A); the looks
    V's picks;
  - the Bloodkeeper (its script, level, the warrior 49 health) and the pool look (a kit helper);
  - the texts the spec's in the header's groups; the SQL rev's statements, the texts creature_text_sql's output and
    every INSERT's value count the live columns'.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_sunk_avatar_of_hakkar.py
"""

from __future__ import annotations

import importlib.util
import math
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

FILE = PACKAGE / "avatar_of_hakkar.py"
MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "SunkenTemple"
HEADER = MODULE_DIR / "AvatarOfHakkarLogic.h"
CPP = MODULE_DIR / "boss_avatar_of_hakkar_rework.cpp"
SQL_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_avatar_of_hakkar_sunken_temple.sql"

ENTRIES = {"AVATAR_OF_HAKKAR": 8443}
# The stock units whose SmartAI the D5 rev drops: SmartAI off, nothing else.
STOCK_UNITS = {"SHADE_OF_HAKKAR": 8440, "HAKKARI_MINION": 8437, "HAKKARI_BLOODKEEPER_STOCK": 8438,
               "NIGHTMARE_SUPPRESSOR": 8497}
ENTRY = 8443
SPELLS = (223960, 224059)
CREATURES = (302150, 302159)
GAMEOBJECTS = (301620, 301622)
RESERVATION_SPELLS = (223600, 224599)
RESERVATION_CREATURES = (302120, 302239)
RESERVATION_GAMEOBJECTS = (301620, 301649)
# S0's instance units a stub may name (instance.py): the credit spell 224500, the dreamers' stand-in 302124
S0_UNITS = (224500, 302124)


class SunkAvatarOfHakkarStubTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.text = FILE.read_text(encoding="utf-8")
        cls.common = load_common()

    def test_binds_its_entries_once(self):
        self.assertEqual(len(re.findall(r"creature_template_columns\(", self.text)), len(ENTRIES) + len(STOCK_UNITS))
        for const, entry in STOCK_UNITS.items():
            with self.subTest(entry=entry):
                self.assertIn(f"{const} = {entry}", self.text)
                self.assertEqual(len(re.findall(rf"creature_template_columns\({const}, AIName=''\)", self.text)), 1)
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


SLICE = range(SPELLS[0], SPELLS[1] + 1)
(DRAIN_BAR, DRAIN_BLOOD, DRAINED, CLEAN_BLOOD, TAINTED_BLOOD, CORRUPTED_BLOOD, CORRUPTED_TICK, BLOOD_NOVA,
 BLOOD_NOVA_LOOK, FED_FLAME, FEED_HEAL, TONGUES, LASH_STUN, LASH_DISARM, CAUSE_INSANITY, SPAT_POOL,
 FEED_LOOK, DRAIN_LINE) = range(223960, 223978)
BLOODKEEPER, POOL, DRAIN_LINE_NPC = 302150, 302151, 302152

SCHOOL_SHADOW = 32
EFFECT_DUMMY = 3
EFFECT_SCHOOL_DAMAGE = 2
EFFECT_APPLY_AURA = 6
EFFECT_HEAL = 10
AURA_DUMMY = 4
AURA_MOD_STUN = 12
AURA_MOD_CASTING_SPEED_NOT_STACK = 65
AURA_MOD_DISARM = 67
AURA_MOD_DAMAGE_PERCENT_DONE = 79
AURA_MOD_HEALING_PCT = 118
AURA_MOD_FACTION = 243
ATTR0_AURA_IS_DEBUFF = 0x04000000
ATTR3_IGNORE_CASTER_MODIFIERS = 0x20000000
TARGET_UNIT_CASTER = 1
TARGET_UNIT_TARGET_ENEMY = 6
TARGET_UNIT_TARGET_ANY = 25
DISPEL_MAGIC = 1
DISPEL_CURSE = 2
FLAGS_EXTRA_NO_XP = 0x40
UNIT_FLAG_NOT_SELECTABLE = 0x02000000
UNIT_FLAG_NON_ATTACKABLE = 0x2
RESOLVE_SCRIPT = "spell_boss_mechanics_resolve"
WARRIOR_49_BASE_HEALTH = 2138       # creature_classlevelstats basehp0 (SELECT 2026-12-19)

# The spec's lines (S:1118-1303; the four flame yells are the Shade of Hakkar's stock 8440 groups 0-3).
SPEC_TEXTS = {
    1: ("I DRAW CLOSER TO THE WORLD!", 14, 5867),
    2: ("I TASTE THE BLOOD OF LIFE.", 14, 5868),
    3: ("I AM HERE!", 14, 5869),
    4: ("HAKKAR LIVES!", 14, 5870),
    5: ("The Avatar of Hakkar opens his jaws to drink. The corrupted, step forward!", 41, 0),
}
KEEPER_TEXT = ("A Hakkari Bloodkeeper carries blood to the flame!", 41, 0)

# The live columns each INSERT of the rev writes (SELECT 2026-12-19, RB-93/94/99).
LIVE_COLUMNS = {"gameobject_template": 35, "gameobject_template_addon": 9, "gameobject": 21, "creature_text": 13}


def _load():
    """The package with only this WP's file beside the shared modules (the sibling WPs' files are theirs to test)."""
    with tempfile.TemporaryDirectory() as tmp:
        package = Path(tmp) / "sunken_temple"
        package.mkdir()
        for name in ("__init__.py", "_common.py", "_visuals.py", "avatar_of_hakkar.py"):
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
    start = src.index("TEXTS = [")
    end = src.index("\n\n", src.index("KEEPER_TEXT_COMMENT ="))
    namespace = {"yell": common.yell, "boss_emote": common.boss_emote,
                 "TEXT_TYPE_BOSS_EMOTE": common.TEXT_TYPE_BOSS_EMOTE}
    exec(src[start:end], namespace)  # noqa: S102 - our own declaration file
    return common, namespace


def _header() -> str:
    return HEADER.read_text(encoding="utf-8")


def _header_number(name: str) -> float:
    match = re.search(rf"\b{name}\s*=\s*(-?[\d.]+)f?;", _header())
    assert match, name
    return float(match.group(1))


def _visual(name: str) -> int:
    spec = importlib.util.spec_from_file_location("sunk_visuals_for_d5", PACKAGE / "_visuals.py")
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


def _values(row: str) -> list[str]:
    """The comma-separated values of one VALUES row (a comma inside a quoted text kept)."""
    return re.findall(r"\s*('(?:[^']|'')*'|[^,]+)", row)


class AvatarDeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        reg = _load()
        cls.spells = {int(e["id"]): e for e in reg.spells if int(e["id"]) in SLICE}
        cls.all_spells = {int(e["id"]) for e in reg.spells}
        cls.scripts = {(int(e["spell_id"]), e["ScriptName"]) for e in reg.spell_script_names
                       if int(e["spell_id"]) in SLICE}
        cls.edits = {}
        for e in reg.creature_template_edits:
            cls.edits.setdefault(int(e["entry"]), []).append(e)
        cls.creatures = {int(e["entry"]): e for e in reg.creature_templates}
        cls.models = {}
        for e in reg.creature_template_models:
            cls.models.setdefault(int(e["CreatureID"]), []).append(e)

    def test_spells_sit_in_the_slice_and_match_the_header(self):
        mine = sorted(self.spells)
        self.assertEqual(mine, list(range(DRAIN_BAR, DRAIN_LINE + 1)))
        self.assertEqual(id_blocks.out_of_reservation("sunken_temple", {"spell": mine}), [])
        offsets = {int(v) for v in re.findall(r"\bSPELL_AV_\w+\s*=\s*kSpellSlice\.first \+ (\d+),", _header())}
        self.assertEqual({SPELLS[0] + n for n in offsets}, set(mine))
        self.assertEqual(int(_header_number("kSpellsUsed")), len(mine))
        self.assertEqual(int(_dt_number("SPELLS_USED")), len(mine))
        for stock in (24323, 24322, 24328, 12888, 12889, 6607):
            self.assertNotIn(stock, self.all_spells)                    # the stock spells stay stock

    def test_the_bar(self):
        bar = self.spells[DRAIN_BAR]
        self.assertEqual(int(bar["cast_time_ms"]), int(_header_number("kDrainCastMs")))
        self.assertEqual(int(bar["cast_time_ms"]), int(_dt_number("DRAIN_CAST_MS")))
        self.assertGreaterEqual(int(bar["cast_time_ms"]), 1500)
        self.assertEqual(_raw(bar, "InterruptFlags"), 0)
        self.assertEqual(_raw(bar, "PreventionType"), 0)
        self.assertEqual(int(_effect(bar)["type"]), EFFECT_DUMMY)

    def test_the_registry_hits(self):
        for spell_id in (DRAIN_BLOOD, BLOOD_NOVA, SPAT_POOL):
            with self.subTest(spell=spell_id):
                self.assertEqual(int(self.spells[spell_id]["school"]), SCHOOL_SHADOW)
                self.assertIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        self.assertEqual(_raw(self.spells[DRAIN_BLOOD], "SpellVisualID_1"), _visual("AV_SIPHON"))

    def test_the_script_hits_and_heals(self):
        for spell_id in (TAINTED_BLOOD, CORRUPTED_TICK):
            with self.subTest(spell=spell_id):
                hit = self.spells[spell_id]
                self.assertEqual(int(hit["school"]), SCHOOL_SHADOW)
                self.assertEqual(int(_effect(hit)["type"]), EFFECT_SCHOOL_DAMAGE)
                self.assertEqual(int(_effect(hit)["base_points"]), 0)
                # R-1 #9 B: an insane carrier (faction 16, his own) still takes the plague and still hurts him when
                # drunk; an ENEMY target would fail the explicit target check. Damage-only stays negative.
                self.assertEqual(int(_effect(hit)["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
                self.assertTrue(_raw(hit, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)
                self.assertNotIn((spell_id, RESOLVE_SCRIPT), self.scripts)
        for spell_id in (CLEAN_BLOOD, FEED_HEAL):
            with self.subTest(spell=spell_id):
                heal = self.spells[spell_id]
                self.assertEqual(int(_effect(heal)["type"]), EFFECT_HEAL)
                self.assertEqual(int(_effect(heal)["base_points"]), 0)
                self.assertEqual(int(_effect(heal)["implicit_target_a"]), TARGET_UNIT_CASTER)
                self.assertTrue(_raw(heal, "AttributesEx3") & ATTR3_IGNORE_CASTER_MODIFIERS)

    def test_corrupted_blood_and_drained(self):
        cb = self.spells[CORRUPTED_BLOOD]
        self.assertEqual(int(cb["duration_ms"]), -1)
        self.assertEqual(int(cb["dispel"]), 0)
        self.assertTrue(int(cb["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        self.assertEqual(int(_effect(cb)["apply_aura"]), AURA_DUMMY)
        self.assertEqual(_raw(cb, "SpellVisualID_1"), _visual("AV_CARRIER"))
        self.assertEqual(_visual("AV_CARRIER"), int(_header_number("AV_CARRIER")))
        drained = self.spells[DRAINED]
        self.assertEqual(int(drained["duration_ms"]), int(_header_number("kHealBlockMs")))
        self.assertEqual(int(drained["dispel"]), 0)
        self.assertEqual(int(_effect(drained)["apply_aura"]), AURA_MOD_HEALING_PCT)
        self.assertEqual(int(_effect(drained)["base_points"]), -100)
        for spell_id in (CORRUPTED_BLOOD, DRAINED, TONGUES, LASH_STUN, LASH_DISARM, CAUSE_INSANITY, FED_FLAME):
            self.assertFalse(re.search(r"[0-9$]", _raw(self.spells[spell_id], "AuraDescription_Lang_enUS")), spell_id)

    def test_fed_flame(self):
        fed = self.spells[FED_FLAME]
        self.assertEqual(int(fed["duration_ms"]), -1)
        self.assertEqual(int(_effect(fed)["apply_aura"]), AURA_MOD_DAMAGE_PERCENT_DONE)
        self.assertEqual(int(_effect(fed)["base_points"]), int(_header_number("kFeedBonusPct")))
        self.assertEqual(int(_effect(fed)["implicit_target_a"]), TARGET_UNIT_CASTER)
        self.assertEqual(_raw(fed, "CumulativeAura"), int(_header_number("kFeedCeilingHeroic")))
        self.assertGreaterEqual(_raw(fed, "CumulativeAura"), int(_header_number("kFeedCapNormal")))
        self.assertFalse(int(fed["attributes"]) & ATTR0_AURA_IS_DEBUFF)

    def test_the_heroic_flame_spells(self):
        tongues = self.spells[TONGUES]
        self.assertEqual(int(tongues["duration_ms"]), int(_header_number("kTonguesMs")))
        self.assertEqual(int(tongues["dispel"]), DISPEL_CURSE)                  # the bots' dispel
        self.assertEqual(int(_effect(tongues)["apply_aura"]), AURA_MOD_CASTING_SPEED_NOT_STACK)
        self.assertLess(int(_effect(tongues)["base_points"]), 0)
        self.assertEqual(_raw(tongues, "SpellVisualID_1"), _visual("AV_CURSE_OF_TONGUES"))
        # R-1 #9 B: an insane player within 20 yd is still cursed (ANY target; the debuff attribute keeps it negative).
        self.assertEqual(int(_effect(tongues)["implicit_target_a"]), TARGET_UNIT_TARGET_ANY)
        self.assertTrue(int(tongues["attributes"]) & ATTR0_AURA_IS_DEBUFF)
        stun = self.spells[LASH_STUN]
        self.assertEqual(int(stun["duration_ms"]), int(_header_number("kLashStunMs")))
        self.assertEqual(int(_effect(stun)["apply_aura"]), AURA_MOD_STUN)
        self.assertEqual(_raw(stun, "SpellVisualID_1"), _visual("AV_LASH"))
        disarm = self.spells[LASH_DISARM]
        self.assertEqual(int(disarm["duration_ms"]), int(_header_number("kLashDisarmMs")))
        self.assertEqual(int(_effect(disarm)["apply_aura"]), AURA_MOD_DISARM)

    def test_cause_insanity_is_section_7_1_a(self):
        insanity = self.spells[CAUSE_INSANITY]
        self.assertEqual(int(insanity["duration_ms"]), int(_header_number("kInsanityMs")))
        self.assertEqual(int(_dt_number("INSANITY_MS")), int(_header_number("kInsanityMs")))
        effect = _effect(insanity)
        self.assertEqual(int(effect["type"]), EFFECT_APPLY_AURA)
        self.assertEqual(int(effect["apply_aura"]), AURA_MOD_FACTION)
        self.assertEqual(int(effect["misc_value"]), int(_header_number("kInsanityFaction")))
        self.assertEqual(int(insanity["dispel"]), DISPEL_MAGIC)
        self.assertTrue(int(insanity["attributes"]) & ATTR0_AURA_IS_DEBUFF)    # negative: no teammate dispel
        self.assertEqual(_raw(insanity, "SpellVisualID_1"), _visual("AV_CAUSE_INSANITY"))
        cpp = CPP.read_text(encoding="utf-8")
        self.assertNotIn("dispels.emplace_back(SPELL_AV_CAUSE_INSANITY", cpp)
        self.assertNotIn("hostilePlayerAuras", cpp)

    def test_the_looks(self):
        self.assertEqual(_raw(self.spells[BLOOD_NOVA_LOOK], "SpellVisualID_1"), _visual("AV_BLOOD_NOVA"))
        self.assertEqual(_raw(self.spells[FEED_LOOK], "SpellVisualID_1"), _visual("AV_SIPHON_ALT"))
        self.assertEqual(_raw(self.spells[DRAIN_BAR], "SpellVisualID_1"), _visual("AV_DRAIN_BREATH"))
        line = self.spells[DRAIN_LINE]
        self.assertEqual(_raw(line, "SpellVisualID_1"), _visual("AV_DRAIN_LINE"))
        self.assertTrue(_raw(line, "AttributesEx") & 0x4)                            # a channel: the beam
        self.assertEqual(int(line["duration_ms"]), int(_header_number("kDrainLineMs")))
        for name in ("AV_DRAIN_BREATH", "AV_DRAIN_LINE", "AV_SIPHON", "AV_SIPHON_ALT", "AV_BLOOD_NOVA",
                     "AV_CURSE_OF_TONGUES", "AV_CAUSE_INSANITY",
                     "AV_LASH", "AV_POOL_CDI", "AV_BLOODKEEPER_CDI", "AV_START_OBJECT_GODI"):
            with self.subTest(visual=name):
                self.assertEqual(_visual(name), int(_header_number(name)))

    def test_the_bloodkeeper_and_the_pool(self):
        self.assertEqual(set(self.creatures), {BLOODKEEPER, POOL, DRAIN_LINE_NPC})
        keeper = self.creatures[BLOODKEEPER]
        self.assertEqual(keeper["name"], "Hakkari Bloodkeeper")
        self.assertEqual(keeper["ScriptName"], "npc_hakkari_bloodkeeper_rework")
        self.assertEqual(keeper["AIName"], "")
        self.assertEqual(int(keeper["minlevel"]), 49)
        self.assertEqual(int(keeper["unit_flags"]), 0)
        self.assertTrue(int(keeper["flags_extra"]) & FLAGS_EXTRA_NO_XP)
        built = math.ceil(WARRIOR_49_BASE_HEALTH * float(keeper["HealthModifier"]))
        normal = int(re.search(r"kBloodkeeper\{ (\d+), (\d+) \}",
                               (MODULE_DIR / "SunkenTempleRework.h").read_text(encoding="utf-8")).group(1))
        self.assertGreaterEqual(built, normal)
        self.assertLessEqual(built, normal + 5)
        self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models[BLOODKEEPER]],
                         [_visual("AV_BLOODKEEPER_CDI")])
        pool = self.creatures[POOL]
        self.assertEqual(pool["ScriptName"], "")
        self.assertEqual(int(pool["unit_flags"]) & (UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE),
                         UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE)
        self.assertEqual(int(pool["lootid"]), 0)
        self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models[POOL]], [_visual("AV_POOL_CDI")])
        self.assertEqual([int(m["CreatureDisplayID"]) for m in self.models[DRAIN_LINE_NPC]],
                         [_visual("DISPLAY_INVISIBLE_STALKER")])
        header = _header()
        self.assertRegex(header, r"NPC_AV_BLOODKEEPER\s*=\s*kCreatureSlice\.first \+ 0,")
        self.assertRegex(header, r"NPC_AV_POOL\s*=\s*kCreatureSlice\.first \+ 1,")

    def test_the_boss_row_and_the_stock_units(self):
        edits = self.edits[ENTRY]
        self.assertEqual(len(edits), 1, "one creature_template_columns call per entry")
        e = edits[0]
        self.assertEqual(e["ScriptName"], "boss_avatar_of_hakkar_rework")
        self.assertEqual(e["AIName"], "")
        self.assertEqual(int(e["CreatureImmunitiesId"]), -325)
        self.assertEqual(int(e["unit_flags"]), 0)                   # the stock row is unselectable and immune
        for column in ("faction", "DamageModifier", "minlevel", "maxlevel", "rank"):
            self.assertNotIn(column, e)
        for entry in STOCK_UNITS.values():
            with self.subTest(entry=entry):
                rows = self.edits[entry]
                self.assertEqual(len(rows), 1)
                self.assertEqual(tuple(rows[0]["_update_columns"]), ("AIName",))
                self.assertEqual(rows[0]["AIName"], "")


class AvatarTextTest(unittest.TestCase):
    def test_the_texts_are_the_specs_in_the_headers_groups(self):
        _, ns = _texts()
        got = {t["group"]: (t["text"], t["type"], t["sound"]) for t in ns["TEXTS"]}
        self.assertEqual(got, SPEC_TEXTS)
        self.assertEqual([(t["group"], t["text"], t["type"]) for t in ns["KEEPER_TEXTS"]],
                         [(0, KEEPER_TEXT[0], KEEPER_TEXT[1])])
        groups = dict(re.findall(r"\b((?:YELL|EMOTE)_AV_\w+)\s*=\s*(\d+),", _header()))
        self.assertEqual(int(groups["YELL_AV_AGGRO"]), 0)
        self.assertEqual(int(groups["YELL_AV_FED_FIRST"]), 1)
        self.assertEqual(int(groups["EMOTE_AV_DRAIN"]), 5)
        self.assertEqual(int(groups["EMOTE_AV_KEEPER"]), 0)
        self.assertEqual(int(_header_number("kFedYells")), 4)

    def test_the_script_talks_each_group(self):
        cpp = CPP.read_text(encoding="utf-8")
        for call in ("Talk(YELL_AV_AGGRO)", "Talk(EMOTE_AV_DRAIN)", "Talk(EMOTE_AV_KEEPER)",
                     "Talk(uint8(YELL_AV_FED_FIRST + _feeds - 1))", "CarrierEmote(names)"):
            self.assertIn(call, cpp)


class AvatarSqlTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.statements = _statements(SQL_REV)
        cls.text = SQL_REV.read_text(encoding="utf-8")

    def test_the_stock_event_goes(self):
        for entry, last in ((8440, 22), (8443, 10), (8438, 3), (8497, 5)):
            self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = {entry} AND `id` "
                          f"BETWEEN 0 AND {last}", self.statements)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` = 8437 AND `id` = 0",
                      self.statements)
        self.assertIn("UPDATE `gameobject_template` SET `AIName` = '' WHERE `entry` IN (148418, 148419, 148420, "
                      "148421, 148998, 149432, 149433)", self.statements)
        self.assertIn("UPDATE `gameobject` SET `state` = 0 WHERE `id` = 149432 AND `guid` = 268933", self.statements)
        self.assertIn("UPDATE `gameobject` SET `state` = 0 WHERE `id` = 149433 AND `guid` = 268934", self.statements)

    def test_the_start_object(self):
        body = " ".join(self.statements)
        self.assertIn("'go_sunk_avatar_focus'", body)
        self.assertIn("DELETE FROM `gameobject` WHERE `guid` = 3016200 AND `id` = 301620", self.statements)
        spawn = [s for s in self.statements if s.startswith("INSERT INTO `gameobject` ")]
        self.assertEqual(len(spawn), 1)
        values = _values(spawn[0].split(" VALUES (", 1)[1].rstrip(")"))
        self.assertEqual([v.strip() for v in values[:7]], ["3016200", "301620", "109", "0", "0", "3", "1"])
        focus = re.search(r"kAvatarFocus\{ ([-\d.]+)f, ([-\d.]+)f, ([-\d.]+)f",
                          (MODULE_DIR / "SunkenTempleRework.h").read_text(encoding="utf-8"))
        self.assertEqual([float(v) for v in values[7:10]], [float(focus.group(i)) for i in (1, 2, 3)])
        template = [s for s in self.statements if s.startswith("INSERT INTO `gameobject_template` ")][0]
        tvalues = _values(template.split(" VALUES (", 1)[1].split(") ON DUPLICATE KEY UPDATE ", 1)[0])
        self.assertEqual(int(tvalues[2]), _visual("AV_START_OBJECT_GODI"))

    def test_texts_are_the_helpers_output(self):
        common, ns = _texts()
        sql = (common.creature_text_sql(ENTRY, ns["TEXTS"], ns["TEXT_COMMENT"])
               + common.creature_text_sql(302150, ns["KEEPER_TEXTS"], ns["KEEPER_TEXT_COMMENT"]))
        rendered = [" ".join(s.split()) for s in sql.split(";\n") if s.strip()]
        texts = [s for s in self.statements if "`creature_text`" in s]
        self.assertEqual(texts, rendered)

    def test_every_insert_counts_the_live_columns(self):
        inserts = [s for s in self.statements if s.startswith("INSERT INTO ")]
        self.assertEqual(len(inserts), 5)
        for s in inserts:
            match = re.match(r"INSERT INTO `(\w+)` \(([^)]*)\) VALUES (.*)$", s)
            self.assertTrue(match, s[:60])
            table = match.group(1)
            self.assertEqual(len(match.group(2).split(",")), LIVE_COLUMNS[table], table)
            rows = match.group(3).split(" ON DUPLICATE KEY UPDATE ", 1)[0]    # gameobject_template is an upsert
            for row in re.findall(r"\((\d+, .*?)\)(?:,|$)", rows):
                self.assertEqual(len(_values(row)), LIVE_COLUMNS[table], row[:60])

    def test_nothing_else_is_touched(self):
        body = " ".join(self.statements)
        for forbidden in ("creature_template`", "waypoint", "creature_addon", "INSERT INTO `conditions`",
                          "INSERT INTO `smart_scripts`", "DELETE FROM `creature` "):
            self.assertNotIn(forbidden, body)
        for s in self.statements:
            if s.startswith(("UPDATE `gameobject` ", "DELETE FROM `gameobject` ")):
                self.assertRegex(s, r"WHERE `(id` = \d+ AND `guid|guid` = \d+ AND `id)` = \d+$")
        self.assertNotIn("\t", self.text)
        self.assertTrue(self.text.endswith("\n"))
        for line in self.text.splitlines():
            self.assertLessEqual(len(line), 120, line)
            self.assertEqual(line, line.rstrip(), line)


if __name__ == "__main__":
    unittest.main()
