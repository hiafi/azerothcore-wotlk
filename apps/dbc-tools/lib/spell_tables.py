"""
Emission of the three plain world-DB spell tables a `source/classes/*` DSL
file can declare alongside a spell - `spell_script_names` (`scripted_by`),
`spell_bonus_data` (`bonus_coefficients`) and `spell_proc` (`procs_on`), all
in `lib/dsl/registry.py`. Before this, every one of them was a separate
hand-written migration next to the C++ it belongs to (see any
`data/sql/updates/db_world/2026_09_*.sql` from the Arcane Mage rework),
which is exactly the "declared in one place, wired in a second, forgot the
second" bug shape the DSL exists to close: a script name with no
`spell_script_names` row never runs and never logs; a custom spell with no
`spell_bonus_data` row silently gets the engine's cast-time-derived
coefficient instead of the one the design doc specifies.

Same mechanics as `trainer_spell`'s path in `generate.py`: each table's
declared rows are diffed against what's already live (a static scan of the
base dump + every migration, via `trainer_state.load_table_rows`) so a
rerun with unchanged source emits nothing, and what does change is rendered
with `sql_out.render_generic_table_block`'s DELETE-then-INSERT on the exact
key tuples. Inherits `load_table_rows`'s "union of INSERTs, no DELETE
replay" limitation - a row deleted by a later migration still reads as
live here, so it can only ever under-emit an unchanged row, never emit a
wrong one.
"""

from __future__ import annotations

import re
from collections.abc import Callable
from dataclasses import dataclass, field

from pathlib import Path

from . import dbcfmt, gt_class_rows, sql_dump, sql_out, sqlcorpus, trainer_state

# Column tuples mirror each table's CREATE TABLE in data/sql/base/db_world/,
# minus the synthetic "id" the registry adds for duplicate-declaration
# bookkeeping (see Registry's docstring).
SPELL_SCRIPT_NAMES_COLUMNS = ("spell_id", "ScriptName")
SPELL_BONUS_DATA_COLUMNS = ("entry", "direct_bonus", "dot_bonus", "ap_bonus", "ap_dot_bonus", "comments")
# Potency system (docs/potency-system.md, PLAN P1/P2): spell_potency_correction, the one
# hand-written CREATE TABLE this whole DSL is allowed (pending_db_world's P1 migration;
# `.agents/docs/systems/dbc-tools.md` - every other declared table here is otherwise generator-
# owned from day one). `cp_*` are reserved for P7's finishers, always 0 until then.
SPELL_POTENCY_CORRECTION_COLUMNS = (
    "spell_id", "effect_index", "correction_per_level", "breakpoint_level", "variance_pct",
    "cp_line", "cp_correction_per_level", "cp_ap", "comment",
)
SPELL_PROC_COLUMNS = (
    "SpellId", "SchoolMask", "SpellFamilyName", "SpellFamilyMask0", "SpellFamilyMask1",
    "SpellFamilyMask2", "ProcFlags", "SpellTypeMask", "SpellPhaseMask", "HitMask",
    "AttributesMask", "DisableEffectsMask", "ProcsPerMinute", "Chance", "Cooldown", "Charges",
)
# WP-T (.agents/plans/druid-rework/druid-rework.WP-T-HANDOFF.md, PLAN B11/§5.0): five more
# declared tables, same column-tuple-mirrors-CREATE-TABLE convention as the three above.
SPELL_LINKED_SPELL_COLUMNS = ("spell_trigger", "spell_effect", "type", "comment")
SPELL_GROUP_COLUMNS = ("id", "spell_id")
SPELL_GROUP_STACK_RULES_COLUMNS = ("group_id", "stack_rule", "description")
SPELL_CUSTOM_ATTR_COLUMNS = ("spell_id", "attributes")
# Paladin T1: spellcategory_dbc is a pure server-side overlay (empty base table) - see
# lib.dsl.registry.spell_category().
SPELLCATEGORY_COLUMNS = ("ID", "Flags")
# spellshapeshiftform_dbc is DBC-backed (unlike the other four, plain world-DB tables) - reuse
# lib.dbcfmt's own column list rather than re-transcribing it a second time.
SPELLSHAPESHIFTFORM_COLUMNS = dbcfmt.SPELLSHAPESHIFTFORM.columns
# Death Knight T1: spellrunecost_dbc is the empty server overlay of SpellRuneCost.dbc (DBCStores.cpp
# LOAD_DBC(sSpellRuneCostStore, ...)) and chrclasses_dbc that of ChrClasses.dbc - both reuse lib.dbcfmt's column
# lists. Order matters for the first: Blood, Unholy, Frost (see dbcfmt.SPELLRUNECOST).
SPELLRUNECOST_COLUMNS = dbcfmt.SPELLRUNECOST.columns
CHRCLASSES_COLUMNS = dbcfmt.CHRCLASSES.columns
# Classless Hero HC1 (lib/dsl/classes.py): the other server overlays a new class needs. skillraceclassinfo_dbc and
# charstartoutfit_dbc also ship to the client (merged over the stock files into patch-Z); the gt*_dbc overlays
# (lib/gt_class_rows.py's STORES, columns ID and Data) go to the client through patch_gt_tables.py (patch-Y).
SKILLRACECLASSINFO_COLUMNS = dbcfmt.SKILLRACECLASSINFO.columns
CHARSTARTOUTFIT_COLUMNS = dbcfmt.CHARSTARTOUTFIT.columns
# spell_threat (SpellMgr::LoadSpellThreats): flatMod is nullable, pctMod defaults 1, apPctMod 0.
SPELL_THREAT_COLUMNS = ("entry", "flatMod", "pctMod", "apPctMod")
# playercreateinfo_* (ObjectMgr::LoadPlayerInfo): what a newly created character starts with. Boot-only load.
PLAYERCREATEINFO_ACTION_COLUMNS = ("race", "class", "button", "action", "type")
PLAYERCREATEINFO_CAST_SPELL_COLUMNS = ("raceMask", "classMask", "spell", "note")
PLAYERCREATEINFO_SKILLS_COLUMNS = ("raceMask", "classMask", "skill", "rank", "comment")
# lfg_exclude() (source/world/): sourceType 8 rows only. The base dump and the frozen phase 0 replay input
# (which wrote sourceType 1-5/9/10) have no sourceType 8 rows, so nothing else writes these keys.
DISABLES_COLUMNS = ("sourceType", "entry", "flags", "params_0", "params_1", "comment")
# Shaman T1: creature_template_spell (ObjectMgr::LoadCreatureTemplateSpells), a creature's spell slots
# m_spells[0..7] - lib.dsl.registry.creature_spell(). Mirrors the base dump's CREATE TABLE; `Index` is the
# slot (the table's own CHECK constraint is 0..7).
CREATURE_TEMPLATE_SPELL_COLUMNS = ("CreatureID", "Index", "Spell", "VerifiedBuild")
# Dungeon difficulties E1 (lib/dsl/dungeon.py's dungeon(heroic=heroic(...))): mapdifficulty_dbc is the server overlay
# of MapDifficulty.dbc (dbcfmt's column list; the client half goes into patch-Z), dungeon_access_template the
# (map, difficulty) entry requirements ObjectMgr::LoadAccessRequirements reads (base dump CREATE TABLE; `id` is a
# tinyint, so the declaration names it from source/ids.yaml's dungeon_access block).
MAPDIFFICULTY_COLUMNS = dbcfmt.MAPDIFFICULTY.columns
DUNGEON_ACCESS_TEMPLATE_COLUMNS = (
    "id", "map_id", "difficulty", "min_level", "max_level", "min_avg_item_level", "comment",
)
# Dungeon difficulties E2 (WP-T2, lib/dungeon_heroic.py): a declared heroic's encounter rows (dungeonencounter_dbc, the
# server overlay of DungeonEncounter.dbc, plus the instance_encounters kill credit that hangs on it) and the rows it
# copies from each normal creature to its heroic entry - every table the engine reads by the heroic entry rather than
# the normal one (handoff s2.1, 0G row 21). creature_template_spell and creature_template_model copies join the
# existing creature_spell() / creature_model() lists instead (one owner per table, or each prune would delete the
# other's rows). Column tuples mirror the base dump's CREATE TABLEs.
DUNGEONENCOUNTER_COLUMNS = dbcfmt.DUNGEONENCOUNTER.columns
# Item variants IV10 follow-up 1 (lib/item_limits.py): the unique-equip category every tier of an effect item shares.
ITEMLIMITCATEGORY_COLUMNS = dbcfmt.ITEMLIMITCATEGORY.columns
# Crafting rework C2 (lib/dsl/registry.py's override_skill_line()): skillline_dbc is the empty server overlay of
# SkillLine.dbc (dbcfmt's column list; the client half goes into patch-Z).
SKILLLINE_COLUMNS = dbcfmt.SKILLLINE.columns
# Crafting rework C1 (lib/dsl/enchants.py): the empty server overlays of SpellItemEnchantment.dbc, ItemRandomSuffix.dbc,
# GemProperties.dbc and SpellItemEnchantmentCondition.dbc (dbcfmt's column lists; the client halves go into patch-Z).
SPELLITEMENCHANTMENT_COLUMNS = dbcfmt.SPELLITEMENCHANTMENT.columns
ITEMRANDOMSUFFIX_COLUMNS = dbcfmt.ITEMRANDOMSUFFIX.columns
ITEM_ENCHANTMENT_TEMPLATE_COLUMNS = ("entry", "ench", "chance")
GEMPROPERTIES_COLUMNS = dbcfmt.GEMPROPERTIES.columns
# Zul'Gurub DT-T (lib/dsl/chartitles.py): chartitles_dbc is the empty server overlay of CharTitles.dbc (dbcfmt's column
# list; the client half goes into patch-Z).
CHARTITLES_COLUMNS = dbcfmt.CHARTITLES.columns
SPELLITEMENCHANTMENTCONDITION_COLUMNS = dbcfmt.SPELLITEMENCHANTMENTCONDITION.columns
INSTANCE_ENCOUNTERS_COLUMNS = ("entry", "creditType", "creditEntry", "lastEncounterDungeon", "comment")
# Dungeon finder (lib/dsl/lfg.py, lib/lfg_dungeons.py; lfg-classic-heroic): lfgdungeons_dbc is the server overlay of
# LFGDungeons.dbc (dbcfmt's column list; the client half goes into patch-Z), lfg_dungeon_template the finder's entrance
# positions (LFGMgr::LoadLFGDungeons; base dump CREATE TABLE).
LFGDUNGEONS_COLUMNS = dbcfmt.LFGDUNGEONS.columns
LFG_DUNGEON_TEMPLATE_COLUMNS = (
    "dungeonId", "name", "position_x", "position_y", "position_z", "orientation", "VerifiedBuild",
)
CREATURE_TEMPLATE_ADDON_COLUMNS = (
    "entry", "path_id", "mount", "bytes1", "bytes2", "emote", "visibilityDistanceType", "auras",
)
CREATURE_TEMPLATE_RESISTANCE_COLUMNS = ("CreatureID", "School", "Resistance", "VerifiedBuild")
CREATURE_TEMPLATE_MOVEMENT_COLUMNS = (
    "CreatureId", "Ground", "Swim", "Flight", "Rooted", "Chase", "Random", "InteractionPauseTimer",
)
CREATURE_ONKILL_REPUTATION_COLUMNS = (
    "creature_id", "RewOnKillRepFaction1", "RewOnKillRepFaction2", "MaxStanding1", "IsTeamAward1",
    "RewOnKillRepValue1", "MaxStanding2", "IsTeamAward2", "RewOnKillRepValue2", "TeamDependent",
)

