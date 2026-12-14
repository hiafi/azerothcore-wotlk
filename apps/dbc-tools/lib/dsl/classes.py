"""
The class tables a new player class needs (Classless Hero HC1): a `ChrClasses.dbc` row, the create screen's
`CharBaseInfo.dbc` pairs, `SkillRaceClassInfo.dbc` and `CharStartOutfit.dbc` rows, and the class slot of the game tables
(`gt*.dbc`). Declared in `source/world/` (or anywhere a class file may declare); `generate.py` writes the server
overlays and the client files, and `lib/class_tables.py` checks them. This module declares no content.

    from lib.dsl.classes import (
        new_chr_class, char_base_info, skill_race_class_info, override_skill_race_class_info, char_start_outfit,
        gt_class_rows, skill_line,
    )

    new_chr_class(10, "Hero", "HERO", spell_class_set=16)              # mana, no class cinematic, any expansion
    char_base_info(range(1, 12), 10)                                   # every stock race offers class 10
    skill_line(1001, name="Warrior", icon=561)                         # a new class skill line (a spellbook tab)
    skill_race_class_info(2000, skill=43, class_mask=1 << 9)           # swords for class 10, any race
    override_skill_race_class_info(57, add_class=10)                   # a stock row also allows class 10
    char_start_outfit(1000, race=1, class_id=10, sex=0, template=(1, 2, 0))   # Human Paladin male's outfit
    gt_class_rows(10, template=2, melee_crit_base=0.05, regen_mp_per_spt={60: 0.0066},
                  oct_regen_mp=lambda level, template_value: template_value)

**Server and client.** A new `ChrClasses` row, `SkillRaceClassInfo` and `CharStartOutfit` rows go out as the
`*_dbc` overlay and as a merge over the stock file into patch-Z, `CharBaseInfo` (no server table) only into patch-Z, and
the game table rows as the `gt*_dbc` overlays and `class-rows.tsv`, the input of `patch_gt_tables.py` (patch-Y).
`chr_class()` (a stock row edited, server only) is unchanged.

**Ids** come from `source/ids.yaml`'s blocks: `chrclass` (10), `skillraceclassinfo` and `charstartoutfit`. The stock
files hold class ids 1-9 and 11, SkillRaceClassInfo ids 4-970 and CharStartOutfit ids 1-367.

**Boot order.** Once class 10 has a ChrClasses row and a `playercreateinfo` row, a missing `player_class_stats` row
makes the worldserver exit; the tables above are one import with `playercreateinfo` and `player_class_stats` (HC2).
"""

from __future__ import annotations

from collections.abc import Iterable

from .. import dbcfmt
from .. import gt_class_rows as _gt
from . import registry as _registry
from .enchants import NAME_LANG_MASK, NAME_MAX_LENGTH, _check_block, _empty_row, _plain_int, _register

# ChrClasses name masks of the stock rows (every class but the Death Knight shows its name in all 16 locales).
CHR_CLASS_NAME_MASK = 16712191
CHR_CLASS_GENDER_NAME_MASK = 16712172
MAX_RACE_OR_CLASS = 31  # a race or class is a bit of a 32-bit mask (1 << (id - 1))
MAX_SQL_MASK = 0x7FFFFFFF  # the skillraceclassinfo_dbc masks are signed `int` columns: 0xFFFFFFFF is stored as -1
MAX_OUTFIT_ITEMS = 24  # MAX_OUTFIT_ITEMS (DBCStructure.h)
UNUSED_OUTFIT_SLOT = -1  # what the stock rows hold in an unused ItemID / DisplayItemID / InventoryType slot

