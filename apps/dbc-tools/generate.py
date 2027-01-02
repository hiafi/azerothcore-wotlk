#!/usr/bin/env python3
"""
DBC build pipeline — forward generator.

Reads source/ids.yaml, every file under source/spells/*.csv and
source/talents/*.yaml (legacy per-table format, still used by classes not
yet migrated), and source/classes/* (the DSL from .agents/plans/
spell-source-dsl/spell-source-dsl.PLAN.md — one file or a directory of a few
per class; all 9 classes have migrated and split as of that plan's Phase 5 —
see apps/dbc-tools/source/classes/README.md), builds full-width DBC rows,
and produces:
  1. A pending world-DB SQL migration (data/sql/updates/pending_db_world/) —
     load-bearing: this alone is enough for the server (see
     docs/archive/dbc-build-pipeline.md's "Key finding"). Only written if at least
     one table's reserved-block content, or an explicit existing-row edit,
     actually differs from what's already live — see
     lib/resolve.py's `reserved_range_changed` — so a run touching nothing
     of substance (a pure source reorganization, e.g.) prints "nothing to
     emit" instead of a fresh no-op migration every time.
  2. A client patch: loose files under var/dbc-patch/DBFilesClient/ *and* an
     MPQ at var/dbc-patch/patch-Z.mpq — cosmetic-but-necessary, what the
     client actually renders (name, icon, tooltip, talent frame).
  3. The same bytes copied into env/dist/data/dbc/ if that directory exists.

Usage: python3 apps/dbc-tools/generate.py [--no-prune] [--check [--class NAME]] [--only items] [--no-cache]
                                          [--rebuild-cache] [--allow-item-drop] [--scope NAME[,NAME...]]
                                          [--allow-drop] [--deployed-patch PATH]

  --no-prune       skip the prune pass (rows an earlier run emitted that source/classes/*
                   no longer declares are left live instead of being deleted)
  --check          read-only gate: lints and the generated-header staleness check, no SQL or patch
  --class NAME     with --check only: lint one class's declarations (source/classes/NAME) and its generated header
                   instead of the whole tree. Not a substitute for a plain --check before a deploy: it does not load
                   the legacy CSV/YAML sources, source/npcs or source/world, and cannot see duplicate ids across
                   classes. Refused for a run that writes anything: the reserved id blocks, the client patch and
                   the prune pass are global, so a write run always covers every class.
  --only items     emit only the item blocks (item_template upserts and edits, item_itemization, item_budget_variant,
                   item_dbc) and the item_ids.lock lines, and repack the DEPLOYED patch-Z.mpq replacing only Item.dbc,
                   so in-flight spell, talent and creature edits reach neither the SQL nor the client. Refused up front
                   with no deployed patch-Z (no lib/local_config.py, or no Data/patch-Z.mpq under DEPLOY_ROOT). With
                   --check: the item checks and lints only, no spell lints or header gate (a missing deployed patch-Z
                   is a WARNING there). Not combinable with --class.
  --scope NAME[,NAME...]
                   a write run for one scope (source/scopes.yaml: a dungeon such as deadmines or shadowfang_keep, a
                   class, a tool NPC set), or several. Everything is loaded and built as in a full run, then only the
                   rows the scope owns are written: the reserved-block DELETEs narrow to its reservation ranges, every
                   other statement keeps only its rows, and the DEPLOYED patch-Z is repacked with only its rows
                   swapped in (every other row stays as deployed). Rows of other scopes (in-flight work) reach neither
                   the SQL nor the client. Stops when a scope row needs a row of another owner that is not live yet,
                   or when a whole-file output (a lock, ItemSpellCopies.h, the client Lua tables) changes outside the
                   scope. `--scope items` is `--only items`. Refused up front without a deployed patch-Z (or
                   --deployed-patch), and with --check or --class.
  --allow-drop     write anyway when the drop guard finds that this run would delete a custom row that is live
                   (world DB via $DBC_TOOLS_MYSQL or LIVE_DB_MYSQL in this or, in a worktree, the main checkout's
                   lib/local_config.py) or deployed (patch-Z) but that no SQL file of this checkout ever wrote, or
                   rewrite a live row whose live content no SQL file of this checkout wrote: typically a stale branch
                   about to wipe or revert another branch's rows. Every write run checks this. Revs already written
                   are checked before db-import by check_pending.py.
  --deployed-patch PATH
                   the patch-Z.mpq to treat as deployed (the drop guard's client half, and the archive --scope and
                   --only items repack) instead of DEPLOY_ROOT/Data/patch-Z.mpq; a run given this deploys nothing.
                   $DBC_TOOLS_DEPLOYED_PATCH does the same (the worktree way).
  --allow-item-drop
                   write anyway when the deployed patch-Z's Item.dbc holds custom item ids (70000-89999) that this
                   run's Item.dbc lacks. Without it such a run (full or --only items) stops before writing anything:
                   shipping it blank-icons those items on every client (typically a checkout without newer item
                   declarations, e.g. the minted item variants; merge that branch first). --check only warns.
  --no-cache       do not read or write the on-disk cache of replayed SQL state (var/dbc-tools-cache/)
  --rebuild-cache  ignore what the cache holds, replay everything, and write the cache afresh
  -h, --help       print this message and exit
"""

from __future__ import annotations

import hashlib
import sys
import tempfile
import time
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[2]
TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import build, dbcfile, dbcfmt, lint, mpq_writer, patch_out, resolve, source, sql_out, state  # noqa: E402
from lib import gcd_haste, header_gen, potency_sheet, spell_tables, superseded_ranks  # noqa: E402
from lib import sqlcorpus, stale_overlay, trainer_pricing, trainer_state  # noqa: E402
from lib import dungeon_checks, dungeon_heroic, heroic_templates, item_emit, item_ids, item_variants  # noqa: E402
from lib import dungeon_encounters, normal_boss_health  # noqa: E402
from lib import item_key_refs  # noqa: E402
from lib import weapon_spell_power  # noqa: E402
from lib import lfg_dungeons as lfg_finder  # noqa: E402
from lib import loot_tables  # noqa: E402
from lib import item_labels  # noqa: E402
from lib import item_set_members  # noqa: E402
from lib import item_spell_copies  # noqa: E402
from lib import item_limits  # noqa: E402
from lib import enchant_tables  # noqa: E402
from lib import char_titles, class_tables, gt_class_rows  # noqa: E402
from lib import item_sets  # noqa: E402
from lib import patch_repack  # noqa: E402
from lib import drop_guard, scope as scope_lib  # noqa: E402
from bootstrap import load_spell_ranks_chains  # noqa: E402
from lib.dsl import items as dsl_items  # noqa: E402
from lib.dsl import registry as dsl_registry  # noqa: E402
from lib.lazy import Lazy  # noqa: E402

KNOWN_FLAGS = {"--no-prune", "--check", "--no-cache", "--rebuild-cache", "--allow-item-drop", "--allow-drop"}
# `--only NAME`: the run scopes that parse_args accepts. A valid one is returned in the flag set as `--only=NAME`.
ONLY_SCOPES = ("items",)

# PLAN P2b step 4: adopted class by class, inside each class's own pass - not a side effect of
# every generate.py run. Extend this tuple when a pass is ready to start generating/relying on its
# own Generated/<Class>Data.h (warlock first, in P4).
CLASSES_WITH_GENERATED_HEADERS = ("warlock", "paladin", "hunter", "shaman", "deathknight", "rogue", "warrior")
GENERATED_HEADER_DIR = REPO_ROOT / "src" / "server" / "game" / "Entities" / "Unit" / "Generated"
from lib.reuse import ReuseContext  # noqa: E402

SOURCE_DIR = TOOL_ROOT / "source"
BASE_DBC_DIR = state.BASE_DBC_DIR
PENDING_SQL_DIR = REPO_ROOT / "data" / "sql" / "updates" / "pending_db_world"
# Classless Hero HC1: the declared gt_class_rows() values, the client half's input for patch_gt_tables.py (patch-Y).
GT_CLASS_ROWS_PATH = REPO_ROOT / "var" / "dbc-patch" / "gt-tables" / gt_class_rows.CLASS_TSV_NAME

SECONDARY_TABLES = {
    "spellcasttimes": dbcfmt.SPELLCASTTIMES,
    "spellduration": dbcfmt.SPELLDURATION,
    "spellrange": dbcfmt.SPELLRANGE,
    "spellradius": dbcfmt.SPELLRADIUS,
}

# trainer_spell's real columns (data/sql/base/db_world/trainer_spell.sql),
# minus the synthetic "id" lib.dsl.registry.trained_by() adds only for its
# own duplicate-declaration bookkeeping - see Registry's docstring.
TRAINER_SPELL_COLUMNS = (
    "TrainerId", "SpellId", "MoneyCost", "ReqSkillLine", "ReqSkillRank",
    "ReqAbility1", "ReqAbility2", "ReqAbility3", "ReqLevel", "VerifiedBuild",
)


def _tooltip_var_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """Declared tooltip_vars() entries as SpellDescriptionVariables.dbc rows, keyed by ID. Client-only
    (potency-system.PLAN.md P9): no SQL state to diff against, so every declared row goes into every
    patch build, merged over the stock file like the other client tables."""
    return {e["id"]: {"ID": e["id"], "Variables": e["Variables"]} for e in dsl_rows}


def _spell_category_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """Declared spell_category() entries as SpellCategory.dbc rows, keyed by ID. The server half is
    the SPELL_TABLES `spellcategory_dbc` delta (spell_tables.py); this is the client half, merged over
    the stock file into the patch on every build like tooltip_vars (Paladin T1, plan defect P1)."""
    return {int(r["ID"]): {"ID": int(r["ID"]), "Flags": int(r["Flags"])} for r in dsl_rows}


def _skill_line_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """Declared override_skill_line() entries as SkillLine.dbc rows, keyed by ID (crafting rework C2). The server half
    is the SPELL_TABLES `skillline_dbc` delta; this is the client half, merged over the stock file into patch-Z on every
    build. override_skill_line() itself stops the run when the stock file (the base layer) is missing."""
    return {int(r["ID"]): {c: r[c] for c in dbcfmt.SKILLLINE.columns} for r in dsl_rows}


def _spell_category_base_error(rows: dict[int, dict], base_dir: Path) -> str | None:
    """Declared categories need the stock SpellCategory.dbc as the patch's base layer; without it
    the client would not know the category (sibling spells stay clickable). None when fine."""
    path = base_dir / dbcfmt.SPELLCATEGORY.dbc_filename
    if rows and not path.is_file():
        return (
            f"spell_category() declared ({', '.join(str(i) for i in sorted(rows))}) but no stock "
            f"{dbcfmt.SPELLCATEGORY.dbc_filename} at {path} - extract DBFilesClient/"
            f"{dbcfmt.SPELLCATEGORY.dbc_filename} from the highest-numbered client patch-enUS MPQ that "
            f"holds it into that directory (see .agents/docs/systems/dbc-tools.md)"
        )
    return None


def _spell_rune_cost_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """Declared spell_rune_cost() entries as SpellRuneCost.dbc rows, keyed by ID. The server half is the SPELL_TABLES
    `spellrunecost_dbc` delta (spell_tables.py); this is the client half, merged over the stock file into the patch on
    every build like spell_category (Death Knight T1). Column order is Blood, Unholy, Frost (dbcfmt.SPELLRUNECOST)."""
    return {
        int(r["ID"]): {
            "ID": int(r["ID"]), "Blood": int(r["Blood"]), "Unholy": int(r["Unholy"]), "Frost": int(r["Frost"]),
            "RunicPower": int(r["RunicPower"]),
        }
        for r in dsl_rows
    }


def _spell_rune_cost_base_error(rows: dict[int, dict], base_dir: Path) -> str | None:
    """Declared rune costs need the stock SpellRuneCost.dbc as the patch's base layer: without it the client would not
    know the cost and the patch could not carry the row. None when fine."""
    path = base_dir / dbcfmt.SPELLRUNECOST.dbc_filename
    if rows and not path.is_file():
        return (
            f"spell_rune_cost() declared ({', '.join(str(i) for i in sorted(rows))}) but no stock "
            f"{dbcfmt.SPELLRUNECOST.dbc_filename} at {path} - copy it from the worldserver's DBC directory "
            f"(ac-worldserver:/azerothcore/env/dist/data/dbc/{dbcfmt.SPELLRUNECOST.dbc_filename}) into that "
            f"directory (see .agents/docs/systems/dbc-tools.md)"
        )
    return None


def _rune_cost_errors(spell_entries: list[dict], dsl_classes: dict, ids_cfg: dict) -> list[str]:
    """The spell_rune_cost() ERRORs, for `--check` and the full run alike: a spell whose RuneCostID is in the
    spellrunecost block with no declaration, and a declaration with no stock file to merge into."""
    errors = lint.check_undeclared_spell_rune_costs(
        spell_entries, {int(r["ID"]) for r in dsl_classes["spell_rune_costs"]}, ids_cfg.get("spellrunecost"),
    )
    base_error = _spell_rune_cost_base_error(_spell_rune_cost_rows(dsl_classes["spell_rune_costs"]), BASE_DBC_DIR)
    if base_error:
        errors.append(base_error)
    return errors


_GCD_CHECK_PREFIX = "gcd haste (--check, stock approximation): "


def _gcd_haste_check_warnings(
    spell_entries: list[dict], talents: dict, dsl_classes: dict, stock_spells: dict[int, dict], ids_cfg: dict,
) -> list[str]:
    """`--check` dry run of the full run's GCD-haste computation (Death Knight T1, step 6): the first P0 deploy
    stopped at `ERROR: gcd haste: ... all-zero SpellClassMask`, which `--check` could not show (the hunter T1-10
    shape). Runs `_gcd_haste_entries` over the *stock* Spell / Talent / TalentTab / SkillLineAbility rows with the
    declared rows laid over them, the superseded-rank map the full run uses, and `trainer_taught` = the declared
    `trained_by()` spells. Everything it finds is a WARNING (it is an approximation: promoted migrations are not
    replayed, so it cannot flip `--check`'s exit code); the full run keeps the authoritative ERRORs. Returns the
    message texts.

    **The superseded-rank map is required, not optional.** The handoff said `superseded={}`; with it the stock
    inputs print six lines on the tree of 2026-10-23 (three Paladin aura bit conflicts, two Hunter melee / ranged bit
    overlaps, Hunter Black Arrow bit 7), because the stock rows still list the ranks the single-rank conversion
    collapsed (Retribution Aura 10298, Mongoose Bite 14269, ...) as learnable. The map (`superseded_ranks`, 2148
    ranks from `spell_ranks` plus the DSL survivors) is cheap and is what the full run passes; with it the committed
    tree prints nothing. Promoted rows were not the cause (a promoted-aware variant printed the same six lines)."""
    stock_secondary = {name: list(state.load_stock_rows(table).values()) for name, table in SECONDARY_TABLES.items()}
    superseded = superseded_ranks.superseded_ranks(
        load_spell_ranks_chains(), superseded_ranks.survivor_ids(dsl_classes["spells"]),
    )
    prefix = _GCD_CHECK_PREFIX
    try:
        _entries, result = _gcd_haste_entries(
            spell_entries, talents, dsl_classes["spells"], superseded,
            {int(r["SpellId"]) for r in dsl_classes["trainer_spells"]}, stock_spells,
            state.load_stock_rows(dbcfmt.TALENT), state.load_stock_rows(dbcfmt.TALENTTAB),
            state.load_stock_rows(dbcfmt.SKILLLINEABILITY), stock_secondary, ids_cfg,
        )
    except gcd_haste.GcdHasteError as error:
        return [prefix + str(error)]
    return [prefix + message for message in (*result.errors, *result.warnings)]


def _trainer_spells_to_emit(rows: list[dict], live: dict[tuple[int, int], dict]) -> list[dict]:
    """Drops any priced trainer_spell row that's already live with
    identical values — same "no-op rerun stays a no-op" property the DBC
    tables get from lib/resolve.py's new/edited/unchanged split, just
    reimplemented here since trainer_spell has no reserved-ID-range concept
    for resolve.resolve_rows to key off.

    `live` must be a *replay* (trainer_pricing.replay_trainer_spells), not
    TrainerIndex.existing_trainer_spells's INSERT union: the union ignores
    UPDATE and DELETE, so a row a later file updated or removed still reads
    as its last INSERT."""
    to_emit = []
    for row in rows:
        existing = live.get((row["TrainerId"], row["SpellId"]))
        if existing and all(existing.get(c) == row.get(c) for c in TRAINER_SPELL_COLUMNS):
            continue
        to_emit.append(row)
    return to_emit


def _priced_trainer_spells(dsl_classes: dict, trainer_index: trainer_state.TrainerIndex) -> list[dict]:
    """The trainer_spell rows to emit after applying source/trainer_pricing.py: the live rows of every
    priced trainer plus every trained_by() declaration, priced from the learn-level curve, and the
    discounted stock trainers' rows at a fraction of their hand-written price, minus what is already
    live (a replay over all files). Warns about a listed trainer with no live NPC."""
    policy = trainer_pricing.load_policy()
    live = trainer_pricing.replay_trainer_spells()
    removed = {(int(r["TrainerId"]), int(r["SpellId"])) for r in dsl_classes["trainer_removals"]}
    priced_ids, skipped = trainer_pricing.live_priced_trainer_ids(policy, trainer_index)
    for trainer_id, problems in skipped:
        print(f"WARNING: trainer pricing: TrainerId {trainer_id} is in PRICED_TRAINER_IDS but has no live NPC, "
              f"skipped ({'; '.join(problems)})")
    priced = trainer_pricing.priced_trainer_spells(
        dsl_classes["trainer_spells"], live, priced_ids, removed, policy,
    )
    if policy.discounted_ids:
        priced = trainer_pricing.discount_stock_trainer_spells(
            priced, live, trainer_pricing.replay_hand_written_trainer_spells(policy), removed, policy,
        )
    return _trainer_spells_to_emit(priced, live)


def _block_ids(id_range: dict, edited_ids: list[int]) -> set[int]:
    """Every id a reserved block covers: its range less its `foreign` ids (`source.foreign_ids`), and its edited
    (stock) ids."""
    return {*range(int(id_range["start"]), int(id_range["end"]) + 1), *edited_ids} - source.foreign_ids(id_range).keys()


def _foreign_id_errors(spell_entries: list[dict], ids_cfg: dict, prefix: str = "") -> bool:
    """Prints an ERROR per spell declared on a `foreign` id of the spell block (another owner's, e.g. mod-transmog's
    200100) and says whether there was one: the run stops before writing anything."""
    errors = source.foreign_id_errors(spell_entries, ids_cfg["spell"])
    for error in errors:
        print(f"ERROR: {prefix}{error}")
    return bool(errors)


def _pending_dependency_notes(depends_on: dict[str, list[Path]]) -> list[str]:
    """One note per dropped block whose content sits only in second-pass files (`_drop_unchanged_blocks`'
    `dependencies`): those files must ship, since nothing else writes that content."""
    lines = []
    for name, files in sorted(depends_on.items()):
        shown = [p.name for p in files if PENDING_SQL_DIR in p.parents or trainer_state.CUSTOM_SQL_DIR in p.parents]
        if shown:
            lines.append(
                f"note:   {name}: not re-emitted because its content is in pending file(s) {', '.join(shown)}; "
                f"they must ship (do not delete, squash away or regenerate them without this content)"
            )
    return lines