# T1 (.agents/plans/warlock-rework/warlock-rework.T1-HANDOFF.md): creature_template/
# creature_template_model - a rework's own NPCs, previously always a hand-written migration (e.g.
# Tentacle of Madness, data/sql/updates/db_world/2026_09_23_12.sql). creature_template is ~54
# columns wide and on the SQL linter's do-not-delete list (apps/codestyle/codestyle-sql.py's
# `not_delete`) - unlike every column tuple above, this one is parsed from the base dump's own
# CREATE TABLE rather than hand-transcribed (see sql_dump.parse_create_table_columns's own
# docstring on why that matters for a table this wide), and its per-column DEFAULTs are parsed the
# same way for lib.dsl.registry.creature_template()'s "full row" building. creature_template_model
# is narrow (6 columns, no other table reuses them) and stays a hand-typed tuple like every table
# above.
CREATURE_TEMPLATE_PATH = trainer_state.BASE_SQL_DIR / "creature_template.sql"
CREATURE_TEMPLATE_COLUMNS = sql_dump.parse_create_table_columns(CREATURE_TEMPLATE_PATH, "creature_template")
CREATURE_TEMPLATE_DEFAULTS = sql_dump.parse_create_table_defaults(CREATURE_TEMPLATE_PATH, "creature_template")
CREATURE_TEMPLATE_MODEL_COLUMNS = (
    "CreatureID", "Idx", "CreatureDisplayID", "DisplayScale", "Probability", "VerifiedBuild",
)
# Hunter T1 (.agents/plans/hunter-rework/hunter-rework.T1-HANDOFF.md): item_template, for lib.dsl.registry.
# item_template() - same parse-the-CREATE-TABLE treatment as creature_template above.
ITEM_TEMPLATE_PATH = trainer_state.BASE_SQL_DIR / "item_template.sql"
ITEM_TEMPLATE_COLUMNS = sql_dump.parse_create_table_columns(ITEM_TEMPLATE_PATH, "item_template")
ITEM_TEMPLATE_DEFAULTS = sql_dump.parse_create_table_defaults(ITEM_TEMPLATE_PATH, "item_template")


# First line of every file `generate.py` writes (its `header`). This is the
# prune pass's whole notion of provenance: a row is ours to remove only if a
# past run of this tool emitted it, and marker-bearing files are exactly the
# set of files past runs wrote. Everything else - the base dump, hand-written
# migrations, module SQL - is off limits by construction. Keep in sync with
# `generate.py`'s `header`.
GENERATED_MARKER = "-- Generated by apps/dbc-tools/generate.py"


def _is_generated(path: Path) -> bool:
    """Cheap first-*two*-lines check; a file that can't be read isn't ours.

    Not just line 1: `apps/ci/ci-pending-sql.sh`'s promotion step
    (`pending_db_world` -> `db_world`) always prepends exactly one
    `-- DB update X -> Y` header line above whatever the file started with
    (`echo ... >"$OUTPUT_FILE"` then `cat "$entry" >>"$OUTPUT_FILE"` - a
    real, verified promotion, not a guess), pushing `GENERATED_MARKER` from
    line 1 to line 2. Checking only line 1 meant every promoted generated
    file silently stopped being recognized as "ours" - both for the prune
    pass above and for `load_removed_keys` below (found via review,
    2026-09-23: confirmed against every real file in
    `data/sql/updates/db_world/`, which all start with `-- DB update`)."""
    try:
        if sqlcorpus.active() is not None:  # the text is already in memory; the first two lines of it
            first_two = sqlcorpus.read_text(path).split("\n", 2)[:2]
        else:
            with path.open(encoding="utf-8") as fh:
                first_two = (fh.readline(), fh.readline())
        return any(line.startswith(GENERATED_MARKER) for line in first_two)
    except OSError:  # pragma: no cover - defensive
        return False


def load_generated_table_rows(table_name: str, key_columns: tuple[str, ...]) -> list[dict]:
    """Rows this tool has emitted and not since removed, replayed in apply
    order across every generated migration still on disk.

    Deliberately *not* `trainer_state.load_table_rows`: that one unions the
    base dump and every migration regardless of author, which is the right
    answer for "what's live" and exactly the wrong one for "what may we
    delete".

    It is also a real **replay** rather than that function's union of
    INSERTs, because the prune pass writes its own DELETEs into these very
    files. Taking the union would re-report every already-pruned row on every
    subsequent run, forever - emitting a redundant DELETE each time and
    writing a migration file even for an otherwise no-op run.

    An unrecognized DELETE shape is treated as "this file may have removed
    anything": the table's emitted set is dropped, which can only make the
    prune *smaller* (nothing gets deleted that shouldn't). Generated files
    only ever contain the shapes `sql_out.py` emits, so this is a guard
    against a future emitter change, not an expected path."""
    fallback_columns: tuple[str, ...] = ()
    base_path = trainer_state.BASE_SQL_DIR / f"{table_name}.sql"
    if base_path.is_file():
        fallback_columns = sql_dump.parse_create_table_columns(base_path, table_name)

    def step(state: list, path: Path) -> list:
        """`state` is `[live rows, gave_up]`; once a DELETE shape is not understood nothing more is read, as before."""
        live, gave_up = state
        if gave_up or not _is_generated(path):
            return state
        try:
            for kind, payload in sql_dump.read_table_statements(path, table_name, fallback_columns):
                if kind == "insert":
                    for row in payload:
                        key = _row_key(row, key_columns)
                        if key is not None:
                            live[key] = row
                elif kind == "delete":
                    delete_cols, key_tuples = payload
                    for values in key_tuples:
                        for key in _matching_keys(live, key_columns, delete_cols, values):
                            live.pop(key, None)
                else:  # delete_unparsed
                    print(
                        f"warning: spell_tables.py: {path} has a DELETE on {table_name} in a shape "
                        f"this replay doesn't understand; skipping prune for {table_name}"
                    )
                    state[1] = True
                    return state
        except Exception as exc:  # pragma: no cover - defensive, cf. load_table_rows
            print(f"warning: spell_tables.py: skipping {path} for {table_name}: {exc}")
        return state

    stable, volatile = trainer_state._split_stable(trainer_state._migration_files_mentioning(table_name))
    state = sqlcorpus.replay(
        "generated_rows", (table_name, tuple(key_columns), fallback_columns), stable, volatile, lambda: [{}, False],
        step,
    )
    return [] if state[1] else list(state[0].values())


def _row_key(row: dict, key_columns: tuple[str, ...]) -> tuple | None:
    try:
        return tuple(_normalise(row[c]) for c in key_columns)
    except KeyError:
        return None


def _matching_keys(
    live: dict[tuple, dict], key_columns: tuple[str, ...],
    delete_cols: tuple[str, ...], values: tuple,
) -> list[tuple]:
    """Keys in `live` that a DELETE naming `delete_cols` = `values` removes.

    Usually `delete_cols` is the table's full key and this is a single exact
    hit. It can also be a *prefix* - a single-column `DELETE ... WHERE
    SpellId IN (...)` against a table keyed on more than one column - in
    which case every key sharing those leading values goes."""
    wanted = tuple(_normalise(v) for v in values)
    if delete_cols == key_columns:
        return [wanted] if wanted in live else []
    try:
        idx = [key_columns.index(c) for c in delete_cols]
    except ValueError:
        return []  # a column we don't key on - can't tell what it removes, so remove nothing
    return [k for k in live if tuple(k[i] for i in idx) == wanted]


_base_rows_cache: dict[tuple, list[dict]] = {}
sqlcorpus.register_reset(_base_rows_cache.clear)


