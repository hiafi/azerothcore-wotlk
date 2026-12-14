"""
The Classless Hero's ability list (Classless Hero HC6, `.agents/plans/classless-hero/classless-hero.STAGE-HC6-HANDOFF.md`,
decisions 46-50): what a Hero may learn from the ability selector, and where its spells sit in the spellbook.

`write_class_advancement.py` builds the per-class ability table (the same one `ClassAdvancementData.lua` shows the
client) and calls this module for the two server outputs written from it:

- `source/world/hero_abilities.json`, the input of `source/world/hero_abilities.py`: one `SkillLineAbility` row per
  ability (`ClassMask` 512, `SkillLine` = the class's Hero line) so a Hero's spells sort onto one spellbook tab per
  class (decision 12B). generate.py writes them as the `skilllineability_dbc` overlay and into patch-Z.
- `rev_classless_hero_abilities.sql`, the world table `hero_ability` the server validates a learn against
  (`src/server/game/Entities/Unit/HeroAbilities.h`): spell, class, learn level, kind and race mask.

Pure functions over the table dict, so the tests need no DBCs.
"""

from __future__ import annotations

import json
from collections.abc import Iterable

HERO_CLASS = 10
HERO_CLASS_MASK = 1 << (HERO_CLASS - 1)
SKILL_LINE_BASE = 1000  # a class's Hero skill line is 1000 + its class id (source/ids.yaml `skillline`, 1001-1011)
SLA_ID_START = 32200  # source/ids.yaml reservations.hero_abilities
SLA_ID_END = 32999
SRCI_ID_BASE = 2100  # the Hero lines' SkillRaceClassInfo rows are 2100 + the class id (block 2000-2999)
SRCI_FLAGS = 1040  # the stock spec lines' value: ALWAYS_MAX_VALUE (0x10) and the spellbook tab flag (0x400)

KIND_CODES = {"trainer": 0, "start": 1, "talent": 2}

# Race bits of the two factions (ChrRaces ids 1 Human, 3 Dwarf, 4 Night Elf, 7 Gnome, 11 Draenei / 2 Orc, 5 Undead,
# 6 Tauren, 8 Troll, 10 Blood Elf). A faction spell is learnable by every race of the faction (ruling 48A), not just
# the races of the class the stock row names (Bloodlust is a Horde spell, 162 = Orc, Tauren, Troll on the shaman line).
ALLIANCE_RACES = 1101
HORDE_RACES = 690

# Hero abilities the class trainers and skill lines do not list but a Hero needs: (class id, spell, level, kind).
# Runeforging 53428 (Death Knight): the Hero has to be able to learn it for the rune enchants (its stock SkillLineAbility
# row is on the Runeforging skill, which is not a class tab, so write_class_advancement never sees it).
EXTRA_ABILITIES = ((6, 53428, 1, KIND_CODES["start"]),)

# The trainer's ReqAbility names a rank spell that has no spell_ranks chain here (the class has one surviving rank), so
# write_class_advancement cannot map it: Greater Blessing of Might (25782) wants Blessing of Might rank 5 (19838) and
# Greater Blessing of Wisdom (25894) wants Blessing of Wisdom rank 5 (19854). The Hero's one Might is 19740, its one
# Wisdom 19742.
REQUIRES_OVERRIDES = {25782: 19740, 25894: 19742}
# Hero.Abilities.Kind in HeroAbilities.h reads these values.

# (class id, SkillLine name, SpellIcon.dbc id of the spellbook tab). Icons are the stock talent tab icons of one
# spec of the class (write_class_advancement.TAB_ICON_PATHS): Inner Rage, Devotion Aura, Marksmanship, Eviscerate,
# Word of Fortitude, Blood Presence, Lightning, Frostbolt, Rain of Fire, Bear Form.
CLASS_LINES = (
    (1, "Warrior", 561), (2, "Paladin", 291), (3, "Hunter", 126), (4, "Rogue", 514), (5, "Priest", 685),
    (6, "Death Knight", 2636), (7, "Shaman", 62), (8, "Mage", 188), (9, "Warlock", 547), (11, "Druid", 107),
)
CLASS_TOKENS = {
    "WARRIOR": 1, "PALADIN": 2, "HUNTER": 3, "ROGUE": 4, "PRIEST": 5, "DEATHKNIGHT": 6, "SHAMAN": 7, "MAGE": 8,
    "WARLOCK": 9, "DRUID": 11,
}

