"""
Zul'Gurub's raid heroic (Zul'Gurub build WP DT-RH): source/world/dungeons/zul_gurub.py as generate.py loads it,
expanded against the live replay (handoff s3.2.2, s3.2.3, s3.3, s5, s7 #1 B, #2 A, #9 A, Df-5, Df-6, Df-17, Df-29).

Covered: the declaration (MapDifficulty 1011 Difficulty 2 and the stock row 29 overridden, both 40 players and
RaidDuration 604,800 with their Difficultystrings and the raid refusal; dungeon_access_template 133 and the stock 20
both at level 60; DungeonEncounter 1125-1134; the Edge's repoint to the credit spell 216040, inside the zul_gurub
spell reservation; the Edge's three brazier bodies as boss extras; trash keeps its normal template; the ids in their
blocks); the predicted heroic ids (`_HEROIC_ID`: the lock's lines for map 309 once minted, else the next ids after
the lock's last line in normal-entry order); the menu downscale table (the engine's GetDownscaledMapDifficultyData
over the merged rows: 10N and 25N enter normal, 10H heroic, 25H normal); and the expansion against the live replay:
no ERROR or WARNING, the ten heroic encounters paired in OrderIndex order with their credits (the Edge by the spell),
INSTANCE_BIND (flags_extra bit 1) on every boss's normal AND heroic template (the stock weekly lockout, #1 B), the
heroic templates at the normal row's level 63 and modifiers, `difficulty_entry_2` (never `_1`) on the 13 bosses and
nothing on trash, every creature spawn and every non-event gameobject spawn of the map with bit 4, and the patch-Z
MapDifficulty.dbc / DungeonEncounter.dbc merge.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_zul_gurub_heroic.py
"""

from __future__ import annotations

import ast
import re
import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import generate  # noqa: E402
from lib import dbcfile, dbcfmt, dungeon_checks, dungeon_encounters, dungeon_heroic, heroic_templates  # noqa: E402
from lib import source, spawn_state, spell_tables, sqlcorpus, state  # noqa: E402
from lib.dsl import registry  # noqa: E402

ZG_FILE = TOOL_ROOT / "source" / "world" / "dungeons" / "zul_gurub.py"
KIT_DIR = TOOL_ROOT / "source" / "npcs" / "zul_gurub"
IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")

MAP_ID = 309
# L-1 / L-2 (source/items/zul_gurub_loot.py): these ten bosses drop from their own heroic lootid (the five priests,
# Mandokir, Jin'do, Hakkar, Gahz'ranka and Gri'lek, the Edge's loot body on heroic)
LOOT_CARRIERS = {14507, 14509, 14510, 14515, 14517, 11382, 11380, 14834, 15114, 15082}
WEEK = 604_800
RAID_MESSAGE = "You must be level 60 and in a raid group to enter."
EDGE_CREDIT_SPELL = 216040
# normal id -> (heroic id, OrderIndex, Bit, name, credit (type, entry)), in OrderIndex order (the heroic pairing order)
ENCOUNTERS = {
    785: (1125, -1000, 1, "High Priestess Jeklik", (0, 14517)),
    784: (1126, 0, 0, "High Priest Venoxis", (0, 14507)),
    786: (1127, 2000, 2, "High Priestess Mar'li", (0, 14510)),
    787: (1128, 3000, 3, "Bloodlord Mandokir", (0, 11382)),
    788: (1129, 4000, 4, "Edge of Madness", (1, EDGE_CREDIT_SPELL)),
    789: (1130, 5000, 5, "High Priest Thekal", (0, 14509)),
    790: (1131, 6000, 6, "Gahz'ranka", (0, 15114)),
    791: (1132, 7000, 7, "High Priestess Arlokk", (0, 14515)),
    792: (1133, 8000, 8, "Jin'do the Hexxer", (0, 11380)),
    793: (1134, 9000, 9, "Hakkar", (0, 14834)),
}
HEROIC_ENCOUNTER_IDS = tuple(range(1125, 1135))
# the ten encounters' bosses plus the Edge's other three bodies (the brazier's summons, extra=)
BOSSES = (11380, 11382, 14507, 14509, 14510, 14515, 14517, 14834, 15082, 15083, 15084, 15085, 15114)
EDGE_EXTRAS = (15082, 15084, 15085)
# Both waves bind since W2-SETUP (2026-12-04): every boss's normal row runs its rework script (the Edge's four bodies
# share one), and the taunt-able bosses' heroic copies keep the immunity set -273 (Df-12, D8 / D10).
SCRIPTS = {
    14517: "boss_jeklik_rework", 14507: "boss_venoxis_rework", 14510: "boss_marli_rework",
    14509: "boss_thekal_rework", 14515: "boss_arlokk_rework", 11382: "boss_mandokir_rework",
    15114: "boss_gahzranka_rework", 15082: "boss_edge_of_madness_rework", 15083: "boss_edge_of_madness_rework",
    15084: "boss_edge_of_madness_rework", 15085: "boss_edge_of_madness_rework", 11380: "boss_jindo_rework",
    14834: "boss_hakkar_rework",
}
TAUNTABLE = {15082: -273, 14834: -273}
HAKKAR = 14834
INSTANCE_BIND = 0x1
HEROIC_BIT = 4
# The menu (GetDownscaledMapDifficultyData, DBCStores.cpp): a requested raid difficulty -> the one entered.
DOWNSCALE = {0: 0, 1: 0, 2: 2, 3: 0}


