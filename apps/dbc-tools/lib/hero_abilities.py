"""
The Classless Hero's ability list (Classless Hero HC6, `.agents/plans/classless-hero/classless-hero.STAGE-HC6-HANDOFF.md`,
decisions 46-50): what a Hero may learn from the ability selector, and where its spells sit in the spellbook.

`write_class_advancement.py` builds the per-class ability table (the same one `ClassAdvancementData.lua` shows the
client) and calls this module for the two server outputs written from it:

- `source/world/hero_abilities.json`, the input of `source/world/hero_abilities.py`: one `SkillLineAbility` row per
  ability (`ClassMask` 512, `SkillLine` = the class's Hero line) so a Hero's spells sort onto one spellbook tab per
  class (decision 12B). generate.py writes them as the `skilllineability_dbc` overlay and into patch-Z.
  Ruling 150A adds a row for each hidden spell two talent abilities share (`SHARED_HIDDEN_SPELLS`, `line_rows`), so
  Immolation Aura, Demon Charge and Challenging Howl sort onto the Warlock tab; they get no `hero_ability` row.
- `rev_classless_hero_ability_points.sql` (H3; `rev_classless_hero_abilities.sql` was the HC6 one), the world table
  `hero_ability` the server validates a learn against (`src/server/game/Entities/Unit/HeroAbilities.h`): spell, class,
  learn level, kind, race mask, required ability, and the H3 ability economy: category, cost, package, the talent
  of a talent ability and the talent ability that takes the row away (147A, `replaced_by`).

The economy (Class Advancement UI H3, `.agents/plans/classless-ui/classless-ui.H3-DESIGN.md`, rulings 120-138) is the
hand-maintained `lib/hero_ability_points_data.py`; `Economy` reads it and `check_points` refuses a table it does not
cover. Pure functions over the table dict, so the tests need no DBCs.
"""

from __future__ import annotations

import json
from collections.abc import Iterable, Mapping

from lib import hero_ability_points_data as points_data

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


def ability_rows(table: dict[str, dict], economy: Economy | None = None) -> list[dict]:
    """The Hero ability rows of a `write_class_advancement` table, sorted by (class id, spell). `level` is 0 for a
    talent ability (no learn level), `races` 0 for an ability every race of the class may learn, `requires` the
    ability a Hero must know first (the trainer's ReqAbility; 0 = none), `talent` the Talent.dbc id of a talent
    ability (0 otherwise). `category`, `cost` and `package` come from `economy` (default `ECONOMY`); `category` and
    `cost` are None for a spell it does not classify, which `check_points` refuses. `replaced_by` is the talent of the
    talent ability that takes the row away (147A; 0 = none)."""
    economy = economy or ECONOMY
    rows = []
    for token, entry in table.items():
        class_id = int(entry["classId"])
        for ability in entry["abilities"]:
            rows.append({
                "class": class_id, "spell": int(ability["spell"]), "level": int(ability.get("level", 0)),
                "kind": KIND_CODES[ability["how"]], "races": widen_races(int(ability.get("races", 0))),
                "requires": int(ability.get("requires", 0)), "talent": int(ability.get("talent", 0)),
            })
    known = {row["spell"] for row in rows}
    for row in rows:
        if not row["requires"] and REQUIRES_OVERRIDES.get(row["spell"]) in known:
            row["requires"] = REQUIRES_OVERRIDES[row["spell"]]
    for class_id, spell, level, kind in EXTRA_ABILITIES:
        if spell not in known:
            rows.append({"class": class_id, "spell": spell, "level": level, "kind": kind, "races": 0, "requires": 0,
                         "talent": 0})
    for row in rows:
        row.update(economy.points_of(row["spell"]))
        row["replaced_by"] = economy.replaced_by.get(row["spell"], 0)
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
        if (row["kind"] == KIND_CODES["talent"]) != bool(row.get("talent", 0)):
            errors.append(f"spell {spell}: kind {row['kind']} with talent {row.get('talent', 0)} (a talent ability "
                          f"names its talent and no other kind does)")
    if len(rows) > SLA_ID_END - SLA_ID_START + 1:
        errors.append(f"{len(rows)} abilities do not fit the SkillLineAbility ids {SLA_ID_START}-{SLA_ID_END}")
    return errors


