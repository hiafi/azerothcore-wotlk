"""
source/ids.yaml's tool-wide client-patch blocks and per-class reservations (shaman-rework T1, step 1).

Checks, from the file itself and from the class sources:
  - every block is a {start, end} pair, and blocks that feed the same table do not overlap;
  - every per-class reservation sits inside the block of the same name, and no two classes' reservations overlap;
  - every custom id a class declares (spell, talent, SkillLineAbility, spell_group, tooltip variable, creature)
    that falls inside a tool-wide block is inside that class's reservation. Shaman and Death Knight reserve slices
    (the shaman spike's 202760-202779, 300298/300299 and 1270, the Death Knight P0 spike's 203680-203699, 1285,
    30779 and 300349, and the Rogue P0 spike's 204370-204399, 1295, 30838/30839 and 300368/300369 are inside theirs;
    the Warrior's September Protection ids 200028-200066 (all but the mage's two) and talents 60003-60006 are the one
    grandfathered exception, pinned exactly in `WARRIOR_LEGACY`);
  - a non-class owner reserves under its project name (`healsim`: spells 202900-202909, declared from source/npcs;
    `bossmechanics`: spells 205000-205099, creatures 300400-300419 and the marker displays 91000-93999), so the
    overlap test keeps every class out of its ids.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_id_blocks.py
"""

from __future__ import annotations

import sys
import tempfile
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOL_ROOT))

from lib import dbcfmt, source, spell_tables, state  # noqa: E402
from lib.dsl import registry  # noqa: E402

IDS = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
RESERVATIONS = IDS.get("reservations") or {}
BLOCKS = {name: cfg for name, cfg in IDS.items() if name != "reservations"}

# Blocks that hold ids of one underlying table. Everything else in the file is a table of its own.
SAME_TABLE_BLOCKS = {
    "creature_template": ("creature", "npc_tools", "creature_heroic"),
    "talent_dbc": ("talent",),
    "talenttab_dbc": ("talenttab",),
}

# Ids the display tables already use, from the shaman T0a report s1 (2026-10-18): build_patch_f.py writes its rows from
# a dict, not named constants, so they cannot be scanned like the rest.
USED_DISPLAY_IDS = {
    "creaturedisplayinfo": (90001, 90330),
    "creaturemodeldata": (90001, 90330),
    "gameobjectdisplayinfo": (90001, 90001),
}
# name prefix of a module-level int constant -> the ids.yaml block it mints from. SOUND_* in the druid / priest
# scripts also names stock sound ids (3087, ...), so only values in the custom 90000s count.
CONSTANT_BLOCKS = {"ICON": "spellicon", "SOUND": "soundentries", "EFFECT": "spellvisual", "KIT": "spellvisual",
                   "SV": "spellvisual", "GODI": "gameobjectdisplayinfo", "CDI": "creaturedisplayinfo"}


def scanned_used_ids(scripts: list[Path] | None = None) -> dict[str, list[tuple[int, str]]]:
    """Every custom (90000-94999) id the patch scripts name as a module-level constant, by block: the scan keeps the
    test from going stale when a script mints a new id (a hard-coded maximum would not notice). A constant that
    names a stock id (`EFFECT_POISON_BOMB_VIAL_STOCK = 5597` in patch_rogue_vfx_models.py, `SOUND_*` 3087 in the druid
    script) is below 90000 and is skipped, whatever its prefix. `scripts` replaces the real list (tests plant files)."""
    import ast

    found: dict[str, list[tuple[int, str]]] = {}
    if scripts is None:
        scripts = [TOOL_ROOT / "build_patch_i.py", *sorted(TOOL_ROOT.glob("patch_*_vfx_models.py"))]
    for path in scripts:
        for node in ast.parse(path.read_text(encoding="utf-8")).body:
            if not (isinstance(node, ast.Assign) and len(node.targets) == 1 and isinstance(node.targets[0], ast.Name)):
                continue
            name, value = node.targets[0].id, node.value
            block = CONSTANT_BLOCKS.get(name.split("_")[0])
            is_int = isinstance(value, ast.Constant) and isinstance(value.value, int)
            if block and is_int and 90000 <= value.value < 95000:
                found.setdefault(block, []).append((value.value, f"{path.name}:{name}"))
    return found


ROGUE_VFX_SCRIPT = "patch_rogue_vfx_models.py"
WARRIOR_VFX_SCRIPT = "patch_warrior_vfx_models.py"  # S1 echo visual 90300 first; stage V adds the rest
DEADMINES_VFX_SCRIPT = "patch_deadmines_vfx_models.py"  # Deadmines Pilot WP-V: slag, puddle, wood chips, ball, mast
# The one shared icon script: every class's Ascension SpellIcon rows are minted here (the rogue's 90370-90374 too), so a
# spellicon constant of this script may sit in the rogue slice.
ICON_SCRIPT = "build_patch_i.py"


def class_slice_problems(class_name: str, script_name: str, scanned: dict[str, list[tuple[int, str]]]) -> list[str]:
    """Scanned constants that break `class_name`'s ownership rule: a constant is inside one of the class's slices
    (`RESERVATIONS[class_name]`, e.g. the rogue's spellvisual 90250-90299, soundentries 90121-90140, spellicon
    90370-90419) if and only if the class's own VFX script (`script_name`) names it; a spellicon constant may also come
    from the shared icon script, build_patch_i.py, which mints every class's SpellIcon rows."""
    owned = RESERVATIONS[class_name]
    problems = []
    for block, found in scanned.items():
        for value, where in found:
            in_slice = block in owned and owned[block]["start"] <= value <= owned[block]["end"]
            from_script = where.startswith(script_name)
            if in_slice:
                allowed = from_script or (block == "spellicon" and where.startswith(ICON_SCRIPT))
            else:
                allowed = not from_script
            if not allowed:
                problems.append(f"{where} = {value} ({block})")
    return problems


def deadmines_slice_problems(scanned: dict[str, list[tuple[int, str]]]) -> list[str]:
    return class_slice_problems("deadmines", DEADMINES_VFX_SCRIPT, scanned)


# The reworked dungeons after the Deadmines Pilot (WP-K0): each one's VFX script (none exists yet) is the only script
# that may name a constant in its spellvisual slice.
DUNGEON_VFX_SCRIPTS = {
    "shadowfang_keep": "patch_shadowfang_keep_vfx_models.py",
    "scholomance": "patch_scholomance_vfx_models.py",
    "stratholme": "patch_stratholme_vfx_models.py",
    "gnomeregan": "patch_gnomeregan_vfx_models.py",
    "uldaman": "patch_uldaman_vfx_models.py",
    "stormwind_stockade": "patch_stormwind_stockade_vfx_models.py",
    "dire_maul": "patch_dire_maul_vfx_models.py",
    "wailing_caverns": "patch_wailing_caverns_vfx_models.py",
    "razorfen_kraul": "patch_razorfen_kraul_vfx_models.py",
    "blackfathom_deeps": "patch_blackfathom_deeps_vfx_models.py",
}


def rogue_slice_problems(scanned: dict[str, list[tuple[int, str]]]) -> list[str]:
    return class_slice_problems("rogue", ROGUE_VFX_SCRIPT, scanned)


def _bounds(cfg: dict) -> dict:
    """A block's `{start, end}` without its `foreign` ids."""
    return {"start": cfg["start"], "end": cfg["end"]}


def _overlap(a: dict, b: dict) -> bool:
    return a["start"] <= b["end"] and b["start"] <= a["end"]


def _nested_slice(child: str, parent: str, table: str) -> bool:
    """`child` is a sub-block of `parent` in `table`: its name is `<parent>_...` and its range sits wholly inside the
    parent's (hunter-pet-families F0: `hunter_pet_commands` inside `hunter`). Sibling sub-blocks still may not overlap."""
    if not child.startswith(parent + "_"):
        return False
    c, p = RESERVATIONS[child][table], RESERVATIONS[parent][table]
    return p["start"] <= c["start"] and c["end"] <= p["end"]


class BlockShapeTest(unittest.TestCase):
    def test_every_block_is_an_ordered_start_end_pair(self):
        for name, cfg in BLOCKS.items():
            with self.subTest(block=name):
                # `foreign` (lib/source.py foreign_ids): the spell block's hole for mod-transmog's 200100, pinned in
                # lib/test_foreign_ids.py. No other block has one.
                # `more`: the item_spell_copy, loot_reference and item_minted blocks' further ranges (lib/source.py
                # block_ranges), each an ordered pair above the one before it.
                extra = {"spell": {"foreign"}, "item_spell_copy": {"more"}, "loot_reference": {"more"},
                         "item_minted": {"more"}}.get(name, set())
                self.assertEqual(set(cfg), {"start", "end"} | extra)
                self.assertIsInstance(cfg["start"], int)
                self.assertIsInstance(cfg["end"], int)
                self.assertLessEqual(cfg["start"], cfg["end"])
                if name in ("item_spell_copy", "loot_reference", "item_minted"):
                    last = cfg["end"]
                    for more in cfg["more"]:
                        self.assertEqual(set(more), {"start", "end"})
                        self.assertLessEqual(more["start"], more["end"])
                        self.assertGreater(more["start"], last)
                        last = more["end"]

    def test_the_client_patch_blocks_exist(self):
        for name in (
            "spellicon", "soundentries", "spellvisual", "creaturedisplayinfo", "creaturemodeldata",
            "gameobjectdisplayinfo", "summonproperties",
        ):
            self.assertIn(name, BLOCKS)

    def test_blocks_of_one_table_do_not_overlap(self):
        for table, names in SAME_TABLE_BLOCKS.items():
            for i, a in enumerate(names):
                for b in names[i + 1:]:
                    with self.subTest(table=table, blocks=(a, b)):
                        self.assertFalse(_overlap(BLOCKS[a], BLOCKS[b]), f"{a} overlaps {b}")

    def test_talent_tab_and_spell_blocks_are_unchanged(self):
        # The earlier blocks keep their numbers: a reader that hardcodes one must keep working.
        self.assertEqual(_bounds(BLOCKS["spell"]), {"start": 200000, "end": 399999})
        self.assertEqual(BLOCKS["creature"], {"start": 300000, "end": 309999})  # widened by Zul'Gurub (was 301399)
        self.assertEqual(BLOCKS["spell_group"], {"start": 1200, "end": 1399})  # widened by Rogue T1 (was 1299)
        self.assertEqual(BLOCKS["spellicon"], {"start": 90100, "end": 90499})  # widened by Rogue T1 (was 90399)

    def test_summonproperties_clears_the_stock_maximum(self):
        self.assertGreater(BLOCKS["summonproperties"]["start"], 2935)  # SummonProperties.dbc tops out at 2935

    def test_spellrunecost_clears_the_stock_maximum(self):
        # SpellRuneCost.dbc has 475 rows with a maximum id of 2513; spell_dbc.RuneCostID tops out at 2467 (T0 s1.1)
        self.assertEqual(BLOCKS["spellrunecost"], {"start": 2600, "end": 2629})
        self.assertGreater(BLOCKS["spellrunecost"]["start"], 2513)

    def test_dungeon_difficulty_e1_blocks(self):
        # MapDifficulty.dbc has 187 rows with a maximum id of 753; dungeon_access_template.id is a tinyint unsigned
        # whose base dump tops out at 121 (handoff s3.8)
        self.assertEqual(BLOCKS["mapdifficulty"], {"start": 1000, "end": 1099})
        self.assertEqual(BLOCKS["dungeon_access"], {"start": 122, "end": 199})
        self.assertLessEqual(BLOCKS["dungeon_access"]["end"], 255)
        path = state.BASE_DBC_DIR / dbcfmt.MAPDIFFICULTY.dbc_filename
        if path.is_file():
            self.assertLess(max(state.load_stock_rows(dbcfmt.MAPDIFFICULTY)), BLOCKS["mapdifficulty"]["start"])
        stock = spell_tables.load_base_table_rows("dungeon_access_template", ("id",))
        self.assertEqual(max(int(r["id"]) for r in stock), BLOCKS["dungeon_access"]["start"] - 1)

    def test_dungeon_difficulty_e2_encounter_block(self):
        # DungeonEncounter.dbc has 612 rows with a maximum id of 894 and the live overlay is empty (handoff s3.8); the
        # 19 vanilla dungeon maps hold 167 normal encounters
        self.assertEqual(BLOCKS["dungeonencounter"], {"start": 1000, "end": 1299})  # Sunken Temple WP-0 widened it
        path = state.BASE_DBC_DIR / dbcfmt.DUNGEONENCOUNTER.dbc_filename
        if path.is_file():
            self.assertLess(max(state.load_stock_rows(dbcfmt.DUNGEONENCOUNTER)), BLOCKS["dungeonencounter"]["start"])

    def test_dungeon_difficulty_e2_heroic_creature_block(self):
        # creature_template had nothing in 310000-399999 (handoff s3.8); the heroic templates of the 19 vanilla
        # dungeons need about 820 ids. The lock file's ids all sit inside the block.
        self.assertEqual(BLOCKS["creature_heroic"], {"start": 310000, "end": 311999})
        live = spell_tables.load_base_table_rows("creature_template", ("entry",))
        self.assertFalse([r for r in live if 310000 <= int(r["entry"]) <= 399999])
        lock = TOOL_ROOT / "source" / "world" / "heroic_ids.lock"
        if lock.is_file():
            from lib import heroic_templates  # noqa: PLC0415

            parsed = heroic_templates.parse_lock(lock.read_text(), BLOCKS["creature_heroic"])
            self.assertTrue(all(310000 <= h <= 311999 for h in parsed.pairs.values()))

    def test_death_knight_t1_widened_the_sound_and_visual_blocks(self):
        # shaman's slices filled the old ends (90100 / 90199); the widened ends hold Death Knight's slices. The visual
        # block was widened again by Warrior T1 (see test_warrior_t1_...): from DK T1 on it reaches at least 90299
        self.assertEqual(BLOCKS["soundentries"], {"start": 90001, "end": 90199})
        self.assertEqual(BLOCKS["spellvisual"]["start"], 90001)
        self.assertGreaterEqual(BLOCKS["spellvisual"]["end"], 90299)

    def test_rogue_t1_widened_spell_group_and_spellicon_and_left_the_rest(self):
        # spell_group 1299 -> 1399 (1296-1299 would have been all that was left), spellicon 90399 -> 90499 (the rogue
        # slice ends at 90419); the rogue reserves no spellcategory (Warrior T1 widened that block, see below), and
        # the two display-table blocks it skips stay as they were
        self.assertEqual(BLOCKS["spell_group"]["end"], 1399)
        self.assertEqual(BLOCKS["spellicon"]["end"], 90499)
        self.assertEqual(BLOCKS["gameobjectdisplayinfo"], {"start": 90001, "end": 90099})
        self.assertEqual(BLOCKS["summonproperties"], {"start": 3000, "end": 3099})

    def test_warrior_t1_widened_the_visual_and_category_blocks(self):
        # spellvisual 90299 -> 90399 (the rogue slice filled 90250-90299, the warrior takes 90300-90339) and
        # spellcategory 1309 -> 1319 (the Death Knight slice ends at 1309, the warrior takes 1313-1319); every other
        # block stays where the earlier classes left it (the dungeon kit WP-K0 widened spellvisual again, see
        # DungeonKitIdsTest: from Warrior T1 on it reaches at least 90399)
        self.assertEqual(BLOCKS["spellvisual"]["start"], 90001)
        self.assertGreaterEqual(BLOCKS["spellvisual"]["end"], 90399)
        self.assertEqual(BLOCKS["spellcategory"], {"start": 1300, "end": 1319})
        self.assertEqual(BLOCKS["soundentries"], {"start": 90001, "end": 90199})
        self.assertEqual(BLOCKS["spellicon"], {"start": 90100, "end": 90499})
        self.assertEqual(BLOCKS["spell_group"], {"start": 1200, "end": 1399})
        # (the two display blocks were widened to 90699 by boss mechanics M1, then to 91999 by its colors fix and to
        # 93999 by its line-fill fix; Warrior T1 left them at 90499)
        self.assertEqual(BLOCKS["creaturedisplayinfo"], {"start": 90001, "end": 93999})
        self.assertEqual(BLOCKS["creaturemodeldata"], {"start": 90001, "end": 93999})
        self.assertEqual(BLOCKS["gameobjectdisplayinfo"], {"start": 90001, "end": 90099})
        self.assertEqual(BLOCKS["summonproperties"], {"start": 3000, "end": 3099})

    def test_boss_mechanics_m1_widened_the_display_blocks(self):
        # 90499 -> 90699: the rogue slice 90490-90499 ended the old block; bossmechanics took 90500-90699. The M1
        # colors fix widened them to 91999 (nine colors: 747 displays) and moved bossmechanics to 91000-91999; the
        # line-fill fix widened them to 93999 (the line ladders' own blocks 92000-92856 / 93000-93856).
        self.assertEqual(BLOCKS["creaturedisplayinfo"], {"start": 90001, "end": 93999})
        self.assertEqual(BLOCKS["creaturemodeldata"], {"start": 90001, "end": 93999})
        # no other block moved (spellvisual moved later, with the dungeon kit WP-K0: DungeonKitIdsTest)
        self.assertGreaterEqual(BLOCKS["spellvisual"]["end"], 90399)
        self.assertEqual(BLOCKS["spellicon"], {"start": 90100, "end": 90499})
        self.assertEqual(_bounds(BLOCKS["spell"]), {"start": 200000, "end": 399999})

    def test_game_event_bundle_block_fits_a_tinyint_above_stock(self):
        # progression-slim WP-D2: game_event.eventEntry is TINYINT UNSIGNED; stock/live events top out at 190.
        self.assertEqual(BLOCKS["game_event_bundle"], {"start": 200, "end": 255})

    def test_every_id_already_used_is_inside_its_block(self):
        for name, (low, high) in USED_DISPLAY_IDS.items():
            with self.subTest(block=name):
                self.assertGreaterEqual(low, BLOCKS[name]["start"])
                self.assertLessEqual(high, BLOCKS[name]["end"])

    def test_every_constant_the_patch_scripts_mint_is_inside_its_block(self):
        scanned = scanned_used_ids()
        self.assertEqual(set(scanned), {"spellicon", "soundentries", "spellvisual", "gameobjectdisplayinfo",
                                        "creaturedisplayinfo"})  # the scan found the scripts
        for block, found in scanned.items():
            for value, where in found:
                with self.subTest(block=block, constant=where):
                    self.assertTrue(BLOCKS[block]["start"] <= value <= BLOCKS[block]["end"], f"{where} = {value}")

    def test_the_scan_sees_a_known_extreme(self):
        scanned = scanned_used_ids()
        self.assertIn(90239, [v for v, _ in scanned["spellicon"]])
        self.assertIn(90091, [v for v, _ in scanned["spellvisual"]])

    def test_the_scan_skips_stock_id_constants_and_sees_the_rogue_vfx_ones(self):
        # patch_rogue_vfx_models.py names stock ids with the same prefixes (EFFECT_*_STOCK = 5597 / 4586 / 73,
        # KIT_READY_THROWN_STOCK = 171, SOUND_*_STOCK = 10720 ...): they are below 90000, so the scan skips them and
        # never reports a stock id as out of block.
        scanned = scanned_used_ids()
        seen = {where.split(":")[1]: value for found in scanned.values() for value, where in found
                if where.startswith("patch_rogue_vfx_models.py")}
        self.assertEqual(seen["EFFECT_KINGSBANE_CHEST"], 90250)
        self.assertEqual(seen["SV_DEATH_FROM_ABOVE_LANDING"], 90256)
        self.assertEqual(seen["SOUND_KINGSBANE_CAST"], 90121)
        self.assertFalse([name for name in seen if name.endswith("_STOCK")])
        every = [value for found in scanned.values() for value, _ in found]
        self.assertFalse([v for v in every if v < 90000])

    def test_the_rogue_vfx_constants_sit_inside_the_rogue_slices(self):
        # the tool-wide check above is satisfied by any id in 90001-90299; this one pins the rogue script to the
        # rogue reservation and keeps every other script's constants out of those slices
        scanned = scanned_used_ids()
        self.assertEqual(rogue_slice_problems(scanned), [])
        mine = sum(1 for found in scanned.values() for _, where in found if where.startswith(ROGUE_VFX_SCRIPT))
        self.assertGreaterEqual(mine, 20)  # not vacuous: the script's EFFECT / KIT / SV / SOUND constants were seen

    def test_the_scan_flags_a_rogue_script_constant_outside_the_rogue_slice(self):
        # plant real scripts and run the real scanner and the real check on them (90249 is the last Death Knight
        # visual id, one below the rogue slice; 90260 is inside it)
        with tempfile.TemporaryDirectory() as d:
            rogue_script = Path(d) / ROGUE_VFX_SCRIPT
            rogue_script.write_text("SV_X = 90249\nSV_OK = 90250\nSOUND_STOCK_ONE = 3087\nSOUND_Y = 90141\n")
            other = Path(d) / "patch_other_vfx_models.py"
            other.write_text("EFFECT_Z = 90260\nICON_FINE = 90369\n")
            scanned = scanned_used_ids([rogue_script, other])
        self.assertCountEqual(
            rogue_slice_problems(scanned),
            [f"{ROGUE_VFX_SCRIPT}:SV_X = 90249 (spellvisual)", f"{ROGUE_VFX_SCRIPT}:SOUND_Y = 90141 (soundentries)",
             "patch_other_vfx_models.py:EFFECT_Z = 90260 (spellvisual)"],
        )

    def test_the_real_scan_finds_only_the_warrior_script_in_the_warrior_slices(self):
        # patch_warrior_vfx_models.py (S1 playtest, the Thunder Clap Echo's SpellVisual 90300) is the only script that
        # may name a constant in 90141-90150 (soundentries) or 90300-90339 (spellvisual); stage V adds its rows to the
        # same script. The warrior's spellicon slice 90420-90449 is minted by the shared build_patch_i.py (playtest
        # 2026-10-30: Avatar 90420, Colossus Smash 90421)
        scanned = scanned_used_ids()
        warrior = RESERVATIONS["warrior"]
        inside = [f"{where} = {value} ({block})" for block, found in scanned.items() for value, where in found
                  if block in warrior and warrior[block]["start"] <= value <= warrior[block]["end"]]
        self.assertEqual(sorted(inside), sorted([
            f"{WARRIOR_VFX_SCRIPT}:SV_THUNDER_CLAP_ECHO = 90300 (spellvisual)",
            "build_patch_i.py:ICON_ID_WARRIOR_AVATAR = 90420 (spellicon)",
            "build_patch_i.py:ICON_ID_WARRIOR_COLOSSUS_SMASH = 90421 (spellicon)"]))
        self.assertEqual(class_slice_problems("warrior", WARRIOR_VFX_SCRIPT, scanned), [])
        # not vacuous: the real scan did run over the scripts and over the other classes' slices
        self.assertGreaterEqual(sum(len(found) for found in scanned.values()), 100)

    def test_the_real_scan_finds_only_the_deadmines_script_in_the_deadmines_slices(self):
        # patch_deadmines_vfx_models.py (Deadmines Pilot WP-V) is the only script that may name a constant in the
        # deadmines spellvisual 90340-90369, gameobjectdisplayinfo 90020-90029 or creaturedisplayinfo 90700-90719
        # slices, and it names nothing outside them
        scanned = scanned_used_ids()
        self.assertEqual(deadmines_slice_problems(scanned), [])
        mine = {where.split(":")[1]: value for found in scanned.values() for value, where in found
                if where.startswith(DEADMINES_VFX_SCRIPT)}
        self.assertEqual(mine["EFFECT_HOT_SHOT_SLAG"], 90340)
        self.assertEqual(mine["SV_SPLINTER_SPRAY"], 90344)
        self.assertEqual(mine["GODI_MAINMAST"], 90020)
        self.assertEqual(mine["CDI_IRON_SHOT"], 90700)
        self.assertFalse([name for name in mine if name.startswith("STOCK_")])
        self.assertGreaterEqual(len(mine), 14)  # not vacuous: every EFFECT / KIT / SV / GODI / CDI constant was seen

    def test_the_scan_flags_a_deadmines_constant_outside_its_slices(self):
        # planted scripts through the real scanner: 90339 is the warrior's last visual id, 90370 one past the
        # deadmines slice, 90500 is below the creature display slice (the markers' old, unreserved 90500-90699 range)
        with tempfile.TemporaryDirectory() as d:
            script = Path(d) / DEADMINES_VFX_SCRIPT
            script.write_text("SV_LOW = 90339\nSV_OK = 90340\nKIT_LAST = 90369\nKIT_HIGH = 90370\nGODI_OK = 90020\n"
                              "GODI_BAD = 90030\nCDI_OK = 90719\nCDI_BAD = 90500\nSTOCK_X = 7538\n")
            other = Path(d) / "patch_other_vfx_models.py"
            other.write_text("EFFECT_Z = 90345\nCDI_FINE = 90600\n")
            scanned = scanned_used_ids([script, other])
        self.assertCountEqual(
            deadmines_slice_problems(scanned),
            [f"{DEADMINES_VFX_SCRIPT}:SV_LOW = 90339 (spellvisual)",
             f"{DEADMINES_VFX_SCRIPT}:KIT_HIGH = 90370 (spellvisual)",
             f"{DEADMINES_VFX_SCRIPT}:GODI_BAD = 90030 (gameobjectdisplayinfo)",
             f"{DEADMINES_VFX_SCRIPT}:CDI_BAD = 90500 (creaturedisplayinfo)",
             "patch_other_vfx_models.py:EFFECT_Z = 90345 (spellvisual)"],
        )

    def test_the_warrior_script_may_only_name_constants_inside_the_warrior_slices(self):
        # planted scripts through the real scanner: 90299 (the rogue's last visual id) and 90340 (one past the warrior
        # slice) are out, 90300 / 90339 / 90141 / 90150 are in; build_patch_i.py may mint inside the spellicon slice
        with tempfile.TemporaryDirectory() as d:
            warrior_script = Path(d) / WARRIOR_VFX_SCRIPT
            warrior_script.write_text(
                "SV_LOW = 90299\nSV_FIRST = 90300\nEFFECT_LAST = 90339\nSV_HIGH = 90340\nSOUND_FIRST = 90141\n"
                "SOUND_LAST = 90150\nSOUND_STOCK_ONE = 3087\nSOUND_OUT = 90151\n")
            icon_script = Path(d) / ICON_SCRIPT
            icon_script.write_text("ICON_IN_WARRIOR_SLICE = 90420\nICON_PAST = 90450\n")
            other = Path(d) / "patch_other_vfx_models.py"
            other.write_text("EFFECT_Z = 90301\nKIT_FINE = 90250\n")
            scanned = scanned_used_ids([warrior_script, icon_script, other])
        self.assertCountEqual(
            class_slice_problems("warrior", WARRIOR_VFX_SCRIPT, scanned),
            [f"{WARRIOR_VFX_SCRIPT}:SV_LOW = 90299 (spellvisual)",
             f"{WARRIOR_VFX_SCRIPT}:SV_HIGH = 90340 (spellvisual)",
             f"{WARRIOR_VFX_SCRIPT}:SOUND_OUT = 90151 (soundentries)",
             "patch_other_vfx_models.py:EFFECT_Z = 90301 (spellvisual)"],
        )

    def test_the_scan_passes_a_clean_planted_rogue_script(self):
        with tempfile.TemporaryDirectory() as d:
            script = Path(d) / ROGUE_VFX_SCRIPT
            script.write_text("SV_A = 90250\nKIT_B = 90299\nSOUND_C = 90140\nICON_D = 90370\n")
            self.assertEqual(rogue_slice_problems(scanned_used_ids([script])), [])