def _drop_unchanged_blocks(
    blocks: list[tuple], force: set[str] | frozenset[str] = frozenset(),
    applied=None, dependencies: dict | None = None,
) -> tuple[list[tuple[object, dict, list[dict], list[int]]], int]:
    """Filters a `(table, id_range, rows, edited_ids, existing_rows)` list
    (the 5-tuple shape - one extra element, `existing_rows`, over what
    `sql_out.emit_pending_sql` itself wants) down to the 4-tuple shape it
    does want, dropping any table whose block would be a pure no-op -
    re-deleting and re-reinserting exactly what's already live - per
    `lib.resolve.reserved_range_changed`. Returns `(filtered_blocks,
    n_dropped)`.

    Without this, `generate.py` used to emit a fresh, differently-timestamped
    migration touching every table with *any* reserved-block content on
    every single run, regardless of whether that run's source data changed
    it at all - real content is always non-empty for these tables (there's
    always some custom spell/talent/etc.), so in practice a run was close to
    never a true no-op even when nothing had actually changed, making it
    hard to tell "this run has real content changes" apart from "this run
    only reorganized/relabeled source with zero build-output effect" (see
    .agents/plans/spell-source-dsl/spell-source-dsl.PLAN.md's readability
    work, which hit exactly this while confirming a pure file-split changed
    nothing).

    `force` names tables (`DbcTable.name`) kept regardless: the stale overlay check (lib/stale_overlay.py) found
    live reserved-block rows that `existing_rows` (promoted state only) cannot show.

    `applied` (`{DbcTable.name: rows}`, or a `table -> rows` function asked only for a block promoted state calls
    changed): the table as db-import leaves it, the promoted files plus every
    `pending_db_world` rev, custom and module file in update order (`state.load_applied_rows`). A block
    that differs from promoted state but not from that is dropped too: its content already sits in a pending rev, which
    db-import applies anyway. Without it every run re-emitted each block whose current version had not been promoted
    yet (a no-change full run always wrote a rev: spell 200000-399999 plus the stock-id edits, skilllineability,
    item; dbc-replay-fix). `existing_rows` stays promoted-only for every other question (state.py's docstring); a
    rev this run writes is written after this check, so it is never part of `applied`. A table missing from
    `applied` is judged on promoted state alone, as before.

    Every pending file on disk counts (db-import applies every one in the working tree), so a block dropped this way
    depends on files that may not be committed yet. `dependencies` (a dict, filled in): `{table name: [file, ...]}`,
    the second-pass files that changed the block's rows (`applied` rows' `sources`), so the run can name them."""
    filtered = []
    n_dropped = 0
    for table, id_range, rows, edited_ids, existing_rows in blocks:
        name = getattr(table, "name", None)
        keep = name in force or resolve.reserved_range_changed(
            rows, table.index_column, id_range, edited_ids, existing_rows,
        )
        if keep and name not in force and applied is not None:
            applied_rows = applied(table) if callable(applied) else applied.get(name)
            if applied_rows is not None:
                keep = _changed_against_applied(table.index_column, id_range, rows, edited_ids, applied_rows)
                sources = getattr(applied_rows, "sources", None)
                if not keep and dependencies is not None and sources:
                    files = {p: None for row_id in sorted(sources) for p in sources[row_id]}
                    dependencies[name] = sorted(files, key=lambda p: p.name)
        if keep:
            filtered.append((table, id_range, rows, edited_ids))
        else:
            n_dropped += 1
    return filtered, n_dropped


def _changed_against_applied(
    index_column: str, id_range: dict, rows: list[dict], edited_ids: list[int], applied_rows: dict[int, dict],
) -> bool:
    """Whether a block would change the table as db-import leaves it (`_drop_unchanged_blocks`' `applied`): an edited
    id whose built row differs from the applied one (or that is not applied at all), a stale-overlay delete of an id
    still applied, or reserved-block content that differs (`resolve.reserved_range_changed`)."""
    built = {row[index_column]: row for row in rows}
    for row_id in edited_ids:
        want, have = built.get(row_id), applied_rows.get(row_id)
        if want is None:
            if have is not None:
                return True  # a delete (stale overlay) of a row still there
        elif have is None or not resolve._rows_equal(want, have):
            return True
    return resolve.reserved_range_changed(rows, index_column, id_range, [], applied_rows)


def _gcd_haste_entries(
    spell_entries: list[dict], talents: dict, dsl_spells: list[dict], superseded: dict[int, int],
    trainer_taught: set[int], existing_spells: dict[int, dict], existing_talents: dict[int, dict],
    existing_talenttabs: dict[int, dict], existing_skilllineabilities: dict[int, dict],
    existing_secondary: dict[str, list[dict]], ids_cfg: dict,
) -> tuple[list[dict], gcd_haste.Result]:
    """melee-haste-gcd T1: the per-class GCD-haste aura entries, computed from the merged spell data (base
    DBC + promoted migrations, with this run's source rows laid over them). See lib/gcd_haste.py. Built with
    a throwaway ReuseContext so no secondary-table row is minted for the comparison alone."""
    policy = gcd_haste.load_policy()
    scratch = ReuseContext(existing_secondary, ids_cfg)
    spells = gcd_haste.merged_spell_rows(
        existing_spells, (build.build_spell_row(e, scratch) for e in spell_entries),
    )
    abilities = {**existing_skilllineabilities}
    abilities.update({int(r["ID"]): r for r in map(build.build_skilllineability_row, talents["skill_line_abilities"])})
    talent_rows = {**existing_talents}
    talent_rows.update({int(r["ID"]): r for r in map(build.build_talent_row, talents["talents"])})
    tab_rows = {**existing_talenttabs}
    tab_rows.update({int(r["ID"]): r for r in map(build.build_talenttab_row, talents["tabs"])})
    learnable = gcd_haste.learnable_spell_ids(
        abilities.values(), talent_rows.values(), gcd_haste.dsl_player_castable_ids(dsl_spells), policy,
        gcd_haste.pet_talent_tab_ids(tab_rows.values()), set(superseded) - trainer_taught,
    )
    result = gcd_haste.compute(spells, learnable, policy, set(superseded) - trainer_taught)
    if result.errors:
        return [], result
    return gcd_haste.aura_entries(result, policy), result


def _pet_skill_lines() -> set[int]:
    """Every skill line a hunter pet family teaches on (CreatureFamily.dbc), or an empty set without the stock
    file (callers add the shared line 270 themselves)."""
    lines: set[int] = set()
    if (BASE_DBC_DIR / dbcfmt.CREATUREFAMILY.dbc_filename).is_file():
        for family_lines in superseded_ranks.family_skill_lines(state.load_stock_rows(dbcfmt.CREATUREFAMILY)).values():
            lines.update(family_lines)
    return lines


def _creature_family_missing_warning(rows: list[dict]) -> str | None:
    """The hunter family lint's rule (d) needs the stock CreatureFamily.dbc to know the pet skill lines; without it
    only line 270 is known. A WARNING line when custom class-set-9 spells exist and the file is missing, else None."""
    if (BASE_DBC_DIR / dbcfmt.CREATUREFAMILY.dbc_filename).is_file():
        return None
    if not any(
        int(row["ID"]) >= lint._CUSTOM_SPELL_ID_START and int(row.get("SpellClassSet") or 0) == 9 for row in rows
    ):
        return None
    return (
        f"WARNING: hunter family lint: no stock {dbcfmt.CREATUREFAMILY.dbc_filename} in "
        f"{BASE_DBC_DIR.relative_to(REPO_ROOT)}, so rule (d) only knows skill line 270 and misses a spell "
        f"taught on a family's own line - copy it from the worldserver's DBC directory "
        f"(ac-worldserver:/azerothcore/env/dist/data/dbc/)"
    )


def _class_trainer_ids() -> set[int]:
    """TrainerIds that teach a class: the priced allow-list (source/trainer_pricing.py) plus every `trainer` row
    of Type 0 (class) in the base dump."""
    ids = set(trainer_pricing.load_policy().priced_ids)
    ids.update(int(r["Id"]) for r in spell_tables.load_base_table_rows("trainer") if int(r["Type"]) == 0)
    return ids


def _proc_shadow_inputs(
    spell_table_index, dsl_classes: dict, talents: dict, existing_talents: dict,
) -> tuple[list[dict], set[int], dict[int, list[int]]]:
    """`(live spell_proc rows, SpellIds deleted this run, rank chains)` for `lint.check_shadowed_spell_procs`. The
    chains are `spell_ranks` (base dump, minus the `unrank_spells()` removals, whose spells are their own first rank)
    overlaid by the talent rank chains (Talent.dbc and the declared talents)."""
    removed_ranks = {int(r["spell_id"]) for r in dsl_classes["spell_rank_removals"]}
    chains: dict[int, list[int]] = {}
    for first, members in load_spell_ranks_chains().items():
        ordered = [spell for spell, _rank in sorted(members, key=lambda m: m[1]) if spell not in removed_ranks]
        for spell in ordered:
            chains[spell] = ordered
    chains.update(lint.build_talent_rank_chains(existing_talents, talents["talents"]))
    removed = {int(r["SpellId"]) for r in dsl_classes["proc_removals"]}
    removed |= {int(key[0]) for key in spell_tables.pruned_keys(spell_table_index, dsl_classes, "spell_proc")}
    # A replay (DELETEs applied), not live_rows(): a union of INSERTs keeps a chain row a later migration deleted
    # (-47580) and would report its per-rank rows as shadowed.
    live = trainer_state.load_replayed_table_rows("spell_proc", spell_tables.SPELL_PROC_COLUMNS, ("SpellId",))
    return live, removed, chains


def _t1_content_warnings(
    dsl_classes: dict, talents: dict, spell_entries: list[dict], built_rows: list[dict], base_spells: dict[int, dict],
    live_skilllineabilities: list[dict], proc_shadow_inputs: tuple | None = None,
    undeclared_scan_class_set: int | None = None, declared_elsewhere: frozenset[int] | set[int] = frozenset(),
) -> list[str]:
    """The shaman-T1 spell-content lints (lib/lint.py), over the full declared population. One function for the
    `--check` block and the full run, so a `--check` session sees what the full run would print (hunter T1-10).
    `built_rows` is every declared entry built (aligned with `spell_entries`); `base_spells` the rows behind them
    (the promoted-aware live Spell.dbc in the full run, the stock client file in `--check`);
    `live_skilllineabilities` the live SkillLineAbility rows (empty in `--check`, which only sees the declared
    ones). `proc_shadow_inputs` is `_proc_shadow_inputs(...)`; without it the shadowed-proc check is skipped.
    `undeclared_scan_class_set` narrows the scan for UNDECLARED stock spells (`check_totem_tools`) to the stock rows of
    one SpellClassSet: a scoped `--check --class` only declares one class's spells, so every other class's stock
    spells would read as undeclared. `declared_elsewhere` are spell ids a scoped run knows another source declares (the
    legacy CSVs), which that scan must not report either."""
    spell_lookup = {**base_spells, **{int(r["ID"]): r for r in built_rows}}
    sla_rows = [
        {"Spell": int(e["spell_id"]), "SkillLine": int(e["skill_line"])} for e in talents["skill_line_abilities"]
    ] + [{"Spell": int(r["Spell"]), "SkillLine": int(r["SkillLine"])} for r in live_skilllineabilities]
    talent_rank_ids = {
        int(rank) for entry in talents["talents"] for rank in (entry.get("rank_spell_ids") or []) if rank
    }
    trainer_spells = dsl_classes["trainer_spells"]
    warnings: list[str] = []
    warnings += lint.check_creature_spell_rows(dsl_classes["creature_template_spells"], set(spell_lookup))
    scan_spells = base_spells if undeclared_scan_class_set is None else {
        spell_id: row for spell_id, row in base_spells.items()
        if int(row.get("SpellClassSet") or 0) == undeclared_scan_class_set and spell_id not in declared_elsewhere
    }
    warnings += lint.check_totem_tools(spell_entries, built_rows, base_spells=scan_spells)
    warnings += lint.check_hidden_learned_spells(
        spell_entries, built_rows, sla_rows, {int(r["SpellId"]) for r in trainer_spells}, talent_rank_ids,
        _pet_skill_lines(),
    )
    warnings += lint.check_ground_effect_haste(spell_entries, built_rows)
    warnings += lint.check_spell_proc_rows(dsl_classes["spell_procs"], spell_lookup)
    if proc_shadow_inputs is not None:
        warnings += lint.check_shadowed_spell_procs(dsl_classes["spell_procs"], *proc_shadow_inputs)
    warnings += lint.check_trainer_spell_level(trainer_spells, spell_lookup, _class_trainer_ids())
    # Death Knight T1: spell_threat() / creation_*() reference spells the loader never validates, and the rune-cost
    # lints (RuneCostID without PowerType 5, a free cast, a duplicate of a stock row).
    # (.get: callers that hand-build a partial `dsl_classes`, like the shaman wiring test, declare none of these.)
    warnings += lint.check_spell_threat_rows(dsl_classes.get("spell_threats", []), set(spell_lookup))
    warnings += lint.check_creation_rows(
        dsl_classes.get("creation_actions", []), dsl_classes.get("creation_casts", []), set(spell_lookup),
    )
    rune_costs = dsl_classes.get("spell_rune_costs", [])
    rune_cost_file = BASE_DBC_DIR / dbcfmt.SPELLRUNECOST.dbc_filename
    warnings += lint.check_spell_rune_costs(
        spell_entries, built_rows, state.load_stock_rows(dbcfmt.SPELLRUNECOST) if rune_cost_file.is_file() else None,
        rune_costs,
    )
    return warnings


def _merge_npc_declarations(dsl_classes: dict, dsl_npcs: dict, source_dir: str = "source/npcs/") -> None:
    """Fold a non-class source directory's declarations (`source/npcs/*.py`, `source/world/*.py` -
    loaded by the same `load_classes_dir`) into the class registry's merged dict, in place. Lists
    concatenate; the two var-name dicts update. An entry declared in both places (any merged key) is
    an error, like a duplicate within one directory."""
    for key in dsl_registry.MERGE_KEYS:
        declared = {entry.get("_dedup_id", entry.get("id")) for entry in dsl_classes[key]}
        for entry in dsl_npcs[key]:
            dedup_id = entry.get("_dedup_id", entry.get("id"))
            if dedup_id in declared:
                raise dsl_registry.DuplicateIdError(
                    f"{key} entry {dedup_id!r} appears in both {source_dir} and an earlier source directory"
                )
    for key, value in dsl_npcs.items():
        if isinstance(value, dict):
            dsl_classes[key].update(value)
        else:
            dsl_classes[key].extend(value)


def _merge_dsl_sources(spell_entries: list[dict], talents: dict, dsl_classes: dict) -> None:
    """Append source/classes/*.py's DSL-declared spells/talents/tabs/
    skill_line_abilities into the CSV/YAML-loaded lists, in place — the
    dual-support transition period from spell-source-dsl.PLAN.md's Phase 1.
    Each source format already checked for duplicate IDs *within* itself
    (load_spells_csv, load_talents_yaml, load_classes_dir all raise their
    own DuplicateIdError for that); this only needs to catch an ID declared
    in *both* formats, which none of those individually-scoped checks can
    see."""
    seen_spell_ids = {e["id"]: e.get("_source_file", "<csv>") for e in spell_entries}
    for entry in dsl_classes["spells"]:
        if entry["id"] in seen_spell_ids:
            raise source.DuplicateIdError(
                f"spell ID {entry['id']} appears in both {seen_spell_ids[entry['id']]!r} "
                f"(source/spells/*.csv) and a source/classes/*.py DSL file"
            )
        spell_entries.append(entry)
    for key in ("tabs", "talents", "skill_line_abilities"):
        seen_ids = {e["id"] for e in talents[key]}
        for entry in dsl_classes[key]:
            if entry["id"] in seen_ids:
                raise source.DuplicateIdError(
                    f"{key} entry ID {entry['id']} appears in both source/talents/*.yaml "
                    f"and a source/classes/*.py DSL file"
                )
            talents[key].append(entry)


def known_classes() -> list[str]:
    """The names `--class` accepts: every entry of source/classes/ the DSL loader would load."""
    return sorted(
        p.stem for p in (SOURCE_DIR / "classes").iterdir()
        if not p.name.startswith(("_", ".")) and (p.is_dir() or p.suffix == ".py")
    )


def parse_args(args: list[str]) -> tuple[set[str], str | None, str | None]:
    """`(flags, class name, error)`. No argparse - hand-checked so an unknown flag (e.g. --help before this existed)
    can't silently fall through into a full multi-minute run that writes a pending SQL migration. `--class` is the
    one option with a value (`--class NAME` or `--class=NAME`); it is accepted only together with `--check`.
    `--only NAME` (or `--only=NAME`, one of ONLY_SCOPES) is the other: it scopes the run and comes back as the flag
    `--only=NAME`. `--scope NAMES` (a comma list of source/scopes.yaml names) comes back as `--scope=NAMES`, except
    `--scope items`, which is `--only=items`; `--deployed-patch PATH` as `--deployed-patch=PATH`."""
    flags: set[str] = set()
    class_names: list[str] = []
    only_scopes: list[str] = []
    scope_args: list[str] = []
    deployed: list[str] = []
    unknown: list[str] = []
    i = 0
    while i < len(args):
        arg = args[i]
        if arg in ("--scope", "--deployed-patch"):
            if i + 1 >= len(args) or args[i + 1].startswith("-"):
                return flags, None, f"{arg} needs a value"
            (scope_args if arg == "--scope" else deployed).append(args[i + 1])
            i += 2
            continue
        if arg.startswith(("--scope=", "--deployed-patch=")):
            name, _, value = arg.partition("=")
            (scope_args if name == "--scope" else deployed).append(value)
            i += 1
            continue
        if arg == "--only":
            if i + 1 >= len(args) or args[i + 1].startswith("-"):
                return flags, None, f"--only needs a scope ({', '.join(ONLY_SCOPES)})"
            only_scopes.append(args[i + 1])
            i += 2
            continue
        if arg.startswith("--only="):
            only_scopes.append(arg.removeprefix("--only="))
            i += 1
            continue
        if arg == "--class":
            if i + 1 >= len(args) or args[i + 1].startswith("-"):
                return flags, None, "--class needs a class name (e.g. --check --class warrior)"
            class_names.append(args[i + 1])
            i += 2
            continue
        if arg.startswith("--class="):
            class_names.append(arg.removeprefix("--class="))
        elif arg in KNOWN_FLAGS:
            flags.add(arg)
        else:
            unknown.append(arg)
        i += 1
    if unknown:
        return flags, None, f"unknown argument(s): {' '.join(unknown)} (see --help)"
    if len(deployed) > 1 or (deployed and not deployed[0]):
        return flags, None, "--deployed-patch takes exactly one path"
    if deployed:
        flags.add(f"--deployed-patch={deployed[0]}")
    if scope_args:
        error = _scope_flag(flags, scope_args, bool(only_scopes), bool(class_names))
        if error:
            return flags, None, error
    if only_scopes:
        if len(only_scopes) > 1 or only_scopes[0] not in ONLY_SCOPES:
            return flags, None, f"--only takes exactly one of: {', '.join(ONLY_SCOPES)}"
        if class_names:
            return flags, None, "--only and --class cannot be combined"
        flags.add(f"--only={only_scopes[0]}")
    if not class_names:
        return flags, None, None
    if len(class_names) > 1 or not class_names[0]:
        return flags, None, "--class takes exactly one class name"
    if "--check" not in flags:
        return flags, None, (
            "--class only works together with --check: it narrows the lints to one class, but a run that writes "
            "(the pending SQL, the client patch, the prune pass) covers every class, because the reserved id "
            "blocks and the patch are built from all of them. Run a plain generate.py for that."
        )
    name = class_names[0]
    if name not in known_classes():
        return flags, None, f"unknown class {name!r} for --class (known: {', '.join(known_classes())})"
    return flags, name, None