def _source_table(name: str) -> dict:
    text = ZG_FILE.read_text(encoding="utf-8")
    found = re.search(rf"^{name} = (\{{.*?^\}}|\{{[^\n]*\}})", text, re.M | re.S)
    assert found, name
    return ast.literal_eval(re.sub(r"#[^\n]*", "", found[1]))


def _downscale(pairs: set[tuple[int, int]], map_id: int, difficulty: int) -> int | None:
    """The engine's GetDownscaledMapDifficultyData: the difficulty a request for `difficulty` enters (None: none)."""
    if (map_id, difficulty) in pairs:
        return difficulty
    difficulty = difficulty - 2 if difficulty > 1 else difficulty - 1
    if (map_id, difficulty) in pairs:
        return difficulty
    difficulty -= 1
    return difficulty if (map_id, difficulty) in pairs else None


class DeclarationTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.reg = registry.load_class_file(ZG_FILE, ids_cfg=IDS)
        cls.entry = {e["map_id"]: e for e in cls.reg.dungeons}[MAP_ID]
        cls.heroic = cls.entry["heroic"]

    def test_the_ids(self):
        self.assertEqual((self.heroic["map_difficulty_id"], self.heroic["access_id"]), (1011, 133))
        self.assertEqual(self.heroic["encounter_ids"], HEROIC_ENCOUNTER_IDS)
        self.assertEqual((self.heroic["normal"]["map_difficulty_id"], self.heroic["normal"]["access_id"]), (29, 20))
        for block, values in (("mapdifficulty", (1011,)), ("dungeon_access", (133,)),
                              ("dungeonencounter", HEROIC_ENCOUNTER_IDS)):
            for value in values:
                self.assertTrue(IDS[block]["start"] <= value <= IDS[block]["end"], (block, value))

    def test_both_rows_are_40_players_and_weekly(self):
        md = {r["ID"]: r for r in self.reg.map_difficulties}
        self.assertEqual(sorted(md), [29, 1011])
        expect = {1011: (2, "RAID_DIFFICULTY_10PLAYER_HEROIC"), 29: (0, "RAID_DIFFICULTY_40PLAYER")}
        for row_id, (difficulty, string) in expect.items():
            with self.subTest(row=row_id):
                row = md[row_id]
                self.assertEqual((row["MapID"], row["Difficulty"], row["MaxPlayers"], row["RaidDuration"]),
                                 (MAP_ID, difficulty, 40, WEEK))
                self.assertEqual((row["Difficultystring"], row["Message_Lang_enUS"]), (string, RAID_MESSAGE))

    def test_both_access_rows_at_level_60(self):
        access = {r["id"]: r for r in self.reg.dungeon_access}
        self.assertEqual({i: (r["map_id"], r["difficulty"], r["min_level"], r["max_level"]) for i, r in access.items()},
                         {20: (MAP_ID, 0, 60, 0), 133: (MAP_ID, 2, 60, 0)})

    def test_the_raid_heroic_switches(self):
        self.assertEqual((self.heroic["difficulty"], self.heroic["tier"]), (2, "raid"))
        self.assertIs(self.heroic["trash_templates"], False)
        self.assertIs(self.heroic["spawn_mask"], True)
        self.assertIs(self.heroic["event_spawns"], False)
        self.assertEqual((self.heroic["normal_only_creatures"], self.heroic["no_credit"]), ((), ()))
        self.assertEqual({entry for entry, _pairs in self.heroic["overrides"]}, LOOT_CARRIERS)

    def test_both_waves_are_bound(self):
        text = (KIT_DIR / "_common.py").read_text(encoding="utf-8")
        self.assertEqual(re.findall(r"^BIND_WAVE_2\s*=\s*(True|False)\s*$", text, re.M), ["True"])
        overrides = {entry: dict(pairs) for entry, pairs in self.heroic["overrides"]}
        for entry, immunity in TAUNTABLE.items():
            with self.subTest(entry=entry):
                self.assertEqual(dict(overrides[entry]["columns"])["CreatureImmunitiesId"], immunity)

    def test_the_edge_credits_by_its_spell(self):
        decls = {d["id"]: d for d in self.reg.encounter_declarations}
        self.assertEqual(sorted(decls), [788])
        self.assertEqual((decls[788]["kind"], decls[788]["credit"], decls[788]["name"]),
                         ("repoint", (1, EDGE_CREDIT_SPELL), None))
        spells = IDS["reservations"]["zul_gurub"]["spell"]
        self.assertTrue(spells["start"] <= EDGE_CREDIT_SPELL <= spells["end"])
        # the Edge's slice (handoff 3.3: 216040-216119), its first id as the Uldaman D8's credit
        self.assertTrue(216040 <= EDGE_CREDIT_SPELL <= 216119)

    def test_the_edges_three_brazier_bodies_are_boss_extras(self):
        creatures = {c["entry"]: c for c in self.entry["creatures"]}
        for entry in EDGE_EXTRAS:
            self.assertEqual((creatures[entry]["role"], creatures[entry]["source"]), ("boss", "extra"))
        self.assertEqual({e for e, c in creatures.items() if c["role"] == "boss"}, set(BOSSES))

    def test_the_menu_downscale(self):
        pairs = {(int(r["MapID"]), int(r["Difficulty"])) for r in self.reg.map_difficulties}
        self.assertEqual({d: _downscale(pairs, MAP_ID, d) for d in range(4)}, DOWNSCALE)

    def test_the_predicted_heroic_ids(self):
        """The lock's lines for map 309 once a write run minted them; before that the next ids after the lock's last
        line, in normal-entry order (heroic_templates.assign_ids)."""
        predicted = _source_table("_HEROIC_ID")
        self.assertEqual(sorted(predicted), sorted(BOSSES))
        lock = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text(), IDS[heroic_templates.LOCK_BLOCK])
        minted = {n: h for n, h in lock.pairs.items() if lock.maps.get(n) == MAP_ID}
        if minted:
            self.assertEqual({n: minted[n] for n in predicted if n in minted}, {n: predicted[n] for n in minted})
        else:
            start = max(lock.pairs.values()) + 1
            expected = {n: start + i for i, n in enumerate(sorted(predicted))}
            if predicted != expected:
                self.skipTest(f"the lock moved since 2026-12-03 (next id {start}): W2-SETUP reconciles _HEROIC_ID "
                              f"(Df-29)")


