"""
Random dungeon bags: the tables behind the bags of the Random Classic and Random Classic Heroic queues (pure data;
`write_lfg_bags.py` renders the SQL, `lib/test_lfg_bags.py` checks both, src/server/scripts/Custom/custom_lfg_bags.cpp
and src/server/game/Entities/Player/LfgBags.h read and apply them).

Design and rulings: `.agents/plans/lfg-satchels/lfg-satchels.PLAN.md` (designer, 2027-01-02). The enchants come from
`crafting_enchants_data`, the gems from `crafting_gems_data`, the Missives from `SUFFIX_STATS`' item block, and the gear
pieces from the dungeons' boss loot (`write_journal.LootView`), so none of those is listed here.
"""

from __future__ import annotations

from dataclasses import dataclass

from lib import crafting_enchants_data as E
from lib import crafting_gems_data as G
from lib.crafting_gems_data import (AGILITY, BLOCK, COOLDOWN_HASTE, CRIT, DODGE, HASTE, INTELLECT, MASTERY, PARRY,
                                    PROC_CHANCE, SPIRIT, STRENGTH, VERSATILITY)

STAMINA = 7   # the Flask key of every tank
MAX_LEVEL = 80   # "and up": bags above 60 do not exist yet, a bag kept until then still opens

# --- supplies ---------------------------------------------------------------------------------------------------------
# lfg_bag_supply.kind (LfgBags::SupplyKind)
HEALING, MANA, BATTLE, GUARDIAN, FLASK, BUNDLE, MISSIVE, BONUS = range(1, 9)
KIND_NAMES = {HEALING: "healing potion", MANA: "mana potion", BATTLE: "battle elixir", GUARDIAN: "guardian elixir",
              FLASK: "flask", BUNDLE: "crafting bundle", MISSIVE: "Missive", BONUS: "bonus roll"}

# Elixir lines: lfg_bag_spec.battle / guardian, and the supply key of the elixirs.
BATTLE_STRENGTH, BATTLE_STRENGTH_TANK, BATTLE_AGILITY, BATTLE_CASTER = 1, 2, 3, 4
GUARDIAN_MELEE, GUARDIAN_TANK, GUARDIAN_CASTER = 1, 2, 3

# (required level, item, name), in level order: the bag gives the last one the player can drink.
LADDERS = {
    (HEALING, 0): ((12, 929, "Healing Potion"), (21, 1710, "Greater Healing Potion"),
                   (35, 3928, "Superior Healing Potion"), (45, 13446, "Major Healing Potion")),
    (MANA, 0): ((14, 3385, "Lesser Mana Potion"), (22, 3827, "Mana Potion"), (31, 6149, "Greater Mana Potion"),
                (41, 13443, "Superior Mana Potion"), (49, 13444, "Major Mana Potion")),
    (BATTLE, BATTLE_STRENGTH): ((1, 2454, "Elixir of Lion's Strength"), (20, 3391, "Elixir of Ogre's Strength"),
                                (38, 9206, "Elixir of Giants")),
    (BATTLE, BATTLE_STRENGTH_TANK): ((1, 2454, "Elixir of Lion's Strength"), (20, 3391, "Elixir of Ogre's Strength"),
                                     (38, 9206, "Elixir of Giants"), (45, 13453, "Elixir of Brute Force")),
    (BATTLE, BATTLE_AGILITY): ((2, 2457, "Elixir of Minor Agility"), (18, 3390, "Elixir of Lesser Agility"),
                               (27, 8949, "Elixir of Agility"), (38, 9187, "Elixir of Greater Agility"),
                               (46, 13452, "Elixir of the Mongoose")),
    (BATTLE, BATTLE_CASTER): ((15, 45621, "Elixir of Minor Precision"), (37, 9155, "Arcane Elixir"),
                              (40, 21546, "Elixir of Greater Firepower"), (47, 13454, "Greater Arcane Elixir")),
    (GUARDIAN, GUARDIAN_MELEE): ((2, 2458, "Elixir of Minor Fortitude"), (25, 3825, "Elixir of Fortitude"),
                                 (43, 13445, "Elixir of Superior Defense")),
    (GUARDIAN, GUARDIAN_TANK): ((1, 5997, "Elixir of Minor Defense"), (16, 3389, "Elixir of Defense"),
                                (29, 8951, "Elixir of Greater Defense"), (43, 13445, "Elixir of Superior Defense")),
    (GUARDIAN, GUARDIAN_CASTER): ((10, 3383, "Elixir of Wisdom"), (37, 9179, "Elixir of Greater Intellect"),
                                  (44, 13447, "Elixir of the Sages")),
}

