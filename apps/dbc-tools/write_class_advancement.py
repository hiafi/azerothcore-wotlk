#!/usr/bin/env python3
"""
Class Advancement UI, stage U1: writes the class talent / ability table for the client,
`client/ui-overrides/Interface/FrameXML/ClassAdvancementData.lua` (the private repo hiafi/wow-client-ui, shipped in
patch-X by `build_patch_x.py`). The window `ClassAdvancementFrame.lua` (stage U3) reads `CLASS_ADVANCEMENT_ORDER` and
`CLASS_ADVANCEMENT` and draws, per class, the three talent trees and the class's abilities by spec
(`.agents/plans/classless-ui/classless-ui.PLAN.md`, sections 2 to 4).

Inputs, all read-only and the same view `generate.py` builds (the source tree wins over what is live):

- Talent.dbc / TalentTab.dbc: the stock client files (`var/extractors/dbc`) with every `talent()` / `tab()` /
  `retire_talent()` declaration of `source/classes/*` merged over them, rows built by `lib/build.py`. TalentTab 60800
  ("Retired"), tabs with class mask 0 and pet tabs (`PetTalentMask`) are skipped.
- Spell.dbc: the stock file with every declared spell laid over it (names, passive / hidden flags, effects, ranks).
- SkillLineAbility.dbc: the stock file with the declared `skill_line_ability()` rows laid over it.
- `trainer_spell`: the replay of the world SQL (`lib/trainer_pricing.replay_trainer_spells`, base dump, promoted,
  pending and module SQL in apply order) with the declared `trained_by()` rows laid over it and the `untrain()`ed keys
  taken out, the same combination `generate.py` writes. Only trainers that resolve to a spawned NPC count
  (`TrainerIndex.trainer_problems`); the `trainer` table (replayed) says which class a trainer teaches.
- `spell_ranks` (replayed, minus `unrank_spells()`): a chain's highest rank is the one listed, and a stock rank that a
  single-rank survivor replaced (`lib/superseded_ranks.py`) is dropped.

Output: `CLASS_ADVANCEMENT_ORDER` (the ten class file tokens), `CLASS_ADVANCEMENT_CATEGORIES` and
`CLASS_ADVANCEMENT_PACKAGES` (H3, below) and `CLASS_ADVANCEMENT[token]` = `{ classId, tabs, abilities }`; the field
contract is in the PLAN (section 4) and the U1 handoff. Per class:

- `tabs`: three, in TalentTab `OrderIndex` order: `{ id, name, art, skillLine, icon, talents }` (`icon` = the tab's
  SpellIcon texture path, `TAB_ICON_PATHS`), talents sorted by row, then
  column, `{ id, row, col, ranks, req?, reqRank? }`. `skillLine` is the spec's SkillLine (no DBC field links the two,
  so `SPEC_SKILL_LINES` below is the hand table; each id is checked against SkillLine.dbc).
- `abilities`: one entry per ability (highest rank id), `{ spell, section, level?, how, talent?, races?, requires?,
  passive?, category, cost, package?, replacedBy? }`. `how` is
  "trainer" (lowest ReqLevel on an in-use class trainer), "start" (a class skill line row learned on its own,
  `AcquireMethod` 1 or 2; `level` = ceil(MinSkillLineRank / 5) for method 1, class skills being 5 per level, and 1 for
  method 2) or "talent" (an active spell a talent rank teaches or is; `talent` = the Talent id, no level). `section`
  1..3 = the tab whose skill line the spell's SkillLineAbility is on (the talent's tab for "talent"); a spell on no
  spec line goes where `SECTION_OVERRIDES` says or is left out (no General strip, user 2026-11-13). `passive = 1`
  marks a passive spell (the window labels it "Passive"; levels above 60 are listed as they are). Sorted by section, then level (talents last), then name, then id.
  Proficiencies, languages, professions, mounts, pet abilities, hidden helpers and passive talent targets are left
  out (`ability_exclusion`); `--report` prints every spell a rule dropped, and the per-class counts. `races` (only
  when set) is the OR of the SkillLineAbility RaceMask of a spell that not every playable race of the class can learn
  (the faction spells); a client hides the entry when `bit.band(races, 2^(raceId - 1)) == 0`. `requires` (only when
  set) is the ability of the class the trainer wants known first (Greater Blessing of Kings needs Blessing of Kings);
  the Hero's selector enforces it.
- Class Advancement UI H3 (ability points, `.agents/plans/classless-ui/classless-ui.H3-DESIGN.md`): `category` (0 Core,
  1 Buff, 2 Utility, 3 Cooldown, 4 Defensive, 5 Mobility, 6 Flavor, 7 Free), `cost` (points of the purchase: ability
  points, flavor points for Flavor, 0 for Free) and `package` (only when set) come from the hand-maintained
  `lib/hero_ability_points_data.py` through `lib/hero_abilities.Economy`. `CLASS_ADVANCEMENT_CATEGORIES[n]` is the
  category name, `CLASS_ADVANCEMENT_PACKAGES[id]` = `{ name, category, cost, class, members }` (class = file token;
  `members` = the spell ids of the package's `hero_ability` rows, by level, talents last, then id: `package_members`,
  so Runeforging 53428, which has no ability line, is listed). `replacedBy` (only when set, 147A) is the talent of the
  talent ability that takes the ability away (Legion's Call: Inferno, Ritual of Doom). Caps and the point formula are
  server values sent over the protocol, not data.

The file is deterministic (LF, integers only): a rerun with unchanged data writes nothing.
`lib/test_class_advancement.py` checks the table.

Classless Hero HC6 (decision 50A): the same table also writes the Hero's ability list, with `lib/hero_abilities.py`:

- `source/world/hero_abilities.json` (`--hero-json`), the rows `source/world/hero_abilities.py` declares as Hero-only
  `SkillLineAbility` rows (generate.py then writes the overlay and patch-Z), plus a line row for each hidden spell two
  talent abilities share (150A, `hero_abilities.line_rows`);
- `data/sql/updates/pending_db_world/rev_classless_hero_ability_points.sql` (`--hero-sql`), the world table
  `hero_ability` the server validates a learn against, with the H3 economy columns (category, cost, package, talent).
  It drops and recreates the table, so it supersedes the applied HC6 file `rev_classless_hero_abilities.sql` (left
  as it shipped). After this file has shipped, give the next change a new name and make it the `HERO_SQL_PATH`
  default (an applied update is never edited).

Run order after a class, talent or trainer change: this script, then generate.py (the JSON feeds it).

    python3 write_class_advancement.py [--check] [--out PATH] [--hero-json PATH] [--hero-sql PATH] [--report]

It loads the whole DSL (about 30 to 80 s, the replays are cached under `var/dbc-tools-cache/`), so it needs the
stock DBCs in `var/extractors/dbc` like `generate.py` does.
"""

