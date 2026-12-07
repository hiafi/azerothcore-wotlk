"""
The Stormwind Stockade quest reward items (.agents/plans/stormwind-stockade-build/stormwind-stockade-build.HANDOFF.md
4.Q and section 7 #32 A; the dungeon doc's Dungeon quests section, rewards approved by ruling 44 and the cloaks by
ruling 47; ruling 24 of docs/plans/quest-reward-itemization/): eleven new items on the one-tier `quest_reward` ladder
(ladders.py), the same item stat system and rules as the stock quest rewards of quest_rewards.py (rulings 2, 6, 10, 11,
18, 19, 24) and the earlier dungeon quest rewards (uldaman_dungeon_quests.py, gnomeregan_dungeon_quests.py).

- item level = quest level + 5: 31 for 387 and 388 (quest level 26), 34 for 391 (quest level 29);
- no required level (ruling 10: the quest already gates by level);
- a green carries one secondary stat and an 80% primary share, a blue two secondaries and a 60% share (ruling 19), a
  ring has no primary (ruling 18);
- ruling 24: a ring, neck, trinket or Intellect item takes no Dodge pair. Only the Strength cloak (Dodge / Versatility,
  shape 87, which requires a Strength or Agility primary) and the Strength Parry wristguards carry a tank stat; the
  ring, both Intellect pieces and the Spirit pieces carry none;
- every healer piece is cloth (the Spirit gloves and the Spirit cloak);
- no weapon: the dungeon's weapons are the boss lists' and the stock greens of 386, 377 and 378.

**391 The Stockade Riots** (open world, quest level 29, XP difficulty 9; the stock reward is 25 silver, which stays):
the choice of four blue cloaks, one per role, every one a different primary: **Warden's Warcloak** (Strength, Crit,
Mastery), **Warden's Nightcloak** (Agility, Crit, Haste), **Warden's Spellcloak** (Intellect, Haste, Mastery) and
**Warden's Mercy** (Spirit, Crit, Versatility). The spec calls them item level 34 blues "on top of its 25 silver".

**387 Quell The Uprising** (quest level 26; the stock reward is 60 silver, which stays): the dungeon's blue choice that
covers every role (the Uldaman Hidden Chamber precedent), item level 31: **Riot Warden's Cloak** (Strength, Dodge,
Versatility; tank), **Thelwater's Mending Gloves** (cloth, Spirit, Haste, Crit; healer), **Turnkey's Cuffs** (cloth,
Intellect, Crit, Mastery; caster) and **Quelled Rioter's Band** (ring, Crit, Haste; any damage dealer).

**388 The Color of Blood** (quest level 26; the stock reward is 60 silver, which stays): a green choice of three, item
level 31: **Red Wool Sash** (cloth, Intellect, Haste; caster), **Bandana-wrapped Grips** (leather, Agility, Mastery) and
**Raskol's Wristguards** (mail, Strength, Parry; tank). The wristguards are mail with a Strength primary as the doc
writes them, the one place this dungeon's own rule "Strength on mail is a dead primary" (Jimmied Handcuffs, the gear
stage's alter) bites: a level 26 to 31 warrior or paladin wears mail until 40, so the piece is a leveling tank's. A
designer question carries the alternative (plate).

The 386, 377 and 378 greens (Lucine Longsword 3400, Hardened Root Staff 1317, Ambassador's Boots 2033, Darkshire Mail
Leggings 2906, Belt of Vindication 3562, Headbasher 1264) and the Seal of Wrynn 2933 are stock items: their new stats
and the Seal's epic are lines of quest_rewards.lock (this WP's six hand edits and one raise), not declarations here.

Each item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type, sheath; the looks are placeholders until the designer says otherwise). Bind on Pickup: a quest reward
is earned once, by its own character. Keys are `stkq_<name>`; the SQL sets the minted ids literally
(rev_dungeon_quests_stormwind_stockade.sql) and guards each reward UPDATE on the expected item name, and
lib/test_stormwind_stockade_dungeon_quests.py pins the ids and the names against item_ids.lock and the declarations
once the write run has minted them (the deploy gate: run it between the write run and db-import with
STKQ_REQUIRE_MINTED=1).
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE = 2, 3
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)

ILEVEL_RIOTS = 34    # 391, quest level 29 + 5
ILEVEL_DUNGEON = 31  # 387 and 388, quest level 26 + 5


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


def _blue(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=BLUE, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 391 The Stockade Riots: four blue cloaks, one per role (cloth cloaks; the looks are Sentry, Night, Silver-thread and
# Regent's Cloak).

# Strength. Crit / Mastery.
_blue("stkq_wardens_warcloak", "Warden's Warcloak", 2059, ILEVEL_RIOTS, "Strength (Solo)", "Crit/Mastery")
# Agility. Crit / Haste.
_blue("stkq_wardens_nightcloak", "Warden's Nightcloak", 4447, ILEVEL_RIOTS, "Agility (Solo)", "Crit/Haste")
# Intellect. Haste / Mastery (ruling 24: no tank stat on an Intellect item).
_blue("stkq_wardens_spellcloak", "Warden's Spellcloak", 4713, ILEVEL_RIOTS, "Intellect (Solo)", "Haste/Mastery")
# Spirit (the healer's). Crit / Versatility.
_blue("stkq_wardens_mercy", "Warden's Mercy", 5969, ILEVEL_RIOTS, "Spirit (Solo)", "Crit/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# 387 Quell The Uprising: the dungeon's blue choice, four roles.

# Strength tank cloak (the look is Emblazoned Cloak). Dodge / Versatility: shape 87 requires a Strength or Agility
# primary.
_blue("stkq_riot_wardens_cloak", "Riot Warden's Cloak", 4715, ILEVEL_DUNGEON, "Strength (Solo)", "Dodge/Versatility")
# Spirit cloth gloves, the healer's (the look is Silver-thread Gloves). Crit / Haste.
_blue("stkq_thelwaters_mending_gloves", "Thelwater's Mending Gloves", 6393, ILEVEL_DUNGEON, "Spirit (Solo)",
      "Crit/Haste")
# Intellect cloth cuffs, the caster's (the look is Sanguine Cuffs). Crit / Mastery.
_blue("stkq_turnkeys_cuffs", "Turnkey's Cuffs", 14375, ILEVEL_DUNGEON, "Intellect (Solo)", "Crit/Mastery")
# The ring: Crit / Haste, no primary (ruling 18) and no tank stat (the look is Azora's Will).
item("stkq_quelled_rioters_band", name="Quelled Rioter's Band", like=4999, ilvl=ILEVEL_DUNGEON, quality=BLUE,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None, secondary="Crit/Haste",
     primary_share=NO_PRIMARY, unique_equip=False)

# ---------------------------------------------------------------------------------------------------------------------
# 388 The Color of Blood: three greens.

# Intellect cloth belt (the look is Sanguine Belt). Haste alone.
_green("stkq_red_wool_sash", "Red Wool Sash", 14373, ILEVEL_DUNGEON, "Intellect (Solo)", "Haste (Solo)")
# Agility leather gloves (the look is Pilferer's Gloves). Mastery alone.
_green("stkq_bandana_wrapped_grips", "Bandana-wrapped Grips", 7358, ILEVEL_DUNGEON, "Agility (Solo)",
       "Mastery (Solo)")
# Strength mail bracers, the tank's (the look is Lambent Scale Bracers). Parry alone.
_green("stkq_raskols_wristguards", "Raskol's Wristguards", 3212, ILEVEL_DUNGEON, "Strength (Solo)", "Parry (Solo)")