def load_base_table_rows(table_name: str, project: tuple[str, ...] | None = None) -> list[dict]:
    """Stock rows only, straight from the base dump - used to refuse to prune
    a key a past run *overrode* rather than introduced (safety rule 1 of
    `.agents/plans/dbc-tools-prune-pass/dbc-tools-prune-pass.PLAN.md`).

    `project` keeps only those columns of each row: the prune pass only reads the key columns, and
    `item_template`'s 46k rows are 140 columns wide. While a `sqlcorpus` is active the result is built once per run
    (and cached on disk); that shared list must not be modified."""
    base_path = trainer_state.BASE_SQL_DIR / f"{table_name}.sql"
    if not base_path.is_file():
        return []
    key = (table_name, project)
    if sqlcorpus.active() is not None and key in _base_rows_cache:
        return _base_rows_cache[key]

    def step(rows: list[dict], path: Path) -> list[dict]:
        columns = sql_dump.parse_create_table_columns(path, table_name)
        more = sql_dump.read_table_rows(path, table_name, columns)
        if project is not None:
            more = [{c: row[c] for c in project if c in row} for row in more]
        rows.extend(more)
        return rows

    rows = sqlcorpus.checkpointed("base_rows", key, [base_path], list, step)
    if sqlcorpus.active() is not None:
        _base_rows_cache[key] = rows
    return rows


@dataclass(frozen=True)
class TableSpec:
    name: str
    columns: tuple[str, ...]
    key_columns: tuple[str, ...]
    registry_key: str  # the lib.dsl.registry.Registry attribute holding declared rows
    # Real per-column schema DEFAULT, for a table where that isn't 0/NULL for every column (e.g.
    # creature_template's minlevel=1, speed_run=1.14286, ...) - see _same_row's docstring for why
    # a table needing this must pass its own, or comparing a declaration against a migration that
    # omitted one of these columns silently mis-detects "unchanged". Empty for every table where
    # 0/NULL is already correct (unaffected - see _same_row's fallback).
    defaults: dict = field(default_factory=dict)
    # Skip the prune circuit breaker (see rows_to_prune): zero declarations is a normal state for
    # this table, so retiring the last declaration must still DELETE it.
    prune_when_empty: bool = False
    # A table whose base dump is a full stock copy of every key it can hold (the game tables' class slots): a retired
    # declaration is restored from the base dump (DELETE + INSERT of the stock row) instead of left for a human.
    restore_base: bool = False


SPELL_TABLES = (
    TableSpec("spell_script_names", SPELL_SCRIPT_NAMES_COLUMNS, ("spell_id", "ScriptName"), "spell_script_names"),
    TableSpec("spell_bonus_data", SPELL_BONUS_DATA_COLUMNS, ("entry",), "spell_bonus_data"),
    TableSpec("spell_proc", SPELL_PROC_COLUMNS, ("SpellId",), "spell_procs"),
    TableSpec(
        "spell_linked_spell", SPELL_LINKED_SPELL_COLUMNS,
        ("spell_trigger", "spell_effect", "type"), "linked_spells",
    ),
    TableSpec("spell_group", SPELL_GROUP_COLUMNS, ("id", "spell_id"), "spell_groups"),
    TableSpec(
        "spell_group_stack_rules", SPELL_GROUP_STACK_RULES_COLUMNS, ("group_id",), "spell_group_rules",
    ),
    TableSpec("spell_custom_attr", SPELL_CUSTOM_ATTR_COLUMNS, ("spell_id",), "custom_attrs"),
    TableSpec("spellshapeshiftform_dbc", SPELLSHAPESHIFTFORM_COLUMNS, ("ID",), "shapeshift_forms"),
    TableSpec("spellcategory_dbc", SPELLCATEGORY_COLUMNS, ("ID",), "spell_categories"),
    TableSpec(
        "spell_potency_correction", SPELL_POTENCY_CORRECTION_COLUMNS,
        ("spell_id", "effect_index"), "potency_corrections",
    ),
    # Every declaration lives in one small file (source/world/lfg.py), and "no dungeon excluded"
    # is a legitimate end state, so the breaker would only ever block a real retirement.
    TableSpec(
        "disables", DISABLES_COLUMNS, ("sourceType", "entry"), "lfg_disables",
        defaults={"flags": 0, "params_0": "", "params_1": "", "comment": ""}, prune_when_empty=True,
    ),
    # Shaman T1: a totem's passive and guardian-summon slots. Not on the SQL linter's do-not-delete list, so the
    # usual DELETE-then-INSERT applies. The schema's DEFAULTs are Index 0 and NULL for Spell and VerifiedBuild;
    # a hand-written INSERT that omitted VerifiedBuild reads back as NULL, which differs from a declared 0 and
    # re-emits the row once (harmless, and it converges because the emitted INSERT names every column).
    TableSpec(
        "creature_template_spell", CREATURE_TEMPLATE_SPELL_COLUMNS, ("CreatureID", "Index"),
        "creature_template_spells", defaults={"Index": 0, "Spell": None, "VerifiedBuild": None},
    ),
    # Death Knight T1. spellrunecost_dbc and chrclasses_dbc are DBC-backed overlays; every column of both is
    # NOT NULL DEFAULT 0 (or a nullable string), so the 0/None fallback in _same_row is already right.
    TableSpec("spellrunecost_dbc", SPELLRUNECOST_COLUMNS, ("ID",), "spell_rune_costs", prune_when_empty=True),
    TableSpec("chrclasses_dbc", CHRCLASSES_COLUMNS, ("ID",), "chr_classes", prune_when_empty=True),
    # Classless Hero HC1: a new class's rows. "No class declared" is the normal state, so the last dropped declaration
    # still prunes; every column is NOT NULL DEFAULT 0, so the 0/None fallback in _same_row is already right.
    TableSpec("skillraceclassinfo_dbc", SKILLRACECLASSINFO_COLUMNS, ("ID",), "skill_race_class_infos",
              prune_when_empty=True),
    TableSpec("charstartoutfit_dbc", CHARSTARTOUTFIT_COLUMNS, ("ID",), "char_start_outfits", prune_when_empty=True),
    # The game table class slots: every key exists in the base dump (the stock files hold the slot), so the prune pass
    # cannot delete one; it restores the stock row instead (restore_base), the way patch-Y goes back to stock.
    *(TableSpec(store.sql_table, gt_class_rows.SQL_COLUMNS, ("ID",), store.registry_key, prune_when_empty=True,
                restore_base=True)
      for store in gt_class_rows.SERVER_STORES),
    # flatMod is NULL and pctMod 1 / apPctMod 0 when a migration leaves the column out.
    TableSpec(
        "spell_threat", SPELL_THREAT_COLUMNS, ("entry",), "spell_threats",
        defaults={"flatMod": None, "pctMod": 1.0, "apPctMod": 0.0},
    ),
    TableSpec(
        "playercreateinfo_action", PLAYERCREATEINFO_ACTION_COLUMNS, ("race", "class", "button"),
        "creation_actions",
    ),
    # No primary key (the loader pushes every row): the key-exact DELETE the renderer emits removes every duplicate
    # of (raceMask, classMask, spell) before the INSERT, which is what a declaration means.
    TableSpec(
        "playercreateinfo_cast_spell", PLAYERCREATEINFO_CAST_SPELL_COLUMNS, ("raceMask", "classMask", "spell"),
        "creation_casts", defaults={"note": None},
    ),
    TableSpec(
        "playercreateinfo_skills", PLAYERCREATEINFO_SKILLS_COLUMNS, ("raceMask", "classMask", "skill"),
        "creation_skills", defaults={"rank": 0, "comment": None},
    ),
    # Dungeon difficulties E1: one row of each per declared dungeon difficulty (lib/dsl/dungeon.py). "No heroic
    # declared" is a legitimate end state, so a retired last declaration must still prune (as for disables). Neither
    # table is on the SQL linter's do-not-delete list. mapdifficulty_dbc's columns are all NOT NULL DEFAULT 0 or
    # nullable strings (the 0/None fallback is right); dungeon_access_template's are nullable apart from difficulty.
    TableSpec("mapdifficulty_dbc", MAPDIFFICULTY_COLUMNS, ("ID",), "map_difficulties", prune_when_empty=True),
    TableSpec(
        "dungeon_access_template", DUNGEON_ACCESS_TEMPLATE_COLUMNS, ("id",), "dungeon_access",
        defaults={
            "map_id": None, "difficulty": 0, "min_level": None, "max_level": None, "min_avg_item_level": None,
            "comment": None,
        },
        prune_when_empty=True,
    ),
    # Dungeon difficulties E2 (lib/dungeon_heroic.py): rows generate.py derives from a declared heroic, never declared
    # by hand. "No heroic" is a legitimate end state, so all prune when empty. The copy tables' nullable columns
    # (resistance, movement) default to NULL, the rest to 0 (the 0/None fallback is right but for the NULL ints).
    TableSpec("dungeonencounter_dbc", DUNGEONENCOUNTER_COLUMNS, ("ID",), "dungeon_encounters", prune_when_empty=True),
    # Item variants IV10 follow-up 1 (lib/item_limits.py): derived from the item declarations and their lock, never
    # declared by hand; "no effect item" is a legitimate end state.
    TableSpec("itemlimitcategory_dbc", ITEMLIMITCATEGORY_COLUMNS, ("ID",), "item_limit_categories",
              prune_when_empty=True),
    # Crafting rework C2: override_skill_line()'s full-row overrides of stock SkillLine rows. "No skill line
    # overridden" is a legitimate end state (the stock row comes back), so the last dropped declaration still prunes.
    TableSpec("skillline_dbc", SKILLLINE_COLUMNS, ("ID",), "skill_lines", prune_when_empty=True),
    # Crafting rework C1: enchant(), suffix(), gem(), enchant_condition() and their override_*() forms. "No enchant
    # declared" is a legitimate end state, so the last dropped declaration still prunes. Every column is NOT NULL
    # DEFAULT 0 or a nullable string (the 0/None fallback is right).
    TableSpec("spellitemenchantment_dbc", SPELLITEMENCHANTMENT_COLUMNS, ("ID",), "spell_item_enchantments",
              prune_when_empty=True),
    TableSpec("itemrandomsuffix_dbc", ITEMRANDOMSUFFIX_COLUMNS, ("ID",), "item_random_suffixes",
              prune_when_empty=True),
    TableSpec("gemproperties_dbc", GEMPROPERTIES_COLUMNS, ("ID",), "gem_properties", prune_when_empty=True),
    TableSpec("spellitemenchantmentcondition_dbc", SPELLITEMENCHANTMENTCONDITION_COLUMNS, ("ID",),
              "enchant_conditions", prune_when_empty=True),
    # Zul'Gurub DT-T: char_title()'s rows. "No title declared" is a legitimate end state, so the last dropped
    # declaration still prunes. Every column is NOT NULL DEFAULT 0 or a nullable string (the 0/None fallback is right).
    TableSpec("chartitles_dbc", CHARTITLES_COLUMNS, ("ID",), "char_titles", prune_when_empty=True),
    # Crafting rework C4: suffix_pool()'s random suffix pools. The pool entries sit in their own block (9000+), clear of
    # the stock pools in the base dump, which the prune pass never touches (base overlap); "no pool declared" is a
    # legitimate end state. Every column is NOT NULL DEFAULT 0.
    TableSpec("item_enchantment_template", ITEM_ENCHANTMENT_TEMPLATE_COLUMNS, ("entry", "ench"),
              "item_enchantment_pools", prune_when_empty=True),
    TableSpec(
        "instance_encounters", INSTANCE_ENCOUNTERS_COLUMNS, ("entry",), "instance_encounters",
        defaults={"creditType": 0, "creditEntry": 0, "lastEncounterDungeon": 0, "comment": ""},
        prune_when_empty=True,
    ),
    # Dungeon finder entries (lfg-classic-heroic): built by lib/lfg_dungeons.py from lib/dsl/lfg.py's declarations, never
    # by hand. "No declared finder entry" is a legitimate end state, so both prune when empty. lfgdungeons_dbc's columns
    # are NOT NULL DEFAULT 0 or nullable strings (the 0/None fallback is right); lfg_dungeon_template's name and
    # VerifiedBuild are nullable.
    TableSpec("lfgdungeons_dbc", LFGDUNGEONS_COLUMNS, ("ID",), "lfg_dungeons", prune_when_empty=True),
    TableSpec(
        "lfg_dungeon_template", LFG_DUNGEON_TEMPLATE_COLUMNS, ("dungeonId",), "lfg_dungeon_templates",
        defaults={"name": None, "position_x": 0.0, "position_y": 0.0, "position_z": 0.0, "orientation": 0.0,
                  "VerifiedBuild": None},
        prune_when_empty=True,
    ),
    TableSpec(
        "creature_template_addon", CREATURE_TEMPLATE_ADDON_COLUMNS, ("entry",), "heroic_template_addons",
        defaults={"auras": None}, prune_when_empty=True,
    ),
    TableSpec(
        "creature_template_resistance", CREATURE_TEMPLATE_RESISTANCE_COLUMNS, ("CreatureID", "School"),
        "heroic_template_resistances", defaults={"Resistance": None, "VerifiedBuild": None}, prune_when_empty=True,
    ),
    TableSpec(
        "creature_template_movement", CREATURE_TEMPLATE_MOVEMENT_COLUMNS, ("CreatureId",),
        "heroic_template_movements",
        defaults={c: None for c in CREATURE_TEMPLATE_MOVEMENT_COLUMNS[1:]}, prune_when_empty=True,
    ),
    TableSpec(
        "creature_onkill_reputation", CREATURE_ONKILL_REPUTATION_COLUMNS, ("creature_id",),
        "heroic_onkill_reputations", prune_when_empty=True,
    ),
)


