"""
Dungeon sets (item variants, Haunted set track, 2026-11-06): item sets and their bonuses, set tokens, and the vendors
that trade a token for a set piece, declared with `lib/dsl/sets.py` in source/items/.

**Item sets.** One `ItemSet.dbc` row per `item_set()`: the server overlay `itemset_dbc` (DBCStores.cpp:
`LOAD_DBC(sItemSetStore, "ItemSet.dbc", "itemset_dbc")`; ObjectMgr zeroes an `item_template.itemset` it cannot find,
so the row must be live before the item rows name it) and the same row in patch-Z, which the client's set tooltip
reads (name, item list, bonus spells and thresholds). A stock set (181-189 for Haunted) starts from its stock DBC row
(name and item list kept unless declared) with the stock bonuses replaced; a new one comes from source/ids.yaml's
`item_set` block. The server counts worn pieces by `item_template.itemset` alone (`AddItemsSetItem`, Item.cpp), so
every tier of a piece counts toward its set: each piece's `itemset` must name the set on every tier (checked here on
the rows lib/item_emit.py built). The row's item list holds each piece's first tier, the Normal entry: the server
reads only 10 ids and never uses them for the count; whether the client marks a worn Heroic or Empowered piece in the
tooltip's list is a playtest check (the bonus lines follow the server's count either way).

**Tokens.** Every non-deferred tier of a `set_token()`'s ladder is one `item_template` row, copied whole from the
`like=` stock token (class 15, its display and bonding) except its spells (every spell column reset, no PLAYERCAST
flag, no script: a token never has its donor's Use), with the declaration's name and description, the tier's
level, quality and required level (the first tier: the token's own), the Heroic flag on a `heroic_flag` tier and the
tier's label in the tooltip label table on the others. The rows join lib/item_emit.py's minted rows (so the
`item_template` upsert, the `item_dbc` block and the client Item.dbc carry them, a full run and `--only items` alike),
with explicit ids from source/ids.yaml's `item_set_token` block, inside the `item` block the `item_dbc` DELETE covers.
Each token tier has one `ItemExtendedCost` row (`itemextendedcost_dbc` + patch-Z: the client prints the cost in the
vendor window from its own file): one token of that tier.

**Token choices** (set token plan, 2026-12-31). A `set_token(sets=, use_spell=)` is a token the player clicks: each tier
gets the spell as its Use, the PLAYERCAST and USE_WHEN_SHAPESHIFTED flags and the `item_set_token` script, and one
`set_token_choice` row per set (`token`, `set_id`, the set's `item` for the token's slot at the token's tier, the
`cost` id a refund reads, `position` from 0 in the declared order). Each set must have exactly one piece per token slot,
minted on every token tier. Each `item` of those rows gets ITEM_FLAG_ITEM_PURCHASE_RECORD (`_mark_refundable`), so the
client offers its refund. The
server's script reads the table at startup, so new sets need no rebuild; the table itself is hand SQL (CREATE TABLE in
pending_db_world), its rows are declared rows like npc_vendor's.

**Vendors.** `npc_vendor` rows keyed (entry, item, ExtendedCost): the vendor's tiers (all when `tiers=` is None) of
every piece of its sets, at the token of the piece's slot and tier, `slot` ordered tier by tier, then by the vendor's
token order, then by set. A vendor list sends at most 150 items (`MAX_VENDOR_ITEMS`) and keeps at most 255 rows
(`VendorItemData::GetItemCount` is a uint8): above 150 is a warning, above 255 an error. No gold price: a row with an
ExtendedCost charges no gold (`VendorItem::IsGoldRequired`).

The four tables are declared tables like `SPELL_TABLES` (`lib/spell_tables.TableSpec`): DELETE + INSERT of the rows
that differ from the replayed live rows, and a prune of rows an earlier run emitted that no declaration claims (the
circuit breaker stays on: a run that declares no row of a table with history prunes nothing of it), with
their own index (`load_index`) so lib/spell_tables.py stays untouched. A full run renders them (`render_blocks`);
`--only items` carries the token rows only (they are items) and warns while a set row is not live.

**Item costs and item vendors** (Molten Core gear stage WP-0, GF F-13). `item_cost()` is one more `itemextendedcost_dbc`
row (the currency item and its count, id from the same `item_extended_cost` block, never a token's id) and
`item_vendor()` one `npc_vendor` row per listed item, in the order given, at the declared cost id (a token's or an
`item_cost`'s: an unknown id is an error). Both join the same tables, the same prune and the same circuit
breaker. An item vendor's creature is usually a stock one: its vendor flag is checked on the `creature_template()` row
or, for a stock row, on the `creature_template_columns()` edit that names `npcflag` (a vendor nothing declares is a
warning). The rows carry their declaring file, so a scoped run owns the vendor's rows by their key and the cost ids
by `lib/scope.py`; the stock creature itself is never claimed by an item vendor.
"""

