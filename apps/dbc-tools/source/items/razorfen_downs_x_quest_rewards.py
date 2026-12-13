"""
The Razorfen Downs quest reward items (.agents/plans/razorfen-downs-build/razorfen-downs-build.HANDOFF.md 4.Q; the
Dungeon quests walkthrough of docs/dungeons/razorfen-downs-rework.md, rewards approved by ruling 34; ruling 24 of
docs/plans/quest-reward-itemization/): seven new items on the one-tier `quest_reward` ladder (ladders.py), the same item
stat system and rules as the stock quest rewards of quest_rewards.py and the earlier dungeon quest rewards
(blackfathom_deeps_x_quest_rewards.py, razorfen_kraul_x_quest_rewards.py).

- item level = quest level + 5: 42 for Bring the End (3341, quest level 37) and Den of Evil (90124, quest level 37);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue two secondaries and a 60% share (ruling 19), a ring
  has no primary (ruling 18);
- ruling 24: no tank stat on the ring, a Spirit or an Intellect piece; the tank pieces are the shield (Strength,
  Block / Mastery) and the plate legs (Strength, Dodge);
- every healer piece is cloth (Spirit).

**3341 Bring the End (blue, 42)**: the dungeon's blue choice, one per role. The stock Vanquisher's Sword (10823, a line
of quest_rewards.lock, now Strength, Crit / Haste; its item level 44 is kept) beside the new **Bulwark of the
Vanquisher** (shield, Strength, Block / Mastery; tank), **Thawed Chain Leggings** (mail legs, Agility, Haste /
Mastery), **Mantle of the Broken Link** (cloth shoulders, Intellect, Crit / Mastery; caster) and **Wraps of the Quiet
Downs** (cloth hands, Spirit, Haste / Versatility; healer).

**90124 Den of Evil (green, 42)**: **Gravewarden's Legguards** (plate legs, Strength, Dodge; tank), **Barrowbreaker
Gauntlets** (plate hands, Strength, Mastery) and **Band of the Quiet Dead** (ring, Versatility, no primary).

Extinguishing the Idol keeps the stock Dragonclaw Ring (10710, already Crit / Haste by its lock line) and An Unholy
Alliance keeps its three stock greens, restatted by their lock lines (Skullbreaker Intellect / Crit, Nail Spitter
Agility / Haste, Zealot's Robe Spirit / Haste).

The seven take the next seven ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `razorfen_downs_x_quest_rewards.py` to sort after the
gear's files (razorfen_downs_west.py is the last) and before `razorfen_kraul_*.py` (whose ids are minted already): the
gear's ids stay as they are and these seven follow them (76994-77000 at the time of writing: the gear's last is 76993).
The SQL (rev_dungeon_quests_razorfen_downs.sql) sets the minted ids as literals and guards each reward UPDATE on the
expected item name, and lib/test_razorfen_downs_dungeon_quests.py pins the ids against item_ids.lock once the write run
has minted them (the deploy gate: run it between the write run and db-import with RFDQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot (`like=`: class, subclass, display, material, inventory type,
sheath): none is used as a donor or a base by another items file or named in a design doc, and no other stock or
minted item shares a donor's display (SELECT and grep 2026-12-13). The names are the
walkthrough's; the looks are placeholders until the designer says otherwise. Keys are `rfdq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE = 2, 3
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)

ILEVEL_END = 42      # 3341, quest level 37 + 5
ILEVEL_DEN = 42      # 90124, quest level 37 + 5


def _pair(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=BLUE, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 3341 Bring the End: the dungeon's blue choice beside the stock Vanquisher's Sword (quest_rewards.lock).

# The tank's shield (the look is Knight's Crest). Strength, Block / Mastery.
_pair("rfdq_bulwark_of_the_vanquisher", "Bulwark of the Vanquisher", 7465, ILEVEL_END, "Strength (Solo)",
      "Block/Mastery")
# Mail legs (the look is Knight's Legguards). Agility, Haste / Mastery.
_pair("rfdq_thawed_chain_leggings", "Thawed Chain Leggings", 7455, ILEVEL_END, "Agility (Solo)", "Haste/Mastery")
# The caster's cloth shoulders (the look is Darkmist Mantle). Intellect, Crit / Mastery.
_pair("rfdq_mantle_of_the_broken_link", "Mantle of the Broken Link", 14243, ILEVEL_END, "Intellect (Solo)",
      "Crit/Mastery")
# The healer's cloth hands (the look is Aurora Gloves). Spirit, Haste / Versatility.
_pair("rfdq_wraps_of_the_quiet_downs", "Wraps of the Quiet Downs", 4042, ILEVEL_END, "Spirit (Solo)",
      "Haste/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# 90124 Den of Evil: a green choice of three.

# The tank's plate legs (the look is Tyrant's Legplates). Strength, Dodge.
_green("rfdq_gravewardens_legguards", "Gravewarden's Legguards", 14840, ILEVEL_DEN, "Strength (Solo)", "Dodge (Solo)")
# Plate hands (the look is Gothic Plate Gauntlets). Strength, Mastery.
_green("rfdq_barrowbreaker_gauntlets", "Barrowbreaker Gauntlets", 10087, ILEVEL_DEN, "Strength (Solo)",
       "Mastery (Solo)")
# The ring (the look is Quicksilver Ring): Versatility, no primary (ruling 18) and no tank stat (ruling 24).
item("rfdq_band_of_the_quiet_dead", name="Band of the Quiet Dead", like=5008, ilvl=ILEVEL_DEN, quality=GREEN,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None, secondary="Versatility (Solo)",
     primary_share=NO_PRIMARY, unique_equip=False)