# DBCStructure.h's ChrClassesEntry names, the same aliases `chr_class()` takes for the columns the core reads.
_CHRCLASS_COLUMN_KWARGS = {
    "power_type": "DisplayPower", "spell_class_set": "SpellClassSet",
    "field01": "Field01", "flags": "Flags", "cinematic": "CinematicSequenceID",
    "required_expansion": "Required_Expansion",
}
_SRCI_KWARGS = {
    "skill": "SkillID", "race_mask": "RaceMask", "class_mask": "ClassMask", "flags": "Flags", "min_level": "MinLevel",
    "tier": "SkillTierID", "cost_index": "SkillCostIndex",
}


def _check_byte_id(label: str, value, what: str) -> int:
    if not _plain_int(value) or not 1 <= value <= MAX_RACE_OR_CLASS:
        raise ValueError(f"{label}: {what} {value!r} must be an int in 1-{MAX_RACE_OR_CLASS} (a bit of a 32-bit mask)")
    return int(value)


def _check_text(label: str, value, *, allow_empty: bool = False) -> str:
    one_line = isinstance(value, str) and "\n" not in value and "\r" not in value
    if not one_line or (not allow_empty and not value.strip()) or len(value) > NAME_MAX_LENGTH:
        raise ValueError(f"{label}: must be a one-line string of at most {NAME_MAX_LENGTH} characters, got {value!r}")
    return value


def _check_mask(label: str, value, what: str) -> int:
    """A 32-bit mask as the signed value the SQL column and the stock read hold: 0xFFFFFFFF (all bits) is -1."""
    if _plain_int(value) and MAX_SQL_MASK < value <= 0xFFFFFFFF:
        value -= 1 << 32
    if not _plain_int(value) or not -(1 << 31) <= value <= MAX_SQL_MASK:
        raise ValueError(f"{label}: {what} {value!r} must be a 32-bit mask (0 = any, -1 or 0xFFFFFFFF = every bit)")
    return int(value)


def _non_negative(label: str, value, what: str) -> int:
    if not _plain_int(value) or not 0 <= value <= 0x7FFFFFFF:
        raise ValueError(f"{label}: {what} {value!r} must be an int in 0..{0x7FFFFFFF}")
    return int(value)


# ---------------------------------------------------------------------------------------------------------------------
# ChrClasses


def new_chr_class(
    class_id: int, name: str, filename: str, *, power_type: int = 0, spell_class_set: int, pet_name_token: str = "PET",
    field01: int = 0, flags: int = 2, cinematic: int = 0, required_expansion: int = 0,
) -> dict:
    """Declares a NEW `ChrClasses` row (`class_id` from the `chrclass` block, a class the stock file lacks): `name` is
    the enUS class name, `filename` the token the client's `UnitClass` returns and its class color, icon and texture
    tables key on (upper case, `HERO`). `power_type` is the `DisplayPower` (0 mana, 1 rage, 3 energy, 6 runic power),
    `spell_class_set` the `SpellFamilyName` the stock spell-mod lookup gates on, `cinematic` the class's first-login
    cinematic (0: the race's intro plays, `ChrClasses.CinematicSequence` before `ChrRaces`'s at
    CharacterHandler.cpp:887-898), `required_expansion` the account expansion the class needs
    (CharacterHandler.cpp:325).
    `pet_name_token` is the client's `PetNameToken` string ("PET" on nine stock classes, "DEMON" on the Warlock, "" for
    none): a string offset in the client file, so only the patch-Z row carries it; the server column is an int the core
    never reads (DBCfmt.h `x`) and stays 0.
    `field01` and `flags` are columns the core never reads (stock `Flags`: 2 mage, priest and rogue; 58 paladin); the
    client may. The female and male name columns stay empty like every stock row (one class name for both).

    Unlike `chr_class()` (a server-only edit of a stock row) this row also goes into patch-Z's `ChrClasses.dbc`: the
    create screen's class buttons, `UnitClass` and the class tables are built from the client's own copy. Returns the
    row."""
    caller = f"new_chr_class({class_id!r})"
    class_id = _check_block(caller, "chrclass", class_id)
    _check_text(f"{caller}: name", name)
    if not isinstance(filename, str) or not filename.isalpha() or not filename.isupper():
        raise ValueError(f"{caller}: filename {filename!r} must be an upper case token of letters "
                         f"(the UnitClass token)")
    row = _empty_row(dbcfmt.CHRCLASSES, class_id)
    row["Name_Lang_enUS"] = name
    row["Name_Lang_Mask"] = CHR_CLASS_NAME_MASK
    row["Name_Female_Lang_Mask"] = CHR_CLASS_GENDER_NAME_MASK
    row["Name_Male_Lang_Mask"] = CHR_CLASS_GENDER_NAME_MASK
    row["Filename"] = filename
    _check_text(f"{caller}: pet_name_token", pet_name_token, allow_empty=True)
    row["_pet_name_token"] = pet_name_token  # bookkeeping: the client row's string (the server column stays 0)
    values = {"power_type": power_type, "spell_class_set": spell_class_set,
              "field01": field01, "flags": flags, "cinematic": cinematic, "required_expansion": required_expansion}
    for key, value in values.items():
        row[_CHRCLASS_COLUMN_KWARGS[key]] = _non_negative(caller, value, key)
    row["_client"] = True  # bookkeeping: generate.py merges it into patch-Z (a chr_class() override stays server-only)
    return _register("chr_classes", caller, row)


