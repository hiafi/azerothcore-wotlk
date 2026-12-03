"""
The raid heroic (Zul'Gurub build WP DT-RH): `raid_heroic()` / `raid_normal()` in lib/dsl/dungeon.py and the
difficulty-2 paths of lib/dungeon_heroic.py, lib/heroic_templates.py and lib/dungeon_checks.py, on fixtures (the real
Zul'Gurub declaration is lib/test_zul_gurub_heroic.py's).

Covered: the declaration (defaults: Difficulty 2, 40 players, a week, the raid strings and message; the normal edit
under the stock ids; every validation raise); the rows (MapDifficulty heroic and normal, both access rows); the
expansion at difficulty 2: encounter copies with Difficulty 2, the spawnMask bit 4 UPDATE (a spawn already at 5 left
alone), `difficulty_entry_2` (never `_1`) on the normal rows, a declared edit's joined column taken back out by a second
expand(), the SmartAI widening with flag 0x08 and the SpellDifficulty slot 3 swap; the heroic templates (bosses and
`extra=` adds only, trash skipped; the "raid" tier keeps level, exp and modifiers; an override's health solved at the
normal level; INSTANCE_BIND on every boss copy, a WARNING for a boss whose normal row lacks it; the retired revert on
`difficulty_entry_2`); dungeon_checks (the normal edit passes; a stock id of another map, a live access row of another
map ERROR); the 5-man heroic paths unchanged (spawn bit 2, `difficulty_entry_1`, flag 0x04).

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_raid_heroic.py
"""

from __future__ import annotations

import math
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dungeon_checks, dungeon_heroic, heroic_templates, spell_tables  # noqa: E402
from lib.dsl import dungeon as dungeon_dsl  # noqa: E402
from lib.table_testkit import load_dsl  # noqa: E402

HT = heroic_templates
IDS_CFG = {
    "mapdifficulty": {"start": 1000, "end": 1099}, "dungeon_access": {"start": 122, "end": 199},
    "dungeonencounter": {"start": 1000, "end": 1199}, "creature_heroic": {"start": 310000, "end": 311999},
}
# creature_classlevelstats level 63 (the stock ZG bosses' level; FACTS-STOCK 3: basehp0 class 1 3,331, class 2 2,665)
STATS = {
    (63, 1): {"level": 63, "class": 1, "basehp0": 3331, "basehp1": 5435, "basemana": 0, "basearmor": 4091,
              "attackpower": 270, "damage_base": 35.775},
    (63, 2): {"level": 63, "class": 2, "basehp0": 2665, "basehp1": 4347, "basemana": 2620, "basearmor": 4089,
              "attackpower": 256, "damage_base": 33.1092},
    (60, 1): {"level": 60, "class": 1, "basehp0": 3052, "basehp1": 4979, "basemana": 0, "basearmor": 3750,
              "attackpower": 252, "damage_base": 33.9625},
}


def _tpl(entry: int, name: str, **columns) -> dict:
    row = dict(spell_tables.CREATURE_TEMPLATE_DEFAULTS)
    row.update(entry=entry, name=name, minlevel=63, maxlevel=63, exp=0, rank=3, unit_class=2, BaseAttackTime=2000,
               faction=28, lootid=entry, HealthModifier=125, DamageModifier=15, ArmorModifier=1.3, ManaModifier=10,
               flags_extra=1, ScriptName=f"boss_{entry}")
    row.update(columns)
    return row


