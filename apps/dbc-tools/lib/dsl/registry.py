"""
Module-import collection for `source/classes/*.py` DSL files - Phase 1 of
`.agents/plans/spell-source-dsl/spell-source-dsl.PLAN.md`.

A class file just calls `spell(...)`/`talent(...)`/`tab(...)`/
`skill_line_ability(...)` at module scope - each one both builds the
dataclass (`model.py`) *and* registers its `to_entry()` dict into whichever
`Registry` is currently being loaded, so there's no separate `SPELLS = [...]`
list a file has to remember to append to. That's deliberate: "declared a
spell but forgot to also add it to a second, separate list" is the exact
bug shape this whole effort exists to prevent (see the plan's "Problem this
solves" - the SkillLineAbility bugs are that shape one table over).

Example `source/classes/mage.py` (once one exists - none do yet, this is
infrastructure only) - see `source/classes/README.md` for a fuller one that
also shows `granted_by_talent()`, Phase 2's bundling helper:

    from lib.dsl import School, Effect, EffectType
    from lib.dsl.registry import spell

    frostbolt = spell(
        id=116, name="Frostbolt", school=School.FROST, cast_time_ms=2000,
        effects=[Effect(type=EffectType.SCHOOL_DAMAGE, base_points=17)],
    )
"""

from __future__ import annotations

import importlib.util
import itertools
import re
import sys
from dataclasses import dataclass, field
from enum import IntEnum
from pathlib import Path

from .. import potency as _potency
from . import model, tooltip
from .constants import AcquireMethod  # noqa: F401 - re-exported for class files (skill_line_ability(acquire_method=...))
from .constants import SkillCategory  # noqa: F401 - re-exported for source files (override_skill_line(CategoryID=...))
from .constants import EnchantType, GemColor, GemCompare, ItemMod  # noqa: F401 - re-exported for enchants.py's callers
from .tooltip import has_aura, knows, product, talent_mult  # noqa: F401 - re-exported for class files

# Unique-ifies the synthetic package name `load_class_package` registers in
# `sys.modules` per call, so two loads of the same class directory in one
# process (repeated CLI invocations within a test run, `verify_dsl_migration.py`
# comparing before/after, ...) never collide with a stale cached entry.
_package_load_counter = itertools.count()


# Provenance for `generate.py --scope` (lib/scope.py): the source file whose module-level code declared each entry, as
# an absolute path, recorded only while a caller asked for it (`record_provenance()`): kept beside the entries, never in
# them, so an entry stays the plain dict every consumer and test compares. `{id(entry): (entry, path)}`; the entry is
# held so its id cannot be reused while the map lives.
_provenance: dict[int, tuple[dict, str]] | None = None
_DSL_DIR = str(Path(__file__).resolve().parent)


def record_provenance() -> None:
    """Start (or restart, empty) recording which file declared each entry the registry lists receive."""
    global _provenance
    _provenance = {}


def stop_provenance() -> None:
    global _provenance
    _provenance = None


def declared_in(entry) -> str | None:
    """The file that declared `entry` (an absolute path), or None (not recorded, or a row derived after loading)."""
    record = _provenance.get(id(entry)) if _provenance is not None else None
    return record[1] if record is not None and record[0] is entry else None


def set_declared_in(entry: dict, path: str) -> None:
    """Records `entry` as declared by `path` (tests, and callers that build entries outside a source file)."""
    if _provenance is not None:
        _provenance[id(entry)] = (entry, str(path))


def _declaring_file() -> str | None:
    """The file of the innermost module-level frame outside this package: the source file being executed when a
    declaration helper registers an entry. A helper function of another source file (source/items/ladders.py, a
    class's `_common.py`) runs in a function frame, so the file whose top-level code called it is the one named; a
    sibling a relative import pulls in mid-file runs in its own module frame and is named itself."""
    frame = sys._getframe(2)
    while frame is not None:
        code = frame.f_code
        if code.co_name == "<module>" and not code.co_filename.startswith(_DSL_DIR):
            return code.co_filename
        frame = frame.f_back
    return None


def _tag_declared(item) -> None:
    if _provenance is not None and isinstance(item, dict) and id(item) not in _provenance:
        path = _declaring_file()
        if path is not None:
            _provenance[id(item)] = (item, path)


class _DeclaredList(list):
    """A `Registry` list that records the declaring file of each dict appended to it (`record_provenance()`; a no-op
    otherwise). Only the registration paths are wrapped (append / extend / insert / +=); the rest is a plain list's."""

    def append(self, item) -> None:
        _tag_declared(item)
        super().append(item)

    def extend(self, items) -> None:
        items = list(items)
        for item in items:
            _tag_declared(item)
        super().extend(items)

    def insert(self, index, item) -> None:
        _tag_declared(item)
        super().insert(index, item)

    def __iadd__(self, items):
        self.extend(items)
        return self


class DuplicateIdError(ValueError):
    """Same shape/name as `lib.source.DuplicateIdError` - kept as a
    separate class (not imported from there) so this package has no
    dependency on `lib.source`; `generate.py` catches both alike."""


class MissingSkillLineAbilityError(ValueError):
    """Raised by `granted_by_talent()` when a talent grants a brand-new
    custom spell ID that looks player-castable (see `looks_player_castable`)
    but the declaration never said whether it needs a `SkillLineAbility`
    row. This is Phase 2's actual point - see
    `docs/bugs-and-fixes.md`'s "New custom spell IDs granted by a talent
    show up in the Spellbook's General tab instead of the class's own tab"
    entry, which is exactly the live bug an unnoticed gap here caused,
    twice, before this check existed. Fix by passing `player_castable=True`
    (needs the row - also pass a matching `skill_line_ability_ids` entry) or
    `player_castable=False` (this rank is only ever granted as a hidden
    triggered effect, e.g. Icicles) explicitly - see `granted_by_talent`'s
    docstring."""


class DeadTrainerError(ValueError):
    """Raised by `trained_by()` when the `TrainerId` it's given doesn't
    resolve to a real, placed, correctly-flagged NPC - see
    `lib.trainer_state.TrainerIndex.trainer_problems`. This is Phase 3's
    actual point - see `docs/bugs-and-fixes.md`'s "The Death Knight class
    trainer (TrainerId 13) never taught anything, anywhere" and "Trainer
    content fixes landing on the wrong TrainerId" entries, both this exact
    failure mode: a `trainer_spell` row authored against a `TrainerId`
    nothing in the world actually serves."""


@dataclass
class Registry:
    """Everything one `source/classes/*.py` file declared, already in the
    dict shape `lib/source.py`'s CSV/YAML loaders produce - see
    `model.py`'s `to_entry()` docstrings for why that's exactly enough for
    `lib/build.py` to need no changes. `trainer_spells` is the one exception
    - `trainer_spell` has no DBC/CSV/YAML counterpart at all (see
    `trained_by`'s docstring), so its entries are shaped to match that
    table's own columns directly, with a synthetic string `id`
    (`"<TrainerId>:<SpellId>"`) added purely so the generic duplicate-ID
    merge logic below (which is keyed on `entry["id"]`) works for it exactly
    the same way as everything else, with no special-casing."""

    spells: list[dict] = field(default_factory=list)
    talents: list[dict] = field(default_factory=list)
    tabs: list[dict] = field(default_factory=list)
    skill_line_abilities: list[dict] = field(default_factory=list)
    trainer_spells: list[dict] = field(default_factory=list)
    # Three more plain world-DB tables with no DBC counterpart, same shape/
    # rationale as `trainer_spells` - see `scripted_by`/`bonus_coefficients`/
    # `procs_on` below and `lib/spell_tables.py` for how they're emitted.
    spell_script_names: list[dict] = field(default_factory=list)
    spell_bonus_data: list[dict] = field(default_factory=list)
    spell_procs: list[dict] = field(default_factory=list)
    # WP-T (.agents/plans/druid-rework/druid-rework.WP-T-HANDOFF.md, PLAN B11/§5.0): five more
    # declared tables, same "diff against live, DELETE-then-INSERT the rest" emission as the three
    # above (lib/spell_tables.py's SPELL_TABLES) - see linked_spell()/spell_group()/
    # spell_group_rule()/custom_attr()/shapeshift_form() below.
    linked_spells: list[dict] = field(default_factory=list)
    spell_groups: list[dict] = field(default_factory=list)
    spell_group_rules: list[dict] = field(default_factory=list)
    custom_attrs: list[dict] = field(default_factory=list)
    shapeshift_forms: list[dict] = field(default_factory=list)
    # Declared *removals* - key-exact DELETEs for a row this tool never emitted (stock Blizzard
    # data, or an older hand-written migration) that the normal "no longer declared" prune pass
    # can't reach (it only ever removes what a past `generate.py` run itself emitted - see
    # `lib/spell_tables.py`'s "Relationship to the prune pass" note on `unbind_script`/
    # `unlink_spell`/`leave_spell_group`/`untrain` below). Each entry holds just the target row's
    # key columns - there is no "content" to declare for a removal.
    script_removals: list[dict] = field(default_factory=list)
    linked_spell_removals: list[dict] = field(default_factory=list)
    spell_group_removals: list[dict] = field(default_factory=list)
    trainer_removals: list[dict] = field(default_factory=list)
    spell_required_removals: list[dict] = field(default_factory=list)
    spell_rank_removals: list[dict] = field(default_factory=list)
    # Potency system (docs/potency-system.md, PLAN P4): the counterpart to spell_bonus_data above -
    # see unbind_bonus_coefficients() below.
    bonus_removals: list[dict] = field(default_factory=list)
    # Paladin T1 (.agents/plans/paladin-rework/paladin-rework.T1-HANDOFF.md): spell_category()'s
    # spellcategory_dbc rows (a declared table, server-only) and remove_spell_proc()'s removals.
    spell_categories: list[dict] = field(default_factory=list)
    proc_removals: list[dict] = field(default_factory=list)
    # T1 (.agents/plans/warlock-rework/warlock-rework.T1-HANDOFF.md): two world-DB tables outside
    # the spell system entirely - creature_template/creature_template_model, for a rework's own
    # NPCs (e.g. a talent's summoned add). Unlike every table above, creature_template is on the
    # SQL linter's do-not-delete list (apps/codestyle/codestyle-sql.py's `not_delete`), so it's
    # never diffed as DELETE-then-INSERT the way the others are - see creature_template()'s
    # docstring and lib/spell_tables.py's CREATURE_TABLES for the upsert-only emission this implies.
    creature_templates: list[dict] = field(default_factory=list)
    # creature_template_columns()'s column-limited edits of an *existing* (stock) creature_template row - see its
    # docstring and lib/spell_tables.py's render_creature_blocks. Kept apart from creature_templates so the
    # full-row consumers (the model lints, header_gen) never see a stock creature's row.
    creature_template_edits: list[dict] = field(default_factory=list)
    creature_template_models: list[dict] = field(default_factory=list)
    # Shaman T1: creature_spell()'s creature_template_spell rows (a plain SPELL_TABLES entry: DELETE-then-INSERT
    # on the (CreatureID, Index) key, pruned when a declaration is dropped) and remove_creature_spell()'s removals.
    creature_template_spells: list[dict] = field(default_factory=list)
    creature_spell_removals: list[dict] = field(default_factory=list)
    # Death Knight T1 (.agents/plans/death-knight-rework/death-knight-rework.T1-HANDOFF.md): spell_rune_cost()'s
    # spellrunecost_dbc rows (server overlay + client SpellRuneCost.dbc), spell_threat() / remove_spell_threat(),
    # creation_action() / creation_cast() / creation_skill() and their removals (the playercreateinfo_* tables a new
    # character starts from), and chr_class()'s chrclasses_dbc full-row override. All plain SPELL_TABLES entries
    # (DELETE-then-INSERT, diffed against live, pruned when a declaration is dropped); the removals are
    # REMOVAL_TABLES entries.
    spell_rune_costs: list[dict] = field(default_factory=list)
    spell_threats: list[dict] = field(default_factory=list)
    spell_threat_removals: list[dict] = field(default_factory=list)
    creation_actions: list[dict] = field(default_factory=list)
    creation_action_removals: list[dict] = field(default_factory=list)
    creation_casts: list[dict] = field(default_factory=list)
    creation_cast_removals: list[dict] = field(default_factory=list)
    creation_skills: list[dict] = field(default_factory=list)
    creation_skill_removals: list[dict] = field(default_factory=list)
    chr_classes: list[dict] = field(default_factory=list)
    # Hunter T1 (.agents/plans/hunter-rework/hunter-rework.T1-HANDOFF.md): retire_talent()'s bookkeeping
    # (one {"id": talent_id} per retirement, so retiring a talent twice is a DuplicateIdError and
    # check_retired_talent_tab() knows whether the holding tab is needed) and item_template()'s rows -
    # an existing stock item's columns, upsert-only and never pruned like creature_templates.
    retired_talents: list[dict] = field(default_factory=list)
    pet_spell_retirements: list[dict] = field(default_factory=list)
    item_templates: list[dict] = field(default_factory=list)
    # Potency system (docs/potency-system.md, PLAN P2): auto-emitted by spell() whenever a
    # declared Spell had any effect with sp_potency/ap_potency - see model.Spell._resolve_potency
    # and spell_bonus_data's own entry just above (potency reuses that exact table/mechanism for
    # its half of D1; this is the new spell_potency_correction table P1 added).
    potency_corrections: list[dict] = field(default_factory=list)
    # P2b (D8 tier 3 - docs/potency-system.md's "Script numbers"): const(name, value, doc) entries
    # for hidden script numbers that belong in the generated per-class C++ header, not a potency
    # effect's base points (tier 2) or a plain potency effect (tier 1). See const() below and
    # lib/header_gen.py, which turns these (plus spell/creature ids - see spell_var_names/
    # creature_var_names) into the header text.
    consts: list[dict] = field(default_factory=list)
    # P9 (potency-system.PLAN.md): SpellDescriptionVariables.dbc rows, `{"id": int, "Variables": str}`,
    # filled by the tooltip_vars() helper (P9.2). Client-only (no SQL), so generate.py only merges
    # them into the client patch; the DuplicateIdError merge check below stops two files minting one id.
    tooltip_vars: list[dict] = field(default_factory=list)
    # `disables` rows of sourceType 8 (DISABLE_TYPE_LFG_MAP), from lfg_exclude() - a world-DB
    # table outside the spell system, declared from source/world/ (a SPELL_TABLES entry, so diff/prune
    # like custom_attr).
    lfg_disables: list[dict] = field(default_factory=list)
    # Dungeon difficulties E1 (lib/dsl/dungeon.py, source/world/dungeons/): `dungeons` is one bookkeeping entry per
    # dungeon() call (`id` = map id, so declaring a map twice is a DuplicateIdError; never emitted itself, later
    # stages' generators read it), `map_difficulties` and `dungeon_access` the mapdifficulty_dbc (+ client
    # MapDifficulty.dbc) and dungeon_access_template rows its heroic() emits. Plain SPELL_TABLES entries.
    dungeons: list[dict] = field(default_factory=list)
    map_difficulties: list[dict] = field(default_factory=list)
    dungeon_access: list[dict] = field(default_factory=list)
    # Dungeon difficulties E2 (lib/dungeon_heroic.py): rows generate.py derives from a declared heroic after the source
    # is loaded (no DSL helper fills them): the heroic DungeonEncounter / instance_encounters rows and the heroic
    # entries' copies of the entry-keyed side tables. Plain SPELL_TABLES entries; the heroic copies of
    # creature_template_spell / creature_template_model join creature_template_spells / creature_template_models.
    dungeon_encounters: list[dict] = field(default_factory=list)
    instance_encounters: list[dict] = field(default_factory=list)
    # Scarlet Monastery build FD-SM (lib/dsl/dungeon.py): one entry per dungeon_encounter() / repoint_encounter() call
    # (`id` = DungeonEncounter id, so declaring one twice is a DuplicateIdError). Never emitted as is:
    # lib/dungeon_encounters.py builds the `dungeon_encounters` / `instance_encounters` rows from it.
    encounter_declarations: list[dict] = field(default_factory=list)
    # Dungeon finder declarations (lib/dsl/lfg.py, source/world/): `lfg_group_declarations` one entry per lfg_group()
    # (`id` = LFGDungeonGroup id), `lfg_dungeon_declarations` one per lfg_random() / lfg_heroic() (`id` = LFGDungeons
    # id). Never emitted as is: lib/lfg_dungeons.py builds the full rows from the stock files after loading into
    # `lfg_dungeons` (lfgdungeons_dbc + client LFGDungeons.dbc), `lfg_dungeon_templates` (lfg_dungeon_template) and
    # `lfg_groups` (client LFGDungeonGroup.dbc only), and points the heroic final bosses' instance_encounters rows at
    # their heroic finder entry.
    lfg_group_declarations: list[dict] = field(default_factory=list)
    lfg_dungeon_declarations: list[dict] = field(default_factory=list)
    lfg_dungeons: list[dict] = field(default_factory=list)
    lfg_dungeon_templates: list[dict] = field(default_factory=list)
    lfg_groups: list[dict] = field(default_factory=list)
    heroic_template_addons: list[dict] = field(default_factory=list)
    heroic_template_resistances: list[dict] = field(default_factory=list)
    heroic_template_movements: list[dict] = field(default_factory=list)
    heroic_onkill_reputations: list[dict] = field(default_factory=list)
    # Item variants IV1 (lib/dsl/items.py, source/items/): one {"id": key, "_decl": ItemDecl} per item() call. Never
    # emitted as is: lib/item_variants.py resolves each into its ladder's tiers and item_template entries.
    item_declarations: list[dict] = field(default_factory=list)
    # Item variants IV7 (lib/dsl/loot.py, source/items/): one {"id": ("loot", lootid, group), "_decl": LootDecl} per
    # boss_loot() / remove_loot_group() call. lib/loot_tables.py resolves the item keys and renders the rows.
    loot_declarations: list[dict] = field(default_factory=list)
    # Item variants IV10 follow-up 1 (lib/item_limits.py): itemlimitcategory_dbc rows generate.py derives from the item
    # declarations (no DSL helper fills it). A plain SPELL_TABLES entry.
    item_limit_categories: list[dict] = field(default_factory=list)
    # Crafting rework C2 (override_skill_line()): skillline_dbc full-row overrides of stock SkillLine rows, which
    # generate.py also merges into patch-Z's SkillLine.dbc. A plain SPELL_TABLES entry.
    skill_lines: list[dict] = field(default_factory=list)
    # Crafting rework C1 (lib/dsl/enchants.py): full rows of the four enchant / suffix / gem tables, declared with
    # enchant() / suffix() / gem() / enchant_condition() (a block id) or override_*() (a stock id). Plain SPELL_TABLES
    # entries; generate.py also merges each into patch-Z's DBC of the same name.
    spell_item_enchantments: list[dict] = field(default_factory=list)
    item_random_suffixes: list[dict] = field(default_factory=list)
    gem_properties: list[dict] = field(default_factory=list)
    enchant_conditions: list[dict] = field(default_factory=list)
    # Zul'Gurub DT-T (lib/dsl/chartitles.py): chartitles_dbc rows of the declared char_title() entries, which
    # generate.py also merges into patch-Z's CharTitles.dbc. A plain SPELL_TABLES entry.
    char_titles: list[dict] = field(default_factory=list)
    # Classless Hero HC1 (lib/dsl/classes.py): the class tables a new player class needs. `chr_classes` also holds
    # new_chr_class()'s rows (flagged `_client`, which generate.py merges into patch-Z's ChrClasses.dbc);
    # skill_race_class_infos and char_start_outfits are plain SPELL_TABLES entries that also ship to the client;
    # char_base_infos is client-only (no SQL table); gt_class_slots is bookkeeping (one {"id": class} per
    # gt_class_rows() call) and the nine gt_* lists are the rows of lib/gt_class_rows.py's STORES (a SPELL_TABLES
    # entry each, except the client-only gt_oct_regen_mp).
    skill_race_class_infos: list[dict] = field(default_factory=list)
    char_start_outfits: list[dict] = field(default_factory=list)
    char_base_infos: list[dict] = field(default_factory=list)
    gt_class_slots: list[dict] = field(default_factory=list)
    gt_melee_crit: list[dict] = field(default_factory=list)
    gt_melee_crit_base: list[dict] = field(default_factory=list)
    gt_spell_crit: list[dict] = field(default_factory=list)
    gt_spell_crit_base: list[dict] = field(default_factory=list)
    gt_regen_hp_per_spt: list[dict] = field(default_factory=list)
    gt_oct_regen_hp: list[dict] = field(default_factory=list)
    gt_regen_mp_per_spt: list[dict] = field(default_factory=list)
    gt_oct_regen_mp: list[dict] = field(default_factory=list)
    gt_class_rating_scalar: list[dict] = field(default_factory=list)
    # Crafting rework C4 (lib/dsl/enchants.py suffix_pool()): item_enchantment_template rows of the declared random
    # suffix pools ({"id": "entry:ench", entry, ench, chance}). A plain SPELL_TABLES entry.
    item_enchantment_pools: list[dict] = field(default_factory=list)
    # Dungeon sets (lib/dsl/sets.py, lib/item_sets.py): one {"id": ("set" | "token" | "cost" | "item_vendor", id),
    # "_decl": ...} per item_set() / set_token() / item_cost() / item_vendor() call, and the itemset_dbc,
    # itemextendedcost_dbc, npc_vendor and set_token_choice rows generate.py derives from them
    # (lib/item_sets.SET_TABLES).
    item_set_declarations: list[dict] = field(default_factory=list)
    item_set_rows: list[dict] = field(default_factory=list)
    item_extended_cost_rows: list[dict] = field(default_factory=list)
    npc_vendor_rows: list[dict] = field(default_factory=list)
    set_token_choice_rows: list[dict] = field(default_factory=list)
    # P2b: {id: python_variable_name}, found by introspecting each loaded module's own namespace
    # after it finishes executing - see _collect_var_names(). Not in MERGE_KEYS: these are dicts,
    # not lists, and merged by lib.header_gen's caller with a plain dict.update() (ids are already
    # guaranteed unique by the DuplicateIdError check every other table gets).
    spell_var_names: dict[int, str] = field(default_factory=dict)
    creature_var_names: dict[int, str] = field(default_factory=dict)
    # Bookkeeping, never emitted: every pot_text() call as (the text it returned, the spell it was called for), in call
    # order. spell() stashes the ones its own texts contain on its entry (`_pot_text_refs`), so a later pass knows
    # which spell a pot_text names even when two spells print the same expression (equal potency): item variants IV10,
    # lib/item_spell_copies.py's effect families.
    pot_text_calls: list[tuple[str, int]] = field(default_factory=list)
    pot_text_cursor: int = 0  # pot_text_calls[cursor:] are the calls made since the previous spell()

    def __post_init__(self) -> None:
        # Every declared-entry list records its entries' declaring file (`declared_in`, for generate.py --scope).
        for key in MERGE_KEYS:
            setattr(self, key, _DeclaredList(getattr(self, key)))