from __future__ import annotations

from dataclasses import dataclass, field
from pathlib import Path

from . import dbcfile, dbcfmt, item_emit, spell_tables, sql_out, trainer_state
from .dsl import items as items_dsl
from .dsl import registry as registry_dsl
from .dsl import sets as sets_dsl
from .dsl.sets import ItemCostDecl, ItemSetDecl, ItemVendorDecl, SetTokenDecl, SetVendorDecl

NAME_LANG_MASK = 16712190  # every stock ItemSet.dbc row's
VENDOR_FLAG = 0x80  # UNIT_NPC_FLAG_VENDOR
MAX_VENDOR_ITEMS = 150  # Creature.h: the client's SMSG_LIST_INVENTORY limit
MAX_VENDOR_ROWS = 255  # VendorItemData::GetItemCount() is a uint8
TOKEN_BLOCK = "item_set_token"
SET_BLOCK = "item_set"
COST_BLOCK = "item_extended_cost"

# ItemSet.dbc: DBCfmt.h's ItemSetEntryfmt ("dssssssssssssssssxiiiiiiiiiixxxxxxxiiiiiiiiiiiiiiiiii") with the index
# written 'n', the 16 name locales 's' and the 7 item ids the server skips 'x'; columns from the base dump's
# itemset_dbc CREATE TABLE. The stock file (509 rows, max ID 901) is the server's DBC directory's
# (ac-worldserver:/azerothcore/env/dist/data/dbc/ItemSet.dbc), copied to var/extractors/dbc/.
ITEMSET = dbcfmt.DbcTable(
    name="ItemSet",
    dbc_filename="ItemSet.dbc",
    sql_table="itemset_dbc",
    fmt="n" + "s" * 16 + "x" + "i" * 10 + "x" * 7 + "i" * 8 + "i" * 8 + "ii",
    columns=dbcfmt._cols(
        "ID", dbcfmt._locale_cols("Name"), ("ItemID", 17), ("SetSpellID", 8), ("SetThreshold", 8), "RequiredSkill",
        "RequiredSkillRank",
    ),
)
# ItemExtendedCost.dbc: DBCfmt.h's ItemExtendedCostEntryfmt ("niiiiiiiiiiiiiix"); columns from the base dump. Stock
# file: 972 rows, max ID 2997 (DBCStores.cpp asserts 2997 is the last 3.3.5a row).
ITEMEXTENDEDCOST = dbcfmt.DbcTable(
    name="ItemExtendedCost",
    dbc_filename="ItemExtendedCost.dbc",
    sql_table="itemextendedcost_dbc",
    fmt="n" + "i" * 14 + "x",
    columns=dbcfmt._cols(
        "ID", "HonorPoints", "ArenaPoints", "ArenaBracket", ("ItemID", 5), ("ItemCount", 5), "RequiredArenaRating",
        "ItemPurchaseGroup",
    ),
)
NPC_VENDOR_COLUMNS = ("entry", "slot", "item", "maxcount", "incrtime", "ExtendedCost", "VerifiedBuild")
SET_TOKEN_CHOICE_COLUMNS = ("token", "set_id", "item", "cost", "position")

SET_TABLES = (
    spell_tables.TableSpec("itemset_dbc", ITEMSET.columns, ("ID",), "item_set_rows"),
    spell_tables.TableSpec("itemextendedcost_dbc", ITEMEXTENDEDCOST.columns, ("ID",), "item_extended_cost_rows"),
    spell_tables.TableSpec("npc_vendor", NPC_VENDOR_COLUMNS, ("entry", "item", "ExtendedCost"), "npc_vendor_rows",
                           defaults={"VerifiedBuild": None}),
    spell_tables.TableSpec("set_token_choice", SET_TOKEN_CHOICE_COLUMNS, ("token", "set_id"),
                           "set_token_choice_rows"),
)
_PRUNE_WHY = {
    "itemset_dbc": "Left in place, the set keeps these bonuses (a stock set id would never return to stock).",
    "itemextendedcost_dbc": "Left in place, vendor rows naming the cost keep charging the token.",
    "npc_vendor": "Left in place, the vendor keeps selling the item.",
    "set_token_choice": "Left in place, the token keeps offering the set.",
}
TOKEN_LABEL_NOTE = "set token"


def _int(value) -> int:
    try:
        return int(float(value or 0))
    except (TypeError, ValueError):
        return 0


def _in_block(ids_cfg: dict, block: str, value: int) -> bool | None:
    """True / False, or None when source/ids.yaml has no such block."""
    spec = ids_cfg.get(block)
    if spec is None:
        return None
    return spec["start"] <= value <= spec["end"]


