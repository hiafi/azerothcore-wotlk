"""
The Stratholme quest reward items (docs/plans/dungeon-quests/dungeon-quests.STAGE-Q60-HANDOFF.md, stage Q60-A; the
Dungeon quests section of docs/dungeons/stratholme-rework.md, approved 2026-12-28; ruling 24 of
docs/plans/quest-reward-itemization/): fourteen new items on the one-tier `quest_reward` ladder (ladders.py), the same
item stat system and rules as the stock quest rewards of quest_rewards.py and the earlier dungeon quest rewards
(sunken_temple_x_quest_rewards.py).

- item level: 63 for the epics of Above and Beyond (5263, the open-world capstone), 60 for the blues of The Crusade's
  True Master (90127) and The Active Agent (5213), 55 for the greens of The Flesh Does Not Lie (5212);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue or an epic two secondaries and a 60% share (ruling
  19); a ring, a neck or a trinket has no primary (rulings 18 and 22);
- ruling 24: a ring, a neck, a trinket or an Intellect piece takes no tank stat (the shield and the plate do);
- every healer piece is cloth.

File name and mint order: source/items files load in alphabetical order and items mint in load order, so the level 60
dungeon quest set takes the `x_dungeon_quests_60_<letter>_<dungeon>.py` names: they sort after every file whose ids are
minted, and the letter keeps the stages' ids in order whenever the write run comes: a Stratholme (77606-77619), b
Scholomance (77620-77627), then c Blackrock Spire and d Dire Maul (stage Q60-B). A dungeon's scope owns its file through
`sources:` in source/scopes.yaml, since the name does not start with the dungeon's. The SQL
(rev_dungeon_quests_stratholme.sql) sets the minted ids as literals with a name guard on each, and
lib/test_dungeon_quests_60.py pins them against item_ids.lock once the write run has minted them.

Each new item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type): none is used as a donor or a base by another items file or named as a kept drop in a dungeon doc (grep
of source/items and docs/dungeons, 2026-12-28). The looks are placeholders until the designer says otherwise. Keys are
`stratq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: two secondaries
NO_PRIMARY = 0       # a ring, a neck or a trinket: secondary stats only (rulings 18 and 22)
ILEVEL = {GREEN: 55, BLUE: 60, EPIC: 63}


def _item(key, name, like, quality, primary, secondary):
    share = NO_PRIMARY if primary is None else GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ILEVEL[quality], quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 5263 Above and Beyond: the capstone's epic choice of five, one per role.

# Tanks, a shield (the look is Garrett Family Crest). Shape 83 is the one Parry / Versatility pair there is.
_item("stratq_oathkeepers_aegis", "Oathkeeper's Aegis", 13083, EPIC, "Strength (Solo)", "Parry/Versatility (Any)")
# Strength damage, a plate head (the look is Whitesoul Helm).
_item("stratq_greathelm_of_the_broken_crusade", "Greathelm of the Broken Crusade", 12633, EPIC, "Strength (Solo)",
      "Crit/Haste")
# Agility damage, a polearm (the look is Stonecutting Glaive, whose 3.7 sec swing it takes).
_item("stratq_zverenhoffs_reach", "Zverenhoff's Reach", 20660, EPIC, "Agility (Solo)", "Crit/Haste")
# Casters, a cloth head (the look is Dreadmaster's Shroud).
_item("stratq_cowl_of_the_burning_city", "Cowl of the Burning City", 13936, EPIC, "Intellect (Solo)", "Crit/Mastery")
# Healers, a cloth shoulder (the look is Argent Shoulders).
_item("stratq_lightbringers_mantle", "Lightbringer's Mantle", 19059, EPIC, "Spirit (Solo)", "Haste/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# 90127 The Crusade's True Master: a blue choice of four, one per role.

# Tanks, a ring (the look is Protector's Band): no tank stat on a ring (ruling 24).
_item("stratq_bastion_gatekeepers_band", "Bastion Gatekeeper's Band", 19514, BLUE, None, "CDH/Versatility")
# Physical damage, a neck (the look is Amulet of the Redeemed).
_item("stratq_chain_of_the_unmasked", "Chain of the Unmasked", 22327, BLUE, None, "Crit/Proc")
# Casters, a cloak (the look is Cloak of Warding).
_item("stratq_shroud_of_the_false_crusade", "Shroud of the False Crusade", 18413, BLUE, "Intellect (Solo)",
      "Haste/Mastery")
# Healers, cloth wrists (the look is Bracers of Mending).
_item("stratq_lightkeepers_wraps", "Lightkeeper's Wraps", 23129, BLUE, "Spirit (Solo)", "Crit/Haste")

# ---------------------------------------------------------------------------------------------------------------------
# 5213 The Active Agent: two blue trinkets beside the stock Seal of the Dawn and Rune of the Dawn.

# Tanks (the look is Mark of Resolution): no tank stat on a trinket (ruling 24).
_item("stratq_ward_of_the_dawn", "Ward of the Dawn", 17759, BLUE, None, "CDH/Versatility")
# Healers (the look is Talisman of Arathor).
_item("stratq_grace_of_the_dawn", "Grace of the Dawn", 20071, BLUE, None, "Haste/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# 5212 The Flesh Does Not Lie: a green choice of three.

# Tanks, a plate shoulder (the look is Runic Plate Shoulders).
_item("stratq_gravewalkers_spaulders", "Gravewalker's Spaulders", 12610, GREEN, "Strength (Solo)", "Parry (Solo)")
# Physical damage, leather feet (the look is Adventurer's Boots).
_item("stratq_plaguecutters_boots", "Plaguecutter's Boots", 10257, GREEN, "Agility (Solo)", "Haste (Solo)")
# Casters, cloth hands (the look is Abyssal Cloth Handwraps).
_item("stratq_fleshgatherers_gloves", "Fleshgatherer's Gloves", 20655, GREEN, "Intellect (Solo)", "Proc (Solo)")
