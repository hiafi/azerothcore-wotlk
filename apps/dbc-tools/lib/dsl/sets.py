"""
Dungeon set declarations (item variants, Haunted set track, 2026-11-06): item sets with their set bonuses, the per-slot
tokens a set family drops, and the vendors that trade a token for a set piece. `lib/item_sets.py` resolves them
against the item declarations (`lib/dsl/items.py`) and emits the rows.

    from lib.dsl.sets import item_cost, item_set, item_vendor, set_token, set_vendor

    item_set(181, items=("haunted_magisters_crown", ...), bonuses=((3, wraith_volley), (5, soul_rend)))
    item_set(1000, name="Protector's Armor", items=(...), bonuses=(...))          # a new set, from ids.yaml item_set
    set_token("haunted_helmet", name="Haunted Helmet", slots=(1,), ladder=VANILLA_DUNGEON, like=22353,
              ilvl=60, quality=Quality.RARE, required_level=0,
              entries={"normal": 70500, "heroic": 70501, ...}, costs={"normal": 3000, "heroic": 3001, ...})
    set_token(..., sets=(181, 182, ...), use_spell=choose_a_set)                    # a token the player clicks
    set_vendor(300480, sets=(181, 182), tokens=("haunted_helmet", ...))
    item_cost(3119, item=70660, count=20)                                          # 20 of a currency item
    item_vendor(13278, items=(("mc_band_of_accuria", "normal", 3119), (17223, 3119)))

**Item sets** (`ItemSet.dbc`, server overlay `itemset_dbc`). A set is its pieces (`item()` keys) and its bonuses,
`(pieces worn, spell)` pairs. The server counts worn pieces by `item_template.itemset` (`AddItemsSetItem`,
Item.cpp), so every tier of a piece counts toward the same set: the pieces' `itemset` column (the stock row's for a
`base=` piece, `itemset=` for a new one) must name the set on every tier, which lib/item_sets.py checks. A stock set
id (181) keeps its stock name and item list unless `name=` is given; its stock bonuses are replaced by `bonuses=`. A
new set id comes from source/ids.yaml's `item_set` block and needs `name=`. The row's item list (what the client's
set tooltip lists) is each piece's first tier (the Normal entry), in declaration order. A piece is armor, a neck or a
ring (`PIECE_SLOTS`; Dire Maul's jewelry sets); since the server counts by `itemset`, two copies of one set ring (or
two of its tiers) would complete a set alone, so a set ring passes `unique_equip=True`.
`archetype=` ("Cloth Intellect") is a label for the client's set table only (lib/item_set_members.py, the set token
window); a set without one omits it there.

**Tokens.** One token per slot per family, a plain non-equippable item (class 15, the stock tier token's row copied from
`like=` without its spells), minted on every non-deferred tier of `ladder` with the tier's level and quality (the first
tier takes `ilvl=` / `quality=` / `required_level=`), the Heroic flag on a `heroic_flag` tier and the tier label on the
others, like an `item()` tier. `entries=` gives each tier's `item_template` entry (source/ids.yaml `item_set_token`
block) and `costs=` its `ItemExtendedCost` id (`item_extended_cost` block): one token of that tier is the price of any
piece of the token's slots at the same tier. Ids are explicit (a shipped id never moves; a removed token is retired by
hand). `slots=` are the `InventoryType`s the token buys (chest takes 5 and 20, robe).

**Tokens the player uses** (set token plan, 2026-12-31). `sets=` lists the family's `item_set()` ids in the order the
window shows them and `use_spell=` the spell of the token's Use (both or neither). Every tier then carries the spell as
`spellid_1` (trigger 0 = Use, no charges, so the core never consumes the token), `ITEM_FLAG_PLAYERCAST`,
`ITEM_FLAG_USE_WHEN_SHAPESHIFTED` (it works in every form) and the `ScriptName` `item_set_token`, and gives one
`set_token_choice` row per set: the piece of the token's slot at the same tier. Every piece such a row names gets
`ITEM_FLAG_ITEM_PURCHASE_RECORD` (0x1000, refundable for the token) on top of its other flags, stock entries included;
no declaration types it. A token without `sets=` stays inert: no spell, no flag, no script, no flag on its pieces.

**Vendors.** `set_vendor(entry, sets=, tokens=, tiers=)` puts the `tiers` (ladder tier names; None: every tier) of
every piece of `sets` on the vendor's list (`npc_vendor`), priced by the token of the piece's slot at the piece's tier
(`ExtendedCost`), ordered tier by tier, then by slot, then by set. The vendor creature itself is a
`creature_template()` declaration (npcflag 128). A list holds at most 150 items the client is sent
(`MAX_VENDOR_ITEMS`) and 255 rows the server keeps (`VendorItemData::GetItemCount` is a uint8): checked.

**Item costs and item vendors** (Molten Core gear stage WP-0, GF F-13: Duke Hydraxis sells the Hydraxian pieces for
Hydraxian Embers, a currency item that is no set token). `item_cost(cost_id, *, item, count)` is one `ItemExtendedCost`
row (`ItemID_1` = `item`, `ItemCount_1` = `count`, no honor, arena or rating) with its id from the `item_extended_cost`
block, priced like a token's. `item_vendor(entry, *, items)` puts the listed items on vendor `entry` (`npc_vendor`),
each a `(item() key, tier name, cost id)` triple (the entry is the key's tier entry from the run's assignment, a `base=`
item's first tier being its stock entry) or an `(item_template entry, cost id)` pair, in the order given; the cost
id must be a declared token cost or `item_cost`. The creature itself is a `creature_template()` declaration or, for a
stock creature, a `creature_template_columns(entry, npcflag=...)` edit that sets the vendor flag.

Registered into `Registry.item_set_declarations` (`id` = ("set", id) / ("token", key) / ("vendor", entry) / ("cost",
cost id) / ("item_vendor", entry)), so a duplicate is a `DuplicateIdError` like any other declared table.
"""