from __future__ import annotations

import argparse
import sys
import time
from collections.abc import Iterable, Mapping
from dataclasses import dataclass, field
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from bootstrap import load_spell_ranks_chains  # noqa: E402
from lib import build, dbcfmt, hero_abilities, source, spell_tables, sqlcorpus, state, superseded_ranks  # noqa: E402
from lib import trainer_pricing, trainer_state  # noqa: E402
from lib.dsl import registry as dsl_registry  # noqa: E402
from lib.lazy import Lazy  # noqa: E402

REPO_ROOT = TOOL_ROOT.parent.parent
SOURCE_DIR = TOOL_ROOT / "source"
CACHE_DIR = REPO_ROOT / "var" / "dbc-tools-cache"
OUT_PATH = REPO_ROOT / "client" / "ui-overrides" / "Interface" / "FrameXML" / "ClassAdvancementData.lua"
# Classless Hero HC6 (decision 50A): the same table, as the server's ability list and the Hero's spellbook rows.
HERO_JSON_PATH = SOURCE_DIR / "world" / "hero_abilities.json"
# H3: a new file (the HC6 rev_classless_hero_abilities.sql has shipped); it drops and recreates the table.
HERO_SQL_PATH = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world" / "rev_classless_hero_ability_points.sql"

RETIRED_TAB_ID = 60800

# (class file token, ChrClasses id) in the order the window lists them.
CLASSES = (
    ("WARRIOR", 1), ("PALADIN", 2), ("HUNTER", 3), ("ROGUE", 4), ("PRIEST", 5),
    ("DEATHKNIGHT", 6), ("SHAMAN", 7), ("MAGE", 8), ("WARLOCK", 9), ("DRUID", 11),
)
CLASS_BY_ID = {class_id: token for token, class_id in CLASSES}

# TalentTab id -> SkillLine id of the spec (SkillLine.dbc category 7). Nothing in the DBCs links the two.
# The window has no General strip (user 2026-11-13): an ability with no SkillLineAbility row on a spec line goes to
# the spec named here (class token, spell -> spec SkillLine) or is left out. Parry and Dual Wield are the other
# section-0 candidates; they are weapon proficiencies like the ones `ability_exclusion` drops, so they are left out.
SECTION_OVERRIDES = {
    ("ROGUE", 1804): 39,  # Pick Lock -> Subtlety
}

SPEC_SKILL_LINES = {
    161: 26, 164: 256, 163: 257,        # Warrior: Arms, Fury, Protection
    382: 594, 383: 267, 381: 184,       # Paladin: Holy, Protection, Retribution
    361: 50, 363: 163, 362: 51,         # Hunter: Beast Mastery, Marksmanship, Survival
    182: 253, 181: 38, 183: 39,         # Rogue: Assassination, Combat, Subtlety
    201: 613, 202: 56, 203: 78,         # Priest: Discipline, Holy, Shadow
    398: 770, 399: 771, 400: 772,       # Death Knight: Blood, Frost, Unholy
    261: 375, 263: 373, 262: 374,       # Shaman: Elemental, Enhancement, Restoration
    81: 237, 41: 8, 61: 6,              # Mage: Arcane, Fire, Frost
    302: 355, 303: 354, 301: 593,       # Warlock: Affliction, Demonology, Destruction
    283: 574, 281: 134, 282: 573,       # Druid: Balance, Feral Combat, Restoration
}

# SpellIcon.dbc ID -> texture path of every talent tab icon (the stock rows; the client cannot look up another
# class's tab icon, so the table carries the path). The tracked `DBFilesClient/SpellIcon.dbc` working copy is not
# readable (its record ids are corrupt from the 1,700th row on), so the paths are listed here; a tab on another
# SpellIconID stops the script until the id is added.
TAB_ICON_PATHS = {
    13: "Interface\\Icons\\Spell_Nature_MagicImmunity",
    19: "Interface\\Icons\\Spell_Nature_LightningShield",
    62: "Interface\\Icons\\Spell_Nature_Lightning",
    70: "Interface\\Icons\\Spell_Holy_HolyBolt",
    88: "Interface\\Icons\\Spell_Shadow_DeathCoil",
    90: "Interface\\Icons\\Spell_Shadow_Metamorphosis",
    107: "Interface\\Icons\\Ability_Racial_BearForm",
    125: "Interface\\Icons\\Spell_Holy_MagicalSentry",
    126: "Interface\\Icons\\Ability_Marksmanship",
    183: "Interface\\Icons\\Spell_Fire_FireBolt02",
    188: "Interface\\Icons\\Spell_Frost_FrostBolt02",
    225: "Interface\\Icons\\Spell_Nature_StarFall",
    234: "Interface\\Icons\\Spell_Shadow_ShadowWordPain",
    243: "Interface\\Icons\\Ability_BackStab",
    250: "Interface\\Icons\\Ability_Stealth",
    255: "Interface\\Icons\\Ability_Hunter_BeastTaming",
    257: "Interface\\Icons\\Ability_Hunter_SwiftStrike",
    291: "Interface\\Icons\\Spell_Holy_DevotionAura",
    514: "Interface\\Icons\\Ability_Rogue_Eviscerate",
    547: "Interface\\Icons\\Spell_Shadow_RainOfFire",
    555: "Interface\\Icons\\Spell_Holy_AuraOfLight",
    561: "Interface\\Icons\\Ability_Warrior_InnerRage",
    685: "Interface\\Icons\\Spell_Holy_WordFortitude",
    962: "Interface\\Icons\\Spell_Nature_HealingTouch",
    1463: "Interface\\Icons\\INV_Shield_06",
    2632: "Interface\\Icons\\Spell_Deathknight_FrostPresence",
    2633: "Interface\\Icons\\Spell_Deathknight_UnholyPresence",
    2636: "Interface\\Icons\\Spell_Deathknight_BloodPresence",
    2873: "Interface\\Icons\\Spell_Holy_GuardianSpirit",
}