FLASKS = {STRENGTH: (78820, "Flask of Might"), AGILITY: (78821, "Flask of Grace"),
          INTELLECT: (13512, "Flask of Supreme Power"), SPIRIT: (13511, "Flask of Distilled Wisdom"),
          STAMINA: (13510, "Flask of the Titans")}
FLASK_LEVEL = 50

# Professions (skill lines).
BLACKSMITHING, LEATHERWORKING, ALCHEMY, TAILORING, ENGINEERING = 164, 165, 171, 197, 202
ENCHANTING, JEWELCRAFTING, INSCRIPTION = 333, 755, 773
SKILL_NAMES = {BLACKSMITHING: "Blacksmithing", LEATHERWORKING: "Leatherworking", ALCHEMY: "Alchemy",
               TAILORING: "Tailoring", ENGINEERING: "Engineering", ENCHANTING: "Enchanting",
               JEWELCRAFTING: "Jewelcrafting", INSCRIPTION: "Inscription"}

BUNDLE_BANDS = ((1, 25), (26, 34), (35, 45), (46, 55), (56, MAX_LEVEL))
ILLUSION_DUST, LESSER_ETERNAL, GREATER_ETERNAL = (16204, "Illusion Dust"), (16202, "Lesser Eternal Essence"), (
    16203, "Greater Eternal Essence")
LEVELING_RAWS = ((70826, "Ruby"), (3864, "Citrine"), (7909, "Aquamarine"))
RARE_RAWS = ((7910, "Star Ruby"), (12361, "Blue Sapphire"), (12799, "Large Opal"), (12800, "Azerothian Diamond"),
             (12364, "Huge Emerald"), (70827, "Dusk Amethyst"))


def _one(item: tuple[int, str], low: int, high: int) -> tuple:
    return ((((item, low, high),),))


def _any(items, low: int, high: int) -> tuple:
    return tuple(((item, low, high),) for item in items)


_METAL = (_one((2841, "Bronze Bar"), 8, 10), _one((3859, "Steel Bar"), 8, 10), _one((3860, "Mithril Bar"), 8, 10),
          _one((12359, "Thorium Bar"), 6, 8), _one((12359, "Thorium Bar"), 8, 10))
_DUST_AND_LESSER = (((ILLUSION_DUST, 3, 4), (LESSER_ETERNAL, 1, 1)),)

# skill -> per band, the choices (one is rolled, even odds); a choice is its (item, min, max) parts, given together.
BUNDLES = {
    BLACKSMITHING: _METAL,
    ENGINEERING: _METAL,
    TAILORING: (_one((2592, "Wool Cloth"), 12, 16), _one((4306, "Silk Cloth"), 12, 16),
                _one((4338, "Mageweave Cloth"), 12, 16), _one((14047, "Runecloth"), 10, 14),
                _one((14047, "Runecloth"), 14, 20)),
    LEATHERWORKING: (_one((2319, "Medium Leather"), 8, 10), _one((4234, "Heavy Leather"), 8, 10),
                     _one((4304, "Thick Leather"), 8, 10), _one((8170, "Rugged Leather"), 6, 8),
                     _one((8170, "Rugged Leather"), 8, 10)),
    ALCHEMY: (_any(((2450, "Briarthorn"), (2453, "Bruiseweed"), (785, "Mageroyal")), 6, 8),
              _any(((3356, "Kingsblood"), (3357, "Liferoot"), (3821, "Goldthorn")), 6, 8),
              _any(((3358, "Khadgar's Whisker"), (8838, "Sungrass"), (8836, "Arthas' Tears")), 6, 8),
              _any(((8838, "Sungrass"), (8846, "Gromsblood"), (13464, "Golden Sansam")), 5, 7),
              _any(((13463, "Dreamfoil"), (13465, "Mountain Silversage"), (13466, "Plaguebloom"), (13467, "Icecap")),
                   5, 7)),
    JEWELCRAFTING: (_one((1206, "Moss Agate"), 2, 3), _one((1529, "Jade"), 2, 3), _any(LEVELING_RAWS, 2, 2),
                    _any(LEVELING_RAWS, 2, 2), _any(RARE_RAWS, 1, 1)),
    ENCHANTING: (_one(ILLUSION_DUST, 3, 4), _one(ILLUSION_DUST, 3, 4), _DUST_AND_LESSER, _DUST_AND_LESSER,
                 (((ILLUSION_DUST, 4, 5), (GREATER_ETERNAL, 1, 1)),)),
    INSCRIPTION: (_one((43116, "Lion's Ink"), 2, 3), _one((43118, "Jadefire Ink"), 2, 3),
                  _one((43121, "Fiery Ink"), 2, 3), _one((43121, "Fiery Ink"), 2, 3),
                  _one((43123, "Ink of the Sky"), 2, 3)),
}