def _normalise(value):
    """Live rows come back from `sql_dump` with whatever literal shape the
    migration used (`0` vs `0.0`, `NULL` vs `''`); the DSL always produces
    typed Python values. Compare on a common footing so a declaration that
    matches what's live in every way that matters isn't re-emitted over a
    formatting difference."""
    if value is None or value == "":
        return None
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        return float(value)
    return str(value)


def _same_row(existing: dict, declared: dict, spec: TableSpec) -> bool:
    """A column a hand-written migration left out entirely took the table's
    own schema DEFAULT - `0`/`NULL` for every column in the original three tables (and the five
    WP-T ones after them), so the old fallback (0 for a numeric declared value, else `None`)
    happened to always be right for those. `creature_template` breaks that assumption - many of
    its columns default to something else (`minlevel`/`maxlevel` 1, `speed_run` 1.14286,
    `RegenHealth` 1, ...), confirmed as a live case via code review (2026-09-28): three module SQL
    files really do INSERT `creature_template` with a partial column list omitting one of these.
    `spec.defaults` (its real per-column schema DEFAULT, when the caller has one - see
    `TableSpec`'s own comment) is checked first; the old 0/None guess is still the fallback for
    every table that never needed anything else."""
    only = declared.get("_update_columns")  # a column-limited declaration owns (and is compared on) those columns only
    for c in spec.columns:
        if only is not None and c not in only:
            continue
        if c in spec.defaults:
            default = spec.defaults[c]
        else:
            default = 0 if isinstance(declared.get(c), (int, float)) else None
        if _normalise(existing.get(c, default)) != _normalise(declared.get(c)):
            return False
    return True


class SpellTableIndex:
    """Live rows for each of `SPELL_TABLES`, keyed by that table's key
    tuple - built once per `generate.py` run (each table means re-parsing
    every migration that mentions it)."""

    def __init__(
        self,
        existing: dict[str, list[dict]],
        emitted: dict[str, list[dict]] | None = None,
        base: dict[str, list[dict]] | None = None,
        tables: tuple[TableSpec, ...] = SPELL_TABLES,
    ):
        self._tables = tables
        self._by_key: dict[str, dict[tuple, dict]] = {}
        # Key sets for the prune pass: `_emitted` is what past runs of this
        # tool wrote (the only rows it may remove), `_base` is stock content
        # it must never leave a hole in. Both default empty so an index built
        # the old two-argument way simply has nothing to prune.
        self._emitted: dict[str, set[tuple]] = {}
        self._base: dict[str, set[tuple]] = {}
        self._base_rows: dict[str, dict[tuple, dict]] = {}  # full stock rows, only for a `restore_base` table
        for spec in tables:
            keyed: dict[tuple, dict] = {}
            for row in existing.get(spec.name, []):
                key = self._key(spec, row)
                if key is None:
                    continue  # a migration that inserted a partial column set can't be keyed
                keyed[key] = row  # later migrations win - files are scanned in sorted order
            self._by_key[spec.name] = keyed
            self._emitted[spec.name] = self._key_set(spec, (emitted or {}).get(spec.name, []))
            self._base[spec.name] = self._key_set(spec, (base or {}).get(spec.name, []))
            if spec.restore_base:
                self._base_rows[spec.name] = {
                    key: row for row in (base or {}).get(spec.name, []) if (key := self._key(spec, row)) is not None
                }

    @staticmethod
    def _key(spec: TableSpec, row: dict) -> tuple | None:
        try:
            return tuple(_normalise(row[c]) for c in spec.key_columns)
        except KeyError:
            return None

    @classmethod
    def _key_set(cls, spec: TableSpec, rows: list[dict]) -> set[tuple]:
        return {k for k in (cls._key(spec, r) for r in rows) if k is not None}

    def live_keys(self, table_name: str) -> set[tuple]:
        """Key tuples already known live for `table_name` (one of `SPELL_TABLES`) - this index
        already scanned the base dump + every migration to build `_by_key` at construction time,
        so a caller that also needs "what's live" for one of these tables (e.g.
        `render_removal_blocks`'s typo guard) can reuse it instead of re-scanning the same files a
        second time (finding from review, 2026-09-23 - see `generate.py`'s wiring)."""
        return set(self._by_key.get(table_name, {}).keys())

    def live_rows(self, table_name: str) -> list[dict]:
        """Full rows already known live for `table_name` - same reuse rationale as `live_keys()`,
        for a caller that needs more than just the key (e.g. `lint.check_linked_spell_key_collisions`
        needs every column `_spell_linked_engine_key` reads, not just the key tuple)."""
        return list(self._by_key.get(table_name, {}).values())

    def rows_to_emit(self, spec: TableSpec, declared: list[dict]) -> list[dict]:
        """`declared` minus anything already live with identical values."""
        keyed = self._by_key.get(spec.name, {})
        out = []
        for row in declared:
            key = tuple(_normalise(row[c]) for c in spec.key_columns)
            existing = keyed.get(key)
            if existing is not None and _same_row(existing, row, spec):
                continue
            out.append(row)
        return out


    def rows_to_restore(self, spec: TableSpec, keys: list[tuple]) -> list[dict]:
        """For a `restore_base` table: the stock rows of the orphaned `keys` whose live row is not already the stock
        one (so a restored table stops reporting on the next run)."""
        keyed = self._by_key.get(spec.name, {})
        out = []
        for key in keys:
            stock = self._base_rows.get(spec.name, {}).get(key)
            if stock is not None and ((live := keyed.get(key)) is None or not _same_row(live, stock, spec)):
                out.append(stock)
        return out

    def rows_to_prune(self, spec: TableSpec, declared: list[dict]) -> PruneResult:
        """Keys a past run emitted that `declared` no longer claims.

        Two refusals, both from the PLAN's safety rules:

        * **Circuit breaker** - a table with an emitted history but *zero*
          declarations this run almost certainly means the source failed to
          load, not that every row was deliberately retired. Pruning then
          would wipe the table's whole managed surface, so refuse the table
          outright.
        * **Base overlap** - the key also exists in the stock dump, so a past
          run overrode a stock row instead of adding a new one. A DELETE would
          leave nothing where stock had something (only reachable for the
          single-key tables; `spell_script_names` is keyed on the
          spell/name pair, so a differently named stock script is a different
          key). Report it for a human instead of guessing."""
        emitted = self._emitted.get(spec.name, set())
        if not emitted:
            return PruneResult(spec, [], [], False)
        declared_keys = self._key_set(spec, declared)
        if not declared_keys and not spec.prune_when_empty:
            return PruneResult(spec, [], [], True)
        orphans = emitted - declared_keys
        base = self._base.get(spec.name, set())
        prunable = sql_out.stable_key_sort(k for k in orphans if k not in base)
        blocked = sql_out.stable_key_sort(k for k in orphans if k in base)
        return PruneResult(spec, prunable, blocked, False)