SPELL_ATTR0_PASSIVE = 0x00000040
SPELL_ATTR0_DO_NOT_DISPLAY = 0x00000080
SPELL_EFFECT_LEARN_SPELL = 36
SPELL_EFFECT_LANGUAGE = 39
SPELL_EFFECT_TRADE_SKILL = 47
SPELL_EFFECT_PROFICIENCY = 60
SPELL_EFFECT_SKILL = 118
SPELL_EFFECT_APPLY_AURA = 6
SPELL_AURA_MOUNTED = 78

# Playable race bits of a race mask (1 << raceId - 1): Human .. Troll, Blood Elf, Draenei (no Goblin / Worgen).
PLAYABLE_RACES = 0x6FF

LEARNED_ON_SKILL_VALUE = 1
LEARNED_ON_SKILL_LEARN = 2
TRAINER_TYPE_CLASS = 0
TRAINER_COLUMNS = ("Id", "Type", "Requirement", "Greeting", "VerifiedBuild")
SPELL_RANKS_COLUMNS = ("first_spell_id", "spell_id", "rank")


class DataError(ValueError):
    """An input the table cannot be built from (a missing stock file, a class without three tabs, ...)."""


@dataclass
class Inputs:
    """Everything `build_table` reads, as plain dicts (so the tests can hand it fixtures).

    `spells` / `slas` are Spell.dbc / SkillLineAbility.dbc rows by id; `talents` / `tabs` the final rows; `skill_lines`
    SkillLine.dbc rows; `trainer_rows` the `trainer_spell` rows (TrainerId, SpellId) -> row; `class_trainers`
    class id -> in-use trainer ids; `chains` first_spell_id -> [(spell_id, rank)]; `superseded` the stock ranks a
    single-rank survivor replaced; `spell_icons` SpellIcon ID -> texture path (the tab icons)."""

    talents: dict[int, dict]
    tabs: dict[int, dict]
    spells: dict[int, dict]
    slas: dict[int, dict]
    skill_lines: dict[int, dict]
    trainer_rows: dict[tuple[int, int], dict]
    class_trainers: dict[int, set[int]]
    chains: dict[int, list[tuple[int, int]]]
    superseded: dict[int, int] = field(default_factory=dict)
    spell_icons: dict[int, str] = field(default_factory=dict)  # SpellIcon.dbc ID -> texture path
    class_tokens: dict[int, str] = field(default_factory=dict)  # ChrClasses id -> Filename, for the check below


# --- loading -------------------------------------------------------------------------------------------------------


class _NoReuse:
    """`build.build_spell_row` wants a ReuseContext only to turn friendly units into cast time / duration / range /
    radius indices; the table reads none of them."""

    def cast_time_index(self, *_args) -> int:
        return 0

    range_index = duration_index = radius_index = cast_time_index


def _merge_declared(base: dict[int, dict], entries: list[dict], builder) -> dict[int, dict]:
    out = dict(base)
    for entry in entries:
        row = builder(entry)
        out[int(row["ID"])] = row
    return out


def load_inputs(progress=lambda _label: None) -> Inputs:
    """Loads the DSL like `generate.py --check` does (every class, no `only=`) and the replayed world state. Needs an
    active `sqlcorpus` (the caller's `with`)."""
    ids_cfg = source.load_ids(SOURCE_DIR / "ids.yaml")
    spell_entries = source.load_spells_csv(SOURCE_DIR / "spells")
    talents = source.load_talents_yaml(SOURCE_DIR / "talents")
    trainer_index = trainer_state.load_trainer_index()
    spell_table_index = spell_tables.load_spell_table_index()
    existing_talents = state.load_existing_rows(dbcfmt.TALENT)
    sla_cache: dict[str, dict[int, dict]] = {}

    def live_skilllineabilities() -> dict[int, dict]:
        if "rows" not in sla_cache:
            sla_cache["rows"] = state.load_existing_rows(dbcfmt.SKILLLINEABILITY)
        return sla_cache["rows"]

    live_data = spell_tables.dsl_live_data(
        existing_talents, Lazy(spell_tables.load_live_item_template_rows), live_skilllineabilities,
        lambda: state.load_stock_rows(dbcfmt.CHRCLASSES), lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY),
        lambda: state.load_stock_rows(dbcfmt.SKILLLINE), **spell_tables.stock_enchant_loaders(),
        **spell_tables.class_table_loaders(spell_table_index),
    )
    progress("loaded the live state the declarations validate against")
    dsl = dsl_registry.load_classes_dir(
        SOURCE_DIR / "classes", ids_cfg=ids_cfg, trainer_index=trainer_index,
        existing_group_ids={key[0] for key in spell_table_index.live_keys("spell_group")},
        shapeshift_index=Lazy(lambda: state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM)),
        existing_creature_rows=Lazy(lambda: {
            int(r["entry"]): r for r in spell_tables.load_creature_table_index().live_rows("creature_template")
        }),
        creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
        creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data=live_data,
    )
    progress(f"loaded source/classes ({sum(len(v) for v in dsl.values())} entries)")
    for key in ("tabs", "talents", "skill_line_abilities"):  # generate._merge_dsl_sources, minus the CSV overlap check
        seen = {e["id"] for e in talents[key]}
        clash = [e["id"] for e in dsl[key] if e["id"] in seen]
        if clash:
            raise DataError(f"{key} entries {clash} are in source/talents/*.yaml and in source/classes")
        talents[key].extend(dsl[key])
    spell_ids = {e["id"] for e in spell_entries}
    clash = [e["id"] for e in dsl["spells"] if e["id"] in spell_ids]
    if clash:
        raise DataError(f"spells {clash[:5]} are in source/spells/*.csv and in source/classes")
    spell_entries.extend(dsl["spells"])

    stock_spells = state.load_stock_rows(dbcfmt.SPELL)
    if not stock_spells:
        raise DataError(f"no stock Spell.dbc in {state.BASE_DBC_DIR} (copy it from the client, see README.md)")
    reuse = _NoReuse()
    spells = _merge_declared(stock_spells, spell_entries, lambda e: build.build_spell_row(e, reuse))
    final_talents = _merge_declared(state.load_stock_rows(dbcfmt.TALENT), talents["talents"], build.build_talent_row)
    final_tabs = _merge_declared(state.load_stock_rows(dbcfmt.TALENTTAB), talents["tabs"], build.build_talenttab_row)
    slas = _merge_declared(
        state.load_stock_rows(dbcfmt.SKILLLINEABILITY), talents["skill_line_abilities"],
        build.build_skilllineability_row,
    )
    skill_lines = state.load_stock_rows(dbcfmt.SKILLLINE)
    progress("built the talent, spell and skill line views")

    removed = {(int(r["TrainerId"]), int(r["SpellId"])) for r in dsl["trainer_removals"]}
    trainer_rows = trainer_pricing.replay_trainer_spells()
    for row in dsl["trainer_spells"]:
        trainer_rows[(int(row["TrainerId"]), int(row["SpellId"]))] = row
    trainer_rows = {key: row for key, row in trainer_rows.items() if key not in removed}
    class_trainers: dict[int, set[int]] = {}
    for row in trainer_state.load_replayed_table_rows("trainer", TRAINER_COLUMNS, ("Id",), fill_missing=True):
        if int(row["Type"]) == TRAINER_TYPE_CLASS and not trainer_index.trainer_problems(int(row["Id"])):
            class_trainers.setdefault(int(row["Requirement"]), set()).add(int(row["Id"]))

    unranked = {int(r["spell_id"]) for r in dsl["spell_rank_removals"]}
    chains: dict[int, list[tuple[int, int]]] = {}
    for row in trainer_state.load_replayed_table_rows(
        "spell_ranks", SPELL_RANKS_COLUMNS, ("first_spell_id", "spell_id"),
    ):
        if int(row["spell_id"]) not in unranked:
            chains.setdefault(int(row["first_spell_id"]), []).append((int(row["spell_id"]), int(row["rank"])))
    progress("replayed trainer_spell, trainer and spell_ranks")
    return Inputs(
        talents=final_talents, tabs=final_tabs, spells=spells, slas=slas, skill_lines=skill_lines,
        trainer_rows=trainer_rows, class_trainers=class_trainers, chains=chains,
        superseded=superseded_ranks.superseded_ranks(
            load_spell_ranks_chains(), superseded_ranks.survivor_ids(spell_entries),
        ),
        spell_icons=dict(TAB_ICON_PATHS),
        class_tokens={cid: str(r["Filename"]).upper() for cid, r in state.load_stock_rows(dbcfmt.CHRCLASSES).items()},
    )