MERGE_KEYS = (
    "spells", "talents", "tabs", "skill_line_abilities", "trainer_spells",
    "spell_script_names", "spell_bonus_data", "spell_procs",
    "linked_spells", "spell_groups", "spell_group_rules", "custom_attrs", "shapeshift_forms",
    "script_removals", "linked_spell_removals", "spell_group_removals", "trainer_removals", "spell_required_removals", "spell_rank_removals",
    "bonus_removals", "proc_removals", "spell_categories",
    "creature_templates", "creature_template_edits", "creature_template_models", "creature_template_spells",
    "creature_spell_removals",
    "retired_talents", "pet_spell_retirements", "item_templates",
    "potency_corrections",
    "consts",
    "tooltip_vars",
    "lfg_disables",
    "spell_rune_costs", "spell_threats", "spell_threat_removals", "creation_actions", "creation_action_removals",
    "creation_casts", "creation_cast_removals", "creation_skills", "creation_skill_removals", "chr_classes",
    "dungeons", "map_difficulties", "dungeon_access",
    "dungeon_encounters", "instance_encounters", "encounter_declarations", "heroic_template_addons",
    "heroic_template_resistances", "heroic_template_movements", "heroic_onkill_reputations",
    "lfg_group_declarations", "lfg_dungeon_declarations", "lfg_dungeons", "lfg_dungeon_templates", "lfg_groups",
    "item_declarations", "loot_declarations", "item_limit_categories", "skill_lines",
    "spell_item_enchantments", "item_random_suffixes", "gem_properties", "enchant_conditions", "item_enchantment_pools",
    "char_titles",
    "skill_race_class_infos", "char_start_outfits", "char_base_infos", "gt_class_slots", "gt_melee_crit",
    "gt_melee_crit_base", "gt_spell_crit", "gt_spell_crit_base", "gt_regen_hp_per_spt", "gt_oct_regen_hp",
    "gt_regen_mp_per_spt", "gt_oct_regen_mp", "gt_class_rating_scalar",
    "item_set_declarations", "item_set_rows", "item_extended_cost_rows", "npc_vendor_rows",
    "set_token_choice_rows",
)

# The registry a class file's spell()/talent()/tab()/skill_line_ability()
# calls register into while it's being imported, and (separately) the
# reserved-ID-block config granted_by_talent() needs to tell a brand-new
# custom spell ID apart from a reused stock one (see its docstring). Plain
# module-level variables (not e.g. contextvars) are enough: load_class_file
# is the only way anything ever becomes "active", it loads one file at a
# time, synchronously, single-threaded (generate.py never imports class
# files concurrently) - there is never more than one active registry (or
# ids_cfg) at once.
_active: Registry | None = None
_active_ids_cfg: dict | None = None
_active_trainer_index = None  # lib.trainer_state.TrainerIndex | None - see trained_by()
_active_group_ids: set[int] | None = None  # existing spell_group ids, base dump + migrations - see spell_group()
_active_shapeshift_index: dict[int, dict] | None = None  # stock SpellShapeshiftForm rows by ID - see shapeshift_form()
_active_creature_rows: dict[int, dict] | None = None  # live creature_template rows by entry - see creature_template()
# creature_template's full column list/defaults, from the base dump's own CREATE TABLE (parsed by
# the caller, not here - see creature_template()'s docstring for why this module never imports
# sql_dump/trainer_state itself, the same reasoning as _active_trainer_index/_active_shapeshift_index).
_active_creature_columns: tuple[str, ...] | None = None
_active_creature_defaults: dict[str, object] | None = None
# Live rows for the helpers that edit an existing stock row (retire_talent(), item_template()), keyed
# "talent_rows" (Talent.dbc rows by ID, base client file + promoted migrations), "item_template_rows"
# (entry -> live item_template row), "item_template_columns" and "item_template_defaults" (the table's own
# CREATE TABLE, parsed by the caller). One bundle so a new live-data helper doesn't add a fourth load_* kwarg.
_active_live_data: dict | None = None


def _require_active() -> Registry:
    if _active is None:
        raise RuntimeError(
            "spell()/talent()/tab()/skill_line_ability()/granted_by_talent() only register "
            "anything while a source/classes/*.py file is being loaded via "
            "registry.load_class_file()/load_classes_dir() - importing this module some other "
            "way (e.g. a bare `import` for its constants) registers nothing."
        )
    return _active


def spell(**kwargs) -> model.Spell:
    """Builds a `model.Spell` and registers it. Returns the `Spell` object
    itself (not the entry dict) so a talent declaration can reference its
    `.id` (`ranks=[frostbolt.id]`)."""
    s = model.Spell(**kwargs)
    entry = s.to_entry()
    # Bookkeeping only (never a column, like `_source_class`): the declaration itself, so a later pass can build a
    # changed copy of it (item variants IV10, lib/item_spell_copies.py: the per-tier copies of an item's effect spells).
    entry["_spell"] = s
    registry = _require_active()
    pot_text_refs = _pot_text_refs(s, registry.pot_text_calls, registry.pot_text_cursor)
    registry.pot_text_cursor = len(registry.pot_text_calls)
    if pot_text_refs:
        entry["_pot_text_refs"] = pot_text_refs
    registry.spells.append(entry)
    # Potency system (docs/potency-system.md, PLAN P2): to_entry() stashes these on `s` when the
    # spell has any potency effect - see model.Spell._resolve_potency. Declared the same automatic
    # way as every other table this module manages, so authoring a potency effect can't forget the
    # row the way a hand-written bonus_coefficients()/migration call could.
    if s.potency_bonus_row is not None:
        registry.spell_bonus_data.append(s.potency_bonus_row)
    registry.potency_corrections.extend(s.potency_correction_rows)
    return s


def talent(**kwargs) -> model.Talent:
    t = model.Talent(**kwargs)
    _require_active().talents.append(t.to_entry())
    return t


def tab(**kwargs) -> model.TalentTab:
    t = model.TalentTab(**kwargs)
    _require_active().tabs.append(t.to_entry())
    return t


def skill_line_ability(**kwargs) -> model.SkillLineAbility:
    s = model.SkillLineAbility(**kwargs)
    _require_active().skill_line_abilities.append(s.to_entry())
    return s


def _require_trainer_index():
    if _active_trainer_index is None:
        raise RuntimeError(
            "trained_by() needs a lib.trainer_state.TrainerIndex to validate its TrainerId - "
            "pass one through registry.load_class_file(path, trainer_index=...) / "
            "load_classes_dir(dir_path, trainer_index=...) (generate.py already does)."
        )
    return _active_trainer_index


def trained_by(
    spell: model.Spell | int,
    trainer_id: int,
    req_level: int,
    money_cost: int = 0,
    req_skill_line: int = 0,
    req_skill_rank: int = 0,
    req_ability: list[int] | None = None,
) -> dict:
    """Declares a `trainer_spell` row for `spell`, granted by class trainer
    `trainer_id` - Phase 3 of `.agents/plans/spell-source-dsl/
    spell-source-dsl.PLAN.md`. `trainer_spell` has no DBC/CSV/YAML
    counterpart (see `Registry`'s docstring) - it's a plain world-DB table,
    emitted via a small generic-table SQL path in `lib/sql_out.py` rather
    than anything `lib/build.py` touches.

    The actual point: **validates `trainer_id` first**, via the
    `TrainerIndex` `generate.py` builds from `lib.trainer_state` (a static
    scan of `creature_default_trainer`/`creature_template`/`creature` - no
    live DB needed). Raises `DeadTrainerError` if `trainer_id` has no
    `creature_default_trainer` row, or every `CreatureId` it does have
    either has no `creature_template` row, isn't flagged
    `UNIT_NPC_FLAG_TRAINER`, or has no spawn in `creature` - i.e. a
    `trainer_spell` row that would go exactly nowhere, the failure mode
    behind two real bugs (see `DeadTrainerError`'s docstring). This can't
    catch "picked a *plausible but wrong* TrainerId" (a TrainerId that
    resolves to a real trainer, just not the one you meant) - only "picked
    one nothing resolves to at all".

    `spell` may also be a bare stock spell ID (see `_spell_id_of`), for a
    Blizzard spell with no declaration in source that only needs a trainer."""
    spell_id = _spell_id_of(spell)
    label = spell.name if isinstance(spell, model.Spell) else spell_id
    problems = _require_trainer_index().trainer_problems(trainer_id)
    if problems:
        raise DeadTrainerError(
            f"trained_by({label!r}, trainer_id={trainer_id}): this TrainerId doesn't "
            f"resolve to a usable trainer NPC:\n  - " + "\n  - ".join(problems)
        )
    req_ability = (req_ability or [])[:3] + [0, 0, 0]
    row = {
        "id": f"{trainer_id}:{spell_id}",
        "TrainerId": trainer_id,
        "SpellId": spell_id,
        "MoneyCost": money_cost,
        "ReqSkillLine": req_skill_line,
        "ReqSkillRank": req_skill_rank,
        "ReqAbility1": req_ability[0],
        "ReqAbility2": req_ability[1],
        "ReqAbility3": req_ability[2],
        "ReqLevel": req_level,
        "VerifiedBuild": 0,
    }
    _require_active().trainer_spells.append(row)
    return row


def _spell_id_of(spell: model.Spell | int) -> int:
    """`scripted_by`/`bonus_coefficients`/`procs_on` accept either the
    `Spell` object a `spell(...)` call returned or a bare stock spell ID -
    the latter for binding to a pre-existing Blizzard spell that has no
    declaration in source at all (e.g. a script on a stock proc aura the
    rework only touches from C++), mirroring `granted_by_talent`'s own
    bare-int rank convention."""
    return spell.id if isinstance(spell, model.Spell) else int(spell)


def scripted_by(spell: model.Spell | int, *script_names: str) -> list[dict]:
    """Declares one `spell_script_names` row per name in `script_names` for
    `spell` - the C++ `SpellScript`/`AuraScript` binding(s) that
    `AddSC_<class>_spell_scripts()` registers under that name. Lives next to
    the spell declaration instead of in a hand-written migration so "wrote
    the script, forgot the row" (which fails silently - the script simply
    never runs, no boot-log line) is one call instead of a separate file.

    Binds the exact positive spell ID only - never the stock table's
    negative "-<id> = this spell and every rank in its spell_ranks chain"
    convention. A multi-rank talent binds each rank individually (the
    `Spell` objects are all right there), which doesn't depend on a
    `spell_ranks` row existing for the chain."""
    if not script_names:
        raise ValueError(f"scripted_by({_spell_id_of(spell)}): pass at least one script name")
    rows = []
    for name in script_names:
        if not name or len(name) > 64:
            raise ValueError(
                f"scripted_by({_spell_id_of(spell)}): script name {name!r} must be 1-64 chars "
                f"(spell_script_names.ScriptName is char(64))"
            )
        row = {
            "id": f"{_spell_id_of(spell)}:{name}",
            "spell_id": _spell_id_of(spell),
            "ScriptName": name,
        }
        _require_active().spell_script_names.append(row)
        rows.append(row)
    return rows


def bonus_coefficients(
    spell: model.Spell | int,
    direct: float = 0.0,
    dot: float = 0.0,
    ap: float = 0.0,
    ap_dot: float = 0.0,
    comment: str | None = None,
) -> dict:
    """Declares `spell`'s `spell_bonus_data` row - the spell-power (`direct`
    / `dot`) and attack-power (`ap` / `ap_dot`) coefficients
    `SpellMgr::GetSpellBonusData` reads, overriding the DBC-derived default
    the engine would otherwise compute from cast time. `comment` fills the
    table's own free-text `comments` column; defaults to the spell's name
    when a `Spell` object was passed."""
    if comment is None and isinstance(spell, model.Spell):
        comment = spell.name
    if isinstance(spell, model.Spell) and (spell.potency_bonus_row is not None or spell.potency_correction_rows):
        raise ValueError(
            f"bonus_coefficients({spell.id}, ...): this spell already has a potency effect, which "
            f"auto-emits its own spell_bonus_data row (docs/potency-system.md, PLAN P2 step 2) - "
            f"a hand-written bonus_coefficients() call would silently race it. Set sp_potency/"
            f"ap_potency on the effect instead."
        )
    row = {
        "id": _spell_id_of(spell),
        "entry": _spell_id_of(spell),
        "direct_bonus": float(direct),
        "dot_bonus": float(dot),
        "ap_bonus": float(ap),
        "ap_dot_bonus": float(ap_dot),
        "comments": comment,
    }
    _require_active().spell_bonus_data.append(row)
    return row


def unbind_bonus_coefficients(spell: model.Spell | int) -> dict:
    """Declares a removal of `spell`'s `spell_bonus_data` row - the counterpart to
    `bonus_coefficients()`, for retiring a stock (or previously hand-written/DSL-declared)
    coefficient row the automatic prune pass can't reach because the base dump also owns that key
    (`lib/spell_tables.py`'s `render_prune_blocks`: "the stock dump owns this key too... Resolve by
    hand" - this is that hand resolution). Needed when a spell switches to a potency effect: the
    DBC's own `EffectBonusMultiplier_N` is freshly generated and correct, but a still-live
    `spell_bonus_data` row would keep overriding it (`Unit.cpp`'s `SpellBonusData` lookup always
    wins over the DBC field - D1), silently keeping the spell on its old, pre-potency coefficient."""
    spell_id = _spell_id_of(spell)
    row = {"id": str(spell_id), "entry": spell_id}
    _require_active().bonus_removals.append(row)
    return row