class ExpansionTest(unittest.TestCase):
    """The declaration against the live replay (warm cache: about a minute; cold: a few minutes)."""

    @classmethod
    def setUpClass(cls):
        sqlcorpus.activate(generate.CACHE_DIR, generate.cache_code_version())
        try:
            creature_index = spell_tables.load_creature_table_index()
            existing = {int(r["entry"]): r for r in creature_index.live_rows("creature_template")}
            cls.dsl = {
                k: list(v) if isinstance(v, list) else v for k, v in registry.load_classes_dir(
                    generate.SOURCE_DIR / "world" / "dungeons", ids_cfg=IDS, existing_creature_rows=existing,
                    creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS, live_data={},
                ).items()
            }
            if KIT_DIR.is_dir():  # the boss package (S0 and the boss WPs) as it lands
                kit = registry.load_class_package(
                    KIT_DIR, ids_cfg=IDS, existing_creature_rows=existing,
                    creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
                    creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data={},
                )
                for key in ("creature_templates", "creature_template_models", "creature_template_edits"):
                    cls.dsl[key] = cls.dsl.get(key, []) + list(getattr(kit, key))
                cls.spell_ids = {int(e["id"]) for e in getattr(kit, "spells", []) if isinstance(e, dict)}
            else:
                cls.spell_ids = set()
            cls.dsl["dungeons"] = [e if e["map_id"] == MAP_ID else dict(e, heroic=None) for e in cls.dsl["dungeons"]]
            cls.dsl["encounter_declarations"] = [d for d in cls.dsl["encounter_declarations"] if d["id"] == 788]
            cls.dsl["map_difficulties"] = [r for r in cls.dsl["map_difficulties"] if r["MapID"] == MAP_ID]
            cls.dsl["dungeon_access"] = [r for r in cls.dsl["dungeon_access"] if r["map_id"] == MAP_ID]
            cls.index = spell_tables.load_spell_table_index()
            cls.encounters = dungeon_encounters.expand(cls.dsl, lambda: dungeon_encounters.load_inputs(
                cls.index, {*existing, *(int(r["entry"]) for r in cls.dsl.get("creature_templates", []))},
                spell_ids=cls.spell_ids, ids_cfg=IDS))
            cls.live = dungeon_heroic.load_live_world(existing, cls.index)
            cls.out = dungeon_heroic.expand(cls.dsl, lambda: cls.live, ids_cfg=IDS)
            cls.check = dungeon_checks.errors_for_run(cls.dsl, cls.index, expansion=cls.out)
            cls.edited = dungeon_heroic.with_declared_templates(cls.live, cls.dsl).creature_templates
        finally:
            sqlcorpus.deactivate()
        cls.entry = next(e for e in cls.dsl["dungeons"] if e["map_id"] == MAP_ID)
        cls.heroic_rows = {int(r["entry"]): r for r in cls.dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}

    def test_it_is_clean(self):
        # until D8 declares the Edge's credit spell the run warns once, on the normal row 788
        spell_warnings = [w for w in self.encounters.warnings if f"credit spell {EDGE_CREDIT_SPELL}" in w]
        self.assertEqual(len(spell_warnings), 0 if EDGE_CREDIT_SPELL in self.spell_ids else 1, spell_warnings)
        self.assertEqual([w for w in self.encounters.warnings if w not in spell_warnings], [])
        self.assertEqual(self.encounters.errors, [])
        # W2-SETUP reconciled every difficulty_entry_2 (Df-29): no kit add is left without one
        self.assertEqual(self.out.errors, [])
        self.assertEqual(self.out.warnings, [])
        self.assertEqual([e for e in self.check if e not in self.out.errors], [])

    def test_ten_heroic_encounters_in_order_with_their_credit(self):
        heroic = {r["ID"]: r for r in self.dsl["dungeon_encounters"] if r["MapID"] == MAP_ID and r["Difficulty"] == 2}
        self.assertEqual(sorted(heroic), list(HEROIC_ENCOUNTER_IDS))
        credits = {int(r["entry"]): r for r in self.dsl["instance_encounters"]}
        for normal, (heroic_id, order, bit, name, credit) in ENCOUNTERS.items():
            with self.subTest(normal=normal):
                row = heroic[heroic_id]
                self.assertEqual((row["OrderIndex"], row["Bit"], row["Name_Lang_enUS"]), (order, bit, name))
                self.assertEqual((credits[heroic_id]["creditType"], credits[heroic_id]["creditEntry"]), credit)
                self.assertEqual(credits[heroic_id]["lastEncounterDungeon"], 0)
        self.assertEqual((credits[788]["creditType"], credits[788]["creditEntry"]), (1, EDGE_CREDIT_SPELL))

    def test_instance_bind_on_every_bosss_normal_and_heroic_template(self):
        mapping = self.entry["heroic_entries"]
        self.assertEqual(sorted(mapping), sorted(BOSSES))
        for boss in BOSSES:
            with self.subTest(boss=boss):
                normal = int(self.edited[boss].get("flags_extra") or 0)
                self.assertTrue(normal & INSTANCE_BIND, f"normal {boss} flags_extra {normal}")
                heroic = int(self.heroic_rows[mapping[boss]]["flags_extra"])
                self.assertTrue(heroic & INSTANCE_BIND, f"heroic {mapping[boss]} flags_extra {heroic}")

    def test_every_boss_runs_its_rework_script_on_both_waves(self):
        self.assertEqual(sorted(SCRIPTS), sorted(BOSSES))
        for boss, script in SCRIPTS.items():
            with self.subTest(boss=boss):
                self.assertEqual((self.edited[boss].get("ScriptName"), self.edited[boss].get("AIName")), (script, ""))

    def test_the_taunt_able_heroic_copies_and_hakkars_name(self):
        mapping = self.entry["heroic_entries"]
        for boss, immunity in TAUNTABLE.items():
            with self.subTest(boss=boss):
                self.assertEqual(int(self.edited[boss]["CreatureImmunitiesId"]), immunity)
                self.assertEqual(int(self.heroic_rows[mapping[boss]]["CreatureImmunitiesId"]), immunity)
        # mod-playerbots matches Hakkar by name on the threat list (STAGE-WP-PB-REPORT): the heroic copy keeps it
        self.assertEqual(self.heroic_rows[mapping[HAKKAR]]["name"], "Hakkar")

    def test_the_heroic_templates_keep_the_normal_level_and_modifiers(self):
        for boss, heroic_entry in self.entry["heroic_entries"].items():
            with self.subTest(boss=boss):
                row, normal = self.heroic_rows[heroic_entry], self.edited[boss]
                for column in ("minlevel", "maxlevel", "exp", "HealthModifier", "DamageModifier", "lootid", "rank",
                               "unit_class", "npcflag"):
                    if column == "lootid" and boss in LOOT_CARRIERS:
                        self.assertEqual(int(row[column]), heroic_entry, column)  # its own heroic lootid
                        continue
                    self.assertEqual(float(row[column]), float(normal[column]), column)
                self.assertEqual(int(row["minlevel"]), 63)
                self.assertEqual((row["ScriptName"], row["AIName"]), ("", ""))

    def test_difficulty_entry_2_on_the_bosses_only(self):
        edits = {int(r["entry"]): r for r in self.dsl["creature_template_edits"]
                 if "difficulty_entry_2" in r.get("_update_columns", ())}
        self.assertEqual(sorted(edits), sorted(BOSSES))
        self.assertFalse(any("difficulty_entry_1" in r.get("_update_columns", ()) and
                             int(r["entry"]) in self.entry["heroic_entries"]
                             for r in self.dsl["creature_template_edits"]))
        trash = {c["entry"] for c in self.entry["creatures"] if c["role"] == "trash" and c["source"] != "extra"}
        self.assertFalse(trash & set(self.entry["heroic_entries"]))

    def test_the_predicted_ids_are_the_mint(self):
        minted = {int(line.split()[0]): int(line.split()[1]) for line in self.out.lock_appended}
        predicted = _source_table("_HEROIC_ID")
        lock = heroic_templates.parse_lock(heroic_templates.LOCK_PATH.read_text(), IDS[heroic_templates.LOCK_BLOCK])
        if any(lock.maps.get(n) == MAP_ID for n in lock.pairs):
            self.assertEqual({n: h for n, h in self.entry["heroic_entries"].items() if n in predicted}, predicted)
        elif minted != {n: predicted[n] for n in minted}:
            self.skipTest("the lock moved since 2026-12-03: W2-SETUP reconciles _HEROIC_ID (Df-29)")

    def test_every_spawn_of_the_map_on_heroic_bar_the_event_ones(self):
        guids = {}
        for block in self.out.spawn_blocks:
            table = re.search(r"UPDATE `(\w+)`", block)[1]
            self.assertIn(f"`spawnMask` | {HEROIC_BIT} WHERE", block)
            guids[table] = {int(g) for g in re.findall(r"\d+", block.split("`guid` IN (")[1])}
        for table in spawn_state.SPAWN_TABLES:
            with self.subTest(table=table):
                rows = {g: r for g, r in self.live.spawns.get(table, {}).items() if int(r.get("map") or 0) == MAP_ID}
                events = self.live.event_guids.get(table, set())
                wanted = {g for g, r in rows.items() if g not in events
                          and not spawn_state.spawn_mask(r) & HEROIC_BIT}
                self.assertEqual(guids.get(table, set()), wanted)
        # 927 stock creature spawns on map 309; the wave 1 and 2 revs delete 31 (W1: Venoxis's four cobras; W2: D7's 17
        # on the north bank, D9's ten Sacrificed Trolls), so 896 after every rev (live 2026-12-04). 880 leaves room
        # for a later rev's deletions while still catching a broken extraction. Counted as heroic after the rev: the
        # rev's own guids plus the spawns already live on heroic (all of them once ZG deployed, 2026-12-05).
        creatures = {g: r for g, r in self.live.spawns.get("creature", {}).items() if int(r.get("map") or 0) == MAP_ID}
        on_heroic = {g for g, r in creatures.items() if spawn_state.spawn_mask(r) & HEROIC_BIT}
        self.assertGreaterEqual(len(guids.get("creature", set()) | on_heroic), 880)

    def test_the_patch_z_rows_merge_over_the_stock_rows(self):
        md_path = state.BASE_DBC_DIR / dbcfmt.MAPDIFFICULTY.dbc_filename
        base = dbcfile.read_dbc(md_path, dbcfmt.MAPDIFFICULTY)
        merged = {r["ID"]: r for r in base}
        merged.update(dungeon_checks.map_difficulty_client_rows(self.dsl["map_difficulties"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.MAPDIFFICULTY.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.MAPDIFFICULTY, list(merged.values()), base))
            back = dbcfile.read_dbc(path, dbcfmt.MAPDIFFICULTY)
        by_id = {r["ID"]: r for r in back}
        self.assertEqual(len(back), len(base) + 1)
        for row_id, difficulty in ((29, 0), (1011, 2)):
            self.assertEqual((by_id[row_id]["MapID"], by_id[row_id]["Difficulty"], by_id[row_id]["MaxPlayers"],
                              by_id[row_id]["RaidDuration"]), (MAP_ID, difficulty, 40, WEEK))
        self.assertEqual({k: v for k, v in by_id.items() if k not in (29, 1011)},
                         {r["ID"]: r for r in base if r["ID"] != 29})
        pairs = {(r["MapID"], r["Difficulty"]) for r in back}
        self.assertEqual({d: _downscale(pairs, MAP_ID, d) for d in range(4)}, DOWNSCALE)

        de_path = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        base_de = dbcfile.read_dbc(de_path, dbcfmt.DUNGEONENCOUNTER)
        merged_de = {r["ID"]: r for r in base_de}
        merged_de.update(dungeon_heroic.client_encounter_rows(self.dsl["dungeon_encounters"]))
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / dbcfmt.DUNGEONENCOUNTER.dbc_filename
            path.write_bytes(dbcfile.pack_client_dbc(dbcfmt.DUNGEONENCOUNTER, list(merged_de.values()), base_de))
            back_de = dbcfile.read_dbc(path, dbcfmt.DUNGEONENCOUNTER)
        self.assertEqual(len(back_de), len(base_de) + 10)
        self.assertEqual(sorted(r["ID"] for r in back_de if r["MapID"] == MAP_ID and r["Difficulty"] == 2),
                         list(HEROIC_ENCOUNTER_IDS))


if __name__ == "__main__":
    unittest.main()