from __future__ import annotations

import re
from dataclasses import dataclass

from . import registry as _registry
from .items import LABEL_FORBIDDEN, Ladder, Quality

MAX_SET_ITEMS_SERVER = 10  # MAX_ITEM_SET_ITEMS, DBCStructure.h (the client file holds 17)
MAX_SET_ITEMS_CLIENT = 17
MAX_SET_SPELLS = 8  # MAX_ITEM_SET_SPELLS
MAX_COST_COUNT = 1000  # a currency count: ItemExtendedCost.dbc holds an int32, no stack goes anywhere near it
MAX_SET_PIECES_WORN = 19  # EQUIPMENT_SLOT_END: a threshold above it can never be reached
TOKEN_ITEM_CLASS = 15  # ITEM_CLASS_MISCELLANEOUS
# InventoryType values a set token can buy (ItemTemplate.h InventoryType): the armor slots, and the neck (Zul'Gurub
# gear Z12 A: the Zandalar Tribe neck pieces and their token). Rings (11), trinkets and cloaks stay out.
ARMOR_SLOTS = {1: "head", 2: "neck", 3: "shoulders", 5: "chest", 20: "chest (robe)", 6: "waist", 7: "legs", 8: "feet",
               9: "wrist", 10: "hands"}
# InventoryType values an item_set() piece can have: the armor slots and the finger (Dire Maul gear: the 2 piece jewelry
# sets, rings beside necks). Tokens keep ARMOR_SLOTS, so a ring token is still refused; trinkets and cloaks stay out.
PIECE_SLOTS = {**ARMOR_SLOTS, 11: "finger"}
_KEY_RE = re.compile(r"^[a-z][a-z0-9_]*$")
# Columns a token takes from the declaration or the tier, never from `columns=`.
_TOKEN_OWNED = frozenset({"entry", "name", "ItemLevel", "Quality", "RequiredLevel", "description", "ScriptName"})
# A token is a trade good every class and race can loot and carry: the piece it buys carries the class check
# (BuyItemFromVendorSlot reads the bought item's AllowableClass), so a like= token's own restriction never applies.
TOKEN_FORCED = {"AllowableClass": -1, "AllowableRace": -1}
# A token never carries its donor's spell: the builder resets every spell column to the item_template default and clears
# ITEM_FLAG_PLAYERCAST, so a donor with a Use (19787, Presence of Sight, enchants the head or legs and is consumed) can
# lend its look without its spell (ZGG-R B1). Only `use_spell=` puts one back.
TOKEN_SPELL_COLUMNS = tuple(f"{c}_{n}" for n in range(1, 6) for c in (
    "spellid", "spelltrigger", "spellcharges", "spellppmRate", "spellcooldown", "spellcategory",
    "spellcategorycooldown"))