def procs_on(
    spell: model.Spell | int,
    proc_flags: int,
    school_mask: int = 0,
    family_name: int = 0,
    family_mask: tuple[int, int, int] = (0, 0, 0),
    spell_type_mask: int = 0,
    spell_phase_mask: int = 0,
    hit_mask: int = 0,
    attributes_mask: int = 0,
    disable_effects_mask: int = 0,
    ppm: float = 0.0,
    chance: float = 0.0,
    cooldown_ms: int = 0,
    charges: int = 0,
) -> dict:
    """Declares `spell`'s `spell_proc` row - what the aura procs on
    (`proc_flags` is `PROC_FLAG_*`, `hit_mask` is `PROC_HIT_*`,
    `spell_type_mask`/`spell_phase_mask` are `PROC_SPELL_TYPE_*`/
    `PROC_SPELL_PHASE_*`, all from src/server/game/Spells/SpellMgr.h) and
    how often (`chance` in %, or `ppm`; `cooldown_ms` is the internal
    cooldown). `family_name`/`family_mask` restrict which triggering spells
    count, same three-dword classmask convention as everywhere else.
    Overrides whatever the DBC's own `ProcTypeMask`/`ProcChance` said - the
    row is what the engine actually uses once it exists."""
    m0, m1, m2 = (tuple(family_mask) + (0, 0, 0))[:3]
    row = {
        "id": _spell_id_of(spell),
        "SpellId": _spell_id_of(spell),
        "SchoolMask": int(school_mask),
        "SpellFamilyName": int(family_name),
        "SpellFamilyMask0": int(m0),
        "SpellFamilyMask1": int(m1),
        "SpellFamilyMask2": int(m2),
        "ProcFlags": int(proc_flags),
        "SpellTypeMask": int(spell_type_mask),
        "SpellPhaseMask": int(spell_phase_mask),
        "HitMask": int(hit_mask),
        "AttributesMask": int(attributes_mask),
        "DisableEffectsMask": int(disable_effects_mask),
        "ProcsPerMinute": float(ppm),
        "Chance": float(chance),
        "Cooldown": int(cooldown_ms),
        "Charges": int(charges),
    }
    _require_active().spell_procs.append(row)
    return row


# ---------------------------------------------------------------------------
# WP-T (.agents/plans/druid-rework/druid-rework.WP-T-HANDOFF.md, PLAN B11/§5.0):
# five more declared world-DB tables, plus their "declared removal" counterparts
# for rows this tool never emitted (stock Blizzard data, or an older hand-written
# migration) that the automatic prune pass in lib/spell_tables.py can't reach -
# see that module's "Relationship to the prune pass" note.
#
# Declared removals share four rules, enforced in lib/spell_tables.py (not here -
# a removal helper only ever needs to record *what* to remove; deciding whether
# it's already been done, whether the key is real, and whether it collides with
# something this same run also declares needs the full merged picture across
# every class file, which only exists after load_classes_dir() returns):
#   - key-exact DELETE only, rendered via sql_out.render_delete_only_block;
#   - emitted once - a generated file's DELETE already covering the key means a
#     rerun stays silent (spell_tables.load_removed_keys is the provenance);
#   - a WARNING if the key exists nowhere (base dump, migrations, module SQL) -
#     almost always a typo;
#   - an error if the same run both declares and removes the same key.
# ---------------------------------------------------------------------------

_VALID_LINKED_SPELL_TYPES = (0, 1, 2)  # SpellLinkedType (SpellMgr.h): cast / hit / aura

# SpellMgr.h/.cpp's SpellMgr::LoadSpellLinked, read carefully (verified against the real source,
# not just its header comment - see .agents/docs/systems/dbc-tools.md's WP-T section):
#
#   - `type == 0` (cast): the map key is `trigger`, unshifted - a negative trigger means "on
#     removal of the aura |trigger|" (SpellAuras.cpp reads it via `GetSpellLinked(-GetId())`); a
#     positive trigger means "on cast of trigger" (Spell.cpp's `GetSpellLinked(m_spellInfo->Id)`).
#     `effect`'s sign there: positive casts/applies `effect`, negative removes the aura `|effect|`.
#   - `type == 1` (hit) / `type == 2` (aura): the key is `trigger + SPELL_LINKED_MAX_SPELLS*type`
#     (trigger positive) or `trigger - SPELL_LINKED_MAX_SPELLS*type` (trigger negative) -
#     `SPELL_LINKED_MAX_SPELLS` is 200000. Every engine call site for these two types only ever
#     looks the key up as `GetId() + <offset>` (a real spell's *positive* id, offset added) -
#     never with a negative base - so a **negative trigger with type 1 or 2 is never looked up by
#     anything: a silently dead row**. `effect`'s sign for `type == 2` (aura, SpellAuras.cpp
#     `HandleAuraSpecificMods`): positive applies/removes the aura `effect` in lockstep with the
#     base aura; **negative grants/revokes immunity to spell `|effect|` (`ApplySpellImmune`), not
#     "remove that aura"** - the "remove that aura" behavior belongs to `type == 0`'s negative-
#     trigger branch above, a different type entirely. `type == 1` (hit, Spell.cpp
#     `GetSpellLinked(m_spellInfo->Id + SPELL_LINK_HIT)`) only ever triggers `effect` on a
#     positive-effect entry; no engine call site reads a negative `effect` for `type == 1`.
#
# The `trigger + 200000*type` offset is also why a *positive* `type == 0` trigger in
# `source/ids.yaml`'s custom spell block (200000-399999) is dangerous: it collides with whatever
# `type == 1` row (if any) exists for `trigger - 200000`. `lib/lint.py`'s
# `check_linked_spell_key_collisions` catches that case (needs the full declared+live row set,
# not available at declaration time here).
_SPELL_LINKED_MAX_SPELLS = 200000


def linked_spell(trigger: int, effect: int, type: int = 0, comment: str | None = None) -> dict:
    """Declares one `spell_linked_spell` row - `SpellMgr::LoadSpellLinked`'s trigger/effect/type
    model (`type` 0=cast, 1=hit, 2=aura - see `SpellLinkedType`, SpellMgr.h, and this module's own
    comment above `_SPELL_LINKED_MAX_SPELLS` for the full, verified-against-source semantics of
    each type and of a negative trigger/effect - they are NOT symmetric across types). `comment`
    is `NOT NULL text` in the schema; defaults to a plain description of the link when not given
    (never left empty - see `_sql_literal`'s "" == NULL collapsing, which a `NOT NULL` text column
    can't tolerate)."""
    if type not in _VALID_LINKED_SPELL_TYPES:
        raise ValueError(
            f"linked_spell({trigger}, {effect}, type={type}): type must be 0 (cast), 1 (hit) or "
            f"2 (aura) - see SpellLinkedType (SpellMgr.h)"
        )
    if type != 0 and trigger < 0:
        raise ValueError(
            f"linked_spell({trigger}, {effect}, type={type}): a negative trigger only means "
            f"anything for type=0 ('on removal of the aura |trigger|') - SpellMgr::LoadSpellLinked "
            f"only shifts a *positive* trigger by SPELL_LINKED_MAX_SPELLS*type for type 1/2, and "
            f"every engine call site for those types looks the key up as a real spell's positive "
            f"id plus that offset, never as a negative base - so this row would never be looked "
            f"up by anything. Use type=0 if you meant 'on removal of |trigger|'."
        )
    if not comment:
        comment = f"{trigger} -> {effect} (type {type})"
    row = {
        "id": f"{trigger}:{effect}:{type}",
        "spell_trigger": trigger, "spell_effect": effect, "type": type, "comment": comment,
    }
    _require_active().linked_spells.append(row)
    return row


def unlink_spell(trigger: int, effect: int, type: int = 0) -> dict:
    """Declares a removal of one `spell_linked_spell` row - the counterpart to `linked_spell()`,
    for retiring a stock relationship (or one an earlier pass declared) a rework's replacement no
    longer wants."""
    if type not in _VALID_LINKED_SPELL_TYPES:
        raise ValueError(f"unlink_spell({trigger}, {effect}, type={type}): type must be 0, 1 or 2")
    if type != 0 and trigger < 0:
        raise ValueError(
            f"unlink_spell({trigger}, {effect}, type={type}): a negative trigger only means "
            f"anything for type=0 - see linked_spell()'s docstring; a type 1/2 row is always keyed "
            f"on a positive trigger."
        )
    row = {
        "id": f"{trigger}:{effect}:{type}",
        "spell_trigger": trigger, "spell_effect": effect, "type": type,
    }
    _require_active().linked_spell_removals.append(row)
    return row


def _require_group_ids() -> set[int]:
    if _active_group_ids is None:
        raise RuntimeError(
            "spell_group()/spell_group_rule() need the existing spell_group ids (base dump + "
            "migrations) to tell a legitimate 'add a member to a stock group' apart from a "
            "typo'd id - pass them through registry.load_class_file(path, existing_group_ids=...) "
            "/ load_classes_dir(dir_path, existing_group_ids=...) (generate.py already does)."
        )
    return _active_group_ids


def _validate_group_id(group_id: int, caller: str) -> None:
    """A `spell_group`/`spell_group_stack_rules` id must be a fresh mint from `source/ids.yaml`'s
    `spell_group` block, or already exist in stock/migration data - `SpellMgr.h`'s
    `SPELL_GROUP_DB_RANGE_MIN` (1000) is the engine's own floor for a DB-defined group, but
    "adding members to a stock group like 1054 or 1016" is explicitly legitimate (WP-T handoff),
    so a bare range check against the reserved block alone would wrongly reject that."""
    ids_cfg = _active_ids_cfg
    if ids_cfg is not None:
        r = ids_cfg.get("spell_group")
        if r and r["start"] <= group_id <= r["end"]:
            return
    if group_id in _require_group_ids():
        return
    raise ValueError(
        f"{caller}({group_id}, ...): group id {group_id} is neither inside source/ids.yaml's "
        f"spell_group reserved block nor an id already present in stock/migration data - mint a "
        f"new one from that block, or double check the id if you meant to add a member/rule to "
        f"an existing group."
    )


def spell_group(group_id: int, *spells: model.Spell | int) -> list[dict]:
    """Declares one `spell_group` row per member in `spells` (`SpellMgr::LoadSpellGroups`), each
    either the `Spell` object `spell(...)` returned or a bare stock spell id - same convention as
    every other helper here (`_spell_id_of`). `group_id` must be a fresh id from
    `source/ids.yaml`'s `spell_group` block, or an id that already exists in stock/migration data
    (adding a member to a stock group, e.g. 1054 or 1016, is legitimate - see
    `_validate_group_id`). A negative member id is a *nested-group reference* (the loader expands
    a rank chain itself - this is not that), not a typo - pass a bare negative int for it, since a
    nested group has no `Spell` object of its own."""
    if not spells:
        raise ValueError(f"spell_group({group_id}): pass at least one member spell id")
    _validate_group_id(group_id, "spell_group")
    rows = []
    for member in spells:
        spell_id = _spell_id_of(member)
        # The real SQL column is `id` (the group id) - the same name the generic per-list
        # duplicate-declaration dedup below keys on for every other table, which would otherwise
        # misread "two different members of the same group" as a duplicate declaration. `_dedup_id`
        # is load_classes_dir's escape hatch for exactly this collision - see its docstring.
        row = {"id": group_id, "spell_id": spell_id, "_dedup_id": f"{group_id}:{spell_id}"}
        _require_active().spell_groups.append(row)
        rows.append(row)
    return rows


def leave_spell_group(group_id: int, spell: model.Spell | int) -> dict:
    """Declares a removal of one `(group_id, spell_id)` row from `spell_group` - the counterpart
    to `spell_group()`, for retiring one spell's membership (its own reworked group, or a stock
    one) without touching the rest of the group. No id-range validation - removing never mints."""
    spell_id = _spell_id_of(spell)
    row = {"id": group_id, "spell_id": spell_id, "_dedup_id": f"{group_id}:{spell_id}"}
    _require_active().spell_group_removals.append(row)
    return row


_VALID_STACK_RULES = (0, 1, 2, 3, 4)  # SpellGroupStackRule (SpellMgr.h): DEFAULT..EXCLUSIVE_HIGHEST


def spell_group_rule(group_id: int, stack_rule: int, description: str = "") -> dict:
    """Declares `group_id`'s `spell_group_stack_rules` row - `SpellGroupStackRule` (SpellMgr.h)
    controlling how the engine treats simultaneously-active auras from spells in that group. Same
    id-legitimacy rule as `spell_group()` (fresh mint from the reserved block, or an id that
    already exists). `description` defaults to a plain, never-empty placeholder: the column is
    `varchar(150) NOT NULL DEFAULT ''`, but `sql_out._sql_literal` renders an empty Python string
    the same as `None` (`NULL`) - fine for a nullable column, a constraint violation for this
    one - so an empty/unset `description` is never passed through as `""` literally."""
    if stack_rule not in _VALID_STACK_RULES:
        raise ValueError(
            f"spell_group_rule({group_id}, stack_rule={stack_rule}): not a real "
            f"SpellGroupStackRule (SpellMgr.h) - valid values are {list(_VALID_STACK_RULES)}"
        )
    _validate_group_id(group_id, "spell_group_rule")
    row = {
        "id": group_id, "group_id": group_id, "stack_rule": stack_rule,
        "description": description or f"spell_group {group_id}",
    }
    _require_active().spell_group_rules.append(row)
    return row


def tooltip_vars(entry_id: int, comment: str, **variables) -> tooltip.TooltipVars:
    """Declares one `SpellDescriptionVariables.dbc` entry (potency-system.PLAN.md P9): named
    variables a spell's tooltip reads as `$<name>`. Pass the result to `spell(tooltip_vars=...)`;
    one entry can serve many spells. `entry_id` must come from `source/ids.yaml`'s
    `spelldescriptionvariables` block (D9: explicit ids, never a stock id - stock entries are
    shared by dozens of stock spells). Each variable is a builder from `lib/dsl/tooltip.py`
    (`talent_mult`, `knows`, `has_aura`, `product`) or a raw right-hand side such as `"${$m1*2}"`,
    rendered in declaration order - see `tooltip.render_entry` for what it rejects. `comment` is
    for the reader only; the DBC has no column for it.

        frost_talents = tooltip_vars(
            1000, "Frost damage talents shown on Frost spell tooltips",
            piercing=talent_mult(piercing_ice),
            arctic=talent_mult(arctic_winds, effect=2),
            mult=product("piercing", "arctic"),
        )
    """
    ids_cfg = _active_ids_cfg
    if ids_cfg is not None:
        block = ids_cfg.get("spelldescriptionvariables")
        if not block or not block["start"] <= entry_id <= block["end"]:
            raise ValueError(
                f"tooltip_vars({entry_id}, ...): id must come from source/ids.yaml's "
                f"spelldescriptionvariables block"
                + (f" ({block['start']}-{block['end']})" if block else "")
            )
    entry = tooltip.render_entry(entry_id, variables)
    _require_active().tooltip_vars.append({"id": entry_id, "Variables": entry.text, "comment": comment})
    return entry


def pot_text(
    source: model.Spell, effect: int = 1, variant: str | None = None, var: str | None = None,
) -> str:
    """Another spell's `{potN}` text (`variant` "avg" or "total" for `{potN.avg}`/`{potN.total}`,
    `var` for the `{potN*var}` multiply by a tooltip variable of the *describing* spell's
    `tooltip_vars=`), for a description that shows a trigger spell's value: `$<id>s<n>` can't
    show a potency value (the client never sees the low-level correction, and a converted
    BasePoints is often negative). Built from `source`'s own declaration, so retuning it updates
    this text too.

        "...causing them to absorb " + pot_text(stoneclaw_totem_absorb_55328) + " damage."
    """
    if variant not in (None, "avg", "total"):
        raise ValueError(f"pot_text(): variant must be None, 'avg' or 'total', got {variant!r}")
    effect_dict = source.to_entry().get(f"effect{effect}") or {}
    pot = dict(effect_dict.get("_potency") or {})
    if not pot:
        raise ValueError(f"pot_text(): spell {source.id} effect {effect} has no potency set")
    ticks = pot.pop("ticks", 1.0)
    pot.pop("spell_level", None)
    placeholder = "{pot1" + (f".{variant}" if variant else "") + (f"*{var}" if var else "") + "}"
    text = _potency.expand_placeholders(placeholder, {1: _potency.ResolvedPotency(**pot)}, {1: ticks})
    if _active is not None:
        _active.pot_text_calls.append((text, int(source.id)))
    return text


_POT_TEXT_KEYS = ("Description_Lang_enUS", "AuraDescription_Lang_enUS")


def _pot_text_refs(spell: model.Spell, calls: list[tuple[str, int]], since: int = 0) -> list[tuple[str, int]]:
    """The recorded pot_text() calls `spell`'s texts contain, as (text, source spell id). For each distinct text: the
    one source the calls made since the previous spell() (`calls[since:]`, the description built for this spell)
    produced it from; when that window names no source or more than one (two equal-potency descriptions built before
    either spell() call), every source any call produced it from. Ambiguity is over-inclusive on purpose: a family
    with one spell too many only copies a spell that did not need it, a missing one leaves a copy's tooltip unscaled
    (R-W1 N4)."""
    texts = [v for k, v in (spell.raw_overrides or {}).items() if k in _POT_TEXT_KEYS and isinstance(v, str)]
    if not texts or not calls:
        return []
    refs = set()
    for text in {text for text, _ in calls if any(text in t for t in texts)}:
        recent = {source for t, source in calls[since:] if t == text}
        sources = recent if len(recent) == 1 else {source for t, source in calls if t == text}
        refs.update((text, source) for source in sources)
    return sorted(refs)


def custom_attr(spell: model.Spell | int, attributes: int) -> dict:
    """Declares `spell`'s `spell_custom_attr` row (`SpellCustomAttributes`, `SpellInfo.h`) -
    server-only per-spell behavior flags the engine layers on top of the DBC data (e.g.
    `SPELL_ATTR0_CU_POSITIVE_EFF0/1/2`, individually or OR'd as `SPELL_ATTR0_CU_POSITIVE`, for a
    beneficial spell the engine's own heuristic misclassifies - there is no single
    `SPELL_ATTR0_CU_POSITIVE` bit; double-check the exact flag against `SpellInfo.h` before using
    one, the values are dense and easy to transpose). Stock rows exist for many spells; declaring
    one here replaces that row, same as every other table in this module."""
    spell_id = _spell_id_of(spell)
    row = {"id": spell_id, "spell_id": spell_id, "attributes": int(attributes)}
    _require_active().custom_attrs.append(row)
    return row


_VALID_CONST_CPP_TYPES = ("int32", "uint32", "uint8", "uint16", "float", "Milliseconds")
_CONST_NAME_RE = re.compile(r"^[A-Z][A-Z0-9_]*$")