TEMPLATES = {
    14517: _tpl(14517, "High Priestess Jeklik", flags_extra=513),
    14834: _tpl(14834, "Hakkar", HealthModifier=270, DamageModifier=20, flags_extra=0x6000001),
    15082: _tpl(15082, "Gri'lek", unit_class=1, HealthModifier=100, DamageModifier=22.5, BaseAttackTime=1600),
    15083: _tpl(15083, "Hazza'rah", HealthModifier=100, DamageModifier=22.5),
    11350: _tpl(11350, "Gurubashi Axe Thrower", minlevel=60, maxlevel=60, rank=1, unit_class=1, HealthModifier=5,
                DamageModifier=7, flags_extra=0, ScriptName="", AIName="SmartAI"),
    301400: _tpl(301400, "Kit Add", minlevel=60, maxlevel=60, rank=1, unit_class=1, HealthModifier=1, flags_extra=0,
                 ScriptName="npc_kit_add"),
    301401: _tpl(301401, "Unbound Boss", flags_extra=0),
}
SIDE_ROWS = {"creature_template_model": [
    {"CreatureID": e, "Idx": 0, "CreatureDisplayID": 1000 + i, "DisplayScale": 1, "Probability": 1,
     "VerifiedBuild": 12340} for i, e in enumerate(sorted(TEMPLATES))
]}
NORMAL = "normal=raid_normal(map_difficulty_id=29, access_id=20, min_level=60)"
SOURCE = '''
from lib.dsl.dungeon import creature, dungeon, raid_heroic, raid_normal

CREATURES = (
    creature(14517, "High Priestess Jeklik", "boss", spawns=1),
    creature(14834, "Hakkar", "boss", spawns=1),
    creature(15083, "Hazza'rah", "boss"),
    creature(11350, "Gurubashi Axe Thrower", "trash", spawns=2),
)

zg = dungeon(
    309, "Zul'Gurub", creatures=CREATURES, EXTRA
    heroic=raid_heroic(map_difficulty_id=1011, access_id=133, min_level=60, encounter_ids=(1125, 1126), ARGS),
)
'''
DEFAULT_EXTRA = 'extra=(creature(15082, "Gri\'lek", "boss"), creature(301400, "Kit Add", "trash")),'


def _source(args: str = NORMAL, extra: str = DEFAULT_EXTRA) -> str:
    return SOURCE.replace("ARGS", args).replace("EXTRA", extra)


def _stock_encounters() -> dict:
    return {
        785: {"ID": 785, "MapID": 309, "Difficulty": 0, "OrderIndex": -1000, "Bit": 1,
              "Name_Lang_enUS": "High Priestess Jeklik"},
        793: {"ID": 793, "MapID": 309, "Difficulty": 0, "OrderIndex": 9000, "Bit": 9, "Name_Lang_enUS": "Hakkar"},
    }


def _spawns() -> dict:
    rows = [(1, 14517, 1), (2, 14834, 1), (3, 11350, 1), (4, 11350, 5)]
    return {"creature": {g: {"guid": g, "id": e, "map": 309, "spawnMask": m} for g, e, m in rows},
            "gameobject": {100: {"guid": 100, "id": 180497, "map": 309, "spawnMask": 1}}}


def _live(**kw) -> dungeon_heroic.LiveWorld:
    kw.setdefault("creature_templates", {e: dict(r) for e, r in TEMPLATES.items()})
    kw.setdefault("spawns", _spawns())
    kw.setdefault("stock_encounters", _stock_encounters())
    kw.setdefault("instance_encounters", {
        785: {"entry": 785, "creditType": 0, "creditEntry": 14517, "lastEncounterDungeon": 0, "comment": "Jeklik"},
        793: {"entry": 793, "creditType": 0, "creditEntry": 14834, "lastEncounterDungeon": 42, "comment": "Hakkar"},
    })
    kw.setdefault("class_level_stats", dict(STATS))
    kw.setdefault("spell_difficulty", {})
    kw.setdefault("side_rows", SIDE_ROWS)
    return dungeon_heroic.LiveWorld(**kw)


def _expand(source: str | None = None, lock: str = "", live=None):
    dsl = load_dsl(source or _source(), ids_cfg=IDS_CFG)
    dsl = {k: list(v) if isinstance(v, list) else v for k, v in dsl.items()}
    live = live or _live()
    out = dungeon_heroic.expand(dsl, lambda: live, ids_cfg=IDS_CFG, lock=lock)
    return dsl, out


