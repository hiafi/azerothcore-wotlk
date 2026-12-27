"""
Dungeon Journal, stage J1: the journal source (source/journal/*.yaml) and its generator (write_journal.py). Offline:
no DB, no docker.

Rule tests (fixtures): the schema, the tags, the difficulty rules (heroic_text and heroic_tags only on a row that
exists on both difficulties), the length caps, the "no numbers" lint and its allow-list, the Lua escaping and the
instance order.

Data tests (the real source):
  - every file validates;
  - every `spell` resolves (dbc-tools source/npcs, then the stock Spell.dbc) to an icon path (skipped when neither
    this checkout nor the shared one has var/extractors/dbc/Spell.dbc and the SpellIcon working copy);
  - every `creature` / `covers` entry is a real creature of that instance: the dungeon's creature list in
    source/world/dungeons/<instance>.py (the generated CREATURES block, extracted from the live world DB, plus its
    `extra=` boss-kit entries), and its `map` is that file's `dungeon(<map>, ...)`;
  - coverage: every boss with a rework script has a page. A boss is a `boss_*` script registered in
    modules/mod-dungeon-bosses/src/<Dungeon>/*.cpp (`Register...(boss_x)` or a `"boss_x"` script name) whose
    ScriptName a source/npcs declaration binds to a creature entry, or a script on EXTRA_BOSS_SCRIPTS (reworked
    bosses and encounter partners registered under an `npc_` name, with their entries); that entry must be some
    page's `creature` or `covers` in the instance's journal file. Dungeons on NOT_WRITTEN_YET and held instances
    (`status: held`) are skipped (J4 shrinks the list); a listed dungeon that has a journal file, or a dungeon with
    boss scripts on neither side, fails;
  - the render is deterministic.

Run directly:

    apps/dbc-tools/.venv/bin/python3 apps/dbc-tools/lib/test_journal.py
"""

from __future__ import annotations

import copy
import re
import sys
import unittest
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parents[1]
REPO_ROOT = TOOL_ROOT.parents[1]
sys.path.insert(0, str(TOOL_ROOT))

import write_journal as W  # noqa: E402

MODULE_SRC = REPO_ROOT / "modules" / "mod-dungeon-bosses" / "src"
DUNGEON_DIR = TOOL_ROOT / "source" / "world" / "dungeons"

# modules/mod-dungeon-bosses/src/<Dungeon> -> the journal's instance key (the source/journal/<key>.yaml stem, the
# source/world/dungeons/<key>.py stem).
INSTANCE_OF_DIR = {
    "BlackfathomDeeps": "blackfathom_deeps", "BlackrockDepths": "blackrock_depths",
    "BlackrockSpire": "blackrock_spire", "Deadmines": "deadmines", "DireMaul": "dire_maul",
    "Gnomeregan": "gnomeregan", "Maraudon": "maraudon", "MoltenCore": "molten_core",
    "RagefireChasm": "ragefire_chasm", "RazorfenDowns": "razorfen_downs", "RazorfenKraul": "razorfen_kraul",
    "ScarletMonastery": "scarlet_monastery", "Scholomance": "scholomance", "ShadowfangKeep": "shadowfang_keep",
    "Stockade": "stormwind_stockade", "Stratholme": "stratholme", "SunkenTemple": "sunken_temple",
    "Uldaman": "uldaman", "WailingCaverns": "wailing_caverns", "WorldBosses": "world_bosses",
    "ZulFarrak": "zul_farrak", "ZulGurub": "zul_gurub",
}

# Dungeons whose journal pages are not written yet (J4 and J5 remove them as they land). A journal file with
# `status: held` (Deadmines, J1b ruling 3) is skipped by the coverage test the same way, but stays off this list.
NOT_WRITTEN_YET = frozenset(INSTANCE_OF_DIR) - {"Deadmines", "RagefireChasm"}

_SCRIPT_RES = (re.compile(r"Register\w*\(\s*(boss_[a-z0-9_]+)"), re.compile(r'"(boss_[a-z0-9_]+)"'))
_ANY_SCRIPT_RE = re.compile(r"Register\w*\(\s*([a-z][a-z0-9_]+)")