def const(name: str, value: int | float, doc: str = "", cpp_type: str | None = None) -> dict:
    """P2b (D8 tier 3 - docs/potency-system.md's "Script numbers"): declares one hidden script
    number for the generated per-class C++ header (`lib/header_gen.py`, `generate.py --check`) -
    "internal timers, ranges, hidden multipliers" that aren't a potency effect (tier 1) or a value
    a tooltip shows / a talent can modify (tier 2, which belongs in an effect's base points
    instead, read with `GetAmount()`/`CalcValue()`). Unlike `spell()`/`talent()`/
    `creature_template()`, the header's constant name is `name` itself, not inferred from the
    Python variable this call is assigned to - there's no DBC id to derive a shorter name from, so
    the author just names it (`"WARLOCK_SOUL_SHARD_CAP"`, not `SPELL_`/`NPC_`-prefixed since it
    isn't one). `cpp_type` defaults from `value`'s own Python type (`int` -> `int32`, `float` ->
    `float`) - pass it explicitly for anything else (`uint32`, `Milliseconds`, ...)."""
    if not _CONST_NAME_RE.match(name):
        raise ValueError(
            f"const({name!r}, ...): name must be SCREAMING_SNAKE_CASE (matches {_CONST_NAME_RE.pattern}) "
            f"- it becomes the generated header's constant name verbatim."
        )
    if cpp_type is None:
        cpp_type = "float" if isinstance(value, float) else "int32"
    elif cpp_type not in _VALID_CONST_CPP_TYPES:
        raise ValueError(f"const({name!r}): cpp_type must be one of {_VALID_CONST_CPP_TYPES}, got {cpp_type!r}")
    row = {"id": name, "name": name, "value": value, "doc": doc, "cpp_type": cpp_type}
    _require_active().consts.append(row)
    return row


def unbind_script(spell: model.Spell | int, script_name: str) -> dict:
    """Declares a removal of one `spell_script_names` row - the counterpart to `scripted_by()`,
    for retiring a stock (or previously hand-written) C++ binding, e.g. when a rework's
    replacement class rebinds the spell under a new `ScriptName`."""
    spell_id = _spell_id_of(spell)
    row = {"id": f"{spell_id}:{script_name}", "spell_id": spell_id, "ScriptName": script_name}
    _require_active().script_removals.append(row)
    return row


def remove_spell_proc(spell: model.Spell | int) -> dict:
    """Declares a removal of `spell`'s `spell_proc` row - the counterpart to `procs_on()`, for
    retiring a stock (or previously hand-written) row the automatic prune pass can't reach because
    the base dump owns the key. Negative ids are allowed: `-<id>` is the stock "this spell and every
    rank in its chain" convention (`SpellMgr::LoadSpellProcs`'s explicit-row loop expands it), and
    removing it removes the row for all ranks.

    WARNING - removing the row does not always stop a spell from procing. With no `spell_proc`
    row `SpellMgr` builds a default one per spell id from the DBC's own `ProcFlags` (the spell_dbc
    column `ProcTypeMask`; `SpellMgr.cpp` ~1953-1983, 2159-2292) - but only when the spell has a
    trigger aura AND non-zero DBC flags. Keeping an explicit row with `ProcFlags` 0 does not help:
    a zero there inherits the DBC's flags (~2078-2084). So e.g. -31871 (DBC flags 0) and Redoubt
    20128/20131/20132 (not a trigger aura) are fully disabled by the removal alone, while a spell
    with a trigger aura and non-zero flags needs its `ProcTypeMask` zeroed (every rank -
    `raw_overrides={"ProcTypeMask": 0}`). `generate.py` prints a WARNING (full run only, not
    `--check`) for a removed row, every rank of a negative id, whose spell still has non-zero
    `ProcTypeMask`; it is conservative and ignores the trigger-aura condition."""
    spell_id = _spell_id_of(spell)
    row = {"id": str(spell_id), "SpellId": spell_id}
    _require_active().proc_removals.append(row)
    return row


def spell_category(category_id: int, flags: int = 0, comment: str = "") -> dict:
    """Declares a `spellcategory_dbc` row (`SpellCategory.dbc`, server-side overlay table) for a
    custom spell `Category` - e.g. a cooldown shared by several auras (`category=1300`,
    `category_cooldown_ms=15000` on each spell). `category_id` must be inside `source/ids.yaml`'s
    `spellcategory` block (stock ids top out at 1253). Without this row `SpellInfo::GetCategory()`
    is 0 (`SpellInfo.cpp` looks `Category` up in `sSpellCategoryStore`) and the category cooldown
    silently never exists - `generate.py` refuses a spell whose `Category` is in the block but
    undeclared (`lib.lint.check_undeclared_spell_categories`). `flags` is `SpellCategoryEntry::Flags`.
    Server-only: no client `SpellCategory.dbc` row is generated. Whether the client's sibling-cooldown
    sweep needs one is unverified, and the mitigation is an open decision - see README.md. `comment` is for the
    reader only and is not emitted."""
    ids_cfg = _active_ids_cfg
    block = (ids_cfg or {}).get("spellcategory")
    if not block:
        raise ValueError(
            f"spell_category({category_id}, ...): needs source/ids.yaml's `spellcategory` block - "
            f"pass ids_cfg through registry.load_class_file(path, ids_cfg=...) (generate.py already does)"
        )
    if not block["start"] <= category_id <= block["end"]:
        raise ValueError(
            f"spell_category({category_id}, ...): id is outside source/ids.yaml's spellcategory "
            f"reserved block ({block['start']}-{block['end']}) - stock SpellCategory ids must not be "
            f"overridden by accident; widen the block deliberately if you need more"
        )
    if isinstance(flags, bool) or not isinstance(flags, int) or not 0 <= flags <= 0xFFFFFFFF:
        raise ValueError(f"spell_category({category_id}, ...): flags must be a uint32, got {flags!r}")
    row = {"id": category_id, "ID": category_id, "Flags": flags, "comment": comment}
    _require_active().spell_categories.append(row)
    return row


DISABLE_TYPE_LFG_MAP = 8  # DisableMgr.h
DUNGEON_STATUSFLAG_NORMAL = 0x01  # SharedDefines.h


def lfg_exclude(map_id: int, comment: str) -> dict:
    """Removes every dungeon finder entry on `map_id` from the finder: a `disables` row of
    sourceType 8 (`DISABLE_TYPE_LFG_MAP`). `LFGMgr::InitializeLockedDungeons` then locks each
    `LFGDungeons.dbc` entry whose `MapID` matches, for every player, and `GetCompatibleDungeons`
    drops locked entries from the random pool. The dungeon is gone from "Specific Dungeons" too;
    the instance itself stays enterable on foot.

    It is per map, not per finder entry: every wing (Dire Maul East/West/North are all map 429),
    both difficulties and any seasonal boss entry on that map (Coren Direbrew, map 230) go together.
    `generate.py` prints the entries each exclusion covers and stops on a map that has none.

    `flags` is always `DUNGEON_STATUSFLAG_NORMAL`: `LFGMgr::IsDungeonDisabled` asks DisableMgr with no
    unit and flags 0, which resolves to normal difficulty, so a row without that bit never matches.

    `comment` (the dungeon's name) is stored in the row's `comment` column."""
    if isinstance(map_id, bool) or not isinstance(map_id, int) or map_id < 0:
        raise ValueError(f"lfg_exclude({map_id!r}, ...): map_id must be a Map.dbc id (non-negative int)")
    if not comment:
        raise ValueError(f"lfg_exclude({map_id}, ...): comment (the dungeon's name) is required")
    row = {
        "id": map_id, "sourceType": DISABLE_TYPE_LFG_MAP, "entry": map_id,
        "flags": DUNGEON_STATUSFLAG_NORMAL, "params_0": "", "params_1": "", "comment": comment,
    }
    _require_active().lfg_disables.append(row)
    return row


def untrain(spell: model.Spell | int, trainer_ids: list[int]) -> list[dict]:
    """Declares a removal of `spell`'s `trainer_spell` row for each id in `trainer_ids` - the
    counterpart to `trained_by()`, for a spell a rework no longer wants any class trainer to
    teach. `trainer_ids` is the *live* list of TrainerIds that actually teach this spell right now
    (a server's real, possibly module-rewired, trainer id - see `lib.trainer_state`'s module
    docstring - not necessarily the stock one), since each becomes its own key-exact DELETE.

    Many such rows come from mod-progression's phase 0 (2026-09-02), which the replay sees as a
    frozen input at the position it ran (`lib/frozen_replay.py`); the module is retired, so no
    phase SQL re-inserts a removed row any more."""
    spell_id = _spell_id_of(spell)
    if not trainer_ids:
        raise ValueError(f"untrain({spell_id}, ...): pass at least one trainer id")
    rows = []
    for trainer_id in trainer_ids:
        row = {"id": f"{trainer_id}:{spell_id}", "TrainerId": trainer_id, "SpellId": spell_id}
        _require_active().trainer_removals.append(row)
        rows.append(row)
    return rows


def unrequire_spell(spell: model.Spell | int, req_spell: int) -> dict:
    """Declares a removal of one `(spell_id, req_spell)` row from `spell_required` - the "additional
    spell requirement" `Trainer::GetSpellState` checks (`GetSpellsRequiredForSpellBounds`) *on top of*
    a `trainer_spell` row's own `ReqAbility`. Needed when the required spell was a rank the single-rank
    rollout retired (e.g. Greater Blessing of Might required rank-5 Blessing of Might 19838): re-declaring
    `trained_by()` without `req_ability` does NOT clear it, because it lives in this separate table and the
    spell stays Unavailable forever. Key-exact DELETE, same mechanics as `untrain()`."""
    spell_id = _spell_id_of(spell)
    row = {"spell_id": spell_id, "req_spell": int(req_spell), "_dedup_id": f"{spell_id}:{int(req_spell)}"}
    _require_active().spell_required_removals.append(row)
    return row


def unrank_spells(*spells: model.Spell | int) -> list[dict]:
    """Declares a removal of each given spell's `spell_ranks` row - for collapsing a rank chain to a
    single spell (pass EVERY rank of the chain, rank 1 included, exactly as the single-rank rollout's
    hand-written migrations did: `GetRank()` defaults to 1 with no chain entry). Key-exact DELETE on
    `spell_ranks.spell_id` (its primary key), same mechanics as `untrain()`."""
    if not spells:
        raise ValueError("unrank_spells(): pass at least one spell")
    rows = []
    for spell in spells:
        row = {"spell_id": _spell_id_of(spell)}
        row["_dedup_id"] = str(row["spell_id"])
        _require_active().spell_rank_removals.append(row)
        rows.append(row)
    return rows


# DBCStructure.h's SpellShapeshiftFormEntry field names, for the handful that differ from this
# table's SQL column name (see lib.dbcfmt.SPELLSHAPESHIFTFORM's own comment for the full mapping) -
# a human reading a design doc knows "attackSpeed", not "CombatRoundTime".
_SHAPESHIFT_FRIENDLY_COLUMNS = {
    "flags1": "Flags",
    "creatureType": "CreatureType",
    "attackSpeed": "CombatRoundTime",
    "modelID_A": "CreatureDisplayID_1",
    "modelID_H": "CreatureDisplayID_2",
}


def _require_shapeshift_index() -> dict:
    if _active_shapeshift_index is None:
        raise RuntimeError(
            "shapeshift_form() needs the stock SpellShapeshiftForm rows (lib.dbcfmt."
            "SPELLSHAPESHIFTFORM, base DBC + base SQL) to build a full override row from - pass "
            "them through registry.load_class_file(path, shapeshift_index=...) / "
            "load_classes_dir(dir_path, shapeshift_index=...) (generate.py already does)."
        )
    return _active_shapeshift_index


def shapeshift_form(form_id: int, **changed_columns) -> dict:
    """Declares a full-row override of `spellshapeshiftform_dbc`'s stock `form_id` row: every
    column starts at the real client value (`shapeshift_index`, the base DBC + base SQL - see
    `load_class_file`'s docstring) and `changed_columns` overwrites just the named ones - e.g.
    `shapeshift_form(5, attackSpeed=3500)` for Bear Form's melee swing timer. Accepts either the
    real SQL column name (`CombatRoundTime`) or the friendlier `DBCStructure.h` field name a
    design doc is more likely to use (`attackSpeed`) - see `_SHAPESHIFT_FRIENDLY_COLUMNS`.

    Unlike a hand-authored `spell()`/`talent()` row, there is no reserved-ID-block minting here:
    `form_id` always names an existing stock form (CAT=1, TREE=2, TRAVEL=3, AQUA=4, BEAR=5, ...,
    MOONKIN=31 in retail 3.3.5a), so declaring one always means "override this real form", never
    "create a new one" - nothing in the client's UI can address a form id nothing points at.
    Server-side only: no client patch is produced for this table (nothing the client renders
    depends on it - contrast `docs/shapeshift-appearances.md`'s CreatureDisplayInfo/
    CreatureModelData, which does)."""
    index = _require_shapeshift_index()
    if not index:
        # Distinct from "not a real form id" below: an *empty* index almost always means
        # var/extractors/dbc/SpellShapeshiftForm.dbc isn't extracted on this checkout at all
        # (it's gitignored - a fresh clone or another machine won't have it) rather than form_id
        # being wrong - see apps/dbc-tools/README.md's "Setup" section for extraction, and
        # .agents/docs/systems/dbc-tools.md's WP-T section for exactly how this file was pulled.
        raise RuntimeError(
            "shapeshift_form(): the stock SpellShapeshiftForm index is empty - "
            "var/extractors/dbc/SpellShapeshiftForm.dbc is probably missing on this checkout "
            "(extract it from patch-enUS-3.MPQ, same as Item.dbc), not a bad form_id."
        )
    stock = index.get(form_id)
    if stock is None:
        raise ValueError(
            f"shapeshift_form({form_id}, ...): no stock SpellShapeshiftForm row for id {form_id} "
            f"- not a real shapeshift form id ({len(index)} stock rows are loaded, so this isn't "
            f"a missing-extraction problem)"
        )
    row = dict(stock)
    unknown = [
        key for key in changed_columns
        if key not in _SHAPESHIFT_FRIENDLY_COLUMNS and key not in row
    ]
    if unknown:
        raise KeyError(
            f"shapeshift_form({form_id}): no such column(s): {', '.join(sorted(unknown))} - see "
            f"lib.dbcfmt.SPELLSHAPESHIFTFORM.columns for the real names, or "
            f"_SHAPESHIFT_FRIENDLY_COLUMNS for the DBCStructure.h aliases this accepts"
        )
    for key, value in changed_columns.items():
        row[_SHAPESHIFT_FRIENDLY_COLUMNS.get(key, key)] = value
    row["id"] = form_id
    _require_active().shapeshift_forms.append(row)
    return row


# ---------------------------------------------------------------------------
# T1 (.agents/plans/warlock-rework/warlock-rework.T1-HANDOFF.md): creature_template/
# creature_template_model - a rework's own NPCs (e.g. a talent's summoned add), previously always a
# hand-written migration (data/sql/updates/db_world/2026_09_23_12.sql, Tentacle of Madness - the
# shape both helpers below reproduce). creature_template is on the SQL linter's do-not-delete list
# (apps/codestyle/codestyle-sql.py's `not_delete`), so unlike every table above this one is never
# emitted as DELETE-then-INSERT - see lib/spell_tables.py's CREATURE_TABLES/render_creature_blocks
# for the upsert-only path this implies, and lib/sql_out.py's render_upsert_block for the rendering.
# ---------------------------------------------------------------------------

# Columns where the CREATE TABLE's own DEFAULT is what ObjectMgr::CheckCreatureTemplate (ObjectMgr.cpp)
# rejects or silently rewrites at every boot, so a declaration that doesn't mention the column
# would otherwise ship a value the engine never actually uses:
#   - unit_class: schema DEFAULT is 0; CheckCreatureTemplate treats 0 as invalid ("has invalid
#     unit_class") and rewrites it to 1 (CLASS_WARRIOR) every time creature_template loads.
#   - BaseAttackTime / RangeAttackTime: schema DEFAULT is 0; CheckCreatureTemplate silently
#     substitutes BASE_ATTACK_TIME (2000) for either column whenever it's exactly 0.
# VerifiedBuild is always 0 here (T1 handoff) rather than the schema's DEFAULT NULL - every other
# helper in this module writes 0 for it too (see trained_by/scripted_by/bonus_coefficients/...).
_CREATURE_TEMPLATE_DEFAULT_OVERRIDES = {
    "unit_class": 1,
    "BaseAttackTime": 2000,
    "RangeAttackTime": 2000,
    "VerifiedBuild": 0,
}


def _require_creature_columns() -> tuple[str, ...]:
    if _active_creature_columns is None:
        raise RuntimeError(
            "creature_template() needs creature_template's full column list (parsed from "
            "data/sql/base/db_world/creature_template.sql's own CREATE TABLE - too wide, ~54 "
            "columns, to safely hand-transcribe) - pass it through registry.load_class_file(path, "
            "creature_columns=...) / load_classes_dir(dir_path, creature_columns=...) "
            "(generate.py already does)."
        )
    return _active_creature_columns


def _require_creature_defaults() -> dict[str, object]:
    if _active_creature_defaults is None:
        raise RuntimeError(
            "creature_template() needs creature_template's per-column DEFAULT values (parsed from "
            "the same CREATE TABLE as creature_columns) - pass them through "
            "registry.load_class_file(path, creature_defaults=...) / "
            "load_classes_dir(dir_path, creature_defaults=...) (generate.py already does)."
        )
    return _active_creature_defaults


def _require_creature_rows() -> dict[int, dict]:
    if _active_creature_rows is None:
        raise RuntimeError(
            "creature_template() needs the live creature_template rows (base dump + migrations, "
            "keyed by entry) both to tell a legitimate override of an already-existing row apart "
            "from a typo'd entry outside source/ids.yaml's creature block, and to preserve that "
            "row's untouched columns on an override - pass them through "
            "registry.load_class_file(path, existing_creature_rows=...) / "
            "load_classes_dir(dir_path, existing_creature_rows=...) (generate.py already does)."
        )
    return _active_creature_rows


def _validate_creature_entry(entry: int) -> None:
    """A `creature_template` entry must be a fresh mint from `source/ids.yaml`'s `creature` or
    `npc_tools` block, or an entry that already exists (base dump or migrations) - re-declaring a
    live custom entry (e.g. 300102, Tentacle of Madness) to override it is legitimate, the same
    "add a member to an existing group" exception `spell_group()`'s `_validate_group_id` makes."""
    ids_cfg = _active_ids_cfg
    if ids_cfg is not None:
        for block in ("creature", "npc_tools"):
            r = ids_cfg.get(block)
            if r and r["start"] <= entry <= r["end"]:
                return
    if entry in _require_creature_rows():
        return
    raise ValueError(
        f"creature_template({entry}, ...): entry {entry} is neither inside source/ids.yaml's "
        f"creature/npc_tools reserved blocks nor an entry that already exists in the base "
        f"dump/migrations - mint a new one from that block, or double check the id if you meant to override an "
        f"existing creature."
    )