@dataclass
class SetExpansion:
    set_rows: list[dict] = field(default_factory=list)
    cost_rows: list[dict] = field(default_factory=list)
    vendor_rows: list[dict] = field(default_factory=list)
    token_rows: list[dict] = field(default_factory=list)
    choice_rows: list[dict] = field(default_factory=list)
    # {set id: {"name": str, "archetype": str (declared ones only), "bonuses": [(pieces, spell id)], "pieces":
    # [[item_template entry of every tier of one piece]]}}: the client's view of the set (lib/item_set_members.py),
    # whole piece list, every tier.
    members: dict[int, dict] = field(default_factory=dict)
    errors: list[str] = field(default_factory=list)
    warnings: list[str] = field(default_factory=list)
    notes: list[str] = field(default_factory=list)

    @property
    def declared(self) -> bool:
        return bool(self.set_rows or self.cost_rows or self.vendor_rows or self.token_rows)

    def client_rows(self) -> dict:
        """{DbcTable: {ID: row}} for the patch-Z merge."""
        return {
            ITEMSET: {int(r["ID"]): {c: r[c] for c in ITEMSET.columns} for r in self.set_rows},
            ITEMEXTENDEDCOST: {int(r["ID"]): {c: r[c] for c in ITEMEXTENDEDCOST.columns} for r in self.cost_rows},
        }


def _declarations(dsl_classes: dict) -> tuple[dict, dict, list, list, list]:
    """`(sets, tokens, vendors, item costs, item vendors as (declaration, its registry entry))`."""
    sets: dict[int, ItemSetDecl] = {}
    tokens: dict[str, SetTokenDecl] = {}
    vendors: list[SetVendorDecl] = []
    costs: list[ItemCostDecl] = []
    item_vendors: list[tuple[ItemVendorDecl, dict]] = []
    for entry in dsl_classes.get("item_set_declarations", []):
        decl = entry["_decl"]
        if isinstance(decl, ItemSetDecl):
            sets[decl.set_id] = decl
        elif isinstance(decl, SetTokenDecl):
            tokens[decl.key] = decl
        elif isinstance(decl, SetVendorDecl):
            vendors.append(decl)
        elif isinstance(decl, ItemCostDecl):
            costs.append(decl)
        elif isinstance(decl, ItemVendorDecl):
            item_vendors.append((decl, entry))
    return sets, tokens, vendors, costs, item_vendors


def stock_set_rows(base_dir: Path) -> dict[int, dict]:
    path = base_dir / ITEMSET.dbc_filename
    return {int(r["ID"]): r for r in dbcfile.read_dbc(path, ITEMSET)} if path.is_file() else {}


def _empty_row(table: dbcfmt.DbcTable) -> dict:
    return {c: ("" if c.startswith("Name_Lang_") and c != "Name_Lang_Mask" else 0) for c in table.columns}


def base_file_errors(expansion: SetExpansion, base_dir: Path) -> list[str]:
    """The stock DBCs a full run merges the set and cost rows into (else the client never sees them)."""
    out = []
    for table, rows in ((ITEMSET, expansion.set_rows), (ITEMEXTENDEDCOST, expansion.cost_rows)):
        path = base_dir / table.dbc_filename
        if rows and not path.is_file():
            out.append(
                f"item sets: {len(rows)} {table.name} row(s) declared but no stock {table.dbc_filename} at {path} - "
                f"copy it from the worldserver's DBC directory (docker cp "
                f"ac-worldserver:/azerothcore/env/dist/data/dbc/{table.dbc_filename} {path})"
            )
    return out


