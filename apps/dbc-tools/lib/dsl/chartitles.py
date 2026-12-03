"""
Player titles (Zul'Gurub DT-T): `CharTitles.dbc`, the client + server table behind "Gladiator %s", "%s the Insane" and
the Zul'Gurub raid's "Godslayer %s". Declared in `source/world/` (or anywhere a class file may declare); `generate.py`
writes the server overlay (`chartitles_dbc`) and merges the row over the stock client file into patch-Z.

    from lib.dsl.chartitles import char_title

    char_title(178, "Godslayer %s", bit=143)                         # the same text for both genders
    char_title(179, "%s the Lorekeeper", "%s the Lorekeeperess", bit=144)

**Ids.** A declared row's id sits in `source/ids.yaml`'s `chartitles` block (178-199; stock ends at 177), so a stock row
is never replaced by accident. `bit` is the title's index in the player's known-titles field
(`PLAYER__FIELD_KNOWN_TITLES`: three 64-bit values, 192 bits, `Player::SetTitle` sets `1 << bit`; the chosen title in
`PLAYER_CHOSEN_TITLE` is the title id). Stock uses bits 0-142 one per row, so a declared title takes 143-191, one per
title: two titles on one bit would be granted and lost together. The whole-run check (`lib/char_titles.py`) also
compares the bit against the stock file.

**Text.** `name_male` / `name_female` (the client shows the female form to a female character; omit it to reuse the
male text) are the title with `%s` where the player's name goes: a prefix title "Godslayer %s", a suffix title
"%s the Insane". Exactly one `%s`, one line. Only enUS is filled (the other locales stay empty, like every stock row of
the enUS client file).

**Granting.** Nothing here grants a title. A script calls `player->SetTitle(sCharTitlesStore.LookupEntry(id))`
(`cs_titles.cpp`'s `.titles add` does exactly this); the server refuses an id its `CharTitles.dbc` + `chartitles_dbc`
overlay lacks, and the client shows a blank name without the patched file.
"""

from __future__ import annotations

from .. import dbcfmt
from . import registry as _registry
from .enchants import NAME_LANG_MASK, NAME_MAX_LENGTH, _check_block, _empty_row, _plain_int, _register

# The known-titles field is KNOWN_TITLES_SIZE (3) 64-bit values (Player.h), so a title's bit index is 0-191.
MAX_TITLE_BIT = 191
# Stock 3.3.5a CharTitles.dbc: ids end at 177 and the highest bit index is 142 (one row per bit, 0-142).
STOCK_MAX_TITLE_BIT = 142
# The text the client replaces with the character's name.
NAME_PLACEHOLDER = "%s"


def _check_text(label: str, value) -> str:
    one_line = isinstance(value, str) and "\n" not in value and "\r" not in value
    if not one_line or not value.strip() or len(value) > NAME_MAX_LENGTH:
        raise ValueError(f"{label}: must be a non-empty one-line string of at most {NAME_MAX_LENGTH} characters, "
                         f"got {value!r}")
    if value.count(NAME_PLACEHOLDER) != 1:
        raise ValueError(f"{label}: must contain exactly one {NAME_PLACEHOLDER!r} (the character's name), "
                         f"got {value!r}")
    return value


def char_title(title_id: int, name_male: str, name_female: str | None = None, *, bit: int) -> dict:
    """Declares a `CharTitles` row: title `title_id` (from the `chartitles` block), shown as `name_male` /
    `name_female` (`%s` = the character's name; the female text defaults to the male one) and stored in bit `bit`
    (143-191) of the known-titles field. Returns the row."""
    caller = f"char_title({title_id!r})"
    title_id = _check_block(caller, "chartitles", title_id)
    _check_text(f"{caller}: name_male", name_male)
    _check_text(f"{caller}: name_female", name_male if name_female is None else name_female)
    if not _plain_int(bit) or not STOCK_MAX_TITLE_BIT < bit <= MAX_TITLE_BIT:
        raise ValueError(
            f"{caller}: bit {bit!r} must be an int in {STOCK_MAX_TITLE_BIT + 1}-{MAX_TITLE_BIT} (stock titles use "
            f"bits 0-{STOCK_MAX_TITLE_BIT}; the known-titles field holds {MAX_TITLE_BIT + 1} bits)"
        )
    taken = {int(r["Mask_ID"]): int(r["ID"]) for r in _registry._require_active().char_titles}
    if bit in taken:
        raise ValueError(f"{caller}: bit {bit} is already title {taken[bit]}'s (one title per bit)")
    row = _empty_row(dbcfmt.CHARTITLES, title_id)
    row["Name_Lang_enUS"] = name_male
    row["Name_Lang_Mask"] = NAME_LANG_MASK
    row["Name1_Lang_enUS"] = name_male if name_female is None else name_female
    row["Name1_Lang_Mask"] = NAME_LANG_MASK
    row["Mask_ID"] = int(bit)
    return _register("char_titles", caller, row)
