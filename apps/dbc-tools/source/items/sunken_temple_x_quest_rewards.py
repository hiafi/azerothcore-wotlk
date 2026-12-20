"""
The Sunken Temple quest reward items (.agents/plans/sunken-temple-build/sunken-temple-build.HANDOFF.md 4.Q; the
Dungeon quests walkthrough of docs/dungeons/sunken-temple-rework.md, decisions 67, 69 A, 70 and 71; ruling 24 of
docs/plans/quest-reward-itemization/): seven new items on the one-tier `quest_reward` ladder (ladders.py), the same
item stat system and rules as the stock quest rewards of quest_rewards.py and the earlier dungeon quest rewards
(maraudon_x_quest_rewards.py, razorfen_downs_x_quest_rewards.py).

- item level = quest level + 5: 58 for Jammal'an the Prophet (1446, quest level 53: the level of its two stock blues),
  55 for Into The Temple of Atal'Hakkar (1475, quest level 50: the green cap) and 55 for The Dreamers' Watch (90126,
  quest level 50; decision 71: blues at item level 55);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue two secondaries and a 60% share (ruling 19), a ring
  or a neck has no primary (ruling 18);
- ruling 24: a ring, a neck or an Intellect piece takes no tank stat (Versatility plus one other secondary; a green
  ring: Versatility alone);
- every healer piece is cloth: the wraps (and the caster's gloves).

**1446 Jammal'an the Prophet (blue, 58)**: the stock Rainstrider Leggings and Helm of Exile (quest_rewards.lock) plus
**Exile's Carved Charm** (neck, Crit / Versatility; physical damage).

**1475 Into The Temple of Atal'Hakkar (green, 55)**: a choice in place of the stock second Guardian Talisman:
**Tabletkeeper's Gloves** (cloth hands, Intellect, Haste; caster) or **Stonecircle Loop** (ring, Versatility).

**90126 The Dreamers' Watch (blue, 55; decision 71, one per role)**: **Watcher's Scale Band** (ring, Versatility /
Mastery; tank), **Dreamwarden's Wraps** (cloth wrists, Intellect, Haste / Cooldown Haste; healer), **Talon of the Green
Flight** (neck, Crit / Haste; physical damage) and **Drape of the Emerald Watch** (cloak, Intellect, Crit / Mastery;
caster).

The seven take the next seven ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `sunken_temple_x_quest_rewards.py` to sort after the
gear's files (sunken_temple_loot.py is the last) and before `uldaman_dungeon_quests.py` (whose ids are minted
already): the gear's ids stay as they are and these seven follow them (77468-77474 at the time of writing: the gear's
last is 77467; 78000 and up is the crafting rework's). The SQL (rev_dungeon_quests_sunken_temple.sql) sets the minted
ids as literals and guards each reward UPDATE on the expected item name, and lib/test_sunk_dungeon_quests.py pins the
ids against item_ids.lock once the write run has minted them (the deploy gate: run it between the write run and
db-import with SUNKQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type): none is used as a donor or a base by another items file or named in a design doc (grep of
source/items and docs/, 2026-12-19). The names are the walkthrough's; the looks are placeholders until the designer
says otherwise. Keys are `sunkq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE = 2, 3
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue with two secondaries
NO_PRIMARY = 0       # a ring or a neck: secondary stats only (ruling 18)

ILEVEL_JAMMALAN = 58  # 1446, quest level 53 + 5 (its stock blues' item level)
ILEVEL_TABLETS = 55   # 1475, quest level 50 + 5 (the green cap)
ILEVEL_WATCH = 55     # 90126, quest level 50 + 5 (decision 71)


def _item(key, name, like, ilvl, quality, primary, secondary):
    share = GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


def _no_primary(key, name, like, ilvl, quality, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=None, secondary=secondary, primary_share=NO_PRIMARY, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 1446 Jammal'an the Prophet: the third blue beside the stock two (quest_rewards.lock).

# The physical damage neck (the look is Felstone Good Luck Charm): Crit / Versatility, no primary (ruling 24).
_no_primary("sunkq_exiles_carved_charm", "Exile's Carved Charm", 13473, ILEVEL_JAMMALAN, BLUE, "Crit/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# 1475 Into The Temple of Atal'Hakkar: a green choice of two.

# The caster's cloth hands (the look is Wingcrest Gloves). Intellect, Haste.
_item("sunkq_tabletkeepers_gloves", "Tabletkeeper's Gloves", 9665, ILEVEL_TABLETS, GREEN, "Intellect (Solo)",
      "Haste (Solo)")
# The ring (the look is Ring of Living Stone): Versatility alone (ruling 24, a green).
_no_primary("sunkq_stonecircle_loop", "Stonecircle Loop", 18400, ILEVEL_TABLETS, GREEN, "Versatility (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90126 The Dreamers' Watch: the dungeon's blue choice of four (decision 71).

# The tank's ring (the look is Ring of Fortitude): Versatility / Mastery, no tank stat on a ring (ruling 24).
_no_primary("sunkq_watchers_scale_band", "Watcher's Scale Band", 10739, ILEVEL_WATCH, BLUE, "Mastery/Versatility")
# The healer's cloth wrists (the look is Celestial Bindings). Intellect, Haste / Cooldown Haste.
_item("sunkq_dreamwardens_wraps", "Dreamwarden's Wraps", 14311, ILEVEL_WATCH, BLUE, "Intellect (Solo)", "Haste/CDH")
# The physical damage neck (the look is Woven Ivy Necklace): Crit / Haste, no primary.
_no_primary("sunkq_talon_of_the_green_flight", "Talon of the Green Flight", 19159, ILEVEL_WATCH, BLUE, "Crit/Haste")
# The caster's cloak (the look is Deep Woodlands Cloak). Intellect, Crit / Mastery.
_item("sunkq_drape_of_the_emerald_watch", "Drape of the Emerald Watch", 19121, ILEVEL_WATCH, BLUE, "Intellect (Solo)",
      "Crit/Mastery")