MISSIVES = {CRIT: (70710, "Missive of Critical Strike"), HASTE: (70711, "Missive of Haste"),
            MASTERY: (70712, "Missive of Mastery"), VERSATILITY: (70713, "Missive of Versatility"),
            COOLDOWN_HASTE: (70714, "Missive of Cooldown Haste"), PROC_CHANCE: (70715, "Missive of Proc Chance"),
            BLOCK: (70716, "Missive of Block"), DODGE: (70717, "Missive of Dodge"), PARRY: (70718, "Missive of Parry")}

# Bonus roll: key -> (Missive weight, ((item, weight), ...)). The weights of a key are percents and add up to 100.
BONUS_LEVELING, BONUS_60, BONUS_HEROIC = 1, 2, 3
ARCANITE_BAR, BLACK_LOTUS, RUNE_OF_EMPOWERMENT = (12360, "Arcanite Bar"), (13468, "Black Lotus"), (
    78850, "Rune of Empowerment")
RAID_SCROLLS = tuple((78830 + i, name) for i, name in enumerate((
    "Scroll of Kings", "Scroll of the Wild", "Scroll of Fortitude", "Scroll of Command", "Scroll of Brilliance",
    "Scroll of Devotion", "Scroll of Winter's Horn", "Scroll of Stoneskin", "Scroll of Battle", "Scroll of True Aim",
    "Scroll of the Tempest", "Scroll of Alacrity", "Scroll of Insight", "Scroll of the Pack", "Scroll of Flame",
    "Scroll of Empowerment", "Scroll of Wisdom")))
BONUSES = {
    BONUS_LEVELING: (70, tuple((raw, 10) for raw in LEVELING_RAWS)),
    BONUS_60: (50, ((ARCANITE_BAR, 30), (BLACK_LOTUS, 20))),
    BONUS_HEROIC: (30, ((ARCANITE_BAR, 25), (BLACK_LOTUS, 15), (RUNE_OF_EMPOWERMENT, 10),
                        *((scroll, 20 / len(RAID_SCROLLS)) for scroll in RAID_SCROLLS))),
}


def supplies() -> list[dict]:
    """Every lfg_bag_supply row."""
    out = []

    def add(kind, key, choice, low, high, item, low_count=1, high_count=1, weight=1.0):
        out.append({"kind": kind, "key": key, "choice": choice, "min_level": low, "max_level": high, "item": item[0],
                    "min_count": low_count, "max_count": high_count, "weight": weight, "name": item[1]})

    for (kind, key), steps in LADDERS.items():
        for index, (level, item, name) in enumerate(steps):
            last = steps[index + 1][0] - 1 if index + 1 < len(steps) else MAX_LEVEL
            add(kind, key, 0, level, last, (item, name))
    for stat, flask in FLASKS.items():
        add(FLASK, stat, 0, FLASK_LEVEL, MAX_LEVEL, flask)
    for skill, bands in BUNDLES.items():
        for (low, high), choices in zip(BUNDLE_BANDS, bands, strict=True):
            for index, parts in enumerate(choices):
                for item, low_count, high_count in parts:
                    add(BUNDLE, skill, index, low, high, item, low_count, high_count)
    for stat, missive in MISSIVES.items():
        add(MISSIVE, stat, 0, 1, MAX_LEVEL, missive)
    for key, (_missive, rows) in BONUSES.items():
        for index, (item, weight) in enumerate(rows):
            add(BONUS, key, index, 1, MAX_LEVEL, item, weight=weight)
    return out