def _scope_flag(flags: set[str], scope_args: list[str], has_only: bool, has_class: bool) -> str | None:
    """Validates `--scope` and adds `--scope=a,b` (or `--only=items` for `--scope items`) to `flags`; the error."""
    if len(scope_args) > 1:
        return "--scope takes one value (a comma list for several scopes)"
    names = scope_lib.parse_names(scope_args[0])
    if not names or len(set(names)) != len(names):
        return "--scope needs one or more distinct scope names (e.g. --scope shadowfang_keep)"
    if has_only or has_class:
        return "--scope cannot be combined with --only or --class"
    if scope_lib.ITEMS_ALIAS in names:
        if len(names) > 1:
            return "--scope items is --only items and cannot be combined with other scopes"
        flags.add("--only=items")
        return None
    if "--check" in flags:
        return (
            "--scope is for write runs (a scoped run computes everything a full run does, then writes only the "
            "scope's rows); use --check, or --check --class NAME for one class's lints"
        )
    try:
        known = scope_lib.load_scopes()
    except (OSError, scope_lib.ScopeError) as error:
        return f"cannot read {scope_lib.SCOPES_PATH}: {error}"
    missing = [n for n in names if n not in known.defs]
    if missing:
        return f"unknown scope(s) {', '.join(missing)} (source/scopes.yaml knows: {', '.join(known.names())}, items)"
    flags.add(f"--scope={','.join(names)}")
    return None


def _flag_value(flags: set[str], name: str) -> str | None:
    return next((f.split("=", 1)[1] for f in flags if f.startswith(name + "=")), None)


def main() -> int:
    args = sys.argv[1:]
    if "-h" in args or "--help" in args:
        print(__doc__.strip())
        return 0
    flags, class_name, error = parse_args(args)
    if error:
        print(f"generate.py: {error}", file=sys.stderr)
        return 2

    scope_value = _flag_value(flags, "--scope")
    deployed_value = _flag_value(flags, "--deployed-patch")
    deployed_patch = Path(deployed_value).resolve() if deployed_value else None
    if deployed_patch is None and (env_patch := drop_guard.env_deployed_patch()) is not None:
        # $DBC_TOOLS_DEPLOYED_PATCH: the worktree way to name the deployed archive, read-only, like --deployed-patch.
        deployed_patch, deployed_value = env_patch, f"$DBC_TOOLS_DEPLOYED_PATCH={env_patch}"
        print(f"note: deployed patch-Z (read-only, nothing is deployed): {env_patch}")
    if deployed_patch is not None and not deployed_patch.is_file():
        print(f"generate.py: --deployed-patch {deployed_value}: no such file", file=sys.stderr)
        return 2
    saved_deploy = (patch_out.DEPLOY_ROOT, patch_out.DEPLOY_MPQ)
    if deployed_patch is not None:
        # A run given its own "deployed" archive deploys nothing (it may not be what the patch service serves).
        patch_out.DEPLOY_ROOT, patch_out.DEPLOY_MPQ = None, None
    corpus = sqlcorpus.activate(
        None if "--no-cache" in flags else CACHE_DIR, cache_code_version(), rebuild="--rebuild-cache" in flags,
    )
    try:
        if class_name:
            return _run_scoped_check(corpus, class_name)
        return _run(
            corpus, only_items="--only=items" in flags,
            scope_names=scope_lib.parse_names(scope_value) if scope_value else None,
            deployed_patch=deployed_patch,
        )
    finally:
        sqlcorpus.deactivate()
        dsl_registry.stop_provenance()
        patch_out.DEPLOY_ROOT, patch_out.DEPLOY_MPQ = saved_deploy


# The files whose code decides what a cached replay holds: the SQL parser, the corpus, the table loaders and the DBC
# reader. A change to any of them (or to the item overlay's own parser) is a cache miss; an edit to a lint or to the
# DSL is not, since neither feeds a snapshot. `--rebuild-cache` is the escape hatch for anything missed here.
CACHE_DIR = REPO_ROOT / "var" / "dbc-tools-cache"
CACHE_CODE_FILES = (
    "sqlcorpus.py", "sql_dump.py", "dbcfile.py", "dbcfmt.py", "state.py", "trainer_state.py", "spell_tables.py",
    "trainer_pricing.py", "stale_overlay.py", "frozen_replay.py", "spawn_state.py", "gt_class_rows.py",
)


def cache_code_version() -> str:
    h = hashlib.sha256()
    h.update(sqlcorpus.code_version([REPO_ROOT / "apps" / "item-tools" / "item_lib"]).encode())
    for name in CACHE_CODE_FILES:
        h.update(name.encode())
        h.update((TOOL_ROOT / "lib" / name).read_bytes())
    return h.hexdigest()[:24]


def _check_report(
    corpus: sqlcorpus.Corpus, progress, ids_cfg: dict, spell_entries: list[dict], talents: dict, dsl_classes: dict,
    spell_table_index, existing_talents: dict, header_classes: tuple[str, ...],
    gcd_scope: tuple[str, ...] | None = None, family: int | None = None,
    declared_elsewhere: frozenset[int] | set[int] = frozenset(), dungeon_expansion=None, item_expansion=None,
) -> int:
    """The `--check` lints and header gate over a declared population, printed in this order. One function for the
    whole-tree `--check` and for `--check --class X` (which hands it one class's population and that class's header
    list); `gcd_scope` limits the GCD-haste dry run's messages to those that start with one of the given family names
    (a scoped run still sees every family's stock rows, but only its own family's verdict is its business); `family`
    is the scoped class's SpellFamilyName/SpellClassSet number, which limits the undeclared-stock-spell scan to it,
    `declared_elsewhere` the ids that scan must treat as declared, and `dungeon_expansion` the run's
    `dungeon_heroic.expand()` result (None for a scoped run, which loads no dungeons); `item_expansion` the run's
    `item_variants.expand()` result (None for a scoped run, which loads no source/items)."""
    # A fast, read-only staleness gate (PLAN P2b step 3) - everything below this point (SQL
    # diffing, DBC state, the client patch) is irrelevant to "is the committed header stale",
    # so --check returns here instead of running the rest of the ~130s pipeline.
    for warning in header_gen.collect_warnings(dsl_classes, header_classes):
        print(f"WARNING: {warning}")
    for warning in lint.check_range_on_nonself_helpers(dsl_classes["spells"]):
        print(f"WARNING: {warning}")
    for warning in lint.check_custom_equipped_item_class(dsl_classes["spells"]):
        print(f"WARNING: {warning}")
    # Family-0 SpellMods need the built SpellClassSet. --check skips the live secondary tables; seeding the
    # stock lookup rows keeps the throwaway context from minting (and exhausting) reserved index blocks.
    check_reuse = ReuseContext(
        {name: list(state.load_stock_rows(table).values()) for name, table in SECONDARY_TABLES.items()}, ids_cfg,
    )
    check_rows = [build.build_spell_row(e, check_reuse) for e in spell_entries]
    check_stock_spells = state.load_stock_rows(dbcfmt.SPELL)
    for warning in lint.check_family_zero_spellmods(spell_entries, check_rows, check_stock_spells):
        print(f"WARNING: {warning}")
    # The write run's wrong-letter classmask lint, so --check catches it too (Bear Form Upheaval aura 200473 shipped
    # with its mask on EffectSpellClassMaskC_1 and a family-wide +130% SPELLMOD_DAMAGE, 2026-11-16).
    for warning in lint.check_classmask_scoping(spell_entries, check_rows, check_stock_spells):
        print(f"WARNING: {warning}")
    # Shaman T1 lints and the family-bit rules, over the declared population. --check has no promoted-aware
    # spell/SLA state: the base rows are the stock client file and only declared SkillLineAbility rows count.
    for warning in _t1_content_warnings(
        dsl_classes, talents, spell_entries, check_rows, check_stock_spells, [],
        _proc_shadow_inputs(spell_table_index, dsl_classes, talents, existing_talents),
        undeclared_scan_class_set=family, declared_elsewhere=declared_elsewhere,
    ):
        print(f"WARNING: {warning}")
    missing_family_file = _creature_family_missing_warning(check_rows)
    if missing_family_file:
        print(missing_family_file)
    for warning in lint.check_family_bit_rules(
        spell_entries, check_rows, dsl_classes["spell_procs"],
        [{"Spell": int(e["spell_id"]), "SkillLine": int(e["skill_line"])} for e in talents["skill_line_abilities"]],
        _pet_skill_lines(),
    ):
        print(f"WARNING: {warning}")
    # The full run's GCD-haste computation over stock inputs (Death Knight T1 step 6): its errors are WARNINGs
    # here (an approximation), printed so a new family-15 spell with an all-zero class mask shows up in --check.
    for warning in _gcd_haste_check_warnings(spell_entries, talents, dsl_classes, check_stock_spells, ids_cfg):
        if gcd_scope is None or warning.removeprefix(_GCD_CHECK_PREFIX).startswith(gcd_scope):
            print(f"WARNING: {warning}")
    header_problems = header_gen.check_headers(
        dsl_classes, GENERATED_HEADER_DIR, header_classes
    )
    # Errors the full run stops on, so --check exits 1 for them too (hunter T1-10).
    check_errors = (
        _rune_cost_errors(spell_entries, dsl_classes, ids_cfg) + header_problems
        + lint.check_percent_field_potency(spell_entries)
    )
    # Potency audit S1: a potency coefficient on a DmgClass NONE spell with no spell_bonus_data row never applies.
    check_errors += lint.check_potency_defense_type(
        spell_entries, {int(r["entry"]) for r in dsl_classes["spell_bonus_data"]},
    )
    # Potency audit S3: a weapon strike's percent and flat part must sit on potency (or be listed as deferred).
    check_errors += lint.check_weapon_potency(dsl_classes["spells"])
    # Dungeon difficulties E1: declared heroics (stock MapDifficulty.dbc present, no (map, difficulty) clash); E2: the
    # derived encounter, spawnMask and per-creature rows (dungeon_heroic.expand, run before --check returns).
    check_errors += dungeon_checks.errors_for_run(dsl_classes, spell_table_index, expansion=dungeon_expansion)
    for note in dungeon_checks.summary_notes(dsl_classes["dungeons"], dungeon_expansion):
        print(f"note: {note}")
    # Item variants IV1: the item() checks, the lock and the retire guard (item_variants.expand, run before --check).
    if item_expansion is not None:
        check_errors += item_expansion.errors
    if gcd_scope is None:  # the whole-tree check; a scoped one loads only part of the live state
        _print_replay_skips()
    if check_errors:
        for problem in check_errors:
            print(f"ERROR: {problem}")
        return 1
    if header_classes:
        print(f"note: generated header(s) up to date for {', '.join(header_classes)}")
    progress(f"--check done (cache: {_cache_summary(corpus)})")
    return 0


def _run_scoped_check(corpus: sqlcorpus.Corpus, class_name: str) -> int:
    """`--check --class NAME`: the `--check` lints over one class's declarations only.

    Loads `source/classes/<name>` and nothing else of the source tree (no legacy CSV/YAML, no npcs, no world), so it
    answers "is my class clean" in seconds with a warm cache. What it deliberately does not do: see a declaration
    clash with another class's, judge the class-less content, or write anything (not even the potency sheets). The
    live state the DSL helpers validate against (trainer index, creature rows, item rows) loads only if the class
    calls a helper that needs it."""
    start = time.monotonic()

    def progress(label: str) -> None:
        print(f"[{time.monotonic() - start:6.1f}s] {label}", flush=True)

    ids_cfg = source.load_ids(SOURCE_DIR / "ids.yaml")
    spell_entries: list[dict] = []
    talents: dict = {"tabs": [], "talents": [], "skill_line_abilities": []}
    spell_table_index = spell_tables.load_spell_table_index()
    progress("loaded spell table index")
    existing_talents = state.load_existing_rows(dbcfmt.TALENT)
    live_sla_cache: dict[str, dict[int, dict]] = {}

    def live_skilllineabilities() -> dict[int, dict]:
        if "rows" not in live_sla_cache:
            live_sla_cache["rows"] = state.load_existing_rows(dbcfmt.SKILLLINEABILITY)
        return live_sla_cache["rows"]

    item_live_rows = Lazy(spell_tables.load_live_item_template_rows)
    live_data = spell_tables.dsl_live_data(
        existing_talents, item_live_rows, live_skilllineabilities, lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
        lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.SKILLLINE),
        **spell_tables.stock_enchant_loaders(),
        **spell_tables.class_table_loaders(spell_table_index),
    )
    try:
        dsl_classes = dsl_registry.load_classes_dir(
            SOURCE_DIR / "classes", ids_cfg=ids_cfg, only=class_name,
            trainer_index=Lazy(trainer_state.load_trainer_index),
            existing_group_ids={key[0] for key in spell_table_index.live_keys("spell_group")},
            shapeshift_index=Lazy(lambda: state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM)),
            existing_creature_rows=Lazy(lambda: {
                int(r["entry"]): r
                for r in spell_tables.load_creature_table_index().live_rows("creature_template")
            }),
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data=live_data,
        )
    except dsl_registry.MissingStockFileError as error:
        print(f"ERROR: {error}")
        return 1
    # Not check_retired_talent_tab(): the holding tab is declared once, by one class, for every class that retires a
    # talent - which another class's retire_talent() calls cannot see from here.
    _merge_dsl_sources(spell_entries, talents, dsl_classes)
    if _foreign_id_errors(spell_entries, ids_cfg):
        return 1
    progress(f"loaded source/classes/{class_name} ({sum(len(v) for v in dsl_classes.values())} entries)")
    print(
        f"note: scoped check of source/classes/{class_name}: {len(spell_entries)} spell(s), "
        f"{len(talents['talents'])} talent(s); legacy CSV/YAML sources, npcs and world are not part of it"
    )
    family = next(
        (number for number, name in gcd_haste.FAMILY_NAMES.items() if name.replace(" ", "").lower() == class_name), None
    )
    family_name = gcd_haste.FAMILY_NAMES.get(family, "")
    return _check_report(
        corpus, progress, ids_cfg, spell_entries, talents, dsl_classes, spell_table_index, existing_talents,
        (class_name,) if class_name in CLASSES_WITH_GENERATED_HEADERS else (),
        gcd_scope=(f"{family_name}:", f"{family_name} (family") if family else (), family=family,
        declared_elsewhere={e["id"] for e in source.load_spells_csv(SOURCE_DIR / "spells")},
    )


def _print_replay_skips() -> None:
    """Every statement the SQL replays skipped this run (`sqlcorpus.SKIPS`), one WARNING line per table. A skipped
    statement leaves the replayed live state wrong for the rows it touches (a skipped DELETE makes a row look live),
    so none is skipped silently; `replay_diff.py --whole --tables <table>` lists each one with its file."""
    lines = sqlcorpus.SKIPS.summary()
    if not lines:
        return
    total = len(sqlcorpus.SKIPS.unique())
    print(
        f"WARNING: replay: {total} SQL statement(s) could not be replayed; the live state of the rows they touch may "
        f"be wrong (details: apps/dbc-tools/replay_diff.py --whole --tables <table>):"
    )
    for line in lines:
        print(f"WARNING: replay:   {line}")


def _cache_summary(corpus: sqlcorpus.Corpus) -> str:
    stats = corpus.stats
    return (f"{stats['hit']} hit, {stats['extend']} extended, {stats.get('resume', 0)} resumed, {stats['miss']} miss, "
            f"{stats['corrupt']} corrupt")


def _apply_stale_overlay(stale_inputs: tuple, ids_cfg: dict) -> tuple[dict[str, list[int]], set[str]]:
    """lib/stale_overlay.py over `(ids key, table, entries, built rows, resolved, stock rows)` inputs: re-emits,
    drops and deletes on each `resolved` (in place) and prints what it did. Returns `({table name: ids to delete},
    {table names whose reserved block must be re-emitted})`. Shared by the full run and `--only items`."""
    stale_deletes: dict[str, list[int]] = {}
    stale_force: set[str] = set()
    for ids_key, table, entries, built_rows, resolved, stock_rows in stale_inputs:
        stale = stale_overlay.find_stale(
            ids_cfg[ids_key], {int(r[table.index_column]): r for r in built_rows}, set(resolved.edited_ids),
            stale_overlay.load_overlay_state(table), stock_rows, prune="--no-prune" not in sys.argv,
        )
        by_id = {e["id"]: e for e in entries}
        for row_id in stale.reemit:
            resolved.entries.append(by_id[row_id])
            resolved.edited_ids.append(row_id)
        if stale.drop:
            dropped = set(stale.drop)
            resolved.entries[:] = [e for e in resolved.entries if e["id"] not in dropped]
            resolved.edited_ids[:] = [i for i in resolved.edited_ids if i not in dropped]
        stale_deletes[table.name] = stale.deletes
        if stale.reserved_changed:
            stale_force.add(table.name)
        if stale.deletes:
            print(
                f"stale overlay: {table.sql_table}: deleting {len(stale.deletes)} generated row(s) to fall back to "
                f"stock {stale.deletes} (no longer declared: {stale.undeclared})"
            )
        if stale.drop:
            print(f"stale overlay: {table.sql_table}: not re-inserting {len(stale.drop)} row(s) at stock {stale.drop}")
        if stale.reemit:
            print(f"stale overlay: {table.sql_table}: re-emitting {len(stale.reemit)} row(s) {stale.reemit}")
        if stale.reserved_changed:
            print(f"stale overlay: {table.sql_table}: live reserved-block rows differ, re-emitting the block")
        if stale.kept_undeclared:
            print(
                f"note: stale overlay: {table.sql_table}: {len(stale.kept_undeclared)} undeclared generated row(s) "
                f"left live (no stock row to fall back to, or --no-prune) {stale.kept_undeclared[:20]}"
            )
    return stale_deletes, stale_force


def _loot_blocks(
    dsl_classes: dict, item_expansion, item_rendered, ids_cfg: dict, existing_creature_rows: dict, only_items: bool,
    lock_text: str | None = None, item_entries=None,
) -> list[str]:
    """Item variants IV7: resolves `boss_loot()` / `remove_loot_group()` (lib/loot_tables.py), runs the loot rules
    (the live ones need the replayed loot tables) and appends the groups that differ from live to
    `item_rendered.blocks`. Returns the errors. The heroic creatures come from source/world/heroic_ids.lock; their
    rows from this run's declared and generated creature_template rows over the live ones (an `--only items` run
    renders no creature row, so a heroic row whose lootid is not yet its own is a WARNING there). `lock_text` is the
    lock as this run will leave it (the dungeon expansion's new heroic ids included), so loot on a heroic creature
    minted by the same run is checked against its heroic tier. `item_entries` (the live item_template entries) lets the
    loot rules refuse a hand-named item id that does not exist."""
    try:
        if lock_text is None and heroic_templates.LOCK_PATH.is_file():
            lock_text = heroic_templates.LOCK_PATH.read_text()
        heroic_pairs = heroic_templates.parse_lock(lock_text).pairs if lock_text is not None else {}
    except heroic_templates.LockError as error:
        return [f"loot: {error}"]
    creature_rows = dict(existing_creature_rows)
    for row in dsl_classes["creature_templates"]:
        creature_rows[int(row["entry"])] = row
    for edit in dsl_classes["creature_template_edits"]:
        entry = int(edit["entry"])
        creature_rows[entry] = {**creature_rows.get(entry, {}), **edit}
    set_tokens = {
        entry["id"][1]: entry["_decl"] for entry in dsl_classes.get("item_set_declarations", [])
        if entry["id"][0] == "token"
    }
    plan = loot_tables.build(
        dsl_classes["loot_declarations"], item_expansion, ids_cfg=ids_cfg, heroic_pairs=heroic_pairs,
        creature_rows=creature_rows, strict_lootid=not only_items, tokens=set_tokens,
    )
    if not plan.errors:
        live_creature, live_reference = loot_tables.load_live()
        live_conditions = loot_tables.load_live_conditions()
        loot_tables.derive_heroic_copies(plan, live_creature, live_conditions)
        loot_tables.check_live(
            plan, live_creature, live_reference, ids_cfg, item_entries=item_entries,
            other_loot=loot_tables.load_other_loot() if plan.pool_removals else None,
        )
    for warning in plan.warnings:
        print(f"WARNING: {warning}")
    rendered = None
    if not plan.errors and item_rendered is not None:
        rendered = loot_tables.render(plan, live_creature, live_reference, live_conditions)
        item_rendered.blocks += rendered.blocks
    for note in loot_tables.summary_notes(plan, rendered):
        print(f"note: {note}")
    return plan.errors


