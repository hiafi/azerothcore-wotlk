"""
The Scholomance quest reward items (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-A; the
Dungeon quests section of docs/dungeons/scholomance-rework.md, approved 2026-12-28): eight new items on the one-tier
`quest_reward` ladder. The rules, the file name and the mint order are x_dungeon_quests_60_a_stratholme.py's; this file
takes 77620-77627.

The capstone 5466 The Lich, Ras Frostwhisper keeps its four stock rewards with their stats, raised from blue to epic in
quest_rewards.lock (13982, 13984, 13986, 14002; item level 63 as they were); only its tank choice is new here.

Each new item looks like a stock item of the same slot and level range (`like=`): none is used as a donor or a base by
another items file or named as a kept drop in a dungeon doc (grep of source/items and docs/dungeons, 2026-12-28).
Gandling's Lost Lecture must look like a book; every blue book of the level range is a base or a donor already, so it
takes the look of an epic one. Keys are `scholoq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: two secondaries
NO_PRIMARY = 0       # a ring or a neck: secondary stats only (ruling 18)
ILEVEL = {GREEN: 55, BLUE: 60, EPIC: 63}


def _item(key, name, like, quality, primary, secondary):
    share = NO_PRIMARY if primary is None else GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ILEVEL[quality], quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 5466 The Lich, Ras Frostwhisper: the tank choice beside the four stock rewards.

# Tanks, plate legs (the look is Legplates of Vigilance).
_item("scholoq_greaves_of_caer_darrow", "Greaves of Caer Darrow", 22328, EPIC, "Strength (Solo)", "Parry/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# 90128 School's Out: a blue choice of four, one per role.

# Tanks, a ring (the look is Band of the Cultist): no tank stat on a ring (ruling 24).
_item("scholoq_headmasters_seal", "Headmaster's Seal", 20721, BLUE, None, "Mastery/Versatility")
# Physical damage, a neck (the look is Pendant of Celerity).
_item("scholoq_expulsion_notice", "Expulsion Notice", 22340, BLUE, None, "Haste/Mastery")
# Casters, a book held in the off-hand (the look is Tome of Arcane Domination).
_item("scholoq_gandlings_lost_lecture", "Gandling's Lost Lecture", 19308, BLUE, "Intellect (Solo)", "Haste/Proc")
# Healers, cloth wrists (the look is Magiskull Cuffs).
_item("scholoq_truants_wraps", "Truant's Wraps", 13107, BLUE, "Spirit (Solo)", "Crit/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# 5529 Plagued Hatchlings: a green choice of three.

# Tanks, a plate waist (the look is Handcrafted Mastersmith Girdle).
_item("scholoq_boneclutch_belt", "Boneclutch Belt", 13502, GREEN, "Strength (Solo)", "Parry (Solo)")
# Physical damage, leather hands (the look is Gargoyle Slashers).
_item("scholoq_hatchling_hide_gloves", "Hatchling Hide Gloves", 13957, GREEN, "Agility (Solo)", "Crit (Solo)")
# Healers, a cloth waist (the look is Stormpike Cloth Girdle).
_item("scholoq_eggwardens_sash", "Eggwarden's Sash", 19094, GREEN, "Spirit (Solo)", "Haste (Solo)")