# Reworked bosses and boss-encounter partners whose script is not named boss_* (J2 review M3), by dungeon dir:
# script -> the creature entries it drives (the page's `creature` or `covers`). The entries are written out because
# some are bound by hand SQL, not by source/npcs (Sergeant Bly's crew: rev_skeleton_zul_farrak.sql); where source/npcs
# binds the script too, the test checks the two agree. Audited 2026-12-27 against every non-boss_ creature script
# in modules/mod-dungeon-bosses/src and each dungeon doc's encounter list: adds, event NPCs, look-alike copies and
# hard-mode-only scripts (the BRD Ring encore, Maraudon's khans, Scholomance's examiners) stay off. Recheck a
# dungeon's doc against this list when its J4 wave starts. Ribbly Screwspigot and Plugger Spazzring (BRD) have no
# rework creature script, so no script test can see them; their pages are checked by hand.
EXTRA_BOSS_SCRIPTS: dict[str, dict[str, tuple[int, ...]]] = {
    "BlackrockDepths": {
        "npc_fineous_darkvire_rework": (9056,),     # Fineous Darkvire, required (encounter list row 5)
        "npc_phalanx_rework": (9502,),              # Phalanx, optional
        "npc_verek_rework": (9042,),                # Verek, with Warder Stilgiss
    },
    "DireMaul": {
        "npc_dm_chorush_the_observer": (14324,),    # Cho'Rush the Observer, in King Gordok's encounter
        "npc_pimgib_rework": (14349,),              # Pimgib, with Lethtendris
        "npc_ferra_rework": (14308,),               # Ferra, with Illyanna Ravenoak
    },
    "Scholomance": {
        "npc_sc_master_corvane": (300542,),         # Master Corvane, with the Ravenian
    },
    "ZulFarrak": {                                  # Sergeant Bly's crew (Weegli never fights)
        "npc_bly_crew_bly": (7604,), "npc_bly_crew_raven": (7605,), "npc_bly_crew_oro": (7606,),
        "npc_bly_crew_murta": (7608,),
    },
    "ZulGurub": {
        "npc_zealot_lorkhan_rework": (11347,),      # Zealot Lor'Khan, in High Priest Thekal's encounter
        "npc_zealot_zath_rework": (11348,),         # Zealot Zath, the same
        "npc_zg_mandokir_ohgan": (14988,),          # Ohgan, Bloodlord Mandokir's raptor
        "npc_zg_edge_champion": (301473, 301474, 301475),   # the Edge of Madness champions' heroic bodies
    },
}


def boss_scripts_by_dir() -> dict[str, set[str]]:
    """<Dungeon> dir -> the boss_* script names its .cpp files register."""
    out: dict[str, set[str]] = {}
    for cpp in MODULE_SRC.glob("*/*.cpp"):
        text = cpp.read_text(encoding="utf-8")
        for pattern in _SCRIPT_RES:
            for name in pattern.findall(text):
                out.setdefault(cpp.parent.name, set()).add(name)
    return out


def registered_scripts_by_dir() -> dict[str, set[str]]:
    """<Dungeon> dir -> every script name its .cpp files register (any `Register...(name`)."""
    out: dict[str, set[str]] = {}
    for cpp in MODULE_SRC.glob("*/*.cpp"):
        out.setdefault(cpp.parent.name, set()).update(_ANY_SCRIPT_RE.findall(cpp.read_text(encoding="utf-8")))
    return out


def script_bindings(registries) -> dict[str, set[int]]:
    """ScriptName -> the creature entries a source/npcs declaration binds it to."""
    out: dict[str, set[int]] = {}
    for reg in registries:
        for row in [*reg.creature_templates, *reg.creature_template_edits]:
            name = row.get("ScriptName")
            if name:
                out.setdefault(name, set()).add(int(row["entry"]))
    return out


_CREATURE_RE = re.compile(r'\bcreature\(\s*(\d+),\s*"((?:[^"\\]|\\.)*)"')
_DUNGEON_RE = re.compile(r"\bdungeon\(\s*(\d+),")