# ---------------------------------------------------------------------------------------------------------------------
# CharBaseInfo


def char_base_info(races: int | Iterable[int], class_id: int) -> list[dict]:
    """Declares the `CharBaseInfo.dbc` pair(s) (race, `class_id`): the create screen offers the class for those races.
    `races` is one race id or an iterable of them (`range(1, 12)`: the eleven stock races; a custom race takes its own
    id). Client-only (patch-Z): the server reads no such table, it takes the combination from `playercreateinfo`.
    Returns the rows."""
    caller = f"char_base_info({races!r}, {class_id!r})"
    class_id = _check_byte_id(caller, class_id, "class")
    if _plain_int(races):
        race_list = [races]
    elif isinstance(races, Iterable) and not isinstance(races, (str, bytes)):
        race_list = list(races)
    else:
        raise ValueError(f"{caller}: races must be a race id or an iterable of them, got {races!r}")
    if not race_list:
        raise ValueError(f"{caller}: no race given")
    rows = []
    for race in race_list:
        race = _check_byte_id(caller, race, "race")
        row = {"RaceID": race, "ClassID": class_id, "id": f"{race}:{class_id}"}
        rows.append(_register("char_base_infos", caller, row))
    return rows


# ---------------------------------------------------------------------------------------------------------------------
# SkillRaceClassInfo


def _srci_row(caller: str, row_id: int, values: dict) -> dict:
    row = _empty_row(dbcfmt.SKILLRACECLASSINFO, row_id)
    for column in _SRCI_KWARGS.values():
        row[column] = values[column]
    if not _plain_int(row["SkillID"]) or row["SkillID"] <= 0:
        raise ValueError(f"{caller}: skill {row['SkillID']!r} must be a positive SkillLine id")
    for column in ("RaceMask", "ClassMask"):
        row[column] = _check_mask(caller, row[column], column)
    for column in ("Flags", "MinLevel", "SkillTierID", "SkillCostIndex"):
        _non_negative(caller, row[column], column)
    return row