def _rows(dsl) -> dict[int, dict]:
    return {int(r["entry"]): r for r in dsl["creature_templates"] if r.get(dungeon_heroic.DERIVED)}


class DeclarationTest(unittest.TestCase):
    def setUp(self):
        self.dsl = load_dsl(_source(), ids_cfg=IDS_CFG)
        self.spec = self.dsl["dungeons"][0]["heroic"]

    def test_the_defaults_are_a_weekly_40_player_difficulty_2(self):
        self.assertEqual(
            {k: self.spec[k] for k in ("difficulty", "max_players", "reset_seconds", "difficulty_string", "tier",
                                       "trash_templates", "message")},
            {"difficulty": 2, "max_players": 40, "reset_seconds": 604_800,
             "difficulty_string": "RAID_DIFFICULTY_10PLAYER_HEROIC", "tier": "raid", "trash_templates": False,
             "message": "You must be level 60 and in a raid group to enter."},
        )
        self.assertEqual(self.spec["normal"]["difficulty_string"], "RAID_DIFFICULTY_40PLAYER")
        self.assertEqual((self.spec["normal"]["max_players"], self.spec["normal"]["reset_seconds"]), (40, 604_800))

    def test_the_map_difficulty_rows(self):
        rows = {r["ID"]: r for r in self.dsl["map_difficulties"]}
        self.assertEqual(sorted(rows), [29, 1011])
        for row_id, difficulty, string in ((1011, 2, "RAID_DIFFICULTY_10PLAYER_HEROIC"),
                                           (29, 0, "RAID_DIFFICULTY_40PLAYER")):
            row = rows[row_id]
            self.assertEqual((row["MapID"], row["Difficulty"], row["MaxPlayers"], row["RaidDuration"],
                              row["Difficultystring"], row["Message_Lang_Mask"]),
                             (309, difficulty, 40, 604_800, string, dungeon_dsl.HEROIC_MESSAGE_MASK))
            self.assertEqual(row["Message_Lang_enUS"], "You must be level 60 and in a raid group to enter.")
        client = dungeon_checks.map_difficulty_client_rows(self.dsl["map_difficulties"])
        self.assertEqual(sorted(client), [29, 1011])

    def test_an_empty_normal_message_gets_the_no_message_mask(self):
        spec = dungeon_dsl.RaidNormalSpec(map_difficulty_id=29, access_id=20, min_level=60, message="")
        self.assertEqual(dungeon_dsl.map_difficulty_row(309, spec)["Message_Lang_Mask"], 0xFF01FC)

    def test_the_access_rows(self):
        rows = {r["id"]: r for r in self.dsl["dungeon_access"]}
        self.assertEqual(rows[133], {"id": 133, "map_id": 309, "difficulty": 2, "min_level": 60, "max_level": 0,
                                     "min_avg_item_level": 0, "comment": "Zul'Gurub - Heroic"})
        self.assertEqual(rows[20], {"id": 20, "map_id": 309, "difficulty": 0, "min_level": 60, "max_level": 0,
                                    "min_avg_item_level": 0, "comment": "Zul'Gurub - Normal"})

    def test_no_normal_edit(self):
        dsl = load_dsl(_source(args="spawn_mask=True"), ids_cfg=IDS_CFG)
        self.assertEqual([r["ID"] for r in dsl["map_difficulties"]], [1011])
        self.assertEqual([r["id"] for r in dsl["dungeon_access"]], [133])

    def test_a_5_man_heroic_is_unchanged(self):
        spec = dungeon_dsl.heroic(map_difficulty_id=1000, access_id=122, min_level=60)
        self.assertEqual((spec.difficulty, spec.difficulty_string, spec.trash_templates, spec.normal),
                         (1, "DUNGEON_DIFFICULTY_5PLAYER_HEROIC", True, None))
        row = dungeon_dsl.map_difficulty_row(36, spec)
        self.assertEqual((row["Difficulty"], row["MaxPlayers"], row["RaidDuration"]), (1, 5, 86400))

    def test_bad_values_raise(self):
        normal = dungeon_dsl.raid_normal(map_difficulty_id=29, access_id=20, min_level=60)
        base = dict(map_difficulty_id=1011, access_id=133, min_level=60)
        for kw, pattern in (
            (dict(normal="x"), "normal must come from raid_normal"),
            (dict(trash_templates=1), "trash_templates must be True or False"),
            (dict(difficulty_string="10 Player"), "difficulty_string"),
            (dict(normal=dungeon_dsl.raid_normal(map_difficulty_id=1011, access_id=20, min_level=60)),
             "share MapDifficulty id"),
            (dict(normal=dungeon_dsl.raid_normal(map_difficulty_id=29, access_id=133, min_level=60)),
             "share dungeon_access_template id"),
            (dict(max_players=41, normal=normal), "max_players"),
            (dict(reset_seconds=0), "reset_seconds"),
        ):
            with self.subTest(kw=kw), self.assertRaisesRegex(ValueError, pattern):
                dungeon_dsl.raid_heroic(**{**base, **kw})
        for kw, pattern in (
            (dict(map_difficulty_id=0), "map_difficulty_id must be a positive int"),
            (dict(access_id="20"), "access_id must be a positive int"),
            (dict(difficulty_string="RAID_DIFFICULTY_10PLAYER_HEROIC"), "difficulty_string must be one of"),
            (dict(min_level=0), "min_level"),
            (dict(access_comment=" "), "access_comment"),
            (dict(message=""), "message"),
        ):
            with self.subTest(kw=kw), self.assertRaisesRegex(ValueError, pattern):
                dungeon_dsl.raid_normal(**{**dict(map_difficulty_id=29, access_id=20, min_level=60), **kw})

    def test_the_heroic_ids_stay_in_their_blocks(self):
        with self.assertRaisesRegex(ValueError, "mapdifficulty reserved block"):
            load_dsl(_source().replace("map_difficulty_id=1011", "map_difficulty_id=30"), ids_cfg=IDS_CFG)