class ReservationTest(unittest.TestCase):
    def test_a_reservation_exists_for_shaman_death_knight_rogue_warrior_the_healing_sim_and_boss_mechanics(self):
        for owner in ("shaman", "deathknight", "rogue", "warrior", "healsim", "bossmechanics"):
            self.assertIn(owner, RESERVATIONS)

    def test_reservations_sit_inside_their_block(self):
        for class_name, tables in RESERVATIONS.items():
            for table, cfg in tables.items():
                with self.subTest(cls=class_name, table=table):
                    self.assertIn(table, BLOCKS, f"{table} has no tool-wide block")
                    self.assertGreaterEqual(cfg["start"], BLOCKS[table]["start"])
                    self.assertLessEqual(cfg["end"], BLOCKS[table]["end"])
                    self.assertLessEqual(cfg["start"], cfg["end"])

    def test_no_two_classes_overlap_in_a_table(self):
        names = sorted(RESERVATIONS)
        for i, a in enumerate(names):
            for b in names[i + 1:]:
                for table in set(RESERVATIONS[a]) & set(RESERVATIONS[b]):
                    with self.subTest(table=table, classes=(a, b)):
                        if _nested_slice(a, b, table) or _nested_slice(b, a, table):
                            continue  # an owner's own sub-block (hunter_pet_* inside hunter)
                        self.assertFalse(_overlap(RESERVATIONS[a][table], RESERVATIONS[b][table]))

    def test_shaman_reservations_are_the_plan_section_4_rows(self):
        shaman = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["shaman"].items()}
        self.assertEqual(shaman["spell"], (202200, 202799))
        self.assertEqual(shaman["talent"], (60280, 60329))
        self.assertEqual(shaman["skilllineability"], (30640, 30719))
        self.assertEqual(shaman["spell_group"], (1251, 1270))
        self.assertEqual(shaman["spelldescriptionvariables"], (1190, 1229))
        self.assertEqual(shaman["creature"], (300260, 300299))
        self.assertEqual(shaman["spellicon"], (90270, 90309))
        self.assertEqual(shaman["soundentries"], (90081, 90100))
        self.assertEqual(shaman["spellvisual"], (90130, 90179))
        self.assertEqual(shaman["creaturedisplayinfo"], (90440, 90469))
        self.assertEqual(shaman["gameobjectdisplayinfo"], (90010, 90014))
        self.assertEqual(shaman["summonproperties"], (3000, 3009))

    def test_deathknight_reservations_are_the_plan_section_4_rows(self):
        dk = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["deathknight"].items()}
        self.assertEqual(dk["spell"], (203000, 203699))
        self.assertEqual(dk["talent"], (60330, 60389))
        self.assertEqual(dk["skilllineability"], (30720, 30779))
        self.assertEqual(dk["spell_group"], (1271, 1285))
        self.assertEqual(dk["spelldescriptionvariables"], (1230, 1299))
        self.assertEqual(dk["creature"], (300300, 300349))
        self.assertEqual(dk["spellicon"], (90310, 90369))
        self.assertEqual(dk["soundentries"], (90101, 90120))
        self.assertEqual(dk["spellvisual"], (90180, 90249))
        self.assertEqual(dk["creaturedisplayinfo"], (90470, 90489))
        self.assertEqual(dk["creaturemodeldata"], (90470, 90489))
        self.assertEqual(dk["gameobjectdisplayinfo"], (90015, 90019))
        self.assertEqual(dk["summonproperties"], (3010, 3024))
        self.assertEqual(dk["spellcategory"], (1307, 1309))
        self.assertEqual(dk["spellrunecost"], (2600, 2609))
        self.assertEqual(len(dk), 15)

    def test_rogue_reservations_are_the_plan_section_4_rows(self):
        rogue = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["rogue"].items()}
        self.assertEqual(rogue["spell"], (203700, 204399))
        self.assertEqual(rogue["talent"], (60390, 60449))
        self.assertEqual(rogue["skilllineability"], (30780, 30839))
        self.assertEqual(rogue["spell_group"], (1286, 1295))
        self.assertEqual(rogue["spelldescriptionvariables"], (1300, 1369))
        self.assertEqual(rogue["creature"], (300350, 300369))
        self.assertEqual(rogue["spellicon"], (90370, 90419))
        self.assertEqual(rogue["soundentries"], (90121, 90140))
        self.assertEqual(rogue["spellvisual"], (90250, 90299))
        self.assertEqual(rogue["creaturedisplayinfo"], (90490, 90499))
        self.assertEqual(rogue["creaturemodeldata"], (90490, 90499))
        self.assertEqual(len(rogue), 11)  # no gameobjectdisplayinfo, summonproperties or spellcategory (T0: not needed)

    def test_rogue_slices_follow_the_class_slices_they_were_cut_after(self):
        # each rogue slice starts right after (or clear of) the previous owner's, with no overlap in any table
        for table, rogue in RESERVATIONS["rogue"].items():
            for other in ("shaman", "deathknight", "healsim"):
                if table in RESERVATIONS[other]:
                    with self.subTest(table=table, other=other):
                        self.assertFalse(_overlap(rogue, RESERVATIONS[other][table]))
        self.assertEqual(RESERVATIONS["rogue"]["spell"]["start"], RESERVATIONS["deathknight"]["spell"]["end"] + 1)

    def test_warrior_reservations_are_the_plan_section_4_rows(self):
        warrior = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["warrior"].items()}
        self.assertEqual(warrior["spell"], (204400, 204899))
        self.assertEqual(warrior["talent"], (60450, 60489))
        self.assertEqual(warrior["skilllineability"], (30840, 30869))
        self.assertEqual(warrior["spell_group"], (1296, 1305))
        self.assertEqual(warrior["spelldescriptionvariables"], (1370, 1429))
        self.assertEqual(warrior["creature"], (300370, 300389))
        self.assertEqual(warrior["spellicon"], (90420, 90449))
        self.assertEqual(warrior["soundentries"], (90141, 90150))
        self.assertEqual(warrior["spellvisual"], (90300, 90339))
        self.assertEqual(warrior["spellcategory"], (1313, 1319))
        # no CreatureDisplayInfo / CreatureModelData, GameObjectDisplayInfo or SummonProperties: Skull Banner borrows
        # stock displays and SummonProperties 121 (PLAN s4)
        self.assertEqual(len(warrior), 10)

    def test_warrior_slices_follow_the_class_slices_they_were_cut_after(self):
        # no overlap with any earlier owner in any table; the four tables the earlier classes cut contiguously
        # (spell, talent, SkillLineAbility, spell_group) start right after the rogue's slice
        for table, warrior in RESERVATIONS["warrior"].items():
            for other in ("shaman", "deathknight", "rogue", "healsim"):
                if table in RESERVATIONS[other]:
                    with self.subTest(table=table, other=other):
                        self.assertFalse(_overlap(warrior, RESERVATIONS[other][table]))
        for table in ("spell", "talent", "skilllineability", "spell_group"):
            with self.subTest(table=table):
                self.assertEqual(RESERVATIONS["warrior"][table]["start"], RESERVATIONS["rogue"][table]["end"] + 1)

    def test_healsim_reserves_its_spells_and_nothing_else(self):
        healsim = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["healsim"].items()}
        self.assertEqual(healsim, {"spell": (202900, 202909)})

    def test_bossmechanics_reserves_its_slices(self):
        boss = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["bossmechanics"].items()}
        self.assertEqual(boss, {
            "spell": (205000, 205099), "creature": (300400, 300419),
            "creaturedisplayinfo": (91000, 93999), "creaturemodeldata": (91000, 93999),
        })

    def test_bossmechanics_overlaps_no_earlier_owner(self):
        for table, boss in RESERVATIONS["bossmechanics"].items():
            for other, tables in RESERVATIONS.items():
                if other != "bossmechanics" and table in tables:
                    with self.subTest(table=table, other=other):
                        self.assertFalse(_overlap(boss, tables[table]))
        # the display slice ends the block (it moved there from 90500-90699, which no owner reserves now), the spell
        # slice clear of the warrior's
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertEqual(RESERVATIONS["bossmechanics"][table]["end"], BLOCKS[table]["end"])
            for owner, tables in RESERVATIONS.items():
                if table in tables:
                    if owner == "molten_core":
                        # the Molten Core build's visuals slice (WP-0 2026-12-23, HANDOFF s3.3) reuses 90500-90519; the
                        # markers' cleanup only drops rows there that are theirs by name (patch_bossmechanics_markers)
                        self.assertEqual((tables[table]["start"], tables[table]["end"]), (90500, 90519), table)
                        continue
                    self.assertFalse(_overlap(tables[table], {"start": 90500, "end": 90699}), (owner, table))
        self.assertGreater(RESERVATIONS["bossmechanics"]["spell"]["start"], RESERVATIONS["warrior"]["spell"]["end"])

    def test_deadmines_reserves_its_slices(self):
        # the Deadmines Pilot (deadmines-pilot.HANDOFF.md s3.3): a new top-level gameobject block, and slices that
        # follow the earlier owners (the mage's spells end at 205199, the warrior's visuals at 90339, the DK's
        # gameobject displays at 90019); the creature displays skip the markers' old 90500-90699
        self.assertEqual(BLOCKS["gameobject"], {"start": 301000, "end": 301999})
        dm = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["deadmines"].items()}
        self.assertEqual(dm, {
            "spell": (205200, 205399), "creature": (300420, 300449), "gameobject": (301000, 301099),
            "spellvisual": (90340, 90369), "gameobjectdisplayinfo": (90020, 90029),
            "creaturedisplayinfo": (90700, 90719), "creaturemodeldata": (90700, 90719),
            "item": (70900, 70909),  # dungeon quests Q1: the two quest items (items.csv rows)
        })
        self.assertEqual(dm["spell"][0], RESERVATIONS["mage"]["spell"]["end"] + 1)
        self.assertEqual(dm["creature"][0], RESERVATIONS["bossmechanics"]["creature"]["end"] + 1)
        self.assertEqual(dm["spellvisual"][0], RESERVATIONS["warrior"]["spellvisual"]["end"] + 1)

    def test_death_knights_spell_slice_does_not_overlap_the_healing_sims(self):
        # the T0 collision: DK's first spell block was 202900-203599 and swallowed 202900-202909
        self.assertFalse(_overlap(RESERVATIONS["deathknight"]["spell"], RESERVATIONS["healsim"]["spell"]))
        self.assertFalse(_overlap(RESERVATIONS["shaman"]["spell"], RESERVATIONS["healsim"]["spell"]))

    def test_the_spellcategory_and_runecost_slices_fit_the_blocks_they_are_cut_from(self):
        self.assertTrue(
            BLOCKS["spellcategory"]["start"] <= RESERVATIONS["deathknight"]["spellcategory"]["start"]
            and RESERVATIONS["deathknight"]["spellcategory"]["end"] <= BLOCKS["spellcategory"]["end"]
        )
        self.assertLessEqual(RESERVATIONS["deathknight"]["spellrunecost"]["end"], BLOCKS["spellrunecost"]["end"])

    def test_a_deliberately_out_of_block_reservation_would_fail(self):
        # The check above is not vacuous: a reservation poking out of its block is detected by the same comparison.
        out = {"start": 399990, "end": 400010}
        self.assertFalse(
            BLOCKS["spell"]["start"] <= out["start"] and out["end"] <= BLOCKS["spell"]["end"],
        )