# --- the table -----------------------------------------------------------------------------------------------------

_NON_ABILITY_EFFECTS = frozenset({
    25,                          # WEAPON (weapon proficiency)
    26,                          # DEFENSE (the Defense skill)
    SPELL_EFFECT_LANGUAGE,
    44,                          # SKILL_STEP
    SPELL_EFFECT_TRADE_SKILL,
    SPELL_EFFECT_PROFICIENCY,
    SPELL_EFFECT_SKILL,
})


def _effects(row: dict) -> list[tuple[int, int, int]]:
    """(effect type, aura, trigger spell) of the row's used effect slots."""
    return [
        (int(row[f"Effect_{n}"]), int(row[f"EffectAura_{n}"]), int(row[f"EffectTriggerSpell_{n}"]))
        for n in (1, 2, 3) if int(row[f"Effect_{n}"])
    ]


MAX_LEARN_DEPTH = 4  # HeroAbilities.cpp MAX_LEARN_DEPTH: Metamorphosis 59672 -> 59673 -> Immolation Aura 50589


def learned_leaves(spells: Mapping[int, dict], spell: int, depth: int = 0) -> list[int]:
    """What the LEARN_SPELL effects of `spell` teach, as `HeroAbilities.cpp` `CollectTaught` reads them: a taught spell
    that teaches nothing itself, through nested learn spells at most MAX_LEARN_DEPTH deep, once each in order. A spell
    missing from `spells` is skipped."""
    leaves: list[int] = []
    row = spells.get(spell)
    for kind, _aura, trigger in _effects(row) if row else ():
        taught = spells.get(trigger)
        if kind != SPELL_EFFECT_LEARN_SPELL or taught is None:
            continue
        if any(k == SPELL_EFFECT_LEARN_SPELL for k, _a, _t in _effects(taught)):
            nested = learned_leaves(spells, trigger, depth + 1) if depth < MAX_LEARN_DEPTH else []
            leaves += [leaf for leaf in nested if leaf not in leaves]
        elif trigger not in leaves:
            leaves.append(trigger)
    return leaves


def talent_teaches(spells: Mapping[int, dict], rank_spell: int) -> list[int]:
    """What buying a talent ability whose first rank is `rank_spell` teaches (`HeroAbilities.cpp` `TalentSpells`, its
    row aside): the leaves of a LEARN_SPELL rank (hidden siblings included), else the rank spell itself."""
    return learned_leaves(spells, rank_spell) or ([rank_spell] if rank_spell in spells else [])


def talent_spells(inp: Inputs, talent_ids: Iterable[int]) -> dict[int, list[int]]:
    """`talent_teaches` of each talent's first rank (the server reads `RankID[0]`), by talent id."""
    return {
        talent_id: talent_teaches(inp.spells, int(inp.talents[talent_id].get("SpellRank_1", 0)))
        for talent_id in talent_ids if talent_id in inp.talents
    }


def is_passive(row: dict) -> bool:
    return bool(int(row["Attributes"]) & SPELL_ATTR0_PASSIVE)


def ability_exclusion(row: dict) -> str | None:
    """Why a spell is not a class ability the window lists, or None. Hidden helpers, proficiencies and skills,
    languages, professions and mounts."""
    if int(row["Attributes"]) & SPELL_ATTR0_DO_NOT_DISPLAY:
        return "hidden"
    effects = _effects(row)
    if effects and all(kind in _NON_ABILITY_EFFECTS for kind, _aura, _trigger in effects):
        return "proficiency, skill, language or profession"
    if any(aura == SPELL_AURA_MOUNTED for _kind, aura, _trigger in effects):
        return "mount"
    return None


@dataclass
class Dropped:
    """A candidate a rule left out, for `--report`."""

    cls: str
    spell: int
    name: str
    how: str
    reason: str