class ChecksTest(unittest.TestCase):
    STOCK = {29: {"ID": 29, "MapID": 309, "Difficulty": 0}, 26: {"ID": 26, "MapID": 249, "Difficulty": 0}}
    ACCESS = [{"id": 20, "map_id": 309, "difficulty": 0}, {"id": 21, "map_id": 249, "difficulty": 0}]

    def _check(self, md, access):
        return dungeon_checks.check_dungeons(md, access, self.STOCK, [], self.ACCESS)

    def test_the_normal_edit_under_the_stock_ids_passes(self):
        dsl = load_dsl(_source(), ids_cfg=IDS_CFG)
        self.assertEqual(self._check(dsl["map_difficulties"], dsl["dungeon_access"]), [])

    def test_a_stock_id_of_another_map_is_an_error(self):
        dsl = load_dsl(_source(args="normal=raid_normal(map_difficulty_id=26, access_id=21, min_level=60)"),
                       ids_cfg=IDS_CFG)
        errors = self._check(dsl["map_difficulties"], dsl["dungeon_access"])
        self.assertTrue(any("26 is the stock MapDifficulty row of map 249" in e for e in errors), errors)
        self.assertTrue(any("already has row 29" in e for e in errors), errors)
        self.assertTrue(any("live row 21 is map 249 difficulty 0" in e for e in errors), errors)

    def test_a_live_overlay_row_of_another_pair_under_the_id_is_an_error(self):
        dsl = load_dsl(_source(), ids_cfg=IDS_CFG)
        live = [{"ID": 1011, "MapID": 36, "Difficulty": 1}]
        errors = dungeon_checks.check_dungeons(dsl["map_difficulties"], dsl["dungeon_access"], self.STOCK, live,
                                               self.ACCESS)
        self.assertTrue(any("live mapdifficulty_dbc row 1011 is map 36 difficulty 1" in e for e in errors), errors)

    def test_the_summary_names_the_raid_heroic_and_the_normal_edit(self):
        dsl = load_dsl(_source(), ids_cfg=IDS_CFG)
        notes = dungeon_checks.summary_notes(dsl["dungeons"])
        self.assertTrue(any("raid heroic (difficulty 2) - MapDifficulty 1011" in n for n in notes), notes)
        self.assertTrue(any("normal edited - stock MapDifficulty 29 (reset 604800 s, 40 players" in n
                            for n in notes), notes)