def creature_template(entry: int, name: str, **columns) -> dict:
    """Declares one `creature_template` row (`ObjectMgr::LoadCreatureTemplates`) - a rework's own
    NPC, e.g. a talent's summoned add (Tentacle of Madness, `data/sql/updates/db_world/
    2026_09_23_12.sql`, is the row this helper reproduces). `entry` must be a fresh id from
    `source/ids.yaml`'s `creature` or `npc_tools` block, or an entry that already exists (see
    `_validate_creature_entry`) - overriding a live custom entry is a legitimate re-declaration.

    Builds a **full** row: every column in creature_template's real column list (parsed from its
    own `CREATE TABLE`, never hand-transcribed - see `_require_creature_columns`) gets a value, so
    the emitted `INSERT` always has every column, matching `sql_out.render_upsert_block`'s
    "declared row replaces whatever's live" upsert semantics. A column's value is, in order:
    `name` (the required parameter) for the `name` column; whatever `columns` passes explicitly;
    **the entry's current live value, if `entry` already exists** (an override that doesn't
    mention a column must not reset it - see the note below); `_CREATURE_TEMPLATE_DEFAULT_OVERRIDES`
    for the handful of columns whose schema DEFAULT the engine rejects or silently rewrites at boot
    (see that dict's own comment, and only reached for genuinely new content, since an existing row
    already has *some* value there); otherwise the column's real schema DEFAULT. An unknown column
    name in `columns` raises `KeyError` naming it - a typo here must not silently produce a
    spurious extra column or get ignored.

    **Overriding an existing entry never wipes a column you didn't mention.** `shapeshift_form()`
    already has to solve this same problem (a full-row override starting from the stock DBC row) -
    this mirrors it: `entry`'s current live row (from `existing_creature_rows`, see
    `_require_creature_rows`) is the starting point for every column you don't pass explicitly,
    not the schema default. Get this wrong (as this helper originally did - found via code review,
    2026-09-28) and re-declaring Tentacle of Madness (300102) to fix just its `ScriptName` would
    have reset its faction, levels, flags and every modifier back to schema defaults, with no
    warning - `_validate_creature_entry` explicitly allows overriding *any* existing entry in the
    block (a real collision with e.g. Frozen Orb 300001, not just an intentional override of your
    own past declaration, is accepted the same way), so this isn't a rare edge case.

    Unlike every other table this module declares, `creature_template` is on the SQL linter's
    do-not-delete list (`apps/codestyle/codestyle-sql.py`'s `not_delete`) - it is never emitted as
    a DELETE-then-INSERT, and a declaration removed from source is never pruned either (see
    `lib/spell_tables.py`'s `CREATURE_TABLES`/`render_creature_retirement_report` - it's reported
    for a human to remove by hand instead)."""
    all_columns = _require_creature_columns()
    schema_defaults = _require_creature_defaults()
    _validate_creature_entry(entry)
    unknown = [c for c in columns if c not in all_columns]
    if unknown:
        raise KeyError(
            f"creature_template({entry}): no such column(s): {', '.join(sorted(unknown))} - see "
            f"data/sql/base/db_world/creature_template.sql's CREATE TABLE for the real names"
        )
    live_row = _require_creature_rows().get(entry)
    row: dict = {}
    for column in all_columns:
        if column == "entry":
            continue
        if column == "name":
            row[column] = name
        elif column in columns:
            row[column] = columns[column]
        elif live_row is not None and column in live_row:
            row[column] = live_row[column]
        elif column in _CREATURE_TEMPLATE_DEFAULT_OVERRIDES:
            row[column] = _CREATURE_TEMPLATE_DEFAULT_OVERRIDES[column]
        else:
            row[column] = schema_defaults.get(column)
    row["entry"] = entry
    row["id"] = entry
    _require_active().creature_templates.append(row)
    return row


def creature_template_columns(entry: int, **columns) -> dict:
    """Owns **only the named columns** of an **existing** `creature_template` row (a stock creature, e.g. a raid
    boss's `HealthModifier`), without claiming the rest of the row: `creature_template()` builds a full row and
    upserts every column, which on a stock entry would also own its name, flags and loot. `entry` must already exist
    (base dump plus migrations), otherwise this raises; an unknown column name raises `KeyError`.

    Emitted as a column-limited `UPDATE creature_template SET <the columns you passed> WHERE entry IN (...)`
    (`lib.sql_out.render_update_block`, via the row's `_update_columns`), and only when the replayed live value of
    one of those columns differs - so a declaration that already matches live emits nothing, and a later migration
    that changes the column makes the next run re-emit the declared value (drift). Never pruned: a declaration
    dropped from source leaves the value as it is. One call per entry (a second raises `DuplicateIdError`). If a
    full `creature_template()` row for the same entry is also declared, a column both name must agree
    (`lib.spell_tables.check_creature_edit_conflicts`)."""
    all_columns = _require_creature_columns()
    if not columns:
        raise ValueError(f"creature_template_columns({entry}): name at least one column")
    if _require_creature_rows().get(entry) is None:
        raise ValueError(
            f"creature_template_columns({entry}, ...): no live creature_template row with that entry (base dump plus "
            f"migrations) - this helper only edits an existing creature; a new one is creature_template()"
        )
    unknown = sorted(c for c in columns if c not in all_columns)
    if unknown:
        raise KeyError(
            f"creature_template_columns({entry}): no such column(s): {', '.join(unknown)} - see "
            f"data/sql/base/db_world/creature_template.sql's CREATE TABLE for the real names"
        )
    registry = _require_active()
    if any(row["entry"] == entry for row in registry.creature_template_edits):
        raise DuplicateIdError(f"creature_template_columns({entry}): declared twice")
    row = dict(columns)
    row["entry"] = entry
    row["id"] = entry
    row["_update_columns"] = tuple(columns)
    registry.creature_template_edits.append(row)
    return row


# creature_template_model's CHECK constraint chk_1: `Idx <= 3`, four models per creature.
CREATURE_MODEL_MAX_IDX = 3


def creature_model(
    entry: int, display_id: int, scale: float = 1.0, idx: int = 0, probability: float = 1.0,
    verified_build: int | None = 0,
) -> dict:
    """Declares one `creature_template_model` row (`ObjectMgr::LoadCreatureTemplateModels`) for
    `entry` (an id `creature_template()` declared, or a bare int for an existing creature). Unlike
    `creature_template()`, this is a plain, narrow table (6 columns, none reused elsewhere) - no
    `**columns` escape hatch, just the columns a design doc actually needs.

    `probability` defaults to `1.0`, not the schema's own `0` - `ObjectMgr::CheckCreatureTemplate`
    resets *every* model's probability to `1.0` when the models on a creature sum to exactly `0`
    (`totalProbability <= 0.0f` branch, harmless for one model but a real footgun once a second
    model is added later with its own nonzero weight and the first one's `0` no longer reads as
    "equal chance"). `VerifiedBuild` is 0 by default, same convention as every other helper here;
    `verified_build=None` reproduces a live row whose column is NULL (the training dummies'
    hand-written migrations) so a re-declaration compares as unchanged.

    `idx` is 0 to 3: the table's CHECK constraint `creature_template_model_chk_1` (`Idx <= 3`) refuses a fifth
    model at import time (the Stormwind Stockade deploy, 2026-12-07), so it is refused here at generate time."""
    if not isinstance(idx, int) or isinstance(idx, bool) or not 0 <= idx <= CREATURE_MODEL_MAX_IDX:
        raise ValueError(f"creature_model({entry}): idx {idx!r} is outside 0..{CREATURE_MODEL_MAX_IDX} "
                         f"(creature_template_model_chk_1)")
    row = {
        "id": f"{entry}:{idx}",
        "CreatureID": entry,
        "Idx": idx,
        "CreatureDisplayID": display_id,
        "DisplayScale": float(scale),
        "Probability": float(probability),
        "VerifiedBuild": verified_build,
    }
    _require_active().creature_template_models.append(row)
    return row


# creature_template_spell's own CHECK constraint (data/sql/base/db_world/creature_template_spell.sql) and
# CREATURE_MAX_SPELLS in the core: a creature has eight spell slots, m_spells[0..7].
CREATURE_SPELL_SLOTS = 8


def _validate_creature_spell_slot(caller: str, entry: int, index: int) -> None:
    if not isinstance(index, int) or isinstance(index, bool) or not 0 <= index < CREATURE_SPELL_SLOTS:
        raise ValueError(
            f"{caller}({entry}, {index!r}, ...): index must be an int in 0..{CREATURE_SPELL_SLOTS - 1} "
            f"(creature_template_spell.Index, the creature's spell slot m_spells[Index])"
        )
    _validate_creature_entry(entry)


def creature_spell(entry: int, index: int, spell: model.Spell | int, verified_build: int | None = 0) -> dict:
    """Declares one `creature_template_spell` row (`ObjectMgr::LoadCreatureTemplateSpells`): `spell` goes in
    slot `index` (0-7) of creature `entry`'s `m_spells`. `spell` is a stock spell id or a declared `Spell`.
    `entry` is a creature this run declares or one that already exists (`_validate_creature_entry`: inside
    `source/ids.yaml`'s creature / npc_tools block, or a live row); a bad index or an unknown entry raises
    `ValueError`. `verified_build` follows the other declared tables (0); `None` reproduces a live row whose
    column is NULL.

    **A totem's guardian summon must sit on Index 0.** When the totem is removed, `Unit::SetMinion(apply=false)`
    despawns the guardians it summoned by reading only `Totem::GetSpell()`, which is `m_spells[0]`
    (`Totem.h:59`, `Unit.cpp:7745-7759`): a summon spell in any other slot leaves the guardian standing after the
    totem is gone (CORE-AUDIT-A A5). A totem's passive aura is cast from the same Index-0 spell, so a totem
    needs one or the other there (P0's pulse totem 300299 puts its passive 202761 on Index 0; the fire elemental
    totem 300298 puts the guardian summon 32982 there).

    Emitted like the other plain spell tables (`lib/spell_tables.py`'s `SPELL_TABLES`): a DELETE on the
    (CreatureID, Index) keys followed by the INSERT, diffed against the live table (base dump, every migration
    and pending file) so an unchanged rerun emits nothing. Overriding a stock row (15439's Index 0, say) is
    ordinary: the declared row replaces it. Dropping a declaration prunes only a row this tool emitted before;
    a hand-written row (the P0 spike's `rev_1792393868936008368.sql`) is neither pruned nor re-emitted, and
    removing one needs `remove_creature_spell()`. A declaration that overrode a stock row and is dropped later
    is reported ("prune: NOT removing ... the stock dump owns this key too") and the stock row is left as the
    declaration wrote it, the same as `procs_on()`. A spell that is neither declared in source nor a stock spell
    prints a WARNING (`lint.check_creature_spell_rows`).

    Limit inherited from the live-state reader (`trainer_state.load_table_rows` is a union of INSERTs and does not
    replay DELETEs): after the prune pass deletes a row this tool emitted (the declaration was dropped), re-declaring
    an identical row later is read as still live and is not re-emitted, so the slot stays empty. When iterating on a
    totem, change the spell or `verified_build` of the restored row, or restore it by hand."""
    _validate_creature_spell_slot("creature_spell", entry, index)
    spell_id = _spell_id_of(spell)
    if spell_id <= 0:
        raise ValueError(f"creature_spell({entry}, {index}, {spell_id}): the spell id must be positive")
    row = {
        "id": f"{entry}:{index}",
        "CreatureID": entry,
        "Index": index,
        "Spell": spell_id,
        "VerifiedBuild": verified_build,
    }
    _require_active().creature_template_spells.append(row)
    return row


def remove_creature_spell(entry: int, index: int) -> dict:
    """Declares a removal of the `creature_template_spell` row at (`entry`, `index`) - the counterpart to
    `creature_spell()`, for a row this tool never emitted (a stock totem's slot, or the P0 spike's hand-written
    rows: `remove_creature_spell(300298, 0)` and `remove_creature_spell(300299, 0)`). A key-exact DELETE, emitted
    once, with the same mechanics and checks as `untrain()`; a key that exists nowhere prints a WARNING. Declaring
    and removing the same key in one run raises."""
    _validate_creature_spell_slot("remove_creature_spell", entry, index)
    row = {"id": f"{entry}:{index}", "CreatureID": entry, "Index": index}
    _require_active().creature_spell_removals.append(row)
    return row


# --- Death Knight T1: rune costs, threat rows, creation data, class row, SkillLineAbility overrides -----------
# (.agents/plans/death-knight-rework/death-knight-rework.T1-HANDOFF.md)

# ObjectMgr::LoadPlayerInfo's own limits, mirrored so a typo fails at declaration time instead of being "ignored"
# by a boot-time LOG_ERROR. The playable race mask is the stock RaceMgr one (races 1-8, 10, 11).
PLAYABLE_RACES = frozenset({1, 2, 3, 4, 5, 6, 7, 8, 10, 11})
PLAYABLE_RACE_MASK = sum(1 << (race - 1) for race in PLAYABLE_RACES)  # 1791
PLAYABLE_CLASSES = frozenset({1, 2, 3, 4, 5, 6, 7, 8, 9, 11})
CLASSMASK_ALL_PLAYABLE = sum(1 << (cls - 1) for cls in PLAYABLE_CLASSES)  # 1535 (SharedDefines.h)
MAX_ACTION_BUTTONS = 144  # Player.h
MAX_SKILL_STEP = 16  # DBCStructure.h; ObjectMgr::LoadPlayerInfo skips a playercreateinfo_skills rank >= this
ACTION_BUTTON_TYPES = {0x00: "spell", 0x40: "macro", 0x80: "item"}  # Player.h ActionButtonType

# SpellRuneCost: how many runes of one type a plain (non-Death-Rune) cost can take, and Runic Power as the player
# reads it. More than two of one type can be paid only with Death Runes: widen deliberately.
RUNE_COUNT_MAX = 2
RUNIC_POWER_MAX = 100  # whole RP; the player's maximum is 100 (1000 stored)


def _plain_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def spell_rune_cost(
    cost_id: int, *, blood: int = 0, unholy: int = 0, frost: int = 0, runic_power: int = 0, comment: str = "",
) -> dict:
    """Declares a `spellrunecost_dbc` row (`SpellRuneCost.dbc`): the runes a rune ability costs and the Runic
    Power it generates. Reference it from a spell with `raw_overrides={'RuneCostID': cost_id}` (and
    `power_type=5`). Reuse a stock row when one already has the cost you want (Icy Touch's 241 is one Frost rune
    and 10 RP; `generate.py` warns when a declared row equals a stock one): this helper is for the combinations
    stock does not have (Marrowrend `spell_rune_cost(2600, frost=1, unholy=1, runic_power=20)`).

    **Column order.** The table is `ID, Blood, Unholy, Frost, RunicPower`, and `SpellRuneCostEntry::RuneCost[3]`
    is indexed by `RuneType` (`RUNE_BLOOD` 0, `RUNE_UNHOLY` 1, `RUNE_FROST` 2, Player.h; Spell.cpp CheckRuneCost
    / TakeRunePower), so the order is Blood, Unholy, Frost. The comment `0=blood, 1=frost, 2=unholy` at
    DBCStructure.h:1843 is wrong (stock: 241 Icy Touch = 0/0/1, 797 = 0/1/1). The keyword-only arguments keep the
    order from being transposed.

    **Units.** `runic_power` is whole Runic Power as the player reads it (10, 15, 20, 25) and is stored x10: the
    DBC value 100 is 10 RP (`TakeRunePower` adds `runePowerGain * Rate.RunicPower.Income`, Spell.cpp:5716-5718;
    the player's maximum is 1000).

    **When it applies.** The rune cost and the Runic Power gain only apply to a spell whose `PowerType` is 5 (RUNE):
    `CheckRuneCost` returns OK for any other (Spell.cpp:5605) and `TakePower` calls `TakeRunePower` only for
    `POWER_RUNE` (:5531). A `RuneCostID` that has no row is a free cast (:5621-5624, 5666-5668).

    `cost_id` must be inside `source/ids.yaml`'s `spellrunecost` block (stock ids top out at 2513). Raises on a rune
    count outside 0..2, a non-int or bool, `runic_power` outside 0..100, and an all-zero row (use `RuneCostID` 0 for
    a free cast). Both halves go out: the server overlay row and, merged over the stock file, the client
    `SpellRuneCost.dbc` in patch-Z. `comment` is for the reader only and is not emitted."""
    registry = _require_active()
    ids_cfg = _active_ids_cfg
    block = (ids_cfg or {}).get("spellrunecost")
    if not block:
        raise ValueError(
            f"spell_rune_cost({cost_id}, ...): needs source/ids.yaml's `spellrunecost` block - "
            f"pass ids_cfg through registry.load_class_file(path, ids_cfg=...) (generate.py already does)"
        )
    if not _plain_int(cost_id) or not block["start"] <= cost_id <= block["end"]:
        raise ValueError(
            f"spell_rune_cost({cost_id!r}, ...): id is outside source/ids.yaml's spellrunecost "
            f"reserved block ({block['start']}-{block['end']}) - stock SpellRuneCost ids must not be "
            f"overridden by accident; widen the block deliberately if you need more"
        )
    for name, value in (("blood", blood), ("unholy", unholy), ("frost", frost)):
        if not _plain_int(value) or not 0 <= value <= RUNE_COUNT_MAX:
            raise ValueError(
                f"spell_rune_cost({cost_id}, ...): {name} must be an int in 0..{RUNE_COUNT_MAX}, got {value!r} "
                f"(more than two runes of one type is payable only with Death Runes - widen "
                f"registry.RUNE_COUNT_MAX deliberately)"
            )
    if not _plain_int(runic_power) or not 0 <= runic_power <= RUNIC_POWER_MAX:
        raise ValueError(
            f"spell_rune_cost({cost_id}, ...): runic_power must be a whole int in 0..{RUNIC_POWER_MAX} "
            f"(Runic Power as the player reads it; stored x10), got {runic_power!r}"
        )
    if not (blood or unholy or frost or runic_power):
        raise ValueError(
            f"spell_rune_cost({cost_id}, ...): an all-zero row is a free cast - leave the spell's RuneCostID at 0 "
            f"instead of declaring a row"
        )
    row = {
        "id": cost_id, "ID": cost_id, "Blood": blood, "Unholy": unholy, "Frost": frost,
        "RunicPower": runic_power * 10, "comment": comment,
    }
    registry.spell_rune_costs.append(row)
    return row