class WaveOneItemReservationsTest(unittest.TestCase):
    """Wave 1 dungeon items (2026-11-06): the hard mode item effect spell reservations, pinned exactly."""

    def test_wave_one_item_effect_reservations(self):
        for name, spells, creatures in (
            ("shadowfang_items", (205600, 205619), (300460, 300464)),
            ("scholomance_items", (205620, 205659), (300465, 300469)),
            ("stratholme_items", (205660, 205699), (300470, 300474)),
            ("haunted_set", (205700, 205899), (300480, 300499)),
        ):
            got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS[name].items()}
            self.assertEqual(got, {"spell": spells, "creature": creatures}, name)

    def test_wave_one_reservations_overlap_no_other_reservation(self):
        mine = ("shadowfang_items", "scholomance_items", "stratholme_items", "haunted_set")
        for name in mine:
            for table, cfg in RESERVATIONS[name].items():
                for owner, tables in RESERVATIONS.items():
                    if owner != name and table in tables:
                        self.assertFalse(_overlap(cfg, tables[table]), f"{name} {table} vs {owner}")

    def test_the_wave_one_npcs_sit_in_their_dungeons_creature_slice(self):
        # The Shadowfang Keep and Scholomance packages also hold the dungeon builds' own creatures (the
        # `shadowfang_keep` and `scholomance` reservations, shadowfang-keep-build WP-K, scholomance-build WP-KS): an
        # id may sit in either reservation there. The level 60 dungeon quests' NPCs (stage Q60-A) sit in the
        # `scholomance_quests` and `stratholme_quests` reservations.
        for directory, names in (("shadowfang_keep", ("shadowfang_items", "shadowfang_keep")),
                                 ("scholomance", ("scholomance_items", "scholomance", "scholomance_quests")),
                                 ("stratholme", ("stratholme_items", "stratholme", "stratholme_quests"))):
            ids = declared_ids(TOOL_ROOT / "source" / "npcs" / directory)
            self.assertTrue(ids.get("creature"), directory)
            outside = [value for value in sorted(set(ids["creature"]))
                       if all(out_of_reservation(name, {"creature": [value]}) for name in names)]
            self.assertEqual(outside, [], directory)


class BlackrockGearReservationsTest(unittest.TestCase):
    """Blackrock gear (2026-11-14): the Blackrock Spire / Blackrock Depths item effects and the Molten dungeon set,
    pinned exactly. Checked free 2026-11-14: no declaration, SQL file or live spell_dbc / creature_template row in
    206800-206999 or 300650-300699."""

    RESERVED = (
        ("blackrock_spire_items", (206800, 206829), (300650, 300654)),
        ("blackrock_depths_items", (206830, 206899), (300655, 300669)),
        ("molten_set", (206900, 206999), (300670, 300699)),
    )

    def test_blackrock_gear_reservations(self):
        for name, spells, creatures in self.RESERVED:
            got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS[name].items()}
            self.assertEqual(got, {"spell": spells, "creature": creatures}, name)

    def test_blackrock_gear_reservations_overlap_no_other_reservation(self):
        for name, _spells, _creatures in self.RESERVED:
            for table, cfg in RESERVATIONS[name].items():
                for owner, tables in RESERVATIONS.items():
                    if owner != name and table in tables:
                        self.assertFalse(_overlap(cfg, tables[table]), f"{name} {table} vs {owner}")

    def test_the_blackrock_gear_blocks_sit_inside_the_spell_and_creature_blocks(self):
        for name, spells, creatures in self.RESERVED:
            self.assertTrue(BLOCKS["spell"]["start"] <= spells[0] and spells[1] <= BLOCKS["spell"]["end"], name)
            self.assertTrue(BLOCKS["creature"]["start"] <= creatures[0] and creatures[1] <= BLOCKS["creature"]["end"],
                            name)

    def test_the_blackrock_gear_npcs_sit_in_their_creature_slice(self):
        # npcs/blackrock_depths also holds the dungeon build's own creatures (reservation blackrock_depths,
        # 300780-300879, 2026-11-17): those are checked by BlackrockDepthsIdsTest, not against the gear slice.
        for directory, name, also in (("blackrock_depths", "blackrock_depths_items", "blackrock_depths"),
                                      ("molten_set", "molten_set", None)):
            ids = declared_ids(TOOL_ROOT / "source" / "npcs" / directory)
            self.assertTrue(ids.get("creature"), directory)
            wrong = out_of_reservation(name, {"creature": ids["creature"]})
            if also:
                build = RESERVATIONS[also]["creature"]
                wrong = [w for w in wrong if not build["start"] <= int(w.split()[1]) <= build["end"]]
            self.assertEqual(wrong, [], directory)


