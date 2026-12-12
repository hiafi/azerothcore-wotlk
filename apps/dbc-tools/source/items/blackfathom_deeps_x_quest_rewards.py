"""
The Blackfathom Deeps quest reward items (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md 4.Q;
the Dungeon quests walkthrough of docs/dungeons/blackfathom-deeps-rework.md, step 4, rewards approved by ruling 63;
ruling 24 of docs/plans/quest-reward-itemization/): eleven new items on the one-tier `quest_reward` ladder
(ladders.py), the same item stat system and rules as the stock quest rewards of quest_rewards.py and the earlier
dungeon quest rewards (razorfen_kraul_x_quest_rewards.py, wailing_caverns_x_quest_rewards.py).

- item level = quest level + 5: 30 for Twilight Falls (1199, quest level 25), 32 for Amongst the Ruins (6921, quest
  level 27) and The Old God's Pet (90123, quest level 27);
- the capstone epics (1200 / 6561 Blackfathom Villainy, quest level 27): the stock Gravestone Scepter (7001) and Arctic
  Buckler (7002) stand at item level 32 and an epic upgrade keeps its level (shared doc section 14, Build rulings), so
  they stay at 32 (lines of quest_rewards.lock) and the two new epics are built at 32 to match;
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue or an epic two secondaries and a 60% share (ruling 19),
  a ring has no primary (ruling 18);
- ruling 24: no tank stat on the ring, a Spirit or an Intellect piece; the tank pieces are the plate legs (Strength,
  Dodge) and the plate waist (Strength, Parry / Versatility);
- every healer piece is cloth (Spirit).

**1199 Twilight Falls (green, 30)**: the stock Nimbus Boots 6998 (cloth, now Spirit, Mastery) and Heartwood Girdle 7000
(leather, now Agility, Crit) become a choice (lines of quest_rewards.lock); new **Cultbreaker Gauntlets** (plate hands,
Strength, Haste).

**6921 Amongst the Ruins (green, 32)**: the stock quest pays money only. New **Deepdiver's Hood** (leather head,
Agility, Versatility), **Ruinwalker's Legplates** (plate legs, Strength, Dodge; tank), **Fathomstone Loop** (ring,
Haste, no primary).

**90123 The Old God's Pet (blue, 32)**: the dungeon's blue choice, one per role: **Girdle of the Drowned Temple** (plate
waist, Strength, Parry / Versatility; tank), **Tidebreaker** (two-hand mace, Strength, Crit / Haste), **Deepfathom
Harpoon Gun** (gun, Agility, Crit / Mastery), **Orb of the Sunken Moon** (held off-hand, Intellect, Haste / Mastery),
**Vestments of Elune's Tears** (cloth chest, Spirit, Crit / Cooldown Haste; healer).

**1200 / 6561 Blackfathom Villainy (epic, 32)**: beside the stock wand and shield (made epic by quest_rewards.lock),
**Argent Guard's Blade** (one-hand sword, Strength, Crit / Versatility; DPS cut to about 31, user ruling Q9 B) and
**Dawnwatcher's Cloak** (cloak, Agility, Crit / Mastery).

The eleven take the next eleven ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `blackfathom_deeps_x_quest_rewards.py` to sort after the
gear's files (blackfathom_deeps_shallows.py is the last) and before `blackrock_*.py` (whose ids are minted already): the
gear's ids stay as they are and these eleven follow them (76834-76844 at the time of writing: the gear's last is 76833).
The SQL (rev_dungeon_quests_blackfathom_deeps.sql) sets the minted ids as literals and guards each reward UPDATE on the
expected item name, and lib/test_blackfathom_deeps_dungeon_quests.py pins the ids against item_ids.lock once the write
run has minted them (the deploy gate: run it between the write run and db-import with BFDQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot (`like=`: class, subclass, display, material, inventory type,
sheath): none is used as a donor or a base by another items file or named in a design doc (SELECT and grep
2026-12-11). The names are the walkthrough's; the looks are placeholders until the designer says otherwise. Keys are
`bfdq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue or an epic with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)
NO_AMMO = 0          # bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter rework Q3)

ILEVEL_TWILIGHT = 30     # 1199, quest level 25 + 5
ILEVEL_RUINS = 32        # 6921, quest level 27 + 5
ILEVEL_PET = 32          # 90123, quest level 27 + 5
ILEVEL_CAPSTONE = 32     # 1200 / 6561, quest level 27: the stock blues' 32, which their epics keep


def _pair(key, name, like, ilvl, quality, primary, secondary, **extra):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False,
         **extra)


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 1199 Twilight Falls: the Strength green beside the stock Nimbus Boots and Heartwood Girdle.

# Plate hands (the look is Jouster's Gauntlets). Strength, Haste.
_green("bfdq_cultbreaker_gauntlets", "Cultbreaker Gauntlets", 8158, ILEVEL_TWILIGHT, "Strength (Solo)",
       "Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 6921 Amongst the Ruins: a green choice of three (the stock quest has no item).

# Leather head (the look is Tribal Worg Helm). Agility, Versatility.
_green("bfdq_deepdivers_hood", "Deepdiver's Hood", 6204, ILEVEL_RUINS, "Agility (Solo)", "Versatility (Solo)")
# The tank's plate legs (the look is Symbolic Legplates). Strength, Dodge.
_green("bfdq_ruinwalkers_legplates", "Ruinwalker's Legplates", 14829, ILEVEL_RUINS, "Strength (Solo)",
       "Dodge (Solo)")
# The ring (the look is Coral Band): Haste, no primary (ruling 18) and no tank stat.
item("bfdq_fathomstone_loop", name="Fathomstone Loop", like=11994, ilvl=ILEVEL_RUINS, quality=GREEN,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None, secondary="Haste (Solo)",
     primary_share=NO_PRIMARY, unique_equip=False)

# ---------------------------------------------------------------------------------------------------------------------
# 90123 The Old God's Pet: the dungeon's blue choice, one per role.

# The tank's plate waist (the look is Tyrant's Belt). Strength, Parry / Versatility (the catalog's only Parry and
# Versatility pair is the hand-edit shape "Parry/Versatility (Any)"; a Strength item can carry Parry either way).
_pair("bfdq_girdle_of_the_drowned_temple", "Girdle of the Drowned Temple", 14838, ILEVEL_PET, BLUE,
      "Strength (Solo)", "Parry/Versatility (Any)")
# Two-hand mace (the look is Ballast Maul). Strength, Crit / Haste.
_pair("bfdq_tidebreaker", "Tidebreaker", 1990, ILEVEL_PET, BLUE, "Strength (Solo)", "Crit/Haste")
# Gun, no ammo (the look is Chesterfall Musket). Agility, Crit / Mastery.
_pair("bfdq_deepfathom_harpoon_gun", "Deepfathom Harpoon Gun", 7729, ILEVEL_PET, BLUE, "Agility (Solo)",
      "Crit/Mastery", ammo_type=NO_AMMO)
# Held off-hand (the look is Nightsky Orb). Intellect, Haste / Mastery.
_pair("bfdq_orb_of_the_sunken_moon", "Orb of the Sunken Moon", 15929, ILEVEL_PET, BLUE, "Intellect (Solo)",
      "Haste/Mastery")
# The healer's cloth chest (the look is Nightsky Robe). Spirit, Crit / Cooldown Haste.
_pair("bfdq_vestments_of_elunes_tears", "Vestments of Elune's Tears", 4038, ILEVEL_PET, BLUE, "Spirit (Solo)",
      "Crit/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# 1200 / 6561 Blackfathom Villainy: the two new epics beside the stock wand and shield (quest_rewards.lock).

# One-hand sword (the look is Nobles Brand). Strength, Crit / Versatility. The epic one-hand DPS curve is flat below
# item level 51 (40.89 at item level 32 against 20.59 for a blue one-hand, +99%), so the blade takes a per-item DPS cut
# (user ruling Q9 B, 2026-12-11; the Wingblade and Dancing Flame precedents of quest_rewards.py): -0.25 gives 30.67 DPS,
# +49% over a same-level blue. The budget pays the cut DPS back as stats, as for any weapon below its curve.
ARGENT_GUARDS_BLADE_EXTRA_DPS = -0.25
_pair("bfdq_argent_guards_blade", "Argent Guard's Blade", 15214, ILEVEL_CAPSTONE, EPIC, "Strength (Solo)",
      "Crit/Versatility", extra_dps=ARGENT_GUARDS_BLADE_EXTRA_DPS)
# Cloak (the look is Sylvan Cloak). Agility, Crit / Mastery.
_pair("bfdq_dawnwatchers_cloak", "Dawnwatcher's Cloak", 4793, ILEVEL_CAPSTONE, EPIC, "Agility (Solo)",
      "Crit/Mastery")