def _guard_archive(deployed_patch: Path | None) -> Path | None:
    """The deployed patch-Z the guards compare with: `--deployed-patch` / `$DBC_TOOLS_DEPLOYED_PATCH`, this checkout's
    DEPLOY_ROOT archive, else (a worktree) the main checkout's, read-only."""
    if deployed_patch is not None:
        return deployed_patch
    if patch_out.DEPLOY_MPQ is not None and Path(patch_out.DEPLOY_MPQ).is_file():
        return Path(patch_out.DEPLOY_MPQ)
    return drop_guard.fallback_deployed_patch()


def _item_dbc_drop_guard(item_entries: list[dict], ids_cfg: dict, patch_base: Path | None) -> int:
    """R1 B1 / S5: before anything is written, compare the deployed patch-Z's Item.dbc (`patch_base` under `--only
    items`, else patch_out.DEPLOY_MPQ) with the custom item ids this run's Item.dbc carries (`item_entries`: items.csv
    plus the item declarations' rows). Ids in the custom item block that the deployed file holds and this build lacks
    would lose their client row (blank icon, cannot equip) on the next manifest tick, and the item_dbc block DELETE
    would drop their server rows too. A write run stops (1) unless --allow-item-drop; --check only warns. 0 when there
    is no deployed archive, nothing would be dropped, or the run is allowed to."""
    archive = patch_base or patch_out.DEPLOY_MPQ
    if archive is None or not Path(archive).is_file():
        return 0
    block = ids_cfg["item"]
    try:
        dropped = patch_repack.dropped_item_ids(archive, [e["id"] for e in item_entries], block)
    except (patch_repack.PatchBaseError, patch_repack.RepackError, RuntimeError, OSError) as error:
        print(f"WARNING: could not read Item.dbc from the deployed {archive} to check for dropped item ids: {error}")
        return 0
    if not dropped:
        return 0
    shown = ", ".join(map(str, dropped[:20])) + (" ..." if len(dropped) > 20 else "")
    message = (
        f"the deployed {archive} holds {len(dropped)} custom Item.dbc row(s) ({block['start']}-{block['end']}) that "
        f"this checkout's build lacks: {shown}. Shipping it would give every client a blank icon for them (and they "
        f"would not equip), and the item_dbc block would drop their server rows. Usually this checkout is missing "
        f"another branch's item declarations (source/items/, item_ids.lock): merge it first"
    )
    if "--check" in sys.argv:
        print(f"WARNING: items: {message} (a write run would stop; --allow-item-drop overrides)")
        return 0
    if "--allow-item-drop" in sys.argv:
        print(f"WARNING: items: {message} (--allow-item-drop: writing anyway)")
        return 0
    print(f"ERROR: items: {message}. Nothing was written; pass --allow-item-drop to write anyway")
    return 1


def _item_spell_copy_problems(expansion) -> list[str]:
    """Why `--only items` cannot write the item rows that name the item effect spell copies (IV10): a copy that is
    neither live nor in a pending rev, a lock line not written yet, or a stale `ItemSpellCopies.h`. Each needs a full
    run, which ships the spell rows, Spell.dbc and the header with them."""
    if expansion is None or not (expansion.copy_ids or expansion.lock_appended):
        return []
    problems = []
    if expansion.lock_appended:
        problems.append(
            f"{len(expansion.lock_appended)} new item spell copy id(s) are not in "
            f"{item_spell_copies.LOCK_PATH.name} yet; run a full generate.py (it ships the spell rows with them)"
        )
    applied = state.load_applied_rows(dbcfmt.SPELL, state.load_existing_rows(dbcfmt.SPELL))
    missing = [spell_id for spell_id in expansion.copy_ids if spell_id not in applied]
    if missing:
        problems.append(
            f"item spell copies {missing} are not live or in a pending rev, but the item rows name them; run a full "
            f"generate.py"
        )
    header_problem = item_spell_copies.header_problem(expansion.header_text)
    if header_problem:
        problems.append(f"{header_problem} (a full run writes it)")
    return problems


def _item_set_expansion(dsl_classes, item_expansion, item_emission, ids_cfg, item_live_rows, item_entries,
                        only_items: bool):
    """Dungeon sets (lib/item_sets.py): resolves the item_set() / set_token() / item_cost() / item_vendor()
    declarations, adds the token rows to `item_emission` and prints what they emit. Its
    errors join `item_expansion.errors`."""
    check = "--check" in sys.argv
    expansion = item_sets.expand(
        dsl_classes, item_expansion, item_emission, ids_cfg=ids_cfg, live_item_rows=item_live_rows,
        base_dir=BASE_DBC_DIR, items_csv_ids=[e["id"] for e in item_entries],
    )
    item_expansion.errors += expansion.errors
    for warning in expansion.warnings:
        print(f"WARNING: {warning}")
    if expansion.errors or not expansion.declared:
        return expansion
    for note in expansion.notes:
        print(f"note: {note}")
    for problem in item_sets.base_file_errors(expansion, BASE_DBC_DIR):
        if check or only_items:
            print(f"WARNING: {problem} (a full write run stops here)")
        else:
            item_expansion.errors.append(problem)
    if check or only_items:
        index = item_sets.load_index()
        for note in item_sets.differ_notes(index, dsl_classes):
            print(f"note: {note}")
        if only_items and (warning := item_sets.not_live_warning(index, dsl_classes)):
            print(f"WARNING: {warning}")
    return expansion


def _item_limit_problems(expansion, spell_table_index, dsl_classes: dict) -> list[str]:
    """Why `--only items` cannot write item rows naming the item limit categories (IV10 follow-up 1): a category row
    not live (nor in a pending rev) or changed, or a lock line not written yet. The server zeroes an item's unknown
    category at boot and the client needs the ItemLimitCategory.dbc row, so both need a full run."""
    if expansion is None or expansion.errors:
        return []
    problems = []
    if expansion.lock_appended:
        problems.append(
            f"{len(expansion.lock_appended)} new item limit categor(ies) are not in {item_limits.LOCK_PATH.name} yet; "
            f"run a full generate.py (it ships the itemlimitcategory_dbc rows and ItemLimitCategory.dbc with them)"
        )
    spec = next(s for s in spell_tables.SPELL_TABLES if s.name == "itemlimitcategory_dbc")
    pending = spell_table_index.rows_to_emit(spec, dsl_classes["item_limit_categories"])
    if pending:
        problems.append(
            f"item limit categories {sorted(int(r['ID']) for r in pending)} are not live or in a pending rev (or "
            f"changed), but the item rows name them; run a full generate.py"
        )
    return problems


def _defer_stale_header(item_expansion, stale_header_error: str | None) -> None:
    """`--check` only: adds the stale `ItemSpellCopies.h` error to the item errors AFTER the item block has run.

    The block's later steps (item limits, sets, FrameXML tables, loot) skip when `item_expansion.errors` is not empty,
    so appending the stale-header error where it is found hid their notes (a new ItemLimitCategory id, the set
    members, the tier labels) from a reader who then only saw the header error. The error is still reported, in the
    same list, so the exit code stays non-zero."""
    if stale_header_error:
        item_expansion.errors.append(stale_header_error)


def _run_only_items(
    progress, *, check: bool, ids_cfg: dict, item_entries: list[dict], item_live_rows: dict, item_table_index,
    dsl_classes: dict, item_expansion, item_emission, item_rendered, patch_base, corpus: sqlcorpus.Corpus,
    item_spell_expansion=None, limit_problems: list[str] | None = None, set_expansion=None,
) -> int:
    """`--only items` (item variants IV3, plan section 5.4): the SQL and the client patch for the item tables alone.

    SQL: the `item_template` column edits (`render_item_blocks`), the minted rows, `item_itemization` and
    `item_budget_variant` (`item_rendered`, built by lib/item_emit.py) and the `item_dbc` reserved block, in one rev
    file, plus the new `item_ids.lock` lines. Nothing from the spell, talent, creature or dungeon tables is rendered,
    so an in-flight edit to one of them stays out of the file. Client: the DEPLOYED patch-Z with only Item.dbc
    replaced (lib/patch_repack.py); nothing else of the archive changes. `check`: the item checks and lints, no
    writes.

    Item effect spell copies (IV10) are spell rows, so this run cannot ship them: the item rows it writes name them,
    so it stops (`check`: warns) unless every copy is already live or in a pending rev, its lock line is written and
    the generated header is current (`_item_spell_copy_problems`)."""
    if item_expansion.errors:
        for error in item_expansion.errors:
            print(f"ERROR: {error}")
        return 1
    copy_problems = _item_spell_copy_problems(item_spell_expansion) + list(limit_problems or ())
    for problem in copy_problems:
        print(f"{'WARNING' if check else 'ERROR'}: --only items: {problem}")
    if copy_problems and not check:
        return 1
    existing_items = state.load_existing_rows(dbcfmt.ITEM)
    stock_items = state.load_stock_rows(dbcfmt.ITEM)
    item_resolved = resolve.resolve_rows(item_entries, ids_cfg["item"], existing_items, build.build_item_row)
    if item_resolved.unchanged:
        print(f"note: {item_resolved.unchanged} item(s) in source/ are unchanged copies of existing data")
    if item_resolved.edited_ids:
        print(f"editing {len(item_resolved.edited_ids)} existing item(s) {item_resolved.edited_ids}")
    stale_deletes, stale_force = _apply_stale_overlay(
        (("item", dbcfmt.ITEM, item_entries, [build.build_item_row(e) for e in item_entries], item_resolved,
          stock_items),),
        ids_cfg,
    )
    item_rows = [build.build_item_row(e) for e in item_resolved.entries]
    for warning in lint.check_item_dbc_consistency(
        dsl_classes["item_templates"], {**existing_items, **{int(r["ID"]): r for r in item_rows}},
    ):
        print(f"WARNING: {warning}")
    minted_item_rows = {int(r["entry"]): r for r in item_emission.template_rows} if item_emission else {}
    for warning in lint.check_ranged_ammo_type(
        dsl_classes["item_templates"], item_entries, {**item_live_rows, **minted_item_rows},
    ):
        print(f"WARNING: {warning}")
    if patch_base is not None:
        for line in patch_repack.describe(patch_base):
            print(line)
        try:
            foreign = patch_repack.foreign_members(patch_base, patch_out.LOOSE_DIR)
        except (patch_repack.RepackError, RuntimeError, OSError) as error:
            foreign = []
            print(f"WARNING: --only items: could not compare {patch_base} with {patch_out.LOOSE_DIR}: {error}")
        if foreign:
            print(
                f"WARNING: --only items: {len(foreign)} file(s) in the deployed {patch_base.name} differ from this "
                f"checkout's last full build ({patch_out.LOOSE_DIR}): {', '.join(foreign)}. The base is stale or "
                f"from another checkout; this run ships them again unchanged, with only Item.dbc replaced"
            )
    if check:
        progress(f"--check --only items done (cache: {_cache_summary(corpus)})")
        return 0

    # Item.dbc as the full run builds it (stock rows + every source row, resolved against pure stock), then the
    # deployed archive with that one file swapped. Built and verified before any file is written.
    client_item_resolved = resolve.resolve_rows(item_entries, ids_cfg["item"], stock_items, build.build_item_row)
    client_item_rows = {int(r["ID"]): r for r in (build.build_item_row(e) for e in client_item_resolved.entries)}
    item_dbc_bytes = None
    if client_item_rows:
        dbc_path = BASE_DBC_DIR / dbcfmt.ITEM.dbc_filename
        if not dbc_path.is_file():
            print(
                f"ERROR: no stock {dbcfmt.ITEM.dbc_filename} in {BASE_DBC_DIR.relative_to(REPO_ROOT)} to build the "
                f"client patch on"
            )
            return 1
        base_rows = state.read_dbc_cached(dbc_path, dbcfmt.ITEM)
        merged = {row[dbcfmt.ITEM.index_column]: row for row in base_rows}
        merged.update(client_item_rows)
        item_dbc_bytes = dbcfile.pack_client_dbc(dbcfmt.ITEM, list(merged.values()), base_rows)
    progress("built Item.dbc for the client patch")

    item_blocks = spell_tables.render_item_blocks(item_table_index, dsl_classes)
    for line in spell_tables.render_item_retirement_report(item_table_index, dsl_classes):
        print(line)
    item_edited_ids = item_resolved.edited_ids + stale_deletes[dbcfmt.ITEM.name]
    blocks = [(dbcfmt.ITEM, ids_cfg["item"], item_rows, item_edited_ids, existing_items)]
    depends_on: dict[str, list[Path]] = {}
    blocks, n_skipped_unchanged_tables = _drop_unchanged_blocks(
        blocks, force=stale_force, dependencies=depends_on,
        applied=lambda table: state.load_applied_rows(
            table, existing_items, _block_ids(ids_cfg["item"], item_edited_ids),
        ),
    )
    if n_skipped_unchanged_tables:
        print(
            "note: item_dbc reserved-block content is unchanged (already live, or already in a pending rev), "
            "not re-emitted"
        )
    for line in _pending_dependency_notes(depends_on):
        print(line)

    with tempfile.TemporaryDirectory(prefix="dbc-only-items-") as tmp:
        repacked = Path(tmp) / "patch-Z.mpq"
        changed: list[str] = []
        if item_dbc_bytes is not None:
            try:
                changed = patch_repack.repack(
                    patch_base, {patch_repack.ITEM_DBC: item_dbc_bytes}, repacked,
                )
            except (patch_repack.RepackError, OSError) as error:
                print(f"ERROR: --only items: could not repack {patch_base}: {error}")
                return 1
        header = (
            "-- Generated by apps/dbc-tools/generate.py --only items — DO NOT hand-edit.\n"
            "-- Source of truth: apps/dbc-tools/source/items/*, source/items.csv and item_template() declarations.\n"
            "-- Regenerate with: python3 apps/dbc-tools/generate.py --only items"
        )
        rev = int(time.time() * 1_000_000_000)
        out_path = PENDING_SQL_DIR / f"rev_{rev}.sql"
        sql_text = sql_out.render_pending_sql(
            blocks, header, extra_blocks=[*item_blocks, *(item_rendered.blocks if item_rendered else ())],
        )
        # This run ships no spell, so every spell its item rows name must be live or in a pending rev already.
        spell_errors = scope_lib.item_spell_errors(
            sql_text, set(state.load_applied_rows(dbcfmt.SPELL, state.load_existing_rows(dbcfmt.SPELL))),
        )
        for error in spell_errors:
            print(f"ERROR: --only items: {error}")
        if spell_errors:
            print(f"ERROR: --only items: {drop_guard.NOT_WRITTEN}")
            return 1
        # The general drop guard, as for a full or scoped run: this run repacks, shipping only Item.dbc.
        guard = drop_guard.check(
            sql_text=sql_text, shipped={dbcfmt.ITEM.dbc_filename: item_dbc_bytes} if changed else {},
            replaces_archive=False, deployed_archive=patch_base, tables=None, ids_cfg=ids_cfg,
            pending_dir=PENDING_SQL_DIR, allow="--allow-drop" in sys.argv, live_command=drop_guard.mysql_command(),
            include_item=True,
        )
        for line in guard.lines:
            print(line)
        if guard.refused:
            return 1
        wrote_sql = sql_out.write_pending_sql(out_path, sql_text)
        print(f"SQL: wrote {out_path.relative_to(REPO_ROOT)}" if wrote_sql else "SQL: nothing to emit")
        if item_expansion.lock_appended:
            item_ids.LOCK_PATH.parent.mkdir(parents=True, exist_ok=True)
            item_ids.LOCK_PATH.write_text(item_expansion.lock_text, encoding="utf-8")
            print(
                f"note: minted {len(item_expansion.minted)} item id(s) "
                f"({len(item_expansion.assignment.bases)} stock base line(s)) into "
                f"{item_ids.LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
            )
        if item_expansion.cells_lock_appended:
            item_variants.CELLS_LOCK_PATH.write_text(item_expansion.cells_lock_text, encoding="utf-8")
            print(
                f"note: froze {len(item_expansion.cells_lock_appended)} weapon role cell(s) into "
                f"{item_variants.CELLS_LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
            )
        if item_emission is not None and (label_note := item_labels.sync(item_emission.labels)):
            print(f"note: items: {label_note}")
        if set_expansion is not None and set_expansion.members:
            if member_note := item_set_members.sync(set_expansion.members):
                print(f"note: items: {member_note}")
        progress("SQL emission done")
        if item_dbc_bytes is None:
            print("patch: no Item.dbc rows to ship, deployed patch-Z left alone")
        elif not changed:
            print("patch: Item.dbc in the deployed patch-Z already equals this build, nothing to repack")
        else:
            report = patch_repack.install(repacked, {dbcfmt.ITEM.dbc_filename: item_dbc_bytes})
            print(f"patch: repacked {patch_base} replacing only {', '.join(changed)} (every other file unchanged)")
            print(f"patch: loose files -> {patch_out.LOOSE_DIR}")
            print(f"patch: mpq -> {report['mpq']}")
            if report["env_dbc"]:
                print(f"patch: also copied into {patch_out.ENV_DBC_DIR}")
            if report["deploy_mpq"]:
                print(f"patch: deployed -> {report['deploy_mpq']} (patch-service's manifest-gen "
                      f"picks this up on its next timer tick; run apps/patch-service/manifest_gen.py "
                      f"by hand for an immediate manifest.txt refresh)")
    _print_replay_skips()
    progress(f"done (cache: {_cache_summary(corpus)})")
    return 0