def skill_race_class_info(
    row_id: int, *, skill: int, class_mask: int, race_mask: int = 0, flags: int = 0, min_level: int = 0,
    tier: int = 0, cost_index: int = 0,
) -> dict:
    """Declares a NEW `SkillRaceClassInfo` row (`row_id` from the `skillraceclassinfo` block): skill `skill` (a
    `SkillLine` id) is allowed for the classes in `class_mask` (`1 << (class - 1)`, bit 9 = class 10) and the races in
    `race_mask` (0 = any race, the wildcard of GetSkillRaceClassInfo; -1 or 0xFFFFFFFF = every bit, which the stock
    class spec skill rows hold). Masks are stored as the signed 32-bit value (-1), the SQL column's type. `flags` is the
    stock `Flags` (1040 on the weapon and language rows), `tier` the `SkillTierID` the rank cap comes from
    (`SkillTiers.dbc`, read by `Player::_LoadSkills` as `SkillTierID`), `min_level` and `cost_index` the stock columns
    the core ignores. `Player::_LoadSkills` deletes a skill with no row matching the character's race and class, so a
    class needs one for every skill it keeps; a stock row that already covers the skill for every class but the new one
    is easier to extend with `override_skill_race_class_info(id, add_class=...)`. Returns the row."""
    caller = f"skill_race_class_info({row_id!r})"
    row_id = _check_block(caller, "skillraceclassinfo", row_id)
    values = {"SkillID": skill, "RaceMask": race_mask, "ClassMask": class_mask, "Flags": flags, "MinLevel": min_level,
              "SkillTierID": tier, "SkillCostIndex": cost_index}
    return _register("skill_race_class_infos", caller, _srci_row(caller, row_id, values))


def override_skill_race_class_info(row_id: int, *, add_class: int | None = None, **changed) -> dict:
    """Re-declares the STOCK `SkillRaceClassInfo` row `row_id` (not a new one) with only the named columns changed:
    `skill`, `race_mask`, `class_mask`, `flags`, `min_level`, `tier`, `cost_index`, and `add_class=N` which ORs class
    N's bit into the stock `ClassMask` (a row that already means "any class", mask 0, stays as it is). Dropping the
    declaration restores the stock row. The overlay row replaces the whole row, so every column starts at the stock
    value, including a -1 (0xFFFFFFFF) mask: `override_skill_race_class_info(57, add_class=10)` keeps row 57's
    race mask on the server and client halves. A class mask of -1 already covers every class, `add_class` leaves it."""
    caller = f"override_skill_race_class_info({row_id!r})"
    stock_rows = _registry._require_live("skillraceclassinfo_rows", "override_skill_race_class_info")
    if not stock_rows:
        raise _registry.MissingStockFileError(
            "override_skill_race_class_info(): the stock SkillRaceClassInfo index is empty - "
            "var/extractors/dbc/SkillRaceClassInfo.dbc is missing on this checkout. Copy it from the worldserver's "
            "DBC directory (ac-worldserver:/azerothcore/env/dist/data/dbc/SkillRaceClassInfo.dbc) into "
            "var/extractors/dbc/."
        )
    stock = stock_rows.get(row_id)
    if stock is None:
        raise ValueError(f"{caller}: no stock SkillRaceClassInfo row {row_id} ({len(stock_rows)} stock rows are "
                         f"loaded); use skill_race_class_info() for a new row")
    unknown = [key for key in changed if key not in _SRCI_KWARGS]
    if unknown:
        raise KeyError(f"{caller}: no such column(s): {', '.join(sorted(unknown))} - valid: {', '.join(_SRCI_KWARGS)}")
    values = {column: stock[column] for column in _SRCI_KWARGS.values()}
    for key, value in changed.items():
        values[_SRCI_KWARGS[key]] = value
    if add_class is not None:
        bit = 1 << (_check_byte_id(caller, add_class, "add_class") - 1)
        if values["ClassMask"]:
            values["ClassMask"] |= bit
    row = _srci_row(caller, row_id, values)
    row["_override"] = True  # bookkeeping: a stock id, outside the block
    return _register("skill_race_class_infos", caller, row)


# ---------------------------------------------------------------------------------------------------------------------
# SkillLine


SKILL_CATEGORY_CLASS = 7  # SkillLine.CategoryID of the class lines (the spellbook tabs)
SKILL_NAME_MASK = 16712190  # the stock rows' DisplayName_Lang_Mask: every locale but the first and last
SKILL_DESCRIPTION_MASK = 16712188
SKILL_VERB_MASK = 16712172