ITEM_FLAG_PLAYERCAST = 0x40
ITEM_FLAG_USE_WHEN_SHAPESHIFTED = 0x00800000  # a usable token works in every form ("anywhere", ruling 1)
ITEM_FLAG_ITEM_PURCHASE_RECORD = 0x1000  # the client offers the refund of a piece a usable token bought
TOKEN_CLEARED_FLAGS = ITEM_FLAG_PLAYERCAST
TOKEN_SCRIPT = "item_set_token"  # src/server/scripts/Custom/custom_set_tokens.cpp, on tokens with `sets=` only


class SetDeclarationError(ValueError):
    pass


def _plain_int(value) -> bool:
    return isinstance(value, int) and not isinstance(value, bool)


def _spell_id(where: str, spell) -> int:
    spell_id = getattr(spell, "id", spell)
    if not _plain_int(spell_id) or spell_id <= 0:
        raise SetDeclarationError(f"{where}: {spell!r} is not a spell id or a declared spell")
    return spell_id


def _register(kind: str, ident, decl):
    active = _registry._active
    if active is not None:
        key = (kind, ident)
        if any(entry["id"] == key for entry in active.item_set_declarations):
            raise _registry.DuplicateIdError(f"{decl.where}: declared twice")
        active.item_set_declarations.append({"id": key, "_decl": decl})
    return decl


# ---------------------------------------------------------------------------------------------------------------------
# Item sets


@dataclass(frozen=True)
class ItemSetDecl:
    set_id: int
    items: tuple[str, ...]
    bonuses: tuple[tuple[int, int], ...]  # (pieces worn, spell id)
    name: str | None = None
    archetype: str | None = None  # the client set table's label, never a server column

    @property
    def where(self) -> str:
        return f"item_set({self.set_id})"


def item_set(set_id: int, *, items, bonuses, name: str | None = None, archetype: str | None = None) -> ItemSetDecl:
    """An item set: its pieces (`item()` keys), its bonuses (`(pieces worn, spell)` pairs), for a new set its name, and
    the archetype label the set token window prints. See the module docstring."""
    where = f"item_set({set_id!r})"
    if not _plain_int(set_id) or set_id <= 0:
        raise SetDeclarationError(f"{where}: the set id must be a positive int (an ItemSet.dbc id)")
    if isinstance(items, str) or not isinstance(items, (tuple, list)) or not items:
        raise SetDeclarationError(f"{where}: items must be a non-empty tuple of item() keys")
    if not all(isinstance(k, str) and _KEY_RE.match(k) for k in items):
        raise SetDeclarationError(f"{where}: every item must be an item() key")
    if len(set(items)) != len(items):
        raise SetDeclarationError(f"{where}: an item is listed twice")
    if len(items) > MAX_SET_ITEMS_CLIENT:
        raise SetDeclarationError(f"{where}: {len(items)} pieces, the ItemSet.dbc row holds {MAX_SET_ITEMS_CLIENT}")
    if isinstance(bonuses, (str, bytes)) or not isinstance(bonuses, (tuple, list)) or not bonuses:
        raise SetDeclarationError(f"{where}: bonuses must be a non-empty tuple of (pieces worn, spell) pairs")
    if len(bonuses) > MAX_SET_SPELLS:
        raise SetDeclarationError(f"{where}: at most {MAX_SET_SPELLS} bonuses (MAX_ITEM_SET_SPELLS)")
    pairs = []
    for bonus in bonuses:
        if not isinstance(bonus, (tuple, list)) or len(bonus) != 2:
            raise SetDeclarationError(f"{where}: bonus {bonus!r} must be a (pieces worn, spell) pair")
        threshold, spell = bonus
        if not _plain_int(threshold) or not 1 <= threshold <= min(len(items), MAX_SET_PIECES_WORN):
            raise SetDeclarationError(
                f"{where}: bonus threshold {threshold!r} must be an int from 1 to the set's size ({len(items)})"
            )
        pairs.append((threshold, _spell_id(where, spell)))
    if len({spell for _, spell in pairs}) != len(pairs):
        raise SetDeclarationError(f"{where}: a bonus spell is listed twice")
    for label, text in (("name", name), ("archetype", archetype)):
        if text is not None and (not isinstance(text, str) or not text.strip() or any(c in text for c in "\n\r|")):
            raise SetDeclarationError(f"{where}: {label}={text!r} must be a one-line, non-empty string")
    return _register("set", set_id, ItemSetDecl(set_id=set_id, items=tuple(items), bonuses=tuple(pairs), name=name,
                                                archetype=archetype))


