"""
Zul'Gurub titles (build WP DT-T; designer spec ruling 12, handoff Df-21).

Godslayer: Hakkar's five-aspect kill title, "Godslayer <Name>" (a prefix title like "Gladiator %s"), granted to every
player on the map at the kill, bots included. CharTitles id 178 (the `chartitles` block 178-199) and bit 143 of the
known-titles field (stock uses 0-142; the field holds 192 bits). Hakkar's script grants it with
`player->SetTitle(sCharTitlesStore.LookupEntry(GODSLAYER_TITLE_ID))` (the way `.titles add` does, cs_titles.cpp); the
client reads the same row from patch-Z's CharTitles.dbc.
"""

from lib.dsl.chartitles import char_title

GODSLAYER_TITLE_ID = 178
GODSLAYER_TITLE_BIT = 143

char_title(GODSLAYER_TITLE_ID, "Godslayer %s", "Godslayer %s", bit=GODSLAYER_TITLE_BIT)