def _strict_spell_id(caller: str, spell: model.Spell | int) -> int:
    """`spell`'s id, for the helpers that take either a declared `Spell` or a bare id: unlike `_spell_id_of` it does not
    coerce (`int('52212')` and `int(True)` would both slip through as ids), and it requires a positive id."""
    spell_id = spell.id if isinstance(spell, model.Spell) else spell
    if not _plain_int(spell_id) or spell_id <= 0:
        raise ValueError(f"{caller}({spell_id!r}, ...): the spell must be a declared Spell or a positive int id")
    return spell_id


def _validate_threat_number(spell_id: int, name: str, value) -> None:
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        raise ValueError(f"spell_threat({spell_id}, ...): {name} must be a number, got {value!r}")


def spell_threat(
    spell: model.Spell | int, flat_mod: int | None = None, pct_mod: float = 1.0, ap_pct_mod: float = 0.0,
) -> dict:
    """Declares a `spell_threat` row (`SpellMgr::LoadSpellThreats`, SpellMgr.cpp): the threat a spell generates,
    keyed by spell id. `flat_mod` is added to the threat (`NULL` keeps the engine's own: damage or healing done),
    `pct_mod` multiplies it (default 1) and `ap_pct_mod` adds a share of attack power.

    Why this exists: stock Death Knight threat lives in rows keyed by spell id (Chains of Ice 45524 flat 240,
    Death Grip 49576 110, Strangulate 49916 138, Lichborne 49039 110, Hungering Cold 51209 112, Death and Decay
    52212 pctMod 1.9, Scourge Strike 55090/55265/55270/55271 flat 51/63/98/120, Rune Strike 56815 pctMod 1.75).
    A rework that mints a new spell id for one of them silently loses its threat unless the row is declared for
    the new id. A declared stock key overrides that row. Blood Presence's own threat is a `MOD_THREAT` aura, not
    this table.

    `spell` is an id or a declared `Spell`; the loader logs "does not exist" and drops the row for an id that is
    neither (SpellMgr.cpp:2358-2362), so `generate.py` warns at build time (`lint.check_spell_threat_rows`).
    Remove a stock or hand-written row with `remove_spell_threat()`. Declaring and removing one key raises."""
    spell_id = _strict_spell_id("spell_threat", spell)
    if flat_mod is not None and not _plain_int(flat_mod):
        raise ValueError(f"spell_threat({spell_id}, ...): flat_mod must be an int or None, got {flat_mod!r}")
    _validate_threat_number(spell_id, "pct_mod", pct_mod)
    _validate_threat_number(spell_id, "ap_pct_mod", ap_pct_mod)
    if pct_mod < 0:
        raise ValueError(f"spell_threat({spell_id}, ...): pct_mod must be >= 0, got {pct_mod!r}")
    row = {
        "id": spell_id, "entry": spell_id, "flatMod": flat_mod, "pctMod": float(pct_mod),
        "apPctMod": float(ap_pct_mod),
    }
    _require_active().spell_threats.append(row)
    return row


def remove_spell_threat(spell: model.Spell | int) -> dict:
    """Declares a removal of the `spell_threat` row for `spell` - the counterpart to `spell_threat()`, for a stock
    or hand-written row this tool never emitted (the shaman precedent deleted 8056's row by hand,
    `2026_10_23_32.sql`). A key-exact DELETE on `entry`, emitted once, with the mechanics of `untrain()`; a key
    that exists nowhere prints a WARNING."""
    spell_id = _strict_spell_id("remove_spell_threat", spell)
    row = {"id": spell_id, "entry": spell_id}
    _require_active().spell_threat_removals.append(row)
    return row


def _validate_creation_masks(caller: str, ident: str, class_mask: int, race_mask: int) -> None:
    """The checks `ObjectMgr::LoadPlayerInfo` makes on playercreateinfo_cast_spell (ObjectMgr.cpp:4680-4690),
    applied to the skills table as well: the race mask is 0 (every race) or within the playable mask, the class mask
    is non-zero and within `CLASSMASK_ALL_PLAYABLE` (a helper that means "every class" should say so explicitly)."""
    if not _plain_int(race_mask) or race_mask < 0 or race_mask & ~PLAYABLE_RACE_MASK:
        raise ValueError(
            f"{caller}({ident}): race_mask {race_mask!r} must be 0 (every race) or a mask within the playable "
            f"races ({PLAYABLE_RACE_MASK}) - the loader ignores a row with a wrong race mask"
        )
    if not _plain_int(class_mask) or class_mask <= 0 or class_mask & ~CLASSMASK_ALL_PLAYABLE:
        raise ValueError(
            f"{caller}({ident}): class_mask {class_mask!r} must be a non-zero mask within the playable classes "
            f"({CLASSMASK_ALL_PLAYABLE}; class 10 is unused) - the loader ignores a row with a wrong class mask"
        )


def _validate_creation_action_key(caller: str, race: int, class_id: int, button: int) -> None:
    ident = f"{race!r}, {class_id!r}, {button!r}"
    if not _plain_int(race) or race not in PLAYABLE_RACES:
        raise ValueError(f"{caller}({ident}): race must be one of the playable races {sorted(PLAYABLE_RACES)}")
    if not _plain_int(class_id) or class_id not in PLAYABLE_CLASSES:
        raise ValueError(f"{caller}({ident}): class_id must be one of {sorted(PLAYABLE_CLASSES)} (class 10 is unused)")
    if not _plain_int(button) or not 0 <= button < MAX_ACTION_BUTTONS:
        raise ValueError(
            f"{caller}({ident}): button must be an int in 0..{MAX_ACTION_BUTTONS - 1} (MAX_ACTION_BUTTONS)"
        )


def creation_action(race: int, class_id: int, button: int, action: int, action_type: int = 0) -> dict:
    """Declares a `playercreateinfo_action` row: the action bar button `button` of a newly created `class_id`
    character of `race` holds `action` (a spell id when `action_type` is 0). Key `(race, class, button)`, the
    table's primary key. `race` is one playable race (1-8, 10, 11: a row per race, there is no mask here),
    `class_id` 1-11 except 10, `button` 0..143 (`MAX_ACTION_BUTTONS`), `action_type` one of 0 spell, 0x40 macro,
    0x80 item (`ActionButtonType`, Player.h). A spell action that is neither declared nor a stock spell prints a
    WARNING (`lint.check_creation_rows`).

    All three creation tables (`creation_action`, `creation_cast`, `creation_skill`) load once at boot
    (`ObjectMgr::LoadPlayerInfo`, not reloadable) and only affect characters created afterwards. They are
    ordinary declared tables: DELETE-then-INSERT on the key, diffed against the live rows (base dump, every
    migration and pending file), pruned when a declaration this tool emitted is dropped. A hand-written row
    (the P0 spike's) is neither pruned nor re-emitted; removing one needs `remove_creation_action()`.

    Reader note: the live-state reader is a union of INSERTs (`trainer_state.load_table_rows`) and does not replay
    an `UPDATE`, so a row a hand-written `UPDATE` changed (`2026_09_06_01.sql` re-points a priest button) reads as
    its original INSERT. A declaration that differs from that stale value is emitted and converges on the next run.
    The same blindness hides a hand-written DELETE: a declaration equal to the deleted row's INSERT reads as
    unchanged and renders nothing (change a value or re-add the row by hand)."""
    _validate_creation_action_key("creation_action", race, class_id, button)
    ident = f"{race}, {class_id}, {button}, {action!r}"
    if not _plain_int(action) or action < 0:
        raise ValueError(f"creation_action({ident}): action must be a non-negative int")
    if not _plain_int(action_type) or action_type not in ACTION_BUTTON_TYPES:
        raise ValueError(
            f"creation_action({ident}): action_type {action_type!r} must be one of "
            f"{', '.join(f'{hex(t)} {n}' for t, n in ACTION_BUTTON_TYPES.items())}"
        )
    row = {
        "id": f"{race}:{class_id}:{button}", "race": race, "class": class_id, "button": button, "action": action,
        "type": action_type,
    }
    _require_active().creation_actions.append(row)
    return row


def remove_creation_action(race: int, class_id: int, button: int) -> dict:
    """Declares a removal of the `playercreateinfo_action` row `(race, class_id, button)` - the counterpart to
    `creation_action()`, for a stock row (a Death Knight's Blood Presence button, say) this tool never emitted.
    A key-exact DELETE, emitted once; declaring and removing one key raises. New characters only; boot-only load."""
    _validate_creation_action_key("remove_creation_action", race, class_id, button)
    row = {"id": f"{race}:{class_id}:{button}", "race": race, "class": class_id, "button": button}
    _require_active().creation_action_removals.append(row)
    return row


def creation_cast(spell: model.Spell | int, class_mask: int, race_mask: int = 0, note: str = "") -> dict:
    """Declares a `playercreateinfo_cast_spell` row: a newly created character matching `race_mask` (0 = every
    race) and `class_mask` (a non-zero class mask) casts `spell` once at creation. `spell` is an id or a declared
    `Spell`; one that is neither declared nor stock prints a WARNING. `note` is the table's `note` column.

    **The table has no primary key.** The renderer's key-exact `DELETE ... (raceMask, classMask, spell)` removes
    every duplicate of that triple before the INSERT, which is what a declaration means. Masks are checked
    against the loader (ObjectMgr.cpp:4680-4690): the race mask is 0 or within the playable mask, the class mask
    is non-zero and within `CLASSMASK_ALL_PLAYABLE`. Loads once at boot; new characters only.
    See `creation_action()` for the shared mechanics and the reader note."""
    spell_id = _strict_spell_id("creation_cast", spell)
    ident = f"{spell_id!r}, {class_mask!r}, {race_mask!r}"
    _validate_creation_masks("creation_cast", ident, class_mask, race_mask)
    row = {
        "id": f"{race_mask}:{class_mask}:{spell_id}", "raceMask": race_mask, "classMask": class_mask,
        "spell": spell_id, "note": note or None,
    }
    _require_active().creation_casts.append(row)
    return row


def remove_creation_cast(spell: model.Spell | int, class_mask: int, race_mask: int = 0) -> dict:
    """Declares a removal of the `playercreateinfo_cast_spell` row `(race_mask, class_mask, spell)` - the
    counterpart to `creation_cast()`. A key-exact DELETE on a PK-less table, so every duplicate of the triple
    goes. Emitted once even when a hand-written file already deleted the row (the P0 spike's file deletes the
    Blood Presence cast `(0, 32, 48266)`): the extra DELETE matches nothing and is harmless. Declaring and
    removing one key raises."""
    spell_id = _strict_spell_id("remove_creation_cast", spell)
    ident = f"{spell_id!r}, {class_mask!r}, {race_mask!r}"
    _validate_creation_masks("remove_creation_cast", ident, class_mask, race_mask)
    row = {
        "id": f"{race_mask}:{class_mask}:{spell_id}", "raceMask": race_mask, "classMask": class_mask,
        "spell": spell_id,
    }
    _require_active().creation_cast_removals.append(row)
    return row


def creation_skill(skill: int, class_mask: int, race_mask: int = 0, rank: int = 0, comment: str = "") -> dict:
    """Declares a `playercreateinfo_skills` row: a newly created character matching `race_mask` (0 = every race)
    and `class_mask` starts with skill `skill` at `rank`. Key `(raceMask, classMask, skill)`, the table's primary
    key. Same mask checks, boot-only load and new-characters-only scope as `creation_cast()`. `rank` is 0..15
    (`MAX_SKILL_STEP`: the server skips a row at 16 or more). `comment` is the table's `comment` column; restate it
    when only changing `rank` on an existing key, or the rewritten row loses it."""
    ident = f"{skill!r}, {class_mask!r}, {race_mask!r}"
    if not _plain_int(skill) or not 0 < skill <= 0xFFFF:
        raise ValueError(f"creation_skill({ident}): skill must be a SkillLine.dbc id (1..65535)")
    if not _plain_int(rank) or not 0 <= rank < MAX_SKILL_STEP:
        raise ValueError(
            f"creation_skill({ident}): rank must be an int in 0..{MAX_SKILL_STEP - 1} (MAX_SKILL_STEP, "
            f"DBCStructure.h; the server skips a higher-rank row at boot), got {rank!r}"
        )
    _validate_creation_masks("creation_skill", ident, class_mask, race_mask)
    row = {
        "id": f"{race_mask}:{class_mask}:{skill}", "raceMask": race_mask, "classMask": class_mask, "skill": skill,
        "rank": rank, "comment": comment or None,
    }
    _require_active().creation_skills.append(row)
    return row


def remove_creation_skill(skill: int, class_mask: int, race_mask: int = 0) -> dict:
    """Declares a removal of the `playercreateinfo_skills` row `(race_mask, class_mask, skill)` - the counterpart
    to `creation_skill()`. The DK use: `remove_creation_skill(129, 32)` for the live row `(0, 32, 129, 4, 'Death
    Knight - First Aid')`, the only First Aid grant a new Death Knight gets. The key is exact, so the shared-mask
    rows (e.g. `(0, 35, 55)` Two-Handed Swords) are never touched. New characters only; boot-only load."""
    ident = f"{skill!r}, {class_mask!r}, {race_mask!r}"
    if not _plain_int(skill) or not 0 < skill <= 0xFFFF:
        raise ValueError(f"remove_creation_skill({ident}): skill must be a SkillLine.dbc id (1..65535)")
    _validate_creation_masks("remove_creation_skill", ident, class_mask, race_mask)
    row = {"id": f"{race_mask}:{class_mask}:{skill}", "raceMask": race_mask, "classMask": class_mask, "skill": skill}
    _require_active().creation_skill_removals.append(row)
    return row


class MissingStockFileError(RuntimeError):
    """A helper needs a stock client DBC that is not extracted on this checkout; `generate.py` prints an ERROR."""


# DBCStructure.h's ChrClassesEntry field names for the columns that differ from the SQL column name.
_CHRCLASS_FRIENDLY_COLUMNS = {
    "CinematicSequence": "CinematicSequenceID",
    "powerType": "DisplayPower",
    "spellfamily": "SpellClassSet",
    "expansion": "Required_Expansion",
}


def chr_class(class_id: int, **changed_columns) -> dict:
    """Declares a full-row override of `chrclasses_dbc`'s stock `class_id` row (`ChrClasses.dbc`): every column
    starts at the real stock value (`var/extractors/dbc/ChrClasses.dbc`) and `changed_columns` overwrites just the
    named ones. Accepts the SQL column name or `DBCStructure.h`'s field name for the four it exposes
    (`CinematicSequence` / `CinematicSequenceID`, `powerType` / `DisplayPower`, `spellfamily` / `SpellClassSet`,
    `expansion` / `Required_Expansion`). An overlay row replaces the WHOLE row (power type, `SpellClassSet`,
    `Required_Expansion`, names), which is why this starts from the stock row: hand SQL here is a trap, one
    wrong column breaks the class.

    The use: the race intro cinematic for Death Knights. `WorldSession::HandlePlayerLogin`
    (CharacterHandler.cpp:887-898) plays `ChrClasses.CinematicSequence` of the class if it is non-zero, else
    `ChrRaces.CinematicSequence` of the race. Only the DK class row has a class cinematic in 3.3.5, so
    `chr_class(6, CinematicSequenceID=0)` gives every new DK its race's intro, with no C++ and no client patch
    (the client plays what the server triggers - confirm in the DK0a playtest).

    Server-side only: no client patch is produced (a new class row is `lib.dsl.classes.new_chr_class()`).
    `class_id` must be a stock row; an unknown column raises `KeyError`. Without the stock file `generate.py`
    stops with an ERROR naming it."""
    stock_rows = _require_live("chrclasses_rows", "chr_class")
    if not stock_rows:
        raise MissingStockFileError(
            "chr_class(): the stock ChrClasses index is empty - var/extractors/dbc/ChrClasses.dbc is missing on "
            "this checkout. Copy it from the worldserver's DBC directory "
            "(ac-worldserver:/azerothcore/env/dist/data/dbc/ChrClasses.dbc) into var/extractors/dbc/."
        )
    stock = stock_rows.get(class_id)
    if stock is None:
        raise ValueError(
            f"chr_class({class_id}, ...): no stock ChrClasses row for id {class_id} ({len(stock_rows)} stock rows "
            f"are loaded, so this isn't a missing-extraction problem)"
        )
    row = dict(stock)
    unknown = [key for key in changed_columns if key not in _CHRCLASS_FRIENDLY_COLUMNS and key not in row]
    if unknown:
        raise KeyError(
            f"chr_class({class_id}): no such column(s): {', '.join(sorted(unknown))} - see "
            f"lib.dbcfmt.CHRCLASSES.columns for the real names, or _CHRCLASS_FRIENDLY_COLUMNS for the "
            f"DBCStructure.h aliases this accepts"
        )
    for key, value in changed_columns.items():
        column = _CHRCLASS_FRIENDLY_COLUMNS.get(key, key)
        if column == "ID":
            raise ValueError(f"chr_class({class_id}): the ID column is the key and cannot be changed")
        if isinstance(stock[column], str) != isinstance(value, str) or (
            not isinstance(value, str) and not _plain_int(value)
        ):
            raise ValueError(
                f"chr_class({class_id}): {column} must be {'a str' if isinstance(stock[column], str) else 'an int'}, "
                f"got {value!r}"
            )
        row[column] = value
    row["id"] = class_id
    _require_active().chr_classes.append(row)
    return row


# SkillLineAbility's typed names (model.SkillLineAbility / skill_line_ability()) -> the SQL column they build.
_SLA_TYPED_COLUMNS = {
    "skill_line": "SkillLine",
    "spell_id": "Spell",
    "class_mask": "ClassMask",
    "race_mask": "RaceMask",
    "min_skill_line_rank": "MinSkillLineRank",
    "acquire_method": "AcquireMethod",
    "superseded_by": "SupercededBySpell",
}


