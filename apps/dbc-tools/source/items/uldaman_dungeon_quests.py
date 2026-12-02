"""
The Uldaman dungeon quest rewards (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md 4.Q and section 7 #31 A, ruled
"as recommended" 2026-11-26; the DQ PLAN section 6; ruling 24 of docs/plans/quest-reward-itemization/): seven new
items on the one-tier `quest_reward` ladder (ladders.py), the same item stat system and rules as the stock quest
rewards of quest_rewards.py (rulings 2, 6, 10, 11, 18, 19, 24) and the earlier dungeon quest rewards
(gnomeregan_dungeon_quests.py, zul_farrak_dungeon_quests.py, ragefire_chasm_dungeon_quests.py). Eight items: seven
from section 7 #31 A and the fifth blue of The Hidden Chamber (user ruling 2026-11-27, decision 9 A):

- item level = quest level + 5, under the green cap 55 and the blue cap 60: 45 for 2240 (level 40), 47 for 17 (level
  42), 48 for 1360 (level 43), 52 for the Platinum Discs (level 47);
- no required level (ruling 10: the quest already gates by level);
- a green carries one secondary stat and an 80% primary share, a blue and an epic with a pair two secondaries and a 60%
  share (ruling 19), a ring has no primary (ruling 18);
- ruling 24: a ring, neck, trinket or Intellect item takes no Dodge pair. The Intellect boots have Mastery alone, the
  Intellect cloak Haste / Mastery and the ring Haste / Mastery / Versatility. Tank stats sit only on the Strength
  plate tank pieces, and plate takes Parry (ruling 12);
- every healer piece is cloth (or the Spirit off-hand; none of the new items is a healer's);
- no weapon: the stock weapon of The Hidden Chamber (the Dwarven Charge) is raised in the lock instead.

The dungeon's 52 items (uldaman.py, uldaman_hard_mode.py) put one piece in most slots per role; the slots they cover
least, per role, are the choices below (the coverage table is in the stage report):

**2240 The Hidden Chamber** (level 40, blue, item level 45; stock reward a green choice of the Dwarven Charge and the
Explorers' League Lodestar): the two stock items are raised to blue in quest_rewards.lock (9626 Strength, Crit /
Mastery; 9627 Spirit, Haste / Versatility; item level 45 kept), and three new blues join them, the roles those two
leave out: **plate Strength tank shoulders** (Parry / Mastery; the dungeon's plate tank pieces are legs, hands and
wrists, shoulders are bare), **leather Agility chest** (Crit / Proc Chance; the dungeon's chest slot has only the tank
vest for Agility) and, the fifth choice, an **Intellect cloth cloak** (Haste / Mastery; no quest reward and no
dungeon piece is an Intellect cloak: the dungeon's one cloak is Agility, so a caster has no back piece; the slot
differs from the other four choices; the name and the look, a stock cloth cloak, are placeholders).

**1360 Reclaimed Treasures** (level 43, green, item level 48; stock reward 60 silver): a choice of two: a **plate
Strength tank belt** (Parry; the dungeon's only plate belt is the Intellect girdle) and **Intellect cloth boots**
(Mastery; the dungeon's Intellect boots slot is empty, the stock Everlast Boots are Spirit).

**17 Uldaman Reagent Run** (level 42, green, item level 47; stock reward 55 silver and five Restorative Potions, which
stay): a choice of two: **plate Strength legs** (Crit; the dungeon's legs are a healer, an Agility and a tank piece, no
Strength damage piece) and **leather Agility helm** (Haste; its two helms are plate Strength and mail Intellect).

**2279 / 2280 The Platinum Discs** (open world, level 47, XP difficulty 9; the stock reward is nothing): one new epic
ring at item level 52, no primary and three secondaries (Haste / Mastery / Versatility), for both quests: a player
does one of them, and an epic ring is every role's slot. Its two quests share the item entry.

Each item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type, sheath). Bind on Pickup: a quest reward is earned once, by its own character. Keys are `ulq_<name>`; the
SQL sets the minted ids literally (rev_quests_uldaman.sql) and guards each reward UPDATE on the expected item name, and
lib/test_uldaman_dungeon_quests.py pins the ids and the names against item_ids.lock and the declarations once the write
run has minted them (the deploy gate between the write run and db-import). The names and the looks are placeholders
until the designer says otherwise.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue with two secondaries
NO_PRIMARY = 0       # a ring: secondary stats only (ruling 18)

ILEVEL_CHAMBER = 45   # 2240, quest level 40 + 5
ILEVEL_REAGENT = 47   # 17, quest level 42 + 5
ILEVEL_TREASURES = 48  # 1360, quest level 43 + 5
ILEVEL_DISCS = 52     # 2279 / 2280, quest level 47 + 5


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


def _blue(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=BLUE, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 2240 The Hidden Chamber: two new blues beside the raised Dwarven Charge (9626) and Lodestar (9627).

# Strength plate tank shoulders (the look is Embossed Plate Pauldrons). Parry / Mastery (ruling 12: plate takes Parry).
_blue("ulq_khazmul_wardens_pauldrons", "Khaz'mul Warden's Pauldrons", 9971, ILEVEL_CHAMBER, "Strength (Solo)",
      "Parry/Mastery")
# Agility leather chest (the look is Ranger Tunic). Crit / Proc Chance.
_blue("ulq_chamberwalkers_jerkin", "Chamberwalker's Jerkin", 7477, ILEVEL_CHAMBER, "Agility (Solo)", "Crit/Proc")

# ---------------------------------------------------------------------------------------------------------------------
# 1360 Reclaimed Treasures: a tank belt and an Intellect cloth pair of boots.

# Strength plate tank belt (the look is Valorous Girdle). Parry alone.
_green("ulq_treasure_guards_girdle", "Treasure-guard's Girdle", 8277, ILEVEL_TREASURES, "Strength (Solo)",
       "Parry (Solo)")
# Intellect cloth boots (the look is Lunar Slippers). Mastery alone (ruling 24: no tank stat on an Intellect item).
_green("ulq_cartographers_slippers", "Tomb Cartographer's Slippers", 14250, ILEVEL_TREASURES, "Intellect (Solo)",
       "Mastery (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 17 Uldaman Reagent Run: a Strength piece and an Agility piece.

# Strength plate legs (the look is Gothic Plate Leggings). Crit alone.
_green("ulq_reagent_runners_legplates", "Reagent Runner's Legplates", 10091, ILEVEL_REAGENT, "Strength (Solo)",
       "Crit (Solo)")
# Agility leather helm (the look is Tracker's Headband). Haste alone.
_green("ulq_sporewalkers_cap", "Sporewalker's Cap", 9921, ILEVEL_REAGENT, "Agility (Solo)", "Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 2279 / 2280 The Platinum Discs: one epic ring for both.

# The look is Dragonclaw Ring. Haste / Mastery / Versatility, no primary (a ring: secondaries only, ruling 18).
item("ulq_platinum_disc_signet", name="Platinum Disc Signet", like=10710, ilvl=ILEVEL_DISCS, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary=None,
     secondary="Haste/Mastery/Versatility", primary_share=NO_PRIMARY, unique_equip=False)

# ---------------------------------------------------------------------------------------------------------------------
# 2240 The Hidden Chamber, the fifth blue (user ruling 2026-11-27, decision 9 A), declared last so the seven ids above
# keep their order: an Intellect cloth cloak for the caster the other four choices leave out. The look is Abjurer's
# Cloak. Haste / Mastery (ruling 24: no tank stat on an Intellect item).
_blue("ulq_chamberscribes_drape", "Chamberscribe's Drape", 9938, ILEVEL_CHAMBER, "Intellect (Solo)", "Haste/Mastery")
