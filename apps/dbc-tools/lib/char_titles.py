"""
The generate.py side of lib/dsl/chartitles.py (Zul'Gurub DT-T): the client rows of the declared titles and the checks
that need the stock file.

`client_rows(dsl_rows)` is the patch-Z half: the declared rows as CharTitles.dbc rows keyed by ID, merged over the
stock file by generate.py exactly like SkillLine (the server half is the SPELL_TABLES `chartitles_dbc` entry).

`check()` needs the stock `var/extractors/dbc/CharTitles.dbc`. Nothing else catches these, so each would ship
silently: the server grants the title and the client shows a blank name (a missing stock file leaves the patch step
"SKIPPING" the table), or two titles share one bit in the known-titles field and are granted and lost together (a
declared bit that a stock title already uses). A run that declares no title never reads the file.
"""

from __future__ import annotations

from collections.abc import Callable
from pathlib import Path

from . import dbcfmt

TABLE = dbcfmt.CHARTITLES
RESERVED_KEY = "char_titles"


def copy_command() -> str:
    return f"docker cp ac-worldserver:/azerothcore/env/dist/data/dbc/{TABLE.dbc_filename} var/extractors/dbc/"


def client_rows(dsl_rows: list[dict]) -> dict[int, dict]:
    """Declared rows as CharTitles.dbc rows keyed by ID (no bookkeeping key such as `id` leaks into the client row)."""
    return {int(r["ID"]): {c: r[c] for c in TABLE.columns} for r in dsl_rows}


def stock_loader(base_dir: Path | None = None) -> Callable[[], dict[int, dict] | None]:
    """`() -> {id: stock row}`, or None when the extracted file is absent."""
    from . import state  # noqa: PLC0415

    def load() -> dict[int, dict] | None:
        directory = Path(base_dir) if base_dir is not None else state.BASE_DBC_DIR
        if not (directory / TABLE.dbc_filename).is_file():
            return None
        return state.load_stock_rows(TABLE)

    return load


def check(dsl_classes: dict[str, list[dict]], *, load_stock: Callable[[], dict[int, dict] | None]) -> list[str]:
    """The whole-run errors: the stock file missing, a declared id that is a stock id, a declared bit a stock title
    uses. `load_stock`: `stock_loader()`."""
    declared = dsl_classes.get(RESERVED_KEY, [])
    if not declared:
        return []
    stock = load_stock()
    if stock is None:
        return [f"{TABLE.dbc_filename} is missing from var/extractors/dbc/ (char_title() needs the stock titles as "
                f"the patch's base layer); run: {copy_command()}"]
    errors: list[str] = []
    stock_bits = {int(r["Mask_ID"]): int(i) for i, r in stock.items()}
    for row in declared:
        title_id, bit = int(row["ID"]), int(row["Mask_ID"])
        if title_id in stock:
            errors.append(f"char_title({title_id}): {title_id} is a stock CharTitles id")
        if bit in stock_bits:
            errors.append(f"char_title({title_id}): bit {bit} is stock title {stock_bits[bit]}'s")
    return errors
