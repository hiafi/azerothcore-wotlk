"""
The Razorfen Kraul quest reward items (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md 4.Q and
section 7 #40 A; the Dungeon quests walkthrough of docs/dungeons/razorfen-kraul-rework.md, rewards approved by ruling
40; ruling 24 of docs/plans/quest-reward-itemization/): fourteen new items on the one-tier `quest_reward` ladder
(ladders.py), the same item stat system and rules as the stock quest rewards of quest_rewards.py and the earlier
dungeon quest rewards (wailing_caverns_x_quest_rewards.py).

- item level = quest level + 5: 35 for Mortality Wanes (1142, quest level 30), 31 for Going, Going, Guano! (1109,
  quest level 26), 32 for The Kraul's War Band (90121) and Blood Gone Bad (90122) (quest level 27);
- the capstone epics (1101 A Vengeful Fate and 1102 The Crone of the Kraul, quest level 27): the three stock blues
  stand at item level 36 (their stock level, above the target 32) and an epic upgrade never lowers an item level
  (lib/quest_rewards: "epic keeps its level"), so they stay at 36, and the two new epics are built at 36 to match
  (designer question in the Q report; B: all five at 32);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue or an epic two secondaries and a 60% share (ruling 19),
  a ring has no primary (ruling 18);
- ruling 24: no tank stat on the ring, a Spirit or an Intellect piece; the tank pieces are the plate shoulders
  (Strength, Dodge), the cloak (Strength, Dodge / Versatility) and the stock Marbled Buckler (a lock line);
- every healer piece is cloth (Spirit).

**1101 / 1102 (epic, item level 36)**: the stock Berylline Pads 4197, Stonefist Girdle 6742 and Marbled Buckler 6725
turn epic with new shapes by lines of quest_rewards.lock (Intellect, Haste / Mastery; Agility, Crit / Haste; Strength,
Block / Versatility). New: **Crone's End Handwraps** (cloth hands, Spirit, Crit / Haste; healer) and **Vengeful
Vambraces** (plate wrist, Strength, Haste / Mastery).

**1142 Mortality Wanes (green, 35)**: the stock Mourning Shawl 6751 and Lancer Boots 6752 stay; new **Fallowbrook
Sash** (cloth waist, Spirit, Crit; healer).

**1109 Going, Going, Guano! (green, 31)**: **Guano-stained Grips** (leather hands, Agility, Crit), **Batwing Cuffs**
(cloth wrist, Intellect, Haste), **Cave Crawler Sabatons** (plate feet, Strength, Mastery).

**90121 The Kraul's War Band (green, 32)**: **War Band Pauldrons** (plate shoulder, Strength, Dodge; tank),
**Kraulwatcher's Slippers** (cloth feet, Spirit, Haste; healer), **Band of the Broken Kraul** (ring, Versatility, no
primary).

**90122 Blood Gone Bad (blue, 32)**: **Bloodcleansed Breastplate** (plate chest, Strength, Crit / Haste), **Clotguard
Shoulderpads** (leather shoulder, Agility, Haste / Versatility), **Hood of the Clean Well** (cloth head, Intellect,
Crit / Mastery), **Purified Treads** (cloth feet, Spirit, Haste / Mastery; healer), **Cloak of the Boar God's Mercy**
(cloak, Strength, Dodge / Versatility; tank).

The fourteen take the next fourteen ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `razorfen_kraul_x_quest_rewards.py` to sort after the
gear's files (razorfen_kraul_warrens.py, razorfen_kraul_x_hard_mode_trigger.py) and before
`scarlet_monastery_*.py` (whose ids are minted already): the gear's new ids stay as they are and these fourteen follow
them. The SQL (rev_dungeon_quests_razorfen_kraul.sql) sets the minted ids as literals and guards each reward UPDATE on
the expected item name, and lib/test_razorfen_kraul_dungeon_quests.py pins the ids against item_ids.lock once the
write run has minted them (the deploy gate: run it between the write run and db-import with RFKQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot (`like=`: class, subclass, display, material, inventory type,
sheath): none is used as a donor by another items file or named in a dungeon design. The names are the walkthrough's;
the looks are placeholders until the designer says otherwise. Keys are `rfkq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue or an epic with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)

ILEVEL_CAPSTONE = 36     # 1101 / 1102, quest level 27: the stock blues' 36, which their epics keep
ILEVEL_MORTALITY = 35    # 1142, quest level 30 + 5
ILEVEL_GUANO = 31        # 1109, quest level 26 + 5
ILEVEL_WAR_BAND = 32     # 90121, quest level 27 + 5
ILEVEL_BLOOD = 32        # 90122, quest level 27 + 5


def _pair(key, name, like, ilvl, quality, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 1101 A Vengeful Fate / 1102 The Crone of the Kraul: the two new epics beside the stock three (quest_rewards.lock).

# The healer's cloth hands (the look is Elder's Gloves). Spirit, Crit / Haste.
_pair("rfkq_crones_end_handwraps", "Crone's End Handwraps", 7366, ILEVEL_CAPSTONE, EPIC, "Spirit (Solo)",
      "Crit/Haste")
# The Strength plate wrist (the look is Field Plate Vambraces). Strength, Haste / Mastery.
_pair("rfkq_vengeful_vambraces", "Vengeful Vambraces", 9285, ILEVEL_CAPSTONE, EPIC, "Strength (Solo)",
      "Haste/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# 1142 Mortality Wanes: the healer's green beside the stock Mourning Shawl and Lancer Boots.

# The healer's cloth waist (the look is Sage's Sash). Spirit, Crit.
_green("rfkq_fallowbrook_sash", "Fallowbrook Sash", 6611, ILEVEL_MORTALITY, "Spirit (Solo)", "Crit (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 1109 Going, Going, Guano!: a green choice of three (the stock quest has no item).

# Leather hands (the look is Scaled Leather Gloves). Agility, Crit.
_green("rfkq_guano_stained_grips", "Guano-stained Grips", 9832, ILEVEL_GUANO, "Agility (Solo)", "Crit (Solo)")
# Cloth wrist (the look is Raincaller Cuffs). Intellect, Haste.
_green("rfkq_batwing_cuffs", "Batwing Cuffs", 14187, ILEVEL_GUANO, "Intellect (Solo)", "Haste (Solo)")
# Plate feet (the look is Embossed Plate Boots). Strength, Mastery.
_green("rfkq_cave_crawler_sabatons", "Cave Crawler Sabatons", 9973, ILEVEL_GUANO, "Strength (Solo)",
       "Mastery (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90121 The Kraul's War Band: a green choice of three.

# The tank's plate shoulders (the look is Jouster's Pauldrons). Strength, Dodge.
_green("rfkq_war_band_pauldrons", "War Band Pauldrons", 8163, ILEVEL_WAR_BAND, "Strength (Solo)", "Dodge (Solo)")
# The healer's cloth feet (the look is Sage's Boots). Spirit, Haste.
_green("rfkq_kraulwatchers_slippers", "Kraulwatcher's Slippers", 6612, ILEVEL_WAR_BAND, "Spirit (Solo)",
       "Haste (Solo)")
# The ring (the look is Cobalt Ring): Versatility, no primary (ruling 18) and no tank stat.
item("rfkq_band_of_the_broken_kraul", name="Band of the Broken Kraul", like=11984, ilvl=ILEVEL_WAR_BAND,
     quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None,
     secondary="Versatility (Solo)", primary_share=NO_PRIMARY, unique_equip=False)

# ---------------------------------------------------------------------------------------------------------------------
# 90122 Blood Gone Bad: the dungeon's blue choice, one per role.

# Plate chest (the look is Jouster's Chestplate). Strength, Crit / Haste.
_pair("rfkq_bloodcleansed_breastplate", "Bloodcleansed Breastplate", 8157, ILEVEL_BLOOD, BLUE, "Strength (Solo)",
      "Crit/Haste")
# Leather shoulder (the look is Pathfinder Shoulder Pads). Agility, Haste / Versatility.
_pair("rfkq_clotguard_shoulderpads", "Clotguard Shoulderpads", 15345, ILEVEL_BLOOD, BLUE, "Agility (Solo)",
      "Haste/Versatility")
# Cloth head (the look is Shadow Hood). Intellect, Crit / Mastery.
_pair("rfkq_hood_of_the_clean_well", "Hood of the Clean Well", 4323, ILEVEL_BLOOD, BLUE, "Intellect (Solo)",
      "Crit/Mastery")
# The healer's cloth feet (the look is Thistlefur Sandals). Spirit, Haste / Mastery.
_pair("rfkq_purified_treads", "Purified Treads", 14196, ILEVEL_BLOOD, BLUE, "Spirit (Solo)", "Haste/Mastery")
# The tank's cloak (the look is Pathfinder Cloak). Strength, Dodge / Versatility.
_pair("rfkq_cloak_of_the_boar_gods_mercy", "Cloak of the Boar God's Mercy", 15340, ILEVEL_BLOOD, BLUE,
      "Strength (Solo)", "Dodge/Versatility")