TABLE = "hero_ability"
JSON_HEADER_KEYS = ("class", "spell", "level", "kind", "races", "requires")


def skill_line_id(class_id: int) -> int:
    return SKILL_LINE_BASE + class_id


def widen_races(races: int) -> int:
    """A race mask limited to one faction widened to that faction's full mask; 0 (any race) and a mask that spans both
    factions are returned as they are (`check_rows` refuses the latter)."""
    if not races:
        return 0
    if races & ~ALLIANCE_RACES == 0:
        return ALLIANCE_RACES
    if races & ~HORDE_RACES == 0:
        return HORDE_RACES
    return races


def ability_rows(table: dict[str, dict]) -> list[dict]:
    """The Hero ability rows of a `write_class_advancement` table, sorted by (class id, spell). `level` is 0 for a
    talent ability (no learn level), `races` 0 for an ability every race of the class may learn, `requires` the
    ability a Hero must know first (the trainer's ReqAbility; 0 = none)."""
    rows = []
    for token, entry in table.items():
        class_id = int(entry["classId"])
        for ability in entry["abilities"]:
            rows.append({
                "class": class_id, "spell": int(ability["spell"]), "level": int(ability.get("level", 0)),
                "kind": KIND_CODES[ability["how"]], "races": widen_races(int(ability.get("races", 0))),
                "requires": int(ability.get("requires", 0)),
            })
    known = {row["spell"] for row in rows}
    for row in rows:
        if not row["requires"] and REQUIRES_OVERRIDES.get(row["spell"]) in known:
            row["requires"] = REQUIRES_OVERRIDES[row["spell"]]
    for class_id, spell, level, kind in EXTRA_ABILITIES:
        if spell not in known:
            rows.append({"class": class_id, "spell": spell, "level": level, "kind": kind, "races": 0, "requires": 0})
    rows.sort(key=lambda row: (row["class"], row["spell"]))
    return rows


def check_rows(rows: Iterable[dict]) -> list[str]:
    """Why the rows cannot ship: a spell listed twice (the table is keyed by spell), a class without a Hero line, a
    level the game never reaches, an unknown kind, or more rows than the SkillLineAbility block holds."""
    errors = []
    seen: dict[int, int] = {}
    lines = {class_id for class_id, _name, _icon in CLASS_LINES}
    rows = list(rows)
    seen_all = {row["spell"] for row in rows}
    for row in rows:
        spell = row["spell"]
        if spell in seen:
            errors.append(f"spell {spell} is an ability of class {seen[spell]} and class {row['class']}")
        seen[spell] = row["class"]
        if row["class"] not in lines:
            errors.append(f"spell {spell}: class {row['class']} has no Hero skill line")
        if not 0 <= row["level"] <= 80:
            errors.append(f"spell {spell}: level {row['level']} is outside 0-80")
        if row["kind"] not in KIND_CODES.values():
            errors.append(f"spell {spell}: unknown kind {row['kind']}")
        if (row["kind"] == KIND_CODES["talent"]) != (row["level"] == 0):
            errors.append(f"spell {spell}: kind {row['kind']} with level {row['level']} (a talent ability has level 0 "
                          f"and no other kind does)")
        if row["races"] and row["races"] not in (ALLIANCE_RACES, HORDE_RACES):
            errors.append(f"spell {spell}: race mask {row['races']} is not one faction's (1101 Alliance, 690 Horde)")
        if row["requires"] and row["requires"] not in seen_all:
            errors.append(f"spell {spell}: requires {row['requires']}, which is not a Hero ability")
        if row["requires"] == spell:
            errors.append(f"spell {spell} requires itself")
    if len(rows) > SLA_ID_END - SLA_ID_START + 1:
        errors.append(f"{len(rows)} abilities do not fit the SkillLineAbility ids {SLA_ID_START}-{SLA_ID_END}")
    return errors


