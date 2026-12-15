"""
The world-DB creation rows of the Classless Hero, class 10: `player_class_stats`, `playercreateinfo` and
`playercreateinfo_action`. HC2 built them (rulings 4B and 20A: averaged stats, a Warrior's HP, a Mage's mana); HC11
replaced the stats and mana rules (rulings 86B and 88A).

- Strength, Agility, Intellect and Spirit (86B): per level, the best stock value among the nine pre-Death Knight
  classes (Warrior, Rogue, Mage and Priest at every level: Str 120, Agi 130, Int 125, Spi 125 at 60).
- Stamina: per level, the rounded mean of the same nine classes.
- BaseHP (20A): a Hero with no gear has a Warrior's total health. Total health is BaseHP plus the stamina bonus
  (`Player::GetHealthBonusFromStamina`: the first 20 points give 1 health each, every point above 10), so
  `BaseHP = WarriorBaseHP + f(WarriorSta) - f(HeroSta)`.
- BaseMana (88A): the round-half-up mean of the five casters' BaseMana (Mage, Warlock, Priest, Druid, Shaman). It
  sets the pool and every percent-of-base-mana cost.

`playercreateinfo` (race, 10): the Warrior's start position for the race (the Blood Elf, who has no Warrior, the
Paladin's). `playercreateinfo_action`: the same class's action rows for the race, from the Warrior's stance bar
(buttons 72-83; the other bars only repeat Attack), without the class's own spells, with each racial swapped for the
variant the Hero learns (`source/world/hero_class.py`), packed onto the main bar from button 0 in their order.

Pure functions here; `write_hero_class_stats.py` reads the live tables and writes the migration.
"""

from __future__ import annotations

import math

HERO = 10
WARRIOR, PALADIN = 1, 2
BLOOD_ELF = 10
RACES = (1, 2, 3, 4, 5, 6, 7, 8, 10, 11)
# The classes whose base stats the Hero averages (Stamina) or takes the best of (86B): every stock class but the Death
# Knight.
AVERAGED_CLASSES = (1, 2, 3, 4, 5, 7, 8, 9, 11)
# The casters whose BaseMana the Hero averages (88A): Mage, Warlock, Priest, Druid, Shaman.
MANA_CLASSES = (8, 9, 5, 11, 7)
STATS = ("Strength", "Agility", "Stamina", "Intellect", "Spirit")
BEST_OF_STATS = ("Strength", "Agility", "Intellect", "Spirit")
AVERAGED_STATS = ("Stamina",)
COLUMNS = ("Class", "Level", "BaseHP", "BaseMana", *STATS)
MAX_LEVEL = 80


def health_from_stamina(stamina: int) -> int:
    """Player::GetHealthBonusFromStamina."""
    return min(stamina, 20) + max(stamina - 20, 0) * 10


def mana_from_intellect(intellect: int) -> int:
    """Player::GetManaBonusFromIntellect (no longer in a rule since 88A; kept for checks against the core)."""
    return min(intellect, 20) + max(intellect - 20, 0) * 15


def round_half_up(value: float) -> int:
    return math.floor(value + 0.5)


def hero_rows(rows: dict[tuple[int, int], dict]) -> list[dict]:
    """The class 10 rows, levels 1-80, from `{(class, level): row}` of the live `player_class_stats` (rows keyed by
    `COLUMNS`). A missing source row raises KeyError naming it."""
    out = []
    for level in range(1, MAX_LEVEL + 1):
        def source(class_id: int) -> dict:
            row = rows.get((class_id, level))
            if row is None:
                raise KeyError(f"player_class_stats has no row for class {class_id} level {level}")
            return row

        values = {stat: max(int(source(c)[stat]) for c in AVERAGED_CLASSES) for stat in BEST_OF_STATS}
        values.update({stat: round_half_up(sum(int(source(c)[stat]) for c in AVERAGED_CLASSES) / len(AVERAGED_CLASSES))
                       for stat in AVERAGED_STATS})
        stats = {stat: values[stat] for stat in STATS}
        warrior = source(WARRIOR)
        base_hp = (int(warrior["BaseHP"]) + health_from_stamina(int(warrior["Stamina"]))
                   - health_from_stamina(stats["Stamina"]))
        base_mana = round_half_up(sum(int(source(c)["BaseMana"]) for c in MANA_CLASSES) / len(MANA_CLASSES))
        if base_hp < 1 or base_mana < 1:
            raise ValueError(f"level {level}: BaseHP {base_hp} / BaseMana {base_mana} below 1")
        out.append({"Class": HERO, "Level": level, "BaseHP": base_hp, "BaseMana": base_mana, **stats})
    return out


# --- playercreateinfo and playercreateinfo_action ---------------------------------------------------------------------

