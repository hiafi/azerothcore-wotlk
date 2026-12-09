"""
Wailing Caverns build WP-S0, the data skeleton: source/npcs/wailing_caverns/ against the skeleton's C++
(modules/mod-dungeon-bosses src/WailingCaverns/WailingCavernsRework.h, the instance and the WPs' files) and the S0 SQL
rev.

Checks:
  - the nine bosses (Anacondra 3671, Cobrahn 3669, Kresh 3653, Pythas 3670, Skum 3674, the rare 5912, Serpentis 3673,
    Verdan 5775, Mutanus 3654) are bound by a creature_template_columns() edit to the header's script name, with
    SmartAI off, immunity 1977 (s10 U7 B: fear, horror and stun), INSTANCE_BIND with both assist flags, detection range
    12, the stock DamageModifier (not set), no faction (Kresh stays 7, s10 #14 B) and the normal health of handoff
    s3.6 (the header's Health table, on the class and level base); the Disciple, Naralex and the Ectoplasm carry their
    S0 columns;
  - a registered name is always bound, and a bound name is registered once its WP's file exists (a registered,
    unbound name logs "is not assigned" at boot, R-1-FW m-4);
  - the S0 rev drops the SmartAI of exactly those eleven entries and the two action lists, the five condition rows,
    the Disciple's summon groups, hides Shambler 45724, and writes the Disciple's menus and texts and the two portal
    GO templates the header names;
  - the S0 rev inserts the bosses' immunity set 1977: 1972's mask plus HORROR, so fear, horror and stun are all in it
    (U7 B), with no school, dispel, effect or aura immunity;
  - the header's spell slices tile the `wailing_caverns` spell reservation; S0's spells sit in instance.py and are the
    header's numbers; the instance's creatures are the header's.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_wailing_caverns_npcs.py
"""

from __future__ import annotations

import math
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import test_id_blocks as id_blocks  # noqa: E402
from lib.dsl import registry  # noqa: E402

MODULE_DIR = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src" / "WailingCaverns"
HEADER = MODULE_DIR / "WailingCavernsRework.h"
PACKAGE = TOOL_ROOT / "source" / "npcs" / "wailing_caverns"
S0_REV = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_skeleton_wailing_caverns.sql"

IMMUNITY_BOSS_STUN = 1972
IMMUNITY_WC_BOSS = 1977
KIT_1972_MECHANICS = 1217821862       # creature_immunities 1972 MechanicsMask (SELECT 2026-12-09)
MECHANIC_FEAR, MECHANIC_STUN, MECHANIC_HORROR = 5, 12, 24   # SharedDefines.h; the mask is 1 << mechanic
BOSS_FLAGS_EXTRA = 0x1 | 0x02000000 | 0x04000000
BOSS_DETECTION_RANGE = 12.0

# creature_classlevelstats basehp0 (SELECT 2026-12-08): (class, level)
BASE_HEALTH = {(1, 19): 449, (1, 20): 484, (2, 20): 433}

# entry: (script name, the header's Health / HealthModifier name, (class, level), the boss file)
BOSSES = {
    3671: ("boss_lady_anacondra_rework", "kAnacondra", (2, 20)),
    3669: ("boss_lord_cobrahn_rework", "kCobrahn", (2, 20)),
    3653: ("boss_kresh_rework", "kKresh", (1, 20)),
    3670: ("boss_lord_pythas_rework", "kPythas", (2, 20)),
    3674: ("boss_skum_rework", "kSkum", (1, 20)),
    5912: ("boss_deviate_faerie_dragon_rework", "kFaerieDragon", (1, 19)),
    3673: ("boss_lord_serpentis_rework", "kSerpentis", (2, 20)),
    5775: ("boss_verdan_the_everliving_rework", "kVerdan", (1, 20)),
    3654: ("boss_mutanus_the_devourer_rework", "kMutanus", (1, 20)),
}

SMART_DROPPED = (3654, 3669, 3670, 3671, 3673, 3674, 3678, 3679, 5763, 5775, 5912)