# ---------------------------------------------------------------------------------------------------------------------
# Tokens


@dataclass(frozen=True)
class SetTokenDecl:
    key: str
    name: str
    slots: tuple[int, ...]
    ladder: Ladder
    like: int
    entries: tuple[tuple[str, int], ...]  # (tier name, item_template entry), ladder order
    costs: tuple[tuple[str, int], ...]  # (tier name, ItemExtendedCost id), ladder order
    ilvl: int | None = None
    quality: int | None = None
    required_level: int | None = None
    description: str = ""
    columns: tuple[tuple[str, object], ...] = ()
    sets: tuple[int, ...] = ()  # item_set() ids in display order; empty: an inert token
    use_spell: int | None = None  # set exactly when `sets` is

    @property
    def where(self) -> str:
        return f"set_token({self.key!r})"

    def entry(self, tier: str) -> int | None:
        return dict(self.entries).get(tier)

    def cost(self, tier: str) -> int | None:
        return dict(self.costs).get(tier)


def set_token(
    key: str, *, name: str, slots, ladder: Ladder, like: int, entries: dict, costs: dict, ilvl: int | None = None,
    quality: int | None = None, required_level: int | None = None, description: str = "", sets=(), use_spell=None,
    **columns,
) -> SetTokenDecl:
    """A set family's token for one slot, minted on every non-deferred tier of `ladder` (see the module docstring).
    `sets` (item_set() ids, display order) and `use_spell` make it usable. `columns` are other `item_template` columns
    for every tier (e.g. `stackable=`)."""
    where = f"set_token({key!r})"
    if not isinstance(key, str) or not _KEY_RE.match(key):
        raise SetDeclarationError(f"{where}: the key must match {_KEY_RE.pattern}")
    if not isinstance(name, str) or not name.strip():
        raise SetDeclarationError(f"{where}: name= is required")
    if not isinstance(ladder, Ladder):
        raise SetDeclarationError(f"{where}: ladder= must be a ladder(...)")
    slots = tuple(slots) if isinstance(slots, (tuple, list)) else (slots,)
    if not slots or any(s not in ARMOR_SLOTS for s in slots) or len(set(slots)) != len(slots):
        raise SetDeclarationError(f"{where}: slots={slots!r} must be distinct armor InventoryTypes "
                                  f"({sorted(ARMOR_SLOTS)})")
    if not _plain_int(like) or like <= 0:
        raise SetDeclarationError(f"{where}: like= must be a stock item_template entry (a stock token)")
    first = ladder.tiers[0]
    if first.explicit:
        if any(v is not None for v in (ilvl, quality, required_level)):
            raise SetDeclarationError(f"{where}: ladder {ladder.name!r} sets every tier's level")
    elif not (_plain_int(ilvl) and 1 <= ilvl <= 300 and _plain_int(quality) and quality in tuple(Quality)
              and _plain_int(required_level) and 0 <= required_level <= 80):
        raise SetDeclarationError(f"{where}: the first tier takes ilvl=, quality= and required_level=")
    tiers = [t.name for t in ladder.tiers if not t.deferred]
    ordered = []
    for label, mapping in (("entries", entries), ("costs", costs)):
        if not isinstance(mapping, dict) or set(mapping) != set(tiers):
            raise SetDeclarationError(f"{where}: {label}= must name exactly the ladder's tiers {tiers}")
        if not all(_plain_int(v) and v > 0 for v in mapping.values()) or len(set(mapping.values())) != len(mapping):
            raise SetDeclarationError(f"{where}: {label}= values must be distinct positive ints")
        ordered.append(tuple((t, mapping[t]) for t in tiers))
    if not isinstance(description, str) or any(c in description for c in LABEL_FORBIDDEN[:2]):
        raise SetDeclarationError(f"{where}: description= must be a string without quotes or backslashes")
    owned = sorted(c for c in columns if c in _TOKEN_OWNED)
    if owned:
        raise SetDeclarationError(f"{where}: {', '.join(owned)} come from the declaration or the tier")
    forced = sorted(c for c in columns if c in TOKEN_FORCED)
    if forced:
        raise SetDeclarationError(f"{where}: {', '.join(forced)} are always -1 on a token (every class and race)")
    spells = sorted(c for c in columns if c in TOKEN_SPELL_COLUMNS)
    if spells:
        raise SetDeclarationError(f"{where}: {', '.join(spells)}: a token's only spell is use_spell=")
    sets = tuple(sets) if isinstance(sets, (tuple, list)) else None
    if sets is None or not all(_plain_int(s) and s > 0 for s in sets) or len(set(sets)) != len(sets):
        raise SetDeclarationError(f"{where}: sets= must be a tuple of distinct item_set() ids")
    if bool(sets) != (use_spell is not None):
        raise SetDeclarationError(f"{where}: sets= and use_spell= go together (neither: an inert token)")
    if use_spell is not None:
        use_spell = _spell_id(where, use_spell)
    decl = SetTokenDecl(
        key=key, name=name, slots=slots, ladder=ladder, like=like, entries=ordered[0], costs=ordered[1],
        ilvl=ilvl, quality=None if quality is None else int(quality), required_level=required_level,
        description=description, columns=tuple(sorted(columns.items())), sets=sets, use_spell=use_spell,
    )
    return _register("token", key, decl)