CREATE_INFO_COLUMNS = ("race", "class", "map", "zone", "position_x", "position_y", "position_z", "orientation")
ACTION_COLUMNS = ("race", "class", "button", "action", "type")
STANCE_BAR_FIRST, STANCE_BAR_LAST = 72, 83  # the Warrior's Battle Stance bar, shown as bar 1
ACTION_TYPE_SPELL = 0
# Spells of the template classes' bars a Hero does not start with: Heroic Strike, Throw, Seal of Righteousness, Holy
# Light.
CLASS_SPELLS = frozenset({78, 2764, 21084, 635})
# The racial variant the Hero learns instead (source/world/hero_class.py): Blood Fury and Gift of the Naaru, the
# Shaman's.
RACIAL_VARIANTS = {20572: 33697, 28880: 59547}


def template_class(race: int) -> int:
    return PALADIN if race == BLOOD_ELF else WARRIOR


def create_info_rows(rows: dict[tuple[int, int], dict]) -> list[dict]:
    """`{(race, class): playercreateinfo row}` -> the Hero's rows, one per race."""
    out = []
    for race in RACES:
        source = rows.get((race, template_class(race)))
        if source is None:
            raise KeyError(f"playercreateinfo has no row for race {race} class {template_class(race)}")
        out.append({**{c: source[c] for c in CREATE_INFO_COLUMNS}, "race": race, "class": HERO})
    return out


def action_rows(rows: list[dict]) -> list[dict]:
    """The live `playercreateinfo_action` rows -> the Hero's rows (see the module docstring)."""
    out = []
    for race in RACES:
        source_class = template_class(race)
        kept = []
        for row in sorted((r for r in rows if int(r["race"]) == race and int(r["class"]) == source_class),
                          key=lambda r: int(r["button"])):
            button, action, kind = int(row["button"]), int(row["action"]), int(row["type"])
            if source_class == WARRIOR:
                if not STANCE_BAR_FIRST <= button <= STANCE_BAR_LAST:
                    continue  # the other stance bars repeat Attack
                button -= STANCE_BAR_FIRST
            if kind == ACTION_TYPE_SPELL:
                if action in CLASS_SPELLS:
                    continue
                action = RACIAL_VARIANTS.get(action, action)
            kept.append({"race": race, "class": HERO, "button": button, "action": action, "type": kind})
        for slot, row in enumerate(kept):  # close the gaps the dropped class spells leave: buttons 0, 1, 2, ...
            out.append({**row, "button": slot})
    return out


def _values(columns: tuple[str, ...], rows: list[dict]) -> str:
    def cell(value) -> str:
        return str(value) if isinstance(value, int) else repr(float(value)) if isinstance(value, float) else str(value)

    return ",\n".join("(" + ", ".join(cell(row[c]) for c in columns) + ")" for row in rows)


def render_migration(stats: list[dict], create_info: list[dict], actions: list[dict]) -> str:
    """The HC2 migration: the three tables' class 10 rows, each a DELETE + INSERT."""
    parts = ["-- Classless Hero HC2: class 10 creation data, written by apps/dbc-tools/write_hero_class_stats.py.\n"
             "-- Ships in the same import as source/world/hero_class.py's ChrClasses row 10 (boot order)."]
    for table, columns, rows in (("playercreateinfo", CREATE_INFO_COLUMNS, create_info),
                                 ("playercreateinfo_action", ACTION_COLUMNS, actions),
                                 ("player_class_stats", COLUMNS, stats)):
        key = "Class" if table == "player_class_stats" else "class"
        column_list = ", ".join(f"`{c}`" for c in columns)
        parts.append(f"DELETE FROM `{table}` WHERE `{key}` = {HERO};\n"
                     f"INSERT INTO `{table}` ({column_list}) VALUES\n{_values(columns, rows)};")
    return "\n\n".join(parts) + "\n"


def render_stats_migration(stats: list[dict]) -> str:
    """The HC11 migration: only the `player_class_stats` class 10 rows (86B, 88A), a DELETE + INSERT. It sorts after the
    HC2 file (rev_classless_hero_creation.sql), so a fresh import ends with these rows."""
    column_list = ", ".join(f"`{c}`" for c in COLUMNS)
    return ("-- Classless Hero HC11: class 10 base stats (ruling 86B: best-of Str/Agi/Int/Spi) and base mana\n"
            "-- (ruling 88A: the five-caster mean), written by apps/dbc-tools/write_hero_class_stats.py --stats-only.\n"
            "-- Replaces the player_class_stats rows of rev_classless_hero_creation.sql (HC2).\n\n"
            f"DELETE FROM `player_class_stats` WHERE `Class` = {HERO};\n"
            f"INSERT INTO `player_class_stats` ({column_list}) VALUES\n{_values(COLUMNS, stats)};\n")