def _run(
    corpus: sqlcorpus.Corpus, only_items: bool = False, scope_names: list[str] | None = None,
    deployed_patch: Path | None = None,
) -> int:
    """The full run, or with `only_items` (`--only items`) the item blocks and the deployed patch-Z's Item.dbc only:
    everything is still loaded (the DSL needs the live state), but it hands over to `_run_only_items` right after the
    item expansion, so no other table's SQL is rendered and no other client file is built. With `scope_names`
    (`--scope`), the full run's output narrowed to those scopes' rows (lib/scope.py). `deployed_patch`
    (`--deployed-patch`): the archive to treat as deployed instead of DEPLOY_ROOT's."""
    start = time.monotonic()

    def progress(label: str) -> None:
        # Several of the steps below have no output of their own and can run for minutes on a
        # full-size source tree (a bare CLI run can otherwise look identical to a hang) - see
        # docs/bugs-and-fixes.md's "generate.py looks hung but is CPU-bound" entry. flush=True since
        # this print is the only signal something is happening, and a piped/redirected run
        # (`generate.py > log.txt`) would otherwise buffer it invisibly until exit.
        print(f"[{time.monotonic() - start:6.1f}s] {label}", flush=True)

    # `--only items` repacks the deployed patch-Z: refuse before anything loads or renders if there is none. A
    # `--check` run only warns (it writes nothing, and the worktree it runs in may have no local_config.py).
    patch_base = None
    if only_items or scope_names:
        label = "--only items" if only_items else "--scope"
        try:
            patch_base = deployed_patch or patch_repack.deployed_base()
        except patch_repack.PatchBaseError as error:
            if "--check" not in sys.argv:
                print(f"ERROR: {label}: {error}")
                return 1
            print(f"WARNING: {label}: {error} (a write run would refuse)")
    scopes = None
    if scope_names:
        try:
            scopes = scope_lib.load_scopes(ids_cfg=source.load_ids(SOURCE_DIR / "ids.yaml"))
        except (OSError, scope_lib.ScopeError) as error:
            print(f"ERROR: --scope: {error}")
            return 1
        print(f"note: scope: {', '.join(scope_names)} (patch base {patch_base})")
        dsl_registry.record_provenance()  # which source file declared each entry (ownership); main() stops it

    ids_cfg = source.load_ids(SOURCE_DIR / "ids.yaml")
    spell_entries = source.load_spells_csv(SOURCE_DIR / "spells")
    talents = source.load_talents_yaml(SOURCE_DIR / "talents")
    item_entries = source.load_items_csv(SOURCE_DIR / "items.csv")
    progress("loaded source/ (ids.yaml, spells/*.csv, talents/*.yaml, items.csv)")

    # Static scan of creature_default_trainer/creature_template/creature (base +
    # updates/pending_db_world) - lib/dsl/registry.py's trained_by() validates
    # every TrainerId against this before registering a trainer_spell row. See
    # lib/trainer_state.py's docstring for why this needs no live DB connection
    # and for its "union of INSERTs, no DELETE/UPDATE replay" limitation.
    trainer_index = trainer_state.load_trainer_index()
    progress("loaded trainer index")
    # spell_script_names / spell_bonus_data / spell_proc / spell_linked_spell / spell_group / ... -
    # built *before* load_classes_dir below (it needs no dsl_classes input, only what's already
    # on disk) so its already-loaded live data can be reused instead of rescanned - both for
    # existing_group_ids right below, and later for render_removal_blocks's typo guard and the
    # linked_spell collision check (review, 2026-09-23 - see lib/spell_tables.py's SpellTableIndex.
    # live_keys()/live_rows()).
    spell_table_index = spell_tables.load_spell_table_index()
    progress("loaded spell table index (spell_script_names/spell_bonus_data/spell_proc/...)")
    # existing spell_group ids (base dump + migrations) - lib/dsl/registry.py's spell_group()/
    # spell_group_rule() accept a member/rule for one of these even when it's outside
    # ids.yaml's own spell_group block (adding to a stock group like 1054/1016 is legitimate).
    existing_group_ids = {key[0] for key in spell_table_index.live_keys("spell_group")}
    # stock SpellShapeshiftForm rows (base DBC + base SQL) - shapeshift_form() builds a full
    # override row starting from whichever of these form_id names.
    shapeshift_index = state.load_stock_rows(dbcfmt.SPELLSHAPESHIFTFORM)
    # T1 (.agents/plans/warlock-rework/warlock-rework.T1-HANDOFF.md): creature_template/
    # creature_template_model - live creature_template entries (for creature_template()'s "fresh
    # id from the reserved block, or override an entry that already exists" check) plus the
    # column/default data creature_template() needs to build a full row - see
    # lib/spell_tables.py's CREATURE_TABLES module docstring for why this table is loaded via its
    # own SpellTableIndex rather than folded into spell_table_index above (never pruned, upsert-only).
    creature_table_index = spell_tables.load_creature_table_index()
    # Full rows, not just entries - creature_template() needs an overridden entry's *current*
    # values to preserve every column the override doesn't mention (see its own docstring; found
    # missing via code review, 2026-09-28 - a bare id set can't tell "override" from "wipe").
    existing_creature_rows = {int(r["entry"]): r for r in creature_table_index.live_rows("creature_template")}
    progress("loaded creature table index (creature_template/creature_template_model)")
    # Hunter T1: the live data retire_talent() (Talent.dbc rows, base client file + promoted migrations)
    # and item_template() (item_template rows, base dump + every migration incl. itemization_templates_v2/)
    # edit an existing row against - see lib/spell_tables.py's ITEM_TABLES for why items use the item-tools
    # overlay. Like creature_template, item_template is never pruned (upsert-only).
    existing_talents = state.load_existing_rows(dbcfmt.TALENT)
    item_live_rows = spell_tables.load_live_item_template_rows()
    item_table_index = spell_tables.load_item_table_index(item_live_rows)
    # Death Knight T1: override_skill_line_ability() edits a live SkillLineAbility row and chr_class() a stock
    # ChrClasses one. The SkillLineAbility replay is ~13 s, so it is loaded on first use and the full run reuses it
    # below (live_skilllineabilities()); an empty ChrClasses index (file missing) makes chr_class() stop with an ERROR.
    live_sla_cache: dict[str, dict[int, dict]] = {}

    def live_skilllineabilities() -> dict[int, dict]:
        if "rows" not in live_sla_cache:
            live_sla_cache["rows"] = state.load_existing_rows(dbcfmt.SKILLLINEABILITY)
        return live_sla_cache["rows"]

    live_data = spell_tables.dsl_live_data(
        existing_talents, item_live_rows, live_skilllineabilities, lambda: state.load_stock_rows(dbcfmt.CHRCLASSES),
        lambda: state.load_stock_rows(dbcfmt.SKILLLINEABILITY), lambda: state.load_stock_rows(dbcfmt.SKILLLINE),
        **spell_tables.stock_enchant_loaders(),
        **spell_tables.class_table_loaders(spell_table_index),
    )
    progress("loaded live Talent.dbc rows and item_template rows")

    try:
        dsl_classes = dsl_registry.load_classes_dir(
            SOURCE_DIR / "classes", ids_cfg=ids_cfg, trainer_index=trainer_index,
            existing_group_ids=existing_group_ids, shapeshift_index=shapeshift_index,
            existing_creature_rows=existing_creature_rows,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data=live_data,
        )
        # source/npcs/*.py: class-less test/tool NPCs (training dummies) - same loader, merged in.
        dsl_npcs = dsl_registry.load_classes_dir(
            SOURCE_DIR / "npcs", ids_cfg=ids_cfg, trainer_index=trainer_index,
            existing_group_ids=existing_group_ids, shapeshift_index=shapeshift_index,
            existing_creature_rows=existing_creature_rows,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS, live_data=live_data,
        )
        _merge_npc_declarations(dsl_classes, dsl_npcs)
        # source/world/*.py: world content tied to no class or NPC (lfg_exclude(), item_template() edits of
        # stock items, the crafting rework's profession recipes and their trained_by() rows) - same loader, merged in.
        dsl_world = dsl_registry.load_classes_dir(
            SOURCE_DIR / "world", ids_cfg=ids_cfg, trainer_index=trainer_index, live_data=live_data,
            existing_group_ids=existing_group_ids, existing_creature_rows=existing_creature_rows,
            creature_columns=spell_tables.CREATURE_TEMPLATE_COLUMNS,
            creature_defaults=spell_tables.CREATURE_TEMPLATE_DEFAULTS,
        )
        _merge_npc_declarations(dsl_classes, dsl_world, "source/world/")
        # source/items/*.py: item() declarations with their loot ladders (item variants IV1), loaded as one package so
        # a dungeon file can import the shared ladders; resolved below by lib/item_variants.py.
        dsl_item_source = dsl_items.load_items_dir(SOURCE_DIR / "items", ids_cfg=ids_cfg, live_data=live_data)
        _merge_npc_declarations(dsl_classes, dsl_item_source, "source/items/")
    except dsl_registry.MissingStockFileError as error:
        print(f"ERROR: {error}")
        return 1
    try:
        dsl_registry.check_retired_talent_tab(dsl_classes)
    except dsl_registry.MissingRetiredTabError as error:
        print(f"ERROR: {error}")
        return 1
    n_dsl = sum(len(v) for v in dsl_classes.values())
    progress(f"loaded source/{{classes,npcs,world,items}}/*.py DSL ({n_dsl} entries)")
    _merge_dsl_sources(spell_entries, talents, dsl_classes)
    if _foreign_id_errors(spell_entries, ids_cfg):
        return 1
    # Dungeon difficulties E2: a declared heroic's derived rows (encounters, spawnMask, difficulty_entry_1, side-table
    # copies), built from live state before anything renders or --check returns, so both see the same rows. The live
    # spawn replay loads only when a heroic is declared.
    dungeon_expansion = None
    if not only_items:  # nothing of the dungeon rows reaches an item-only run
        # The below-60 dungeons' normal boss health scale, on the declared rows before anything reads them.
        scale_errors = normal_boss_health.apply(dsl_classes)
        for error in scale_errors:
            print(f"ERROR: {error}")
        if scale_errors:
            return 1
        # Scarlet Monastery build FD-SM: the declared DungeonEncounter rows (dungeon_encounter() / repoint_encounter())
        # first, so a heroic of the same map counts and copies them. Its ERRORs and notes ride on the dungeon expansion.
        encounter_expansion = dungeon_encounters.expand(dsl_classes, lambda: dungeon_encounters.load_inputs(
            spell_table_index,
            {*existing_creature_rows, *(int(r["entry"]) for r in dsl_classes["creature_templates"])},
            spell_ids={int(e["id"]) for e in spell_entries}, ids_cfg=ids_cfg,
        ))
        for warning in encounter_expansion.warnings:
            print(f"WARNING: {warning}")
        if dungeon_encounters.needs_inputs(dsl_classes):
            progress("built the declared dungeon encounter rows (DungeonEncounter, instance_encounters)")
        dungeon_expansion = dungeon_heroic.expand(
            dsl_classes, lambda: dungeon_heroic.load_live_world(existing_creature_rows, spell_table_index),
            ids_cfg=ids_cfg,
        )
        dungeon_expansion.errors[:0] = encounter_expansion.errors
        dungeon_expansion.notes[:0] = encounter_expansion.notes
        for warning in dungeon_expansion.warnings:
            print(f"WARNING: {warning}")
        if dungeon_heroic.needs_live_world(dsl_classes):
            progress("expanded declared dungeon heroics (encounters, spawnMask, heroic creature templates and rows)")
        # Dungeon finder entries (lfg-classic-heroic): the LFGDungeons / LFGDungeonGroup rows, the entrance positions
        # and the heroic final bosses' finder link (it edits the instance_encounters rows the expansion above derived).
        # Its ERRORs and notes ride on the dungeon expansion, which both the full run and --check report.
        lfg_expansion = lfg_finder.expand(dsl_classes, lambda: lfg_finder.load_inputs(spell_table_index))
        for warning in lfg_expansion.warnings:
            print(f"WARNING: {warning}")
        dungeon_expansion.errors += lfg_expansion.errors
        dungeon_expansion.notes += lfg_expansion.notes
        if lfg_finder.needs_inputs(dsl_classes):
            progress("built the declared dungeon finder entries (LFGDungeons, LFGDungeonGroup, entrance positions)")
    # Item variants IV1: every item()'s ladder tiers, checked and given their item_template entries (the lock file
    # source/items/item_ids.lock). The itemization tables load only when an item is declared.
    item_expansion = item_variants.expand(
        dsl_classes["item_declarations"], ids_cfg=ids_cfg, live_rows=item_live_rows,
        columns=spell_tables.ITEM_TEMPLATE_COLUMNS, items_csv_ids=[e["id"] for e in item_entries],
        item_template_decl_ids=[r["entry"] for r in dsl_classes["item_templates"]],
        item_dbc_ids_loader=lambda: state.load_existing_rows(dbcfmt.ITEM).keys(),
    )
    for warning in item_expansion.warnings:
        print(f"WARNING: {warning}")
    for note in item_expansion.notes + item_variants.summary_notes(item_expansion, check="--check" in sys.argv):
        print(f"note: {note}")
    if dsl_classes["item_declarations"]:
        progress("resolved source/items declarations (ladder tiers, item ids)")
    # Item variants IV10: every tier above an item's first gets its own copy of each `scale="budget"` effect spell
    # and of every spell it reaches, damage and healing scaled by the tier's stat budget (lib/item_spell_copies.py).
    # Added to the declarations before anything renders, so the spell blocks, the client Spell.dbc, the --check lints
    # and the item rows (each tier names its own copy, ResolvedTier.spells) all see them.
    item_spell_expansion = None
    stale_header_error = None
    if item_expansion.assignment is not None and not item_expansion.errors:
        item_spell_expansion = item_spell_copies.expand(
            item_expansion, dsl_classes, ids_cfg,
            taken_loader=lambda: state.load_existing_rows(dbcfmt.SPELL).keys(),
        )
        item_expansion.errors += item_spell_expansion.errors
        for note in item_spell_copies.summary_notes(item_spell_expansion, check="--check" in sys.argv):
            print(f"note: {note}")
        if not item_spell_expansion.errors:
            item_spell_expansion.apply(dsl_classes, spell_entries)
            if "--check" in sys.argv and not only_items:
                # Held back, not appended yet: an error here would stop the rest of the item block (limits, sets,
                # FrameXML notes) below, and a stale header is only a regenerate away (`_defer_stale_header`).
                stale_header_error = item_spell_copies.header_problem(item_spell_expansion.header_text)
    # Crafting rework C7: recipe spells name the minted item they create by its item() key (lib/item_key_refs.py);
    # swap each placeholder for the entry before anything builds a spell row.
    item_expansion.errors += item_key_refs.resolve(
        dsl_classes["spells"], item_expansion.assignment.entries if item_expansion.assignment is not None else None,
    )
    # Item variants IV10 follow-up 1: every tier of an effect item shares one unique-equip ItemLimitCategory
    # (lib/item_limits.py): the tiers' column (before item_emit.build below), the itemlimitcategory_dbc rows (a
    # SPELL_TABLES entry) and the client ItemLimitCategory.dbc rows (the patch-Z merge).
    item_limit_expansion = None
    if item_expansion.assignment is not None and not item_expansion.errors:
        item_limit_expansion = item_limits.expand(
            item_expansion, ids_cfg,
            taken_loader=lambda: [int(k[0]) for k in spell_table_index.live_keys("itemlimitcategory_dbc")],
        )
        item_expansion.errors += item_limit_expansion.errors
        for note in item_limits.summary_notes(item_limit_expansion, check="--check" in sys.argv):
            print(f"note: {note}")
        if not item_limit_expansion.errors:
            dsl_classes["item_limit_categories"].extend(item_limit_expansion.rows)
            if not only_items and (base_error := item_limits.base_file_error(item_limit_expansion.rows,
                                                                               BASE_DBC_DIR)):
                item_expansion.errors.append(base_error)
    # Item variants IV2: the rows every tier owns (lib/item_emit.py). The stock entries' column edits join the
    # item_template() rows (rendered by spell_tables.render_item_blocks); the minted rows, item_itemization and
    # item_budget_variant render below; the Item.dbc entries join items.csv's, so the item block and patch-Z carry
    # them. `item_emission.labels` is the tier label table (entry -> label) IV4 writes.
    item_emission = None
    item_rendered = None
    set_expansion = None
    if item_expansion.assignment is not None and not item_expansion.errors:
        item_emission = item_emit.build(item_expansion)
        item_expansion.errors += item_emission.errors
        # Dungeon sets (lib/item_sets.py): the set tokens join the minted rows (before the labels and the Item.dbc
        # merge below); the itemset_dbc, itemextendedcost_dbc and npc_vendor rows go to dsl_classes (a full run).
        set_expansion = _item_set_expansion(dsl_classes, item_expansion, item_emission, ids_cfg, item_live_rows,
                                            item_entries, only_items)
        item_label_text, label_errors = item_labels.prepare(item_emission.labels)
        item_expansion.errors += label_errors
        if item_label_text is not None and "--check" in sys.argv:
            print(f"note: items: {item_labels.finish(item_label_text, check=True) or 'ItemTierLabels.lua is current'}")
        if "--check" in sys.argv and set_expansion is not None and set_expansion.members:
            member_text, member_errors = item_set_members.prepare(set_expansion.members)
            item_expansion.errors += member_errors
            if member_text is not None:
                member_note = item_set_members.finish(member_text, check=True)
                print(f"note: items: {member_note or 'ItemSetMembers.lua is current'}")
        item_entries, dbc_errors = item_emit.merge_dbc_entries(item_entries, item_emission)
        item_expansion.errors += dbc_errors
        dsl_classes["item_templates"] += item_emission.template_edits
        # Weapon scaling WS0b/WS0c (lib/weapon_spell_power.py): every itemized weapon no item() declaration owns gets
        # the same item_itemization.spell_power_per_dps as the declared ones (k_sp(slot) x its role's m); only rows
        # whose value changes join the item_itemization block (none while the constant is 0 and the column is 0).
        # The itemization tables are the ones the declarations resolved against (always loaded: items are declared).
        if not item_expansion.errors and item_expansion.tables is not None:
            wsp = weapon_spell_power.undeclared_rows(
                item_live_rows, set(dsl_items.item_owned_entries()) | {t.tier.entry for t in item_emission.tiers},
                item_expansion.tables, item_expansion.catalog, cells=item_expansion.physical_cells,
            )
            item_expansion.errors += wsp.errors
            for note in wsp.notes:
                print(f"note: {note}")
            item_emission.itemization_rows += wsp.rows
        if not item_expansion.errors:
            item_rendered = item_emit.render(item_emission, item_live_rows, item_expansion.tables or {})
            for note in item_emit.summary_notes(item_emission, item_rendered):
                print(f"note: {note}")
        # Item variants IV7: the declared boss loot (lib/loot_tables.py), its rules, and the groups that differ from
        # the replayed live loot tables, rendered with the item blocks (so `--only items` carries them too).
        if dsl_classes["loot_declarations"] and not item_expansion.errors:
            item_expansion.errors += _loot_blocks(
                dsl_classes, item_expansion, item_rendered, ids_cfg, existing_creature_rows, only_items,
                lock_text=dungeon_expansion.lock_text if dungeon_expansion and dungeon_expansion.lock_appended
                else None, item_entries=item_live_rows.keys(),
            )
    # The stale ItemSpellCopies.h error joins the list only now, after the item block above printed its notes.
    _defer_stale_header(item_expansion, stale_header_error)
    # Crafting rework C1: the enchant / suffix / gem checks (dangling references, gem and suffix part gotchas, suffix
    # pools). They read the declared items too, so they sit after the item expansion, and before anything is written
    # (the potency sheets below, the --only items hand-over). A missing stock file only stops a run that needs it.
    enchant_errors, enchant_warnings = enchant_tables.check(
        dsl_classes,
        pool_rows=enchant_tables.merged_pool_rows(
            trainer_state.load_table_rows("item_enchantment_template"), dsl_classes.get("item_enchantment_pools", []),
        ),
        items=enchant_tables.item_columns(item_live_rows, item_emission, dsl_classes["item_templates"]),
        load_stock=enchant_tables.stock_loader(BASE_DBC_DIR),
    )
    for warning in enchant_warnings:
        print(f"WARNING: {warning}")
    if enchant_errors:
        for error in enchant_errors:
            print(f"ERROR: {error}")
        return 1
    # Zul'Gurub DT-T: the declared char_title() rows need the stock CharTitles.dbc (base layer, bit collisions).
    title_errors = char_titles.check(dsl_classes, load_stock=char_titles.stock_loader(BASE_DBC_DIR))
    if title_errors:
        for error in title_errors:
            print(f"ERROR: {error}")
        return 1
    # Classless Hero HC1: the declared class tables (lib/dsl/classes.py) need the stock files as base layers and must
    # not shadow stock ids, outfits or pairs; a run that declares none reads nothing.
    class_errors = class_tables.check(
        dsl_classes, load_stock=lambda table: class_tables.stock_loader(table, BASE_DBC_DIR)(),
        stock_directory=BASE_DBC_DIR,
    )
    if class_errors:
        for error in class_errors:
            print(f"ERROR: {error}")
        return 1
    # The Item.dbc guard compares the full build's custom items with the deployed file; a scoped run keeps every item
    # row it does not own as deployed, so the general drop guard below covers it instead.
    if not scope_names and not item_expansion.errors and \
            _item_dbc_drop_guard(item_entries, ids_cfg, patch_base or _guard_archive(deployed_patch)) != 0:
        return 1
    if only_items:  # before the potency sheets and generated headers below: an item-only run writes neither
        return _run_only_items(
            progress, check="--check" in sys.argv, ids_cfg=ids_cfg, item_entries=item_entries,
            item_live_rows=item_live_rows, item_table_index=item_table_index, dsl_classes=dsl_classes,
            item_expansion=item_expansion, item_emission=item_emission, item_rendered=item_rendered,
            patch_base=patch_base, corpus=corpus, item_spell_expansion=item_spell_expansion,
            limit_problems=_item_limit_problems(item_limit_expansion, spell_table_index, dsl_classes),
            set_expansion=set_expansion,
        )
    if n_dsl:
        creature_counts = {
            **spell_tables.count_declared(dsl_classes),
            **spell_tables.count_declared(dsl_classes, tables=spell_tables.CREATURE_TABLES),
            **spell_tables.count_declared(dsl_classes, tables=spell_tables.ITEM_TABLES),
        }
        print(
            f"note: source/classes/*.py + source/npcs/*.py (DSL) contributed {len(dsl_classes['spells'])} "
            f"spell(s), {len(dsl_classes['talents'])} talent(s), {len(dsl_classes['tabs'])} "
            f"talent tab(s), {len(dsl_classes['skill_line_abilities'])} skill line "
            f"abilitie(s), {len(dsl_classes['trainer_spells'])} trainer spell grant(s), "
            + ", ".join(f"{n} {name}" for name, n in creature_counts.items() if n)
        )
    # Potency system (docs/potency-system.md "Potency sheet", PLAN P2 step 6): one docs/potency/
    # <class>.md per class with at least one potency effect - local and not committed, like the
    # rest of docs/ (rewritten every run, same as the DSL's own `_potency` stash this reads).
    potency_sheets = potency_sheet.write_sheets(dsl_classes, REPO_ROOT / "docs" / "potency")
    if potency_sheets:
        print(f"note: wrote {len(potency_sheets)} potency sheet(s) to docs/potency/")
    # Generated per-class C++ constants header (docs/potency-system.md "Script numbers" tier 3,
    # PLAN P2b) - unlike the potency sheet above, this file IS committed (the CMake build doesn't
    # run Python), so it's only written for classes that have opted in
    # (CLASSES_WITH_GENERATED_HEADERS) rather than for every class with any spell at all.
    if "--check" in sys.argv:
        return _check_report(
            corpus, progress, ids_cfg, spell_entries, talents, dsl_classes, spell_table_index, existing_talents,
            CLASSES_WITH_GENERATED_HEADERS, dungeon_expansion=dungeon_expansion, item_expansion=item_expansion,
        )
    if item_expansion.errors:
        for error in item_expansion.errors:
            print(f"ERROR: {error}")
        return 1
    else:
        for warning in header_gen.collect_warnings(dsl_classes, CLASSES_WITH_GENERATED_HEADERS):
            print(f"WARNING: {warning}")
        header_classes = CLASSES_WITH_GENERATED_HEADERS
        if scope_names:  # a scoped run writes its own classes' headers only
            header_classes = tuple(c for c in CLASSES_WITH_GENERATED_HEADERS if c in scope_names)
        written_headers = header_gen.write_headers(dsl_classes, GENERATED_HEADER_DIR, header_classes)
        if written_headers:
            print(f"note: wrote {len(written_headers)} generated header(s): {', '.join(written_headers)}")
    for warning in lint.check_linked_spell_key_collisions(
        spell_table_index.live_rows("spell_linked_spell") + dsl_classes["linked_spells"]
    ):
        print(f"WARNING: {warning}")
    # T1: creature_template/creature_template_model - never pruned (creature_template can't be
    # DELETEd, and pruning only the model row would leave a creature without one), so this is
    # entirely separate from the spell_table_index prune/render pass below - see
    # lib/spell_tables.py's CREATURE_TABLES module docstring.
    conflicts = spell_tables.check_creature_edit_conflicts(dsl_classes)
    if conflicts:
        for error in conflicts:
            print(f"ERROR: {error}")
        return 1
    creature_blocks = spell_tables.render_creature_blocks(creature_table_index, dsl_classes)
    for line in spell_tables.render_creature_retirement_report(creature_table_index, dsl_classes):
        print(line)
    item_blocks = spell_tables.render_item_blocks(item_table_index, dsl_classes)
    for line in spell_tables.render_item_retirement_report(item_table_index, dsl_classes):
        print(line)
    known_model_display_ids = {
        int(r["DisplayID"]) for r in trainer_state.load_table_rows("creature_model_info")
    }
    has_model = (
        {int(r["CreatureID"]) for r in dsl_classes["creature_template_models"]}
        | {int(k[0]) for k in creature_table_index.live_keys("creature_template_model")}
    )
    for warning in lint.check_creature_trigger_flag_with_model(dsl_classes["creature_templates"], has_model):
        print(f"WARNING: {warning}")
    for warning in lint.check_creature_model_display_id(
        dsl_classes["creature_template_models"], known_model_display_ids
    ):
        print(f"WARNING: {warning}")
    for warning in lint.check_creature_without_model(dsl_classes["creature_templates"], has_model):
        print(f"WARNING: {warning}")
    trainer_spell_rows = _priced_trainer_spells(dsl_classes, trainer_index)
    # Declared removals (unbind_script/unlink_spell/leave_spell_group/untrain/remove_spell_proc/
    # unbind_bonus_coefficients) - a row this tool
    # never emitted itself (stock data, or an older hand-written migration), so the prune pass
    # above can't reach it. See lib/spell_tables.py's "Declared removals" section. Reuses
    # spell_table_index's/trainer_index's already-loaded live data for the three REMOVAL_TABLES
    # entries that overlap SPELL_TABLES, instead of a fresh rescan per table (review, 2026-09-23).
    removal_live_keys = {
        spec.name: spell_table_index.live_keys(spec.name) for spec in spell_tables.SPELL_TABLES
    }
    removal_live_keys["trainer_spell"] = set(trainer_index.existing_trainer_spells.keys())
    removal_blocks, removal_report = spell_tables.render_removal_blocks(dsl_classes, removal_live_keys)
    for line in removal_report:
        print(line)
    progress("rendered spell-table blocks (prune + removal passes done)")

    existing_spells = state.load_existing_rows(dbcfmt.SPELL)
    existing_talenttabs = state.load_existing_rows(dbcfmt.TALENTTAB)
    existing_skilllineabilities = dict(live_skilllineabilities())
    existing_items = state.load_existing_rows(dbcfmt.ITEM)
    existing_secondary_by_id = {
        name: state.load_existing_rows(table) for name, table in SECONDARY_TABLES.items()
    }
    existing_secondary = {name: list(rows.values()) for name, rows in existing_secondary_by_id.items()}
    progress("loaded existing (db_world-promoted-aware) DBC state")

    # pet-stale-ranks: stock SkillLineAbility rows still teach pets every superseded rank of a
    # collapsed chain (SpellMgr::LoadPetLevelupSpellMap). Override each with AcquireMethod 0 - see
    # lib/superseded_ranks.py. Appended before both resolve passes, so the rows reach the SQL and
    # the client patch like declared ones; a declared row with the same ID wins.
    stock_skilllineabilities = state.load_stock_rows(dbcfmt.SKILLLINEABILITY)
    rank_overrides = superseded_ranks.skilllineability_overrides(
        load_spell_ranks_chains(), dsl_classes["spells"], stock_skilllineabilities,
        talents["skill_line_abilities"], existing_skilllineabilities,
    )
    declared_sla_entries = list(talents["skill_line_abilities"])  # before any generated override joins the list
    talents["skill_line_abilities"].extend(rank_overrides.entries)
    rank_override_ids = {e["id"] for e in rank_overrides.entries}
    # Hunter T1: retire_pet_spell() declarations ride the same two paths - AcquireMethod 0 on the stock
    # SkillLineAbility rows that teach the spell to pets, and a strip from the CreatureSpellData records
    # applied below with the superseded-rank mapping (one row per record).
    pet_retirements = dsl_classes["pet_spell_retirements"]
    retire_overrides = superseded_ranks.Overrides()
    spell_data_strips: dict[int, frozenset[int]] = {}
    retire_warnings: list[str] = []
    if pet_retirements:
        if not (BASE_DBC_DIR / dbcfmt.CREATUREFAMILY.dbc_filename).is_file():
            print(
                f"ERROR: retire_pet_spell() was declared but there is no stock {dbcfmt.CREATUREFAMILY.dbc_filename} "
                f"in {BASE_DBC_DIR.relative_to(REPO_ROOT)} - copy it from the worldserver's DBC directory "
                f"(ac-worldserver:/azerothcore/env/dist/data/dbc/) into that directory"
            )
            return 1
        retire_overrides = superseded_ranks.retired_skilllineability_overrides(
            pet_retirements, stock_skilllineabilities,
            superseded_ranks.family_skill_lines(state.load_stock_rows(dbcfmt.CREATUREFAMILY)),
            declared_sla_entries, rank_override_ids, existing_skilllineabilities,
        )
        spell_data_strips, retire_warnings = superseded_ranks.spell_data_strips(
            pet_retirements, existing_creature_rows, state.load_stock_rows(dbcfmt.CREATURESPELLDATA),
            rank_overrides.superseded,
            superseded_ranks.family_skill_lines(state.load_stock_rows(dbcfmt.CREATUREFAMILY)),
            {
                **stock_skilllineabilities,
                **{e["id"]: build.build_skilllineability_row(e) for e in talents["skill_line_abilities"]},
                **{e["id"]: build.build_skilllineability_row(e) for e in retire_overrides.entries},
            },
        )
        for retirement in pet_retirements:
            if retirement["spell_id"] not in retire_overrides.matched and not any(
                retirement["spell_id"] in spells for spells in spell_data_strips.values()
            ):
                scope = "every family" if retirement["families"] is None else f"families {list(retirement['families'])}"
                retire_warnings.append(
                    f"retire_pet_spell({retirement['spell_id']}) matches nothing for {scope}: no stock pet "
                    f"SkillLineAbility row on their skill lines and no CreatureSpellData record to strip - "
                    f"wrong spell id or family?"
                )
        talents["skill_line_abilities"].extend(retire_overrides.entries)
        rank_override_ids |= {e["id"] for e in retire_overrides.entries}
    # Default pet spells (CreatureSpellData via creature_template.PetSpellDataId) name the same ranks,
    # and SpellMgr's LoadPetDefaultSpells_helper only drops those in the family's level-up set, which
    # the overrides above just shrank. Server-only rows, emitted as their own block below.
    spell_data_overrides = superseded_ranks.creaturespelldata_overrides(
        rank_overrides.superseded, state.load_stock_rows(dbcfmt.CREATURESPELLDATA),
        state.load_existing_rows(dbcfmt.CREATURESPELLDATA), spell_data_strips,
    )
    for warning in rank_overrides.collisions + rank_overrides.warnings + spell_data_overrides.warnings:
        print(f"WARNING: superseded ranks: {warning}")
    for warning in retire_overrides.collisions + retire_overrides.warnings + retire_warnings:
        print(f"WARNING: retire_pet_spell: {warning}")
    if pet_retirements:
        print(
            f"note: retire_pet_spell: {len(pet_retirements)} retirement(s), {len(retire_overrides.entries)} "
            f"SkillLineAbility row(s) overridden to AcquireMethod 0, {len(spell_data_strips)} CreatureSpellData "
            f"record(s) stripped"
        )
    print(
        f"note: superseded ranks: {len(rank_overrides.superseded)} superseded rank(s) of collapsed chains, "
        f"{len(rank_overrides.entries)} SkillLineAbility row(s) overridden to AcquireMethod 0 on skill "
        f"line(s) {sorted({e['skill_line'] for e in rank_overrides.entries})}; "
        f"{len(spell_data_overrides.rows)} CreatureSpellData record(s) with the survivor in place of a "
        f"superseded rank, {len(spell_data_overrides.to_emit)} not yet live"
    )
    if not (BASE_DBC_DIR / dbcfmt.CREATURESPELLDATA.dbc_filename).is_file():
        print(
            f"WARNING: superseded ranks: no stock {dbcfmt.CREATURESPELLDATA.dbc_filename} in "
            f"{BASE_DBC_DIR.relative_to(REPO_ROOT)}, so pets' default spells keep their superseded ranks - "
            f"extract DBFilesClient/{dbcfmt.CREATURESPELLDATA.dbc_filename} from the client's patch-enUS.MPQ "
            f"into that directory (see .agents/docs/systems/dbc-tools.md)"
        )

    # melee-haste-gcd T1: one hidden GCD-haste aura per class family, its classmasks computed from the merged
    # spell data (lib/gcd_haste.py, policy in source/gcd_haste.py). Appended before both resolve passes, so
    # the rows reach the SQL and the client patch like declared ones. A bit shared with a spell the core
    # already hastes stops the run.
    # What a player can still be taught: replayed trainer_spell rows of a reachable trainer (minus untrain()
    # removals) plus trained_by() declarations. A superseded rank in here is still learnable, so it is not
    # left out of the masks.
    removed_grants = {(int(r["TrainerId"]), int(r["SpellId"])) for r in dsl_classes["trainer_removals"]}
    live_grants = [key for key in trainer_pricing.replay_trainer_spells() if key not in removed_grants]
    declared_grants = {int(r["SpellId"]) for r in dsl_classes["trainer_spells"]}
    trainer_reachable = lambda trainer_id: not trainer_index.trainer_problems(trainer_id)  # noqa: E731
    trainer_taught = declared_grants | {spell for trainer, spell in live_grants if trainer_reachable(trainer)}
    try:
        gcd_entries, gcd_result = _gcd_haste_entries(
            spell_entries, talents, dsl_classes["spells"], rank_overrides.superseded, trainer_taught, existing_spells,
            existing_talents, existing_talenttabs, existing_skilllineabilities, existing_secondary, ids_cfg,
        )
    except gcd_haste.GcdHasteError as error:
        print(f"ERROR: gcd haste: {error}")
        return 1
    for line in gcd_haste.report_lines(gcd_result):
        print(line)
    for warning in gcd_result.warnings:
        print(f"WARNING: gcd haste: {warning}")
    # The masks leave out NOT_CASTABLE spells (and superseded ranks nobody teaches) on the premise that no
    # player can learn them: check that against the replayed trainer_spell rows and trained_by() declarations.
    gcd_result.errors.extend(gcd_haste.untrainable_errors(
        gcd_result.assumed_untrainable, live_grants, trainer_reachable, declared_grants,
    ))
    if gcd_result.errors:
        for error in gcd_result.errors:
            print(f"ERROR: gcd haste: {error}")
        return 1
    taken = {e["id"] for e in spell_entries}
    for entry in gcd_entries:
        if entry["id"] in taken:
            print(f"ERROR: gcd haste: aura spell ID {entry['id']} is already declared in source/")
            return 1
    spell_entries.extend(gcd_entries)
    if _foreign_id_errors(gcd_entries, ids_cfg, "gcd haste: "):
        return 1
    # Bind the runtime AuraScript to every generated aura like any scripted_by() binding, then render the
    # spell-table blocks once, so the new rows are diffed and pruned with the rest.
    dsl_classes["spell_script_names"].extend(gcd_haste.script_rows(gcd_entries))
    spell_table_blocks = spell_tables.render_blocks(spell_table_index, dsl_classes)
    # Prune: rows an *earlier* run of this script emitted that source/classes/*
    # no longer declares (a removed scripted_by()/procs_on()/bonus_coefficients()).
    # render_blocks above only ever speaks about rows still declared, so without
    # this an orphan stays live in the world DB forever - see
    # .agents/plans/dbc-tools-prune-pass/dbc-tools-prune-pass.PLAN.md for why
    # provenance is "did a generated file emit it", not "is it one of our spell ids".
    if "--no-prune" in sys.argv:
        prune_blocks, prune_report = [], ["prune: skipped (--no-prune)"]
    else:
        prune_blocks, prune_report = spell_tables.render_prune_blocks(spell_table_index, dsl_classes)
    for line in prune_report:
        print(line)
    # Dungeon sets (lib/item_sets.py): the itemset_dbc, itemextendedcost_dbc and npc_vendor rows, diffed and pruned
    # against their own index.
    set_blocks, set_prune_report = item_sets.render_blocks(
        item_sets.load_index(), dsl_classes, prune="--no-prune" not in sys.argv,
    )
    for line in set_prune_report:
        print(line)
    progress("computed GCD-haste auras")

    # Reconcile source/ against what's actually live: an entry is either new
    # (id inside the reserved block), a deliberate edit to something that
    # already exists (id outside the block, but changed), or an untouched
    # reference copy pulled in for reading only (id outside the block,
    # unchanged) — the last case is silently skipped. See lib/resolve.py.
    # Spell comparisons use a throwaway ReuseContext so an unchanged
    # reference spell's build attempt can't leave an orphan minted
    # secondary-table row behind (see resolve.py's build_one note).
    scratch_reuse = ReuseContext(existing_secondary, ids_cfg)
    spell_resolved = resolve.resolve_rows(
        spell_entries, ids_cfg["spell"], existing_spells,
        lambda e: build.build_spell_row(e, scratch_reuse),
    )
    talent_resolved = resolve.resolve_rows(
        talents["talents"], ids_cfg["talent"], existing_talents, build.build_talent_row,
    )
    talenttab_resolved = resolve.resolve_rows(
        talents["tabs"], ids_cfg["talenttab"], existing_talenttabs, build.build_talenttab_row,
    )
    skilllineability_resolved = resolve.resolve_rows(
        talents["skill_line_abilities"], ids_cfg["skilllineability"],
        existing_skilllineabilities, build.build_skilllineability_row,
    )
    item_resolved = resolve.resolve_rows(
        item_entries, ids_cfg["item"], existing_items, build.build_item_row,
    )
    # Superseded-rank overrides are generated, not pulled-in copies: once promoted they resolve as
    # unchanged, so count them apart. They sit outside the reserved block, so each is edited or unchanged.
    n_live_rank_overrides = len(rank_override_ids - set(skilllineability_resolved.edited_ids))
    n_unchanged_sla = skilllineability_resolved.unchanged - n_live_rank_overrides
    n_unchanged = (
        spell_resolved.unchanged + talent_resolved.unchanged + talenttab_resolved.unchanged
        + n_unchanged_sla + item_resolved.unchanged
    )
    if n_unchanged:
        print(
            f"note: {n_unchanged} row(s) in source/ are unchanged copies of existing data "
            f"(pulled in for reference — see apps/dbc-tools/README.md) and were not "
            f"generated: {spell_resolved.unchanged} spell(s), {talent_resolved.unchanged} "
            f"talent(s), {talenttab_resolved.unchanged} talent tab(s), "
            f"{n_unchanged_sla} skill line abilitie(s), "
            f"{item_resolved.unchanged} item(s)"
        )
    if n_live_rank_overrides:
        print(f"note: superseded ranks: {n_live_rank_overrides} SkillLineAbility override(s) already live")
    n_edited = (
        len(spell_resolved.edited_ids) + len(talent_resolved.edited_ids)
        + len(talenttab_resolved.edited_ids) + len(skilllineability_resolved.edited_ids)
        + len(item_resolved.edited_ids)
    )
    if n_edited:
        print(
            f"editing {len(spell_resolved.edited_ids)} existing spell(s) "
            f"{spell_resolved.edited_ids}, {len(talent_resolved.edited_ids)} talent(s) "
            f"{talent_resolved.edited_ids}, {len(talenttab_resolved.edited_ids)} talent "
            f"tab(s) {talenttab_resolved.edited_ids}, "
            f"{len(skilllineability_resolved.edited_ids)} skill line abilitie(s) "
            f"{skilllineability_resolved.edited_ids}, {len(item_resolved.edited_ids)} "
            f"item(s) {item_resolved.edited_ids}"
        )
    progress("resolved source/ against existing rows (new/edited/unchanged split)")

    # Stale overlay rows (lib/stale_overlay.py): the split above compares against promoted state only, so a row an
    # earlier run wrote into a still-pending migration and that is now back at its stock values (Shockwave's talent
    # move) reads as unchanged and would stay live. Delete such rows, re-emit a declared row whose live overlay row
    # differs, and re-emit a reserved block whose live content differs.
    stock_spells = state.load_stock_rows(dbcfmt.SPELL)
    stock_talents = state.load_stock_rows(dbcfmt.TALENT)
    stock_talenttabs = state.load_stock_rows(dbcfmt.TALENTTAB)
    stock_items = state.load_stock_rows(dbcfmt.ITEM)
    all_spell_rows = [build.build_spell_row(e, scratch_reuse) for e in spell_entries]
    stale_inputs = (
        ("spell", dbcfmt.SPELL, spell_entries, all_spell_rows, spell_resolved, stock_spells),
        (
            "talent", dbcfmt.TALENT, talents["talents"], [build.build_talent_row(e) for e in talents["talents"]],
            talent_resolved, stock_talents,
        ),
        (
            "talenttab", dbcfmt.TALENTTAB, talents["tabs"], [build.build_talenttab_row(e) for e in talents["tabs"]],
            talenttab_resolved, stock_talenttabs,
        ),
        (
            "skilllineability", dbcfmt.SKILLLINEABILITY, talents["skill_line_abilities"],
            [build.build_skilllineability_row(e) for e in talents["skill_line_abilities"]],
            skilllineability_resolved, stock_skilllineabilities,
        ),
        (
            "item", dbcfmt.ITEM, item_entries, [build.build_item_row(e) for e in item_entries], item_resolved,
            stock_items,
        ),
    )
    stale_deletes, stale_force = _apply_stale_overlay(stale_inputs, ids_cfg)
    progress("checked live overlay rows for stale generated rows")

    # Real build pass (real ReuseContext this time) over just what survived
    # reconciliation — this is what actually gets emitted to SQL.
    reuse = ReuseContext(existing_secondary, ids_cfg)
    spell_rows = [build.build_spell_row(e, reuse) for e in spell_resolved.entries]
    # Pure stock client rows (stock_spells, loaded above): the classmask lint exempts an effect only if it matches
    # stock exactly.
    for warning in lint.check_classmask_scoping(spell_resolved.entries, spell_rows, stock_spells):
        print(f"WARNING: {warning}")
    for warning in lint.check_missing_skill_line_ability(
        spell_resolved.entries, skilllineability_resolved.entries, existing_skilllineabilities, ids_cfg,
    ):
        print(f"WARNING: {warning}")
    # PLAN A9: raw_overrides silently beating a typed field build_spell_row also sets (lib/build.py
    # applies raw_overrides last) - see lib/lint.py's own docstring for the bug this already
    # shipped (nine spells kept their rank-1 cast time instead of the DSL's cast_time_ms).
    # Scans the *full* spell_entries, not spell_resolved.entries - resolve_rows silently drops any
    # entry whose built row is unchanged from what's already live (an "unchanged reference copy"),
    # which is exactly where a still-live A9-shaped bug hides: a spell nobody edited this run
    # never gets built or compared, so the mismatch stays invisible to a resolved-only scan (found
    # via review, 2026-09-23 - a first version of this check scanned spell_resolved.entries and
    # wrongly concluded all nine PLAN A9 spells were already fixed).
    for warning in lint.check_raw_override_typed_mismatch(spell_entries, existing_secondary_by_id):
        print(f"WARNING: {warning}")
    # Paladin T1: remove_spell_proc() on a spell whose DBC ProcTypeMask is still non-zero doesn't
    # disable the proc (SpellMgr builds a default row from it). Stock spells outside source come
    # from existing_spells (base Spell.dbc + promoted SQL); this run's built rows overlay them.
    # Talent rank chains (Talent.dbc, not spell_ranks); DSL/YAML ranks override existing rows.
    rank_chains = lint.build_talent_rank_chains(existing_talents, talents["talents"])
    for warning in lint.check_removed_proc_flags(
        [int(r["SpellId"]) for r in dsl_classes["proc_removals"]],
        {**existing_spells, **{int(r["ID"]): r for r in spell_rows}},
        rank_chains,
        [int(r["SpellId"]) for r in dsl_classes["spell_procs"]],
    ):
        print(f"WARNING: {warning}")
    # Same full-population scan: RangeIndex 0 on a spell aimed at another unit fails CheckRange
    # silently (Fury of Elune's beam did no damage - docs/bugs-and-fixes.md).
    zero_range_warnings = lint.check_zero_range_unit_target(spell_entries)
    for warning in zero_range_warnings:
        print(f"WARNING: {warning}")
    # X1 (paladin-rework SHARED B6 item 7): the broader custom-id (>= 200000) variant - non-self
    # means anything but the caster, dest/area targets included. Ids the check above already
    # reported are skipped so a spell never prints twice.
    already_reported = {
        int(w.split()[1]) for w in zero_range_warnings
    }
    for warning in lint.check_range_on_nonself_helpers(spell_entries, skip_ids=already_reported):
        print(f"WARNING: {warning}")
    # Custom spells default to EquippedItemClass 0, which fails every cast (silently when triggered).
    for warning in lint.check_custom_equipped_item_class(spell_entries):
        print(f"WARNING: {warning}")
    # Full declared population (like the scans above): a family-0 SpellMod already live is not "edited",
    # so a resolved-only scan would hide it (all_spell_rows: built above, for the stale overlay check).
    for warning in lint.check_family_zero_spellmods(spell_entries, all_spell_rows, stock_spells):
        print(f"WARNING: {warning}")
    # Shaman T1 lints (same population and function as --check, with the promoted-aware spell and SLA state).
    for warning in _t1_content_warnings(
        dsl_classes, talents, spell_entries, all_spell_rows, existing_spells,
        list(existing_skilllineabilities.values()),
        _proc_shadow_inputs(spell_table_index, dsl_classes, talents, existing_talents),
    ):
        print(f"WARNING: {warning}")
    talent_rows = [build.build_talent_row(e) for e in talent_resolved.entries]
    talenttab_rows = [build.build_talenttab_row(e) for e in talenttab_resolved.entries]
    skilllineability_rows = [
        build.build_skilllineability_row(e) for e in skilllineability_resolved.entries
    ]
    item_rows = [build.build_item_row(e) for e in item_resolved.entries]
    # Hunter T1 (SHARED C7.6): the PLAN section 2 family-bit rules. Pet skill lines = the shared 270 plus
    # every CreatureFamily.dbc line (the lint adds 270 itself); without the stock file only 270 is known.
    pet_skill_lines: set[int] = set()
    if (BASE_DBC_DIR / dbcfmt.CREATUREFAMILY.dbc_filename).is_file():
        for lines in superseded_ranks.family_skill_lines(state.load_stock_rows(dbcfmt.CREATUREFAMILY)).values():
            pet_skill_lines.update(lines)
    else:
        missing = _creature_family_missing_warning(all_spell_rows)
        if missing:
            print(missing)
    # The whole declared population, like --check and the other full-population scans: a live, unedited spell is
    # not "resolved", so a resolved-only scan would hide a rule break that --check shows.
    for warning in lint.check_family_bit_rules(
        spell_entries, all_spell_rows, dsl_classes["spell_procs"],
        list({**existing_skilllineabilities, **{int(r["ID"]): r for r in skilllineability_rows}}.values()),
        pet_skill_lines,
    ):
        print(f"WARNING: {warning}")
    # Hunter T1: a declared item_template() class/subclass must match the Item.dbc the server will have
    # (stock plus item_dbc overlay plus this run's rows), and no bow/gun/crossbow may still need ammo.
    for warning in lint.check_item_dbc_consistency(
        dsl_classes["item_templates"], {**existing_items, **{int(r["ID"]): r for r in item_rows}},
    ):
        print(f"WARNING: {warning}")
    minted_item_rows = {int(r["entry"]): r for r in item_emission.template_rows} if item_emission else {}
    for warning in lint.check_ranged_ammo_type(
        dsl_classes["item_templates"], item_entries, {**item_live_rows, **minted_item_rows},
    ):
        print(f"WARNING: {warning}")
    progress("built rows for SQL emission and ran lint checks")

    # Second reconciliation pass, against pure-vanilla state instead of
    # state.load_existing_rows's db_world-promoted-aware state, purely to
    # decide what the *client patch* needs to carry — see state.py's "Two
    # baselines, two purposes" note. Reuses the same `reuse` (idempotent
    # find_or_mint, see reuse.py) so this can't mint a duplicate secondary row
    # for something the SQL-emission pass above already minted one for. (stock_talents, stock_talenttabs and
    # stock_items: loaded above, for the stale overlay check.)
    # P9 (potency-system.PLAN.md, D12): SpellDescriptionVariables references - a tooltip variable
    # the spell's entry doesn't define renders as a literal `$<var>` in the client. Errors stop the
    # run here, before any SQL or patch is written.
    stock_tooltip_vars = None
    if (BASE_DBC_DIR / dbcfmt.SPELLDESCRIPTIONVARIABLES.dbc_filename).is_file():
        stock_tooltip_vars = {
            entry_id: row["Variables"]
            for entry_id, row in state.load_stock_rows(dbcfmt.SPELLDESCRIPTIONVARIABLES).items()
        }
    tooltip_errors, tooltip_notes = lint.check_tooltip_vars(
        spell_entries, dsl_classes["tooltip_vars"], stock_tooltip_vars,
        set(stock_spells) | set(existing_spells) | {e["id"] for e in spell_entries},
    )
    for note in tooltip_notes:
        print(f"note: {note}")
    # D1: a live spell_bonus_data row silently overrides an SP-only potency spell's coefficient
    # (lint.check_potency_bonus_overrides). Same stop-before-SQL treatment as the tooltip errors.
    spell_names = {e["id"]: e["name"] for e in spell_entries}
    # Rows this run's own prune pass deletes are not live in the output (squashing the earlier
    # generated files would otherwise trip D1 on every previously-pruned row).
    pruned_bonus_ids = (
        set() if "--no-prune" in sys.argv
        else {int(k[0]) for k in spell_tables.pruned_keys(spell_table_index, dsl_classes, "spell_bonus_data")}
    )
    bonus_errors = lint.check_potency_bonus_overrides(
        # A pure weapon_potency effect's all-zero marker row (potency audit S2) has no coefficient for a live
        # spell_bonus_data row to override, so it is not a D1 candidate on its own.
        {
            r["spell_id"]: spell_names.get(r["spell_id"], "?")
            for r in dsl_classes["potency_corrections"] if not r.get("_weapon_marker")
        },
        {int(r["entry"]) for r in dsl_classes["spell_bonus_data"]},
        {int(r["entry"]) for r in dsl_classes["bonus_removals"]},
        trainer_state.load_keyed_table_rows(
            "spell_bonus_data", ("entry", "direct_bonus", "dot_bonus", "ap_bonus", "ap_dot_bonus", "comments"),
        ),
        pruned_bonus_ids,
    )
    # Potency audit S1 (same lint as --check, which returns before this point).
    bonus_errors += lint.check_potency_defense_type(
        spell_entries, {int(r["entry"]) for r in dsl_classes["spell_bonus_data"]},
    )
    # Potency audit S3 (same lint as --check).
    bonus_errors += lint.check_weapon_potency(dsl_classes["spells"])
    # Paladin T1: a spell using a custom (spellcategory-block) Category with no spell_category()
    # declaration silently loses its category cooldown on the server.
    category_errors = lint.check_undeclared_spell_categories(
        spell_entries, {int(r["ID"]) for r in dsl_classes["spell_categories"]}, ids_cfg.get("spellcategory"),
    )
    category_base_error = _spell_category_base_error(
        _spell_category_rows(dsl_classes["spell_categories"]), BASE_DBC_DIR,
    )
    if category_base_error:
        category_errors.append(category_base_error)
    # Death Knight T1: the same for a RuneCostID in the spellrunecost block with no spell_rune_cost() declaration, and
    # for declared rune costs with no stock SpellRuneCost.dbc to merge into (shared with --check).
    category_errors.extend(_rune_cost_errors(spell_entries, dsl_classes, ids_cfg))
    lfg_dungeons = (
        state.load_stock_rows(dbcfmt.LFGDUNGEONS)
        if (BASE_DBC_DIR / dbcfmt.LFGDUNGEONS.dbc_filename).is_file() else None
    )
    lfg_errors, lfg_notes = lint.check_lfg_exclusions(dsl_classes["lfg_disables"], lfg_dungeons)
    for note in lfg_notes:
        print(f"note: {note}")
    # Dungeon difficulties E1 + E2 (shared with --check): declared heroics and their derived rows.
    lfg_errors += dungeon_checks.errors_for_run(dsl_classes, spell_table_index, expansion=dungeon_expansion)
    for note in dungeon_checks.summary_notes(dsl_classes["dungeons"], dungeon_expansion):
        print(f"note: {note}")
    percent_errors = lint.check_percent_field_potency(spell_entries)
    if tooltip_errors or bonus_errors or category_errors or lfg_errors or percent_errors:
        for error in tooltip_errors + bonus_errors + category_errors + lfg_errors + percent_errors:
            print(f"ERROR: {error}")
        return 1
    client_spell_resolved = resolve.resolve_rows(
        spell_entries, ids_cfg["spell"], stock_spells,
        lambda e: build.build_spell_row(e, scratch_reuse),
    )
    client_talent_resolved = resolve.resolve_rows(
        talents["talents"], ids_cfg["talent"], stock_talents, build.build_talent_row,
    )
    client_talenttab_resolved = resolve.resolve_rows(
        talents["tabs"], ids_cfg["talenttab"], stock_talenttabs, build.build_talenttab_row,
    )
    client_skilllineability_resolved = resolve.resolve_rows(
        talents["skill_line_abilities"], ids_cfg["skilllineability"],
        stock_skilllineabilities, build.build_skilllineability_row,
    )
    client_item_resolved = resolve.resolve_rows(
        item_entries, ids_cfg["item"], stock_items, build.build_item_row,
    )
    client_spell_rows = [build.build_spell_row(e, reuse) for e in client_spell_resolved.entries]
    client_talent_rows = [build.build_talent_row(e) for e in client_talent_resolved.entries]
    client_talenttab_rows = [
        build.build_talenttab_row(e) for e in client_talenttab_resolved.entries
    ]
    client_skilllineability_rows = [
        build.build_skilllineability_row(e) for e in client_skilllineability_resolved.entries
    ]
    client_item_rows = [build.build_item_row(e) for e in client_item_resolved.entries]
    progress("built client-patch rows (resolved against pure-vanilla stock baseline)")

    # Hunter T1 (SHARED §C7.10): a Talent row on a TalentTab nobody declared crashes mod-playerbots and
    # reads a null tab in the core. Checked on both populations - the server's live-plus-built rows (what
    # the SQL overlay leaves in the DB) and the client's stock-plus-built rows (what patch-Z ships).
    tab_ref_errors = lint.check_talent_tab_refs(
        [*{**existing_talents, **{int(r["ID"]): r for r in talent_rows}}.values()],
        [*{**existing_talenttabs, **{int(r["ID"]): r for r in talenttab_rows}}.values()],
    ) + lint.check_talent_tab_refs(
        [*{**stock_talents, **{int(r["ID"]): r for r in client_talent_rows}}.values()],
        [*{**stock_talenttabs, **{int(r["ID"]): r for r in client_talenttab_rows}}.values()],
    )
    if tab_ref_errors:
        for error in dict.fromkeys(tab_ref_errors):
            print(f"ERROR: {error}")
        return 1

    # -- pending SQL: reserved range + explicit edited IDs, per table --
    # Stale overlay deletes join the explicit-ID DELETE with no INSERT row behind them.
    blocks = [
        (table, ids_cfg[ids_key], rows, resolved.edited_ids + stale_deletes[table.name], existing)
        for table, ids_key, rows, resolved, existing in (
            (dbcfmt.SPELL, "spell", spell_rows, spell_resolved, existing_spells),
            (dbcfmt.TALENT, "talent", talent_rows, talent_resolved, existing_talents),
            (dbcfmt.TALENTTAB, "talenttab", talenttab_rows, talenttab_resolved, existing_talenttabs),
            (
                dbcfmt.SKILLLINEABILITY, "skilllineability", skilllineability_rows, skilllineability_resolved,
                existing_skilllineabilities,
            ),
            (dbcfmt.ITEM, "item", item_rows, item_resolved, existing_items),
        )
    ]
    for name, table in SECONDARY_TABLES.items():
        # reserved_rows (reused ∪ minted), not .minted alone - see ReuseContext.reserved_rows's
        # own docstring for the "wiped a range it wasn't fully reinserting" bug this avoids.
        blocks.append(
            (table, ids_cfg[name], reuse.reserved_rows.get(name, []), [], existing_secondary_by_id[name])
        )

    # What db-import leaves once every pending rev is applied, per table: a block equal to that is no change.
    existing_by_name = {block[0].name: block[4] for block in blocks}
    scope_blocks = None
    if scopes is not None:
        own = _scope_ownership(
            scopes, scope_names, ids_cfg, dsl_classes, spell_entries, talents, item_expansion, item_spell_expansion,
            item_limit_expansion, dungeon_expansion,
        )
        scope_blocks = scope_lib.scoped_dbc_blocks(
            blocks, own, lambda table, _watch: state.load_applied_rows(table, existing_by_name[table.name]),
            {table.name: name for name, table in SECONDARY_TABLES.items()},
        )
        blocks = scope_blocks.blocks
        for note in scope_blocks.notes:
            print(f"note: scope: {note}")
    else:
        watch_by_name = {block[0].name: _block_ids(block[1], block[3]) for block in blocks}
        depends_on: dict[str, list[Path]] = {}
        blocks, n_skipped_unchanged_tables = _drop_unchanged_blocks(
            blocks, force=stale_force, dependencies=depends_on,
            applied=lambda table: state.load_applied_rows(
                table, existing_by_name[table.name], watch_by_name[table.name],
            ),
        )
        if n_skipped_unchanged_tables:
            print(
                f"note: {n_skipped_unchanged_tables} table(s) reserved-block content is unchanged (already live, "
                f"or already in a pending rev) - not re-emitted"
            )
        for line in _pending_dependency_notes(depends_on):
            print(line)

    header = (
        "-- Generated by apps/dbc-tools/generate.py — DO NOT hand-edit.\n"
        "-- Source of truth: apps/dbc-tools/source/{spells,talents}/*.\n"
        "-- Regenerate with: python3 apps/dbc-tools/generate.py"
    )
    if scope_names:
        header = (
            f"-- Generated by apps/dbc-tools/generate.py --scope {','.join(scope_names)} — DO NOT hand-edit.\n"
            f"-- Only the rows these scopes own (source/scopes.yaml); every other row is left as it is.\n"
            f"-- Regenerate with: python3 apps/dbc-tools/generate.py --scope {','.join(scope_names)}"
        )
    trainer_spell_block = sql_out.render_generic_table_block(
        "trainer_spell", TRAINER_SPELL_COLUMNS, ("TrainerId", "SpellId"), trainer_spell_rows,
    )
    spell_data_block = sql_out.render_generic_table_block(
        dbcfmt.CREATURESPELLDATA.sql_table, dbcfmt.CREATURESPELLDATA.columns, ("ID",),
        spell_data_overrides.to_emit,
    )
    extra_blocks = [
        *prune_blocks, *removal_blocks, trainer_spell_block, *spell_table_blocks,
        *creature_blocks, *dungeon_expansion.spawn_blocks, *dungeon_expansion.smart_blocks,
        *dungeon_expansion.retire_blocks, *item_blocks, *(item_rendered.blocks if item_rendered else ()),
        *set_blocks, spell_data_block,
    ]
    skip_files: set[Path] = set()  # whole-file outputs a scoped run leaves alone
    if scopes is not None:
        extra_blocks, scope_errors, skip_files = _scope_sql(
            own, scope_blocks, extra_blocks, dungeon_expansion, item_expansion, item_spell_expansion,
            item_limit_expansion, item_emission, set_expansion,
        )
        extra_blocks = [*scope_blocks.insert_blocks, *extra_blocks]
        if scope_errors:
            for error in scope_errors:
                print(f"ERROR: scope: {error}")
            print(f"ERROR: scope: {drop_guard.NOT_WRITTEN}")
            return 1

    rev = int(time.time() * 1_000_000_000)
    out_path = PENDING_SQL_DIR / f"rev_{rev}.sql"
    sql_text = sql_out.render_pending_sql(blocks, header, extra_blocks=extra_blocks)

    # -- client patch: needs a complete file (base + new), so any table with
    # new/changed rows but no extracted base file gets skipped, not
    # half-written. Uses the *_client_rows sets (diffed against pure vanilla)
    # so already-promoted content keeps getting baked into every patch build,
    # not just the first one after it was promoted — see state.py. Built before anything is written, so the drop
    # guard can see it; its messages print where they always did, after the SQL.
    new_rows_by_table = {
        dbcfmt.SPELL: {r["ID"]: r for r in client_spell_rows},
        dbcfmt.TALENT: {r["ID"]: r for r in client_talent_rows},
        dbcfmt.TALENTTAB: {r["ID"]: r for r in client_talenttab_rows},
        dbcfmt.SKILLLINEABILITY: {r["ID"]: r for r in client_skilllineability_rows},
        dbcfmt.ITEM: {r["ID"]: r for r in client_item_rows},
        dbcfmt.SPELLDESCRIPTIONVARIABLES: _tooltip_var_rows(dsl_classes["tooltip_vars"]),
        dbcfmt.SPELLCATEGORY: _spell_category_rows(dsl_classes["spell_categories"]),
        dbcfmt.SPELLRUNECOST: _spell_rune_cost_rows(dsl_classes["spell_rune_costs"]),
        dbcfmt.MAPDIFFICULTY: dungeon_checks.map_difficulty_client_rows(dsl_classes["map_difficulties"]),
        dbcfmt.DUNGEONENCOUNTER: dungeon_heroic.client_encounter_rows(dsl_classes["dungeon_encounters"]),
        dbcfmt.LFGDUNGEONS: lfg_finder.client_dungeon_rows(dsl_classes["lfg_dungeons"]),
        dbcfmt.LFGDUNGEONGROUP: lfg_finder.client_group_rows(dsl_classes["lfg_groups"]),
        dbcfmt.ITEMLIMITCATEGORY: item_limits.client_rows(dsl_classes["item_limit_categories"]),
        dbcfmt.SKILLLINE: _skill_line_rows(dsl_classes["skill_lines"]),
        dbcfmt.CHARTITLES: char_titles.client_rows(dsl_classes["char_titles"]),
        **class_tables.client_rows(dsl_classes),  # Classless Hero HC1: ChrClasses, CharBaseInfo, SkillRaceClassInfo ...
        # Crafting rework C1: enchant(), suffix(), gem(), enchant_condition() and their overrides.
        **{table: enchant_tables.client_rows(table, dsl_classes[key]) for table, key in enchant_tables.TABLES},
        **(set_expansion.client_rows() if set_expansion is not None else {}),
    }
    for name, table in SECONDARY_TABLES.items():
        # Same reserved_rows switch as the SQL block above - the client patch must carry every
        # reused row too, not just this run's fresh mints, or it silently regresses previously-
        # shipped custom cast times/durations/ranges/radii out of the patch.
        rows_needed = reuse.reserved_rows.get(name, [])
        if rows_needed:
            new_rows_by_table[table] = {r["ID"]: r for r in rows_needed}

    dbc_files: dict[str, bytes] = {}
    dbc_tables: dict[str, dbcfmt.DbcTable] = {}
    stock_by_file: dict[str, list[dict]] = {}
    patch_messages: list[str] = []
    for table, new_rows in new_rows_by_table.items():
        if not new_rows:
            continue
        dbc_path = BASE_DBC_DIR / table.dbc_filename
        if not dbc_path.is_file():
            patch_messages.append(
                f"patch: SKIPPING {table.dbc_filename} — no base client DBC at "
                f"{dbc_path.relative_to(REPO_ROOT)}; server SQL overlay is still "
                f"complete, but a client patch needs the full stock file as a base "
                f"layer (see docs/archive/dbc-build-pipeline.md)."
            )
            continue
        base_rows = state.read_dbc_cached(dbc_path, table)  # read-only: shared with the stock-row loaders
        merged = dbcfile.merge_client_rows(table, base_rows, new_rows)
        # Talent.dbc's and TalentTab.dbc's physical row order is load-bearing to the client - see
        # dbcfile.pack_client_dbc.
        dbc_files[table.dbc_filename] = dbcfile.pack_client_dbc(table, merged, base_rows)
        dbc_tables[table.dbc_filename] = table
        stock_by_file[table.dbc_filename] = base_rows

    scoped_client = None
    if scopes is not None:
        for line in patch_repack.describe(patch_base):
            print(line)
        try:
            base_members = patch_repack.read_members(patch_base)
        except (patch_repack.RepackError, RuntimeError, OSError) as error:
            print(f"ERROR: --scope: could not read {patch_base}: {error}")
            return 1
        scoped_client = scope_lib.scoped_client_files(
            base_members, dbc_files, dbc_tables, own, stock_by_file,
            {table.name: name for name, table in SECONDARY_TABLES.items()}, ids_cfg,
        )
        for note in scoped_client.notes:
            print(f"note: scope: patch: {note}")
        if scoped_client.errors:
            for error in scoped_client.errors:
                print(f"ERROR: scope: patch: {error}")
            print(f"ERROR: scope: {drop_guard.NOT_WRITTEN}")
            return 1

    # Drop guard (dbc-tools-scoped-generate plan section 2): nothing is written when this run would delete live or
    # deployed custom rows this checkout never wrote.
    guard = drop_guard.check(
        sql_text=sql_text,
        shipped=scoped_client.loose if scoped_client is not None else dbc_files,
        replaces_archive=scoped_client is None,
        deployed_archive=patch_base if scopes is not None else _guard_archive(deployed_patch),
        tables=None, ids_cfg=ids_cfg, pending_dir=PENDING_SQL_DIR,
        allow="--allow-drop" in sys.argv, live_command=drop_guard.mysql_command(),
        include_item=scopes is not None,
    )
    for line in guard.lines:
        print(line)
    if guard.refused:
        return 1

    wrote_sql = sql_out.write_pending_sql(out_path, sql_text)
    print(f"SQL: wrote {out_path.relative_to(REPO_ROOT)}" if wrote_sql else "SQL: nothing to emit")
    if scopes is None:
        if gt_note := gt_class_rows.write_client_rows(dsl_classes, GT_CLASS_ROWS_PATH):
            print(f"note: {gt_note}")
        if GT_CLASS_ROWS_PATH.is_file():  # every run: patch-Y is built by hand, a missed note would never come back
            print(f"note: {GT_CLASS_ROWS_PATH.relative_to(REPO_ROOT)} holds class game table rows - deploy them with "
                  f"patch_gt_tables.py (patch-Y); it reads the file by default")
        elif gt_note:
            print("note: rerun patch_gt_tables.py so patch-Y drops the class rows")
    # Dungeon difficulties E2 (WP-G): the heroic creature ids this run minted, appended to the committed lock file so
    # they never move (lib/heroic_templates.py). Written after the SQL that uses them.
    if dungeon_expansion.lock_appended:
        heroic_templates.LOCK_PATH.write_text(dungeon_expansion.lock_text)
        print(
            f"note: appended {len(dungeon_expansion.lock_appended)} heroic creature id(s) to "
            f"{heroic_templates.LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
        )
    # Item variants IV1: the (key, tier) -> item_template entry lines this run added (lib/item_ids.py), after the SQL.
    if item_expansion.lock_appended:
        item_ids.LOCK_PATH.parent.mkdir(parents=True, exist_ok=True)
        item_ids.LOCK_PATH.write_text(item_expansion.lock_text, encoding="utf-8")
        print(
            f"note: minted {len(item_expansion.minted)} item id(s) "
            f"({len(item_expansion.assignment.bases)} stock base line(s)) into "
            f"{item_ids.LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
        )
    # Item variants R-W1 S2: the weapon role cells this run resolved for the first time, frozen for every later run.
    if item_expansion.cells_lock_appended:
        item_variants.CELLS_LOCK_PATH.write_text(item_expansion.cells_lock_text, encoding="utf-8")
        print(
            f"note: froze {len(item_expansion.cells_lock_appended)} weapon role cell(s) into "
            f"{item_variants.CELLS_LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
        )
    # Item variants IV10: the item effect spell copy ids this run minted (lib/item_spell_copies.py) and the C++ lookup
    # header the scripts use, after the SQL.
    if item_spell_expansion is not None and not item_spell_expansion.errors:
        if item_spell_expansion.lock_appended:
            item_spell_copies.LOCK_PATH.write_text(item_spell_expansion.lock_text, encoding="utf-8")
            print(
                f"note: minted {len(item_spell_expansion.lock_appended)} item spell copy id(s) into "
                f"{item_spell_copies.LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
            )
        if item_spell_copies.HEADER_PATH not in skip_files and \
                item_spell_copies.write_header(item_spell_expansion.header_text):
            print(f"note: wrote {item_spell_copies.HEADER_PATH.relative_to(REPO_ROOT)} - commit it with the SQL")
    # Item variants IV10 follow-up 1: the item limit category ids this run minted (lib/item_limits.py), after the SQL.
    if item_limit_expansion is not None and not item_limit_expansion.errors and item_limit_expansion.lock_appended:
        item_limits.LOCK_PATH.write_text(item_limit_expansion.lock_text, encoding="utf-8")
        print(
            f"note: minted {len(item_limit_expansion.lock_appended)} item limit categor(ies) into "
            f"{item_limits.LOCK_PATH.relative_to(REPO_ROOT)} - commit it with the SQL"
        )
    # Item variants IV4: the client tier label table, rewritten only when it changed.
    if item_emission is not None and item_labels.OUT_PATH not in skip_files and \
            (label_note := item_labels.sync(item_emission.labels)):
        print(f"note: items: {label_note}")
    # Set tooltip fix: the client set member table (every tier of every set piece), rewritten only when it changed.
    if set_expansion is not None and set_expansion.members and item_set_members.OUT_PATH not in skip_files:
        if member_note := item_set_members.sync(set_expansion.members):
            print(f"note: items: {member_note}")
    progress("SQL emission done")

    for line in patch_messages:
        print(line)
    if scoped_client is not None:
        _install_scoped_patch(patch_base, scoped_client)
        _print_replay_skips()
        progress(f"done (cache: {_cache_summary(corpus)})")
        return 0

    # Flag client tables that need an in-game look, and tables that appeared in or dropped out of
    # the patch since the last build (lint.check_client_patch).
    previous_patch = mpq_writer.list_mpq(patch_out.MPQ_PATH) if patch_out.MPQ_PATH.is_file() else None
    shipping = {
        table.name: rows for table, rows in new_rows_by_table.items() if table.dbc_filename in dbc_files
    }
    patch_notes: list[str] = []
    for warning in lint.check_client_patch(shipping, {"TalentTab": stock_talenttabs}, previous_patch, patch_notes):
        print(f"WARNING: patch: {warning}")
    for note in patch_notes:
        print(f"note: patch: {note}")
    if dbc_files:
        report = patch_out.write_patch(dbc_files)
        print(f"patch: loose files -> {patch_out.LOOSE_DIR}")
        print(f"patch: mpq -> {report['mpq']}")
        if report["env_dbc"]:
            print(f"patch: also copied into {patch_out.ENV_DBC_DIR}")
        if report["deploy_mpq"]:
            print(f"patch: deployed -> {report['deploy_mpq']} (patch-service's manifest-gen "
                  f"picks this up on its next timer tick; run apps/patch-service/manifest_gen.py "
                  f"by hand for an immediate manifest.txt refresh)")
    else:
        print("patch: nothing to write (no base DBCs available yet)")
    _print_replay_skips()
    progress(f"done (cache: {_cache_summary(corpus)})")

    return 0