@dataclass(frozen=True)
class PruneResult:
    spec: TableSpec
    keys: list[tuple]           # safe to DELETE
    base_blocked: list[tuple]   # orphaned, but stock also owns the key - needs a human
    breaker_tripped: bool       # zero declarations for a table with history - refused


# Why an orphan in each table is not merely untidy - quoted into the emitted
# migration so the DELETE explains itself to whoever reads it later.
_PRUNE_WHY = {
    "spell_script_names": 'Left in place, a row naming a ScriptName that no\n'
                          '-- longer exists in C++ logs "Scriptname ... not found" at every boot.',
    "spell_proc": "Left in place, a stale row keeps a proc chance\n"
                  "-- alive that no declared script handles.",
    "spell_bonus_data": "Left in place, a stale row keeps overriding the\n"
                        "-- engine's own spell coefficient.",
    "disables": "Left in place, the dungeon stays out of the dungeon finder.",
    "creature_template_spell": "Left in place, the creature keeps casting the spell in that slot.",
    "spell_threat": "Left in place, the spell keeps its overridden threat.",
    "playercreateinfo_action": "Left in place, new characters keep that action bar button.",
    "playercreateinfo_cast_spell": "Left in place, new characters keep casting that spell at creation.",
    "playercreateinfo_skills": "Left in place, new characters keep that skill at creation.",
    "spellrunecost_dbc": "Left in place, the row keeps overriding the spell's rune cost.",
    "chrclasses_dbc": "Left in place, the whole class row stays overridden.",
    "mapdifficulty_dbc": "Left in place, the server keeps offering that dungeon difficulty.",
    "dungeon_access_template": "Left in place, the entry requirements of that difficulty keep applying.",
    "dungeonencounter_dbc": "Left in place, the boss stays on that difficulty's encounter list.",
    "itemlimitcategory_dbc": "Left in place, items naming the category keep its equip limit.",
    "skillline_dbc": "Left in place, the skill keeps the overridden category (profession slot, Skills tab group).",
    "spellitemenchantment_dbc": "Left in place, the enchant / gem bonus / suffix part keeps its effect and name.",
    "itemrandomsuffix_dbc": "Left in place, items keep rolling the suffix and its stats.",
    "item_enchantment_template": "Left in place, items naming the pool keep rolling that suffix.",
    "gemproperties_dbc": "Left in place, the gem item keeps its color and enchant.",
    "spellitemenchantmentcondition_dbc": "Left in place, the meta gem keeps its declared requirement.",
    "chartitles_dbc": "Left in place, the title stays grantable (and a granted one keeps its bit).",
    "skillraceclassinfo_dbc": "Left in place, the class keeps (or loses) that skill row.",
    "charstartoutfit_dbc": "Left in place, new characters of that race, class and sex keep that outfit.",
    **{store.sql_table: "Left in place, the class slot keeps the last declared value."
       for store in gt_class_rows.SERVER_STORES},  # (a restore, not a delete: the key is stock's too)
    "instance_encounters": "Left in place, the kill keeps crediting that encounter.",
    "creature_template_addon": "Left in place, the heroic creature keeps the copied auras and emote.",
    "creature_template_resistance": "Left in place, the heroic creature keeps the copied resistance.",
    "creature_template_movement": "Left in place, the heroic creature keeps the copied movement flags.",
    "creature_onkill_reputation": "Left in place, the heroic kill keeps granting the copied reputation.",
}
_PRUNE_WHY_DEFAULT = "Left in place it keeps applying."


def render_prune_blocks(
    index: SpellTableIndex, dsl_classes: dict[str, list[dict]]
) -> tuple[list[str], list[str]]:
    """`(sql_blocks, report_lines)`. A prune is never silent: every removed
    row, every base-blocked orphan and every tripped breaker gets a line, and
    `generate.py` prints them all."""
    blocks: list[str] = []
    report: list[str] = []
    for spec in SPELL_TABLES:
        result = index.rows_to_prune(spec, dsl_classes.get(spec.registry_key, []))
        if result.breaker_tripped:
            report.append(
                f"prune: SKIPPED {spec.name} - it has rows from previous runs but this run "
                f"declared none. Refusing to delete the lot; check source/classes/* loaded."
            )
            continue
        if spec.restore_base:
            restore = index.rows_to_restore(spec, result.base_blocked)
            block = sql_out.render_generic_table_block(spec.name, spec.columns, spec.key_columns, restore)
            if block:
                report.append(
                    f"prune: restoring {len(restore)} {spec.name} row(s) to the stock dump - no longer declared"
                )
                blocks.append(
                    f"-- Prune: {len(restore)} {spec.name} row(s) emitted by an earlier generate.py run that "
                    f"source/classes/*\n-- no longer declares, back to the stock values of the base dump."
                    f"\n{block}"
                )
        else:
            for key in result.base_blocked:
                report.append(
                    f"prune: NOT removing {spec.name} {_key_text(spec.key_columns, key)} - no longer "
                    f"declared, but the stock dump owns this key too, so deleting it would leave a "
                    f"hole where AzerothCore has a row. Resolve by hand."
                )
        if not result.keys:
            continue
        for key in result.keys:
            report.append(
                f"prune: removing {spec.name} {_key_text(spec.key_columns, key)} - no longer declared"
            )
        comment = (
            f"-- Prune: {len(result.keys)} {spec.name} row(s) emitted by an earlier "
            f"generate.py run that source/classes/*\n"
            f"-- no longer declares. {_PRUNE_WHY.get(spec.name, _PRUNE_WHY_DEFAULT)}"
        )
        blocks.append(
            sql_out.render_delete_only_block(spec.name, spec.key_columns, result.keys, comment)
        )
    return blocks, report


def pruned_keys(index: SpellTableIndex, dsl_classes: dict[str, list[dict]], table_name: str) -> set[tuple]:
    """Keys of `table_name` that `render_prune_blocks` will DELETE this run (empty when the table's
    breaker tripped; stock-dump-owned keys are never in it). Lets a lint treat a row as gone when
    this same run's output deletes it - see `lint.check_potency_bonus_overrides`."""
    for spec in SPELL_TABLES:
        if spec.name == table_name:
            result = index.rows_to_prune(spec, dsl_classes.get(spec.registry_key, []))
            return set() if result.breaker_tripped else set(result.keys)
    return set()


def _key_text(key_columns: tuple[str, ...], key: tuple) -> str:
    """`(spell_id=17322, ScriptName='spell_pri_shadow_reach')` - for humans.
    Key parts arrive `_normalise`d, so ints are floats by the time we see
    them; render whole numbers without the `.0`."""
    parts = []
    for column, value in zip(key_columns, key):
        if isinstance(value, float) and value.is_integer():
            value = int(value)
        parts.append(f"{column}={value!r}" if isinstance(value, str) else f"{column}={value}")
    return "(" + ", ".join(parts) + ")"


def load_spell_table_index() -> SpellTableIndex:
    return SpellTableIndex(
        {spec.name: trainer_state.load_table_rows(spec.name) for spec in SPELL_TABLES},
        emitted={spec.name: load_generated_table_rows(spec.name, spec.key_columns) for spec in SPELL_TABLES},
        base={spec.name: load_base_table_rows(spec.name, None if spec.restore_base else spec.key_columns)
              for spec in SPELL_TABLES},
    )


def render_blocks(index: SpellTableIndex, dsl_classes: dict[str, list[dict]]) -> list[str]:
    """One pre-rendered SQL block per table that has something new/changed
    to say, in `SPELL_TABLES` order, ready for `sql_out.emit_pending_sql`'s
    `extra_blocks`. Empty strings (nothing to emit) are dropped."""
    blocks = []
    for spec in SPELL_TABLES:
        rows = index.rows_to_emit(spec, dsl_classes.get(spec.registry_key, []))
        block = sql_out.render_generic_table_block(spec.name, spec.columns, spec.key_columns, rows)
        if block:
            blocks.append(block)
    return blocks


def count_declared(
    dsl_classes: dict[str, list[dict]], tables: tuple[TableSpec, ...] = SPELL_TABLES,
) -> dict[str, int]:
    return {spec.name: len(dsl_classes.get(spec.registry_key, [])) for spec in tables}


# ---------------------------------------------------------------------------
# T1 (.agents/plans/warlock-rework/warlock-rework.T1-HANDOFF.md): creature_template/
# creature_template_model. Kept out of SPELL_TABLES/render_prune_blocks entirely, deliberately -
# creature_template is on the SQL linter's do-not-delete list, so it's never DELETE-then-INSERT'd
# the way every SPELL_TABLES entry is (see lib.dsl.registry.creature_template()'s docstring and
# lib.sql_out.render_upsert_block), and pruning only creature_template_model would leave a creature
# without a model. render_creature_retirement_report below reuses SpellTableIndex.rows_to_prune's
# orphan detection (same "emitted earlier, not declared now" computation render_prune_blocks uses)
# but only ever reports an orphan - it never turns one into a DELETE.
# ---------------------------------------------------------------------------

