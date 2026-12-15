"""
The Classless Hero, class 10: its client and server class tables (Classless Hero HC2, plan
`.agents/plans/classless-hero/classless-hero.PLAN.md` sections 3.1-3.3 and 3.7; tool docs in
`.agents/docs/systems/dbc-tools.md`, "Class tables of a new player class").

Rulings (user, 2026-12-11): class 10, display power mana, `SpellClassSet` 16, pet token "PET" (1A); all ten playable
races; the Warrior's start outfit; at creation only attack, racials, languages and the Hearthstone (5A).

Boot order: once ChrClasses row 10 and a `playercreateinfo` row for class 10 exist, a missing `player_class_stats` row
makes the worldserver exit. `playercreateinfo`, `playercreateinfo_action` and `player_class_stats` for class 10 are the
hand-written HC2 migration in `data/sql/updates/pending_db_world/`; ship it in the same import as this file's rows.
"""

from lib import hero_abilities
from lib.dsl.classes import (
    char_base_info, char_start_outfit, gt_class_rows, new_chr_class, override_skill_race_class_info, skill_line,
    skill_race_class_info,
)
from lib.dsl.registry import override_skill_line_ability

HERO = 10
HERO_MASK = 1 << (HERO - 1)
WARRIOR, PALADIN, ROGUE, MAGE = 1, 2, 4, 8
# Ascension's Hero row has Flags 2 and Field01 0, the helper's defaults (and the Mage's, Priest's and Rogue's).
new_chr_class(HERO, "Hero", "HERO", power_type=0, spell_class_set=16, pet_name_token="PET")

# The ten playable races (9, the Goblin, has no player data).
RACES = (1, 2, 3, 4, 5, 6, 7, 8, 10, 11)
BLOOD_ELF = 10
char_base_info(RACES, HERO)

# --- start outfit (5A: the Warrior's) --------------------------------------------------------------------------------
# One row per race and sex. The Blood Elf has no Warrior outfit in 3.3.5, so it takes the Blood Elf Paladin's (shirt,
# pants, boots, Battleworn Claymore, Hearthstone), the nearest melee kit. Own rows instead of Player::Create's Death
# Knight style class mapping: no core edit, and the create screen shows the outfit from the client's copy.
_outfit_id = 1000
for _race in RACES:
    for _sex in (0, 1):
        _template_class = PALADIN if _race == BLOOD_ELF else WARRIOR
        char_start_outfit(_outfit_id, race=_race, class_id=HERO, sex=_sex, template=(_race, _template_class, _sex))
        _outfit_id += 1

# --- skills held at creation -----------------------------------------------------------------------------------------
# Player::_LoadSkills deletes any skill with no SkillRaceClassInfo row for the race and class, and LearnDefaultSkill
# skips one, so every skill the Hero holds needs a row with bit 512. The stock rows below are the race's own row of
# each `playercreateinfo_skills` skill with classMask 0 (the only rows a Hero gets: the loader refuses a class 10 mask).
# Defense (row 4), GENERIC (5) and Language: Draenei (875) already cover class 10.
_CREATION_SKILL_ROWS = (
    40,   # Language: Common
    48,   # Language: Orcish
    44,   # Language: Dwarven
    42,   # Language: Darnassian
    50,   # Language: Taurahe
    882,  # Language: Thalassian
    46,   # Language: Gnomish
    52,   # Language: Troll
    741,  # Language: Gutterspeak
    68,   # Dwarf - Racial
    71,   # Tauren - Racial
    70,   # Orc - Racial
    69,   # Night Elf - Racial
    72,   # Undead - Racial
    841,  # Troll - Racial
    861,  # Gnome - Racial
    862,  # Human - Racial
    867,  # Blood Elf - Racial
    877,  # Draenei - Racial
    6,    # Unarmed
    148,  # Cloth
    938,  # Mounts
    939,  # Companion Pets
    947,  # Companion Pets (second stock row)
)
for _row in _CREATION_SKILL_ROWS:
    override_skill_race_class_info(_row, add_class=HERO)

# The professions (HC2 review): with ValidateSkillLearnedBySpells = 1, Player::_LoadSkills drops any skill with no
# row for the class, so a Hero would lose every profession at relog. Each stock row is the profession's only one
# (every race, ClassMask 1535). First Aid and Riding already list class 10 (ClassMask 262111).
_PROFESSION_ROWS = (
    243,  # Blacksmithing
    899,  # Leatherworking
    241,  # Alchemy
    28,   # Herbalism
    282,  # Cooking
    29,   # Mining
    284,  # Tailoring
    244,  # Engineering
    281,  # Enchanting
    27,   # Fishing
    30,   # Skinning
    866,  # Jewelcrafting
    900,  # Inscription
)
for _row in _PROFESSION_ROWS:
    override_skill_race_class_info(_row, add_class=HERO)