# --- the ability economy (H3) ------------------------------------------------------------------------------------

CATEGORY_NAMES = points_data.CATEGORY_NAMES
CATEGORY_FREE = points_data.FREE
MAX_COST = 3  # the costliest purchase the design names (packages at 3, 131B and 137A)


class Economy:
    """The category, cost and package of each Hero ability, from `CATEGORIES` (class id -> {spell: category}),
    `PACKAGES` (`hero_ability_points_data.Package`) and `COST_EXCEPTIONS` (spell -> cost), and the talent ability that
    takes an ability away (`REPLACED_BY`, spell -> talent id, 147A). The module data by default (`ECONOMY`); tests
    pass fixtures."""

    def __init__(self, categories: Mapping[int, Mapping[int, int]], packages: Iterable[points_data.Package],
                 cost_exceptions: Mapping[int, int], replaced_by: Mapping[int, int] | None = None):
        self.categories = {class_id: dict(spells) for class_id, spells in categories.items()}
        self.packages = tuple(packages)
        self.cost_exceptions = dict(cost_exceptions)
        self.replaced_by = dict(replaced_by or {})
        self.class_of: dict[int, int] = {}
        self.category_of: dict[int, int] = {}
        self.package_of: dict[int, points_data.Package] = {}
        self.package_by_id = {package.id: package for package in self.packages}
        for class_id, spells in sorted(self.categories.items()):
            for spell, category in spells.items():
                self.class_of.setdefault(spell, class_id)
                self.category_of.setdefault(spell, category)
        for package in self.packages:
            for spell in package.members:
                self.package_of.setdefault(spell, package)

    def points_of(self, spell: int) -> dict:
        """`{category, cost, package}` of `spell`: the package's cost for a member, 0 for Free, else the listed
        exception or the default. Category and cost are None when the spell is not classified; package 0 = none."""
        category = self.category_of.get(spell)
        package = self.package_of.get(spell)
        if category is None:
            cost = None
        elif package is not None:
            cost = package.cost
        elif category == CATEGORY_FREE:
            cost = 0
        else:
            cost = self.cost_exceptions.get(spell, points_data.DEFAULT_COST)
        return {"category": category, "cost": cost, "package": package.id if package else 0}

    def check_data(self) -> list[str]:
        """Contradictions inside the data: a spell under two classes or in two packages, an unknown category, package
        ids not 1..N in order, an empty package, a member its class does not list or lists under another category,
        a cost exception for a package member or a Free ability."""
        errors = []
        seen: dict[int, int] = {}
        for class_id, spells in sorted(self.categories.items()):
            for spell, category in spells.items():
                if spell in seen:
                    errors.append(f"spell {spell} is classified under class {seen[spell]} and class {class_id}")
                seen.setdefault(spell, class_id)
                if category not in range(len(CATEGORY_NAMES)):
                    errors.append(f"spell {spell}: unknown category {category}")
        member_of: dict[int, int] = {}
        for index, package in enumerate(self.packages, start=1):
            if package.id != index:
                errors.append(f"package {package.name!r} has id {package.id}, expected {index} (ids are 1..N in order)")
            if not package.members:
                errors.append(f"package {package.id} {package.name!r} has no members")
            if package.category not in range(len(CATEGORY_NAMES)):
                errors.append(f"package {package.id} {package.name!r}: unknown category {package.category}")
            for spell in package.members:
                if spell in member_of:
                    errors.append(f"spell {spell} is in package {member_of[spell]} and package {package.id}")
                member_of.setdefault(spell, package.id)
                listed = self.categories.get(package.class_id, {}).get(spell)
                if listed is None:
                    errors.append(f"package {package.id} {package.name!r}: member {spell} is not in class "
                                  f"{package.class_id}'s CATEGORIES")
                elif listed != package.category:
                    errors.append(f"package {package.id} {package.name!r}: member {spell} is "
                                  f"{CATEGORY_NAMES[listed]}, the package {CATEGORY_NAMES[package.category]}")
        for spell in self.cost_exceptions:
            if spell in member_of:
                errors.append(f"spell {spell}: a cost exception for a package member (the package sets the cost)")
            if self.category_of.get(spell) == CATEGORY_FREE:
                errors.append(f"spell {spell}: a cost exception for a Free ability (Free costs 0)")
        for spell in self.replaced_by:
            if spell not in self.category_of:
                errors.append(f"spell {spell}: REPLACED_BY lists a spell CATEGORIES does not classify")
            elif self.category_of[spell] == CATEGORY_FREE:
                errors.append(f"spell {spell}: a Free ability cannot be replaced (it is never bought or dropped)")
        return errors

    def check_points(self, rows: Iterable[dict]) -> list[str]:
        """Why the economy cannot ship with these rows: `check_data`, a row without a category, a classified spell
        that is no Hero ability (renamed or removed), a spell classified under another class, a package whose rows
        differ in category or cost or span classes, a Free row with a cost, a cost outside 1-MAX_COST, a replaced
        ability (147A) that is a talent ability or whose talent is no talent ability of its class."""
        errors = self.check_data()
        rows = list(rows)
        spells = {row["spell"] for row in rows}
        talent_classes = {row["talent"]: row["class"] for row in rows
                          if row["kind"] == KIND_CODES["talent"] and row.get("talent")}
        for row in rows:
            talent = self.replaced_by.get(row["spell"])
            if not talent:
                continue
            if row["kind"] == KIND_CODES["talent"]:
                errors.append(f"spell {row['spell']}: a talent ability cannot be replaced (REPLACED_BY)")
            if talent_classes.get(talent) != row["class"]:
                errors.append(f"spell {row['spell']}: REPLACED_BY names talent {talent}, which is no talent ability "
                              f"of class {row['class']}")
        by_package: dict[int, list[dict]] = {}
        for row in rows:
            spell, category, cost = row["spell"], row.get("category"), row.get("cost")
            if category is None:
                errors.append(f"spell {spell} (class {row['class']}) has no category: add it to "
                              f"lib/hero_ability_points_data.py CATEGORIES")
                continue
            if category not in range(len(CATEGORY_NAMES)):
                errors.append(f"spell {spell}: unknown category {category}")
            if spell in self.class_of and self.class_of[spell] != row["class"]:
                errors.append(f"spell {spell} is classified under class {self.class_of[spell]}, its row is class "
                              f"{row['class']}")
            if category == CATEGORY_FREE:
                if cost != 0:
                    errors.append(f"spell {spell}: a Free ability costs {cost}, not 0")
            elif cost is None or not 1 <= cost <= MAX_COST:
                errors.append(f"spell {spell}: cost {cost} is outside 1-{MAX_COST}")
            if row.get("package"):
                by_package.setdefault(row["package"], []).append(row)
        for spell in sorted(set(self.category_of) - spells):
            errors.append(f"spell {spell} (class {self.class_of[spell]}) is classified but is no Hero ability: renamed "
                          f"or removed? Update lib/hero_ability_points_data.py")
        for package_id, members in sorted(by_package.items()):
            package = self.package_by_id.get(package_id)
            if package is None:
                errors.append(f"spells {[r['spell'] for r in members]}: unknown package {package_id}")
                continue
            if len({(r["category"], r["cost"]) for r in members}) > 1:
                errors.append(f"package {package_id} {package.name!r}: members differ in category or cost "
                              f"{sorted({(r['category'], r['cost']) for r in members})}")
            for row in members:
                if row["class"] != package.class_id:
                    errors.append(f"package {package_id} {package.name!r}: member {row['spell']} is class "
                                  f"{row['class']}, the package class {package.class_id}")
        return errors


