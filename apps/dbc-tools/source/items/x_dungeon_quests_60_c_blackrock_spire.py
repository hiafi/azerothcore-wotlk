"""
The Blackrock Spire quest reward items (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-B; the
Dungeon quests section of docs/dungeons/blackrock-spire-rework.md, approved 2026-12-28): nine new items on the one-tier
`quest_reward` ladder. The rules, the file name and the mint order are x_dungeon_quests_60_a_stratholme.py's; this file
takes 77628-77636.

The capstones 5102 General Drakkisath's Demise (Alliance) and 4974 For The Horde! (Horde) share their three stock
trinkets, raised from blue to epic with modern stats in quest_rewards.lock (13965, 13966, 13968; item level 63 as they
were); only the healer trinket is new here. Maxwell's Mission (5081) keeps its five stock blues beside the new bracers.

Each new item looks like a stock item of the same slot and level range (`like=` copies the look, no flag or class
lock): none is used as a donor or a base by another items file or named as a kept drop in a dungeon doc (grep of
source/items and docs/dungeons, 2026-12-28). Keys are `brsq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: two secondaries
NO_PRIMARY = 0       # a trinket, a ring or a neck: secondary stats only (rulings 18 and 22)
ILEVEL = {GREEN: 55, BLUE: 60, EPIC: 63}


def _item(key, name, like, quality, primary, secondary):
    share = NO_PRIMARY if primary is None else GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ILEVEL[quality], quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 5102 General Drakkisath's Demise, 4974 For The Horde!: the capstones' healer choice (epic, item level 63)
# ---------------------------------------------------------------------------------------------------------------------

# Healer trinket; looks like Fire Ruby
_item("brsq_flamewardens_heart", "Flamewarden's Heart", like=20036, quality=EPIC, primary=None, secondary="Haste/CDH")


# ---------------------------------------------------------------------------------------------------------------------
# 5081 Maxwell's Mission: the sixth choice (blue, item level 60)
# ---------------------------------------------------------------------------------------------------------------------

# Tank plate wrist; looks like Bracers of Undead Slaying
_item("brsq_bracers_of_the_broken_war_council", "Bracers of the Broken War Council", like=23090, quality=BLUE,
      primary="Strength (Solo)", secondary="Parry/Mastery")


# ---------------------------------------------------------------------------------------------------------------------
# 90129 The False Warchief: a choice of four (blue, item level 60)
# ---------------------------------------------------------------------------------------------------------------------

# Tank ring; looks like The Postmaster's Seal
_item("brsq_warchiefs_broken_oath", "Warchief's Broken Oath", like=13392, quality=BLUE,
      primary=None, secondary="Haste/Versatility")
# Physical damage neck; looks like Frostwolf Legionnaire's Pendant
_item("brsq_fang_of_the_false_warchief", "Fang of the False Warchief", like=19095, quality=BLUE,
      primary=None, secondary="Crit/CDH")
# Caster cloak; looks like Stormpike Sage's Cloak
_item("brsq_drape_of_the_blue_watch", "Drape of the Blue Watch", like=19086, quality=BLUE,
      primary="Intellect (Solo)", secondary="Crit/Proc")
# Healer cloth wrist; looks like Orphic Bracers
_item("brsq_matrons_wraps", "Matron's Wraps", like=18337, quality=BLUE,
      primary="Spirit (Solo)", secondary="Haste/Mastery")


# ---------------------------------------------------------------------------------------------------------------------
# 4862 En-Ay-Es-Tee-Why: a choice of three beside the Smolderweb Carrier (green, item level 55)
# ---------------------------------------------------------------------------------------------------------------------

# Tank plate waist; looks like Heroic Girdle
_item("brsq_broodguard_waistplate", "Broodguard Waistplate", like=14934, quality=GREEN,
      primary="Strength (Solo)", secondary="Parry (Solo)")
# Physical damage leather feet; looks like Nightshade Boots
_item("brsq_venomstep_boots", "Venomstep Boots", like=10222, quality=GREEN,
      primary="Agility (Solo)", secondary="Proc (Solo)")
# Caster cloth hands; looks like Celestial Handwraps
_item("brsq_silkspinners_mitts", "Silkspinner's Mitts", like=14314, quality=GREEN,
      primary="Intellect (Solo)", secondary="Haste (Solo)")