def skill_line(row_id: int, *, name: str, icon: int, category: int = SKILL_CATEGORY_CLASS) -> dict:
    """Declares a NEW `SkillLine.dbc` row (`row_id` from the `skillline` block): `name` is the enUS display name (the
    spellbook tab's tooltip, the Skills pane row), `icon` a `SpellIcon.dbc` id (the spellbook tab's picture), `category`
    the `SkillLine.CategoryID` (7 = a class line, which the client shows as a spellbook tab when the skill's
    `SkillRaceClassInfo` row has `Flags` 1040 like the stock spec lines). Every other column is empty or 0, like a stock
    class line. A class line the character does not hold has no tab; the skill is granted by a script (a
    `SkillLineAbility` row with `AcquireMethod` 0 teaches nothing and grants nothing, `Player::_addSpell`).

    Both halves go out like `override_skill_line()`: the server `skillline_dbc` overlay and the row merged over the
    stock file into patch-Z. `Player::_LoadSkills` deletes a skill without a `SkillRaceClassInfo` row, so the line also
    needs `skill_race_class_info()`. Returns the row."""
    caller = f"skill_line({row_id!r})"
    row_id = _check_block(caller, "skillline", row_id)
    _check_text(f"{caller}: name", name)
    row = _empty_row(dbcfmt.SKILLLINE, row_id)
    row["CategoryID"] = _non_negative(caller, category, "category")
    row["DisplayName_Lang_enUS"] = name
    row["DisplayName_Lang_Mask"] = SKILL_NAME_MASK
    row["Description_Lang_Mask"] = SKILL_DESCRIPTION_MASK
    row["SpellIconID"] = _non_negative(caller, icon, "icon")
    row["AlternateVerb_Lang_Mask"] = SKILL_VERB_MASK
    return _register("skill_lines", caller, row)


# ---------------------------------------------------------------------------------------------------------------------
# CharStartOutfit


def _outfit_items(caller: str, items, item_rows) -> list[tuple[int, int, int]]:
    """`items` as `(item id, display info id, inventory type)` triples. A bare id is looked up in the stock
    `Item.dbc`; a custom item (above 56806) is given as the full triple, its row is not in the stock file."""
    if len(items) > MAX_OUTFIT_ITEMS:
        raise ValueError(f"{caller}: {len(items)} items, an outfit holds at most {MAX_OUTFIT_ITEMS}")
    out = []
    for item in items:
        if _plain_int(item):
            rows = _registry._require_live("item_dbc_rows", "char_start_outfit(items=<bare ids>)") \
                if item_rows is None else item_rows
            row = rows.get(item)
            if row is None:
                raise ValueError(f"{caller}: item {item} is not in the stock Item.dbc - give a custom item as "
                                 f"(item id, ItemDisplayInfo id, inventory type)")
            item = (item, row["DisplayInfoID"], row["InventoryType"])
        if not isinstance(item, (tuple, list)) or len(item) != 3 or not all(_plain_int(v) for v in item):
            raise ValueError(f"{caller}: item {item!r} must be an item id or an (item id, display id, "
                             f"inventory type) triple")
        out.append(tuple(int(v) for v in item))
    return out


