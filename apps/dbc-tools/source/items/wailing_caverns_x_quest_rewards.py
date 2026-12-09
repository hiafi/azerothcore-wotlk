"""
The Wailing Caverns quest reward items (.agents/plans/wailing-caverns-build/wailing-caverns-build.HANDOFF.md 4.Q and
section 7 #32 A; the Dungeon quests walkthrough of docs/dungeons/wailing-caverns-rework.md, rewards approved by ruling
68; ruling 24 of docs/plans/quest-reward-itemization/): seven new items on the one-tier `quest_reward` ladder
(ladders.py), the same item stat system and rules as the stock quest rewards of quest_rewards.py (rulings 2, 6, 10, 11,
18, 19, 24) and the earlier dungeon quest rewards (dire_maul_x_quest_rewards.py, stormwind_stockade_dungeon_quests.py).

- item level = quest level + 5: 27 for Leaders of the Fang (914, quest level 22: the stock blues' 27, which the two
  epics keep) and Waking Naralex (1500, quest level 22), 26 for The Chasm's Brood (90120, quest level 21);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue or an epic two secondaries and a 60% share (ruling 19),
  a ring has no primary (ruling 18);
- ruling 24: no tank stat on the ring or a Spirit piece; the two shields are the tank pieces (Strength, Block /
  Versatility, as the walkthrough writes them) and the plate legs (Strength, Parry);
- every healer piece is cloth (the Spirit wraps and vestments); the healer's mace is a weapon, not armor.

**914 Leaders of the Fang** (the open-world quest, Horde only, XP difficulty 9): the epic choice of four at item level
27. Wingblade (6504) and Crescent Staff (6505) are stock items: their epic and their new shapes (Agility, Crit / Haste;
Intellect, Crit / Mastery) are lines of quest_rewards.lock, not declarations here. The two new epics:
**Moonshield of the Fang** (shield, Strength, Block / Versatility; tank) and **Dreamer's Branch** (one-handed mace,
Spirit, Haste / Versatility; healer). The epic weapon DPS curve is flat below item level 50 (40.89 one-handed, 34.67
two-handed at item level 27 against the blue 22.21 / 17.10), so every epic weapon here jumps far past its blue: the
report lists the numbers for the designer (shared doc section 14, "Low-level epic weapons").

**1500 Waking Naralex** (the full clear's quest, quest level 22): the dungeon's blue choice that covers every role,
item level 27: **Bulwark of the Waking** (shield, Strength, Block / Versatility; tank), **Dreamtender's Vestments**
(cloth chest, Spirit, Haste / Mastery; healer) and **Band of the Waking Dream** (ring, Crit / Haste, no primary; any
damage dealer).

**90120 The Chasm's Brood** (the south twin of Deviate Eradication, quest level 21): a green choice of two, item level
26: **Mossback Legguards** (plate legs, Strength, Parry; tank: plate is learned at level 1 here, the dungeon prereqs
work) and **Shambler-moss Wraps** (cloth hands, Spirit, Haste; healer).

The other dungeon quest rewards are stock items: Slick Deviate Leggings 6480 and Deviate Hide Pack 918 (1486, stock),
Sizzle Stick 8071 and Dagmire Gauntlets 6481 (1487; the gauntlets turn Agility, a lock line), Apothecary Gloves 10919
(962; Intellect, Crit, a lock line).

The seven take the next seven ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `wailing_caverns_x_...` to sort after
`wailing_caverns_sets.py` (the gear stage's last file) and before `zul_farrak_dungeon_quests.py` (whose ids are
minted already): the gear stage's new ids stay as they are and these seven follow them. A name that sorted earlier
would shift the gear's ids. The SQL (rev_dungeon_quests_wailing_caverns.sql) sets the minted ids as literals and guards
each reward UPDATE on the expected item name, and lib/test_wailing_caverns_dungeon_quests.py pins the ids against
item_ids.lock once the write run has minted them (the deploy gate: run it between the write run and db-import with
WCQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type, sheath, delay): Owl's Disk, Hardwood Cudgel, Seedcloud Buckler, Greenweave Robe, Viridian Band,
Saltstone Legplates and Greenweave Gloves. The names are the walkthrough's; the looks are placeholders until the
designer says otherwise. Keys are `wcq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue or an epic with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)

ILEVEL_FANG = 27     # 914, quest level 22: the stock blues' item level, which the epics keep
ILEVEL_WAKING = 27   # 1500, quest level 22 + 5
ILEVEL_BROOD = 26    # 90120, quest level 21 + 5


def _pair(key, name, like, ilvl, quality, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 914 Leaders of the Fang: the two new epics beside the stock Wingblade and Crescent Staff (quest_rewards.lock).

# The tank's shield (the look is Owl's Disk). Strength, Block / Versatility.
_pair("wcq_moonshield_of_the_fang", "Moonshield of the Fang", 4822, ILEVEL_FANG, EPIC, "Strength (Solo)",
      "Block/Versatility")
# The healer's one-handed mace (the look is Hardwood Cudgel, 2.6 s). Spirit, Haste / Versatility (ruling 24: no tank
# stat on a Spirit item).
_pair("wcq_dreamers_branch", "Dreamer's Branch", 5757, ILEVEL_FANG, EPIC, "Spirit (Solo)", "Haste/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# 1500 Waking Naralex: the dungeon's blue choice, three roles.

# The tank's shield (the look is Seedcloud Buckler, a Wailing Caverns drop the loot stage cut). Strength, Block /
# Versatility.
_pair("wcq_bulwark_of_the_waking", "Bulwark of the Waking", 6630, ILEVEL_WAKING, BLUE, "Strength (Solo)",
      "Block/Versatility")
# The healer's cloth chest (the look is Greenweave Robe). Spirit, Haste / Mastery.
_pair("wcq_dreamtenders_vestments", "Dreamtender's Vestments", 9773, ILEVEL_WAKING, BLUE, "Spirit (Solo)",
      "Haste/Mastery")
# The ring: Crit / Haste, no primary (ruling 18) and no tank stat (the look is Viridian Band).
item("wcq_band_of_the_waking_dream", name="Band of the Waking Dream", like=6589, ilvl=ILEVEL_WAKING, quality=BLUE,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None, secondary="Crit/Haste",
     primary_share=NO_PRIMARY, unique_equip=False)

# ---------------------------------------------------------------------------------------------------------------------
# 90120 The Chasm's Brood: two greens.

# The tank's plate legs (the look is Saltstone Legplates; no stock plate legs exist below item level 40). Parry alone.
_green("wcq_mossback_legguards", "Mossback Legguards", 14900, ILEVEL_BROOD, "Strength (Solo)", "Parry (Solo)")
# The healer's cloth hands (the look is Greenweave Gloves). Haste alone.
_green("wcq_shambler_moss_wraps", "Shambler-moss Wraps", 9771, ILEVEL_BROOD, "Spirit (Solo)", "Haste (Solo)")