# creature_template_model's own real schema defaults (data/sql/base/db_world/
# creature_template_model.sql's CREATE TABLE) - hand-typed like its column tuple above (6 columns,
# narrow and stable), NOT lib.dsl.registry.creature_model()'s friendlier probability=1.0 default
# (that one's deliberately different from the schema's 0 - see that helper's docstring). _same_row
# needs the real schema value here: what a migration that omitted this column would actually have.
CREATURE_TEMPLATE_MODEL_DEFAULTS = {"Idx": 0, "DisplayScale": 1.0, "Probability": 0.0, "VerifiedBuild": None}

CREATURE_TABLES = (
    TableSpec(
        "creature_template", CREATURE_TEMPLATE_COLUMNS, ("entry",), "creature_templates",
        defaults=CREATURE_TEMPLATE_DEFAULTS,
    ),
    TableSpec(
        "creature_template_model", CREATURE_TEMPLATE_MODEL_COLUMNS, ("CreatureID", "Idx"),
        "creature_template_models", defaults=CREATURE_TEMPLATE_MODEL_DEFAULTS,
    ),
)


def load_creature_table_index() -> SpellTableIndex:
    """Loading the base creature_template dump (~30k rows, 5MB) again here (trainer_state.py's
    TrainerIndex already parsed it once, for a different purpose - npcflag/spawn lookups) is
    acceptable per the T1 handoff, rather than plumbing that already-parsed list through just to
    avoid a second pass.

    Uses `trainer_state.load_replayed_table_rows`, not `load_table_rows` - a real bug, found via
    code review (2026-09-28): `load_table_rows` unions every INSERT ever seen and never replays an
    UPDATE/DELETE, which stays correct for the other declared tables (their real migration history
    is always DELETE-then-INSERT) but is wrong for creature_template/creature_template_model - both
    have genuine hand-written point-fix UPDATEs after the original INSERT (Frozen Orb 300001's
    `flags_extra` 194->66 and `CreatureDisplayID` through several revisions,
    `data/sql/updates/db_world/2026_09_01_01.sql`). A union view kept reporting those *original*
    values as live forever, so a later re-declaration matching the stale value would have compared
    as unchanged and silently never re-applied the real fix. See
    `lib.trainer_state.load_replayed_table_rows`'s own docstring."""
    return SpellTableIndex(
        {
            spec.name: trainer_state.load_replayed_table_rows(spec.name, spec.columns, spec.key_columns)
            for spec in CREATURE_TABLES
        },
        emitted={spec.name: load_generated_table_rows(spec.name, spec.key_columns) for spec in CREATURE_TABLES},
        base={spec.name: load_base_table_rows(spec.name, spec.key_columns) for spec in CREATURE_TABLES},
        tables=CREATURE_TABLES,
    )


def render_creature_blocks(index: SpellTableIndex, dsl_classes: dict[str, list[dict]]) -> list[str]:
    """One pre-rendered SQL block per `CREATURE_TABLES` entry with something new/changed to emit,
    in `CREATURE_TABLES` order (creature_template before creature_template_model, per the T1
    handoff) - `creature_template` renders as an upsert (`sql_out.render_upsert_block`, no DELETE
    ever), `creature_template_model` as the same DELETE-then-INSERT every other declared table
    here gets (`sql_out.render_generic_table_block`) - deleting a specific (CreatureID, Idx) model
    row it's about to re-insert is fine; it's *creature_template* the linter refuses to see
    DELETEd, and *dropping a declaration* that neither table ever prunes for (see this module's
    docstring above)."""
    blocks = []
    for spec in CREATURE_TABLES:
        rows = index.rows_to_emit(spec, dsl_classes.get(spec.registry_key, []))
        if spec.name == "creature_template":
            block = sql_out.render_upsert_block(spec.name, spec.columns, spec.key_columns, rows)
            # creature_template_columns() edits of stock rows: after the full-row upserts, so they win a tie
            edits = index.rows_to_emit(spec, dsl_classes.get("creature_template_edits", []))
            edit_block = sql_out.render_update_block(spec.name, spec.columns, spec.key_columns[0], edits)
            block = "\n".join(part for part in (block, edit_block) if part)
        else:
            block = sql_out.render_generic_table_block(spec.name, spec.columns, spec.key_columns, rows)
        if block:
            blocks.append(block)
    return blocks


def check_creature_edit_conflicts(dsl_classes: dict[str, list[dict]]) -> list[str]:
    """Errors for an entry declared by both `creature_template()` (a full row) and `creature_template_columns()`
    whose values differ in a column the edit names (two owners disagreeing). Equal values are fine: that is how a
    later dungeon-creature extraction meets the raid-health declaration on a shared entry."""
    full = {int(row["entry"]): row for row in dsl_classes.get("creature_templates", [])}
    errors = []
    for edit in dsl_classes.get("creature_template_edits", []):
        other = full.get(int(edit["entry"]))
        if other is None:
            continue
        for column in edit["_update_columns"]:
            if _normalise(other.get(column)) != _normalise(edit[column]):
                errors.append(
                    f"creature_template {edit['entry']}: creature_template_columns() declares {column} = "
                    f"{edit[column]!r} but creature_template() declares {other.get(column)!r}"
                )
    return errors


def render_creature_retirement_report(
    index: SpellTableIndex, dsl_classes: dict[str, list[dict]]
) -> list[str]:
    """Report-only counterpart to `render_prune_blocks` for `CREATURE_TABLES`: a creature row a
    past run emitted that source no longer declares is never turned into a DELETE (see this
    module's docstring above) - just reported, for a human to remove by hand if they actually want
    it gone. Reuses `SpellTableIndex.rows_to_prune`'s orphan computation (circuit breaker + base-
    overlap refusal included) purely for "what's no longer declared"; nothing here ever renders a
    SQL block."""
    report: list[str] = []
    for spec in CREATURE_TABLES:
        result = index.rows_to_prune(spec, dsl_classes.get(spec.registry_key, []))
        if result.breaker_tripped:
            report.append(
                f"creature: SKIPPED checking {spec.name} for retired entries - it has rows from "
                f"previous runs but this run declared none. Check source/classes/* and source/npcs/* loaded."
            )
            continue
        for key in (*result.keys, *result.base_blocked):
            report.append(
                f"creature: {spec.name} {_key_text(spec.key_columns, key)} is no longer declared - "
                f"left in place; {spec.name} is never auto-deleted, remove by hand if wanted."
            )
    return report


# ---------------------------------------------------------------------------
# Hunter T1: item_template - lib.dsl.registry.item_template() edits columns of an *existing* stock
# item (the stock quivers become bags; every bow/gun/crossbow loses its ammo type). Same shape as
# CREATURE_TABLES above (upsert only, never pruned, retired declarations reported) with two
# differences:
#   - live state comes from apps/item-tools' overlay (`item_lib.overlay`), not trainer_state's replay
#     directly. The item system keeps its migrations in `itemization_templates_v2/` subdirectories, which
#     `trainer_state._migration_files_mentioning` (top-level *.sql only) never sees; the overlay walks them
#     recursively in bare-filename order, as the real DBUpdater does, and replays with this tool's `sql_dump`.
#   - the emitted statement is a column-limited `UPDATE ... SET <declared columns> WHERE entry IN (...)`
#     (sql_out.render_update_block reads each row's `_update_columns`), so a column nobody declared is
#     never rewritten from the replayed row - another migration or SQL the overlay does not read
#     (the frozen phase 0 set mount price and level columns) can have changed it since - and the overlay
#     reads it back (a multi-row INSERT it only read the first tuple of; T-FIX T1-1).
# ---------------------------------------------------------------------------

ITEM_TABLES = (
    TableSpec(
        "item_template", ITEM_TEMPLATE_COLUMNS, ("entry",), "item_templates", defaults=ITEM_TEMPLATE_DEFAULTS,
    ),
)


def load_live_item_template_rows() -> dict[int, dict]:
    """Every live `item_template` row by entry: base dump plus every merged and pending migration (subdirectories
    included), the frozen phase 0 and module SQL, via apps/item-tools' `item_lib.overlay.resolve_current_rows()`
    (imported lazily - it lives outside this tool). The overlay replays with this tool's own `sql_dump` and, inside
    a generate.py run, caches both passes through `sqlcorpus.replay` like the other loaders."""
    import sys

    item_tools = str(trainer_state.REPO_ROOT / "apps" / "item-tools")
    if item_tools not in sys.path:
        sys.path.append(item_tools)
    from item_lib import overlay  # noqa: PLC0415

    if sqlcorpus.active() is None:
        return overlay.get_rows()
    return overlay.resolve_current_rows()


_GENERATED_ITEM_UPDATE_RE = re.compile(
    r"UPDATE\s+`item_template`\s+SET\s+.+?\s+WHERE\s+`entry`\s+IN\s*\(([^)]+)\)\s*;", re.IGNORECASE | re.DOTALL
)


def load_generated_item_entries() -> list[dict]:
    """`{"entry": n}` for every item a generated migration still on disk edits - the item counterpart of
    `load_generated_table_rows` (that one replays INSERT/DELETE; `item_template` is emitted as an UPDATE,
    which `sql_dump` does not parse). Feeds `render_item_retirement_report` only."""
    def step(entries: dict[int, dict], path: Path) -> dict[int, dict]:
        if not _is_generated(path):
            return entries
        for match in _GENERATED_ITEM_UPDATE_RE.finditer(sqlcorpus.read_text(path)):
            for token in match.group(1).split(","):
                entries[int(token)] = {"entry": int(token)}
        return entries

    stable, volatile = trainer_state._split_stable(trainer_state._migration_files_mentioning("item_template"))
    entries = sqlcorpus.replay("generated_item_entries", None, stable, volatile, dict, step)
    return list(entries.values())


