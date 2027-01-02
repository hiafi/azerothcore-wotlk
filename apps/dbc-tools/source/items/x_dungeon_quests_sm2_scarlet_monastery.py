"""
The second set of Scarlet Monastery quest reward items ("Dungeon quests" in docs/dungeons/scarlet-monastery-rework.md,
approved 2027-01-02): 23 new items on the one-tier `quest_reward` ladder, for the seven new quests 90132-90138. The
first set is scarlet_monastery_dungeon_quests.py.

Item level is quest level + 5: 38 in the Graveyard, 43 in the Armory, 45 in the Cathedral. Greens carry one secondary,
blues two (ruling 11); rings and necks have no main stat and no tank stat (rulings 18 and 24); healer pieces are cloth.

The file name keeps the mint order: files load in name order, so this one comes after the x_dungeon_quests_60_* files
and takes 77647-77669. Each item looks like a stock item of the same slot and level range (`like=` copies the look);
no other items file uses these donors (grep of source/items, 2027-01-02). Keys are `smq2_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE = 2, 3
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: two secondaries
NO_PRIMARY = 0       # a ring or a neck: secondary stats only (ruling 18)
GRAVEYARD, ARMORY, CATHEDRAL = 38, 43, 45


def _item(key, name, like, ilvl, quality, primary, secondary):
    share = NO_PRIMARY if primary is None else GREEN_SHARE if quality == GREEN else PAIR_SHARE
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=share, unique_equip=False)


# ---------------------------------------------------------------------------------------------------------------------
# 90132 Unquiet Graves (Graveyard): a choice of three (green, item level 38)
# ---------------------------------------------------------------------------------------------------------------------

# Plate waist; looks like Jade Belt
_item("smq2_sextons_girdle", "Sexton's Girdle", like=14918, ilvl=GRAVEYARD, quality=GREEN,
      primary="Strength (Solo)", secondary="Crit (Solo)")
# Leather waist; looks like Tracker's Belt
_item("smq2_gravediggers_belt", "Gravedigger's Belt", like=9916, ilvl=GRAVEYARD, quality=GREEN,
      primary="Agility (Solo)", secondary="Haste (Solo)")
# Cloth waist, caster; looks like Earthen Silk Belt
_item("smq2_mourners_sash", "Mourner's Sash", like=7061, ilvl=GRAVEYARD, quality=GREEN,
      primary="Intellect (Solo)", secondary="Crit (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90133 The Blood Mage (Graveyard): a choice of three (blue, item level 38)
# ---------------------------------------------------------------------------------------------------------------------

# Damage ring; looks like Topaz Ring
_item("smq2_ring_of_spilled_blood", "Ring of Spilled Blood", like=11975, ilvl=GRAVEYARD, quality=BLUE,
      primary=None, secondary="Crit/Mastery")
# Healer ring; looks like Falcon's Hook
_item("smq2_ring_of_stilled_blood", "Ring of Stilled Blood", like=7552, ilvl=GRAVEYARD, quality=BLUE,
      primary=None, secondary="Haste/Versatility")
# Tank ring; looks like Basalt Ring
_item("smq2_ring_of_the_quiet_crypt", "Ring of the Quiet Crypt", like=11996, ilvl=GRAVEYARD, quality=BLUE,
      primary=None, secondary="Mastery/Versatility")

# ---------------------------------------------------------------------------------------------------------------------
# 90134 Cold Iron (Armory): a choice of three (green, item level 43)
# ---------------------------------------------------------------------------------------------------------------------

# One-hand sword; looks like Furious Falchion
_item("smq2_crells_unissued_blade", "Crell's Unissued Blade", like=15215, ilvl=ARMORY, quality=GREEN,
      primary="Strength (Solo)", secondary="Haste (Solo)")
# Bow; looks like Lunaris Bow
_item("smq2_garrison_recurve", "Garrison Recurve", like=5817, ilvl=ARMORY, quality=GREEN,
      primary="Agility (Solo)", secondary="Crit (Solo)")
# Staff; looks like Spiritchaser Staff
_item("smq2_forge_stokers_staff", "Forge-Stoker's Staff", like=1613, ilvl=ARMORY, quality=GREEN,
      primary="Intellect (Solo)", secondary="Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90135 The Muster Roll (Armory): a choice of three (green, item level 43)
# ---------------------------------------------------------------------------------------------------------------------

# Strength cloak; looks like Lord's Cape
_item("smq2_deserters_cloak", "Deserter's Cloak", like=10079, ilvl=ARMORY, quality=GREEN,
      primary="Strength (Solo)", secondary="Crit (Solo)")
# Agility cloak; looks like Bonelink Cape
_item("smq2_cape_of_the_broken_drill", "Cape of the Broken Drill", like=15611, ilvl=ARMORY, quality=GREEN,
      primary="Agility (Solo)", secondary="Haste (Solo)")
# Intellect cloak; looks like Sorcerer Cloak
_item("smq2_letter_bearers_cloak", "Letter-Bearer's Cloak", like=9877, ilvl=ARMORY, quality=GREEN,
      primary="Intellect (Solo)", secondary="Mastery (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90136 The Champion of the Crusade (Armory): a choice of five (blue, item level 43)
# ---------------------------------------------------------------------------------------------------------------------

# Plate legs, damage; looks like Bloodforged Legplates
_item("smq2_legplates_of_the_last_bout", "Legplates of the Last Bout", like=14953, ilvl=ARMORY, quality=BLUE,
      primary="Strength (Solo)", secondary="Crit/Haste")
# Plate legs, tank; looks like Jade Legplates
_item("smq2_legguards_of_the_held_line", "Legguards of the Held Line", like=14920, ilvl=ARMORY, quality=BLUE,
      primary="Strength (Solo)", secondary="Parry/Mastery")
# Leather legs; looks like Tracker's Leggings
_item("smq2_breeches_of_the_broken_blade", "Breeches of the Broken Blade", like=9922, ilvl=ARMORY, quality=BLUE,
      primary="Agility (Solo)", secondary="Crit/Proc")
# Cloth legs, caster; looks like Shadoweave Pants
_item("smq2_trousers_of_the_empty_hall", "Trousers of the Empty Hall", like=10002, ilvl=ARMORY, quality=BLUE,
      primary="Intellect (Solo)", secondary="Haste/Mastery")
# Cloth legs, healer; looks like Windchaser Woolies
_item("smq2_leggings_of_answered_prayer", "Leggings of Answered Prayer", like=14433, ilvl=ARMORY, quality=BLUE,
      primary="Spirit (Solo)", secondary="Haste/CDH")

# ---------------------------------------------------------------------------------------------------------------------
# 90137 Bitter Harvest (Cathedral): a choice of three (green, item level 45)
# ---------------------------------------------------------------------------------------------------------------------

# Cloth wrist, healer; looks like Regal Cuffs
_item("smq2_seedburners_wraps", "Seedburner's Wraps", like=7475, ilvl=CATHEDRAL, quality=GREEN,
      primary="Spirit (Solo)", secondary="Haste (Solo)")
# Leather wrist; looks like Nocturnal Wristbands
_item("smq2_briarcut_bracers", "Briarcut Bracers", like=15160, ilvl=CATHEDRAL, quality=GREEN,
      primary="Agility (Solo)", secondary="Crit (Solo)")
# Plate wrist, tank; looks like Valorous Wristguards
_item("smq2_thornproof_vambraces", "Thornproof Vambraces", like=8273, ilvl=CATHEDRAL, quality=GREEN,
      primary="Strength (Solo)", secondary="Parry (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 90138 Beyond the Torch (Cathedral): a choice of three (green, item level 45)
# ---------------------------------------------------------------------------------------------------------------------

# Damage neck; looks like Lodestone Necklace
_item("smq2_torchlit_pendant", "Torchlit Pendant", like=12031, ilvl=CATHEDRAL, quality=GREEN,
      primary=None, secondary="Crit (Solo)")
# Healer neck; looks like Ethereal Talisman
_item("smq2_locket_of_the_hidden_room", "Locket of the Hidden Room", like=4430, ilvl=CATHEDRAL, quality=GREEN,
      primary=None, secondary="Haste (Solo)")
# Tank neck; looks like Necklace of Harmony
_item("smq2_silenced_inquisitors_chain", "Silenced Inquisitor's Chain", like=5180, ilvl=CATHEDRAL, quality=GREEN,
      primary=None, secondary="Versatility (Solo)")