# The weapon skills of the start outfits: Two-Handed Swords, Two-Handed Maces, Two-Handed Axes, Thrown. The
# Hero's first-login script grants them (custom_hero.cpp) so the outfit weapon equips; the rest of the armor and
# weapon list follows below. New rows, any race, Flags 128 like the stock weapon rows.
_OUTFIT_WEAPON_SKILLS = (55, 160, 172, 176)
for _offset, _skill in enumerate(_OUTFIT_WEAPON_SKILLS):
    skill_race_class_info(2000 + _offset, skill=_skill, class_mask=HERO_MASK, flags=128)

# --- armor and weapon proficiencies (6A, pulled forward from HC6 by the HC3 playtest) --------------------------------
# Every armor type, shields and every weapon skill from level 1. Custom_WeaponProficiency grants each weapon skill the
# Hero has a row for (and its proficiency spell) on every login, so existing Heroes catch up; its armor list grants
# Leather, Mail, Plate and Shield to class 10. No stock weapon or armor row has bit 512, so these are new rows, any
# race, Flags 128 like the stock weapon and armor rows (Fist Weapons keeps its stock 130), MinLevel 0 (the stock
# Polearms, Mail and Plate rows say 20 or 40; the core ignores MinLevel).
_ALL_PROFICIENCY_SKILLS = (
    (43, 128),   # Swords
    (44, 128),   # Axes
    (54, 128),   # Maces
    (229, 128),  # Polearms
    (136, 128),  # Staves
    (173, 128),  # Daggers
    (473, 130),  # Fist Weapons
    (45, 128),   # Bows
    (46, 128),   # Guns
    (226, 128),  # Crossbows
    (228, 128),  # Wands
    (414, 128),  # Leather
    (413, 128),  # Mail
    (293, 128),  # Plate Mail
    (433, 128),  # Shield
    (118, 146),  # Dual Wield (28A; Flags 146 like the stock rows, MinLevel 0 where the Shaman row says 40)
)
for _offset, (_skill, _flags) in enumerate(_ALL_PROFICIENCY_SKILLS, start=len(_OUTFIT_WEAPON_SKILLS)):
    skill_race_class_info(2000 + _offset, skill=_skill, class_mask=HERO_MASK, flags=_flags)

# --- class skill lines (HC6, decision 12B) ---------------------------------------------------------------------------
# One spellbook tab per class: ten Hero skill lines (category 7, named for the class) and the SkillRaceClassInfo row
# each needs (Player::_LoadSkills deletes a skill without one). Flags 1040 like every stock spec line: the client
# shows a category 7 line as a tab only with that flag (stock Lockpicking, Runeforging, Mounts and Companions carry
# 128, 128, 2 and 0 and have no tab). The Hero's own SkillLineAbility rows (ClassMask 512, one per selectable ability)
# are source/world/hero_abilities.py. A Hero holds none of the stock spec lines (Fire 8, Arms 26, ...): they have no
# row for class 10, so a spell with both a spec row and a Hero row sorts onto the Hero tab.
for _class_id, _name, _icon in hero_abilities.CLASS_LINES:
    skill_line(hero_abilities.skill_line_id(_class_id), name=_name, icon=_icon)
    skill_race_class_info(hero_abilities.SRCI_ID_BASE + _class_id, skill=hero_abilities.skill_line_id(_class_id),
                          class_mask=HERO_MASK, race_mask=-1, flags=hero_abilities.SRCI_FLAGS)

# Lockpicking (Pick Lock) and Runeforging: class skills that Player::_addSpell grants with the first spell of the line
# (SKILL_LOCKPICKING and SKILL_RUNEFORGING, TrivialSkillLineRankHigh 0), so a Hero that learns Pick Lock or Runeforging
# keeps the skill at relog. Flags 128 and no tab, as stock.
for _row in (601, 936):
    override_skill_race_class_info(_row, add_class=HERO)

# Left out on purpose (HC6 handoff, "report which obsolete lines you left out"): Survival 865 (row 865, the retired
# Survival skill of every class), the per-race riding lines of 2.x (Horse 87/441, Wolf 94/443, Tiger 92/481, Ram 89/442,
# Raptor 445/446, Mechanostrider 461/501, Undead Horsemanship 463/464, Kodo 781: Riding 762 replaced them and already
# lists class 10), Internal 769 (no spell uses it), the skill lines without a SkillLine row (old talent tab remnants),
# and the pet lines (a pet's, not the player's). The stock spec lines stay off a Hero by design (above).