def expand(
    dsl_classes: dict, item_expansion, item_emission, *, ids_cfg: dict, live_item_rows: dict[int, dict],
    base_dir: Path, items_csv_ids=(), stock_sets: dict[int, dict] | None = None,
) -> SetExpansion:
    """Resolves the set, token and vendor declarations against the resolved items (`item_expansion`, `item_emission`
    from lib/item_variants.py / lib/item_emit.py). Adds the token rows, Item.dbc entries and labels to
    `item_emission` and the set, cost and vendor rows to `dsl_classes`. Never raises for a content problem."""
    out = SetExpansion()
    sets, tokens, vendors, item_costs, item_vendors = _declarations(dsl_classes)
    if not (sets or tokens or vendors or item_costs or item_vendors):
        return out
    if stock_sets is None:
        stock_sets = stock_set_rows(base_dir)
    items = {item.decl.key: item for item in item_expansion.items}
    tier_rows = {t.tier.entry: t.row for t in item_emission.tiers}
    declared_spells = {int(s["id"]) for s in dsl_classes.get("spells", [])}

    _expand_sets(out, sets, items, tier_rows, ids_cfg, stock_sets, declared_spells)
    token_entries = _expand_tokens(out, tokens, ids_cfg, live_item_rows, item_expansion, items_csv_ids)
    known_items = {int(i) for i in items_csv_ids} | {int(i) for i in live_item_rows} | set(token_entries) | set(
        tier_rows)
    _expand_token_choices(out, tokens, sets, items, declared_spells)
    _expand_item_costs(out, item_costs, ids_cfg, known_items)
    sold = _expand_vendors(out, vendors, sets, tokens, items, tier_rows, dsl_classes)
    _expand_item_vendors(out, item_vendors, items, dsl_classes, known_items, sold)
    if out.errors:
        return out

    _mark_refundable({int(r["item"]) for r in out.choice_rows}, item_emission)
    for row in out.token_rows:
        item_emission.template_rows.append(row)
        item_emission.dbc_entries.append(_dbc_entry(row, f"{TOKEN_LABEL_NOTE} {token_entries[row['entry']]}"))
    for tier_entry, label in _token_labels(tokens).items():
        item_emission.labels[tier_entry] = label
    item_emission.labels = dict(sorted(item_emission.labels.items()))
    dsl_classes.setdefault("item_set_rows", []).extend(out.set_rows)
    dsl_classes.setdefault("item_extended_cost_rows", []).extend(out.cost_rows)
    dsl_classes.setdefault("npc_vendor_rows", []).extend(out.vendor_rows)
    dsl_classes.setdefault("set_token_choice_rows", []).extend(out.choice_rows)
    out.notes.append(
        f"item sets: {len(out.set_rows)} set(s), {len(tokens)} token(s) on {len(out.token_rows)} tier row(s), "
        f"{len(out.cost_rows)} extended cost(s), {len(vendors) + len(item_vendors)} vendor(s) with "
        f"{len(out.vendor_rows)} row(s), {len(out.choice_rows)} token choice(s)"
    )
    return out


def _mark_refundable(bought: set[int], item_emission) -> None:
    """ITEM_FLAG_ITEM_PURCHASE_RECORD on every piece a usable token buys (`set_token_choice.item`), its other flags
    kept: a minted entry's full row, a stock entry's column edit (which then owns `Flags`) and the tier view of both."""
    def mark(row: dict) -> None:
        row["Flags"] = _int(row.get("Flags")) | sets_dsl.ITEM_FLAG_ITEM_PURCHASE_RECORD

    for tier in item_emission.tiers:
        if tier.tier.entry in bought:
            mark(tier.row)
            if tier.owned is not None:
                tier.owned = tuple(dict.fromkeys((*tier.owned, "Flags")))
    for row in item_emission.template_rows:
        if int(row["entry"]) in bought:
            mark(row)
    for edit in item_emission.template_edits:
        if int(edit["id"]) in bought:
            mark(edit)
            edit["_update_columns"] = tuple(dict.fromkeys((*edit["_update_columns"], "Flags")))


def _dbc_entry(row: dict, note: str) -> dict:
    out = {"id": int(row["entry"]), "notes": note}
    for field_name, column in item_emit.DBC_FIELDS:
        out[field_name] = _int(row.get(column))
    return out


def _token_labels(tokens: dict[str, SetTokenDecl]) -> dict[int, str]:
    out = {}
    for token in tokens.values():
        for spec in token.ladder.tiers:
            entry = token.entry(spec.name)
            if entry is not None and not spec.heroic_flag:
                out[entry] = spec.label
    return out