# --- enchants and gems ------------------------------------------------------------------------------------------------
# lfg_bag_stat_item.kind (LfgBags::StatItemKind)
ENCHANT, GEM, META = 1, 2, 3
# The enchant slots a player may not have: these drop only for what is equipped.
WORN_SLOTS = ("weapon", "twohand", "shield", "offhand", "ranged")


def stat_items() -> list[dict]:
    """Every lfg_bag_stat_item row: the Lesser (below 60) and Greater (60) basic enchants, the rare cut gems and the
    meta gems. No premium enchants, tinkers, buckle, leveling gems or epic gems."""
    out = []
    for row in E.enchants():
        low, high = (1, 59) if row["tier"] == "leveling" else (60, MAX_LEVEL)
        worn = row["target"] if row["slot"] in WORN_SLOTS else (0, 0, 0)
        out.append({"item": row["item"], "kind": ENCHANT, "min_level": low, "max_level": high, "stats": (row["stat"],),
                    "worn": worn, "slot": row["slot"], "name": row["name"]})
    for gem in G.gems():
        if gem["kind"] in ("rare", "meta"):
            out.append({"item": gem["item"], "kind": GEM if gem["kind"] == "rare" else META, "min_level": 60,
                        "max_level": MAX_LEVEL, "stats": tuple(s for s, _amount in gem["stats"]), "worn": (0, 0, 0),
                        "slot": "", "name": gem["name"]})
    return out


# --- specs ------------------------------------------------------------------------------------------------------------
WARRIOR, PALADIN, HUNTER, ROGUE, PRIEST, DEATH_KNIGHT, SHAMAN, MAGE, WARLOCK, HERO, DRUID = range(1, 12)
NO_MANA = (WARRIOR, ROGUE, DEATH_KNIGHT)

# Weapon subclasses.
AXE, AXE_2H, BOW, GUN, MACE, MACE_2H, POLEARM, SWORD, SWORD_2H, STAFF, FIST, DAGGER, CROSSBOW, WAND = (
    0, 1, 2, 3, 4, 5, 6, 7, 8, 10, 13, 15, 18, 19)
MELEE_1H, MELEE_2H = (AXE, MACE, SWORD), (AXE_2H, MACE_2H, SWORD_2H, POLEARM)
ROBE_WEAPONS = (DAGGER, STAFF, WAND)
HUNTER_WEAPONS = (BOW, GUN, CROSSBOW, AXE_2H, SWORD_2H, POLEARM, STAFF)

ALL_SECONDARIES = (CRIT, HASTE, MASTERY, VERSATILITY, PROC_CHANCE, COOLDOWN_HASTE)


@dataclass(frozen=True)
class Spec:
    spec: int   # TalentTab id (Player::GetSpec), or a Hero's stat focus (Hero::StatFocus)
    name: str
    cls: int
    primary: tuple[int, ...]
    secondary: tuple[int, ...]
    weapons: tuple[int, ...]
    shield: bool = False
    held: bool = False
    tank: bool = False
    healer: bool = False
    default: bool = False   # with no talent points spent: the class's first damage spec

    @property
    def caster(self) -> bool:
        return self.primary[0] in (INTELLECT, SPIRIT)

    @property
    def battle(self) -> int:
        if self.caster:
            return BATTLE_CASTER
        if self.primary[0] == AGILITY:
            return BATTLE_AGILITY
        return BATTLE_STRENGTH_TANK if self.tank else BATTLE_STRENGTH

    @property
    def guardian(self) -> int:
        if self.tank:
            return GUARDIAN_TANK
        return GUARDIAN_CASTER if self.caster else GUARDIAN_MELEE

    @property
    def mana(self) -> bool:
        return self.cls not in NO_MANA