@dataclass
class Result:
    table: dict[str, dict]
    dropped: list[Dropped] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)


class _Chains:
    """Rank chains: any rank id -> the chain's highest-rank spell that exists."""

    def __init__(self, chains: dict[int, list[tuple[int, int]]], spells: dict[int, dict]):
        self.members: dict[int, list[int]] = {}  # any member -> every member, lowest rank first
        self.top: dict[int, int] = {}
        for first, ranks in chains.items():
            ordered = [spell for spell, _rank in sorted(ranks, key=lambda item: (item[1], item[0]))]
            ordered = [spell for spell in ordered if spell in spells]
            if not ordered:
                continue
            for spell in ordered:
                self.members[spell] = ordered
                self.top[spell] = ordered[-1]

    def top_of(self, spell: int) -> int:
        return self.top.get(spell, spell)

    def family(self, spell: int) -> list[int]:
        return self.members.get(spell, [spell])


def spec_tabs(inp: Inputs, class_id: int) -> list[dict]:
    """The class's three player tabs, in TalentTab OrderIndex order."""
    mask = 1 << (class_id - 1)
    tabs = [
        row for row in inp.tabs.values()
        if int(row["ID"]) != RETIRED_TAB_ID and int(row["ClassMask"]) & mask and not int(row["PetTalentMask"])
    ]
    tabs.sort(key=lambda row: (int(row["OrderIndex"]), int(row["ID"])))
    return tabs


def tab_entry(inp: Inputs, row: dict) -> dict:
    tab_id = int(row["ID"])
    if tab_id not in SPEC_SKILL_LINES:
        raise DataError(f"talent tab {tab_id} ({row['Name_Lang_enUS']}) has no entry in SPEC_SKILL_LINES")
    skill_line = SPEC_SKILL_LINES[tab_id]
    if skill_line not in inp.skill_lines:
        raise DataError(f"SPEC_SKILL_LINES: skill line {skill_line} (tab {tab_id}) is not in SkillLine.dbc")
    talents = []
    for talent in inp.talents.values():
        if int(talent["TabID"]) != tab_id:
            continue
        ranks = [int(talent[f"SpellRank_{n}"]) for n in range(1, 10)]
        while ranks and not ranks[-1]:
            ranks.pop()
        if int(talent["PrereqTalent_2"]) or int(talent["PrereqTalent_3"]):
            raise DataError(f"talent {talent['ID']} has more than one prerequisite, which the table cannot hold")
        entry = {"id": int(talent["ID"]), "row": int(talent["TierID"]), "col": int(talent["ColumnIndex"]),
                 "ranks": ranks}
        if int(talent["PrereqTalent_1"]):
            entry["req"] = int(talent["PrereqTalent_1"])
            entry["reqRank"] = int(talent["PrereqRank_1"]) + 1  # the DBC stores the rank 0-based
        talents.append(entry)
    talents.sort(key=lambda t: (t["row"], t["col"], t["id"]))
    icon_id = int(row["SpellIconID"])
    if icon_id not in inp.spell_icons:
        raise DataError(
            f"talent tab {tab_id} ({row['Name_Lang_enUS']}): SpellIconID {icon_id} has no entry in TAB_ICON_PATHS"
        )
    return {"id": tab_id, "name": str(row["Name_Lang_enUS"]), "art": str(row["BackgroundFile"]),
            "skillLine": skill_line, "icon": inp.spell_icons[icon_id], "talents": talents}


def _spell_name(inp: Inputs, spell: int) -> str:
    row = inp.spells.get(spell)
    return str(row["Name_Lang_enUS"]) if row else ""