def _expand_sets(out, sets, items, tier_rows, ids_cfg, stock_sets, declared_spells) -> None:
    owner: dict[str, int] = {}
    for set_id, decl in sorted(sets.items()):
        where = decl.where
        stock = stock_sets.get(set_id)
        if stock is None:
            in_block = _in_block(ids_cfg, SET_BLOCK, set_id)
            if in_block is None:
                out.errors.append(f"{where}: source/ids.yaml has no {SET_BLOCK} block (new item set ids come from it)")
                continue
            if not in_block:
                out.errors.append(f"{where}: {set_id} is neither a stock ItemSet.dbc id nor in source/ids.yaml's "
                                  f"{SET_BLOCK} block")
                continue
            if decl.name is None:
                out.errors.append(f"{where}: a new set needs name=")
                continue
        first_entries = []
        pieces: list[list[int]] = []
        for key in decl.items:
            if key in owner:
                out.errors.append(f"{where}: item {key!r} is already in item_set({owner[key]})")
                continue
            owner[key] = set_id
            item = items.get(key)
            if item is None:
                out.errors.append(f"{where}: {key!r} is not a resolved item() key")
                continue
            if not item.tiers:
                out.errors.append(f"{where}: item {key!r} has no minted tier")
                continue
            if item.inventory_type not in sets_dsl.PIECE_SLOTS:
                out.errors.append(
                    f"{where}: item {key!r} is not armor or a ring (InventoryType {item.inventory_type})"
                )
            for tier in item.tiers:
                row = tier_rows.get(tier.entry)
                itemset = _int(row.get("itemset")) if row is not None else None
                if itemset != set_id:
                    out.errors.append(
                        f"{where}: item {key!r} tier {tier.tier!r} (entry {tier.entry}) has itemset {itemset}; every "
                        f"tier must name the set (a base= piece keeps its stock itemset, a new one passes itemset=)"
                    )
            first_entries.append(item.tiers[0].entry)
            pieces.append([tier.entry for tier in item.tiers])
        for threshold, spell_id in decl.bonuses:
            if spell_id not in declared_spells:
                out.warnings.append(f"{where}: bonus spell {spell_id} ({threshold} pieces) is not declared in source/")
        row = dict(stock) if stock is not None else _empty_row(ITEMSET)
        row["ID"] = set_id
        if decl.name is not None:
            row["Name_Lang_enUS"] = decl.name
        row["Name_Lang_Mask"] = NAME_LANG_MASK
        for n in range(1, sets_dsl.MAX_SET_ITEMS_CLIENT + 1):
            row[f"ItemID_{n}"] = first_entries[n - 1] if n <= len(first_entries) else 0
        bonuses = sorted(decl.bonuses)
        for n in range(1, sets_dsl.MAX_SET_SPELLS + 1):
            spell_id = bonuses[n - 1][1] if n <= len(bonuses) else 0
            threshold = bonuses[n - 1][0] if n <= len(bonuses) else 0
            row[f"SetSpellID_{n}"], row[f"SetThreshold_{n}"] = spell_id, threshold
        row["RequiredSkill"], row["RequiredSkillRank"] = 0, 0
        out.set_rows.append(row)
        out.members[set_id] = {"name": row["Name_Lang_enUS"], "bonuses": bonuses, "pieces": pieces}
        if decl.archetype is not None:
            out.members[set_id]["archetype"] = decl.archetype


def _expand_tokens(out, tokens, ids_cfg, live_item_rows, item_expansion, items_csv_ids) -> dict[int, str]:
    """The token tier rows and their extended cost rows; returns {entry: "key tier"}."""
    names: dict[int, str] = {}
    minted = {tier.entry for item in item_expansion.items for tier in item.tiers}
    csv_ids = {int(i) for i in items_csv_ids}
    costs: dict[int, str] = {}
    for key, token in sorted(tokens.items()):
        where = token.where
        like = live_item_rows.get(token.like)
        if like is None:
            out.errors.append(f"{where}: like={token.like} has no live item_template row")
            continue
        if _int(like.get("class")) != sets_dsl.TOKEN_ITEM_CLASS:
            out.errors.append(f"{where}: like={token.like} is not a class {sets_dsl.TOKEN_ITEM_CLASS} token")
        for spec in token.ladder.tiers:
            if spec.deferred:
                continue
            entry, cost = token.entry(spec.name), token.cost(spec.name)
            for block, value, what in ((TOKEN_BLOCK, entry, "entry"), (COST_BLOCK, cost, "cost")):
                in_block = _in_block(ids_cfg, block, value)
                if in_block is None:
                    out.errors.append(f"{where}: source/ids.yaml has no {block} block")
                elif not in_block:
                    out.errors.append(f"{where} tier {spec.name!r}: {what} {value} is outside source/ids.yaml's "
                                      f"{block} block")
            if entry in names or entry in minted or entry in csv_ids:
                out.errors.append(f"{where} tier {spec.name!r}: entry {entry} is already taken")
                continue
            if cost in costs:
                out.errors.append(f"{where} tier {spec.name!r}: cost {cost} is also {costs[cost]}'s")
                continue
            names[entry] = f"{key} {spec.name}"
            costs[cost] = f"{key} {spec.name}"
            defaults = spell_tables.ITEM_TEMPLATE_DEFAULTS
            row = {c: like.get(c, defaults.get(c)) for c in spell_tables.ITEM_TEMPLATE_COLUMNS}
            row.update(dict(token.columns))
            row.update(sets_dsl.TOKEN_FORCED)
            row.update({c: defaults.get(c) for c in sets_dsl.TOKEN_SPELL_COLUMNS})
            if spec.explicit:
                ilvl, quality, required = spec.ilvl, spec.quality, spec.required_level
            else:
                ilvl, quality, required = token.ilvl, token.quality, token.required_level
            flags = _int(row.get("Flags")) & ~sets_dsl.TOKEN_CLEARED_FLAGS
            heroic = items_dsl.HEROIC_TOOLTIP_FLAG
            flags = flags | heroic if spec.heroic_flag else flags & ~heroic
            script = ""
            if token.use_spell is not None:  # its own Use: trigger 0 and no charges are the column defaults
                row["spellid_1"] = token.use_spell
                flags |= sets_dsl.ITEM_FLAG_PLAYERCAST | sets_dsl.ITEM_FLAG_USE_WHEN_SHAPESHIFTED
                script = sets_dsl.TOKEN_SCRIPT
            row.update(entry=entry, name=token.name, description=token.description, ItemLevel=ilvl, Quality=quality,
                       RequiredLevel=required, Flags=flags, ScriptName=script)
            out.token_rows.append(row)
            out.cost_rows.append(_cost_row(cost, entry))
    out.cost_rows.sort(key=lambda r: r["ID"])
    return names