# ---------------------------------------------------------------------------------------------------------------------
# Vendors


@dataclass(frozen=True)
class SetVendorDecl:
    entry: int
    sets: tuple[int, ...]
    tokens: tuple[str, ...]
    tiers: tuple[str, ...] | None = None  # ladder tier names this vendor sells; None: every tier

    @property
    def where(self) -> str:
        return f"set_vendor({self.entry})"


def set_vendor(entry: int, *, sets, tokens, tiers=None) -> SetVendorDecl:
    """Vendor `entry` trades `tokens` for the `tiers` (every tier when None) of every piece of `sets` (see the module
    docstring)."""
    where = f"set_vendor({entry!r})"
    if not _plain_int(entry) or entry <= 0:
        raise SetDeclarationError(f"{where}: entry must be a creature_template entry")
    sets = tuple(sets) if isinstance(sets, (tuple, list)) else ()
    if not sets or not all(_plain_int(s) and s > 0 for s in sets) or len(set(sets)) != len(sets):
        raise SetDeclarationError(f"{where}: sets= must be a non-empty tuple of distinct item_set() ids")
    tokens = tuple(tokens) if isinstance(tokens, (tuple, list)) else ()
    if not tokens or not all(isinstance(t, str) and _KEY_RE.match(t) for t in tokens) or len(set(tokens)) != len(
            tokens):
        raise SetDeclarationError(f"{where}: tokens= must be a non-empty tuple of distinct set_token() keys")
    if tiers is not None:
        tiers = tuple(tiers) if isinstance(tiers, (tuple, list)) else ()
        if not tiers or not all(isinstance(t, str) and _KEY_RE.match(t) for t in tiers) or len(set(tiers)) != len(
                tiers):
            raise SetDeclarationError(f"{where}: tiers= must be None or a non-empty tuple of distinct tier names")
    return _register("vendor", entry, SetVendorDecl(entry=entry, sets=sets, tokens=tokens, tiers=tiers))