# --- racials (5A) ----------------------------------------------------------------------------------------------------
# A racial with class variants is learned only from the SkillLineAbility row whose ClassMask holds the class. The Hero
# takes the Shaman's variants (a mana hybrid of attack and spell power: Blood Fury 33697, Command 65222, Heroic Presence
# 28878, Gift of the Naaru 59547, Shadow Resistance 59540); the Blood Elf's mana Arcane Torrent (28730, no Shaman
# variant); the Night Elf's Elusiveness (21009, the stock row's own class list plus the Hero) and Cloth (9078); and
# Block (107, Warrior, Paladin and Shaman) for shields (6A). Rows with ClassMask 0 need nothing.
_HERO_SKILL_LINE_ABILITIES = {
    15035: 64 | HERO_MASK,     # Blood Fury 33697 (Orc, Shaman variant)
    21040: 64 | HERO_MASK,     # Command 65222 (Orc, Shaman variant)
    20665: 1085 | HERO_MASK,   # Elusiveness 21009 (Night Elf)
    14013: 406 | HERO_MASK,    # Arcane Torrent 28730 (Blood Elf, mana)
    14023: 208 | HERO_MASK,    # Heroic Presence 28878 (Draenei, spell hit variant)
    20176: 64 | HERO_MASK,     # Shadow Resistance 59540 (Draenei, Shaman variant)
    20182: 64 | HERO_MASK,     # Gift of the Naaru 59547 (Draenei, Shaman variant)
    4999: 1535 | HERO_MASK,    # Cloth 9078
    2200: 67 | HERO_MASK,      # Block 107 (Defense)
    # The proficiency spells of the outfit weapon skills above (Thrown's 2567 has ClassMask 0 already).
    256: 39 | HERO_MASK,       # Two-Handed Swords 202
    3214: 1123 | HERO_MASK,    # Two-Handed Maces 199
    3213: 103 | HERO_MASK,     # Two-Handed Axes 197
    # 6A: the proficiency spells of every other weapon and armor skill, learned with the skill (acquire method 2).
    252: 431 | HERO_MASK,      # Swords 201
    248: 111 | HERO_MASK,      # Axes 196
    254: 1147 | HERO_MASK,     # Maces 198
    2928: 1063 | HERO_MASK,    # Polearms 200
    700: 1493 | HERO_MASK,     # Staves 227
    1387: 1501 | HERO_MASK,    # Daggers 1180
    8438: 1101 | HERO_MASK,    # Fist Weapons 15590
    246: 13 | HERO_MASK,       # Bows 264
    251: 13 | HERO_MASK,       # Guns 266
    2929: 13 | HERO_MASK,      # Crossbows 5011
    2927: 400 | HERO_MASK,     # Wands 5009
    4998: 1135 | HERO_MASK,    # Leather 9077
    4997: 103 | HERO_MASK,     # Mail 8737
    4141: 35 | HERO_MASK,      # Plate Mail 750
    5006: 67 | HERO_MASK,      # Shield 9116
    610: 109 | HERO_MASK,      # Dual Wield 674 (28A)
    # The ranged attacks those skills teach: Shoot (wand) 5019 with the Wands skill, and the Warrior's and Rogue's
    # Shoot 3018 with Bows, Guns and Crossbows (learned on skill value). Throw 2764 has ClassMask 0 already.
    2935: 400 | HERO_MASK,     # Shoot 5019 (Wands)
    15696: 9 | HERO_MASK,      # Shoot 3018 (Bows)
    15695: 9 | HERO_MASK,      # Shoot 3018 (Guns)
    15697: 9 | HERO_MASK,      # Shoot 3018 (Crossbows)
}
for _sla, _mask in _HERO_SKILL_LINE_ABILITIES.items():
    override_skill_line_ability(_sla, class_mask=_mask)

# --- game tables (4B) ------------------------------------------------------------------------------------------------
# Melee crit per Agility (dodge follows it) and base melee crit: the Rogue's, for every Hero (HC11 ruling 89C; HC2 had
# the Warrior's, which put Agility Heroes far above their stock class). Spell crit per Intellect, base spell crit,
# Spirit health regen and the out-of-combat health regen: the mean of the mana classes per level. Spirit mana regen:
# the Mage's (every mana class has the same row). Combat rating scalar (21A, kept by 91A): 1.0, melee haste 1.3 (the
# hybrid value), armor penetration 1.1 (as for every class); the lambda sets every rating, so its "default" template
# row is never read.
MANA_CLASSES = (2, 3, 5, 7, 8, 9, 11)
CR_HASTE_MELEE, CR_ARMOR_PENETRATION = 17, 24
gt_class_rows(
    HERO,
    template={"default": WARRIOR, "melee_crit": ROGUE, "melee_crit_base": ROGUE, "spell_crit": MANA_CLASSES,
              "spell_crit_base": MANA_CLASSES, "regen_hp_per_spt": MANA_CLASSES, "oct_regen_hp": MANA_CLASSES,
              "regen_mp_per_spt": MAGE, "oct_regen_mp": MAGE},
    class_rating_scalar=lambda rating, _template: {CR_HASTE_MELEE: 1.3, CR_ARMOR_PENETRATION: 1.1}.get(rating, 1.0),
)