def _expand_token_choices(out, tokens, sets, items, declared_spells) -> None:
    """The `set_token_choice` rows of every token with `sets=`: per tier and set, the set's one piece in the token's
    slot at that tier."""
    for _key, token in sorted(tokens.items()):
        if not token.sets:
            continue
        where = token.where
        if token.use_spell not in declared_spells:
            out.errors.append(f"{where}: use_spell {token.use_spell} is not declared in source/")
        for position, set_id in enumerate(token.sets):
            decl = sets.get(set_id)
            if decl is None:
                out.errors.append(f"{where}: {set_id} is not an item_set() id")
                continue
            pieces = [items[key] for key in decl.items if key in items and items[key].inventory_type in token.slots]
            if len(pieces) != 1:
                named = ", ".join(repr(p.decl.key) for p in pieces) or "none"
                out.errors.append(f"{where}: item_set({set_id}) needs exactly one piece in InventoryType "
                                  f"{sorted(token.slots)}, it has {len(pieces)} ({named})")
                continue
            by_tier = {tier.tier: tier.entry for tier in pieces[0].tiers}
            for tier_name, entry in token.entries:
                if tier_name not in by_tier:
                    out.errors.append(f"{where}: item_set({set_id}) piece {pieces[0].decl.key!r} has no minted tier "
                                      f"{tier_name!r}")
                    continue
                out.choice_rows.append({"token": entry, "set_id": set_id, "item": by_tier[tier_name],
                                        "cost": token.cost(tier_name), "position": position})
    out.choice_rows.sort(key=lambda r: (r["token"], r["position"]))


def _cost_row(cost: int, currency_entry: int, count: int = 1) -> dict:
    row = {c: 0 for c in ITEMEXTENDEDCOST.columns}
    row.update(ID=cost, ItemID_1=currency_entry, ItemCount_1=count)
    return row


def _expand_item_costs(out, item_costs, ids_cfg, known_items: set[int]) -> None:
    """One extended cost row per `item_cost()`: inside the `item_extended_cost` block, never a token's id, the
    currency item a known entry."""
    taken = {int(r["ID"]) for r in out.cost_rows}
    for decl in sorted(item_costs, key=lambda d: d.cost_id):
        where = decl.where
        in_block = _in_block(ids_cfg, COST_BLOCK, decl.cost_id)
        if in_block is None:
            out.errors.append(f"{where}: source/ids.yaml has no {COST_BLOCK} block")
        elif not in_block:
            out.errors.append(f"{where}: {decl.cost_id} is outside source/ids.yaml's {COST_BLOCK} block")
        if decl.cost_id in taken:
            out.errors.append(f"{where}: cost {decl.cost_id} is already taken (a token's or another item_cost's)")
            continue
        if decl.item not in known_items:
            out.errors.append(f"{where}: item {decl.item} is no live item_template entry, minted entry or "
                              f"source/items.csv row")
            continue
        taken.add(decl.cost_id)
        out.cost_rows.append(_cost_row(decl.cost_id, decl.item, decl.count))
    out.cost_rows.sort(key=lambda r: r["ID"])


def _vendor_flag(dsl_classes: dict, entry: int) -> bool | None:
    """Whether the run's declarations make creature `entry` a vendor: a `creature_template()` row's `npcflag`, or a
    `creature_template_columns()` edit that names `npcflag` (the edit wins, it applies on top of the row); None when
    nothing in source/ names the flag (a stock vendor, left to the live row)."""
    flag = None
    for row in dsl_classes.get("creature_templates", []):
        if int(row["entry"]) == entry:
            flag = bool(_int(row.get("npcflag")) & VENDOR_FLAG)
    for edit in dsl_classes.get("creature_template_edits", []):
        if int(edit["entry"]) == entry and "npcflag" in (edit.get("_update_columns") or ()):
            flag = bool(_int(edit.get("npcflag")) & VENDOR_FLAG)
    return flag