def override_skill_line_ability(sla_id: int, **changed_columns) -> model.SkillLineAbility:
    """Re-declares the STOCK `SkillLineAbility.dbc` row `sla_id` with only the named columns changed. The base is
    the stock client row, not a promoted one, so deleting a keyword later restores that column's stock value (a row
    only a migration added has no stock row and uses its live row) - e.g. `override_skill_line_ability(16231, acquire_method=0)` takes Icy Touch
    off the level-1 auto-learn list, and `override_skill_line_ability(19182, acquire_method=2, class_mask=32)`
    makes Heart Strike learn at level 1. Without it every column of the stock row has to be copied by hand
    (the P0 spike's `_stock_sla_unlearned`), which is error-prone.

    Accepts the typed names `skill_line_ability()` uses (`skill_line`, `spell_id`, `class_mask`, `race_mask`,
    `min_skill_line_rank`, `acquire_method`, `superseded_by`) and the raw SQL column names (`ExcludeRace`,
    `TrivialSkillLineRankHigh`, ...). An unknown name raises `KeyError`; an id that is not a live row raises
    `ValueError` (`retire_talent` wording); calling it without the live bundle raises `RuntimeError`. The entry it
    appends is exactly what `skill_line_ability()` builds for the final column values, with the untyped columns
    carried in `raw_overrides`, so the superseded-ranks "a declared row wins" path treats it like any declaration."""
    stock_rows = (_active_live_data or {}).get("skilllineability_stock_rows")
    live = None
    if stock_rows is not None:  # the stock row is the base, so dropping a keyword restores the stock value
        live = _require_live("skilllineability_stock_rows", "override_skill_line_ability").get(sla_id)
    if live is None:  # no stock row (a row only a migration added) or no stock bundle: the live row is the base
        live = _require_live("skilllineability_rows", "override_skill_line_ability").get(sla_id)
    if live is None:
        raise ValueError(
            f"override_skill_line_ability({sla_id}): no live SkillLineAbility.dbc row with that ID (base client "
            f"file plus promoted migrations) - only a stock or already-promoted row can be overridden"
        )
    row = dict(live)
    unknown = [key for key in changed_columns if key not in _SLA_TYPED_COLUMNS and key not in row]
    if unknown:
        raise KeyError(
            f"override_skill_line_ability({sla_id}): no such column(s): {', '.join(sorted(unknown))} - the typed "
            f"names are {', '.join(_SLA_TYPED_COLUMNS)}; the raw ones are lib.dbcfmt.SKILLLINEABILITY.columns"
        )
    for key, value in changed_columns.items():
        column = _SLA_TYPED_COLUMNS.get(key, key)
        if column == "ID":
            raise ValueError(f"override_skill_line_ability({sla_id}): the ID column is the key and cannot be changed")
        row[column] = value
    typed_sql = set(_SLA_TYPED_COLUMNS.values()) | {"ID"}
    return skill_line_ability(
        id=sla_id, skill_line=row["SkillLine"], spell_id=row["Spell"], class_mask=row["ClassMask"],
        race_mask=row["RaceMask"], min_skill_line_rank=row["MinSkillLineRank"], acquire_method=row["AcquireMethod"],
        superseded_by=row["SupercededBySpell"],
        raw_overrides={column: value for column, value in row.items() if column not in typed_sql},
    )


# DBCStructure.h's SkillLineEntry field names for the columns that differ from the SQL column name.
_SKILLLINE_FRIENDLY_COLUMNS = {
    "categoryId": "CategoryID",
    "spellIcon": "SpellIconID",
    "canLink": "CanLink",
}


def override_skill_line(skill_id: int, **changed_columns) -> dict:
    """Declares a full-row override of the stock `SkillLine.dbc` row `skill_id` (crafting rework C2): every column
    starts at the stock value (`var/extractors/dbc/SkillLine.dbc`) and `changed_columns` overwrites just the named
    ones, so dropping a keyword later restores the stock value and dropping the call prunes the overlay row. Accepts
    the SQL column names (`lib.dbcfmt.SKILLLINE.columns`) and `DBCStructure.h`'s `categoryId` / `spellIcon` /
    `canLink`. An overlay row replaces the WHOLE row (names, icon, CanLink), which is why this starts from the stock
    row rather than hand SQL.

    Both halves go out: the server `skillline_dbc` overlay (DBCStores.cpp LOAD_DBC(sSkillLineStore, ...)) and the
    row merged over the stock file into patch-Z's `SkillLine.dbc`, because the client groups its Skills tab by
    `CategoryID` and shows the Unlearn button for category 11 from its own copy.

    The use: `override_skill_line(186, CategoryID=SkillCategory.SECONDARY)` moves Mining out of the primary
    profession category, so `IsPrimaryProfessionSkill` (SpellMgr.cpp) no longer counts it against
    `MaxPrimaryTradeSkill`. `skill_id` must be a stock row; an unknown column raises `KeyError`, a non-int value or
    a changed ID `ValueError`. Without the stock file `generate.py` stops with an ERROR naming it."""
    stock_rows = _require_live("skillline_rows", "override_skill_line")
    if not stock_rows:
        raise MissingStockFileError(
            "override_skill_line(): the stock SkillLine index is empty - var/extractors/dbc/SkillLine.dbc is missing "
            "on this checkout. Copy it from the worldserver's DBC directory "
            "(ac-worldserver:/azerothcore/env/dist/data/dbc/SkillLine.dbc) into var/extractors/dbc/."
        )
    stock = stock_rows.get(skill_id)
    if stock is None:
        raise ValueError(
            f"override_skill_line({skill_id}, ...): no stock SkillLine row for id {skill_id} ({len(stock_rows)} stock "
            f"rows are loaded, so this isn't a missing-extraction problem)"
        )
    row = dict(stock)
    unknown = [key for key in changed_columns if key not in _SKILLLINE_FRIENDLY_COLUMNS and key not in row]
    if unknown:
        raise KeyError(
            f"override_skill_line({skill_id}): no such column(s): {', '.join(sorted(unknown))} - see "
            f"lib.dbcfmt.SKILLLINE.columns for the real names, or _SKILLLINE_FRIENDLY_COLUMNS for the DBCStructure.h "
            f"aliases this accepts"
        )
    for key, value in changed_columns.items():
        column = _SKILLLINE_FRIENDLY_COLUMNS.get(key, key)
        if column == "ID":
            raise ValueError(f"override_skill_line({skill_id}): the ID column is the key and cannot be changed")
        if isinstance(value, IntEnum):
            value = int(value)
        if isinstance(stock[column], str) != isinstance(value, str) or (
            not isinstance(value, str) and not _plain_int(value)
        ):
            raise ValueError(
                f"override_skill_line({skill_id}): {column} must be "
                f"{'a str' if isinstance(stock[column], str) else 'an int'}, got {value!r}"
            )
        row[column] = value
    row["id"] = skill_id
    _require_active().skill_lines.append(row)
    return row


# --- Hunter T1: existing-row edits that need live data (retire_talent, item_template) -------------------


def _require_live(key: str, helper: str):
    if _active_live_data is None or _active_live_data.get(key) is None:
        raise RuntimeError(
            f"{helper}() needs the live {key.replace('_', ' ')} - pass them through "
            f"registry.load_class_file(path, live_data={{...}}) / load_classes_dir(dir_path, live_data={{...}}) "
            f"(generate.py already does)."
        )
    value = _active_live_data[key]
    if callable(value):  # a lazily loaded bundle entry (spell_tables.dsl_live_data): load once, on first use
        value = _active_live_data[key] = value()
    return value


# The Talent.dbc tab every retired talent moves to (source/ids.yaml's `talenttab` block starts here).
# A real tab whose ClassMask and PetTalentMask are 0: every core path and every mod-playerbots path that
# walks Talent.dbc rows skips it, and the client never shows a tab that matches no class and no pet type.
# TabID 0 would not do - mod-playerbots' InitPetTalents dereferences the tab without a null check.
RETIRED_TAB_ID = 60800


class MissingRetiredTabError(ValueError):
    """`retire_talent()` was called but nothing declares the holding tab `RETIRED_TAB_ID`."""


def retire_talent(talent_id: int) -> None:
    """Moves a stock talent out of its tree without deleting the row: the live row re-emitted with
    `TabID` = `RETIRED_TAB_ID` (the holding tab, declared once by the hunter package's
    `hunter_retired_tab.py`), `TierID`/`ColumnIndex` 0, every `SpellRank_n` 0, `PrereqTalent_n`/`PrereqRank_n`
    0, `CategoryMask_n` 0 and `Flags` 0. `RequiredSpellID` and any other column keep their live value.

    Clearing the ranks matters, not just the tab: a talent whose rank spell is also a pet ability (61684
    Dash, 53478 Last Stand, 53490 Bullheaded) comes back as a SkillLineAbility spell, and while a Talent
    row still names it `Pet::GetTalentSpellCost` charges a talent point for it.

    Errors when `talent_id` is not a live row (base client Talent.dbc plus promoted migrations). The
    holding tab is checked at build time, by `check_retired_talent_tab()` - the loader order does not let
    this call see a sibling file's `tab()`."""
    live = _require_live("talent_rows", "retire_talent").get(talent_id)
    if live is None:
        raise ValueError(
            f"retire_talent({talent_id}): no live Talent.dbc row with that ID (base client file plus "
            f"promoted migrations) - only a stock or already-promoted talent can be retired"
        )
    zeroed = {
        column: 0 for column in live
        if column.startswith(("SpellRank_", "PrereqTalent_", "PrereqRank_", "CategoryMask_"))
    }
    entry = model.Talent(
        id=talent_id, tab_id=RETIRED_TAB_ID, tier=0, column=0,
        raw_overrides={**zeroed, "RequiredSpellID": live.get("RequiredSpellID", 0)},
    ).to_entry()
    registry = _require_active()
    registry.talents.append(entry)
    registry.retired_talents.append({"id": talent_id})


def check_retired_talent_tab(dsl_classes: dict[str, list[dict]]) -> None:
    """Raises `MissingRetiredTabError` when a `retire_talent()` call was merged in but no `tab()` with
    `RETIRED_TAB_ID` was. `generate.py` calls it once everything is merged (class files, npcs, world)."""
    if dsl_classes.get("retired_talents") and RETIRED_TAB_ID not in {t["id"] for t in dsl_classes.get("tabs", [])}:
        raise MissingRetiredTabError(
            f"retire_talent() was called for talent(s) {[r['id'] for r in dsl_classes['retired_talents']]} but no "
            f"tab(id={RETIRED_TAB_ID}) declares the holding tab - declare it once (source/classes/hunter/"
            f"hunter_retired_tab.py)"
        )


def retire_pet_spell(spell, families=None, shared_lines=False) -> None:
    """Takes a stock pet ability away from pets (hunter-rework SHARED §C7.8): `spell` (an id or a declared
    `Spell`) stops being taught to pets by the two server tables that teach it, and the data that lets it
    come back is stripped.

    Registers only the *declaration*; `generate.py` resolves it against the stock data
    (`lib/superseded_ranks.py`'s `retired_skilllineability_overrides` / `spell_data_strips`):
      1. `AcquireMethod 0` on every stock SkillLineAbility row that teaches `spell` on a pet skill line
         (270 and every `CreatureFamily.dbc` skill line), or - with `families` (CreatureFamily ids, the
         values of `creature_template.family`) - only on those families' own skill lines. A line some other
         family also uses (the shared 270) cannot be retired for one family; that row is reported and left -
         unless `shared_lines=True`, which retires those shared rows for every family while step 2 below stays
         scoped to `families` (PET §4.6's Cower 13012: a 270-only row, retired with the strip on the
         non-Ferocity families only; the Ferocity families' pets then still have the spell as a default, but
         nothing teaches it). Ignored with `families=None`. A shared row declared in source with
         `skill_line_ability()` is left to that declaration, without the warning.
      2. The spell is stripped from the `CreatureSpellData` record of every creature of those families
         (`creature_template.family` -> `PetSpellDataId`). Without it `LoadPetDefaultSpells_helper` keeps
         the spell as a *default* once it leaves the family's level-up set, and
         `Pet::InitLevelupSpellsForLevel` teaches it again (pet-stale-ranks review B1).
      3. Both go through the pet-stale-ranks override path, one row per record (superseded rank -> survivor
         first, then this strip). A declared `skill_line_ability()` with the same id still wins, with the
         existing WARNING.

    This never touches Talent.dbc: a pet talent whose rank spell is retired here also needs
    `retire_talent()`."""
    spell_id = int(getattr(spell, "id", spell))
    wanted = None if families is None else tuple(sorted({int(f) for f in families}))
    if wanted is not None and not wanted:
        raise ValueError(f"retire_pet_spell({spell_id}, families=[]): an empty family list retires nothing - "
                         f"pass None for every family")
    shared = bool(shared_lines) and wanted is not None
    _require_active().pet_spell_retirements.append({
        "id": f"{spell_id}:{','.join(map(str, wanted)) if wanted else '*'}{'+shared' if shared else ''}",
        "spell_id": spell_id, "families": wanted, "shared_lines": shared,
    })


def live_item_templates() -> dict[int, dict]:
    """The live `item_template` rows by entry, for a source file that selects items by their live
    columns (source/world/ranged_weapons.py picks every Bow/Gun/Crossbow by `class`/`subclass`).
    Read-only: don't mutate the rows."""
    return _require_live("item_template_rows", "live_item_templates")


def item_template(entry: int, **columns) -> dict:
    """Edits columns of an **existing** `item_template` row (the stock quivers' class, the ranged weapons'
    `ammo_type`): `entry` must already exist (base dump plus migrations), otherwise it raises - a new
    item is `source/items.csv` plus a hand-written row, not this. `class` is a Python keyword, so a caller
    passes `**{"class": 1, "subclass": 0, "BagFamily": 0}`.

    Builds the full row like `creature_template()`: a column you pass explicitly, else the entry's live
    value, else the schema DEFAULT; an unknown column name raises `KeyError`. It is emitted as a column-limited
    `UPDATE ... SET ... WHERE entry IN (...)` (`item_template` is on the SQL linter's do-not-delete list), naming
    **only the columns you passed** (`lib.sql_out.render_update_block`, via the row's `_update_columns`), so a column
    you left alone is never rewritten from the replayed live row - another migration or a module's runtime SQL
    can have changed it since.

    Never pruned: a declaration dropped from source is reported, not undone (see
    `lib/spell_tables.py`'s `ITEM_TABLES`/`render_item_retirement_report`). The row is also the
    `check_item_dbc_consistency` / `check_ranged_ammo_type` lints' input."""
    all_columns = _require_live("item_template_columns", "item_template")
    schema_defaults = _require_live("item_template_defaults", "item_template")
    live_row = _require_live("item_template_rows", "item_template").get(entry)
    if live_row is None:
        raise ValueError(
            f"item_template({entry}, ...): no live item_template row with that entry (base dump plus "
            f"migrations) - this helper only edits an existing item"
        )
    unknown = [c for c in columns if c not in all_columns]
    if unknown:
        raise KeyError(
            f"item_template({entry}): no such column(s): {', '.join(sorted(unknown))} - see "
            f"data/sql/base/db_world/item_template.sql's CREATE TABLE for the real names"
        )
    row: dict = {}
    for column in all_columns:
        if column == "entry":
            continue
        if column in columns:
            row[column] = columns[column]
        elif column in live_row:
            row[column] = live_row[column]
        else:
            row[column] = schema_defaults.get(column)
    row["entry"] = entry
    row["id"] = entry
    row["_update_columns"] = tuple(columns)
    _require_active().item_templates.append(row)
    return row



# SPELL_ATTR0_PASSIVE (src/server/shared/SharedDefines.h) - "Spell is
# automatically cast on self by core", never player-cast from a Spellbook.
_SPELL_ATTR0_PASSIVE = 0x00000040


def looks_player_castable(rank: model.Spell) -> bool:
    """Heuristic for "would a player ever see this in their Spellbook": not
    marked passive, and has *some* real sign of being actively cast - a real
    cast time, cooldown (plain or category), or mana cost. Public (not
    `_`-prefixed) because `split_class_file.py` reuses it as the same
    castable/trigger-only split rule `granted_by_talent()` already uses for
    its own player_castable validation - one heuristic, not two
    independently-maintained ones.

    Originally checked only `cast_time_ms`/`cooldown_ms` - wrong for a
    surprisingly large, common class of real player spells: an instant,
    off-GCD-cooldown or free-cast active spell legitimately has both at 0
    (e.g. Frost Nova's actual cooldown lives in `category_cooldown_ms`, not
    `cooldown_ms`; Arcane Intellect/Frost Armor/Mage Armor/... are instant,
    no-cooldown buffs whose only "this is really cast, not a passive/proc"
    signal is a real `mana_cost_pct`). Found via `split_class_file.py`
    misfiling ~40 real Mage spells (Blizzard, Frost Nova, Blink, Counterspell,
    Arcane Missiles, the armor buffs, ...) into `mage_trigger_spells.py` -
    every one had `cast_time_ms=cooldown_ms=0` but a real `mana_cost_pct` or
    `category_cooldown_ms`. Checking all of `cast_time_ms`/`cooldown_ms`/
    `category_cooldown_ms`/`mana_cost`/`mana_cost_pct` fixes every one of
    those with no observed false positive (every genuinely trigger-only
    spell checked - e.g. Arcane Blast's own debuff, 36032 - has all five at
    0), but a truly free *and* off-any-cooldown-category active spell (rare)
    could still slip through undetected as "doesn't look castable" - same
    "heuristic, not proof" caveat this function always had."""
    if (rank.attributes or 0) & _SPELL_ATTR0_PASSIVE:
        return False
    return bool(
        rank.cast_time_ms or rank.cooldown_ms or rank.category_cooldown_ms
        or rank.mana_cost or rank.mana_cost_pct
    )


def _is_custom_spell_id(spell_id: int) -> int:
    if _active_ids_cfg is None:
        raise RuntimeError(
            "granted_by_talent() needs ids_cfg to tell a brand-new custom spell ID apart from a "
            "reused stock one - pass it through registry.load_class_file(path, ids_cfg=...) / "
            "load_classes_dir(dir_path, ids_cfg=...) (generate.py already does)."
        )
    r = _active_ids_cfg["spell"]
    return r["start"] <= spell_id <= r["end"]


def _bundle_skill_line_ability(
    rank: model.Spell,
    tab: model.TalentTab,
    player_castable: bool | None,
    skill_line_ability_id: int | None,
) -> None:
    if not _is_custom_spell_id(rank.id):
        # Reused stock ID - already has a real SkillLineAbility row shipped in Blizzard's own
        # data, see apps/dbc-tools/README.md's "Pulling existing data in" section. Nothing to do
        # regardless of player_castable's value.
        return
    if player_castable is None:
        if looks_player_castable(rank):
            raise MissingSkillLineAbilityError(
                f"talent rank {rank.id} ({rank.name!r}) has a real cast_time_ms/cooldown_ms and "
                f"isn't marked passive, but the granted_by_talent() call that grants it never "
                f"said player_castable=True or False."
            )
        return  # doesn't look player-castable and wasn't marked either way - fine (e.g. Icicles)
    if not player_castable:
        return
    if tab.skill_line is None:
        raise ValueError(
            f"granted_by_talent for spell {rank.id} ({rank.name!r}): tab {tab.name!r} "
            f"(id {tab.id}) has no skill_line set, but player_castable=True needs one to derive "
            f"a SkillLineAbility row - see TalentTab.skill_line's docstring."
        )
    if skill_line_ability_id is None:
        raise ValueError(
            f"granted_by_talent for spell {rank.id} ({rank.name!r}): player_castable=True needs "
            f"a matching entry in skill_line_ability_ids (mint the next ID from "
            f"source/ids.yaml's skilllineability block, 30400-30499 - see "
            f"docs/archive/skilllineability-handoff.md)."
        )
    skill_line_ability(
        id=skill_line_ability_id,
        skill_line=tab.skill_line,
        spell_id=rank.id,
        class_mask=tab.class_mask,
    )