def class_abilities(inp: Inputs, class_id: int, tabs: list[dict], chains: _Chains, result: Result) -> list[dict]:
    """The class's ability entries (unsorted), appending every candidate a rule left out to `result.dropped`."""
    token = CLASS_BY_ID[class_id]
    mask = 1 << (class_id - 1)
    line_section = {tab["skillLine"]: index for index, tab in enumerate(tabs, start=1)}
    found: dict[int, dict] = {}  # ability (top rank id) -> entry
    sla_by_spell: dict[int, list[dict]] = {}
    for row in inp.slas.values():
        sla_by_spell.setdefault(int(row["Spell"]), []).append(row)

    def drop(spell: int, how: str, reason: str) -> None:
        result.dropped.append(Dropped(token, spell, _spell_name(inp, spell), how, reason))

    def section_of(spell: int) -> int:
        """The tab whose skill line carries a SkillLineAbility row of the spell (or of one of its ranks)."""
        lines = sorted(
            (int(row["ID"]), int(row["SkillLine"]))
            for member in chains.family(spell) for row in sla_by_spell.get(member, ())
            if int(row["SkillLine"]) in line_section and int(row["ClassMask"]) in (0, mask)
        )
        return line_section[lines[0][1]] if lines else 0

    def races_of(spell: int) -> int:
        """The OR of the RaceMask of the spell's skill line rows on the class's spec lines, or 0 when it is open to
        every race of the class: no such row, a row with no race mask, or a mask that covers every playable race."""
        masks = [
            int(row["RaceMask"]) for member in chains.family(spell) for row in sla_by_spell.get(member, ())
            if int(row["SkillLine"]) in line_section and int(row["ClassMask"]) in (0, mask)
        ]
        if not masks or not all(masks):
            return 0
        combined = 0
        for race_mask in masks:
            combined |= race_mask
        return 0 if combined & PLAYABLE_RACES == PLAYABLE_RACES else combined

    def accept(spell: int, how: str, **fields) -> None:
        """Adds `spell` (any rank) as an ability unless a rule drops it or an earlier source already has it."""
        if spell in inp.superseded and how != "trainer":  # a trainer that still teaches a rank is the truth
            drop(spell, how, f"rank replaced by single-rank survivor {inp.superseded[spell]}")
            return
        top = chains.top_of(spell)
        row = inp.spells.get(top)
        if row is None:
            drop(spell, how, "no such spell")
            return
        reason = ability_exclusion(row)
        if reason is None and how == "talent" and is_passive(row):
            reason = "passive"
        if reason:
            drop(top, how, reason)
            return
        if top in found:
            known = found[top]
            if known["how"] != how:
                result.notes.append(
                    f"{token} {top} {_spell_name(inp, top)}: also {how} (kept as {known['how']})"
                )
            elif how == "talent" and fields["talent"] != known["talent"]:
                result.notes.append(
                    f"{token} {top} {_spell_name(inp, top)}: also granted by talent {fields['talent']} "
                    f"(kept talent {known['talent']})"
                )
            elif how == "trainer" and fields["level"] < known["level"]:
                known["level"] = fields["level"]
            return
        found[top] = {"spell": top, "how": how, **fields}

    # What each talent of the class teaches when bought (H3). A spell two talents teach (Immolation Aura 50589:
    # Dark Apotheosis teaches it, Metamorphosis through 59673) belongs to neither purchase: it gets no row, so knowing
    # it never reads as owning the other talent's purchase, and the server keeps it while either is owned.
    teaches = talent_spells(inp, [talent["id"] for tab in tabs for talent in tab["talents"]])

    # talents first: they win over a trainer or start row of the same spell
    for tab in tabs:
        section = line_section[tab["skillLine"]]
        for talent in tab["talents"]:
            for rank_spell in talent["ranks"]:
                row = inp.spells.get(rank_spell)
                if row is None:
                    continue
                taught = [trigger for kind, _aura, trigger in _effects(row) if kind == SPELL_EFFECT_LEARN_SPELL]
                if taught:
                    for spell in taught:
                        others = [t for t, spells in teaches.items() if t != talent["id"] and spell in spells]
                        if others:
                            drop(spell, "talent", f"also taught by talent {others[0]}: a hidden spell of both "
                                                  f"purchases, not a row")
                            continue
                        accept(spell, "talent", section=section, talent=talent["id"])
                elif int(inp.talents[talent["id"]]["Flags"]) and not is_passive(row):
                    accept(rank_spell, "talent", section=section, talent=talent["id"])

    start_levels: dict[int, int] = {}
    start_superseded: dict[int, int] = {}
    for sla in inp.slas.values():
        if (
            int(sla["SkillLine"]) in line_section and int(sla["ClassMask"]) in (0, mask)
            and int(sla["AcquireMethod"]) in (LEARNED_ON_SKILL_VALUE, LEARNED_ON_SKILL_LEARN)
        ):
            spell = int(sla["Spell"])
            rank = int(sla["MinSkillLineRank"])
            level = max(1, -(-rank // 5)) if int(sla["AcquireMethod"]) == LEARNED_ON_SKILL_VALUE else 1
            start_levels[spell] = min(level, start_levels.get(spell, level))
            if int(sla["SupercededBySpell"]) and int(sla["SupercededBySpell"]) != spell:
                start_superseded[chains.top_of(spell)] = int(sla["SupercededBySpell"])
    for spell, level in sorted(start_levels.items()):
        accept(spell, "start", section=section_of(spell), level=level)

    trainers = inp.class_trainers.get(class_id, set())
    levels: dict[int, int] = {}
    for (trainer_id, spell), row in inp.trainer_rows.items():
        if trainer_id in trainers:
            levels[spell] = min(int(row["ReqLevel"]), levels.get(spell, 255))
    by_top: dict[int, int] = {}  # lowest level over the chain, keyed by its top
    for spell, level in levels.items():
        by_top[chains.top_of(spell)] = min(level, by_top.get(chains.top_of(spell), 255))
    for spell, level in sorted(levels.items()):
        top = chains.top_of(spell)
        accept(spell, "trainer", section=section_of(top), level=by_top[top])

    # The trainer's ReqAbility (a spell the trainer wants known first) that is another ability of the class, as
    # the ability in the table that stands for the required chain: Greater Blessing of Might needs Blessing of Might.
    requires: dict[int, int] = {}
    for (trainer_id, spell), row in sorted(inp.trainer_rows.items(), key=lambda item: item[0][1]):
        if trainer_id not in trainers:
            continue
        top = chains.top_of(spell)
        for column in ("ReqAbility1", "ReqAbility2", "ReqAbility3"):
            required = int(row.get(column, 0))
            # a ruled-out rank chain leaves a single-rank survivor that is not always the chain's top, so look at
            # every member
            for member in chains.family(required) if required else ():
                if top in found and member in found and member != top and chains.top_of(member) != top:
                    requires.setdefault(top, member)

    entries = []
    for top, entry in found.items():
        if top in requires:
            entry["requires"] = requires[top]
        if entry["section"] == 0 and (token, top) in SECTION_OVERRIDES:
            entry["section"] = line_section[SECTION_OVERRIDES[(token, top)]]
        if entry["how"] == "start" and start_superseded.get(top) in found:
            drop(top, "start", f"SkillLineAbility says it is superseded by {start_superseded[top]}")
        elif entry["section"] == 0:
            drop(top, entry["how"], "no spec skill line (no General strip, SECTION_OVERRIDES)")
        else:
            if is_passive(inp.spells[top]):
                entry["passive"] = 1
            races = races_of(top)
            if races:
                entry["races"] = races
            entries.append(entry)
    return entries


def sort_key(inp: Inputs, entry: dict) -> tuple:
    """Section, then level (talent abilities last within a section), then name, then spell id."""
    level = entry.get("level")
    return (entry["section"], 1 if level is None else 0, level or 0, _spell_name(inp, entry["spell"]).lower(),
            entry["spell"])


def add_points(abilities: list[dict], economy: hero_abilities.Economy | None = None) -> None:
    """Adds the H3 economy (`category`, `cost`, `package` when set) to each ability `economy` classifies (default
    `hero_abilities.ECONOMY`); an unclassified one is left without them (`check_points` refuses the write)."""
    economy = economy or hero_abilities.ECONOMY
    for ability in abilities:
        points = economy.points_of(ability["spell"])
        if points["category"] is None:
            continue
        ability["category"] = points["category"]
        ability["cost"] = points["cost"]
        if points["package"]:
            ability["package"] = points["package"]
        if economy.replaced_by.get(ability["spell"]):
            ability["replacedBy"] = economy.replaced_by[ability["spell"]]


def build_table(inp: Inputs) -> Result:
    """The whole table from `inp` (pure: no file or SQL access)."""
    for class_id, token in CLASS_BY_ID.items():
        if inp.class_tokens and inp.class_tokens.get(class_id) != token:
            raise DataError(f"ChrClasses {class_id} is {inp.class_tokens.get(class_id)!r}, expected {token!r}")
    chains = _Chains(inp.chains, inp.spells)
    result = Result(table={})
    for token, class_id in CLASSES:
        tab_rows = spec_tabs(inp, class_id)
        if len(tab_rows) != 3:
            raise DataError(f"{token} has {len(tab_rows)} player talent tabs ({[r['ID'] for r in tab_rows]}), not 3")
        tabs = [tab_entry(inp, row) for row in tab_rows]
        abilities = class_abilities(inp, class_id, tabs, chains, result)
        abilities.sort(key=lambda entry: sort_key(inp, entry))
        add_points(abilities)
        result.table[token] = {"classId": class_id, "tabs": tabs, "abilities": abilities}
    return result


# --- output --------------------------------------------------------------------------------------------------------

HEADER = (
    "-- Generated by apps/dbc-tools/write_class_advancement.py from the talent and spell declarations in\n"
    "-- apps/dbc-tools/source/classes over the stock DBCs, and the class trainers' trainer_spell rows. Do not edit.\n"
    "-- CLASS_ADVANCEMENT[class file token] = { classId, tabs = { { id, name, art, skillLine, icon, talents } x 3 },\n"
    "-- abilities = { { spell, section, level, how, talent, races, requires, passive, category, cost, package,\n"
    "-- replacedBy } } }\n"
    "-- for the class advancement window (.agents/plans/classless-ui/classless-ui.PLAN.md, section 4).\n"
    "-- H3 ability points (classless-ui.H3-DESIGN.md), from apps/dbc-tools/lib/hero_ability_points_data.py:\n"
    "-- category indexes CLASS_ADVANCEMENT_CATEGORIES; cost is the points of the purchase (ability points, flavor\n"
    "-- points for Flavor, 0 for Free), the same on every package member; package indexes\n"
    "-- CLASS_ADVANCEMENT_PACKAGES[id] = { name, category, cost, class (file token), members } (members: the spell\n"
    "-- ids of the package's hero_ability rows by level, talents last, then id; a member may have no ability line).\n"
    "-- replacedBy: the talent of the talent ability that takes the ability away while it is held (147A).\n"
    "-- Caps and the point formula come from the server.\n"
)
_LUA_ESCAPES = {"\\": "\\\\", '"': '\\"', "\n": "\\n", "\r": "\\r", "\t": "\\t"}


def lua_string(text: str) -> str:
    """`text` as a double-quoted Lua string literal: backslash, quote and control characters escaped, anything else
    (UTF-8 included) as is."""
    out = []
    for ch in text:
        if ch in _LUA_ESCAPES:
            out.append(_LUA_ESCAPES[ch])
        elif ord(ch) < 0x20 or ord(ch) == 0x7F:
            out.append(f"\\{ord(ch):03d}")
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def _talent_line(talent: dict) -> str:
    parts = [f"id = {talent['id']}", f"row = {talent['row']}", f"col = {talent['col']}",
             "ranks = { " + ", ".join(str(r) for r in talent["ranks"]) + " }"]
    if "req" in talent:
        parts += [f"req = {talent['req']}", f"reqRank = {talent['reqRank']}"]
    return "{ " + ", ".join(parts) + " }"


def _ability_parts(ability: dict) -> list[str]:
    parts = [f"spell = {ability['spell']}", f"section = {ability['section']}"]
    if "level" in ability:
        parts.append(f"level = {ability['level']}")
    parts.append(f"how = {lua_string(ability['how'])}")
    if "talent" in ability:
        parts.append(f"talent = {ability['talent']}")
    if "races" in ability:
        parts.append(f"races = {ability['races']}")
    if "requires" in ability:
        parts.append(f"requires = {ability['requires']}")
    if "passive" in ability:
        parts.append("passive = 1")
    if "category" in ability:
        parts += [f"category = {ability['category']}", f"cost = {ability['cost']}"]
    if "package" in ability:
        parts.append(f"package = {ability['package']}")
    if "replacedBy" in ability:
        parts.append(f"replacedBy = {ability['replacedBy']}")
    return parts


LINE_LIMIT = 120


def _ability_lines(ability: dict, indent: str = "      ") -> list[str]:
    """`{ ... },` on one line, or wrapped at a field boundary (continuation indented two more) past LINE_LIMIT."""
    parts = _ability_parts(ability)
    lines = [indent + "{ " + parts[0]]
    for part in parts[1:]:
        if len(lines[-1]) + len(", " + part) + len(" },") > LINE_LIMIT:
            lines[-1] += ","
            lines.append(indent + "  " + part)
        else:
            lines[-1] += ", " + part
    lines[-1] += " },"
    return lines


def package_members(rows: list[dict], package_id: int) -> list[int]:
    """The spells of the `hero_ability` rows in package `package_id` (WP2b): trainer and start rows by level, then
    talent rows (level 0), each by spell id. Rows only, so a member with no ability line (Runeforging 53428) is in."""
    members = [row for row in rows if row.get("package") == package_id]
    members.sort(key=lambda row: (row["kind"] == hero_abilities.KIND_CODES["talent"], row["level"], row["spell"]))
    return [row["spell"] for row in members]


def _members_lines(members: list[int], indent: str = "    ") -> list[str]:
    """`members = { ... } },` wrapped at an id boundary past LINE_LIMIT (continuation indented two more)."""
    lines = [indent + "members = {"]
    for spell in members:
        part = f" {spell},"
        if len(lines[-1]) + len(part) + len(" } },") > LINE_LIMIT:
            lines.append(indent + " ")
        lines[-1] += part
    lines[-1] = lines[-1].rstrip(",") + " } },"
    return lines


def _economy_lines(economy: hero_abilities.Economy, rows: list[dict]) -> list[str]:
    lines = ["CLASS_ADVANCEMENT_CATEGORIES = {"]
    lines += [f"  [{index}] = {lua_string(name)}," for index, name in enumerate(hero_abilities.CATEGORY_NAMES)]
    lines += ["}", "CLASS_ADVANCEMENT_PACKAGES = {"]
    for p in economy.packages:
        lines.append(
            f"  [{p.id}] = {{ name = {lua_string(p.name)}, category = {p.category}, cost = {p.cost}, "
            f"class = {lua_string(CLASS_BY_ID[p.class_id])},"
        )
        lines += _members_lines(package_members(rows, p.id))
    lines.append("}")
    return lines


def render_lua(table: dict[str, dict], economy: hero_abilities.Economy | None = None) -> str:
    economy = economy or hero_abilities.ECONOMY
    tokens = [lua_string(token) for token, _ in CLASSES]
    lines = [
        HEADER + "CLASS_ADVANCEMENT_ORDER = {", "  " + ", ".join(tokens[:5]) + ",", "  " + ", ".join(tokens[5:]) + ",",
        "}", *_economy_lines(economy, hero_abilities.ability_rows(table, economy)), "CLASS_ADVANCEMENT = {",
    ]
    for token, _class_id in CLASSES:
        entry = table[token]
        lines += [f"  [{lua_string(token)}] = {{", f"    classId = {entry['classId']},", "    tabs = {"]
        for tab in entry["tabs"]:
            lines.append(
                f"      {{ id = {tab['id']}, name = {lua_string(tab['name'])}, art = {lua_string(tab['art'])}, "
                f"skillLine = {tab['skillLine']},"
            )
            lines.append(f"        icon = {lua_string(tab['icon'])},")
            lines.append("        talents = {")
            lines += [f"          {_talent_line(t)}," for t in tab["talents"]]
            lines.append("        } },")
        lines += ["    },", "    abilities = {"]
        for ability in entry["abilities"]:
            lines += _ability_lines(ability)
        lines += ["    },", "  },"]
    lines.append("}")
    return "\n".join(lines) + "\n"


def report_lines(result: Result) -> list[str]:
    """Per-class counts, the dropped candidates and the notes, for `--report`."""
    lines = ["class        talents/tab      abilities  section0  section1  section2  section3  trainer  start  talent"]
    for token, _class_id in CLASSES:
        entry = result.table[token]
        abilities = entry["abilities"]
        by_section = [sum(1 for a in abilities if a["section"] == s) for s in range(4)]
        by_how = [sum(1 for a in abilities if a["how"] == h) for h in ("trainer", "start", "talent")]
        lines.append(
            f"{token:<12} {'/'.join(str(len(t['talents'])) for t in entry['tabs']):<16} {len(abilities):>9}  "
            + "  ".join(f"{n:>8}" for n in by_section) + "  " + "  ".join(f"{n:>7}" for n in by_how)
        )
    lines.append("")
    lines.append(f"dropped candidates ({len(result.dropped)}):")
    lines += [f"  {d.cls:<11} {d.spell:>7} {d.name!r} ({d.how}): {d.reason}" for d in result.dropped]
    lines.append("")
    lines.append(f"notes ({len(result.notes)}):")
    lines += [f"  {n}" for n in result.notes]
    return lines


# --- entry point ---------------------------------------------------------------------------------------------------


def compute(progress=lambda _label: None) -> tuple[Result, Inputs]:
    """Loads everything and builds the table. Activates (and leaves active) a `sqlcorpus` over the cache directory."""
    import generate  # noqa: PLC0415 - heavy; only the cache version is wanted from it

    sqlcorpus.activate(CACHE_DIR, generate.cache_code_version())
    try:
        inp = load_inputs(progress)
        return build_table(inp), inp
    finally:
        sqlcorpus.deactivate()
        dsl_registry.stop_provenance()


def _write(path: Path, text: str, check: bool) -> bool:
    """True when `path` is stale. Writes it unless `check`."""
    stale = not path.is_file() or path.read_bytes() != text.encode("utf-8")
    if check:
        if stale:
            print(f"stale: {path}")
    elif stale:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(text.encode("utf-8"))
        print(f"wrote {path} ({len(text.encode('utf-8'))} bytes)")
    else:
        print(f"{path} is current")
    return stale


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--check", action="store_true", help="exit 1 if a file is stale, write nothing")
    parser.add_argument("--out", type=Path, default=OUT_PATH, help=f"output file (default: {OUT_PATH})")
    parser.add_argument("--hero-json", type=Path, default=HERO_JSON_PATH,
                        help=f"the Hero ability rows generate.py declares (default: {HERO_JSON_PATH})")
    parser.add_argument("--hero-sql", type=Path, default=HERO_SQL_PATH,
                        help=f"the hero_ability world table migration (default: {HERO_SQL_PATH})")
    parser.add_argument("--report", action="store_true", help="print per-class counts and every dropped candidate")
    args = parser.parse_args()
    start = time.monotonic()
    try:
        result, _inputs = compute(lambda label: print(f"[{time.monotonic() - start:6.1f}s] {label}", flush=True))
    except DataError as error:
        print(f"ERROR: {error}")
        return 1
    if args.report:
        print("\n".join(report_lines(result)))
    rows = hero_abilities.ability_rows(result.table)
    problems = hero_abilities.check_rows(rows)
    stock_spells = {
        int(sla["Spell"]) for sla in _inputs.slas.values() if not int(sla["ClassMask"]) & hero_abilities.HERO_CLASS_MASK
    }
    teaches = talent_spells(_inputs, {row["talent"] for row in rows})
    line_rows = hero_abilities.line_rows(rows, teaches)
    book_rows = hero_abilities.spellbook_rows(rows, line_rows)
    problems += hero_abilities.check_stock_rows(book_rows, stock_spells)
    problems += hero_abilities.check_points(rows)
    problems += hero_abilities.check_purchases(rows, teaches)
    problems += hero_abilities.check_line_rows(rows, teaches)
    if len(book_rows) > hero_abilities.SLA_ID_END - hero_abilities.SLA_ID_START + 1:
        problems.append(f"{len(book_rows)} spellbook rows do not fit the SkillLineAbility ids "
                        f"{hero_abilities.SLA_ID_START}-{hero_abilities.SLA_ID_END}")
    if problems:
        print("ERROR: the Hero ability list cannot ship:\n  " + "\n  ".join(problems))
        return 1
    stale = [
        _write(args.out, render_lua(result.table), args.check),
        _write(args.hero_json, hero_abilities.render_json(book_rows), args.check),
        _write(args.hero_sql, hero_abilities.render_sql(rows), args.check),
    ]
    return 1 if args.check and any(stale) else 0


if __name__ == "__main__":
    sys.exit(main())