_HEALER_1H = (AXE, MACE, DAGGER, STAFF)
SPECS = (
    Spec(161, "Arms Warrior", WARRIOR, (STRENGTH,), (HASTE, CRIT, MASTERY), MELEE_2H, default=True),
    Spec(164, "Fury Warrior", WARRIOR, (STRENGTH,), (HASTE, CRIT, MASTERY), MELEE_1H + MELEE_2H + (FIST,)),
    Spec(163, "Protection Warrior", WARRIOR, (STRENGTH,), (BLOCK, DODGE, PARRY), MELEE_1H, shield=True, tank=True),
    Spec(382, "Holy Paladin", PALADIN, (INTELLECT,), (HASTE, CRIT, COOLDOWN_HASTE), MELEE_1H, shield=True, held=True,
         healer=True),
    Spec(383, "Protection Paladin", PALADIN, (STRENGTH,), (BLOCK, DODGE, PARRY), MELEE_1H, shield=True, tank=True),
    Spec(381, "Retribution Paladin", PALADIN, (STRENGTH,), (HASTE, CRIT, MASTERY), MELEE_2H, default=True),
    Spec(361, "Beast Mastery Hunter", HUNTER, (AGILITY,), (HASTE, CRIT, MASTERY), HUNTER_WEAPONS, default=True),
    Spec(363, "Marksmanship Hunter", HUNTER, (AGILITY,), (CRIT, HASTE, VERSATILITY), HUNTER_WEAPONS),
    Spec(362, "Survival Hunter", HUNTER, (AGILITY,), (HASTE, CRIT, PROC_CHANCE), HUNTER_WEAPONS),
    Spec(182, "Assassination Rogue", ROGUE, (AGILITY,), (HASTE, CRIT, PROC_CHANCE), (DAGGER,), default=True),
    Spec(181, "Combat Rogue", ROGUE, (AGILITY,), (PROC_CHANCE, HASTE, CRIT), MELEE_1H + (FIST, DAGGER)),
    Spec(181, "Combat Rogue, tank", ROGUE, (AGILITY,), (DODGE, PARRY), MELEE_1H + (FIST, DAGGER), tank=True),
    Spec(183, "Subtlety Rogue", ROGUE, (AGILITY,), (HASTE, CRIT, MASTERY), (DAGGER, SWORD, MACE, FIST)),
    Spec(201, "Discipline Priest", PRIEST, (INTELLECT, SPIRIT), (MASTERY, HASTE, CRIT), ROBE_WEAPONS + (MACE,),
         held=True, healer=True),
    Spec(202, "Holy Priest", PRIEST, (SPIRIT,), (HASTE, CRIT, VERSATILITY), ROBE_WEAPONS + (MACE,), held=True,
         healer=True),
    Spec(203, "Shadow Priest", PRIEST, (SPIRIT,), (HASTE, PROC_CHANCE, CRIT), ROBE_WEAPONS + (MACE,), held=True,
         default=True),
    Spec(398, "Blood Death Knight", DEATH_KNIGHT, (STRENGTH,), (DODGE, PARRY), MELEE_2H, tank=True),
    Spec(399, "Frost Death Knight", DEATH_KNIGHT, (STRENGTH,), (HASTE, PROC_CHANCE, CRIT), MELEE_1H + MELEE_2H,
         default=True),
    Spec(400, "Unholy Death Knight", DEATH_KNIGHT, (STRENGTH,), (CRIT, HASTE, MASTERY), MELEE_2H),
    Spec(261, "Elemental Shaman", SHAMAN, (INTELLECT,), (HASTE, COOLDOWN_HASTE, CRIT), _HEALER_1H, shield=True,
         held=True, default=True),
    Spec(263, "Enhancement Shaman", SHAMAN, (AGILITY,), (HASTE, CRIT, PROC_CHANCE),
         (AXE, MACE, FIST, DAGGER, AXE_2H, MACE_2H)),
    Spec(263, "Enhancement Shaman, tank", SHAMAN, (AGILITY,), (DODGE, PARRY), (AXE, MACE, FIST, DAGGER), shield=True,
         tank=True),
    Spec(262, "Restoration Shaman", SHAMAN, (INTELLECT,), (COOLDOWN_HASTE, HASTE, MASTERY), _HEALER_1H, shield=True,
         held=True, healer=True),
    Spec(81, "Arcane Mage", MAGE, (INTELLECT,), (HASTE, PROC_CHANCE, CRIT), ROBE_WEAPONS + (SWORD,), held=True,
         default=True),
    Spec(41, "Fire Mage", MAGE, (INTELLECT,), (HASTE, CRIT, VERSATILITY), ROBE_WEAPONS + (SWORD,), held=True),
    Spec(61, "Frost Mage", MAGE, (INTELLECT,), (HASTE, MASTERY, CRIT), ROBE_WEAPONS + (SWORD,), held=True),
    Spec(302, "Affliction Warlock", WARLOCK, (INTELLECT,), (HASTE, CRIT, VERSATILITY), ROBE_WEAPONS + (SWORD,),
         held=True, default=True),
    Spec(303, "Demonology Warlock", WARLOCK, (INTELLECT,), (COOLDOWN_HASTE, CRIT, MASTERY), ROBE_WEAPONS + (SWORD,),
         held=True),
    Spec(301, "Destruction Warlock", WARLOCK, (INTELLECT,), (HASTE, PROC_CHANCE, MASTERY), ROBE_WEAPONS + (SWORD,),
         held=True),
    Spec(283, "Balance Druid", DRUID, (SPIRIT,), (CRIT, HASTE, MASTERY), (MACE, MACE_2H, DAGGER, STAFF), held=True,
         default=True),
    Spec(281, "Feral Druid", DRUID, (AGILITY,), (HASTE, CRIT, VERSATILITY), (MACE_2H, POLEARM, STAFF)),
    Spec(281, "Feral Druid, tank", DRUID, (AGILITY,), (DODGE,), (MACE_2H, POLEARM, STAFF), tank=True),
    Spec(282, "Restoration Druid", DRUID, (INTELLECT, SPIRIT), (HASTE, CRIT, VERSATILITY),
         (MACE, MACE_2H, DAGGER, STAFF), held=True, healer=True),
    # The Hero has no spec to read: its stat focus is the spec. Hybrid (5) is rolled into Agility or Intellect in C++.
    Spec(1, "Hero, Strength", HERO, (STRENGTH,), ALL_SECONDARIES, MELEE_1H + MELEE_2H + (FIST,), default=True),
    Spec(1, "Hero, Strength tank", HERO, (STRENGTH,), (BLOCK, DODGE, PARRY), MELEE_1H + MELEE_2H, shield=True,
         tank=True),
    Spec(2, "Hero, Agility", HERO, (AGILITY,), ALL_SECONDARIES,
         MELEE_1H + (FIST, DAGGER, POLEARM, STAFF, BOW, GUN, CROSSBOW)),
    Spec(2, "Hero, Agility tank", HERO, (AGILITY,), (DODGE, PARRY), MELEE_1H + (FIST, DAGGER, POLEARM, STAFF),
         shield=True, tank=True),
    Spec(3, "Hero, Intellect", HERO, (INTELLECT,), ALL_SECONDARIES, ROBE_WEAPONS + (MACE, SWORD), held=True),
    Spec(3, "Hero, Intellect tank", HERO, (INTELLECT,), (BLOCK, DODGE, PARRY), ROBE_WEAPONS + (MACE, SWORD),
         shield=True, held=True, tank=True),
    Spec(4, "Hero, Spirit", HERO, (SPIRIT,), ALL_SECONDARIES, ROBE_WEAPONS + (MACE, SWORD), held=True),
    Spec(4, "Hero, Spirit tank", HERO, (SPIRIT,), (BLOCK, DODGE, PARRY), ROBE_WEAPONS + (MACE, SWORD), shield=True,
         held=True, tank=True),
)