class ShadowfangKeepIdsTest(unittest.TestCase):
    """Shadowfang Keep build WP-0 (2026-11-07): the dungeon's reservation, pinned exactly."""

    def test_shadowfang_keep_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["shadowfang_keep"].items()}
        self.assertEqual(got, {
            "spell": (205900, 206099),
            "creature": (300500, 300529),
            "gameobject": (301100, 301149),
            "spellvisual": (90400, 90449),
            "gameobjectdisplayinfo": (90030, 90034),
            "creaturedisplayinfo": (90720, 90729),
            "creaturemodeldata": (90720, 90729),
            "item": (70910, 70919),  # dungeon quests Q2: the Silverlaine Signet (items.csv row)
        })

    def test_shadowfang_keep_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["shadowfang_keep"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "shadowfang_keep" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class ScholomanceIdsTest(unittest.TestCase):
    """Scholomance build WP-0 (2026-11-08): the dungeon's reservation, pinned exactly."""

    def test_scholomance_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["scholomance"].items()}
        self.assertEqual(got, {
            "spell": (206100, 206399),
            "creature": (300530, 300579),
            "gameobject": (301150, 301199),
            "spellvisual": (90450, 90499),
        })

    def test_scholomance_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["scholomance"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "scholomance" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class StratholmeIdsTest(unittest.TestCase):
    """Stratholme build WP-0 (2026-11-09): the dungeon's reservation, pinned exactly."""

    def test_stratholme_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["stratholme"].items()}
        self.assertEqual(got, {
            "spell": (206400, 206799),
            "creature": (300580, 300649),
            "gameobject": (301200, 301249),
            "spellvisual": (90500, 90549),
            "item": (70600, 70603),
        })

    def test_stratholme_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["stratholme"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "stratholme" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class BlackrockSpireIdsTest(unittest.TestCase):
    """Blackrock Spire build WP-0 (2026-11-15): the dungeon's reservation, pinned exactly, and the widened spell block
    it needs (blackrock-spire-build.HANDOFF.md s3.3, s10 #15)."""

    def test_blackrock_spire_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["blackrock_spire"].items()}
        self.assertEqual(got, {
            "spell": (210000, 210699),
            "creature": (300700, 300779),
            "gameobject": (301250, 301279),
            "spellvisual": (90600, 90649),
            "gameobjectdisplayinfo": (90040, 90049),
            "creaturedisplayinfo": (90740, 90769),
            "creaturemodeldata": (90740, 90769),
            "item": (70610, 70619),
        })

    def test_blackrock_spire_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["blackrock_spire"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "blackrock_spire" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_blackrock_spire_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["blackrock_spire"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_spell_block_reaches_399999_and_no_further(self):
        # 399999 is the ceiling: SPELL_LINKED_MAX_SPELLS (200000) offsets type 1/2 keys, so a type 0 key at 400000+
        # would collide with stock type 2 rows (handoff s10 #15)
        self.assertEqual(_bounds(BLOCKS["spell"]), {"start": 200000, "end": 399999})

    def test_the_wave_slices_of_the_creature_range_are_contiguous(self):
        # wave 1 300700-300729, wave 2 300730-300779 (the heroic mint order)
        cfg = RESERVATIONS["blackrock_spire"]["creature"]
        self.assertEqual((cfg["start"], cfg["end"]), (300700, 300779))
        self.assertEqual(300729 + 1, 300730)


class BlackrockDepthsIdsTest(unittest.TestCase):
    """Blackrock Depths build WP-0 (2026-11-17): the dungeon's reservation, pinned exactly
    (blackrock-depths-build.HANDOFF.md s3.3)."""

    def test_blackrock_depths_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["blackrock_depths"].items()}
        self.assertEqual(got, {
            "spell": (210700, 211999),
            "creature": (300780, 300879),
            "gameobject": (301280, 301309),
            "spellvisual": (90650, 90699),
            "gameobjectdisplayinfo": (90050, 90059),
            "creaturedisplayinfo": (90770, 90799),
            "creaturemodeldata": (90770, 90799),
            "item": (70620, 70629),
        })

    def test_blackrock_depths_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["blackrock_depths"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "blackrock_depths" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_blackrock_depths_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["blackrock_depths"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_spell_range_starts_after_blackrock_spire(self):
        self.assertEqual(RESERVATIONS["blackrock_spire"]["spell"]["end"] + 1,
                         RESERVATIONS["blackrock_depths"]["spell"]["start"])

    def test_the_wave_slices_of_the_creature_range_are_contiguous(self):
        # wave 1 300780-300829, wave 2 300830-300879 (the heroic mint order)
        cfg = RESERVATIONS["blackrock_depths"]["creature"]
        self.assertEqual((cfg["start"], cfg["end"]), (300780, 300879))
        self.assertEqual(300829 + 1, 300830)


class ScarletMonasteryIdsTest(unittest.TestCase):
    """Scarlet Monastery build WP-0 (2026-11-20): the dungeon's reservation, pinned exactly
    (scarlet-monastery-build.HANDOFF.md s3.3)."""

    def test_scarlet_monastery_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["scarlet_monastery"].items()}
        self.assertEqual(got, {
            "spell": (212300, 213499),
            "creature": (300900, 300979),
            "gameobject": (301310, 301339),
            "spellvisual": (90550, 90599),
            "gameobjectdisplayinfo": (90060, 90069),
            "creaturedisplayinfo": (90800, 90829),
            "creaturemodeldata": (90800, 90829),
        })

    def test_scarlet_monastery_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["scarlet_monastery"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "scarlet_monastery" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_scarlet_monastery_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["scarlet_monastery"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_spell_range_starts_after_the_gear_stage(self):
        self.assertEqual(RESERVATIONS["zealot_set"]["spell"]["end"] + 1,
                         RESERVATIONS["scarlet_monastery"]["spell"]["start"])

    def test_the_creature_range_starts_after_the_gear_stage(self):
        self.assertEqual(RESERVATIONS["zealot_set"]["creature"]["end"] + 1,
                         RESERVATIONS["scarlet_monastery"]["creature"]["start"])


class RagefireChasmGearIdsTest(unittest.TestCase):
    """Ragefire Chasm gear stage (WP-0, 2026-11-24): the `ragefire_chasm_items` reservation, pinned exactly
    (ragefire-gear.HANDOFF.md s4). The dungeon build adds its own reservation after these ids."""

    def test_ragefire_chasm_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["ragefire_chasm_items"].items()}
        self.assertEqual(got, {"spell": (213500, 213539), "creature": (300980, 300984)})

    def test_ragefire_chasm_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["ragefire_chasm_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "ragefire_chasm_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_ragefire_chasm_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["ragefire_chasm_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_ranges_start_after_the_scarlet_monastery_build(self):
        self.assertEqual(RESERVATIONS["scarlet_monastery"]["spell"]["end"] + 1,
                         RESERVATIONS["ragefire_chasm_items"]["spell"]["start"])
        self.assertEqual(RESERVATIONS["scarlet_monastery"]["creature"]["end"] + 1,
                         RESERVATIONS["ragefire_chasm_items"]["creature"]["start"])


class ZulFarrakGearIdsTest(unittest.TestCase):
    """Zul'Farrak gear stage (WP-0, 2026-11-25): the `zul_farrak_items` reservation, pinned exactly
    (zul-farrak-gear.HANDOFF.md s4). The dungeon build adds its own reservation after these ids."""

    def test_zul_farrak_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["zul_farrak_items"].items()}
        self.assertEqual(got, {"spell": (213800, 213839), "creature": (301000, 301004)})

    def test_zul_farrak_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["zul_farrak_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "zul_farrak_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_zul_farrak_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["zul_farrak_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_ranges_start_after_the_ragefire_chasm_build(self):
        self.assertEqual(RESERVATIONS["ragefire_chasm"]["spell"]["end"] + 1,
                         RESERVATIONS["zul_farrak_items"]["spell"]["start"])
        self.assertEqual(RESERVATIONS["ragefire_chasm"]["creature"]["end"] + 1,
                         RESERVATIONS["zul_farrak_items"]["creature"]["start"])


class GnomereganGearIdsTest(unittest.TestCase):
    """Gnomeregan gear stage (WP-0, 2026-11-25): the `gnomeregan_items` reservation, pinned exactly
    (gnomeregan-gear.HANDOFF.md s4). The dungeon build adds its own reservation after these ids."""

    def test_gnomeregan_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["gnomeregan_items"].items()}
        self.assertEqual(got, {"spell": (214240, 214279), "creature": (301100, 301104)})

    def test_gnomeregan_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["gnomeregan_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "gnomeregan_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_gnomeregan_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["gnomeregan_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)


class GnomereganIdsTest(unittest.TestCase):
    """Gnomeregan build WP-0 (2026-11-26): the dungeon's reservation, pinned exactly
    (gnomeregan-build.HANDOFF.md s3.3)."""

    def test_gnomeregan_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["gnomeregan"].items()}
        self.assertEqual(got, {
            "spell": (214280, 214679),
            "creature": (301105, 301199),
            "gameobject": (301380, 301399),
            "spellvisual": (90750, 90799),
            "creaturedisplayinfo": (90850, 90869),
            "creaturemodeldata": (90850, 90869),
            "soundentries": (90151, 90160),
            "gameobjectdisplayinfo": (90075, 90079),
        })

    def test_gnomeregan_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["gnomeregan"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "gnomeregan" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_gnomeregan_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["gnomeregan"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gnomeregan_starts_after_its_gear_stage(self):
        self.assertEqual(RESERVATIONS["gnomeregan_items"]["spell"]["end"] + 1,
                         RESERVATIONS["gnomeregan"]["spell"]["start"])
        self.assertEqual(RESERVATIONS["gnomeregan_items"]["creature"]["end"] + 1,
                         RESERVATIONS["gnomeregan"]["creature"]["start"])


class RagefireChasmIdsTest(unittest.TestCase):
    """Ragefire Chasm build WP-0 (2026-11-24): the dungeon's reservation, pinned exactly
    (ragefire-chasm-build.HANDOFF.md s3.3)."""

    def test_ragefire_chasm_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["ragefire_chasm"].items()}
        self.assertEqual(got, {
            "spell": (213540, 213799),
            "creature": (300985, 300999),
            "gameobject": (301340, 301359),
            "spellvisual": (90370, 90399),
        })

    def test_ragefire_chasm_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["ragefire_chasm"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "ragefire_chasm" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_ragefire_chasm_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["ragefire_chasm"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)


class ZulFarrakIdsTest(unittest.TestCase):
    """Zul'Farrak build WP-0 (2026-11-25): the dungeon's reservation, pinned exactly, and the spellvisual block widened
    to 90999 (zul-farrak-build.HANDOFF.md s3.3)."""

    def test_zul_farrak_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["zul_farrak"].items()}
        self.assertEqual(got, {
            "spell": (213840, 214239),
            "creature": (301005, 301099),
            "gameobject": (301360, 301379),
            "spellvisual": (90700, 90749),
            "creaturedisplayinfo": (90830, 90849),
            "creaturemodeldata": (90830, 90849),
        })

    def test_zul_farrak_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["zul_farrak"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "zul_farrak" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_zul_farrak_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["zul_farrak"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_build_follows_the_gear(self):
        self.assertEqual(RESERVATIONS["zul_farrak_items"]["spell"]["end"] + 1,
                         RESERVATIONS["zul_farrak"]["spell"]["start"])
        self.assertEqual(RESERVATIONS["zul_farrak_items"]["creature"]["end"] + 1,
                         RESERVATIONS["zul_farrak"]["creature"]["start"])
        self.assertGreaterEqual(BLOCKS["spellvisual"]["end"], 90999)  # 94999 since the Dire Maul build


class DungeonKitIdsTest(unittest.TestCase):
    """The shared dungeon kit (WP-K0, 2026-11-07): the spellvisual block widened from 90399 to 90699 and one 50-id
    SpellVisual slice per reworked dungeon after Deadmines (Deadmines held 90340-90369, leaving 30 ids for three
    dungeons; stratholme-build.HANDOFF.md s3.3)."""

    SLICES = {"shadowfang_keep": (90400, 90449), "scholomance": (90450, 90499), "stratholme": (90500, 90549)}

    def test_the_spellvisual_block_reaches_90699(self):
        # 90999 since the Zul'Farrak build (ZulFarrakIdsTest); the kit's widening still holds
        self.assertEqual(BLOCKS["spellvisual"]["start"], 90001)
        self.assertGreaterEqual(BLOCKS["spellvisual"]["end"], 90699)
        # the scan of the patch scripts' constants covers 90000-90999 only; the Dire Maul build widened the block to
        # 94999 (DireMaulIdsTest), so a script constant at 94000+ is not scanned

    def test_each_dungeon_reserves_its_slice(self):
        for dungeon, (low, high) in self.SLICES.items():
            with self.subTest(dungeon=dungeon):
                self.assertIn(dungeon, RESERVATIONS)
                sv = RESERVATIONS[dungeon]["spellvisual"]
                self.assertEqual((sv["start"], sv["end"]), (low, high))
                self.assertEqual(high - low + 1, 50)

    def test_the_slices_follow_deadmines_in_build_order_and_overlap_nothing(self):
        ordered = [self.SLICES[d] for d in ("shadowfang_keep", "scholomance", "stratholme")]
        self.assertGreater(ordered[0][0], RESERVATIONS["deadmines"]["spellvisual"]["end"])
        for (_, high), (low, _) in zip(ordered, ordered[1:]):
            self.assertEqual(low, high + 1)
        for dungeon in self.SLICES:
            mine = RESERVATIONS[dungeon]["spellvisual"]
            for owner, tables in RESERVATIONS.items():
                if owner != dungeon and "spellvisual" in tables:
                    with self.subTest(dungeon=dungeon, other=owner):
                        self.assertFalse(_overlap(mine, tables["spellvisual"]))

    def test_no_script_names_a_constant_in_a_dungeon_slice_yet(self):
        scanned = scanned_used_ids()
        for dungeon, script in DUNGEON_VFX_SCRIPTS.items():
            with self.subTest(dungeon=dungeon):
                self.assertEqual(class_slice_problems(dungeon, script, scanned), [])
        # the unreserved part of 90345-90699 (the free range checked when the block was widened) holds no constant: a
        # dungeon's own slice fills up as its VFX lands, so only ids outside every reservation are pinned
        reserved = [t["spellvisual"] for t in RESERVATIONS.values() if "spellvisual" in t]
        used = [value for value, _ in scanned.get("spellvisual", [])]
        self.assertFalse([v for v in used if 90345 <= v <= 90699
                          and not any(r["start"] <= v <= r["end"] for r in reserved)])

    def test_the_real_scan_finds_the_shadowfang_keep_script_in_its_slices(self):
        # patch_shadowfang_keep_vfx_models.py (Shadowfang Keep build WP-V) mints the purple shadow lightning (90400)
        # and the Cell Key display (90030) and nothing else; 90720-90729 (creature display / model data) stays free
        scanned = scanned_used_ids()
        script = DUNGEON_VFX_SCRIPTS["shadowfang_keep"]
        mine = {where.split(":")[1]: value for found in scanned.values() for value, where in found
                if where.startswith(script)}
        self.assertEqual(mine["EFFECT_SHADOW_LIGHTNING"], 90400)
        self.assertEqual(mine["KIT_SHADOW_LIGHTNING"], 90400)
        self.assertEqual(mine["SV_SHADOW_LIGHTNING"], 90400)
        self.assertEqual(mine["GODI_CELL_KEY"], 90030)
        self.assertFalse([name for name in mine if name.startswith("CDI_")])

    def test_a_planted_constant_in_another_dungeons_slice_is_flagged(self):
        with tempfile.TemporaryDirectory() as d:
            script = Path(d) / DUNGEON_VFX_SCRIPTS["shadowfang_keep"]
            script.write_text("SV_OK = 90400\nKIT_LAST = 90449\nSV_SCHOLO = 90450\n")
            scanned = scanned_used_ids([script])
        self.assertEqual(
            class_slice_problems("shadowfang_keep", DUNGEON_VFX_SCRIPTS["shadowfang_keep"], scanned),
            [f"{DUNGEON_VFX_SCRIPTS['shadowfang_keep']}:SV_SCHOLO = 90450 (spellvisual)"],
        )


class ItemVariantsIdsTest(unittest.TestCase):
    """Item variants IV0 (item-variants plan s4 / s9): the minted-item and loot-reference blocks and the `items` spell
    reservation, pinned exactly."""

    # feat/deadmines-pilot's reservation, pinned here so the two branches cannot collide when they merge: the branch
    # holds spell 205200-205399, creature 300420-300449, gameobject 301000-301099 (and a `gameobject` block).
    DEADMINES = {"spell": (205200, 205399), "creature": (300420, 300449), "gameobject": (301000, 301099)}

    def test_minted_item_block_sits_inside_item_and_above_the_hand_picked_rows(self):
        # Ends at 78999 since crafting rework C6: 79000-79199 are hand-picked enchant items (write_enchant_items.py);
        # at 77999 since C7: 78000-78999 are the raid recipe items (write_crafting_set_items.py).
        # `more:` 80000-89999 since 2026-12-23, with `item` widened to 89999 to hold it (the item_dbc block DELETE).
        self.assertEqual(BLOCKS["item_minted"], {"start": 71000, "end": 77999,
                                                 "more": [{"start": 80000, "end": 89999}]})
        for low, high in source.block_ranges(BLOCKS["item_minted"]):
            self.assertGreaterEqual(low, BLOCKS["item"]["start"])
            self.assertLessEqual(high, BLOCKS["item"]["end"])
            # never over the hand-picked crafting items (C7 78000-78999, C6 79000-79199)
            self.assertTrue(high < 78000 or low > 79199, (low, high))
        self.assertEqual(BLOCKS["item"], {"start": 70000, "end": 89999})  # 70000-70999 stays for items.csv rows

    def test_minted_item_block_holds_no_items_csv_row(self):
        import csv

        with (TOOL_ROOT / "source" / "items.csv").open(newline="", encoding="utf-8") as fh:
            ids = [int(r["id"]) for r in csv.DictReader(fh) if r.get("id")]
        self.assertTrue(ids)
        self.assertFalse([i for i in ids if source.in_block(i, BLOCKS["item_minted"])])

    def test_loot_reference_block(self):
        block = BLOCKS["loot_reference"]
        self.assertEqual({k: v for k, v in block.items() if k != "more"}, {"start": 1700000, "end": 1700999})
        # Wailing Caverns loot WP: the first range is full, `more:` continues at 1702000-1702999.
        self.assertEqual(block["more"], [{"start": 1702000, "end": 1702999}])
        live = spell_tables.load_base_table_rows("reference_loot_template", ("Entry",))
        self.assertFalse([r for r in live if source.in_block(int(r["Entry"]), block)])

    def test_loot_reference_second_range_clears_every_other_loot_pool_block(self):
        second = BLOCKS["loot_reference"]["more"][0]
        for name in ("crafting_loot_reference", "event_loot_reference"):
            self.assertFalse(_overlap(second, BLOCKS[name]), name)
        self.assertLess(BLOCKS["event_loot_reference"]["end"], second["start"])

    def test_block_helpers_read_more_ranges(self):
        block = BLOCKS["loot_reference"]
        self.assertEqual(source.block_ranges(block), [(1700000, 1700999), (1702000, 1702999)])
        for inside in (1700000, 1700999, 1702000, 1702999):
            self.assertTrue(source.in_block(inside, block), inside)
        for outside in (1699999, 1701000, 1701999, 1703000):
            self.assertFalse(source.in_block(outside, block), outside)
        self.assertEqual(source.block_text(block), "1700000-1700999, 1702000-1702999")
        self.assertEqual(source.block_ranges({"start": 5, "end": 9}), [(5, 9)])
        self.assertEqual(source.block_text({"start": 5, "end": 9}), "5-9")

    def test_items_reservation_is_the_plan_row(self):
        self.assertEqual(RESERVATIONS["items"], {"spell": {"start": 205400, "end": 205599}})

    def test_items_reservation_overlaps_no_other_reservation_nor_the_deadmines_one(self):
        mine = RESERVATIONS["items"]["spell"]
        for owner, tables in RESERVATIONS.items():
            if owner != "items" and "spell" in tables:
                with self.subTest(owner=owner):
                    self.assertFalse(_overlap(mine, tables["spell"]))
        for table, (low, high) in self.DEADMINES.items():
            if table in RESERVATIONS["items"]:
                self.assertFalse(_overlap(RESERVATIONS["items"][table], {"start": low, "end": high}))
        self.assertLess(self.DEADMINES["spell"][1], mine["start"])

    def test_the_lock_file_starts_with_its_comment_header(self):
        lock = TOOL_ROOT / "source" / "items" / "item_ids.lock"
        lines = lock.read_text(encoding="utf-8").splitlines()
        self.assertTrue(lines)
        self.assertTrue(lines[0].startswith("#"))  # the header, then the minted lines (IV5w / IV8 write runs)

    def test_item_limit_category_block_sits_above_the_stock_ids(self):
        # IV10 follow-up 1 (lib/item_limits.py): stock ItemLimitCategory.dbc ends at 85; the column is a signed smallint
        self.assertEqual(BLOCKS["item_limit_category"], {"start": 1000, "end": 1999})
        self.assertFalse(spell_tables.load_base_table_rows("itemlimitcategory_dbc", ("ID",)))

    def test_item_spell_copy_block_sits_inside_the_items_reservation_above_the_declared_effects(self):
        # IV10: the per-tier copies of item effect spells (lib/item_spell_copies.py); 205400-205409 stay hand-declared
        block = BLOCKS["item_spell_copy"]
        self.assertEqual({k: v for k, v in block.items() if k != "more"}, {"start": 205410, "end": 205599})
        mine = RESERVATIONS["items"]["spell"]
        self.assertTrue(mine["start"] < block["start"] and block["end"] <= mine["end"])
        self.assertTrue(BLOCKS["spell"]["start"] <= block["start"] and block["end"] <= BLOCKS["spell"]["end"])
        declared = declared_ids(TOOL_ROOT / "source" / "items").get("spell", [])
        self.assertFalse([i for i in declared if block["start"] <= i <= block["end"]])

    def test_item_spell_copy_more_ranges_are_the_item_copies_pools(self):
        # scarlet gear stage: the first range was full, `more:` continues in the `item_copies` pool reservation;
        # Razorfen Kraul gear stage (2026-12-09): the second was nearly full, a third range is the `item_copies_2` pool;
        # Sunken Temple gear stage (2026-12-18): the third had 86 ids left, a fourth range is the `item_copies_3` pool
        block = BLOCKS["item_spell_copy"]
        self.assertEqual(block["more"], [{"start": 219000, "end": 219399}, {"start": 220000, "end": 220399},
                                         {"start": 223200, "end": 223599}])
        declared = declared_ids(TOOL_ROOT / "source" / "items").get("spell", [])
        for name, want in (("item_copies", {"start": 219000, "end": 219399}),
                           ("item_copies_2", {"start": 220000, "end": 220399}),
                           ("item_copies_3", {"start": 223200, "end": 223599})):
            pool = RESERVATIONS[name]["spell"]
            self.assertEqual(pool, want)
            self.assertTrue(BLOCKS["spell"]["start"] <= pool["start"] and pool["end"] <= BLOCKS["spell"]["end"])
            for owner, tables in RESERVATIONS.items():
                if owner != name and "spell" in tables:
                    with self.subTest(pool=name, owner=owner):
                        self.assertFalse(_overlap(pool, tables["spell"]))
            self.assertFalse([i for i in declared if pool["start"] <= i <= pool["end"]], name)


class _AnyRows(dict):
    """Accepts every creature entry / spell group id: this test collects ids, it does not validate them."""

    def __contains__(self, key):
        return True

    def get(self, key, default=None):
        # creature_template_columns() needs a live row for the stock entry it edits; an empty one is enough here
        return super().get(key, {})


class _AnySet(set):
    def __contains__(self, key):
        return True


class _AnyTrainer:
    def trainer_problems(self, trainer_id):
        return []


def declared_ids(class_dir: Path) -> dict[str, list[int]]:
    """Every id the class package declares, by id kind (the ids.yaml block names)."""
    stock_talents = (
        state.load_stock_rows(dbcfmt.TALENT) if (state.BASE_DBC_DIR / dbcfmt.TALENT.dbc_filename).is_file() else {}
    )
    reg = registry.load_class_package(
        class_dir, ids_cfg=IDS, trainer_index=_AnyTrainer(), existing_group_ids=_AnySet(), shapeshift_index={},
        existing_creature_rows=_AnyRows(), creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        live_data=spell_tables.dsl_live_data(
            stock_talents, spell_tables.load_live_item_template_rows,
            lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY),
            lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
            lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY),
        ),
    )
    return {
        "spell": [int(e["id"]) for e in reg.spells],
        "talent": [int(e["id"]) for e in reg.talents],
        "skilllineability": [int(e["id"]) for e in reg.skill_line_abilities],
        "spellrunecost": [int(r["ID"]) for r in reg.spell_rune_costs],
        "spellcategory": [int(r["ID"]) for r in reg.spell_categories],
        "spell_group": [int(r["id"]) for r in reg.spell_groups] + [int(r["group_id"]) for r in reg.spell_group_rules],
        "spelldescriptionvariables": [int(r["id"]) for r in reg.tooltip_vars],
        "creature": [int(r["entry"]) for r in reg.creature_templates]
        + [int(r["CreatureID"]) for r in reg.creature_template_models]
        + [int(r["CreatureID"]) for r in reg.creature_template_spells],
    }


def out_of_reservation(class_name: str, ids_by_kind: dict[str, list[int]]) -> list[str]:
    """Ids the class declared inside a tool-wide block but outside its own reservation."""
    problems = []
    for kind, ids in ids_by_kind.items():
        block = BLOCKS[kind]
        reservation = RESERVATIONS[class_name].get(kind)
        for value in sorted(set(ids)):
            if not block["start"] <= value <= block["end"]:
                continue  # a stock id the class file references, not a minted one
            if reservation is None or not reservation["start"] <= value <= reservation["end"]:
                problems.append(f"{kind} {value}")
    return problems


# The September Protection build predates the reservations: 37 spells 200028-200066 (all but the mage's 200037 /
# 200044) and talents 60003-60006 sit outside the warrior's slices (DATA-INVENTORY s7, T0 report s1.3 item 7). They
# are grandfathered exactly; the spec stages replace them and shrink this set as they go.
WARRIOR_LEGACY = {"spell": set(range(200028, 200067)) - {200037, 200044}, "talent": {60003, 60004, 60005, 60006}}
# The mage's spells predate the reservations too: 200001-200027, 200037, 200044 and 200067-200129, less 200100 (mod-
# transmog's, ids.yaml `foreign`; Lasting Flame rank 2 moved from it to 205100, the first id of the mage slice), plus
# the warlock-rework A1/A2 crit-damage passives 200680-200688 the mage file declares for its own talents.
MAGE_LEGACY_SPELLS = {*range(200001, 200028), 200037, 200044, *range(200067, 200130), *range(200680, 200689)} - {200100}


# The hunter's stock-era tooltip variable 1001 (Immolation Trap, extended by SV) predates the reservations.
HUNTER_LEGACY = {"spelldescriptionvariables": {1001}}


def out_of_owner_family(owner: str, ids_by_kind: dict[str, list[int]]) -> list[str]:
    """`out_of_reservation` for an owner with sub-blocks: an id may sit in `owner`'s reservation or in any
    `<owner>_*` one (the hunter's 30870-30899 SkillLineAbility slice lies outside `hunter`)."""
    family = [name for name in RESERVATIONS if name == owner or name.startswith(owner + "_")]
    problems = []
    for kind, ids in ids_by_kind.items():
        block = BLOCKS[kind]
        for value in sorted(set(ids)):
            if not block["start"] <= value <= block["end"]:
                continue
            if not any(kind in RESERVATIONS[name]
                       and RESERVATIONS[name][kind]["start"] <= value <= RESERVATIONS[name][kind]["end"]
                       for name in family):
                problems.append(f"{kind} {value}")
    return problems


# hunter-pet-families: the PLAN s4.1 per-stage columns (F0-F3) of the pet-family sub-blocks
HUNTER_PET_STAGE_COLUMNS = {
    "spell": {201753, 201983, 201984, 201985, 201986, 202014,                                               # F0
              *range(201606, 201622), *range(201660, 201665), *range(202109, 202125), *range(201754, 201762),
              *range(201987, 201995), *range(202017, 202025),                                              # F1
              *range(201622, 201640), *range(201665, 201670), *range(202125, 202143), *range(201762, 201771),
              *range(201995, 202004), *range(202025, 202032),                                              # F2
              *range(201640, 201660), *range(201670, 201676), *range(202143, 202163), *range(201771, 201781),
              *range(202004, 202014), *range(202032, 202040)},                                             # F3
    "skilllineability": {*range(30551, 30556), *range(30556, 30560), *range(30606, 30618), *range(30618, 30636),
                         *range(30636, 30640), *range(30870, 30886)},
}


class HunterReservationTest(unittest.TestCase):
    """hunter-pet-families F0 (PLAN s4): the hunter block and the pet-family sub-blocks."""

    @classmethod
    def setUpClass(cls):
        cls.hunter = declared_ids(TOOL_ROOT / "source" / "classes" / "hunter")

    def test_the_hunter_reservation_is_the_rework_plan_blocks(self):
        hunter = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["hunter"].items()}
        self.assertEqual(hunter, {
            "spell": (201600, 202199), "talent": (60160, 60279), "skilllineability": (30540, 30639),
            "spell_group": (1231, 1250), "spelldescriptionvariables": (1150, 1189), "spellcategory": (1301, 1303),
            "creature": (300200, 300259),
        })

    def test_the_pet_family_sub_blocks_are_the_plan_section_4_rows(self):
        subs = {name: {table: (cfg["start"], cfg["end"]) for table, cfg in tables.items()}
                for name, tables in RESERVATIONS.items() if name.startswith("hunter_")}
        self.assertEqual(subs, {
            "hunter_pet_commands": {"spell": (201606, 201675)},
            "hunter_pet_displays": {"spell": (202109, 202178)},
            "hunter_pet_slot2": {"spell": (201753, 201780)},
            "hunter_pet_slot3": {"spell": (201983, 202013)},
            "hunter_pet_helpers": {"spell": (202014, 202039), "spell_group": (1232, 1241)},
            "hunter_pet_sla": {"skilllineability": (30870, 30899)},
            "hunter_pet_stampede": {"creature": (300208, 300234)},
        })

    def test_every_sub_block_but_the_extra_sla_slice_nests_inside_hunter(self):
        for name, tables in RESERVATIONS.items():
            if not name.startswith("hunter_") or name == "hunter_pet_sla":
                continue
            for table in tables:
                with self.subTest(sub=name, table=table):
                    self.assertTrue(_nested_slice(name, "hunter", table))
        self.assertFalse(_overlap(RESERVATIONS["hunter_pet_sla"]["skilllineability"],
                                  RESERVATIONS["hunter"]["skilllineability"]))

    def test_the_nesting_exemption_needs_the_name_and_the_range(self):
        self.assertFalse(_nested_slice("hunter", "hunter_pet_slot2", "spell"))
        self.assertFalse(_nested_slice("shaman", "hunter", "spell"))
        self.assertFalse(_nested_slice("hunter_pet_sla", "hunter", "skilllineability"))  # outside: not nested

    def test_hunter_declares_only_inside_its_reservations_apart_from_the_legacy_ids(self):
        problems = out_of_owner_family("hunter", self.hunter)
        legacy = [f"{kind} {i}" for kind, ids in HUNTER_LEGACY.items() for i in sorted(ids)]
        self.assertEqual(problems, legacy)

    def test_the_f0_ids_sit_in_their_sub_blocks(self):
        def inside(name, value, table="spell"):
            cfg = RESERVATIONS[name][table]
            return cfg["start"] <= value <= cfg["end"]

        spells = set(self.hunter["spell"])
        self.assertTrue({201753, 201983, 201984, 201985, 201986, 202014} <= spells)
        self.assertTrue(inside("hunter_pet_slot2", 201753))
        self.assertTrue(all(inside("hunter_pet_slot3", i) for i in (201983, 201984, 201985, 201986)))
        self.assertTrue(inside("hunter_pet_helpers", 202014))
        self.assertTrue({30551, 30552, 30553, 30554, 30555} <= set(self.hunter["skilllineability"]))
        # F0 frees Cower's rows 30561-30571 and does not reuse them (PLAN s4)
        self.assertFalse(set(range(30561, 30572)) & set(self.hunter["skilllineability"]))

    def test_the_f1_ids_sit_in_their_f1_columns(self):
        """hunter-pet-families F1: every F1 id is declared, inside its F1 column (PLAN s4.1)."""
        spells = set(self.hunter["spell"])
        declared_f1 = {*range(201606, 201622), 201660, 201661, 201662, *range(202109, 202125), *range(201754, 201762),
                       *range(201987, 201995), 202017, 202018}
        self.assertTrue(declared_f1 <= spells)
        self.assertTrue({*range(30556, 30560), *range(30606, 30618)} <= set(self.hunter["skilllineability"]))

    def test_the_f2_ids_sit_in_their_f2_columns(self):
        """hunter-pet-families F2: every F2 id is declared, inside its F2 column (PLAN s4.1); spell_group 1232 is the
        first of the pet-family group block."""
        f0 = {"spell": {201753, 201983, 201984, 201985, 201986, 202014},
              "skilllineability": set(range(30551, 30556))}
        f1 = {"spell": {*range(201606, 201622), *range(201660, 201665), *range(202109, 202125), *range(201754, 201762),
                        *range(201987, 201995), *range(202017, 202025)},
              "skilllineability": {*range(30556, 30560), *range(30606, 30618)}}
        f2 = {"spell": {*range(201622, 201640), *range(201665, 201670), *range(202125, 202143), *range(201762, 201771),
                        *range(201995, 202004), *range(202025, 202032)},
              "skilllineability": set(range(30618, 30636))}
        spells = set(self.hunter["spell"])
        declared_f2 = {*range(201622, 201640), 201665, 201666, 201667, *range(202125, 202143), *range(201762, 201771),
                       *range(201995, 202004)}
        self.assertTrue(declared_f2 <= spells)
        self.assertTrue(set(range(30618, 30636)) <= set(self.hunter["skilllineability"]))
        groups = RESERVATIONS["hunter_pet_helpers"]["spell_group"]
        self.assertTrue(groups["start"] <= 1232 <= groups["end"])
        # hunter-pet-families F3: the "every pet-family id is in a stage column" check moved to the F3 test below
        self.assertTrue(f0["spell"] | f1["spell"] | f2["spell"] <= HUNTER_PET_STAGE_COLUMNS["spell"])

    def test_the_f3_ids_sit_in_their_f3_columns(self):
        """hunter-pet-families F3: every F3 id is declared, inside its F3 column (PLAN s4.1), and every id in a
        pet-family sub-block (and every pet SkillLineAbility id) is in one stage's column (F0-F3)."""
        spells = set(self.hunter["spell"])
        declared_f3 = {*range(201640, 201660), *range(201670, 201676), *range(202143, 202163), *range(201771, 201781),
                       *range(202004, 202014), 202032}
        self.assertTrue(declared_f3 <= spells)
        f3_sla = {*range(30636, 30640), *range(30870, 30886)}
        self.assertTrue(f3_sla <= set(self.hunter["skilllineability"]))
        sub_blocks = [cfg["spell"] for name, cfg in RESERVATIONS.items()
                      if name.startswith("hunter_pet_") and "spell" in cfg]
        in_sub_blocks = {i for i in spells if any(b["start"] <= i <= b["end"] for b in sub_blocks)}
        self.assertEqual(in_sub_blocks - HUNTER_PET_STAGE_COLUMNS["spell"], set())
        pet_sla = {i for i in self.hunter["skilllineability"]
                   if 30551 <= i <= 30559 or 30606 <= i <= 30639 or 30870 <= i <= 30899}
        self.assertEqual(pet_sla - HUNTER_PET_STAGE_COLUMNS["skilllineability"], set())
        # F3 retired the placeholders' rows 30560 (Dash) and 30572-30590 (Last Stand, Bullheaded); not reused
        self.assertFalse({30560, *range(30572, 30591)} & set(self.hunter["skilllineability"]))

    def test_an_id_outside_every_hunter_slice_fails(self):
        self.assertEqual(out_of_owner_family("hunter", {"spell": [202200], "skilllineability": [30869, 30880]}),
                         ["spell 202200", "skilllineability 30869"])


class ClassDeclarationsTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.shaman = declared_ids(TOOL_ROOT / "source" / "classes" / "shaman")
        cls.deathknight = declared_ids(TOOL_ROOT / "source" / "classes" / "deathknight")
        cls.rogue = declared_ids(TOOL_ROOT / "source" / "classes" / "rogue")
        cls.warrior = declared_ids(TOOL_ROOT / "source" / "classes" / "warrior")
        cls.mage = declared_ids(TOOL_ROOT / "source" / "classes" / "mage")
        cls.npcs = declared_ids(TOOL_ROOT / "source" / "npcs")
        cls.deadmines = declared_ids(TOOL_ROOT / "source" / "npcs" / "deadmines")

    def test_the_deadmines_package_declares_only_inside_its_reservation(self):
        # the Deadmines Pilot (source/npcs/deadmines/, one file per boss WP): spells 205200-205399, creatures
        # 300420-300449; the stock bosses it edits by column (644, 3586, ...) are outside every block
        self.assertEqual(out_of_reservation("deadmines", self.deadmines), [])
        self.assertTrue({205200, 205201, 205202} <= set(self.deadmines["spell"]))
        self.assertTrue({300420, 300421, 300422, 300423, 300424, 300426, 300427, 300429}
                        <= set(self.deadmines["creature"]))

    def test_shaman_declares_only_inside_its_reservation(self):
        self.assertEqual(out_of_reservation("shaman", self.shaman), [])

    def test_the_spike_ids_are_inside_it(self):
        spike_spells = {i for i in self.shaman["spell"] if 202760 <= i <= 202779}
        if spike_spells:  # the spike file is deleted at SH0 start
            self.assertEqual(spike_spells, set(range(202760, 202780)) - {202774})
            self.assertEqual(out_of_reservation("shaman", {"spell": sorted(spike_spells)}), [])
            self.assertIn(1270, self.shaman["spell_group"])
            self.assertTrue({300298, 300299} <= set(self.shaman["creature"]))

    def test_death_knight_declares_only_inside_its_reservation(self):
        # declared_ids loads the package with the stock Talent.dbc present; if that load failed this would raise
        self.assertEqual(out_of_reservation("deathknight", self.deathknight), [])

    def test_the_death_knight_spike_ids_are_inside_it(self):
        spike_spells = {i for i in self.deathknight["spell"] if 203680 <= i <= 203699}
        if spike_spells:  # the spike file is deleted at DK0a start
            self.assertEqual(out_of_reservation("deathknight", {"spell": sorted(spike_spells)}), [])
            self.assertIn(1285, self.deathknight["spell_group"])
            self.assertIn(30779, self.deathknight["skilllineability"])
            self.assertIn(300349, self.deathknight["creature"])
            for kind, probe in (("spell_group", 1285), ("skilllineability", 30779), ("creature", 300349)):
                self.assertEqual(out_of_reservation("deathknight", {kind: [probe]}), [])

    def test_rogue_declares_only_inside_its_reservation(self):
        # declared_ids loads source/classes/rogue (today the P0 spike file); if that load failed this would raise
        self.assertEqual(out_of_reservation("rogue", self.rogue), [])

    @unittest.skipUnless(
        (TOOL_ROOT / "source" / "classes" / "rogue" / "rogue_p0_spike.py").is_file(),
        "the rogue P0 spike file is deleted at RG0 start",
    )
    def test_the_rogue_spike_ids_are_inside_it(self):
        spike_spells = {i for i in self.rogue["spell"] if 204370 <= i <= 204399}
        self.assertTrue(spike_spells)  # the spike declares 204370-204396
        self.assertEqual(out_of_reservation("rogue", {"spell": sorted(spike_spells)}), [])
        self.assertIn(1295, self.rogue["spell_group"])
        self.assertIn(300369, self.rogue["creature"])
        # only ids the spike really declares: no SkillLineAbility rows, creature 300369 (300368 is reserved, unused)
        self.assertEqual(self.rogue["skilllineability"], [])
        self.assertEqual(out_of_reservation("rogue", {"spell_group": [1295], "creature": [300369]}), [])

    def test_rogue_out_of_reservation_probes_fail(self):
        # one past the end of each slice, plus 202950 (inside the spell block, outside every reservation) and 90249
        # (the last Death Knight visual id, one below the rogue slice)
        # 204400 / 60450 / 30840 / 1296 / 300370 / 1370 / 90420 / 90141 / 90300 are the warrior's first ids now. 90300
        # is past the old visual block end (Warrior T1 widened it to 90399), so it is judged here as a rogue-out id
        probes = {"spell": [204400, 202950], "talent": [60450], "skilllineability": [30840], "spell_group": [1296],
                  "creature": [300370], "spelldescriptionvariables": [1370], "spellicon": [90420],
                  "soundentries": [90141], "spellvisual": [90249, 90300]}
        self.assertEqual(
            out_of_reservation("rogue", probes),
            ["spell 202950", "spell 204400", "talent 60450", "skilllineability 30840", "spell_group 1296",
             "creature 300370", "spelldescriptionvariables 1370", "spellicon 90420", "soundentries 90141",
             "spellvisual 90249", "spellvisual 90300"],
        )

    def test_rogue_slices_that_end_at_their_block_have_no_room_past_the_end(self):
        # creaturedisplayinfo / creaturemodeldata 90500 are one past the rogue slice AND past the tool-wide block, which
        # `out_of_reservation` reads as "an id outside every block" and skips: the guard for these is the block's own
        # end (pinned below), so the next class has to widen the block before it can reserve anything. (The rogue's
        # spellvisual slice used to be in this list; Warrior T1 widened that block to 90399, so 90300 is inside the
        # block now and test_rogue_out_of_reservation_probes_fail judges it.)
        rogue = RESERVATIONS["rogue"]
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertEqual(rogue[table]["end"], 90499)  # the old block end; the block itself now ends at 93999
        # Boss mechanics M1 widened both blocks (to 93999 since its line-fill fix), so 90500 is inside the block now
        # and judged: a rogue-out id
        self.assertEqual(out_of_reservation("rogue", {"creaturedisplayinfo": [90500]}), ["creaturedisplayinfo 90500"])
        self.assertEqual(BLOCKS["creaturedisplayinfo"], {"start": 90001, "end": 93999})
        self.assertEqual(BLOCKS["creaturemodeldata"], {"start": 90001, "end": 93999})

    def test_mage_spells_are_the_legacy_ids_plus_its_slice(self):
        # exact, like the warrior's: a new mage spell outside 205100-205199 fails, and so does one on 200100
        minted = sorted(i for i in self.mage["spell"] if BLOCKS["spell"]["start"] <= i <= BLOCKS["spell"]["end"])
        self.assertEqual(out_of_reservation("mage", {"spell": minted}),
                         [f"spell {i}" for i in sorted(MAGE_LEGACY_SPELLS)])
        # 205101 Fire Tuning was retired 2026-11-26 (raid-buff-sets retune R1): the id stays unused
        # 205102 Arcane Infusion (2026-11-25, raid buff sets), 205103 Arcane Echo (2026-12-01, gear-scaling GS5 S14)
        self.assertEqual([i for i in minted if i >= 205100], [205100, 205102, 205103])
        self.assertNotIn(200100, self.mage["spell"])

    def test_warrior_declares_only_inside_its_reservation_apart_from_the_legacy_ids(self):
        # exact equality, both ways: a new id outside the reservation fails this test, and a legacy id a spec stage
        # retires makes it fail too, which tells that stage to shrink WARRIOR_LEGACY (and the id counts below)
        legacy_lines = [f"spell {i}" for i in sorted(WARRIOR_LEGACY["spell"])] + [
            f"talent {i}" for i in sorted(WARRIOR_LEGACY["talent"])]
        self.assertEqual(out_of_reservation("warrior", self.warrior), legacy_lines)
        self.assertEqual((len(WARRIOR_LEGACY["spell"]), len(WARRIOR_LEGACY["talent"])), (37, 4))
        # 200037 / 200044 are the mage's: the range 200028-200066 is not all warrior
        self.assertFalse({200037, 200044} & set(self.warrior["spell"]))
        self.assertFalse({200037, 200044} & WARRIOR_LEGACY["spell"])

    @unittest.skipUnless(
        (TOOL_ROOT / "source" / "classes" / "warrior" / "warrior_p0_spike.py").is_file()
        and (TOOL_ROOT / "source" / "npcs" / "warrior_p0_spike_npcs.py").is_file(),
        "the warrior P0 spike files are deleted at W0a start",
    )
    def test_the_warrior_spike_ids_are_inside_it(self):
        # 204869 is the 31st spike id (the PLAN said 204870-204899): the spike declares exactly 204869-204899
        spike_spells = {i for i in self.warrior["spell"] if 204869 <= i <= 204899}
        self.assertEqual(spike_spells, set(range(204869, 204900)))
        self.assertEqual(out_of_reservation("warrior", {"spell": sorted(spike_spells)}), [])
        self.assertIn(1305, self.warrior["spell_group"])
        self.assertEqual(out_of_reservation("warrior", {"spell_group": [1305]}), [])
        # the spike's two creatures are declared from source/npcs, not the class package
        self.assertTrue({300388, 300389} <= set(self.npcs["creature"]))
        self.assertFalse({300388, 300389} & set(self.warrior["creature"]))
        self.assertEqual(out_of_reservation("warrior", {"creature": [300388, 300389]}), [])
        # only ids the spike really declares: no SkillLineAbility rows and no minted talent (60488-60489 and
        # 30868-30869 were reserved for it but never used); the custom talents are the September build's 60003-60006
        # (the package's other talent ids are stock copies below the block)
        self.assertEqual(self.warrior["skilllineability"], [])
        minted = [i for i in self.warrior["talent"] if BLOCKS["talent"]["start"] <= i <= BLOCKS["talent"]["end"]]
        self.assertEqual(sorted(minted), sorted(WARRIOR_LEGACY["talent"]))

    def test_warrior_out_of_reservation_probes_fail(self):
        # one past the end of each slice where that is still inside the block, else one below the start of the slice:
        # 204399 is the rogue's last spell, 1312 sits between the Death Knight's category slice and the warrior's
        probes = {"spell": [204900, 204399], "talent": [60490], "skilllineability": [30870], "spell_group": [1306],
                  "spelldescriptionvariables": [1430], "creature": [300390], "spellicon": [90450],
                  "soundentries": [90151], "spellvisual": [90340], "spellcategory": [1312]}
        self.assertEqual(
            out_of_reservation("warrior", probes),
            ["spell 204399", "spell 204900", "talent 60490", "skilllineability 30870", "spell_group 1306",
             "spelldescriptionvariables 1430", "creature 300390", "spellicon 90450", "soundentries 90151",
             "spellvisual 90340", "spellcategory 1312"],
        )

    def test_death_knight_out_of_reservation_probes_fail(self):
        # one past the end of each slice, plus 202950: inside the spell block, outside every reservation.
        # 203700 / 60390 / 30780 / 1286 / 300350 / 1300 are the rogue's first ids now: past the DK slice, so DK-out.
        probes = {"spell": [203700, 202950], "talent": [60390], "skilllineability": [30780], "spell_group": [1286],
                  "creature": [300350], "spelldescriptionvariables": [1300],
                  "spellrunecost": [2610], "spellcategory": [1306]}
        self.assertEqual(
            out_of_reservation("deathknight", probes),
            ["spell 202950", "spell 203700", "talent 60390", "skilllineability 30780", "spell_group 1286",
             "creature 300350", "spelldescriptionvariables 1300", "spellrunecost 2610", "spellcategory 1306"],
        )
        self.assertEqual(out_of_reservation("deathknight", {"spell": [202900]}), ["spell 202900"])  # the sim's spell

    def test_the_healing_sims_spells_are_inside_the_healsim_reservation(self):
        # source/npcs also declares the boss mechanics spells (205000-205024, the `bossmechanics` reservation)
        boss = RESERVATIONS["bossmechanics"]["spell"]
        sim_spells = [i for i in self.npcs["spell"] if BLOCKS["spell"]["start"] <= i <= BLOCKS["spell"]["end"]
                      and not boss["start"] <= i <= boss["end"]]
        self.assertTrue(sim_spells)  # source/npcs/healsim_spells.py declares 202900 and 202901
        self.assertEqual(out_of_reservation("healsim", {"spell": sim_spells}), [])
        self.assertTrue({202900, 202901} <= set(sim_spells))
        self.assertEqual(out_of_reservation("healsim", {"spell": [202910]}), ["spell 202910"])
        self.assertEqual(out_of_reservation("healsim", {"spell": [203000]}), ["spell 203000"])

    def test_boss_mechanics_declares_exactly_its_ids_and_no_other_npcs_file_declares_in_its_slices(self):
        expected = {"spell": list(range(205000, 205025)), "creature": list(range(300400, 300408))}
        res = RESERVATIONS["bossmechanics"]
        # the whole source/npcs directory: whatever sits inside the reservation is boss_mechanics.py's declarations
        inside = {kind: sorted(i for i in set(self.npcs[kind]) if res[kind]["start"] <= i <= res[kind]["end"])
                  for kind in expected}
        self.assertEqual(inside, expected)
        self.assertEqual(out_of_reservation("bossmechanics", {k: self.npcs[k] for k in expected}),
                         [f"{kind} {i}" for kind in expected for i in sorted(set(self.npcs[kind]))
                          if BLOCKS[kind]["start"] <= i <= BLOCKS[kind]["end"] and i not in expected[kind]])
        # the file alone declares them all, and nothing outside the reservation (copy it to a scratch dir)
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "boss_mechanics.py").write_text(
                (TOOL_ROOT / "source" / "npcs" / "boss_mechanics.py").read_text(encoding="utf-8"), encoding="utf-8")
            alone = declared_ids(Path(tmp))
        self.assertEqual(sorted(set(alone["spell"])), expected["spell"])
        self.assertEqual(sorted(set(alone["creature"])), expected["creature"])
        self.assertEqual(out_of_reservation("bossmechanics", alone), [])
        # probes: one past each slice fails
        self.assertEqual(out_of_reservation("bossmechanics", {"spell": [205100, 204899], "creature": [300420]}),
                         ["spell 204899", "spell 205100", "creature 300420"])
        # the markers' displays are WP-A's rows (not declared by dbc-tools yet): the slice keeps the display ids
        # 91000-91895, 92000-92856 and 93000-93856 (and the opt-in diagnostics 91990-91995) clear of every other
        # owner; USED_DISPLAY_IDS stays at the class scripts' maxima (the markers are not scanned)
        self.assertEqual(out_of_reservation("bossmechanics",
                                            {"creaturedisplayinfo": [91000, 91895, 91995, 92000, 93856, 93999]}), [])
        self.assertEqual(out_of_reservation("bossmechanics", {"creaturedisplayinfo": [90500, 90999]}),
                         ["creaturedisplayinfo 90500", "creaturedisplayinfo 90999"])

    def test_a_deliberately_out_of_block_id_fails(self):
        ids = {"spell": [202800], "talent": [60330], "skilllineability": [30720], "spell_group": [1271],
               "spelldescriptionvariables": [1230], "creature": [300300]}
        # 202800 / 60330 / 30720 / 1271 / 1230 / 300300 are out of *shaman's* slice (past its reservation, inside the
        # tool-wide block); 60330 / 30720 / 1271 / 1230 / 300300 are now Death Knight ids, which is fine.
        self.assertEqual(
            out_of_reservation("shaman", ids),
            ["spell 202800", "talent 60330", "skilllineability 30720", "spell_group 1271",
             "spelldescriptionvariables 1230", "creature 300300"],
        )

    def test_a_stock_id_the_class_references_is_not_judged(self):
        self.assertEqual(out_of_reservation("shaman", {"spell": [8042], "talent": [1], "creature": [15439]}), [])

    def test_an_id_in_another_classes_range_fails(self):
        # hunter owns 202100-202159 and creature 300219: both are in shaman's tool-wide block, outside its slice
        self.assertEqual(
            out_of_reservation("shaman", {"spell": [202106], "creature": [300219]}),
            ["spell 202106", "creature 300219"],
        )



class UldamanGearIdsTest(unittest.TestCase):
    """Uldaman gear stage (WP-0, 2026-11-26): the `uldaman_items` reservation, pinned exactly
    (uldaman-gear.HANDOFF.md s4). The dungeon build adds its own reservation after these ids."""

    def test_uldaman_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["uldaman_items"].items()}
        self.assertEqual(got, {"spell": (214680, 214719), "creature": (301200, 301204)})

    def test_uldaman_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["uldaman_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "uldaman_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class UldamanIdsTest(unittest.TestCase):
    """Uldaman build WP-0 (2026-11-27): the dungeon's reservation, pinned exactly
    (uldaman-build.HANDOFF.md s3.3)."""

    def test_uldaman_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["uldaman"].items()}
        self.assertEqual(got, {
            "spell": (214720, 215199),
            "creature": (301205, 301299),
            "gameobject": (301400, 301419),
            "spellvisual": (90800, 90849),
            "creaturedisplayinfo": (90870, 90899),
            "creaturemodeldata": (90870, 90899),
            "soundentries": (90161, 90165),
            "gameobjectdisplayinfo": (90080, 90084),
        })

    def test_uldaman_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["uldaman"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "uldaman" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class WorldBossesT1IdsTest(unittest.TestCase):
    """T1 world bosses build WB-0 (2026-12-02): the reservation, pinned exactly
    (world-bosses-t1-build.HANDOFF.md s3.3)."""

    def test_world_bosses_t1_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["world_bosses_t1"].items()}
        self.assertEqual(got, {
            "spell": (215200, 215399),
            "creature": (301300, 301339),
            "spellvisual": (90850, 90899),
            "creaturedisplayinfo": (90900, 90919),
            "creaturemodeldata": (90900, 90919),
        })

    def test_world_bosses_t1_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["world_bosses_t1"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "world_bosses_t1" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")


class ZulGurubGearIdsTest(unittest.TestCase):
    """Zul'Gurub gear stage WP-0 (2026-12-03): the `zul_gurub_items` reservation, pinned exactly, and the widened token
    block (zul-gurub-gear.HANDOFF.md s5.4 / s6). The dungeon build's `zul_gurub` reservation sits beside it after the
    rebase (its own ZulGurubIdsTest)."""

    def test_zul_gurub_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["zul_gurub_items"].items()}
        self.assertEqual(got, {"spell": (216400, 216499), "creature": (301340, 301349)})

    def test_zul_gurub_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["zul_gurub_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "zul_gurub_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_zul_gurub_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["zul_gurub_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_item_copies_pool_holds_the_first_copy_id(self):
        # the per-tier copies of the effect spells mint from 219114 (the lock ends at 219113): inside the `more` range
        self.assertTrue(any(r["start"] <= 219114 <= r["end"] for r in BLOCKS["item_spell_copy"]["more"]))

    def test_item_set_token_block_holds_the_raid_tokens(self):
        block = BLOCKS["item_set_token"]
        self.assertEqual((block["start"], block["end"]), (70500, 70699))
        self.assertTrue(block["start"] <= 70630 and 70644 <= block["end"])
        item = BLOCKS["item"]
        self.assertTrue(item["start"] <= block["start"] and block["end"] <= item["end"])  # inside the item_dbc DELETE

    def test_minted_item_ids_sit_inside_item_minted(self):
        block = BLOCKS["item_minted"]
        self.assertTrue(block["start"] <= 75266 and 75414 <= block["end"])

    def test_limit_categories_and_costs_sit_inside_their_blocks(self):
        self.assertTrue(BLOCKS["item_limit_category"]["start"] <= 1133 and 1141 <= BLOCKS["item_limit_category"]["end"])
        self.assertTrue(BLOCKS["item_extended_cost"]["start"] <= 3092 and 3106 <= BLOCKS["item_extended_cost"]["end"])
class ZulGurubIdsTest(unittest.TestCase):
    """Zul'Gurub build WP-0 (2026-12-03): the reservation, the widened creature block and the CharTitles block, pinned
    exactly (zul-gurub-build.HANDOFF.md s3.3)."""

    def test_zul_gurub_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["zul_gurub"].items()}
        self.assertEqual(got, {
            "spell": (215400, 216399),
            "creature": (301400, 301519),
            "gameobject": (301420, 301469),
            "spellvisual": (90900, 90949),
            "creaturedisplayinfo": (90920, 90949),
            "creaturemodeldata": (90920, 90949),
            "gameobjectdisplayinfo": (90085, 90094),
            "soundentries": (90171, 90180),
        })

    def test_zul_gurub_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["zul_gurub"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "zul_gurub" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_creature_block_widened_below_heroic(self):
        self.assertEqual(BLOCKS["creature"], {"start": 300000, "end": 309999})
        self.assertEqual(BLOCKS["creature_heroic"]["start"], BLOCKS["creature"]["end"] + 1)

    def test_chartitles_block(self):
        self.assertEqual(BLOCKS["chartitles"], {"start": 178, "end": 199})


class StockadeGearIdsTest(unittest.TestCase):
    """Stormwind Stockade gear stage WP-0 (2026-12-05): the `stormwind_stockade_items` reservation, pinned exactly
    (stormwind-stockade-gear.HANDOFF.md s4). The dungeon build reserves `stormwind_stockade` after it (spells from
    216540, creatures from 301520; build FACTS-STOCK s8.2) and pins it in its own class; the ladder test below keeps
    the two apart before that reservation exists (the Zul'Gurub Delusions lesson, build LESSONS P6)."""

    BUILD_SPELL_START = 216540
    BUILD_CREATURE_START = 301520

    def test_stormwind_stockade_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["stormwind_stockade_items"].items()}
        self.assertEqual(got, {"spell": (216500, 216539), "creature": (301350, 301354)})

    def test_stormwind_stockade_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["stormwind_stockade_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "stormwind_stockade_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_stormwind_stockade_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["stormwind_stockade_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_block_sits_below_the_build_block(self):
        # the id ladder: gear spells end before the build's first spell, gear creatures before its first creature
        cfg = RESERVATIONS["stormwind_stockade_items"]
        self.assertLess(cfg["spell"]["end"], self.BUILD_SPELL_START)
        self.assertLess(cfg["creature"]["end"], self.BUILD_CREATURE_START)
        build = RESERVATIONS.get("stormwind_stockade")
        if build is not None:  # after the build's WP-0 (rebased onto this branch)
            self.assertEqual(build["spell"]["start"], self.BUILD_SPELL_START)
            self.assertEqual(build["creature"]["start"], self.BUILD_CREATURE_START)

    def test_item_copies_pool_holds_the_first_copy_id(self):
        # the per-tier copies of the effect spells mint from 219126 (the lock ends at 219125): inside the `more` range
        self.assertTrue(any(r["start"] <= 219126 <= r["end"] for r in BLOCKS["item_spell_copy"]["more"]))

    def test_minted_item_ids_and_limit_categories_sit_inside_their_blocks(self):
        # items from 75415 (the lock ends at 75414; about 178 for the gear stage), limit categories from 1142
        self.assertTrue(BLOCKS["item_minted"]["start"] <= 75415 and 75415 + 250 <= BLOCKS["item_minted"]["end"])
        self.assertTrue(BLOCKS["item_limit_category"]["start"] <= 1142
                        and 1142 + 20 <= BLOCKS["item_limit_category"]["end"])


class StockadeIdsTest(unittest.TestCase):
    """Stormwind Stockade build WP-0 (2026-12-06): the `stormwind_stockade` reservation, pinned exactly
    (stormwind-stockade-build.HANDOFF.md s3.3)."""

    def test_stormwind_stockade_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["stormwind_stockade"].items()}
        self.assertEqual(got, {
            "spell": (216540, 217039),
            "creature": (301520, 301619),
            "gameobject": (301470, 301489),
            "spellvisual": (90950, 90999),
            "creaturedisplayinfo": (90950, 90979),
            "creaturemodeldata": (90950, 90979),
            "gameobjectdisplayinfo": (90095, 90099),
            "soundentries": (90181, 90185),
        })

    def test_stormwind_stockade_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["stormwind_stockade"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "stormwind_stockade" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_stormwind_stockade_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["stormwind_stockade"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)


class DireMaulGearIdsTest(unittest.TestCase):
    """Dire Maul gear stage WP-0 (2026-12-07): the `dire_maul_items` reservation, pinned exactly
    (dire-maul-gear.HANDOFF.md s5). The dungeon build reserves `dire_maul` after it (spells from 217160, creatures from
    301620) and pins it in its own class; the ladder test below keeps the two apart before that reservation exists
    (build LESSONS P6). The gear sits above the Stormwind Stockade's blocks, which reach this base on the rebase."""

    BUILD_SPELL_START = 217160
    BUILD_CREATURE_START = 301620

    def test_dire_maul_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["dire_maul_items"].items()}
        self.assertEqual(got, {"spell": (217040, 217159), "creature": (301355, 301359)})

    def test_dire_maul_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["dire_maul_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "dire_maul_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_dire_maul_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["dire_maul_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_block_sits_below_the_build_block(self):
        # the id ladder: gear spells end before the build's first spell, gear creatures before its first creature
        cfg = RESERVATIONS["dire_maul_items"]
        self.assertLess(cfg["spell"]["end"], self.BUILD_SPELL_START)
        self.assertLess(cfg["creature"]["end"], self.BUILD_CREATURE_START)
        build = RESERVATIONS.get("dire_maul")
        if build is not None:  # after the build's WP-0 (stacked on this branch)
            self.assertEqual(build["spell"]["start"], self.BUILD_SPELL_START)
            self.assertEqual(build["creature"]["start"], self.BUILD_CREATURE_START)

    def test_gear_block_sits_above_the_stockade(self):
        # the Stockade's gear (216500-216539, 301350-301354) and build (216540-217039, 301520-301619) blocks come
        # first on the ladder once they reach this base; the build's creatures must start at or above 301620 too
        cfg = RESERVATIONS["dire_maul_items"]
        for owner in ("stormwind_stockade_items", "stormwind_stockade"):
            other = RESERVATIONS.get(owner)
            if other is not None:
                self.assertLess(other["spell"]["end"], cfg["spell"]["start"], owner)
        build = RESERVATIONS.get("stormwind_stockade")
        if build is not None:
            self.assertLess(build["creature"]["end"], self.BUILD_CREATURE_START)

    def test_item_copies_pool_holds_the_predicted_copies(self):
        # copies mint from 219181 (the Stockade's lock ends at 219180); about 130 predicted, 150 checked
        self.assertTrue(any(r["start"] <= 219181 and 219181 + 149 <= r["end"]
                            for r in BLOCKS["item_spell_copy"]["more"]))

    def test_minted_item_ids_and_limit_categories_sit_inside_their_blocks(self):
        # items from 75604 (about 515 for the gear stage), limit categories from 1151 (about 21)
        self.assertTrue(BLOCKS["item_minted"]["start"] <= 75604 and 75604 + 600 <= BLOCKS["item_minted"]["end"])
        self.assertTrue(BLOCKS["item_limit_category"]["start"] <= 1151
                        and 1151 + 30 <= BLOCKS["item_limit_category"]["end"])

    def test_jewelry_set_ids_sit_inside_the_item_set_block(self):
        # Eye of the Demon 1014, Emerald Tempest 1015, Elder Magus's Guile 1016, Vigor of the Ogre King 1017
        block = BLOCKS["item_set"]
        self.assertTrue(block["start"] <= 1014 and 1017 <= block["end"])


class DireMaulIdsTest(unittest.TestCase):
    """Dire Maul build WP-0 (2026-12-07): the `dire_maul` reservation pinned exactly, the spellvisual block widened to
    94999 and the id ladder (dire-maul-build.HANDOFF.md s3.3). Written to hold with or without the Stormwind Stockade
    build's rows in `ids.yaml` (its reservations reach this base on the rebase, PR #182)."""

    def test_dire_maul_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["dire_maul"].items()}
        self.assertEqual(got, {
            "spell": (217160, 218559),
            "creature": (301620, 301749),
            "gameobject": (301490, 301539),
            "spellvisual": (94000, 94049),
            "creaturedisplayinfo": (90980, 90989),
            "creaturemodeldata": (90980, 90989),
            "gameobjectdisplayinfo": (90035, 90039),
            "soundentries": (90186, 90190),
        })

    def test_dire_maul_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["dire_maul"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "dire_maul" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_dire_maul_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["dire_maul"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spellvisual_block_widened_to_94999(self):
        self.assertEqual(BLOCKS["spellvisual"], {"start": 90001, "end": 94999})

    def test_ladder_follows_the_gear_and_clears_the_stockade(self):
        # gear (217040-217159, 301355-301359) then the build; the Stockade's blocks (spells to 217039, creatures
        # 301520-301619, GOs 301470-301489, spellvisual 90950-90999, displays 90950-90979, GODI 90095-90099, sounds
        # 90181-90185) sit below or beside, checked only when they are present (they reach this base on the rebase)
        build = RESERVATIONS["dire_maul"]
        gear = RESERVATIONS["dire_maul_items"]
        self.assertEqual(gear["spell"]["end"] + 1, build["spell"]["start"])
        self.assertLess(gear["creature"]["end"], build["creature"]["start"])
        for owner in ("stormwind_stockade_items", "stormwind_stockade"):
            other = RESERVATIONS.get(owner)
            if other is None:
                continue
            for table, cfg in other.items():
                if table in build:
                    self.assertFalse(_overlap(cfg, build[table]), f"{table} vs {owner}")
            self.assertLess(other["spell"]["end"], build["spell"]["start"], owner)
        stockade = RESERVATIONS.get("stormwind_stockade")
        if stockade is not None:
            self.assertLess(stockade["creature"]["end"], build["creature"]["start"])
            self.assertLess(stockade["spellvisual"]["end"], build["spellvisual"]["start"])

    def test_heroic_and_shared_ids_sit_inside_their_blocks(self):
        # mapdifficulty 1013, dungeon_access 135, dungeonencounter 1140-1155, lfgdungeons 329-331, loot_reference
        # 1700960-1700999 (record-only: no reservation block of their own)
        for table, low, high in (("mapdifficulty", 1013, 1013), ("dungeon_access", 135, 135),
                                 ("dungeonencounter", 1140, 1155), ("lfgdungeons", 329, 331),
                                 ("loot_reference", 1700960, 1700999)):
            self.assertTrue(BLOCKS[table]["start"] <= low and high <= BLOCKS[table]["end"], table)


class WailingCavernsGearIdsTest(unittest.TestCase):
    """Wailing Caverns gear stage WP-0 (2026-12-08): the `wailing_caverns_items` reservation, pinned exactly
    (wailing-caverns-gear.HANDOFF.md s5). The dungeon build reserves `wailing_caverns` after it (spells from 219400,
    past the item_copies pool; creatures from 301750) and pins it in its own class; the ladder test below keeps the two
    apart before that reservation exists (build LESSONS P6). The gear sits above both Dire Maul blocks."""

    BUILD_SPELL_START = 219400
    BUILD_CREATURE_START = 301750
    FIRST_COPY = 219268  # item_spell_ids.lock ends at 219267
    FIRST_ITEM = 76121  # item_ids.lock ends at 76120
    FIRST_LIMIT_CATEGORY = 1172  # item_limit_ids.lock ends at 1171

    def test_wailing_caverns_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["wailing_caverns_items"].items()}
        self.assertEqual(got, {"spell": (218560, 218659), "creature": (301360, 301364)})

    def test_wailing_caverns_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["wailing_caverns_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "wailing_caverns_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_wailing_caverns_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["wailing_caverns_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_block_sits_below_the_build_block(self):
        # the id ladder: gear spells end before the build's first spell, gear creatures before its first creature
        cfg = RESERVATIONS["wailing_caverns_items"]
        self.assertLess(cfg["spell"]["end"], self.BUILD_SPELL_START)
        self.assertLess(cfg["creature"]["end"], self.BUILD_CREATURE_START)
        build = RESERVATIONS.get("wailing_caverns")
        if build is not None:  # after the build's WP-0 (stacked on this branch)
            self.assertEqual(build["spell"]["start"], self.BUILD_SPELL_START)
            self.assertEqual(build["creature"]["start"], self.BUILD_CREATURE_START)

    def test_build_spells_start_past_the_item_copies_pool(self):
        # the build's spells may not sit inside the pool the gear's copies mint from
        for pool in BLOCKS["item_spell_copy"]["more"]:
            self.assertFalse(pool["start"] <= self.BUILD_SPELL_START <= pool["end"])

    def test_gear_block_sits_above_dire_maul(self):
        # Dire Maul's gear (217040-217159, 301355-301359) and build (217160-218559 with its spare 218460-218559,
        # 301620-301749) come first on the spell ladder; the gear's creatures take the pocket after Dire Maul's gear
        cfg = RESERVATIONS["wailing_caverns_items"]
        for owner in ("dire_maul_items", "dire_maul"):
            other = RESERVATIONS.get(owner)
            if other is not None:
                self.assertLess(other["spell"]["end"], cfg["spell"]["start"], owner)
        gear = RESERVATIONS.get("dire_maul_items")
        if gear is not None:
            self.assertLess(gear["creature"]["end"], cfg["creature"]["start"])
        build = RESERVATIONS.get("dire_maul")
        if build is not None:
            self.assertLess(build["creature"]["end"], self.BUILD_CREATURE_START)

    def test_item_copies_pool_holds_the_predicted_copies(self):
        # copies mint from 219268; about 45-70 predicted, 100 checked (the pool ends at 219399)
        self.assertTrue(any(r["start"] <= self.FIRST_COPY and self.FIRST_COPY + 99 <= r["end"]
                            for r in BLOCKS["item_spell_copy"]["more"]))

    def test_minted_item_ids_and_limit_categories_sit_inside_their_blocks(self):
        # items from 76121 (249 for the gear, then the build's 7 quest rewards), limit categories from 1172 (about 9)
        block = BLOCKS["item_minted"]
        self.assertTrue(block["start"] <= self.FIRST_ITEM and self.FIRST_ITEM + 300 <= block["end"])
        block = BLOCKS["item_limit_category"]
        self.assertTrue(block["start"] <= self.FIRST_LIMIT_CATEGORY and self.FIRST_LIMIT_CATEGORY + 20 <= block["end"])

    def test_embrace_of_the_viper_is_a_stock_set_id(self):
        # stock set 162 is restated (ruling 65), so the gear takes no id from the item_set block
        self.assertLess(162, BLOCKS["item_set"]["start"])


class WailingCavernsIdsTest(unittest.TestCase):
    """Wailing Caverns build WP-0 (2026-12-08): the `wailing_caverns` reservation pinned exactly, stacked after the
    gear's `wailing_caverns_items` (wailing-caverns-build.HANDOFF.md s3.3)."""

    def test_wailing_caverns_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["wailing_caverns"].items()}
        self.assertEqual(got, {
            "spell": (219400, 219999),
            "creature": (301750, 301869),
            "gameobject": (301540, 301569),
            "spellvisual": (94050, 94079),
            "creaturedisplayinfo": (90990, 90994),
            "creaturemodeldata": (90990, 90994),
            "gameobjectdisplayinfo": (90070, 90074),
        })

    def test_wailing_caverns_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["wailing_caverns"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "wailing_caverns" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_wailing_caverns_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["wailing_caverns"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_the_item_copies_pool(self):
        cfg = RESERVATIONS["wailing_caverns"]["spell"]
        for pool in [BLOCKS["item_spell_copy"]] + list(BLOCKS["item_spell_copy"].get("more") or ()):
            self.assertFalse(_overlap(cfg, pool), pool)

    def test_ladder_follows_the_gear_and_dire_maul(self):
        build = RESERVATIONS["wailing_caverns"]
        gear = RESERVATIONS["wailing_caverns_items"]
        self.assertLess(gear["spell"]["end"], build["spell"]["start"])
        self.assertLess(gear["creature"]["end"], build["creature"]["start"])
        dire_maul = RESERVATIONS.get("dire_maul")
        if dire_maul is not None:
            self.assertLess(dire_maul["spell"]["end"], build["spell"]["start"])
            self.assertLess(dire_maul["creature"]["end"], build["creature"]["start"])
            self.assertLess(dire_maul["gameobject"]["end"], build["gameobject"]["start"])
            self.assertLess(dire_maul["spellvisual"]["end"], build["spellvisual"]["start"])


class RazorfenKraulGearIdsTest(unittest.TestCase):
    """Razorfen Kraul gear stage WP-0 (2026-12-09): the `razorfen_kraul_items` reservation and the `item_copies_2` pool,
    pinned exactly (razorfen-kraul-gear.HANDOFF.md s5). The gear is its own PR, merged before the build branches; the
    build reserves `razorfen_kraul` after it (spells from 220400, past the new pool; creatures from 301870) and pins it
    in its own class. Reads ids.yaml only (no lock, no live row), so it passes before and after the write run
    (RB-109)."""

    BUILD_SPELL_START = 220400
    BUILD_CREATURE_START = 301870

    def test_razorfen_kraul_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["razorfen_kraul_items"].items()}
        self.assertEqual(got, {"spell": (218660, 218759), "creature": (301365, 301369)})

    def test_razorfen_kraul_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["razorfen_kraul_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_kraul_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_razorfen_kraul_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["razorfen_kraul_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_spells_clear_every_copy_pool(self):
        # the gear's hand-declared effect spells may never sit where the write run mints copies
        cfg = RESERVATIONS["razorfen_kraul_items"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_gear_block_sits_above_wailing_caverns_and_below_the_build(self):
        # the id ladder: Wailing Caverns' gear (218560-218659, 301360-301364) and build (219400-219999, 301750-301869)
        # come first; this gear's spells sit in the pocket below the 219000 pool, its creatures after the WC gear's
        cfg = RESERVATIONS["razorfen_kraul_items"]
        gear = RESERVATIONS["wailing_caverns_items"]
        self.assertLess(gear["spell"]["end"], cfg["spell"]["start"])
        self.assertLess(gear["creature"]["end"], cfg["creature"]["start"])
        self.assertLess(cfg["spell"]["end"], self.BUILD_SPELL_START)
        self.assertLess(cfg["creature"]["end"], self.BUILD_CREATURE_START)
        wc_build = RESERVATIONS["wailing_caverns"]
        self.assertLess(wc_build["spell"]["end"], self.BUILD_SPELL_START)
        self.assertLess(wc_build["creature"]["end"], self.BUILD_CREATURE_START)
        build = RESERVATIONS.get("razorfen_kraul")
        if build is not None:  # after the build's WP-0
            self.assertEqual(build["spell"]["start"], self.BUILD_SPELL_START)
            self.assertEqual(build["creature"]["start"], self.BUILD_CREATURE_START)

    def test_build_spells_start_past_every_copy_pool(self):
        # the start sits inside no copy pool, and the gear's new pool `item_copies_2` ends before it (a later pool may
        # lie past it: the Sunken Temple gear's `item_copies_3`, RFDG-R n7)
        for pool in BLOCKS["item_spell_copy"]["more"]:
            self.assertFalse(pool["start"] <= self.BUILD_SPELL_START <= pool["end"], pool)
        self.assertLess(RESERVATIONS["item_copies_2"]["spell"]["end"], self.BUILD_SPELL_START)

    def test_the_new_pool_is_a_scope_pool(self):
        # a pool nobody owns: each copy belongs to the dungeon whose item declared it (lib/scope.py `pools`)
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertRegex(scopes_yaml, r"pools: \[items, item_copies, item_copies_2(, item_copies_\d+)*\]")

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s5): 216 items, about 6 limit categories, about 25-45 copies; checked against the blocks'
        # ends only, never against a lock tail or a live row (both move with the write run, RB-109)
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 76376, 300)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1184, 20)
        self.assertGreaterEqual(BLOCKS["item_spell_copy"]["more"][-1]["end"]
                                - BLOCKS["item_spell_copy"]["more"][-1]["start"] + 1, 100)


class RazorfenKraulIdsTest(unittest.TestCase):
    """Razorfen Kraul build WP-0 (2026-12-10): the `razorfen_kraul` reservation pinned exactly, stacked after the gear's
    `razorfen_kraul_items` and the `item_copies_2` pool (razorfen-kraul-build.HANDOFF.md s3.3). Reads ids.yaml only."""

    def test_razorfen_kraul_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["razorfen_kraul"].items()}
        self.assertEqual(got, {
            "spell": (220400, 220999),
            "creature": (301870, 301919),
            "gameobject": (301570, 301579),
            "spellvisual": (94080, 94109),
            "creaturedisplayinfo": (90995, 90999),
            "creaturemodeldata": (90995, 90999),
            "item": (70920, 70929),             # INT: D8H's trigger vial 70920, the rest spare
        })

    def test_razorfen_kraul_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["razorfen_kraul"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_kraul" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_razorfen_kraul_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["razorfen_kraul"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["razorfen_kraul"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_ladder_follows_the_gear_and_wailing_caverns(self):
        build = RESERVATIONS["razorfen_kraul"]
        for owner in ("razorfen_kraul_items", "wailing_caverns", "wailing_caverns_items", "dire_maul"):
            other = RESERVATIONS[owner]
            self.assertLess(other["spell"]["end"], build["spell"]["start"], owner)
            self.assertLess(other["creature"]["end"], build["creature"]["start"], owner)
        self.assertLess(RESERVATIONS["wailing_caverns"]["gameobject"]["end"], build["gameobject"]["start"])
        self.assertLess(RESERVATIONS["wailing_caverns"]["spellvisual"]["end"], build["spellvisual"]["start"])

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [razorfen_kraul_items, razorfen_kraul]", scopes_yaml)


class BlackfathomDeepsGearIdsTest(unittest.TestCase):
    """Blackfathom Deeps gear stage WP-0 (2026-12-11): the `blackfathom_deeps_items` reservation, pinned exactly
    (blackfathom-deeps-gear.HANDOFF.md s5). The gear is its own PR, merged before the build branches; the build
    reserves `blackfathom_deeps` after it, past the Razorfen Kraul build's blocks (spells 220400-220999, creatures
    301870-301919, gameobjects 301570-301579, SpellVisual 94080-94109; in flight when this was written, so pinned
    here as constants), and pins it in its own class. Reads ids.yaml and scopes.yaml only (no lock, no live row), so
    it passes before and after the write run (RB-109) and before and after the Razorfen Kraul build merges."""

    RFK_BUILD = {"spell": (220400, 220999), "creature": (301870, 301919), "gameobject": (301570, 301579),
                 "spellvisual": (94080, 94109)}
    BUILD_STARTS = {"spell": 221000, "creature": 301920, "gameobject": 301580, "spellvisual": 94110}

    def test_blackfathom_deeps_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["blackfathom_deeps_items"].items()}
        self.assertEqual(got, {"spell": (218760, 218859), "creature": (301370, 301374)})

    def test_blackfathom_deeps_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["blackfathom_deeps_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "blackfathom_deeps_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")
            low, high = self.RFK_BUILD.get(table, (0, -1))
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), f"{table} vs the Razorfen Kraul build")

    def test_blackfathom_deeps_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["blackfathom_deeps_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_spells_clear_every_copy_pool(self):
        # the gear's hand-declared effect spells may never sit where the write run mints copies
        cfg = RESERVATIONS["blackfathom_deeps_items"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_gear_block_sits_above_razorfen_kraul_and_below_the_build(self):
        # the id ladder: the Razorfen Kraul gear (218660-218759, 301365-301369) comes first; this gear's spells sit in
        # the pocket below the 219000 pool, its creatures after the Razorfen Kraul gear's
        cfg = RESERVATIONS["blackfathom_deeps_items"]
        gear = RESERVATIONS["razorfen_kraul_items"]
        self.assertLess(gear["spell"]["end"], cfg["spell"]["start"])
        self.assertLess(gear["creature"]["end"], cfg["creature"]["start"])
        self.assertLess(cfg["spell"]["end"], BLOCKS["item_spell_copy"]["more"][0]["start"])
        self.assertLess(cfg["spell"]["end"], self.BUILD_STARTS["spell"])
        self.assertLess(cfg["creature"]["end"], self.BUILD_STARTS["creature"])

    def test_build_starts_past_the_razorfen_kraul_build(self):
        # the build's planned starts (HANDOFF s5) clear the Razorfen Kraul build, whether or not it has merged yet
        for table, start in self.BUILD_STARTS.items():
            self.assertGreater(start, self.RFK_BUILD[table][1], table)
            rfk = RESERVATIONS.get("razorfen_kraul", {}).get(table)
            if rfk is not None:  # after the Razorfen Kraul build merges
                self.assertEqual((rfk["start"], rfk["end"]), self.RFK_BUILD[table], table)
            for owner, tables in RESERVATIONS.items():
                if owner != "blackfathom_deeps" and table in tables:
                    self.assertFalse(tables[table]["start"] <= start <= tables[table]["end"], (table, owner))
        build = RESERVATIONS.get("blackfathom_deeps")
        if build is not None:  # after the build's WP-0
            for table, start in self.BUILD_STARTS.items():
                self.assertEqual(build[table]["start"], start, table)

    def test_build_spells_start_past_every_copy_pool(self):
        for low, high in [(r["start"], r["end"]) for r in BLOCKS["item_spell_copy"]["more"]]:
            self.assertFalse(low <= self.BUILD_STARTS["spell"] <= high, (low, high))
        # `item_copies_2` ends before the build (a later pool may lie past it: `item_copies_3`, RFDG-R n7)
        self.assertLess(RESERVATIONS["item_copies_2"]["spell"]["end"], self.BUILD_STARTS["spell"])

    def test_the_scope_owns_the_reservation(self):
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("blackfathom_deeps_items", scopes.defs["blackfathom_deeps"].reservations)
        self.assertEqual(scopes.source_scope("items/blackfathom_deeps_effects.py"), "blackfathom_deeps")

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s5): 227 items, 10 limit categories, about 50-80 copies; checked against the blocks' ends
        # and the pre-build lock tails on the rebased tree (76606, 1200, 220091) as constants, never against a lock or a
        # live row (both move with the write run, RB-109)
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 76606, 300)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1200, 20)
        self.assertGreaterEqual(BLOCKS["item_spell_copy"]["more"][-1]["end"] - 220091, 100)



class BlackfathomDeepsIdsTest(unittest.TestCase):
    """Blackfathom Deeps build WP-0 (2026-12-11): the `blackfathom_deeps` reservation pinned exactly, stacked after the
    gear's `blackfathom_deeps_items`, the `item_copies_2` pool and the Razorfen Kraul build
    (blackfathom-deeps-build.HANDOFF.md s3.3). Each block is pinned by its own range, never a global max (LS N17).
    Reads ids.yaml and scopes.yaml only (no lock, no live row), so it passes before and after the write run (RB-109)."""

    def test_blackfathom_deeps_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["blackfathom_deeps"].items()}
        self.assertEqual(got, {
            "spell": (221000, 221599),
            "creature": (301920, 301969),
            "gameobject": (301580, 301589),
            "spellvisual": (94110, 94139),
            "creaturedisplayinfo": (90730, 90739),
            "creaturemodeldata": (90730, 90739),
        })

    def test_blackfathom_deeps_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["blackfathom_deeps"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "blackfathom_deeps" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_blackfathom_deeps_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["blackfathom_deeps"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["blackfathom_deeps"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))
        # `item_copies_2` ends before the build (a later pool may lie past it: `item_copies_3`, RFDG-R n7)
        self.assertLess(RESERVATIONS["item_copies_2"]["spell"]["end"], cfg["start"])

    def test_ladder_follows_the_gear_and_the_earlier_builds(self):
        build = RESERVATIONS["blackfathom_deeps"]
        for owner in ("blackfathom_deeps_items", "razorfen_kraul", "razorfen_kraul_items", "wailing_caverns",
                      "dire_maul"):
            other = RESERVATIONS[owner]
            self.assertLess(other["spell"]["end"], build["spell"]["start"], owner)
            self.assertLess(other["creature"]["end"], build["creature"]["start"], owner)
        rfk = RESERVATIONS["razorfen_kraul"]
        for table in ("gameobject", "spellvisual"):
            self.assertLess(rfk[table]["end"], build[table]["start"], table)

    def test_slices_fit_the_blocks(self):
        # HANDOFF s3.3: nine 60-id spell slices (Baron 221000 ... The Void 221480) then 221540-221599 for shared, the
        # instance and the quests; the creature plan ends at 301969 with 301958-301969 spare
        build = RESERVATIONS["blackfathom_deeps"]
        self.assertEqual(build["spell"]["end"] - build["spell"]["start"] + 1, 10 * 60)
        self.assertEqual(build["creature"]["end"] - build["creature"]["start"] + 1, 50)
        self.assertEqual(build["gameobject"]["end"] - build["gameobject"]["start"] + 1, 10)
        self.assertEqual(build["spellvisual"]["end"] - build["spellvisual"]["start"] + 1, 30)
        self.assertEqual(build["creaturedisplayinfo"], build["creaturemodeldata"])

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [blackfathom_deeps_items, blackfathom_deeps]", scopes_yaml)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.defs["blackfathom_deeps"].reservations,
                         ("blackfathom_deeps_items", "blackfathom_deeps"))


class RazorfenDownsGearIdsTest(unittest.TestCase):
    """Razorfen Downs gear stage WP-0 (2026-12-12): the `razorfen_downs_items` reservation, pinned exactly
    (razorfen-downs-gear.HANDOFF.md s5). The gear is its own PR, merged before the build branches; the build reserves
    `razorfen_downs` after it, past the Blackfathom Deeps build's blocks (merged #210, pinned here as constants), and
    pins it in its own class. Reads ids.yaml and scopes.yaml only (no lock, no live row), so it passes before and after
    the write run (RB-109)."""

    BFD_BUILD = {"spell": (221000, 221599), "creature": (301920, 301969), "gameobject": (301580, 301589),
                 "spellvisual": (94110, 94139), "creaturedisplayinfo": (90730, 90739)}
    BUILD_STARTS = {"spell": 221600, "creature": 301970, "gameobject": 301590, "spellvisual": 94140}
    # the build's planned displays: the last clean hole below the boss mechanics block (90730-90739 went to the
    # Blackfathom Deeps build); 90500-90699 is the markers' old slice no reservation may take
    BUILD_DISPLAYS = (90400, 90419)
    MARKERS_OLD_SLICE = (90500, 90699)

    def test_razorfen_downs_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["razorfen_downs_items"].items()}
        self.assertEqual(got, {"spell": (218860, 218939), "creature": (301375, 301379)})

    def test_razorfen_downs_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["razorfen_downs_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_downs_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_razorfen_downs_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["razorfen_downs_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_spells_clear_every_copy_pool(self):
        # the gear's hand-declared effect spells may never sit where the write run mints copies
        cfg = RESERVATIONS["razorfen_downs_items"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_gear_block_sits_above_blackfathom_deeps_and_below_the_build(self):
        # the id ladder: the Blackfathom Deeps gear (218760-218859, 301370-301374) comes first; this gear's spells sit
        # in the pocket below the 219000 pool and leave 218940-218999 to the next gear stage, its creatures after
        # the Blackfathom Deeps gear's
        cfg = RESERVATIONS["razorfen_downs_items"]
        gear = RESERVATIONS["blackfathom_deeps_items"]
        self.assertLess(gear["spell"]["end"], cfg["spell"]["start"])
        self.assertLess(gear["creature"]["end"], cfg["creature"]["start"])
        self.assertLessEqual(cfg["spell"]["end"] + 60, BLOCKS["item_spell_copy"]["more"][0]["start"])
        self.assertLess(cfg["spell"]["end"], self.BUILD_STARTS["spell"])
        self.assertLess(cfg["creature"]["end"], self.BUILD_STARTS["creature"])

    def test_build_starts_past_the_blackfathom_deeps_build(self):
        # the build's planned starts (HANDOFF s5) clear the Blackfathom Deeps build and every other reservation
        bfd = RESERVATIONS["blackfathom_deeps"]
        for table, (low, high) in self.BFD_BUILD.items():
            self.assertEqual((bfd[table]["start"], bfd[table]["end"]), (low, high), table)
        for table, start in self.BUILD_STARTS.items():
            self.assertGreater(start, self.BFD_BUILD[table][1], table)
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_downs" and table in tables:
                    self.assertFalse(tables[table]["start"] <= start <= tables[table]["end"], (table, owner))
        build = RESERVATIONS.get("razorfen_downs")
        if build is not None:  # after the build's WP-0
            for table, start in self.BUILD_STARTS.items():
                self.assertEqual(build[table]["start"], start, table)

    def test_build_spells_start_past_every_copy_pool(self):
        # the start sits inside no copy pool; a later pool may lie past it (HANDOFF 5: the next widening is a `more:`
        # range past the dungeon builds' blocks), so the last pool's end is not compared (RFDG-R n7)
        for low, high in [(r["start"], r["end"]) for r in BLOCKS["item_spell_copy"]["more"]]:
            self.assertFalse(low <= self.BUILD_STARTS["spell"] <= high, (low, high))

    def test_build_displays_sit_in_a_free_hole(self):
        low, high = self.BUILD_DISPLAYS
        hole = {"start": low, "end": high}
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertTrue(BLOCKS[table]["start"] <= low and high <= BLOCKS[table]["end"], table)
            self.assertFalse(_overlap(hole, {"start": self.MARKERS_OLD_SLICE[0], "end": self.MARKERS_OLD_SLICE[1]}))
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_downs" and table in tables:
                    self.assertFalse(_overlap(hole, tables[table]), (table, owner))
        build = RESERVATIONS.get("razorfen_downs")
        if build is not None and "creaturedisplayinfo" in build:  # after the build's WP-0
            self.assertEqual(build["creaturedisplayinfo"]["start"], low)

    def test_the_scope_owns_the_reservation(self):
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("razorfen_downs_items", scopes.defs["razorfen_downs"].reservations)
        self.assertEqual(scopes.source_scope("items/razorfen_downs_effects.py"), "razorfen_downs")
        self.assertEqual(scopes.source_scope("items/razorfen_downs_south.py"), "razorfen_downs")
        self.assertEqual(scopes.source_scope("items/razorfen_kraul_trunk.py"), "razorfen_kraul")

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s5): 149 items, 8 limit categories, about 40-70 copies; checked against the blocks' ends
        # and the lock tails at WP-0 (76844, 1210, 220158) as constants, never against a lock or a live row (both
        # move with the write run, RB-109)
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 76844, 300)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1210, 20)
        self.assertGreaterEqual(BLOCKS["item_spell_copy"]["more"][-1]["end"] - 220158, 100)


class RazorfenDownsIdsTest(unittest.TestCase):
    """Razorfen Downs build WP-0 (2026-12-12): the `razorfen_downs` reservation pinned exactly, stacked after the gear's
    `razorfen_downs_items`, the `item_copies_2` pool and the Blackfathom Deeps build
    (razorfen-downs-build.HANDOFF.md s3.3). Each block is pinned by its own range, never a global max (LS N17). Reads
    ids.yaml and scopes.yaml only (no lock, no live row), so it passes before and after the write run (RB-109)."""

    def test_razorfen_downs_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["razorfen_downs"].items()}
        self.assertEqual(got, {
            "spell": (221600, 222199),
            "creature": (301970, 302019),
            "gameobject": (301590, 301599),
            "spellvisual": (94140, 94169),
            "creaturedisplayinfo": (90400, 90419),
            "creaturemodeldata": (90400, 90419),
        })

    def test_razorfen_downs_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["razorfen_downs"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "razorfen_downs" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_razorfen_downs_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["razorfen_downs"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_spells_clear_every_copy_pool(self):
        cfg = RESERVATIONS["razorfen_downs"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))
        # `item_copies_2` ends before the build (a later pool may lie past it: `item_copies_3`, RFDG-R n7)
        self.assertLess(RESERVATIONS["item_copies_2"]["spell"]["end"], cfg["start"])

    def test_ladder_follows_the_gear_and_the_earlier_builds(self):
        build = RESERVATIONS["razorfen_downs"]
        for owner in ("razorfen_downs_items", "blackfathom_deeps", "blackfathom_deeps_items", "razorfen_kraul",
                      "razorfen_kraul_items", "wailing_caverns", "dire_maul"):
            other = RESERVATIONS[owner]
            self.assertLess(other["spell"]["end"], build["spell"]["start"], owner)
            self.assertLess(other["creature"]["end"], build["creature"]["start"], owner)
        bfd = RESERVATIONS["blackfathom_deeps"]
        for table in ("gameobject", "spellvisual"):
            self.assertLess(bfd[table]["end"], build[table]["start"], table)

    def test_slices_fit_the_blocks(self):
        # HANDOFF s3.3: spells 221600-222199 in slices (The Idol 221600-221699, Tuten'kash 221700, Mordresh 221760,
        # Glutton 221820, Ragglesnout 221880, Amnennar 221900, The Long Cold 221980-222079, shared 222080, instance
        # and quests 222130, spare 222160-222199); the creature plan ends at 301997 with 301998-302019 spare
        build = RESERVATIONS["razorfen_downs"]
        self.assertEqual(build["spell"]["end"] - build["spell"]["start"] + 1, 600)
        self.assertEqual(build["creature"]["end"] - build["creature"]["start"] + 1, 50)
        self.assertEqual(build["gameobject"]["end"] - build["gameobject"]["start"] + 1, 10)
        self.assertEqual(build["spellvisual"]["end"] - build["spellvisual"]["start"] + 1, 30)
        self.assertEqual(build["creaturedisplayinfo"], build["creaturemodeldata"])
        self.assertEqual(build["creaturedisplayinfo"]["end"] - build["creaturedisplayinfo"]["start"] + 1, 20)

    def test_the_displays_stay_out_of_the_markers_old_slice(self):
        build = RESERVATIONS["razorfen_downs"]["creaturedisplayinfo"]
        self.assertFalse(_overlap(build, {"start": 90500, "end": 90699}))

    def test_scope_pairs_the_gear_and_the_build(self):
        scopes_yaml = (TOOL_ROOT / "source" / "scopes.yaml").read_text()
        self.assertIn("reservations: [razorfen_downs_items, razorfen_downs]", scopes_yaml)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertEqual(scopes.defs["razorfen_downs"].reservations, ("razorfen_downs_items", "razorfen_downs"))


class MaraudonGearIdsTest(unittest.TestCase):
    """Maraudon gear stage WP-0 (2026-12-16): the `maraudon_items` reservation, pinned exactly (maraudon-gear.HANDOFF.md
    s5). The gear is its own PR, merged before the build branches; the build reserves `maraudon` after it, past the
    Razorfen Downs build and the Hero focus auras (pinned here as constants), and pins it in its own class. Reads
    ids.yaml and scopes.yaml only (no lock, no live row), so it passes before and after the write run (RB-109)."""

    RFD_GEAR = {"spell": (218860, 218939), "creature": (301375, 301379)}
    RFD_BUILD = {"spell": (221600, 222199), "creature": (301970, 302019), "gameobject": (301590, 301599),
                 "spellvisual": (94140, 94169)}
    HERO_FOCUS = (222200, 222209)
    # the build's planned blocks (HANDOFF s5, not reserved here): spells past the Hero focus auras, the rest after the
    # Razorfen Downs build
    BUILD_PLAN = {"spell": (222300, 223099), "creature": (302020, 302119), "gameobject": (301600, 301619),
                  "spellvisual": (94170, 94209)}
    # the last clean display hole below the boss mechanics block (QUESTIONS G22 option A); 90500-90699 is the markers'
    # old slice no reservation may take
    DISPLAY_CANDIDATE = (90420, 90439)
    MARKERS_OLD_SLICE = (90500, 90699)

    def test_maraudon_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["maraudon_items"].items()}
        self.assertEqual(got, {"spell": (218940, 218999), "creature": (301380, 301384)})

    def test_maraudon_items_overlaps_no_other_reservation(self):
        for table, cfg in RESERVATIONS["maraudon_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "maraudon_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")

    def test_maraudon_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["maraudon_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_spells_clear_every_copy_pool(self):
        # the gear's hand-declared effect spells may never sit where the write run mints copies
        cfg = RESERVATIONS["maraudon_items"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_gear_block_follows_razorfen_downs_and_fills_the_pocket(self):
        # the id ladder: the Razorfen Downs gear comes first (pinned); this gear's spells take the rest of the pocket
        # below the 219000 pool (the 60 ids the Razorfen Downs gear left), its creatures the next five
        cfg = RESERVATIONS["maraudon_items"]
        rfd = RESERVATIONS["razorfen_downs_items"]
        for table, (low, high) in self.RFD_GEAR.items():
            self.assertEqual((rfd[table]["start"], rfd[table]["end"]), (low, high), table)
            self.assertEqual(cfg[table]["start"], high + 1, table)
        self.assertEqual(cfg["spell"]["end"] + 1, BLOCKS["item_spell_copy"]["more"][0]["start"])
        self.assertLess(cfg["creature"]["end"], RESERVATIONS["zul_gurub"]["creature"]["start"])
        self.assertLess(cfg["spell"]["end"], self.BUILD_PLAN["spell"][0])
        self.assertLess(cfg["creature"]["end"], self.BUILD_PLAN["creature"][0])

    def test_build_plan_clears_every_reservation(self):
        # the build's planned blocks (HANDOFF s5) sit past the Razorfen Downs build and the Hero focus auras, inside
        # their blocks, and overlap no reservation; after the build's WP-0 they equal `maraudon`'s
        rfd = RESERVATIONS["razorfen_downs"]
        for table, (low, high) in self.RFD_BUILD.items():
            self.assertEqual((rfd[table]["start"], rfd[table]["end"]), (low, high), table)
        hero = RESERVATIONS["hero_focus"]["spell"]
        self.assertEqual((hero["start"], hero["end"]), self.HERO_FOCUS)
        self.assertGreater(self.BUILD_PLAN["spell"][0], self.HERO_FOCUS[1])
        for table, (low, high) in self.BUILD_PLAN.items():
            self.assertGreater(low, self.RFD_BUILD[table][1], table)
            self.assertTrue(BLOCKS[table]["start"] <= low and high <= BLOCKS[table]["end"], table)
            for owner, tables in RESERVATIONS.items():
                if owner != "maraudon" and table in tables:
                    self.assertFalse(_overlap({"start": low, "end": high}, tables[table]), (table, owner))
        build = RESERVATIONS.get("maraudon")
        if build is not None:  # after the build's WP-0
            for table, (low, _high) in self.BUILD_PLAN.items():
                self.assertEqual(build[table]["start"], low, table)

    def test_build_spells_start_past_every_copy_pool(self):
        # the planned start sits inside no copy pool (a later pool may lie past it: RFDG-R n7)
        start = self.BUILD_PLAN["spell"][0]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(low <= start <= high, (low, high))

    def test_display_candidate_hole_is_free(self):
        # QUESTIONS G22 A: the last 20 clean creature display ids; no other owner may take them meanwhile
        # (90430-90439 went to the Sunken Temple build, sunken-temple-gear QUESTIONS G6 A)
        hole = {"start": self.DISPLAY_CANDIDATE[0], "end": self.DISPLAY_CANDIDATE[1]}
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertTrue(BLOCKS[table]["start"] <= hole["start"] and hole["end"] <= BLOCKS[table]["end"], table)
            self.assertFalse(_overlap(hole, {"start": self.MARKERS_OLD_SLICE[0], "end": self.MARKERS_OLD_SLICE[1]}))
            for owner, tables in RESERVATIONS.items():
                if owner not in ("maraudon", "sunken_temple") and table in tables:
                    self.assertFalse(_overlap(hole, tables[table]), (table, owner))

    def test_the_scope_owns_the_reservation(self):
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("maraudon_items", scopes.defs["maraudon"].reservations)
        for rel in ("items/maraudon_effects.py", "items/maraudon_hard_mode.py", "items/maraudon_list_a.py",
                    "npcs/maraudon/items.py", "world/dungeons/maraudon.py"):
            self.assertEqual(scopes.source_scope(rel), "maraudon", rel)

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s5): 207 items, 14 limit categories, about 70-120 copies; checked against the blocks'
        # ends and the lock tails at WP-0 (77000, 1218, 220210) as constants, never against a lock or a live row (both
        # move with the write run, RB-109); the copies against the pool that holds the WP-0 tail
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 77000, 400)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1218, 50)
        pool = [r for r in BLOCKS["item_spell_copy"]["more"] if r["start"] <= 220210 <= r["end"]]
        self.assertEqual(len(pool), 1)
        self.assertGreaterEqual(pool[0]["end"] - 220210, 150)


class SunkenTempleGearIdsTest(unittest.TestCase):
    """Sunken Temple gear stage WP-0 (2026-12-18): the `sunken_temple_items` reservation and the `item_copies_3` pool,
    pinned exactly (sunken-temple-gear.HANDOFF.md s5). The pocket below the 219000 pool is full (the Maraudon gear), so
    the effects take a new pocket past the Maraudon build and the copies a fourth `item_spell_copy` range right after
    it. The gear is its own PR, merged before the build branches; the build reserves `sunken_temple` after it, past the
    new pool (planned here as constants), and pins it in its own class. Reads ids.yaml and scopes.yaml only (no lock, no
    live row), so it passes before and after the write run (RB-109)."""

    MARA_GEAR = {"spell": (218940, 218999), "creature": (301380, 301384)}
    MARA_BUILD = {"spell": (222300, 223099), "creature": (302020, 302119), "gameobject": (301600, 301619),
                  "spellvisual": (94170, 94209)}
    POOL = (223200, 223599)
    # the build's planned blocks (HANDOFF s5, not reserved here): spells past the new pool, the rest after the Maraudon
    # build
    BUILD_PLAN = {"spell": (223600, 224599), "creature": (302120, 302239), "gameobject": (301620, 301649),
                  "spellvisual": (94210, 94259)}
    # the creature displays the Maraudon build left for Sunken Temple (QUESTIONS G6 option A); 90420-90429 stay the
    # Maraudon build's (four used, six spare) and 90500-90699 is the markers' old slice no reservation may take
    DISPLAY_CANDIDATE = (90430, 90439)
    MARA_DISPLAY_HOLE = (90420, 90429)
    MARKERS_OLD_SLICE = (90500, 90699)

    def test_sunken_temple_items_reservation(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["sunken_temple_items"].items()}
        self.assertEqual(got, {"spell": (223100, 223199), "creature": (301385, 301389)})

    def test_sunken_temple_items_overlaps_no_other_reservation(self):
        for name in ("sunken_temple_items", "item_copies_3"):
            for table, cfg in RESERVATIONS[name].items():
                for owner, tables in RESERVATIONS.items():
                    if owner != name and table in tables:
                        self.assertFalse(_overlap(cfg, tables[table]), f"{name} {table} vs {owner}")

    def test_sunken_temple_items_sit_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["sunken_temple_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_gear_spells_clear_every_copy_pool(self):
        # the gear's hand-declared effect spells may never sit where the write run mints copies
        cfg = RESERVATIONS["sunken_temple_items"]["spell"]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(cfg, {"start": low, "end": high}), (low, high))

    def test_the_fourth_pool(self):
        # `item_copies_3` is the last `more:` range, a pool reservation of the same range (a scope pool, owned by no
        # scope), inside the spell block, right after the gear's effects
        pool = RESERVATIONS["item_copies_3"]["spell"]
        self.assertEqual((pool["start"], pool["end"]), self.POOL)
        self.assertEqual(BLOCKS["item_spell_copy"]["more"][-1], {"start": self.POOL[0], "end": self.POOL[1]})
        self.assertTrue(BLOCKS["spell"]["start"] <= pool["start"] and pool["end"] <= BLOCKS["spell"]["end"])
        self.assertEqual(pool["start"], RESERVATIONS["sunken_temple_items"]["spell"]["end"] + 1)
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("item_copies_3", scopes.pools)

    def test_gear_block_follows_maraudon(self):
        # the id ladder: the Maraudon build's spells (pinned) end where this gear's start; its creatures follow the
        # Maraudon gear's five and stay below Zul'Gurub's block
        cfg = RESERVATIONS["sunken_temple_items"]
        gear = RESERVATIONS["maraudon_items"]
        for table, (low, high) in self.MARA_GEAR.items():
            self.assertEqual((gear[table]["start"], gear[table]["end"]), (low, high), table)
        build = RESERVATIONS["maraudon"]
        for table, (low, high) in self.MARA_BUILD.items():
            self.assertEqual((build[table]["start"], build[table]["end"]), (low, high), table)
        self.assertEqual(cfg["spell"]["start"], self.MARA_BUILD["spell"][1] + 1)
        self.assertEqual(cfg["creature"]["start"], self.MARA_GEAR["creature"][1] + 1)
        self.assertLess(cfg["creature"]["end"], RESERVATIONS["zul_gurub"]["creature"]["start"])
        self.assertLess(cfg["spell"]["end"], self.BUILD_PLAN["spell"][0])
        self.assertLess(cfg["creature"]["end"], self.BUILD_PLAN["creature"][0])

    def test_build_plan_clears_every_reservation(self):
        # the build's planned blocks (HANDOFF s5) sit past the Maraudon build and the new pool, inside their blocks, and
        # overlap no reservation; after the build's WP-0 they equal `sunken_temple`'s starts
        self.assertGreater(self.BUILD_PLAN["spell"][0], self.POOL[1])
        for table, (low, high) in self.BUILD_PLAN.items():
            self.assertGreater(low, self.MARA_BUILD[table][1], table)
            self.assertTrue(BLOCKS[table]["start"] <= low and high <= BLOCKS[table]["end"], table)
            for owner, tables in RESERVATIONS.items():
                if owner != "sunken_temple" and table in tables:
                    self.assertFalse(_overlap({"start": low, "end": high}, tables[table]), (table, owner))
        build = RESERVATIONS.get("sunken_temple")
        if build is not None:  # after the build's WP-0
            for table, (low, _high) in self.BUILD_PLAN.items():
                self.assertEqual(build[table]["start"], low, table)

    def test_build_spells_start_past_every_copy_pool(self):
        # the planned start sits inside no copy pool (a later pool may lie past it: RFDG-R n7)
        start = self.BUILD_PLAN["spell"][0]
        block = BLOCKS["item_spell_copy"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(low <= start <= high, (low, high))

    def test_display_candidate_hole_is_free(self):
        # QUESTIONS G6 A: the ten creature display ids the Maraudon build left; no other owner may take them meanwhile
        hole = {"start": self.DISPLAY_CANDIDATE[0], "end": self.DISPLAY_CANDIDATE[1]}
        for table in ("creaturedisplayinfo", "creaturemodeldata"):
            self.assertTrue(BLOCKS[table]["start"] <= hole["start"] and hole["end"] <= BLOCKS[table]["end"], table)
            self.assertFalse(_overlap(hole, {"start": self.MARKERS_OLD_SLICE[0], "end": self.MARKERS_OLD_SLICE[1]}))
            self.assertFalse(_overlap(hole, {"start": self.MARA_DISPLAY_HOLE[0], "end": self.MARA_DISPLAY_HOLE[1]}))
            for owner, tables in RESERVATIONS.items():
                if owner != "sunken_temple" and table in tables:
                    self.assertFalse(_overlap(hole, tables[table]), (table, owner))

    def test_the_scope_owns_the_reservation(self):
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("sunken_temple_items", scopes.defs["sunken_temple"].reservations)
        for rel in ("items/sunken_temple_effects.py", "items/sunken_temple_hard_mode.py",
                    "items/sunken_temple_list_a.py", "npcs/sunken_temple/items.py", "world/dungeons/sunken_temple.py"):
            self.assertEqual(scopes.source_scope(rel), "sunken_temple", rel)
        # the Stratholme and Stockade prefixes stay their own
        self.assertEqual(scopes.source_scope("items/stratholme_effects.py"), "stratholme")
        self.assertEqual(scopes.source_scope("items/stormwind_stockade_effects.py"), "stormwind_stockade")

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s5): 244 items, 15 limit categories, about 80-120 copies; checked against the blocks' ends
        # and the lock tails at WP-0 (77223, 1232, 220313) as constants, never against a lock or a live row (both move
        # with the write run, RB-109); the copies against what is left of `item_copies_2` plus the new pool
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 77223, 500)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1232, 50)
        pools = [r for r in BLOCKS["item_spell_copy"]["more"] if r["end"] > 220313]
        room = sum(r["end"] - max(r["start"], 220314) + 1 for r in pools)
        self.assertGreaterEqual(room, 400)