def char_start_outfit(
    row_id: int, *, race: int, class_id: int, sex: int, template: tuple[int, int, int] | None = None,
    items: list | None = None,
) -> dict:
    """Declares a NEW `CharStartOutfit` row (`row_id` from the `charstartoutfit` block): the items a `race`, `class_id`,
    `sex` (0 male, 1 female) character is created with, which `Player::Create` equips and the create screen shows.
    `template=(race, class, sex)` copies the items of that stock row, `items` lists them (up to 24; a bare id is looked
    up in the stock `Item.dbc`, a custom item is an `(item id, ItemDisplayInfo id, inventory type)` triple). With both,
    `items` replaces the template's list. Unused slots are -1 like the stock file. One row per (race, class, sex):
    the server keys the outfit on it. Returns the row."""
    caller = f"char_start_outfit({row_id!r})"
    row_id = _check_block(caller, "charstartoutfit", row_id)
    race = _check_byte_id(caller, race, "race")
    class_id = _check_byte_id(caller, class_id, "class")
    if sex not in (0, 1) or not _plain_int(sex):
        raise ValueError(f"{caller}: sex {sex!r} must be 0 (male) or 1 (female)")
    if template is None and not items:
        raise ValueError(f"{caller}: give template=(race, class, sex) or items=[...]")
    for other in _registry._require_active().char_start_outfits:
        if (other["RaceID"], other["ClassID"], other["SexID"]) == (race, class_id, sex):
            raise ValueError(f"{caller}: outfit {other['ID']} already covers race {race}, class {class_id}, sex {sex}")
    row = _empty_row(dbcfmt.CHARSTARTOUTFIT, row_id)
    row.update(RaceID=race, ClassID=class_id, SexID=sex, OutfitID=0)
    triples: list[tuple[int, int, int]] = []
    if template is not None:
        if not isinstance(template, (tuple, list)) or len(template) != 3:
            raise ValueError(f"{caller}: template must be (race, class, sex), got {template!r}")
        rows = _registry._require_live("charstartoutfit_rows", "char_start_outfit(template=)")
        if not rows:
            raise _registry.MissingStockFileError(
                "char_start_outfit(): the stock CharStartOutfit index is empty - var/extractors/dbc/"
                "CharStartOutfit.dbc is missing on this checkout. Copy it from the worldserver's DBC directory "
                "(ac-worldserver:/azerothcore/env/dist/data/dbc/CharStartOutfit.dbc) into var/extractors/dbc/."
            )
        source = next((r for r in rows.values()
                       if (r["RaceID"], r["ClassID"], r["SexID"]) == tuple(template)), None)
        if source is None:
            raise ValueError(f"{caller}: no stock outfit for race/class/sex {tuple(template)}")
        for slot in range(1, MAX_OUTFIT_ITEMS + 1):
            triples.append((source[f"ItemID_{slot}"], source[f"DisplayItemID_{slot}"], source[f"InventoryType_{slot}"]))
    if items:
        triples = _outfit_items(caller, items, None)
    triples += [(UNUSED_OUTFIT_SLOT,) * 3] * (MAX_OUTFIT_ITEMS - len(triples))
    for slot, (item, display, inventory) in enumerate(triples, start=1):
        row[f"ItemID_{slot}"], row[f"DisplayItemID_{slot}"], row[f"InventoryType_{slot}"] = item, display, inventory
    return _register("char_start_outfits", caller, row)


# ---------------------------------------------------------------------------------------------------------------------
# Game tables


def _check_templates(caller: str, store: str, template, class_id: int) -> int | tuple[int, ...]:
    """One template class, or a tuple of distinct ones (their mean); none may be `class_id` or outside the slots."""
    many = isinstance(template, (tuple, list))
    classes = list(template) if many else [template]
    if many and len(classes) < 2:
        raise ValueError(f"{caller}: the {store} template {template!r} must name at least two classes to average")
    if len(set(classes)) != len(classes):
        raise ValueError(f"{caller}: the {store} template {template!r} names a class twice")
    checked = []
    for template_class in classes:
        template_class = _check_byte_id(caller, template_class, "template class")
        if template_class > _gt.MAX_CLASS_SLOT:
            raise ValueError(f"{caller}: template class {template_class} is outside the stock slots")
        if template_class == class_id:
            raise ValueError(f"{caller}: template class {template_class} is the class itself - its rows are the "
                             f"result of the last run, so an override would compound on every run")
        checked.append(template_class)
    return tuple(checked) if many else checked[0]