class ExpansionTest(unittest.TestCase):
    def setUp(self):
        self.dsl, self.out = _expand()
        self.rows = _rows(self.dsl)

    def test_clean_bar_the_unbound_note(self):
        self.assertEqual(self.out.errors, [])
        self.assertEqual(self.out.warnings, [])

    def test_encounter_copies_are_difficulty_2(self):
        rows = [r for r in self.dsl["dungeon_encounters"] if r.get(dungeon_heroic.DERIVED)]
        self.assertEqual([(r["ID"], r["Difficulty"], r["Bit"], r["OrderIndex"]) for r in rows],
                         [(1125, 2, 1, -1000), (1126, 2, 9, 9000)])
        credits = {r["entry"]: r for r in self.dsl["instance_encounters"] if r.get(dungeon_heroic.DERIVED)}
        self.assertEqual(
            {e: (r["creditType"], r["creditEntry"], r["lastEncounterDungeon"]) for e, r in credits.items()},
            {1125: (0, 14517, 0), 1126: (0, 14834, 0)},
        )
        self.assertEqual(credits[1126]["_normal_lfg"], 42)

    def test_the_map_already_holding_difficulty_2_rows_is_an_error(self):
        stock = _stock_encounters()
        stock[999] = {"ID": 999, "MapID": 309, "Difficulty": 2, "OrderIndex": 0, "Bit": 0}
        _dsl, out = _expand(live=_live(stock_encounters=stock))
        self.assertTrue(any("already has heroic encounter rows [999] (difficulty 2" in e for e in out.errors),
                        out.errors)

    def test_spawn_masks_take_bit_4(self):
        blocks = "\n".join(self.out.spawn_blocks)
        self.assertIn("SET `spawnMask` = `spawnMask` | 4 WHERE", blocks)
        self.assertNotIn("| 2 WHERE", blocks)
        creature = next(b for b in self.out.spawn_blocks if "UPDATE `creature`" in b)
        self.assertIn("1, 2, 3\n", creature)  # guid 4 already has bit 4 (mask 5)
        self.assertNotIn("1, 2, 3, 4", creature)
        self.assertTrue(any("UPDATE `gameobject`" in b for b in self.out.spawn_blocks))

    def test_bosses_and_extra_adds_get_templates_trash_does_not(self):
        entry = self.dsl["dungeons"][0]
        self.assertEqual(sorted(entry["heroic_entries"]), [14517, 14834, 15082, 15083, 301400])
        self.assertNotIn(11350, entry["heroic_entries"])
        self.assertTrue(any("trash (raid heroic: its normal template)" in n for n in self.out.notes), self.out.notes)

    def test_trash_templates_true_gives_trash_a_row(self):
        dsl, out = _expand(_source(args=NORMAL + ", trash_templates=True"))
        self.assertIn(11350, dsl["dungeons"][0]["heroic_entries"])

    def test_the_raid_tier_keeps_level_exp_and_modifiers(self):
        for normal, heroic_entry in self.dsl["dungeons"][0]["heroic_entries"].items():
            with self.subTest(normal=normal):
                row, base = self.rows[heroic_entry], TEMPLATES[normal]
                for column in ("minlevel", "maxlevel", "exp", "HealthModifier", "DamageModifier", "ArmorModifier",
                               "ManaModifier", "lootid", "unit_class", "faction"):
                    self.assertEqual(row[column], base[column], column)
                self.assertEqual((row["ScriptName"], row["AIName"]), ("", ""))
                self.assertEqual([row[c] for c in dungeon_heroic.DIFFICULTY_ENTRY_COLUMNS], [0, 0, 0])

    def test_instance_bind_on_every_boss_copy_and_not_on_the_add(self):
        heroic = self.dsl["dungeons"][0]["heroic_entries"]
        for boss in (14517, 14834, 15082, 15083):
            with self.subTest(boss=boss):
                self.assertTrue(self.rows[heroic[boss]]["flags_extra"] & HT.INSTANCE_BIND)
                self.assertEqual(self.rows[heroic[boss]]["flags_extra"], TEMPLATES[boss]["flags_extra"])
        self.assertFalse(self.rows[heroic[301400]]["flags_extra"] & HT.INSTANCE_BIND)

    def test_a_boss_without_the_bind_on_its_normal_row_warns_and_its_copy_gets_it(self):
        extra = 'extra=(creature(301401, "Unbound Boss", "boss"),),'
        dsl, out = _expand(_source(extra=extra))
        self.assertTrue(any("boss role without INSTANCE_BIND" in w and "301401" in w for w in out.warnings),
                        out.warnings)
        heroic = dsl["dungeons"][0]["heroic_entries"][301401]
        self.assertEqual(_rows(dsl)[heroic]["flags_extra"], HT.INSTANCE_BIND)

    def test_an_override_health_is_solved_at_the_normal_level(self):
        dsl, out = _expand(_source(args=NORMAL + ", overrides={14834: dict(health=1_055_000)}"))
        self.assertEqual(out.errors, [])
        row = _rows(dsl)[dsl["dungeons"][0]["heroic_entries"][14834]]
        self.assertEqual((row["minlevel"], row["maxlevel"], row["DamageModifier"]), (63, 63, 20))
        self.assertEqual(math.ceil(2665 * HT.f32(row["HealthModifier"])), 1_055_000)

    def test_an_override_tier_row_on_the_raid_tier_is_an_error(self):
        _dsl, out = _expand(_source(args=NORMAL + ", overrides={14834: dict(tier='boss')}"))
        self.assertTrue(any("keeps the normal row's numbers and has no rows" in e for e in out.errors), out.errors)

    def test_difficulty_entry_2_on_the_normal_rows_never_1(self):
        edits = {int(r["entry"]): r for r in self.dsl["creature_template_edits"] if r.get(dungeon_heroic.DERIVED)}
        heroic = self.dsl["dungeons"][0]["heroic_entries"]
        self.assertEqual(sorted(edits), sorted(heroic))
        for normal, row in edits.items():
            self.assertEqual(row["_update_columns"], ("difficulty_entry_2",))
            self.assertEqual(row["difficulty_entry_2"], heroic[normal])
            self.assertNotIn("difficulty_entry_1", row)

    def test_a_declared_edit_gets_the_column_joined_and_a_second_expand_takes_it_out(self):
        dsl = load_dsl(_source(), ids_cfg=IDS_CFG)
        dsl = {k: list(v) if isinstance(v, list) else v for k, v in dsl.items()}
        dsl["creature_template_edits"] = [{"entry": 14517, "id": 14517, "_update_columns": ("speed_run",),
                                           "speed_run": 2}]
        live = _live()
        dungeon_heroic.expand(dsl, lambda: live, ids_cfg=IDS_CFG, lock="")
        edit = next(r for r in dsl["creature_template_edits"] if r["entry"] == 14517)
        self.assertEqual(edit["_update_columns"], ("speed_run", "difficulty_entry_2"))
        dungeon_heroic._clear_derived(dsl)
        edit = next(r for r in dsl["creature_template_edits"] if r["entry"] == 14517)
        self.assertEqual(edit["_update_columns"], ("speed_run",))
        self.assertNotIn("difficulty_entry_2", edit)

    def test_a_live_difficulty_entry_2_elsewhere_is_an_error(self):
        templates = {e: dict(r) for e, r in TEMPLATES.items()}
        templates[14517]["difficulty_entry_2"] = 300001
        _dsl, out = _expand(live=_live(creature_templates=templates))
        self.assertTrue(any("already has difficulty_entry_2 = 300001" in e for e in out.errors), out.errors)

    def test_the_lock_lines(self):
        self.assertEqual(self.out.lock_appended, [
            "14517 310000 309 High Priestess Jeklik", "14834 310001 309 Hakkar", "15082 310002 309 Gri'lek",
            "15083 310003 309 Hazza'rah", "301400 310004 309 Kit Add",
        ])

    def test_the_retired_revert_names_difficulty_entry_2(self):
        lock = "14517 310000 309 High Priestess Jeklik\n301400 310004 309 Kit Add\n"
        templates = {e: dict(r) for e, r in TEMPLATES.items()}
        templates[301400]["difficulty_entry_2"] = 310004
        extra = 'extra=(creature(15082, "Gri\'lek", "boss"),), retired=(301400,),'
        _dsl, out = _expand(_source(extra=extra), lock=lock, live=_live(creature_templates=templates))
        self.assertEqual(out.errors, [])
        self.assertIn("UPDATE `creature_template` SET `difficulty_entry_2` = 0 WHERE `entry` = 301400 AND "
                      "`difficulty_entry_2` = 310004;", "\n".join(out.retire_blocks))

    def test_smart_widening_uses_flag_8(self):
        smart = [{"entryorguid": 11350, "source_type": 0, "id": 0, "link": 0, "event_flags": 0x02,
                  "action_type": 11, "action_param1": 0}]
        _dsl, out = _expand(live=_live(smart_scripts=smart))
        self.assertIn("`event_flags` = `event_flags` | 8 WHERE", "\n".join(out.smart_blocks))
        self.assertIn("SMART_EVENT_FLAG_DIFFICULTY_2", "\n".join(out.smart_blocks))
        # a script with its own difficulty 2 row is left alone
        smart.append(dict(smart[0], id=1, event_flags=0x08))
        _dsl, out = _expand(live=_live(smart_scripts=smart))
        self.assertEqual(out.smart_blocks, [])

    def test_spell_difficulty_reads_slot_3_then_falls_back_to_slot_1(self):
        rows = {1: {"DifficultySpellID_1": 100, "DifficultySpellID_2": 101, "DifficultySpellID_3": 102,
                    "DifficultySpellID_4": 103},
                2: {"DifficultySpellID_1": 200, "DifficultySpellID_2": 201, "DifficultySpellID_3": 0,
                    "DifficultySpellID_4": 0}}
        self.assertEqual(HT.heroic_swaps({100, 200}, rows, 2), {100: 102})
        self.assertEqual(HT.heroic_swaps({100, 200}, rows), {100: 101, 200: 201})


class FiveManUnchangedTest(unittest.TestCase):
    def test_the_helpers(self):
        self.assertEqual([dungeon_heroic.spawn_bit(d) for d in (1, 2)], [2, 4])
        self.assertEqual([dungeon_heroic.entry_column(d) for d in (1, 2)], ["difficulty_entry_1", "difficulty_entry_2"])
        self.assertEqual([HT.smart_difficulty_flag(d) for d in (1, 2)], [0x04, 0x08])
        self.assertEqual(dungeon_heroic.difficulty_of({"encounter_ids": ()}), 1)
        self.assertEqual(HT.TIERS["raid"].level, HT.KEEP_LEVEL)


if __name__ == "__main__":
    unittest.main()