def _scope_ownership(scopes, scope_names, ids_cfg, dsl_classes, spell_entries, talents, item_expansion,
                     item_spell_expansion, item_limit_expansion, dungeon_expansion) -> scope_lib.Ownership:
    """lib/scope.py's ownership of every declared and derived id, for a `--scope` run."""
    heroic_lock = None
    lock_text = dungeon_expansion.lock_text if dungeon_expansion is not None and dungeon_expansion.lock_text else None
    if lock_text is None and heroic_templates.LOCK_PATH.is_file():
        lock_text = heroic_templates.LOCK_PATH.read_text()
    if lock_text:
        try:
            heroic_lock = heroic_templates.parse_lock(lock_text)
        except heroic_templates.LockError:
            heroic_lock = None
    try:
        gcd_ids = gcd_haste.load_policy().aura_ids
    except (gcd_haste.GcdHasteError, OSError):
        gcd_ids = {}
    return scope_lib.build_ownership(
        scopes, ids_cfg, scope_names, dsl_classes=dsl_classes, spell_entries=spell_entries, talents=talents,
        table_specs=(*spell_tables.SPELL_TABLES, *spell_tables.CREATURE_TABLES, *spell_tables.ITEM_TABLES,
                     *item_sets.SET_TABLES),
        item_expansion=item_expansion, item_spell_expansion=item_spell_expansion,
        item_limit_expansion=item_limit_expansion, heroic_lock=heroic_lock, gcd_aura_ids=gcd_ids,
        map_spawns=dungeon_expansion.map_spawns if dungeon_expansion is not None else None,
    )