# ---------------------------------------------------------------------------------------------------------------------
# Item costs and item vendors


@dataclass(frozen=True)
class ItemCostDecl:
    cost_id: int
    item: int  # the currency item_template entry
    count: int

    @property
    def where(self) -> str:
        return f"item_cost({self.cost_id})"


def item_cost(cost_id: int, *, item: int, count: int) -> ItemCostDecl:
    """One `ItemExtendedCost` row asking `count` of the item `item` (see the module docstring)."""
    where = f"item_cost({cost_id!r})"
    if not _plain_int(cost_id) or cost_id <= 0:
        raise SetDeclarationError(f"{where}: the cost id must be a positive int (an ItemExtendedCost.dbc id)")
    if not _plain_int(item) or item <= 0:
        raise SetDeclarationError(f"{where}: item= must be an item_template entry")
    if not _plain_int(count) or not 1 <= count <= MAX_COST_COUNT:
        raise SetDeclarationError(f"{where}: count= must be an int from 1 to {MAX_COST_COUNT}")
    return _register("cost", cost_id, ItemCostDecl(cost_id=cost_id, item=item, count=count))


@dataclass(frozen=True)
class ItemVendorLine:
    cost: int
    key: str | None = None  # an item() key and its ladder tier, or
    tier: str | None = None
    entry: int | None = None  # a bare item_template entry


@dataclass(frozen=True)
class ItemVendorDecl:
    entry: int
    items: tuple[ItemVendorLine, ...]

    @property
    def where(self) -> str:
        return f"item_vendor({self.entry})"


def item_vendor(entry: int, *, items) -> ItemVendorDecl:
    """Vendor `entry` sells `items`, each `(item() key, tier name, cost id)` or `(item_template entry, cost id)`, in
    this order (see the module docstring)."""
    where = f"item_vendor({entry!r})"
    if not _plain_int(entry) or entry <= 0:
        raise SetDeclarationError(f"{where}: entry must be a creature_template entry")
    if isinstance(items, (str, bytes)) or not isinstance(items, (tuple, list)) or not items:
        raise SetDeclarationError(f"{where}: items= must be a non-empty tuple of (key, tier, cost) or (entry, cost)")
    lines = []
    for line in items:
        if not isinstance(line, (tuple, list)):
            raise SetDeclarationError(f"{where}: {line!r} must be (key, tier, cost id) or (entry, cost id)")
        if len(line) == 3 and isinstance(line[0], str) and isinstance(line[1], str):
            key, tier, cost = line
            if not _KEY_RE.match(key) or not _KEY_RE.match(tier):
                raise SetDeclarationError(f"{where}: {line!r}: the key and the tier must be snake_case names")
            lines.append(ItemVendorLine(cost=cost, key=key, tier=tier))
        elif len(line) == 2 and _plain_int(line[0]):
            lines.append(ItemVendorLine(cost=line[1], entry=line[0]))
        else:
            raise SetDeclarationError(f"{where}: {line!r} must be (key, tier, cost id) or (entry, cost id)")
        if not _plain_int(lines[-1].cost) or lines[-1].cost <= 0:
            raise SetDeclarationError(f"{where}: {line!r}: the cost id must be a positive int")
        if lines[-1].entry is not None and lines[-1].entry <= 0:
            raise SetDeclarationError(f"{where}: {line!r}: the entry must be an item_template entry")
    identity = [(line.key, line.tier) if line.key is not None else line.entry for line in lines]
    if len(set(identity)) != len(identity):
        raise SetDeclarationError(f"{where}: an item is listed twice")
    return _register("item_vendor", entry, ItemVendorDecl(entry=entry, items=tuple(lines)))