def gt_class_rows(class_id: int, *, template: int | tuple[int, ...] | dict[str, int | tuple[int, ...]],
                  stores: Iterable[str] | None = None, **overrides):
    """Declares class `class_id`'s slot of the game tables the crit and regen formulas read, copied from a template
    class's slot with the overrides laid over. The stock files already hold the slot (11 class slots, class 10 a
    placeholder), so this replaces rows: server `gt*_dbc` SQL and the patch-Y client copy (`class-rows.tsv`).
    `class_id` must be a class declared by `new_chr_class()` (generate.py refuses a stock class, whose rows the ratings
    patch and the live tables own); `template` is another class and may not be `class_id` itself.

    `template`: the class whose rows are copied (`2`), a tuple of classes whose rows are averaged per level or rating
    (`(2, 3, 5)`: the mean, as a float32), or `{store: class or tuple}` with a `"default"` key for the stores not
    named. `stores`: restrict to some of the stores (default: all). The stores (keyword names) are:
    `melee_crit`, `spell_crit`, `regen_hp_per_spt`, `oct_regen_hp`, `regen_mp_per_spt`, `oct_regen_mp` (per level 1-100;
    the last is client-only) and `melee_crit_base`, `spell_crit_base` (one row per class), plus `class_rating_scalar`
    (per combat rating 0-31, `Player::GetRatingMultiplier`: class 10's stock rows are 0.0, so every combat rating
    converts to 0% until it is declared).

    An override is a number (every row of the class), a `{level or rating: value}` dict (only those) or a callable
    `(level or rating, template value) -> value`. Returns the number of rows declared."""
    caller = f"gt_class_rows({class_id!r})"
    class_id = _check_byte_id(caller, class_id, "class")
    if class_id > _gt.MAX_CLASS_SLOT:
        raise ValueError(f"{caller}: the stock gt files hold class slots 1-{_gt.MAX_CLASS_SLOT}")
    chosen = list(_gt.STORES_BY_SHORT) if stores is None else list(stores)
    repeated = sorted({name for name in chosen if chosen.count(name) > 1})
    if repeated:
        raise ValueError(f"{caller}: stores= names {', '.join(repeated)} more than once")
    unknown = [name for name in [*chosen, *overrides] if name not in _gt.STORES_BY_SHORT]
    if unknown:
        raise KeyError(f"{caller}: no such store(s): {', '.join(sorted(set(unknown)))} - valid: "
                       f"{', '.join(_gt.STORES_BY_SHORT)}")
    stray = [name for name in overrides if name not in chosen]
    if stray:
        raise ValueError(f"{caller}: override(s) for store(s) outside stores=: {', '.join(stray)}")
    templates = template if isinstance(template, dict) else {"default": template}
    sources = _registry._require_live("gt_rows", "gt_class_rows")
    declared = 0
    registry = _registry._require_active()
    _register("gt_class_slots", caller, {"id": class_id, "ID": class_id})
    for name in chosen:
        store = _gt.STORES_BY_SHORT[name]
        template_class = templates.get(name, templates.get("default"))
        if template_class is None:
            raise ValueError(f"{caller}: template names no class for {name} and has no 'default'")
        template_class = _check_templates(caller, name, template_class, class_id)
        source = sources.get(name)
        if source is None:
            raise _registry.MissingStockFileError(
                f"gt_class_rows(): the stock {store.dbc_file} is missing from var/extractors/dbc/ - copy it from the "
                f"worldserver's DBC directory (ac-worldserver:/azerothcore/env/dist/data/dbc/"
                f"{store.dbc_file[0].lower() + store.dbc_file[1:]}) as {store.dbc_file}"
            )
        rows = _gt.build_rows(store, class_id, template_class, source, overrides.get(name),
                                               caller=caller)
        getattr(registry, store.registry_key).extend(rows)
        declared += len(rows)
    return declared