ECONOMY = Economy(points_data.CATEGORIES, points_data.PACKAGES, points_data.COST_EXCEPTIONS, points_data.REPLACED_BY)


def check_points(rows: Iterable[dict], economy: Economy | None = None) -> list[str]:
    return (economy or ECONOMY).check_points(rows)


# Hidden spells (no hero_ability row) that two talent abilities both teach, which the server handles: it keeps such a
# spell while another owned purchase still teaches it, and never reads ownership from it (HeroAbilities.cpp). Spell ->
# why. `check_purchases` refuses any other spell two purchases share, and an entry here that is no longer shared.
SHARED_HIDDEN_SPELLS = {
    50589: "Immolation Aura: Metamorphosis (talent 1886, through 59673) and Dark Apotheosis (talent 1282)",
    54785: "Demon Charge: Metamorphosis (through 59673) and Dark Apotheosis (through 200864)",
    59671: "Challenging Howl: Metamorphosis (through 59673) and Dark Apotheosis (through 200864)",
}


def line_rows(rows: Iterable[dict], talent_spells: Mapping[int, Iterable[int]],
              shared_hidden: Mapping[int, str] | None = None) -> list[dict]:
    """Ruling 150A: a spellbook row (`hero_abilities.json` only, no `hero_ability` row) for each hidden spell two talent
    abilities share (`shared_hidden`, default SHARED_HIDDEN_SPELLS), on the Hero line of the class whose talent
    abilities teach it, so it sorts onto that class's tab. Keyed like `ability_rows` (kind 2, talent 0: no purchase
    of its own); a spell taught by talent abilities of two classes, or by none, is left out (`check_line_rows`)."""
    shared_hidden = SHARED_HIDDEN_SPELLS if shared_hidden is None else shared_hidden
    out = []
    for spell in sorted(shared_hidden):
        classes = _teaching_classes(rows, talent_spells, spell)
        if len(classes) == 1:
            out.append({"class": classes.pop(), "spell": spell, "level": 0, "kind": KIND_CODES["talent"], "races": 0,
                        "requires": 0, "talent": 0})
    return out