# --- bags -------------------------------------------------------------------------------------------------------------
BAG_NAME = "Satchel of Helpful Goods"
HEROIC_TEXT = "Spoils of a heroic dungeon: consumables and trade goods."


@dataclass(frozen=True)
class Band:
    first: int    # the bag of the first run of the day (stock items 51999-52003, and 70700)
    repeat: int   # the smaller bag of every later run (new items)
    item_level: int
    repeat_quests: tuple[int, ...]
    fallback_level: int   # the lowest level of the band, for the loot of a bag the script could not fill


BANDS = (
    Band(51999, 70701, 1, (24889, 24890), 15),
    Band(52000, 70702, 30, (24891,), 26),
    Band(52001, 70703, 41, (24892,), 35),
    Band(52002, 70704, 50, (24893,), 46),
    Band(52003, 70705, 57, (24894,), 56),
)
HEROIC_BAND = Band(70700, 70706, 60, (90001,), 60)
REPEAT_BAGS = tuple(band.repeat for band in (*BANDS, HEROIC_BAND))


def bags() -> list[dict]:
    """Every lfg_bag row. "Level" is the player's when the bag is filled, so every normal bag has both columns of the
    plan's table."""
    base = {"guardian": 0, "flask_chance": 0, "enchant_chance": 0, "gem_chance": 0, "single_roll": 0, "meta_chance": 0,
            "bundles": 1, "bonus_chance": 0, "missive_weight": 0, "bonus_key": 0, "gear": 0}

    def bonus(key):
        return {"bonus_chance": 10, "bonus_key": key, "missive_weight": BONUSES[key][0]}

    first_leveling = {**base, "guardian": 1, "enchant_chance": 100, **bonus(BONUS_LEVELING), "gear": 1}
    first_60 = {**base, "guardian": 1, "enchant_chance": 50, "gem_chance": 50, **bonus(BONUS_60), "gear": 1}
    repeat_leveling = {**base, "enchant_chance": 25}
    repeat_60 = {**base, "enchant_chance": 12.5, "gem_chance": 12.5, "single_roll": 1}
    heroic_first = {**base, "guardian": 1, "flask_chance": 15, "enchant_chance": 100, "gem_chance": 100,
                    "meta_chance": 5, "bundles": 2, **bonus(BONUS_HEROIC)}
    out = []
    for band in BANDS:
        for entry, leveling, at_60, word in ((band.first, first_leveling, first_60, "first run"),
                                             (band.repeat, repeat_leveling, repeat_60, "repeat run")):
            out.append({"entry": entry, "min_level": 1, "max_level": 59, **leveling, "comment": f"{word}, below 60"})
            out.append({"entry": entry, "min_level": 60, "max_level": MAX_LEVEL, **at_60, "comment": f"{word}, 60"})
    out.append({"entry": HEROIC_BAND.first, "min_level": 1, "max_level": MAX_LEVEL, **heroic_first,
                "comment": "heroic, first run"})
    out.append({"entry": HEROIC_BAND.repeat, "min_level": 1, "max_level": MAX_LEVEL, **repeat_60,
                "comment": "heroic, repeat run"})
    return sorted(out, key=lambda row: (row["entry"], row["min_level"]))


