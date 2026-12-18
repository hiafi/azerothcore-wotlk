"""
The Maraudon quest reward items (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md 4.Q; the Dungeon quests
walkthrough of docs/dungeons/maraudon-rework.md, Rewards, approved by decisions 48 and 50; ruling 24 of
docs/plans/quest-reward-itemization/): sixteen new items on the one-tier `quest_reward` ladder (ladders.py), the same
item stat system and rules as the stock quest rewards of quest_rewards.py and the earlier dungeon quest rewards
(razorfen_downs_x_quest_rewards.py, wailing_caverns_x_quest_rewards.py).

- item level = quest level + 5: 52 for Twisted Evils (7028, quest level 47), 55 for The Princess's Court (90125,
  quest level 50: the green cap), 54 for The Scepter of Celebras (7046, quest level 49), 56 for Corruption of Earth
  and Seed (7064, quest level 51) and Seed of Life (7066, quest level 51: the stock blues' 56, which the epics keep);
- no required level (ruling 10: the quest already gates by level), Bind on Pickup;
- a green carries one secondary and an 80% primary share, a blue or an epic two secondaries and a 60% share (ruling
  19), a ring has no primary (ruling 18), and neither has the green tank cloak (the walkthrough: Dodge, extra
  Stamina); the blue tank cloak takes Strength (designer ruling 5 B, 2026-12-18: the stock Dodge/Parry shape 62);
- ruling 24: no tank stat on a ring or an Intellect or Spirit piece; the tank pieces are the two cloaks, the plate
  wrists and waist and the epic shield;
- every healer piece is cloth (Spirit): the slippers and the wraps.

**7028 Twisted Evils (green, 52)**: the stock four (lines of quest_rewards.lock: Acumen Robes turns Spirit /
Versatility, Relentless Chain Intellect / Proc) plus **Carvingbreaker Cloak** (Dodge, a quarter more Stamina; tank).

**90125 The Princess's Court (green, 55)**: **Tombwater Slippers** (cloth feet, Spirit, Haste; healer), **Gearcrusher
Bracers** (plate wrists, Strength, Parry; tank), **Stonecourt Cape** (Agility, Crit) and **Siltstone Loop** (ring,
Haste, no primary; caster and Strength).

**7046 The Scepter of Celebras (blue, 54)**: the Scepter itself stays the reward everyone gets (RewardItem1 17191, its
lock line unchanged); the new choice of five: **Graven Oath Legguards** (plate legs, Strength, Crit / Mastery),
**Uncursed Bulwark Belt** (plate waist, Strength, Dodge / Parry; tank), **Lakewarden's Jerkin** (leather chest,
Agility, Haste / Versatility), **Redeemer's Silk Wraps** (cloth hands, Spirit, Haste / Cooldown Haste; healer) and
**Keeper's Insight Band** (ring, Crit / Haste, no primary; caster).

**7064 Corruption of Earth and Seed (blue, 56)**: four cloaks (decision 50): **Earthwarden's Drape** (Agility, Crit /
Mastery), **Seedkeeper's Shawl** (Intellect, Haste / Cooldown Haste; healer and caster), **Shroud of Riven Stone**
(Strength, Dodge / Parry: the stock shape 62, designer ruling 5 B; tank) and **Cape of the Cleansed Earth** (Strength,
Crit / Haste).

**7066 Seed of Life (epic, 56; the open-world capstone)**: the three stock rares move here and turn epic (lines of
quest_rewards.lock: Thrash Blade at 56; Verdant Keeper's Aim and Resurgence Rod at 59, designer ruling 4 B), beside
**Moonglade Claymore** (two-handed sword, Strength, Crit / Mastery) and **Bulwark of the Sleeping Seed** (shield,
Strength, Parry / Block; tank). Item level 56 sits above the flat part of the epic weapon curve (below 50), so the
epic weapons take the curve's own DPS (no `extra_dps` cap; the stage report compares each with its blue).

The sixteen take the next sixteen ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `maraudon_x_quest_rewards.py` to sort after the gear's
files (maraudon_loot.py is the last) and before `molten_set_bonuses.py` (whose ids are minted already): the gear's ids
stay as they are and these sixteen follow them (77208-77223 at the time of writing: the gear's last is 77207). The SQL
(rev_dungeon_quests_maraudon.sql) sets the minted ids as literals and guards each reward UPDATE on the expected item
name, and lib/test_mara_dungeon_quests.py pins the ids against item_ids.lock once the write run has minted them (the
deploy gate: run it between the write run and db-import with MARAQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type, sheath, delay): none is used as a donor or a base by another items file or named in a design doc, and
every donor's display is its own (the two rings share theirs with one other stock item each: SELECT and grep
2026-12-17). The names are the walkthrough's; the looks are placeholders until the designer says otherwise. Keys are
`maraq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
GREEN, BLUE, EPIC = 2, 3, 4
GREEN_SHARE = 8000   # ruling 19
PAIR_SHARE = 6000    # ruling 19: a blue or an epic with two secondaries
NO_PRIMARY = 0       # a ring or a tank cloak: secondary stats only (ruling 18)
EXTRA_STAMINA = 0.25  # "extra Stamina": a quarter more (the Deadmines Smelting Pants pick, blackrock_spire.py)

ILEVEL_TWISTED = 52  # 7028, quest level 47 + 5
ILEVEL_COURT = 55    # 90125, quest level 50 + 5 (the green cap)
ILEVEL_SCEPTER = 54  # 7046, quest level 49 + 5
ILEVEL_EARTH = 56    # 7064, quest level 51 + 5
ILEVEL_SEED = 56     # 7066, quest level 51: the stock blues' item level, which the epics keep


def _pair(key, name, like, ilvl, quality, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=PAIR_SHARE, unique_equip=False)


def _green(key, name, like, ilvl, primary, secondary):
    item(key, name=name, like=like, ilvl=ilvl, quality=GREEN, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=primary, secondary=secondary, primary_share=GREEN_SHARE, unique_equip=False)


def _no_primary(key, name, like, ilvl, quality, secondary, **more):
    item(key, name=name, like=like, ilvl=ilvl, quality=quality, required_level=REQUIRED_LEVEL, bonding=BOP,
         ladder=QUEST_REWARD, primary=None, secondary=secondary, primary_share=NO_PRIMARY, unique_equip=False, **more)


# ---------------------------------------------------------------------------------------------------------------------
# 7028 Twisted Evils: the fifth green beside the stock four (quest_rewards.lock).

# The tank's cloak (the look is Protector Cape). Dodge with a quarter more Stamina, no primary.
_no_primary("maraq_carvingbreaker_cloak", "Carvingbreaker Cloak", 14791, ILEVEL_TWISTED, GREEN, "Dodge (Solo, Any)",
            extra_stamina=EXTRA_STAMINA)

# ---------------------------------------------------------------------------------------------------------------------
# 90125 The Princess's Court: a green choice of four.

# The healer's cloth feet (the look is Highborne Footpads). Spirit, Haste.
_green("maraq_tombwater_slippers", "Tombwater Slippers", 14447, ILEVEL_COURT, "Spirit (Solo)", "Haste (Solo)")
# The tank's plate wrists (the look is Vanguard Vambraces). Strength, Parry.
_green("maraq_gearcrusher_bracers", "Gearcrusher Bracers", 14861, ILEVEL_COURT, "Strength (Solo)", "Parry (Solo)")
# The Agility cloak (the look is Pridelord Cape). Agility, Crit.
_green("maraq_stonecourt_cape", "Stonecourt Cape", 14673, ILEVEL_COURT, "Agility (Solo)", "Crit (Solo)")
# The ring (the look is Ivory Band): Haste, no primary (ruling 18) and no tank stat (ruling 24).
_no_primary("maraq_siltstone_loop", "Siltstone Loop", 7497, ILEVEL_COURT, GREEN, "Haste (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# 7046 The Scepter of Celebras: the dungeon's blue choice beside the Scepter everyone gets.

# Plate legs (the look is High Chief's Legguards). Strength, Crit / Mastery.
_pair("maraq_graven_oath_legguards", "Graven Oath Legguards", 14962, ILEVEL_SCEPTER, BLUE, "Strength (Solo)",
      "Crit/Mastery")
# The tank's plate waist (the look is Lofty Belt). Strength, Dodge / Parry.
_pair("maraq_uncursed_bulwark_belt", "Uncursed Bulwark Belt", 14927, ILEVEL_SCEPTER, BLUE, "Strength (Solo)",
      "Dodge/Parry")
# Leather chest (the look is Keeper's Armor). Agility, Haste / Versatility.
_pair("maraq_lakewardens_jerkin", "Lakewarden's Jerkin", 14664, ILEVEL_SCEPTER, BLUE, "Agility (Solo)",
      "Haste/Versatility")
# The healer's cloth hands (the look is Ghostweave Gloves). Spirit, Haste / Cooldown Haste.
_pair("maraq_redeemers_silk_wraps", "Redeemer's Silk Wraps", 14142, ILEVEL_SCEPTER, BLUE, "Spirit (Solo)", "Haste/CDH")
# The caster's ring (the look is Magus Ring): Crit / Haste, no primary (ruling 18) and no tank stat.
_no_primary("maraq_keepers_insight_band", "Keeper's Insight Band", 13283, ILEVEL_SCEPTER, BLUE, "Crit/Haste")

# ---------------------------------------------------------------------------------------------------------------------
# 7064 Corruption of Earth and Seed: a blue choice of four cloaks (decision 50).

# The Agility cloak (the look is Merciless Cloak). Agility, Crit / Mastery.
_pair("maraq_earthwardens_drape", "Earthwarden's Drape", 15652, ILEVEL_EARTH, BLUE, "Agility (Solo)", "Crit/Mastery")
# The healer's and caster's cloak (the look is Mystical Cape). Intellect, Haste / Cooldown Haste (no tank stat).
_pair("maraq_seedkeepers_shawl", "Seedkeeper's Shawl", 10174, ILEVEL_EARTH, BLUE, "Intellect (Solo)", "Haste/CDH")
# The tank's cloak (the look is Ebonhold Cloak). Strength, Dodge / Parry (the stock shape 62; designer ruling 5 B).
_pair("maraq_shroud_of_riven_stone", "Shroud of Riven Stone", 8266, ILEVEL_EARTH, BLUE, "Strength (Solo)",
      "Dodge/Parry")
# The Strength cloak (the look is Crusader's Cloak). Strength, Crit / Haste.
_pair("maraq_cape_of_the_cleansed_earth", "Cape of the Cleansed Earth", 10194, ILEVEL_EARTH, BLUE, "Strength (Solo)",
      "Crit/Haste")

# ---------------------------------------------------------------------------------------------------------------------
# 7066 Seed of Life: the two new epics beside the stock three (quest_rewards.lock, blue -> epic).

# The two-handed sword (the look is Ta'Kierthan Songblade, 3.3 s). Strength, Crit / Mastery.
_pair("maraq_moonglade_claymore", "Moonglade Claymore", 16039, ILEVEL_SEED, EPIC, "Strength (Solo)", "Crit/Mastery")
# The tank's shield (the look is Ironbark Shield). Strength, Parry / Block.
_pair("maraq_bulwark_of_the_sleeping_seed", "Bulwark of the Sleeping Seed", 20502, ILEVEL_SEED, EPIC,
      "Strength (Solo)", "Parry/Block")
