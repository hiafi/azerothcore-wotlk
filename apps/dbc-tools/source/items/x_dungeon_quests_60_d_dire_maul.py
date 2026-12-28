"""
The Dire Maul quest reward items (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-B; "Dungeon
quests added" in docs/dungeons/dire-maul-rework.md, approved 2026-12-28): ten new items on the one-tier `quest_reward`
ladder. The rules, the file name and the mint order are x_dungeon_quests_60_a_stratholme.py's; this file takes
77637-77646.

The Treasure of the Shen'dralar (7462, 7877) keeps its three stock blues beside the two new ones. Pusillin and the
Elder Azj'Tordin (7441) keeps its stock greens. The East capstone is live already (Lethtendris's Web).

Each new item looks like a stock item of the same slot and level range (`like=` copies the look, no flag or class
lock): none is used as a donor or a base by another items file or named as a kept drop in a dungeon doc (grep of
source/items and docs/dungeons, 2026-12-28). Keys are `dmaulq60_<name>` (`dmaulq_` is the live Lethtendris's Web set).
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE = 2, 3
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: two secondaries
NO_PRIMARY = 0       # a ring or a neck: secondary stats only (ruling 18)
ILEVEL = {GREEN: 55, BLUE: 60}


def _item(key, name, like, quality, primary, secondary):
    share = NO_PRIMARY if primary is None else GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ILEVEL[quality], quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 90130 The Root of the Rot (East): a choice of four (blue, item level 60)
# ---------------------------------------------------------------------------------------------------------------------

# Tank ring; looks like Deep Rooted Ring
_item("dmaulq60_keepers_rootband", "Keeper's Rootband", like=19109, quality=BLUE,
      primary=None, secondary="CDH/Versatility")
# Physical damage neck; looks like Eidolon Talisman
_item("dmaulq60_satyrhorn_pendant", "Satyrhorn Pendant", like=18340, quality=BLUE,
      primary=None, secondary="Crit/Mastery")
# Caster cloak; looks like Frostwolf Advisor's Cloak
_item("dmaulq60_cloak_of_the_clean_grove", "Cloak of the Clean Grove", like=19085, quality=BLUE,
      primary="Intellect (Solo)", secondary="Crit/Haste")
# Healer cloth wrist; looks like Elegant Bracers
_item("dmaulq60_bough_wardens_wraps", "Bough-Warden's Wraps", like=10213, quality=BLUE,
      primary="Spirit (Solo)", secondary="Haste/CDH")


# ---------------------------------------------------------------------------------------------------------------------
# 7462 and 7877 The Treasure of the Shen'dralar (West): the fourth and fifth choices (blue, item level 60)
# ---------------------------------------------------------------------------------------------------------------------

# Tank shield; looks like Argent Defender
_item("dmaulq60_shendralar_bulwark", "Shen'dralar Bulwark", like=13243, quality=BLUE,
      primary="Strength (Solo)", secondary="Parry/Haste")
# Healer cloth feet; looks like The Postmaster's Treads
_item("dmaulq60_athenaeum_slippers", "Athenaeum Slippers", like=13391, quality=BLUE,
      primary="Spirit (Solo)", secondary="Haste/Mastery")


# ---------------------------------------------------------------------------------------------------------------------
# 90131 A Crown for Nobody (North): a choice of four (blue, item level 60)
# ---------------------------------------------------------------------------------------------------------------------

# Tank ring; looks like Maiden's Circle
_item("dmaulq60_kingsbane_band", "Kingsbane Band", like=13001, quality=BLUE,
      primary=None, secondary="Mastery/Versatility")
# Physical damage neck; looks like Beads of Ogre Might
_item("dmaulq60_gordok_tooth_necklace", "Gordok Tooth Necklace", like=22150, quality=BLUE,
      primary=None, secondary="Haste/Proc")
# Caster cloak; looks like Armswake Cloak
_item("dmaulq60_cape_of_the_new_king", "Cape of the New King", like=13203, quality=BLUE,
      primary="Intellect (Solo)", secondary="Mastery/Proc")
# Healer cloth wrist; looks like Elunarian Cuffs
_item("dmaulq60_ogre_tamers_wraps", "Ogre Tamer's Wraps", like=14457, quality=BLUE,
      primary="Spirit (Solo)", secondary="Crit/Mastery")