def supply_at(kind: int, key: int, level: int) -> list[dict]:
    """The rows a bag rolls one choice of."""
    return [row for row in supplies() if row["kind"] == kind and row["key"] == key
            and row["min_level"] <= level <= row["max_level"]]


def fallback_loot() -> list[dict]:
    """The item_loot_template rows of every bag: healing potions and cloth of the band. The script replaces them; they
    drop only when it could not fill the bag, and every bag needs at least one row for its stored loot to load."""
    out = []
    for band in (*BANDS, HEROIC_BAND):
        potion = supply_at(HEALING, 0, band.fallback_level)[0]
        cloth = supply_at(BUNDLE, TAILORING, band.fallback_level)[0]
        for entry in (band.first, band.repeat):
            out.append({"entry": entry, "item": potion["item"], "min": 3, "max": 5, "name": potion["name"]})
            out.append({"entry": entry, "item": cloth["item"], "min": cloth["min_count"], "max": cloth["max_count"],
                        "name": cloth["name"]})
    return sorted(out, key=lambda row: (row["entry"], row["item"]))


# Stock loot references of the bags 51999-52003, unused now (checked in the live DB 2027-01-02: no loot table names
# them but those five bags). 10054-10061 stay: the TBC and Wrath bags 52004 and 52005 use them.
UNUSED_REFERENCES = (10036, 10053)