def _scope_sql(own, scope_blocks, extra_blocks, dungeon_expansion, item_expansion, item_spell_expansion,
               item_limit_expansion, item_emission, set_expansion) -> tuple[list[str], list[str], set[Path]]:
    """A `--scope` run's keyed blocks narrowed to the scope's rows, plus every reason it must stop: an unsplittable
    statement, an ownership conflict, a reference to another owner's row that is not live yet, and a whole-file
    output (a lock file, ItemSpellCopies.h, the client Lua tables) that changes outside the scope. Prints what it
    left out."""
    report = scope_lib.FilterReport()
    scoped = [scope_lib.filter_sql(block, own, report) for block in extra_blocks if block]
    scoped = [block for block in scoped if block]
    errors = list(scope_blocks.errors) + list(report.errors)
    full_changed = scope_lib.inserted_ids("\n".join(b for b in extra_blocks if b))
    errors += scope_lib.reference_errors(
        scope_blocks.spell_rows, own, scope_blocks.changed, "\n".join(scoped), full_changed,
    )
    errors += scope_lib.item_spell_errors("\n".join(scoped), scope_blocks.known_spells)
    left_out = scope_blocks.left_out + report.left_out
    if left_out:
        by_owner: dict[str, int] = {}
        for (table, label), n in left_out.items():
            by_owner[label] = by_owner.get(label, 0) + n
        tables = sorted({table for table, _label in left_out})
        print(
            f"note: scope: left out {sum(left_out.values())} changed row(s) of other owners "
            f"({', '.join(f'{label}: {n}' for label, n in sorted(by_owner.items()))}) in {', '.join(tables)}; a "
            f"full run (or their own --scope) ships them"
        )
    if report.kept:
        print(f"note: scope: keyed rows kept: {', '.join(f'{t} {n}' for t, n in sorted(report.kept.items()))}")

    locks = [
        ("heroic_ids.lock", dungeon_expansion.lock_appended if dungeon_expansion else [], "creature", 1),
        ("item_ids.lock", item_expansion.lock_appended, "item", 0),
        ("item_spell_ids.lock", item_spell_expansion.lock_appended if item_spell_expansion else [], "spell", 0),
        ("item_limit_ids.lock", item_limit_expansion.lock_appended if item_limit_expansion else [],
         "item_limit_category", 0),
    ]
    for name, lines, space, column in locks:
        foreign = [
            line for line in lines
            if line.split() and not own.mine(own.owners(space, line.split()[column]))
        ]
        if foreign:
            errors.append(
                f"{name}: {len(foreign)} new line(s) belong to other owners ({foreign[0]!r} ...); the lock is one file "
                f"for every scope: run their scope first, or a full run"
            )
    files = []
    if item_spell_expansion is not None and not item_spell_expansion.errors:
        path = item_spell_copies.HEADER_PATH
        files.append((path, item_spell_expansion.header_text, "copies"))
    if item_emission is not None:
        text, _errors = item_labels.prepare(item_emission.labels)
        if text is not None:
            files.append((item_labels.OUT_PATH, text, "labels"))
    if set_expansion is not None and set_expansion.members:
        text, _errors = item_set_members.prepare(set_expansion.members)
        if text is not None:
            files.append((item_set_members.OUT_PATH, text, "sets"))
    skip_files: set[Path] = set()
    for path, text, kind in files:
        if not path.is_file():
            # Nothing to compare the scope's part with (e.g. client/ is not in this checkout): a full run creates it.
            print(f"note: scope: {path.name} does not exist here; not written (a full run creates it)")
            skip_files.add(path)
            continue
        old = path.read_text(encoding="utf-8")
        for problem in scope_lib.foreign_file_changes(old, text, kind, own):
            errors.append(f"{path.name}: {problem}; it is one file for every scope: run a full generate.py")
    return scoped, list(dict.fromkeys(errors)), skip_files