def dsl_live_data(
    talent_rows: dict[int, dict], item_rows: dict[int, dict],
    skilllineability_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    chrclasses_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    skilllineability_stock_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    skillline_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    spellitemenchantment_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    itemrandomsuffix_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    gemproperties_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    spellitemenchantmentcondition_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    skillraceclassinfo_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    charstartoutfit_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    item_dbc_rows: dict[int, dict] | Callable[[], dict[int, dict]] | None = None,
    gt_rows: dict[str, dict] | Callable[[], dict[str, dict]] | None = None,
) -> dict:
    """The `live_data` bundle `lib.dsl.registry.load_classes_dir` hands `retire_talent()`, `item_template()`,
    `override_skill_line_ability()`, `chr_class()`, `override_skill_line()` and the four `override_enchant()` family
    helpers (see `registry._active_live_data`; their stock rows are the last four keyword arguments, crafting C1,
    loaded together by `stock_enchant_loaders()`).

    `skilllineability_rows` (the live SkillLineAbility rows, base file plus promoted migrations),
    `skilllineability_stock_rows` (the stock SkillLineAbility rows `override_skill_line_ability()` edits, so removing
    a keyword restores the stock value; when it is None the live rows are the base) and
    `chrclasses_rows` (the stock ChrClasses rows) and `skillline_rows` (the stock SkillLine rows
    `override_skill_line()` edits) are keyword arguments with a `None` default so every caller that
    predates them (test_id_blocks.declared_ids, pull_dsl.py, potency_report.py, pull_talents.py --dsl) keeps working:
    the two helpers raise a clear error when their rows were not passed. Either value may be a zero-argument callable
    instead of a dict: `registry._require_live` calls it on first use, so a tool that never calls the helper does
    not pay for replaying 1000+ migrations (about 13 s for SkillLineAbility).

    Classless Hero HC1 (`lib/dsl/classes.py`): `skillraceclassinfo_rows` and `charstartoutfit_rows` are the stock rows
    `override_skill_race_class_info()` and `char_start_outfit(template=)` copy, `item_dbc_rows` the stock Item.dbc
    a bare item id of an outfit is looked up in, and `gt_rows` the `{store: {row id: value}}` template rows
    `gt_class_rows()` copies (`class_table_loaders()` builds all four lazily)."""
    return {
        "talent_rows": talent_rows,
        "item_template_rows": item_rows,
        "item_template_columns": ITEM_TEMPLATE_COLUMNS,
        "item_template_defaults": ITEM_TEMPLATE_DEFAULTS,
        "skilllineability_rows": skilllineability_rows,
        "chrclasses_rows": chrclasses_rows,
        "skilllineability_stock_rows": skilllineability_stock_rows,
        "skillline_rows": skillline_rows,
        "spellitemenchantment_rows": spellitemenchantment_rows,
        "itemrandomsuffix_rows": itemrandomsuffix_rows,
        "gemproperties_rows": gemproperties_rows,
        "spellitemenchantmentcondition_rows": spellitemenchantmentcondition_rows,
        "skillraceclassinfo_rows": skillraceclassinfo_rows,
        "charstartoutfit_rows": charstartoutfit_rows,
        "item_dbc_rows": item_dbc_rows,
        "gt_rows": gt_rows,
    }


def stock_enchant_loaders() -> dict[str, Callable[[], dict[int, dict]]]:
    """The lazy stock-row loaders `dsl_live_data` takes for the enchant / suffix / gem / condition overrides
    (crafting rework C1), as keyword arguments: `dsl_live_data(..., **stock_enchant_loaders())`."""
    from . import dbcfmt, state  # noqa: PLC0415

    return {
        "spellitemenchantment_rows": lambda: state.load_stock_rows(dbcfmt.SPELLITEMENCHANTMENT),
        "itemrandomsuffix_rows": lambda: state.load_stock_rows(dbcfmt.ITEMRANDOMSUFFIX),
        "gemproperties_rows": lambda: state.load_stock_rows(dbcfmt.GEMPROPERTIES),
        "spellitemenchantmentcondition_rows": lambda: state.load_stock_rows(dbcfmt.SPELLITEMENCHANTMENTCONDITION),
    }


def class_table_loaders(index: SpellTableIndex | None = None) -> dict[str, Callable[[], dict]]:
    """The lazy loaders `dsl_live_data` takes for the new-class helpers (Classless Hero HC1), as keyword arguments:
    `dsl_live_data(..., **class_table_loaders(index))`. `index` (the run's `SpellTableIndex`) lets `gt_class_rows()`
    copy the replayed `gt*_dbc` rows, the table the server effectively reads; without it the stock files alone are the
    template."""
    from . import dbcfmt, state  # noqa: PLC0415

    def live(store: gt_class_rows.GtStore) -> dict[int, float]:
        if index is None:
            return {}
        return {int(row["ID"]): float(row["Data"]) for row in index.live_rows(store.sql_table)}

    return {
        "skillraceclassinfo_rows": lambda: state.load_stock_rows(dbcfmt.SKILLRACECLASSINFO),
        "charstartoutfit_rows": lambda: state.load_stock_rows(dbcfmt.CHARSTARTOUTFIT),
        "item_dbc_rows": lambda: state.load_stock_rows(dbcfmt.ITEM),
        "gt_rows": lambda: gt_class_rows.template_rows(state.BASE_DBC_DIR, live),
    }


def load_dsl_live_data() -> dict:
    """`dsl_live_data` loaded from disk, for the tools besides generate.py that load source/classes/
    (pull_dsl.py, potency_report.py, pull_talents.py --dsl): without it any class file that calls
    `retire_talent()` fails to load for them, as it would for generate.py with the argument omitted."""
    from . import dbcfmt, state  # noqa: PLC0415

    return dsl_live_data(
        state.load_existing_rows(dbcfmt.TALENT), load_live_item_template_rows(),
        lambda: state.load_existing_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
        lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.SKILLLINE),
        **stock_enchant_loaders(), **class_table_loaders(),
    )


def load_item_table_index(live_rows: dict[int, dict] | None = None) -> SpellTableIndex:
    live_rows = load_live_item_template_rows() if live_rows is None else live_rows
    return SpellTableIndex(
        {"item_template": list(live_rows.values())},
        emitted={spec.name: load_generated_item_entries() for spec in ITEM_TABLES},
        base={spec.name: load_base_table_rows(spec.name, spec.key_columns) for spec in ITEM_TABLES},
        tables=ITEM_TABLES,
    )


def render_item_blocks(index: SpellTableIndex, dsl_classes: dict[str, list[dict]]) -> list[str]:
    """The `item_template` column-limited UPDATE for every declared row that differs from the live row.
    Empty when nothing differs, so a rerun after the migration applied emits nothing."""
    blocks = []
    for spec in ITEM_TABLES:
        rows = index.rows_to_emit(spec, dsl_classes.get(spec.registry_key, []))
        block = sql_out.render_update_block(spec.name, spec.columns, spec.key_columns[0], rows)
        if block:
            blocks.append(block)
    return blocks


def render_item_retirement_report(index: SpellTableIndex, dsl_classes: dict[str, list[dict]]) -> list[str]:
    """Report-only, like `render_creature_retirement_report`: an item row a past run emitted whose
    declaration is gone is left as it is - a column cannot be un-edited by omission."""
    report: list[str] = []
    for spec in ITEM_TABLES:
        result = index.rows_to_prune(spec, dsl_classes.get(spec.registry_key, []))
        if result.breaker_tripped:
            report.append(
                f"item: SKIPPED checking {spec.name} for retired entries - it has rows from previous runs "
                f"but this run declared none. Check source/world/*.py loaded."
            )
            continue
        for key in (*result.keys, *result.base_blocked):
            report.append(
                f"item: {spec.name} {_key_text(spec.key_columns, key)} is no longer declared - left in place; "
                f"{spec.name} is never auto-reverted, undo the column edit by hand if wanted."
            )
    return report


# ---------------------------------------------------------------------------
# Declared removals (WP-T, PLAN B11/§5.0): unbind_script()/unlink_spell()/
# leave_spell_group()/untrain() in lib/dsl/registry.py. A key-exact DELETE for
# a row this tool never emitted itself (stock Blizzard data, or an older
# hand-written migration) - the one sanctioned way to retract one, since the
# prune pass above only ever touches rows a *past generate.py run* emitted
# (its `_emitted` set). A declared removal must never be treated as a prune
# orphan (there's nothing in `_emitted` for it to match in the first place),
# and a prune must never be treated as a declared removal (it has no
# `RemovalSpec` - it's keyed off the *source* no longer declaring something
# this tool itself put there).
# ---------------------------------------------------------------------------


class DeclareAndRemoveConflictError(ValueError):
    """Raised when one run's source/classes/* both declares and removes the
    exact same row - e.g. `scripted_by(200095, "x")` and
    `unbind_script(200095, "x")` in the same run. Contradictory by
    construction; there is no sensible "which one wins" answer, so this
    refuses rather than picking one silently."""


@dataclass(frozen=True)
class RemovalSpec:
    removal_key: str       # Registry field holding the removal declarations (see registry.py)
    table_name: str
    key_columns: tuple[str, ...]
    declared_key: str      # dsl_classes key this removal must not also declare - see DeclareAndRemoveConflictError
    why: str                # human-readable reason, quoted into the emitted comment/report