def _expand_vendors(out, vendors, sets, tokens, items, tier_rows, dsl_classes) -> dict[int, set[int]]:
    """The set vendors' rows; returns the items each vendor already sells (the item vendors check theirs against it)."""
    sold: dict[int, set[int]] = {}
    for vendor in vendors:
        where = vendor.where
        flagged = _vendor_flag(dsl_classes, vendor.entry)
        if flagged is None:
            out.warnings.append(f"{where}: no creature_template() declares {vendor.entry} in source/ (a stock vendor?)")
        elif not flagged:
            out.errors.append(f"{where}: creature {vendor.entry} has no vendor flag (npcflag 0x80)")
        by_slot: dict[int, tuple[int, SetTokenDecl]] = {}
        for order, key in enumerate(vendor.tokens):
            token = tokens.get(key)
            if token is None:
                out.errors.append(f"{where}: {key!r} is not a set_token() key")
                continue
            for slot in token.slots:
                if slot in by_slot:
                    out.errors.append(
                        f"{where}: InventoryType {slot} is bought by {by_slot[slot][1].key!r} and {key!r}"
                    )
                by_slot[slot] = (order, token)
        if vendor.tiers is not None:
            known = {t.name for token in tokens.values() for t in token.ladder.tiers}
            unknown = [t for t in vendor.tiers if t not in known]
            if unknown:
                out.errors.append(f"{where}: tiers {unknown} are on no token's ladder")
        planned = []
        for set_order, set_id in enumerate(vendor.sets):
            decl = sets.get(set_id)
            if decl is None:
                out.errors.append(f"{where}: {set_id} is not an item_set() id")
                continue
            for key in decl.items:
                item = items.get(key)
                if item is None:
                    continue  # reported by the set
                slot = by_slot.get(item.inventory_type)
                if slot is None:
                    out.errors.append(f"{where}: no token buys {key!r} (InventoryType {item.inventory_type})")
                    continue
                token_order, token = slot
                for tier in item.tiers:
                    if vendor.tiers is not None and tier.tier not in vendor.tiers:
                        continue
                    cost = token.cost(tier.tier)
                    if cost is None:
                        out.errors.append(f"{where}: token {token.key!r} has no tier {tier.tier!r} for {key!r}")
                        continue
                    position = [s.name for s in token.ladder.tiers].index(tier.tier)
                    planned.append(((position, token_order, set_order), tier.entry, cost))
        planned.sort(key=lambda p: p[0])
        if not planned:
            out.errors.append(f"{where}: sells nothing (no piece of its sets on its tiers)")
        if len(planned) > MAX_VENDOR_ROWS:
            out.errors.append(f"{where}: {len(planned)} rows; the server keeps {MAX_VENDOR_ROWS} per vendor")
        elif len(planned) > MAX_VENDOR_ITEMS:
            out.warnings.append(f"{where}: {len(planned)} rows; the client is sent the first {MAX_VENDOR_ITEMS}")
        seen = sold.setdefault(vendor.entry, set())
        for slot_index, (_, entry, cost) in enumerate(planned):
            if entry in seen:
                out.errors.append(f"{where}: item {entry} is listed twice")
                continue
            seen.add(entry)
            out.vendor_rows.append({"entry": vendor.entry, "slot": slot_index, "item": entry, "maxcount": 0,
                                    "incrtime": 0, "ExtendedCost": cost, "VerifiedBuild": None})
    return sold