def _teaching_classes(rows: Iterable[dict], talent_spells: Mapping[int, Iterable[int]], spell: int) -> set[int]:
    return {row["class"] for row in rows
            if row["kind"] == KIND_CODES["talent"] and spell in set(talent_spells.get(row.get("talent", 0), ()))}


def check_line_rows(rows: Iterable[dict], talent_spells: Mapping[int, Iterable[int]],
                    shared_hidden: Mapping[int, str] | None = None) -> list[str]:
    """Why a shared hidden spell cannot get its spellbook row (150A): no talent ability teaches it, or talent
    abilities of two classes do (it would need two tabs), or it is a `hero_ability` row already."""
    shared_hidden = SHARED_HIDDEN_SPELLS if shared_hidden is None else shared_hidden
    rows = list(rows)
    row_spells = {row["spell"] for row in rows}
    errors = []
    for spell in sorted(shared_hidden):
        classes = _teaching_classes(rows, talent_spells, spell)
        if spell in row_spells:
            errors.append(f"shared hidden spell {spell} is a hero_ability row: it needs no line row")
        elif len(classes) != 1:
            errors.append(f"shared hidden spell {spell} is taught by talent abilities of classes {sorted(classes)}: "
                          f"it needs exactly one Hero line")
    return errors


def spellbook_rows(rows: Iterable[dict], extra: Iterable[dict]) -> list[dict]:
    """The `hero_abilities.json` rows: the ability rows and the 150A line rows, sorted by (class, spell)."""
    return sorted([*rows, *extra], key=lambda row: (row["class"], row["spell"]))


def purchase_of(row: dict) -> str:
    """The purchase a row belongs to, as the server keys it (`HeroAbilities.h` `PurchaseKey`): its package, else its
    talent for a talent ability, else the spell itself."""
    if row.get("package"):
        return f"package {row['package']}"
    if row["kind"] == KIND_CODES["talent"] and row.get("talent"):
        return f"talent {row['talent']}"
    return f"spell {row['spell']}"