REMOVAL_TABLES = (
    RemovalSpec(
        "script_removals", "spell_script_names", ("spell_id", "ScriptName"),
        "spell_script_names", "a rework rebinds or retires this C++ script",
    ),
    RemovalSpec(
        "linked_spell_removals", "spell_linked_spell", ("spell_trigger", "spell_effect", "type"),
        "linked_spells", "a rework removes this linked-spell relationship",
    ),
    RemovalSpec(
        "spell_group_removals", "spell_group", ("id", "spell_id"),
        "spell_groups", "a rework removes this spell from the group",
    ),
    RemovalSpec(
        "trainer_removals", "trainer_spell", ("TrainerId", "SpellId"),
        "trainer_spells", "a rework retires this trainer grant",
    ),
    RemovalSpec(
        "spell_required_removals", "spell_required", ("spell_id", "req_spell"),
        "spell_required", "a rework retires this additional trainer spell requirement",
    ),
    RemovalSpec(
        "spell_rank_removals", "spell_ranks", ("spell_id",),
        "spell_ranks", "a rework collapses this rank chain to a single spell",
    ),
    RemovalSpec(
        "bonus_removals", "spell_bonus_data", ("entry",),
        "spell_bonus_data", "the spell switched to a generated potency coefficient",
    ),
    RemovalSpec(
        "proc_removals", "spell_proc", ("SpellId",),
        "spell_procs", "a rework retires this proc (zero the DBC ProcTypeMask too - see remove_spell_proc())",
    ),
    RemovalSpec(
        "creature_spell_removals", "creature_template_spell", ("CreatureID", "Index"),
        "creature_template_spells", "a rework frees this creature spell slot",
    ),
    # Death Knight T1.
    RemovalSpec(
        "spell_threat_removals", "spell_threat", ("entry",),
        "spell_threats", "a rework removes this spell's threat override (the minted spell carries its own threat)",
    ),
    RemovalSpec(
        "creation_action_removals", "playercreateinfo_action", ("race", "class", "button"),
        "creation_actions", "a rework frees this creation action bar button",
    ),
    RemovalSpec(
        "creation_cast_removals", "playercreateinfo_cast_spell", ("raceMask", "classMask", "spell"),
        "creation_casts", "a rework stops casting this spell on new characters",
    ),
    RemovalSpec(
        "creation_skill_removals", "playercreateinfo_skills", ("raceMask", "classMask", "skill"),
        "creation_skills", "a rework stops granting this skill to new characters",
    ),
)


def load_removed_keys(table_name: str, key_columns: tuple[str, ...]) -> set[tuple]:
    """Every key that is currently **net-removed** across every generated file mentioning
    `table_name` - the removal helpers' own "emitted once" provenance.

    A genuine replay (insert clears, matching-shape delete adds), not a bare scan for a DELETE
    with the right shape - that was this function's original design, and it was wrong (review,
    2026-09-23): a removal helper's key can be one *this same tool already declared and inserted*
    in an earlier run, before the declaration was later replaced by a removal (e.g.
    `trained_by(X, ...)` in one run, `untrain(X, ...)` after the design changed). That earlier
    run's own `render_generic_table_block` DELETE-then-INSERT (its normal idempotent-rerun shape)
    emits a DELETE with the *exact same* key-column shape a removal does, so scanning for "any
    matching-shape DELETE" misread that still-live row as already removed, and
    `render_removal_blocks` silently skipped emitting the real removal - see this module's
    "Declared removals" section. Tracking net effect (mirroring `load_generated_table_rows`'s own
    INSERT/DELETE replay, just the opposite quantity - which keys are net-*removed* rather than
    which rows are net-*live*) is what makes "declared, then inserted, then later removed" and
    "declared and removed in the same run without ever being inserted" both resolve correctly.

    Only a DELETE whose own column list is exactly `key_columns` counts as *this* removal
    provenance - the removal helpers always emit that exact shape (`sql_out.
    render_delete_only_block`), so a differently-shaped DELETE (e.g. the prune pass's own
    single-column-prefix output for the same table) is someone/something else's and is skipped,
    same as before. An unparsed DELETE shape drops the whole accumulated set for the table (return
    empty) rather than guess - symmetric with `load_generated_table_rows`'s own "shrink, never
    guess" posture: fewer keys read as "already removed" only means a future run re-emits a
    harmless, idempotent DELETE, never that a real removal silently never happens."""

    def step(state: list, path: Path) -> list:
        """`state` is `[removed keys, gave_up]` (see `load_generated_table_rows`)."""
        removed, gave_up = state
        if gave_up or not _is_generated(path):
            return state
        try:
            for kind, payload in sql_dump.read_table_statements(path, table_name, ()):
                if kind == "insert":
                    for row in payload:
                        key = _row_key(row, key_columns)
                        if key is not None:
                            removed.discard(key)
                elif kind == "delete":
                    delete_cols, key_tuples = payload
                    if tuple(delete_cols) != tuple(key_columns):
                        continue
                    for values in key_tuples:
                        removed.add(tuple(_normalise(v) for v in values))
                else:  # delete_unparsed
                    print(
                        f"warning: spell_tables.py: {path} has a DELETE on {table_name} in a shape "
                        f"load_removed_keys doesn't understand; treating nothing in it as removed"
                    )
                    state[1] = True
                    return state
        except Exception as exc:  # pragma: no cover - defensive, cf. load_generated_table_rows
            print(f"warning: spell_tables.py: skipping {path} for {table_name} removals: {exc}")
        return state

    stable, volatile = trainer_state._split_stable(trainer_state._migration_files_mentioning(table_name))
    state = sqlcorpus.replay(
        "removed_keys", (table_name, tuple(key_columns)), stable, volatile, lambda: [set(), False], step,
    )
    return set() if state[1] else state[0]


def _keys_of(rows: list[dict], key_columns: tuple[str, ...]) -> set[tuple]:
    return {tuple(_normalise(r[c]) for c in key_columns) for r in rows}


def render_removal_blocks(
    dsl_classes: dict[str, list[dict]], live_keys_by_table: dict[str, set[tuple]] | None = None,
) -> tuple[list[str], list[str]]:
    """`(sql_blocks, report_lines)` for every declared removal in
    `REMOVAL_TABLES` - the counterpart to `render_blocks()`/
    `render_prune_blocks()` above for a row this tool never emitted itself.
    Every emitted key also gets a report line (never silent about a
    removal), a key with no match anywhere in the base dump/migrations/
    module SQL/the frozen phase 0 gets a `WARNING:` line (almost always a
    typo) but is still emitted - the DELETE is idempotent either way (it
    matches nothing, so it's a harmless no-op), and refusing outright would
    be worse than a false positive: the same key could legitimately have
    been removed already by an *older hand-written* migration that
    `trainer_state.load_table_rows` (a union of INSERTs, no DELETE replay -
    see its docstring) still reads as live. A key this same run also
    *declares* raises `DeclareAndRemoveConflictError` rather than silently
    picking a side.

    `live_keys_by_table` (optional): `{table_name: {key tuples}}` for tables the caller already
    scanned elsewhere - `generate.py` passes `SpellTableIndex.live_keys()` for the three
    `REMOVAL_TABLES` entries that are also `SPELL_TABLES` (`spell_script_names`,
    `spell_linked_spell`, `spell_group`) plus `TrainerIndex.existing_trainer_spells`'s own keys
    for `trainer_spell`, so this doesn't re-scan the base dump + every migration a second time per
    table on every run (review, 2026-09-23). Falls back to a fresh `trainer_state.load_table_rows`
    scan per table (the original behavior, still covers module SQL and the frozen phase 0 via
    `_migration_files_mentioning`) for any table not present in the map, so this
    still works standalone (e.g. in tests) with no caller-side plumbing required."""
    blocks: list[str] = []
    report: list[str] = []
    for spec in REMOVAL_TABLES:
        removals = dsl_classes.get(spec.removal_key, [])
        if not removals:
            continue
        removal_keys = _keys_of(removals, spec.key_columns)
        declared_keys = _keys_of(dsl_classes.get(spec.declared_key, []), spec.key_columns)
        conflict = removal_keys & declared_keys
        if conflict:
            texts = ", ".join(_key_text(spec.key_columns, k) for k in sorted(conflict, key=repr))
            raise DeclareAndRemoveConflictError(
                f"{spec.table_name}: this run both declares and removes the same row(s): {texts}"
            )
        if live_keys_by_table is not None and spec.table_name in live_keys_by_table:
            live_keys = live_keys_by_table[spec.table_name]
        else:
            live_keys = _keys_of(
                [r for r in trainer_state.load_table_rows(spec.table_name) if all(c in r for c in spec.key_columns)],
                spec.key_columns,
            )
        already_removed = load_removed_keys(spec.table_name, spec.key_columns)
        to_emit = sql_out.stable_key_sort(removal_keys - already_removed)
        if not to_emit:
            continue
        for key in to_emit:
            if key not in live_keys:
                report.append(
                    f"WARNING: {spec.table_name} removal {_key_text(spec.key_columns, key)} doesn't exist "
                    f"anywhere (base dump, migrations, module SQL, the frozen phase 0) - check for a typo."
                )
        for key in to_emit:
            report.append(f"removal: {spec.table_name} {_key_text(spec.key_columns, key)} - {spec.why}")
        comment = (
            f"-- Declared removal: {len(to_emit)} {spec.table_name} row(s) no longer wanted - "
            f"{spec.why} (unbind_script()/unlink_spell()/leave_spell_group()/untrain()/"
            f"unbind_bonus_coefficients()/remove_spell_proc(), source/classes/*)."
        )
        blocks.append(sql_out.render_delete_only_block(spec.table_name, spec.key_columns, to_emit, comment))
    return blocks, report
