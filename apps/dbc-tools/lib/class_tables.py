"""
The generate.py side of lib/dsl/classes.py (Classless Hero HC1): the client rows of the declared class tables and the
checks that need the stock files.

`*_client_rows()` are the patch-Z half: the declared rows as client DBC rows keyed like the file (`ID`, or the
`(RaceID, ClassID)` pair for CharBaseInfo), merged over the stock file by generate.py exactly like CharTitles. The
server half is the SPELL_TABLES entries (`chrclasses_dbc`, `skillraceclassinfo_dbc`, `charstartoutfit_dbc`, the
`gt*_dbc` overlays). Only a `new_chr_class()` row (flagged `_client`) goes to the client; a `chr_class()` override of a
stock row stays server-only.

`check()` needs the stock `var/extractors/dbc/` files, but only for what is declared (a run that declares none reads
nothing). Nothing else catches these, so each would ship silently: a declared id that replaces a stock row, an outfit
that shadows a stock (race, class, sex), a class nobody defines that a row or a game table slot points at, a pair the
stock file already has.
"""

from __future__ import annotations

from collections.abc import Callable
from pathlib import Path

from . import dbcfmt, gt_class_rows

CHR_CLASSES, SKILLS, OUTFITS, BASE_INFOS, GT_SLOTS = (
    "chr_classes", "skill_race_class_infos", "char_start_outfits", "char_base_infos", "gt_class_slots",
)
KEYS = (CHR_CLASSES, SKILLS, OUTFITS, BASE_INFOS, GT_SLOTS)


def declared_any(dsl_classes: dict[str, list[dict]]) -> bool:
    """True when anything of lib/dsl/classes.py is declared (a `chr_class()` override is not)."""
    return any(row.get("_client") for row in dsl_classes.get(CHR_CLASSES, [])) or any(
        dsl_classes.get(key) for key in (SKILLS, OUTFITS, BASE_INFOS, GT_SLOTS)
    )


def copy_command(table: dbcfmt.DbcTable) -> str:
    from . import state  # noqa: PLC0415

    return (f"docker cp ac-worldserver:/azerothcore/env/dist/data/dbc/{table.dbc_filename} "
            f"{state.BASE_DBC_DIR}/")


def _client(table: dbcfmt.DbcTable, rows) -> dict:
    return {table.row_key(r): {c: r[c] for c in table.columns} for r in rows}


def chr_class_client_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """The `new_chr_class()` rows as ChrClasses.dbc rows keyed by ID (a `chr_class()` override is left out), in the
    client layout: PetNameToken is the row's token string, not the server column's 0."""
    rows = _client(dbcfmt.CHRCLASSES_CLIENT, (r for r in dsl_rows if r.get("_client")))
    for row in (r for r in dsl_rows if r.get("_client")):
        rows[int(row["ID"])]["PetNameToken"] = row["_pet_name_token"]
    return rows


def skill_race_class_client_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    return _client(dbcfmt.SKILLRACECLASSINFO, dsl_rows)


def char_start_outfit_client_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    return _client(dbcfmt.CHARSTARTOUTFIT, dsl_rows)


def char_base_info_client_rows(dsl_rows: list[dict]) -> dict[tuple, dict]:
    return _client(dbcfmt.CHARBASEINFO, dsl_rows)


def client_rows(dsl_classes: dict[str, list[dict]]) -> dict[dbcfmt.DbcTable, dict]:
    """The patch-Z rows by table, for generate.py's `new_rows_by_table`."""
    return {
        dbcfmt.CHRCLASSES_CLIENT: chr_class_client_rows(dsl_classes.get(CHR_CLASSES, [])),
        dbcfmt.SKILLRACECLASSINFO: skill_race_class_client_rows(dsl_classes.get(SKILLS, [])),
        dbcfmt.CHARSTARTOUTFIT: char_start_outfit_client_rows(dsl_classes.get(OUTFITS, [])),
        dbcfmt.CHARBASEINFO: char_base_info_client_rows(dsl_classes.get(BASE_INFOS, [])),
    }


def stock_loader(table: dbcfmt.DbcTable, base_dir: Path | None = None) -> Callable[[], dict | None]:
    """`() -> {key: stock row}` (the stock client file, plus the base SQL dump of a server table), or None when the
    extracted file is absent."""
    from . import state  # noqa: PLC0415

    def load() -> dict | None:
        directory = Path(base_dir) if base_dir is not None else state.BASE_DBC_DIR
        if not (directory / table.dbc_filename).is_file():
            return None
        if not table.has_index:  # CharBaseInfo: the client file alone
            return {table.row_key(r): r for r in state.read_dbc_cached(directory / table.dbc_filename, table)}
        return state.load_stock_rows(table)

    return load