def _install_scoped_patch(patch_base: Path, scoped_client) -> None:
    """Repacks `patch_base` with a scoped run's members and installs it where a full run's patch goes."""
    if not scoped_client.replacements:
        print("patch: the base archive already holds this scope's rows, nothing to repack")
        return
    with tempfile.TemporaryDirectory(prefix="dbc-scope-") as tmp:
        repacked = Path(tmp) / "patch-Z.mpq"
        changed = patch_repack.repack(patch_base, scoped_client.replacements, repacked)
        if not changed:
            print("patch: the base archive already holds this scope's rows, nothing to repack")
            return
        report = patch_repack.install(repacked, scoped_client.loose)
    print(f"patch: repacked {patch_base} replacing only this scope's rows in {', '.join(changed)}")
    print(f"patch: loose files -> {patch_out.LOOSE_DIR}")
    print(f"patch: mpq -> {report['mpq']}")
    if report["env_dbc"]:
        print(f"patch: also copied into {patch_out.ENV_DBC_DIR}")
    if report["deploy_mpq"]:
        print(f"patch: deployed -> {report['deploy_mpq']} (patch-service's manifest-gen picks this up on its next "
              f"timer tick; run apps/patch-service/manifest_gen.py by hand for an immediate manifest.txt refresh)")

if __name__ == "__main__":
    raise SystemExit(main())