def check_purchases(rows: Iterable[dict], talent_spells: Mapping[int, Iterable[int]],
                    shared_hidden: Mapping[int, str] | None = None) -> list[str]:
    """No spell may belong to two purchases. A purchase holds its rows' spells and, for a talent ability, what its
    talent teaches (`talent_spells`, talent id -> spells: the rank spell, or the leaves of a LEARN_SPELL rank with
    their hidden siblings, `write_class_advancement.talent_teaches`). A row spell another purchase also holds would
    read as owning both; a hidden spell (no row) two purchases hold is allowed only when `shared_hidden` (default
    SHARED_HIDDEN_SPELLS) declares it, and a declared one must still be shared."""
    shared_hidden = SHARED_HIDDEN_SPELLS if shared_hidden is None else shared_hidden
    rows = list(rows)
    row_spells = {row["spell"] for row in rows}
    owners: dict[int, set[str]] = {}
    for row in rows:
        spells = {row["spell"]}
        if row["kind"] == KIND_CODES["talent"]:
            spells |= set(talent_spells.get(row.get("talent", 0), ()))
        for spell in spells:
            owners.setdefault(spell, set()).add(purchase_of(row))
    errors = []
    shared = {spell for spell, purchases in owners.items() if len(purchases) > 1}
    for spell in sorted(shared):
        purchases = ", ".join(sorted(owners[spell]))
        if spell in row_spells:
            errors.append(f"spell {spell} is a row and belongs to two purchases ({purchases}): owning one would read "
                          f"as owning the other; drop the row (write_class_advancement.py) or split the spells")
        elif spell not in shared_hidden:
            errors.append(f"hidden spell {spell} is taught by two purchases ({purchases}): declare it in "
                          f"lib/hero_abilities.py SHARED_HIDDEN_SPELLS once the server is known to keep it")
    for spell in sorted(set(shared_hidden) - shared):
        errors.append(f"SHARED_HIDDEN_SPELLS lists {spell}, which no two purchases share any more: remove it")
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
    "-- Classless Hero: the abilities a Hero may learn (HC6 decision 50A) and their ability point economy (Class\n"
    "-- Advancement UI H3, rulings 120-138). Generated by apps/dbc-tools/write_class_advancement.py from the class\n"
    "-- trainers' trainer_spell rows, the class skill lines, the talent declarations (the table\n"
    "-- ClassAdvancementData.lua shows the client) and lib/hero_ability_points_data.py. Do not edit.\n"
    "-- Replaces rev_classless_hero_abilities.sql's table (new columns).\n"
    "-- kind 0 = a class trainer teaches it, 1 = the class starts with it, 2 = a talent grants it.\n"
    "-- level is the level a Hero needs (0 for kind 2), race_mask the races that may learn a faction spell (0 = any),\n"
    "-- req_spell the ability a Hero must know first (the trainer's ReqAbility; 0 = none).\n"
    "-- category: 0 Core, 1 Buff, 2 Utility, 3 Cooldown, 4 Defensive, 5 Mobility, 6 Flavor, 7 Free.\n"
    "-- cost: points of the purchase (ability points; flavor points for Flavor; 0 for Free), the same on every\n"
    "-- member of a package. package: the purchase that grants the row with its group (0 = none).\n"
    "-- talent: the Talent.dbc id of a kind 2 ability (0 otherwise). replaced_by: the talent of the talent ability\n"
    "-- that takes the row away while it is held (147A: Legion's Call takes Inferno and Ritual of Doom; 0 = none).\n"
)
SQL_CREATE = (
    "DROP TABLE IF EXISTS `hero_ability`;\n"
    "CREATE TABLE `hero_ability` (\n"
    "  `spell` int unsigned NOT NULL,\n"
    "  `class` tinyint unsigned NOT NULL,\n"
    "  `level` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `kind` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `race_mask` int unsigned NOT NULL DEFAULT 0,\n"
    "  `req_spell` int unsigned NOT NULL DEFAULT 0,\n"
    "  `skill_line` smallint unsigned NOT NULL,\n"
    "  `category` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `cost` tinyint unsigned NOT NULL DEFAULT 0,\n"
    "  `package` smallint unsigned NOT NULL DEFAULT 0,\n"
    "  `talent` int unsigned NOT NULL DEFAULT 0,\n"
    "  `replaced_by` int unsigned NOT NULL DEFAULT 0,\n"
    "  PRIMARY KEY (`spell`)\n"
    ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci\n"
    "  COMMENT='Classless Hero selectable abilities and their ability point economy';\n"
)


def render_sql(rows: list[dict]) -> str:
    out = [SQL_HEADER, SQL_CREATE, "DELETE FROM `hero_ability`;\n",
           "INSERT INTO `hero_ability` (`spell`, `class`, `level`, `kind`, `race_mask`, `req_spell`, `skill_line`,\n"
           "  `category`, `cost`, `package`, `talent`, `replaced_by`) VALUES\n"]
    values = [
        f"({row['spell']}, {row['class']}, {row['level']}, {row['kind']}, {row['races']}, {row['requires']}, "
        f"{skill_line_id(row['class'])}, {row['category']}, {row['cost']}, {row['package']}, {row['talent']}, "
        f"{row.get('replaced_by', 0)})"
        for row in rows
    ]
    out.append(",\n".join(values) + ";\n")
    return "".join(out)