def _load():
    t = id_blocks
    return registry.load_class_package(
        PACKAGE, ids_cfg=t.IDS, trainer_index=t._AnyTrainer(), existing_group_ids=t._AnySet(),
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


def _registered(macro: str) -> set[str]:
    names = set()
    for path in MODULE_DIR.glob("*.cpp"):
        names.update(re.findall(rf"^\s*{macro}\((\w+),", path.read_text(), re.M))
    return names


def _statements(path: Path) -> list[str]:
    text = re.sub(r"^--.*$", "", path.read_text(encoding="utf-8"), flags=re.M)
    return [" ".join(s.split()) for s in text.split(";") if s.strip()]


class WailingCavernsSkeletonTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        registry.record_provenance()
        try:
            cls.reg = _load()
            cls.spell_files = {int(s["id"]): Path(registry.declared_in(s) or "").name for s in cls.reg.spells}
        finally:
            registry.stop_provenance()
        cls.edits = {int(r["entry"]): r for r in cls.reg.creature_template_edits}
        cls.rows = {int(r["entry"]): r for r in cls.reg.creature_templates}
        cls.creature_scripts = _registered("RegisterDungeonReworkCreatureAI")
        cls.go_scripts = _registered("RegisterDungeonReworkGameObjectAI")
        cls.rev = _statements(S0_REV)
        cls.header = HEADER.read_text()

    def _header_health(self, name: str) -> int:
        found = re.findall(rf"NH<std::uint32_t> constexpr {name}\{{ (\d+), (\d+) \}};", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0][0])

    def _header_modifier(self, name: str) -> float:
        start = self.header.index("namespace HealthModifier")
        block = self.header[start:self.header.index("}", start)]
        found = re.findall(rf"float constexpr {name} = (\d+\.\d+)f;", block)
        self.assertEqual(len(found), 1, name)
        return float(found[0])

    def _header_number(self, name: str) -> int:
        found = re.findall(rf"\b{name}\s*=\s*(\d+)[,;]", self.header)
        self.assertEqual(len(found), 1, name)
        return int(found[0])

    def test_the_nine_bosses_are_bound(self):
        header_scripts = re.findall(r'"(boss_\w+_rework)"', self.header[self.header.index("kBossScriptNames"):])
        for entry, (script, name, base_key) in BOSSES.items():
            with self.subTest(entry=entry):
                self.assertIn(script, header_scripts)
                row = self.edits.get(entry)
                self.assertIsNotNone(row, "no creature_template_columns() edit")
                self.assertEqual(row["ScriptName"], script)
                self.assertEqual(row["AIName"], "")
                self.assertEqual(row["CreatureImmunitiesId"], IMMUNITY_WC_BOSS)
                self.assertEqual(int(row["flags_extra"]), BOSS_FLAGS_EXTRA)
                self.assertEqual(float(row["detection_range"]), BOSS_DETECTION_RANGE)
                self.assertNotIn("DamageModifier", row, "s3.6: the stock tank hits on normal")
                self.assertNotIn("faction", row, "s10 #14 B: no faction change (Kresh stays 7)")
                self.assertAlmostEqual(float(row["HealthModifier"]), self._header_modifier(name), places=4)
                # the engine's rounding (ceil of base x float(mod)): at least the built health, within 5
                health = math.ceil(BASE_HEALTH[base_key] * float(row["HealthModifier"]))
                self.assertGreaterEqual(health, self._header_health(name))
                self.assertLessEqual(health, self._header_health(name) + 5)

    def test_the_awakening_units(self):
        disciple = self.edits[3678]
        self.assertEqual(disciple["ScriptName"], "npc_disciple_of_naralex_rework")
        self.assertEqual(disciple["AIName"], "")
        self.assertEqual(int(disciple["gossip_menu_id"]), self._header_number("kGossipMenuWaiting"))
        self.assertNotIn("faction", disciple)
        self.assertEqual(self.edits[3679]["ScriptName"], "npc_naralex_rework")
        self.assertEqual(self.edits[3679]["AIName"], "")
        self.assertEqual(self.edits[5763]["AIName"], "")
        self.assertIn('kDiscipleScriptName[] = "npc_disciple_of_naralex_rework"', self.header)
        self.assertIn('kNaralexScriptName[] = "npc_naralex_rework"', self.header)

    def test_registered_names_are_bound(self):
        bound = {r.get("ScriptName") for r in (*self.edits.values(), *self.rows.values())} - {None, ""}
        self.assertEqual(self.creature_scripts - bound, set(), "a registered name nothing binds (R-1-FW m-4)")
        # a bound boss name is registered once its WP's file exists
        for entry, (script, _name, _base) in BOSSES.items():
            if (MODULE_DIR / f"{script}.cpp").exists():
                with self.subTest(entry=entry):
                    self.assertIn(script, self.creature_scripts)
        self.assertIn("go_wc_dwell_object", self.go_scripts)

    def test_the_instances_spells_and_creatures(self):
        for name, sid in (("SPELL_NIGHTMARE_FRAGMENT", 219401), ("SPELL_DISCIPLE_OWL_FORM", 219402),
                          ("SPELL_DISCIPLE_AWAKENING", 219403), ("SPELL_LEDGE_SLOW_FALL", 219404)):
            with self.subTest(name=name):
                self.assertEqual(self._header_number(name), sid)
                self.assertEqual(self.spell_files.get(sid), "instance.py")
        for name, entry in (("NPC_DREAM_PORTAL_ANCHOR", 301750), ("NPC_DREAM_STALKER", 301751),
                            ("NPC_BOTH_WORLDS_STALKER", 301752), ("NPC_LEDGE_STALKER", 301753),
                            ("NPC_FRAGMENT", 301754)):
            with self.subTest(name=name):
                self.assertEqual(self._header_number(name), entry)
                self.assertIn(entry, self.rows)
        for entry in (301750, 301751, 301752, 301753):
            self.assertTrue(int(self.rows[entry]["unit_flags"]) & 0x02000000, "helpers are not selectable")
        fragment = self.rows[301754]
        self.assertEqual(int(fragment["unit_flags"]) & 0x02000002, 0, "dreamers attack the Fragment")
        self.assertEqual(int(fragment["minlevel"]), 60)
        # KT-WC's carried unit (DungeonKitDream.h kCarriedUnitScript): its AI, and an evade never refills it
        self.assertEqual(fragment["ScriptName"], "npc_dungeon_kit_carried_unit")
        self.assertEqual(int(fragment["RegenHealth"]), 0)
        self.assertGreaterEqual(math.ceil(3052 * float(fragment["HealthModifier"])),
                                self._header_number("kFragmentHealth"))
        for sid in (219401, 219402, 219403, 219404):
            self.assertTrue(219400 <= sid <= 219439)

    def test_the_skeleton_rev(self):
        listed = ", ".join(str(e) for e in SMART_DROPPED)
        self.assertIn(f"DELETE FROM `smart_scripts` WHERE `source_type` = 0 AND `entryorguid` IN ({listed})", self.rev)
        self.assertIn("DELETE FROM `smart_scripts` WHERE `source_type` = 9 AND `entryorguid` IN (367800, 367900)",
                      self.rev)
        self.assertEqual(len([s for s in self.rev if "smart_scripts" in s]), 2)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 15 AND `SourceGroup` = 201 AND "
                      "`SourceEntry` = 0", self.rev)
        self.assertIn("DELETE FROM `conditions` WHERE `SourceTypeOrReferenceId` = 22 AND `SourceGroup` = 26 AND "
                      "`SourceEntry` = 3678", self.rev)
        self.assertIn("DELETE FROM `creature_summon_groups` WHERE `summonerId` = 3678 AND `summonerType` = 0",
                      self.rev)
        guid = self._header_number("kHiddenShamblerGuid")
        self.assertIn(f"UPDATE `creature` SET `spawnMask` = 0 WHERE `id` = 5761 AND `guid` = {guid}", self.rev)
        # no faction write (s10 #14 B), no spawn
        self.assertFalse([s for s in self.rev if "creature_template`" in s and "`faction`" in s])
        self.assertFalse([s for s in self.rev if s.startswith("INSERT INTO `creature` ")])
        creature_writes = [s for s in self.rev if re.match(r"(UPDATE|DELETE FROM) `creature` ", s)]
        self.assertEqual(len(creature_writes), 1)
        sql = S0_REV.read_text(encoding="utf-8")
        # the menus and texts the header names
        for menu, text in (("kGossipMenuWaiting", "kNpcTextWaiting"), ("kGossipMenuIdle", "kNpcTextIdle"),
                           ("kGossipMenuDone", "kNpcTextDone")):
            self.assertRegex(sql, rf"\({self._header_number(menu)}, {self._header_number(text)}\)")
            self.assertRegex(sql, rf"\({self._header_number(text)},")
        waiting = self._header_number("kGossipMenuWaiting")
        self.assertRegex(sql, rf"\({waiting}, {self._header_number('kGossipOptionWake')}, 0, 'Wake him\.'")
        self.assertRegex(sql, rf"\({waiting}, {self._header_number('kGossipOptionWakeAll')}, 0, 'Wake him all at "
                              r"once\.'")
        # U8 B: the hard mode can be stood down after a wipe and the Fragments stay spent (R-1-MU m1)
        self.assertNotIn("No way back", sql)
        self.assertIn("the Fragments stay spent", sql)
        # the two portals: GOOBERs run by the kit's job object, not selectable until a job opens them
        for name in ("GO_DREAM_PORTAL", "GO_NIGHTMARE_PORTAL"):
            entry = self._header_number(name)
            self.assertRegex(sql, rf"\({entry}, 10, \d+, '[A-Za-z ]+', '', '', '', 1, ")
            self.assertRegex(sql, rf"\({entry}, 0, 16, 0, 0, 0, 0, 0, 0\)")
        self.assertEqual(sql.count("'go_wc_dwell_object'"), 2)

    def test_the_boss_immunity_set(self):
        common = (PACKAGE / "_common.py").read_text(encoding="utf-8")
        self.assertRegex(common, rf"\nIMMUNITY_WC_BOSS = {IMMUNITY_WC_BOSS}\n")
        self.assertIn("'CreatureImmunitiesId': IMMUNITY_WC_BOSS,", common)
        mask = KIT_1972_MECHANICS | (1 << MECHANIC_HORROR)
        for mechanic in (MECHANIC_FEAR, MECHANIC_HORROR, MECHANIC_STUN):
            self.assertTrue(mask >> mechanic & 1, mechanic)
        self.assertIn(f"DELETE FROM `creature_immunities` WHERE `ID` = {IMMUNITY_WC_BOSS}", self.rev)
        rows = [s for s in self.rev if s.startswith("INSERT INTO `creature_immunities`")]
        self.assertEqual(len(rows), 1)
        self.assertIn(f"({IMMUNITY_WC_BOSS}, 0, 0, {mask}, '', '', 0, 0, '", rows[0])
        self.assertNotEqual(IMMUNITY_WC_BOSS, IMMUNITY_BOSS_STUN, "1972 has other users: never widened (U7 B)")

    def test_slices_tile_the_reservation(self):
        spell = id_blocks.RESERVATIONS["wailing_caverns"]["spell"]
        found = re.findall(r"IdSlice constexpr kSpells(\w+)\{ (\d+), (\d+) \}", self.header)
        slices = {name: (int(a), int(b)) for name, a, b in found}
        self.assertEqual(slices.pop("Reservation"), (spell["start"], spell["end"]))
        parts = sorted(slices.values())
        self.assertEqual(parts[0][0], spell["start"])
        self.assertEqual(parts[-1][1], spell["end"])
        for (_a0, a1), (b0, _b1) in zip(parts, parts[1:]):
            self.assertEqual(b0, a1 + 1)
        creature = id_blocks.RESERVATIONS["wailing_caverns"]["creature"]
        for entry in (301750, 301754, 301760, 301761):
            self.assertTrue(creature["start"] <= entry <= creature["end"])


if __name__ == "__main__":
    unittest.main()