def check_stock_rows(rows: Iterable[dict], spells_with_other_rows: Iterable[int]) -> list[str]:
    """A Hero SkillLineAbility row (ClassMask 512) must not be a spell's only row: `Player::IsSpellFitByClassAndRace`
    answers true for a spell with no SkillLineAbility row and false for a spell whose rows all fit other classes, so a
    spell that gains only the Hero row would vanish from every stock class trainer. `spells_with_other_rows` is the
    spells that have a stock or overlay row that is not a Hero row."""
    covered = set(spells_with_other_rows)
    return [f"spell {row['spell']} would have only the Hero SkillLineAbility row (stock class trainers would stop "
            f"offering it): give it its own stock-class row first" for row in rows if row["spell"] not in covered]


def sla_id(index: int) -> int:
    """The SkillLineAbility id of the `index`th ability row (0-based, rows sorted as `ability_rows` does)."""
    return SLA_ID_START + index


# --- the JSON the DSL reads --------------------------------------------------------------------------------------


def render_json(rows: list[dict]) -> str:
    lines = ['{"columns": ' + json.dumps(list(JSON_HEADER_KEYS)) + ',', ' "abilities": [']
    for index, row in enumerate(rows):
        comma = "," if index + 1 < len(rows) else ""
        lines.append("  " + json.dumps([row[key] for key in JSON_HEADER_KEYS]) + comma)
    lines += [" ]", "}"]
    return "\n".join(lines) + "\n"


def parse_json(text: str) -> list[dict]:
    data = json.loads(text)
    if data["columns"] != list(JSON_HEADER_KEYS):
        raise ValueError(f"hero_abilities.json columns are {data['columns']}, expected {list(JSON_HEADER_KEYS)}")
    return [dict(zip(JSON_HEADER_KEYS, values)) for values in data["abilities"]]


# --- the world table ---------------------------------------------------------------------------------------------

SQL_HEADER = (
    "-- Classless Hero HC6: the abilities a Hero may learn from the ability selector (decision 50A).\n"
    "-- Generated by apps/dbc-tools/write_class_advancement.py from the class trainers' trainer_spell rows, the class\n"
    "-- skill lines and the talent declarations (the table ClassAdvancementData.lua shows the client). Do not edit.\n"
    "-- kind 0 = a class trainer teaches it, 1 = the class starts with it, 2 = a talent grants it (not selectable).\n"
    "-- level is the level a Hero needs (0 for kind 2), race_mask the races that may learn a faction spell (0 = any),\n"
    "-- req_spell the ability a Hero must know first (the trainer's ReqAbility; 0 = none).\n"
)
SQL_CREATE = (
    "CREATE TABLE IF NOT EXISTS `hero_ability` (\n"
    "  `spell` int unsigned NOT NULL,\n"
    "  `class` tinyint unsigned NOT NULL,\n"
    "  `level` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `kind` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `race_mask` int unsigned NOT NULL DEFAULT 0,\n"
    "  `req_spell` int unsigned NOT NULL DEFAULT 0,\n"
    "  `skill_line` smallint unsigned NOT NULL,\n"
    "  PRIMARY KEY (`spell`)\n"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci\n"
    "  COMMENT='Classless Hero selectable abilities';\n"
)


def render_sql(rows: list[dict]) -> str:
    out = [SQL_HEADER, SQL_CREATE, "DELETE FROM `hero_ability`;\n",
           "INSERT INTO `hero_ability` (`spell`, `class`, `level`, `kind`, `race_mask`, `req_spell`, "
           "`skill_line`) VALUES\n"]
    values = [
        f"({row['spell']}, {row['class']}, {row['level']}, {row['kind']}, {row['races']}, {row['requires']}, "
        f"{skill_line_id(row['class'])})"
        for row in rows
    ]
    out.append(",\n".join(values) + ";\n")
    return "".join(out)