def dungeon_creatures(instance: str) -> tuple[int | None, dict[int, str]]:
    """(map id, {entry: name}) of source/world/dungeons/<instance>.py, or (None, {}) without that file."""
    path = DUNGEON_DIR / f"{instance}.py"
    if not path.is_file():
        return None, {}
    text = path.read_text(encoding="utf-8")
    found = _DUNGEON_RE.search(text)
    return (int(found.group(1)) if found else None), {int(e): n for e, n in _CREATURE_RE.findall(text)}


def _ability(**kw) -> dict:
    return {"name": "Hit", "spell": 1, "text": "Step out.", **kw}


def _instance(abilities=None, sections=None, **boss_kw) -> dict:
    boss = {
        "key": "b", "name": "Boss", "creature": 1, "lore": "Lore.", "overview": "Overview.",
        "roles": {"tank": "T.", "healer": "H.", "damage": "D."},
        "sections": sections or [{"title": "Throughout", "abilities": abilities or [_ability()]}], **boss_kw,
    }
    return {"_file": "x.yaml", "instance": "x", "name": "X", "map": 1, "band": "Early", "levels": "10-12",
            "story": "Story.", "bosses": [boss]}


class RuleTests(unittest.TestCase):
    def test_a_fixture_is_clean(self):
        self.assertEqual(W.validate([_instance()]), [])

    def test_required_and_unknown_keys(self):
        inst = _instance(abilities=[{"name": "Hit", "spell": 1}])
        inst["bosses"][0].pop("lore")
        inst["bosses"][0]["sections"][0]["abilities"][0]["damage"] = 5
        problems = "\n".join(W.validate([inst]))
        self.assertIn("missing lore", problems)
        self.assertIn("missing text", problems)
        self.assertIn("unknown key damage", problems)

    def test_known_tags_only(self):
        problems = W.validate([_instance([_ability(tags=["interrupt", "stun"])])])
        self.assertEqual(len(problems), 1)
        self.assertIn("unknown tag 'stun'", problems[0])

    def test_heroic_text_needs_a_row_on_both_difficulties(self):
        self.assertEqual(W.validate([_instance([_ability(), _ability(heroic_text="Run.")])]), [])
        problems = "\n".join(W.validate([_instance([_ability(), _ability(heroic_only=True, heroic_text="Run.")])]))
        self.assertIn("heroic_text on a heroic-only row", problems)
        problems = "\n".join(W.validate([_instance([_ability(), _ability(heroic_only=True, heroic_tags=[])])]))
        self.assertIn("heroic_tags on a heroic-only row", problems)
        sections = [{"title": "T", "abilities": [_ability()]},
                    {"title": "H", "heroic_only": True, "abilities": [_ability(heroic_text="Run.")]}]
        self.assertIn("heroic_text on a heroic-only row", "\n".join(W.validate([_instance(sections=sections)])))

    def test_normal_only_rows(self):
        self.assertEqual(W.validate([_instance([_ability(), _ability(normal_only=True)])]), [])
        problems = "\n".join(W.validate([_instance([_ability(), _ability(normal_only=True, heroic_only=True),
                                                     _ability(normal_only=True, heroic_text="Run.")])]))
        self.assertIn("normal_only on a heroic-only row", problems)
        self.assertIn("heroic_text on a normal-only row", problems)

    def test_normal_must_show_something(self):
        problems = "\n".join(W.validate([_instance([_ability(heroic_only=True)])]))
        self.assertIn("every row is heroic only", problems)
        self.assertIn("nothing shows on Normal", problems)

    def test_a_row_needs_an_icon_source(self):
        problems = W.validate([_instance([{"name": "Hit", "text": "Step out."}])])
        self.assertEqual(len(problems), 1)
        self.assertIn("needs a spell or an icon", problems[0])

    def test_length_caps(self):
        problems = W.validate([_instance([_ability(text="Run away. " * 40)])])
        self.assertTrue(any(f"cap {W.CAPS['text']}" in p for p in problems), problems)

    def test_numbers_are_flagged(self):
        for text in ("Deals 20% of your health.", "Lasts 6 sec.", "Every 15 seconds.", "Hits 3 players.",
                     "Takes 40 percent.", "The bite takes 40% health.", "Lose 30% health every second.",
                     "Heals him for 25% health."):
            self.assertTrue(W.number_problems(text), text)

    def test_thresholds_and_stacks_are_allowed(self):
        for text in ("At 50% health he calls his allies.", "Below 30% health he attacks faster.",
                     "At 67% and 34% health he stomps.", "He cannot drop until 25% health.",
                     "Seasoned stacks up to 10 stacks.", "Weakened, up to 7 stacks.", "Each strike adds 1 stack."):
            self.assertEqual(W.number_problems(text), [], text)

    def test_pipes_are_rejected(self):
        problems = "\n".join(W.validate([_instance([_ability(text="Step |cffff0000out|r.")])]))
        self.assertIn("a | in player text", problems)
        inst = _instance()
        inst["bosses"][0]["name"] = "Boss|n"
        self.assertIn("a | in player text", "\n".join(W.validate([inst])))

    def test_bools_are_not_integers(self):
        inst = _instance([_ability(spell=True)], creature=True)
        inst["map"] = True
        inst["heroic_level"] = True
        problems = "\n".join(W.validate([inst]))
        for message in ("map must be an integer", "heroic_level must be an integer",
                        "creature entries must be integers", "spell must be an integer"):
            self.assertIn(message, problems)

    def test_heroic_must_show_something(self):
        heroic = dict(_instance([_ability(), _ability(normal_only=True)]), heroic_level=60)
        self.assertEqual(W.validate([heroic]), [])
        heroic = dict(_instance(sections=[{"title": "T", "abilities": [_ability()]},
                                          {"title": "N", "abilities": [_ability(normal_only=True)]}]),
                      heroic_level=60)
        self.assertIn("every row is normal only", "\n".join(W.validate([heroic])))
        heroic = dict(_instance([_ability(normal_only=True)]), heroic_level=60)
        problems = "\n".join(W.validate([heroic]))
        self.assertIn("nothing shows on Heroic", problems)
        # No heroic level: no Heroic page, so normal-only rows everywhere are fine.
        self.assertEqual(W.validate([_instance([_ability(normal_only=True)])]), [])

    def test_heroic_overview(self):
        inst = dict(_instance(heroic_overview="On Heroic he alternates."), heroic_level=60)
        self.assertEqual(W.validate([inst]), [])
        self.assertIn("heroic_overview in an instance with no heroic_level",
                      "\n".join(W.validate([_instance(heroic_overview="X.")])))
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('heroicOverview = "On Heroic he alternates."', text)

    def test_zone_names(self):
        inst = dict(_instance(), zone_names=["The X Caverns", "X Depths"])
        self.assertEqual(W.validate([inst]), [])
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('zoneNames = { "The X Caverns", "X Depths" },', text)
        self.assertNotIn("zoneNames = ", W.render_lua([_instance()], {("x", "b", 0, 0): "I"}))
        for bad, message in (("X Caverns", "must be a non-empty list"), ([], "must be a non-empty list"),
                             (["X"], "repeats a name"), (["A", "A"], "repeats a name"), ([3], "must be names")):
            problems = "\n".join(W.validate([dict(_instance(), zone_names=bad)]))
            self.assertIn(message, problems, bad)

    def test_tags_render_in_display_order(self):
        inst = dict(_instance([_ability(tags=["tank", "poison"], heroic_tags=["deadly", "weakened", "interrupt"])]),
                    heroic_level=60)
        text = W.render_lua([inst], {("x", "b", 0, 0): "Interface\\Icons\\A"})
        self.assertIn('tags = { "poison", "tank" }', text)
        self.assertIn('heroicTags = { "interrupt", "weakened", "deadly" }', text)

    def test_lint_reaches_every_player_field(self):
        inst = _instance([_ability(text="Hits for 20%.", heroic_text="Every 10 sec.")])
        inst["story"] = "Founded in 1999."
        inst["bosses"][0]["roles"]["healer"] = "Heal 3 targets."
        inst["bosses"][0]["heroic_roles"] = {"tank": "Taunt at 5 stacks of 3 debuffs."}
        problems = [p for p in W.validate([inst]) if "a number in player text" in p]
        self.assertEqual(len(problems), 5, problems)

    def test_held_needs_a_reason(self):
        inst = _instance()
        inst["status"] = "held"
        self.assertIn("held_reason goes with status: held", "\n".join(W.validate([inst])))
        inst["held_reason"] = "Waiting on the tank rule."
        self.assertEqual(W.validate([inst]), [])
        inst["status"] = "draft"
        self.assertIn("status 'draft' is not one of", "\n".join(W.validate([inst])))

    def test_held_instances_are_not_shipped(self):
        held = dict(_instance(), status="held", held_reason="Later.")
        live = dict(_instance(), instance="y", map=2)
        self.assertEqual([i["instance"] for i in W.shipped([held, live])], ["y"])

    def test_magnitude_scale(self):
        for pct, word in ((1, "light"), (5, "light"), (10, "light"), (11, "moderate"), (15, "moderate"),
                          (25, "moderate"), (26, "heavy"), (35, "heavy"), (50, "heavy"), (51, "very heavy"),
                          (60, "very heavy"), (80, "very heavy"), (81, "extreme"), (100, "extreme"), (110, "extreme")):
            self.assertEqual(W.magnitude_word(pct), word, pct)
        self.assertEqual([m[0] for m in W.MAGNITUDES], ["light", "moderate", "heavy", "very heavy", "extreme"])

    def test_every_tag_has_a_tooltip(self):
        self.assertEqual(W.tag_text_problems(), [])
        self.assertIn("up to 7 stacks", W.TAG_TEXT["weakened"])

    def test_lua_string_escapes(self):
        self.assertEqual(W.lua_string('He said "go"\\\n'), '"He said \\"go\\"\\\\\\n"')
        self.assertEqual(W.lua_string("Rhahk'Zor"), '"Rhahk\'Zor"')

    def test_instance_order(self):
        def inst(key, band, levels):
            return {"instance": key, "name": key.title(), "band": band, "levels": levels}
        ordered = W.instance_order([inst("mc", "Raids", "60"), inst("sm", "Mid", "30-40"),
                                    inst("dm", "Early", "17-20"), inst("rfc", "Early", "13-18")])
        self.assertEqual([i["instance"] for i in ordered], ["rfc", "dm", "sm", "mc"])

    def test_render_shape(self):
        inst = _instance([_ability(tags=["tank"], heroic_tags=["tank", "interrupt"], heroic_text="Kick it."),
                          _ability(name="Volley", heroic_only=True, tags=["interrupt"]),
                          _ability(name="Fan", normal_only=True)], covers=[2], kind="rare")
        inst["heroic_level"] = 60
        icons = {("x", "b", 0, 0): "Interface\\Icons\\A", ("x", "b", 0, 1): "Interface\\Icons\\B",
                 ("x", "b", 0, 2): "Interface\\Icons\\C"}
        text = W.render_lua([inst], icons)
        self.assertTrue(text.startswith("-- Generated by apps/dbc-tools/write_journal.py"))
        for snippet in ('ENCOUNTER_JOURNAL_TAG_TEXT = {\n  interrupt = "', 'heroicLevel = 60', 'covers = { 2 }',
                        'kind = "rare"', 'icon = "Interface\\\\Icons\\\\A"', 'heroicTags = { "interrupt", "tank" }',
                        'heroicOnly = true', 'normalOnly = true', 'heroicText = "Kick it."',
                        "ENCOUNTER_JOURNAL_BY_MAP = {\n  [1] = 1,\n}"):
            self.assertIn(snippet, text)
        self.assertEqual(text, W.render_lua([copy.deepcopy(inst)], dict(icons)))


class DataTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.instances = W.load_instances()
        cls.registries = W.load_npc_registries()

    def test_there_is_a_journal(self):
        self.assertIn("ragefire_chasm", {i["instance"] for i in W.shipped(self.instances)})
        self.assertIn("deadmines", {i["instance"] for i in self.instances if W.is_held(i)})

    def test_the_source_validates(self):
        self.assertEqual(W.validate(self.instances), [])

    def test_every_spell_resolves_to_an_icon(self):
        index = W.SpellIndex.load(self.registries)
        if not index.stock_loaded or not index.icons:
            self.skipTest("no var/extractors/dbc/Spell.dbc or SpellIcon working copy here or in the shared checkout")
        _icons, problems = W.resolve_icons(self.instances, index)
        self.assertEqual(problems, [])

    def test_every_creature_is_the_instances(self):
        problems = []
        for inst in self.instances:
            map_id, creatures = dungeon_creatures(inst["instance"])
            if map_id is None:
                problems.append(f"{inst['instance']}: no source/world/dungeons/{inst['instance']}.py")
                continue
            if map_id != inst["map"]:
                problems.append(f"{inst['instance']}: map {inst['map']}, the dungeon file says {map_id}")
            for boss in inst["bosses"]:
                for entry in [boss["creature"], *(boss.get("covers") or [])]:
                    if entry not in creatures:
                        problems.append(f"{inst['instance']}: {boss['key']}: creature {entry} is not in the dungeon")
        self.assertEqual(problems, [])

    def test_every_reworked_boss_has_a_page(self):
        bindings = script_bindings(self.registries)
        pages = {i["instance"]: {e for b in i["bosses"] for e in [b["creature"], *(b.get("covers") or [])]}
                 for i in self.instances}
        held = {i["instance"] for i in self.instances if W.is_held(i)}
        problems = []
        for dungeon, scripts in sorted(boss_scripts_by_dir().items()):
            instance = INSTANCE_OF_DIR.get(dungeon)
            if instance is None:
                problems.append(f"{dungeon}: boss scripts in a dungeon INSTANCE_OF_DIR does not name")
                continue
            if dungeon in NOT_WRITTEN_YET:
                if instance in pages:
                    problems.append(f"{dungeon}: has a journal file, take it off NOT_WRITTEN_YET")
                continue
            if instance in held:
                continue
            for script in sorted(scripts):
                entries = bindings.get(script)
                if not entries:
                    problems.append(f"{dungeon}: {script} is bound to no creature in source/npcs")
                for entry in sorted(entries or ()):
                    if entry not in pages.get(instance, set()):
                        problems.append(f"{dungeon}: {script} (creature {entry}) has no journal page")
            for script, entries in sorted(EXTRA_BOSS_SCRIPTS.get(dungeon, {}).items()):
                for entry in entries:
                    if entry not in pages.get(instance, set()):
                        problems.append(f"{dungeon}: {script} (creature {entry}, EXTRA_BOSS_SCRIPTS) has no journal "
                                        "page")
        self.assertEqual(problems, [])

    def test_extra_boss_scripts_are_real(self):
        """Every EXTRA_BOSS_SCRIPTS script is registered in its dungeon dir and is no boss_* script (the main loop has
        those); where source/npcs binds it, the entries match."""
        registered = registered_scripts_by_dir()
        bindings = script_bindings(self.registries)
        problems = []
        for dungeon, scripts in sorted(EXTRA_BOSS_SCRIPTS.items()):
            if dungeon not in INSTANCE_OF_DIR:
                problems.append(f"{dungeon}: not in INSTANCE_OF_DIR")
            for script, entries in sorted(scripts.items()):
                if script.startswith("boss_"):
                    problems.append(f"{dungeon}: {script} is a boss_ script, the main coverage loop has it")
                if script not in registered.get(dungeon, set()):
                    problems.append(f"{dungeon}: {script} is registered in no .cpp of the dir")
                if not entries:
                    problems.append(f"{dungeon}: {script} lists no creature entry")
                if script in bindings and bindings[script] != set(entries):
                    problems.append(f"{dungeon}: {script} is bound to {sorted(bindings[script])} in source/npcs, the "
                                    f"list says {sorted(entries)}")
        self.assertEqual(problems, [])

    def test_not_written_yet_names_real_dungeons(self):
        self.assertLessEqual(NOT_WRITTEN_YET, set(boss_scripts_by_dir()))

    def test_the_render_is_deterministic(self):
        index = W.SpellIndex.load(self.registries)
        if not index.stock_loaded or not index.icons:
            self.skipTest("no stock Spell.dbc or SpellIcon working copy")
        text = W.build(index=index)
        self.assertEqual(text, W.build(index=index))
        for inst in self.instances:
            self.assertEqual(f'key = "{inst["instance"]}"' in text, not W.is_held(inst), inst["instance"])


if __name__ == "__main__":
    unittest.main()