def _expand_item_vendors(out, item_vendors, items, dsl_classes, known_items: set[int],
                         sold: dict[int, set[int]]) -> None:
    """The `item_vendor()` rows: each listed item at its declared cost, in the order given. The cost must be one of
    this run's (a token's or an `item_cost`'s), the item a resolved tier or a known entry."""
    costs = {int(r["ID"]) for r in out.cost_rows}
    for vendor, registry_entry in item_vendors:
        where = vendor.where
        flagged = _vendor_flag(dsl_classes, vendor.entry)
        if flagged is None:
            out.warnings.append(f"{where}: nothing in source/ names creature {vendor.entry}'s vendor flag "
                                f"(creature_template() or creature_template_columns(npcflag=); a stock vendor?)")
        elif not flagged:
            out.errors.append(f"{where}: creature {vendor.entry} has no vendor flag (npcflag 0x80)")
        planned = []
        for line in vendor.items:
            if line.cost not in costs:
                out.errors.append(f"{where}: cost {line.cost} is no token cost or item_cost() of this run")
                continue
            if line.key is not None:
                item = items.get(line.key)
                tier = None if item is None else next((t for t in item.tiers if t.tier == line.tier), None)
                if item is None:
                    out.errors.append(f"{where}: {line.key!r} is not a resolved item() key")
                elif tier is None:
                    out.errors.append(f"{where}: item {line.key!r} has no minted tier {line.tier!r}")
                else:
                    planned.append((tier.entry, line.cost))
            elif line.entry not in known_items:
                out.errors.append(f"{where}: item {line.entry} is no live item_template entry, minted entry or "
                                  f"source/items.csv row")
            else:
                planned.append((line.entry, line.cost))
        if len(planned) > MAX_VENDOR_ROWS:
            out.errors.append(f"{where}: {len(planned)} rows; the server keeps {MAX_VENDOR_ROWS} per vendor")
        elif len(planned) > MAX_VENDOR_ITEMS:
            out.warnings.append(f"{where}: {len(planned)} rows; the client is sent the first {MAX_VENDOR_ITEMS}")
        seen = sold.setdefault(vendor.entry, set())
        path = registry_dsl.declared_in(registry_entry)
        for entry, cost in planned:
            if entry in seen:
                out.errors.append(f"{where}: item {entry} is listed twice")
                continue
            seen.add(entry)
            slot = sum(1 for r in out.vendor_rows if r["entry"] == vendor.entry)
            row = {"entry": vendor.entry, "slot": slot, "item": entry, "maxcount": 0, "incrtime": 0,
                   "ExtendedCost": cost, "VerifiedBuild": None}
            if path:  # a scoped run owns the row by its key, through the declaring file
                registry_dsl.set_declared_in(row, path)
            out.vendor_rows.append(row)


# ---------------------------------------------------------------------------------------------------------------------
# Rendering


def load_index() -> spell_tables.SpellTableIndex:
    return spell_tables.SpellTableIndex(
        {spec.name: trainer_state.load_table_rows(spec.name) for spec in SET_TABLES},
        emitted={spec.name: spell_tables.load_generated_table_rows(spec.name, spec.key_columns) for spec in SET_TABLES},
        base={spec.name: spell_tables.load_base_table_rows(spec.name, spec.key_columns) for spec in SET_TABLES},
        tables=SET_TABLES,
    )


def render_blocks(index: spell_tables.SpellTableIndex, dsl_classes: dict, prune: bool = True,
                  ) -> tuple[list[str], list[str]]:
    """`(sql_blocks, report_lines)`: the prune DELETEs first (rows an earlier run emitted that nothing declares
    now), then one DELETE + INSERT per table of the declared rows that differ from live."""
    blocks: list[str] = []
    report: list[str] = []
    for spec in SET_TABLES:
        declared = dsl_classes.get(spec.registry_key, [])
        if not prune:
            continue
        result = index.rows_to_prune(spec, declared)
        if result.breaker_tripped:
            report.append(f"prune: SKIPPED {spec.name} - rows from previous runs but none declared this run")
            continue
        for key in result.base_blocked:
            report.append(f"prune: NOT removing {spec.name} {key} - the stock dump owns the key; resolve by hand")
        if result.keys:
            report += [f"prune: removing {spec.name} {key} - no longer declared" for key in result.keys]
            comment = (f"-- Prune: {len(result.keys)} {spec.name} row(s) an earlier generate.py run emitted for a "
                       f"dungeon set\n-- that source/items/ no longer declares. {_PRUNE_WHY[spec.name]}")
            blocks.append(sql_out.render_delete_only_block(spec.name, spec.key_columns, result.keys, comment))
    for spec in SET_TABLES:
        rows = index.rows_to_emit(spec, dsl_classes.get(spec.registry_key, []))
        block = sql_out.render_generic_table_block(spec.name, spec.columns, spec.key_columns, rows)
        if block:
            blocks.append(block)
    return blocks, report


def differ_notes(index: spell_tables.SpellTableIndex, dsl_classes: dict) -> list[str]:
    parts = []
    for spec in SET_TABLES:
        declared = dsl_classes.get(spec.registry_key, [])
        if declared:
            parts.append(f"{len(index.rows_to_emit(spec, declared))} of {len(declared)} {spec.name}")
    return [f"item sets: differ from live: {', '.join(parts)}"] if parts else []


def not_live_warning(index: spell_tables.SpellTableIndex, dsl_classes: dict) -> str | None:
    """`--only items` ships the token rows but no set, cost, vendor or choice row: say so while any is not
    live."""
    pending = sum(len(index.rows_to_emit(spec, dsl_classes.get(spec.registry_key, []))) for spec in SET_TABLES)
    if not pending:
        return None
    return (f"item sets: {pending} itemset_dbc / itemextendedcost_dbc / npc_vendor / set_token_choice row(s) are not "
            f"live and --only items does not ship them; run a full generate.py")