class MoltenCoreGearIdsTest(unittest.TestCase):
    """Molten Core gear stage WP-0 (2026-12-22): the `molten_core_items` reservation, the token, ember and cost ids and
    the minted-id room, pinned exactly (molten-core-gear.HANDOFF.md s5, s13). The gear is its own PR, merged before the
    raid build branches; the build reserves `molten_core` after it, past this slice (planned here as constants,
    224800 and 302250) and pins it in its own class. The effect copies mint from the `item_copies_3` pool
    (223200-223599, pinned by SunkenTempleGearIdsTest), never from this reservation. Reads ids.yaml and scopes.yaml
    only (no lock, no live row), so it passes before and after the write run (RB-109)."""

    SLICE = {"spell": (224600, 224799), "creature": (302240, 302249)}
    # the work package slices (HANDOFF s13): FX, HM and the spares only the orchestrator hands out
    SPELL_SLICES = {"fx": (224600, 224679), "hm": (224680, 224759), "spare": (224760, 224799)}
    CREATURE_SLICES = {"fx": (302240, 302241), "hm": (302242, 302246), "spare": (302247, 302249)}
    # the raid build's planned starts (HANDOFF s5), not reserved here
    BUILD_PLAN = {"spell": 224800, "creature": 302250}
    # the Sunken Temple build's reservation this slice follows
    ST_BUILD = {"spell": (223600, 224599), "creature": (302120, 302239)}
    TOKENS = (70645, 70656)
    EMBER = 70660
    COSTS = (3107, 3120)
    MINTED = 131  # the write run mints 77475-77605 (HANDOFF s13)

    def test_the_reservation_is_exact(self):
        got = {table: (cfg["start"], cfg["end"]) for table, cfg in RESERVATIONS["molten_core_items"].items()}
        self.assertEqual(got, self.SLICE)

    def test_no_overlap_with_any_reservation_or_copy_pool(self):
        for table, cfg in RESERVATIONS["molten_core_items"].items():
            for owner, tables in RESERVATIONS.items():
                if owner != "molten_core_items" and table in tables:
                    self.assertFalse(_overlap(cfg, tables[table]), f"{table} vs {owner}")
        block = BLOCKS["item_spell_copy"]
        spell = RESERVATIONS["molten_core_items"]["spell"]
        for low, high in [(block["start"], block["end"])] + [(r["start"], r["end"]) for r in block["more"]]:
            self.assertFalse(_overlap(spell, {"start": low, "end": high}), (low, high))

    def test_the_reservation_sits_inside_the_blocks(self):
        for table, cfg in RESERVATIONS["molten_core_items"].items():
            self.assertTrue(BLOCKS[table]["start"] <= cfg["start"] and cfg["end"] <= BLOCKS[table]["end"], table)

    def test_the_slices_tile_the_reservation(self):
        # FX, HM and the spares follow each other with no gap and no overlap, and cover the reservation exactly
        for table, slices in (("spell", self.SPELL_SLICES), ("creature", self.CREATURE_SLICES)):
            cfg = RESERVATIONS["molten_core_items"][table]
            order = [slices["fx"], slices["hm"], slices["spare"]]
            self.assertEqual(order[0][0], cfg["start"], table)
            self.assertEqual(order[-1][1], cfg["end"], table)
            for (_low, high), (low, _next_high) in zip(order, order[1:]):
                self.assertEqual(low, high + 1, table)

    def test_the_gear_follows_the_sunken_temple_build(self):
        cfg = RESERVATIONS["molten_core_items"]
        build = RESERVATIONS["sunken_temple"]
        for table, (low, high) in self.ST_BUILD.items():
            self.assertEqual((build[table]["start"], build[table]["end"]), (low, high), table)
            self.assertEqual(cfg[table]["start"], high + 1, table)

    def test_the_build_plan_lies_past_the_reservation(self):
        # the raid build reserves `molten_core` from 224800 (spells) and 302250 (creatures): right after this slice,
        # inside the blocks, overlapping no reservation; after the build's WP-0 they equal `molten_core`'s starts
        for table, low in self.BUILD_PLAN.items():
            self.assertEqual(low, RESERVATIONS["molten_core_items"][table]["end"] + 1, table)
            self.assertLessEqual(low, BLOCKS[table]["end"], table)
            for owner, tables in RESERVATIONS.items():
                if owner != "molten_core" and table in tables:
                    self.assertFalse(tables[table]["start"] <= low <= tables[table]["end"], (table, owner))
        build = RESERVATIONS.get("molten_core")
        if build is not None:  # after the build's WP-0
            for table, low in self.BUILD_PLAN.items():
                self.assertEqual(build[table]["start"], low, table)

    def test_tokens_ember_and_costs_sit_inside_their_blocks(self):
        tokens = BLOCKS["item_set_token"]
        self.assertTrue(tokens["start"] <= self.TOKENS[0] and self.TOKENS[1] < self.EMBER <= tokens["end"])
        self.assertEqual(self.TOKENS[1] - self.TOKENS[0] + 1, 12)  # 4 slots x 3 tiers
        # the ember is a bag item inside the hand-picked `item` block, not in the minted range
        item = BLOCKS["item"]
        minted = BLOCKS["item_minted"]
        self.assertTrue(item["start"] <= self.EMBER <= item["end"])
        self.assertFalse(minted["start"] <= self.EMBER <= minted["end"])
        costs = BLOCKS["item_extended_cost"]
        self.assertTrue(costs["start"] <= self.COSTS[0] and self.COSTS[1] <= costs["end"])
        self.assertEqual(self.COSTS[1] - self.COSTS[0] + 1, 14)  # 12 token prices plus 20 and 30 embers

    def test_the_scope_owns_the_reservation(self):
        from lib import scope

        scopes = scope.load_scopes(TOOL_ROOT / "source" / "scopes.yaml", IDS)
        self.assertIn("molten_core_items", scopes.defs["molten_core"].reservations)
        for rel in ("items/molten_core_effects.py", "items/molten_core_hard_mode.py", "items/molten_core_list_a.py",
                    "npcs/molten_core/items.py"):
            self.assertEqual(scopes.source_scope(rel), "molten_core", rel)
        # the Blackrock Molten set keeps its own files
        self.assertEqual(scopes.source_scope("items/molten_set.py"), "molten_set")
        self.assertEqual(scopes.source_scope("npcs/molten_set/vendors.py"), "molten_set")

    def test_minted_blocks_have_room(self):
        # predicted (HANDOFF s13): 131 items (77475-77605), 18 limit categories (1248-1265), about 35-40 copies; checked
        # against the blocks' ends as constants (the lock tails at WP-0 were 77474, 1247 and the third pool), never
        # against a lock or a live row (both move with the write run, RB-109)
        self.assertGreaterEqual(BLOCKS["item_minted"]["end"] - 77474, self.MINTED)
        self.assertGreaterEqual(BLOCKS["item_limit_category"]["end"] - 1247, 18)
        room = BLOCKS["item_spell_copy"]["more"][-1]["end"] - 223208 + 1
        self.assertGreaterEqual(room, 40)


if __name__ == "__main__":
    unittest.main()