def _class_bits(mask: int) -> list[int]:
    return [bit + 1 for bit in range(32) if mask >> bit & 1]


def check(
    dsl_classes: dict[str, list[dict]], *, load_stock: Callable[[dbcfmt.DbcTable], dict | None],
    stock_directory: Path | None = None,
) -> list[str]:
    """The whole-run errors. `load_stock(table)`: `stock_loader(table)()`; `stock_directory`: where the stock gt files
    are (default `var/extractors/dbc/`). A run that declares nothing returns [] without reading a file."""
    if not declared_any(dsl_classes):
        return []
    from . import state  # noqa: PLC0415

    errors: list[str] = []
    stocks: dict[str, dict | None] = {}

    def stock(table: dbcfmt.DbcTable) -> dict:
        if table.name not in stocks:
            stocks[table.name] = load_stock(table)
            if stocks[table.name] is None:
                errors.append(f"{table.dbc_filename} is missing from var/extractors/dbc/ (the class tables need the "
                              f"stock file as the base layer); run: {copy_command(table)}")
        return stocks[table.name] or {}

    new_classes = {int(r["ID"]) for r in dsl_classes.get(CHR_CLASSES, []) if r.get("_client")}
    known_classes = set(stock(dbcfmt.CHRCLASSES)) | new_classes
    for class_id in sorted(new_classes & set(stock(dbcfmt.CHRCLASSES))):
        errors.append(f"new_chr_class({class_id}): {class_id} is a stock ChrClasses id (use chr_class() to edit it)")

    def need_class(label: str, class_id: int) -> None:
        if class_id not in known_classes:
            errors.append(f"{label}: class {class_id} is neither a stock ChrClasses row nor declared by "
                          f"new_chr_class()")

    for row in dsl_classes.get(SKILLS, []):
        row_id = int(row["ID"])
        label = f"skill_race_class_info({row_id})"
        if not row.get("_override") and row_id in stock(dbcfmt.SKILLRACECLASSINFO):
            errors.append(f"{label}: {row_id} is a stock SkillRaceClassInfo id (use override_skill_race_class_info())")
        # an override keeps the stock row's classes (this checkout's stock list may be partial): check the added ones
        added = int(row["ClassMask"]) & ~int(stock(dbcfmt.SKILLRACECLASSINFO).get(row_id, {}).get("ClassMask", 0)) \
            if row.get("_override") else int(row["ClassMask"])
        for class_id in _class_bits(added) if int(row["ClassMask"]) != -1 else ():  # -1: every class
            need_class(label, class_id)
    outfits = dsl_classes.get(OUTFITS, [])
    taken = {(r["RaceID"], r["ClassID"], r["SexID"]): int(i)
             for i, r in (stock(dbcfmt.CHARSTARTOUTFIT).items() if outfits else ())}
    for row in outfits:
        row_id, triple = int(row["ID"]), (row["RaceID"], row["ClassID"], row["SexID"])
        label = f"char_start_outfit({row_id})"
        if row_id in stock(dbcfmt.CHARSTARTOUTFIT):
            errors.append(f"{label}: {row_id} is a stock CharStartOutfit id")
        if triple in taken:
            errors.append(f"{label}: stock outfit {taken[triple]} already covers race {triple[0]}, class {triple[1]}, "
                          f"sex {triple[2]}")
        need_class(label, int(row["ClassID"]))
    for row in dsl_classes.get(BASE_INFOS, []):
        label = f"char_base_info({row['RaceID']}, {row['ClassID']})"
        if (row["RaceID"], row["ClassID"]) in stock(dbcfmt.CHARBASEINFO):
            errors.append(f"{label}: the stock CharBaseInfo.dbc already has this pair")
        need_class(label, int(row["ClassID"]))
    for row in dsl_classes.get(GT_SLOTS, []):
        label = f"gt_class_rows({row['id']})"
        if int(row["id"]) in stock(dbcfmt.CHRCLASSES):
            errors.append(f"{label}: {row['id']} is a stock class - only a class declared by new_chr_class() may "
                          f"replace its game table slot")
        else:
            need_class(label, int(row["id"]))
    directory = Path(stock_directory) if stock_directory is not None else state.BASE_DBC_DIR
    errors += gt_class_rows.check(dsl_classes, directory)
    return errors