def granted_by_talent(
    id: int,
    tab: model.TalentTab,
    tier: int,
    column: int,
    ranks: list[model.Spell | int],
    player_castable: bool | None = None,
    skill_line_ability_ids: list[int | None] | None = None,
    depends_on: dict | None = None,
    flags: int = 0,
    raw_overrides: dict | None = None,
) -> model.Talent:
    """The bundling helper from spell-source-dsl.PLAN.md's Phase 2: declares
    a `Talent` row AND (for a brand-new custom spell ID) its
    `SkillLineAbility` row from one call, instead of the two independently-
    maintained lists `source/talents/*.yaml` has today - see the plan's
    "Problem this solves" for the exact bug shape this replaces (a talent
    granting a new spell ID with no matching SkillLineAbility entry, which
    silently defaults that spell to the Spellbook's "General" tab instead of
    the class's own).

    `ranks` is normally the real `Spell` objects returned by `spell(...)` -
    one per rank, low to high - so this can inspect each rank's own
    `cast_time_ms`/`cooldown_ms`/`attributes` to tell "hidden triggered
    effect" (e.g. Icicles) from "a player casts this from their Spellbook"
    apart. **A bare `int` is also accepted**, for a rank that's a pre-
    existing stock spell ID with no `Spell()` declaration of its own in this
    file (real example found migrating Mage's talents in Phase 4: a handful
    of low-rank stock IDs used only as an old talent rank, never pulled into
    source at all) - safe by construction, since a *custom* ID can only ever
    exist via a `Spell()` call somewhere in this pipeline (that's the only
    way a `spell_dbc` row gets emitted), so a bare int can never secretly be
    one; bundling is skipped for it entirely, the same as a stock `Spell`
    object would get from `_is_custom_spell_id`.

    `player_castable`: `True` derives a `SkillLineAbility` row for every
    rank that's a brand-new custom ID (a reused stock ID already has a real
    one from Blizzard's own data - see `apps/dbc-tools/README.md`). `False`
    means "never player-cast, no row needed" (a hidden triggered buff).
    Leaving it `None` is only allowed when every rank's own `cast_time_ms`/
    `cooldown_ms`/passive-`Attributes` bit makes the answer unambiguous -
    otherwise this raises `MissingSkillLineAbilityError` rather than
    guessing, which is the whole point (see the plan).

    `skill_line_ability_ids`: one entry per rank (`None` for ranks that
    don't need one), required wherever `player_castable=True` derives a row
    for a custom ID - IDs aren't auto-minted (see the plan's "Open
    questions"), so pick the next one from `source/ids.yaml`'s
    `skilllineability` block same as today.
    """
    rank_ids = [r.id if isinstance(r, model.Spell) else r for r in ranks]
    t = talent(
        id=id,
        tab_id=tab.id,
        tier=tier,
        column=column,
        rank_spell_ids=rank_ids,
        depends_on=depends_on,
        flags=flags,
        raw_overrides=raw_overrides,
    )
    sla_ids = skill_line_ability_ids or [None] * len(ranks)
    if len(sla_ids) != len(ranks):
        raise ValueError(
            f"granted_by_talent for talent {id}: skill_line_ability_ids has "
            f"{len(sla_ids)} entries but ranks has {len(ranks)} - pass one per rank "
            f"(None for a rank that doesn't need one)."
        )
    for rank, sla_id in zip(ranks, sla_ids):
        if isinstance(rank, model.Spell):
            _bundle_skill_line_ability(rank, tab, player_castable, sla_id)
        # else: a bare-int rank is always a pre-existing stock ID - see the docstring above for
        # why that's safe to skip outright, with no _is_custom_spell_id check even needed.
    return t


def _exec_fresh_module(mod_name: str, path: Path, package: str | None = None):
    """Builds and executes a module from `path` under `mod_name`, always
    compiling the current on-disk source - deliberately bypassing
    `spec.loader.exec_module()`'s normal `__pycache__/*.pyc` staleness check
    (mtime+size), which only invalidates the cache when either changed. Two
    loads of the *same path* within one process with an edit that happens to
    keep both identical (same second, same byte length - a real way to hit
    this: a test, or any tool, rewriting a class file and immediately
    reloading it) would otherwise silently serve the previous run's stale
    compiled code. `sys.modules[mod_name]` is set before exec'ing (as
    `importlib` itself always does) so a relative import from within this
    module's own source can find it, and so a *nested* relative import that
    pulls in a sibling module before we get to it in our own loop still ends
    up registered the same way."""
    spec = importlib.util.spec_from_file_location(mod_name, path)
    if spec is None:
        raise ImportError(f"could not load DSL class file: {path}")
    module = importlib.util.module_from_spec(spec)
    if package is not None:
        module.__package__ = package
    sys.modules[mod_name] = module
    source = path.read_text(encoding="utf-8")
    code = compile(source, str(path), "exec")
    exec(code, module.__dict__)
    return module


def _collect_var_names(module, registry: Registry) -> None:
    """P2b: fills `registry.spell_var_names`/`creature_var_names` from the already-executed
    `module`'s own top-level namespace - `shadow_bolt_686 = spell(id=686, ...)` binds the real
    `model.Spell` object to that name, so `vars(module)` is the ground truth for "what did the
    author call this", no AST parsing needed. `spell()` returns the `Spell` object itself (matched
    here by `isinstance` + `.id`); `creature_template()` returns the *exact same dict* it already
    appended to `registry.creature_templates` (matched by identity, since a dict has no type to
    `isinstance`-check and no stable field this function should assume - `id(obj)` against that
    list is exact and needs no guessing). `talent()`'s own `Talent.dbc` row id is deliberately not
    collected - see `lib/header_gen.py`'s module docstring for why a script never wants that id at
    all (it wants a specific rank's spell id, already covered by the spell-id case above)."""
    creature_row_ids = {id(row): row["entry"] for row in registry.creature_templates}
    for name, obj in vars(module).items():
        if name.startswith("_"):
            continue
        if isinstance(obj, model.Spell):
            registry.spell_var_names.setdefault(obj.id, name)
        elif isinstance(obj, dict) and id(obj) in creature_row_ids:
            registry.creature_var_names.setdefault(creature_row_ids[id(obj)], name)


def load_class_file(
    path: Path, ids_cfg: dict | None = None, trainer_index=None,
    existing_group_ids: set[int] | None = None, shapeshift_index: dict | None = None,
    existing_creature_rows: dict[int, dict] | None = None, creature_columns: tuple[str, ...] | None = None,
    creature_defaults: dict[str, object] | None = None, live_data: dict | None = None,
) -> Registry:
    """Imports one `source/classes/<class>.py` file fresh and returns
    everything it registered via `spell()`/`talent()`/`tab()`/
    `skill_line_ability()`/`granted_by_talent()`/`trained_by()`. Each call
    gets a distinct module name (`dsl_class_<stem>`) so loading two files
    with the same basename in different directories can't collide in
    `sys.modules`.

    `ids_cfg` (the parsed `source/ids.yaml`) is only needed if the file
    calls `granted_by_talent()` - see `_is_custom_spell_id` - or
    `spell_group()`/`spell_group_rule()` - see `_validate_group_id`.
    `trainer_index` (a `lib.trainer_state.TrainerIndex` - accepted duck-typed
    here, not imported, so this package stays dependency-free of the rest of
    `lib/`) is only needed if the file calls `trained_by()` - see
    `_require_trainer_index`. `existing_group_ids` (a plain `set[int]`, same
    duck-typed reasoning) is only needed for `spell_group()`/
    `spell_group_rule()` - see `_require_group_ids`. `shapeshift_index` (a
    plain `dict[int, dict]`) is only needed for `shapeshift_form()` - see
    `_require_shapeshift_index`. `existing_creature_rows`/`creature_columns`/
    `creature_defaults` are only needed for `creature_template()` - see
    `_require_creature_ids`/`_require_creature_columns`/`_require_creature_defaults`. `live_data`
    (see `_active_live_data`) is only needed for `retire_talent()`/`item_template()` - see
    `_require_live`."""
    global _active, _active_ids_cfg, _active_trainer_index, _active_group_ids, _active_shapeshift_index
    global _active_creature_rows, _active_creature_columns, _active_creature_defaults, _active_live_data
    registry = Registry()
    _active = registry
    _active_ids_cfg = ids_cfg
    _active_trainer_index = trainer_index
    _active_group_ids = existing_group_ids
    _active_shapeshift_index = shapeshift_index
    _active_creature_rows = existing_creature_rows
    _active_creature_columns = creature_columns
    _active_creature_defaults = creature_defaults
    _active_live_data = live_data
    mod_name = f"dsl_class_{path.stem}"
    try:
        module = _exec_fresh_module(mod_name, path)
        _collect_var_names(module, registry)
    finally:
        _active = None
        _active_ids_cfg = None
        _active_trainer_index = None
        _active_group_ids = None
        _active_shapeshift_index = None
        _active_creature_rows = None
        _active_creature_columns = None
        _active_creature_defaults = None
        _active_live_data = None
        sys.modules.pop(mod_name, None)
    return registry


def load_class_package(
    dir_path: Path, ids_cfg: dict | None = None, trainer_index=None,
    existing_group_ids: set[int] | None = None, shapeshift_index: dict | None = None,
    existing_creature_rows: dict[int, dict] | None = None, creature_columns: tuple[str, ...] | None = None,
    creature_defaults: dict[str, object] | None = None, live_data: dict | None = None,
) -> Registry:
    """Imports every `*.py` file inside `dir_path` (a `source/classes/<class>/`
    directory - the multi-file layout, one class split across e.g.
    `<class>_spells.py`/`<class>_trigger_spells.py`/`<class>_talents.py`
    instead of one `<class>.py`) as a single real Python package, so a file
    can `from .sibling_module import some_var` to reference a spell/tab
    declared in a different file of the same class - standard Python import
    resolution (not a custom reordering pass) is what lets
    `<class>_talents.py` reference a spell from `<class>_spells.py`
    regardless of which file happens to be read first, and lets a spell in
    `<class>_spells.py` reference a `trigger_spell` target declared in
    `<class>_trigger_spells.py` even though (unlike a same-file reference)
    there's no "must be declared earlier" ordering constraint at all - the
    import statement itself pulls the target module in and runs it first.

    The package is synthetic (its name isn't meaningful, doesn't need to
    match anything on `sys.path`) and always registered under a fresh,
    counter-suffixed name so calling this twice in one process (tests,
    `verify_dsl_migration.py`'s dual load, ...) never hits a stale cached
    module - `sys.modules` entries this call adds are removed again in
    `finally`, same "always fresh" contract `load_class_file` already has for
    the single-file case. Files starting with `_` are skipped, same
    convention as `load_classes_dir`."""
    global _active, _active_ids_cfg, _active_trainer_index, _active_group_ids, _active_shapeshift_index
    global _active_creature_rows, _active_creature_columns, _active_creature_defaults, _active_live_data
    pkg_name = f"dsl_classpkg_{dir_path.name}_{next(_package_load_counter)}"
    pkg_spec = importlib.util.spec_from_loader(pkg_name, loader=None, is_package=True)
    pkg_module = importlib.util.module_from_spec(pkg_spec)
    pkg_module.__path__ = [str(dir_path)]
    registry = Registry()
    _active = registry
    _active_ids_cfg = ids_cfg
    _active_trainer_index = trainer_index
    _active_group_ids = existing_group_ids
    _active_shapeshift_index = shapeshift_index
    _active_creature_rows = existing_creature_rows
    _active_creature_columns = creature_columns
    _active_creature_defaults = creature_defaults
    _active_live_data = live_data
    sys.modules[pkg_name] = pkg_module
    # A sibling's own `from .other import x` is resolved by Python's *standard* import
    # machinery (not our `_exec_fresh_module`, which only covers the files this loop reaches
    # directly) - it goes through the normal `.pyc`-caching `SourceFileLoader`, so it needs the
    # same "always fresh" guarantee applied at the interpreter level for this call's duration,
    # not just per-file. See `_exec_fresh_module`'s docstring for the exact staleness scenario
    # this closes (same mtime + same byte length between two loads in one process).
    dont_write_bytecode, sys.dont_write_bytecode = sys.dont_write_bytecode, True
    try:
        for path in sorted(dir_path.glob("*.py")):
            if path.name.startswith("_"):
                continue
            mod_name = f"{pkg_name}.{path.stem}"
            if mod_name in sys.modules:
                # A sibling file's own relative import already pulled this one in - still need
                # its namespace for _collect_var_names (P2b), just not a second exec.
                _collect_var_names(sys.modules[mod_name], registry)
                continue
            module = _exec_fresh_module(mod_name, path, package=pkg_name)
            _collect_var_names(module, registry)
    finally:
        sys.dont_write_bytecode = dont_write_bytecode
        _active = None
        _active_ids_cfg = None
        _active_trainer_index = None
        _active_group_ids = None
        _active_shapeshift_index = None
        _active_creature_rows = None
        _active_creature_columns = None
        _active_creature_defaults = None
        _active_live_data = None
        # Remove every module this call put in sys.modules - not just the ones our own loop
        # inserted directly, but also any sibling pulled in by another file's own relative
        # import (that insertion happens inside `exec`, via Python's normal import machinery,
        # not through a line of ours we could have tracked in a list) - a prefix sweep catches
        # both uniformly, and is safe because `pkg_name` is fresh-per-call (see docstring).
        for name in [n for n in sys.modules if n == pkg_name or n.startswith(pkg_name + ".")]:
            sys.modules.pop(name, None)
    return registry


def load_classes_dir(
    dir_path: Path, ids_cfg: dict | None = None, trainer_index=None,
    existing_group_ids: set[int] | None = None, shapeshift_index: dict | None = None,
    existing_creature_rows: dict[int, dict] | None = None, creature_columns: tuple[str, ...] | None = None,
    creature_defaults: dict[str, object] | None = None, live_data: dict | None = None,
    only: str | None = None,
) -> dict[str, list[dict]]:
    """Merge every `source/classes/*` entry's registered spells/talents/
    tabs/skill_line_abilities/trainer_spells into one dict, in sorted-name
    order - same shape and merge-order convention as
    `lib.source.load_spells_csv`/`load_talents_yaml`, so `generate.py` can
    concatenate this output with theirs. A missing directory (no class has
    been migrated to the DSL yet) returns all-empty lists rather than
    erroring - this is a dual-support transition, not a hard requirement
    that the directory exist.

    Each entry is either a single `<class>.py` file (loaded via
    `load_class_file` - the original, one-file-per-class layout) or a
    `<class>/` subdirectory (loaded via `load_class_package` - the
    multi-file layout, one class split across several files). Both are
    supported side by side so a class can be split into a directory whenever
    that's next worth doing, same incremental-migration philosophy as the
    plan's Phase 4/5. Entries whose name starts with `_` are skipped
    (reserved for future shared helpers/examples, not class declarations -
    `Registry.spells` etc. would otherwise pick them up as a fifth
    "class").

    `ids_cfg`/`trainer_index`/`existing_group_ids`/`shapeshift_index`/
    `existing_creature_rows`/`creature_columns`/`creature_defaults` are passed
    straight through to every `load_class_file`/`load_class_package`
    call - see their docstrings.

    `only` loads just the entry with that name (`"warrior"` for `warrior.py` or the `warrior/` package) and nothing
    else, for `generate.py --check --class`; the cross-class duplicate-id checks below then see one class only."""
    merged: dict[str, list[dict]] = {key: [] for key in MERGE_KEYS}
    # P2b: {id: var_name}, merged across every class - see _collect_var_names(). Not part of
    # MERGE_KEYS (dicts, not lists); ids are already unique by construction (DuplicateIdError
    # would have fired on the matching spells/creature_templates entry first).
    merged["spell_var_names"] = {}
    merged["creature_var_names"] = {}
    if not dir_path.is_dir():
        return merged
    seen: dict[str, dict[object, str]] = {key: {} for key in MERGE_KEYS}
    entries = [p for p in dir_path.iterdir() if not p.name.startswith("_")]
    entries = [p for p in entries if p.is_dir() or p.suffix == ".py"]
    if only is not None:
        entries = [p for p in entries if p.stem == only]
    for path in sorted(entries, key=lambda p: p.name):
        kwargs = dict(
            ids_cfg=ids_cfg, trainer_index=trainer_index,
            existing_group_ids=existing_group_ids, shapeshift_index=shapeshift_index,
            existing_creature_rows=existing_creature_rows, creature_columns=creature_columns,
            creature_defaults=creature_defaults, live_data=live_data,
        )
        if path.is_dir():
            registry = load_class_package(path, **kwargs)
        else:
            registry = load_class_file(path, **kwargs)
        class_name = path.stem  # "warlock" for warlock.py or the warlock/ package directory
        for key in MERGE_KEYS:
            for entry in getattr(registry, key):
                # `_dedup_id` is the escape hatch for a table whose real SQL column is itself
                # called `id` (spell_group/spell_group's own leave_ counterpart) - see
                # spell_group()'s docstring for why entry["id"] can't double as the dedup key
                # there the way it does for every other table.
                dedup_id = entry.get("_dedup_id", entry.get("id"))
                if dedup_id in seen[key]:
                    raise DuplicateIdError(
                        f"{key} entry {dedup_id!r} appears in both "
                        f"{seen[key][dedup_id]!r} and {path.name!r}"
                    )
                seen[key][dedup_id] = path.name
                # Bookkeeping only (never a real column) - lib.potency_sheet groups the generated
                # docs/potency/<class>.md sheet by this. Harmless for every other consumer: SQL
                # emission only ever reads the columns a TableSpec/build_*_row names explicitly.
                entry.setdefault("_source_class", class_name)
                merged[key].append(entry)
        merged["spell_var_names"].update(registry.spell_var_names)
        merged["creature_var_names"].update(registry.creature_var_names)
    return merged
