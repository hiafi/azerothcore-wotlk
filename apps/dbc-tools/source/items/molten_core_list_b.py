"""
The Molten Core list B items (gear stage MC-LIST-B, after zul_gurub.py and molten_core_list_a.py): the 32 approved list
items of Shazzrah, Baron Geddon, Sulfuron Harbinger and Golemagg (docs/dungeons/molten-core-rework.md ## Loot
"Approved list", ruling 108; copied in docs/dungeons/raid-loot-t1.md "### Molten Core"; the gear HANDOFF section 18),
plus Thunderstrike, the 33rd declaration. 15 of the 32 are stock items (alters) and 17 are new. List A (Lucifron,
Magmadar, Gehennas, Garr) and list C (Majordomo Executus and Ragnaros) are the other two files. Out of scope here: every
loot table, the T1 tokens (Shazzrah, Golemagg), the brand chest and boss code (the raid build's), the 15 hard mode items
(molten_core_hard_mode.py), the effect spells (molten_core_effects.py), the tokens, the ember and Duke Hydraxis's stock
(molten_core_list_c.py and the tokens file).

Rulings applied (user 2026-12-22, HANDOFF section 11, G1 to G27; Q15 to Q19 "all as recommended"):
  G1  Epic on both tiers: every declaration passes `ilvl=66` and `quality=EPIC` (a stock row below 66 rises, one above
      falls); Heroic is the ladder's 76 Epic copy with the stock 0x8 flag (`RAID_T1`, G15)
  G6  the four-item pair: Shadowstrike 17074 and Thunderstrike 17223 are both `base=` items on `RAID_T1`, so each tier
      of Shadowstrike has its own Use naming the same tier of Thunderstrike and the other way round (the copies follow
      the tier, WP-0 lib change 1); Thunderstrike is not on the list, has no loot source and is declared right after
      Shadowstrike (HANDOFF 13: its Heroic mint is the 50th of this file)
  G7  every damage payout is flat per item level on base potency; heals on spell power potency; tank absorbs on base
      potency (the spells are FX's, molten_core_effects.py)
  G8  Shard of the Flame leaves set 241 on both tiers (`itemset=0`); set 241 keeps only Shard of the Scale 17064, a dead
      bonus (no ItemSet.dbc row is edited)
  G10 a Normal weapon tier more than 10% under its stock DPS is lifted toward stock with `tier_extra_dps`, never above
      the item's own Heroic DPS
  G11 Talisman of Ephemeral Power's Use is Intellect for 15 sec, 90 sec cooldown
  G17 sockets on both tiers, the picks below
  G19 no stock effect spell stays on any tier: each kept effect is a new spell in the stock look, `scale="budget"` at
      Heroic with the Normal copy from the pool
  G23 every effect item shares one limit category across its tiers (automatic, lib/item_limits.py)
  G26 the Uses keep their cooldowns on every tier, off the GCD
  G27 positive Uses carry an APPLY_AURA effect (the two transforms are not buffs)

Required level: a `base=` item's first tier keeps the stock required level unless it is passed (HANDOFF 12.1), so the
four stock rows below 60 (Shadowstrike and Thunderstrike 58, Helm of the Lifegiver 57, Salamander Scale Pants 59) pass
`required_level=60`, and so does every new item (the default, item level - 5 = 61, is above the cap).

Every item carries Stamina, so only the primary and the secondaries are listed. Stats are never passed, only shapes
(`item_shape.name` strings, all live: no new shape is needed in this file). Hit, Defense, Expertise, Spell Power, MP5
and the stock Strength on an Agility piece are gone; the stock Equip stat spells (21365, 21361, 15813) are absorbed by
the budget (`absorbed_spell_slots`); the stock resistances on three rows are cleared with `*_res=0` columns (the budget
never writes a resistance). Jewelry (Seal of the Archmagus and the Pendant) carries secondaries only (`primary=None`,
`primary_share=0`); so does Shard of the Flame (the doc names no primary).

**Alters** (each stock entry is the Normal tier; none changes class, subclass or slot; live item_template read
2026-12-22, ilvl / required):
  Shazzrah
  - Aged Core Leather Gloves 18823 (Leather hands 69 / 60, Strength 15, Expertise 12, Crit 14, Stamina 16, 8 Fire and 5
    Shadow resistance): now Agility, Versatility, Cooldown Haste; Strength and Expertise go; both resistances cleared
  - Salamander Scale Pants 18875 (Leather legs 64 / 59, Intellect 19, Spell Power 37, Stamina 19, 10 Fire resistance,
    Equip 21365): now Intellect, Versatility, Proc Chance; required level 59 to 60; the resistance is cleared
  - Helm of the Lifegiver 18870 (Mail head 62 / 57, Intellect 26, Spirit 8, Spell Power 19, Stamina 17): now Intellect,
    Mastery, Cooldown Haste; required level 57 to 60
  - Fire Runed Grimoire 19142 (Held in off-hand 70 / 60, Intellect 20, Spell Power 11, Stamina 12): now Intellect,
    Mastery, Proc Chance
  Baron Geddon
  - Mana Igniting Cord 19136 (Cloth waist 71 / 60, Intellect 13, Spell Power 20, Crit 11, Stamina 17): now Intellect,
    Cooldown Haste, Proc Chance
  - Flameguard Gauntlets 19143 (Plate hands 69 / 60, Crit 41, Stamina 16, Equip 15813): now Strength, Crit, Proc Chance
  - Seal of the Archmagus 17110 (Ring 70 / 60, Intellect 15, Spirit 15, Stamina 12, 6 resistance to five schools, Equip
    21361, flag 0x80000): now Crit, Mastery, Cooldown Haste (no primary); the five resistances are cleared; keeps the
    stock unique-equipped flag on every tier (no effect, no limit category)
  - Shard of the Flame 17082 (Trinket 74 / 60, no stats, Equip Vitality 23210, set 241, flag 0x80000): now Versatility,
    Mastery (no primary); Equip: Versatility for 15 sec when struck or healed (FX 9) replaces 23210; `itemset=0` (G8);
    the stock flag 0x80000 is cleared, the limit category replaces it
  - Talisman of Ephemeral Power 18820 (Trinket 66 / 60, Use 23271 for 15 sec at 90 sec, category 1141 / 15 sec, flag
    0x80040): now Intellect, Crit (Solo); Use: Intellect for 15 sec, 90 sec cooldown (FX 10, G11); the stock Use and its
    category 1141 are dropped (FX reports whether any other item shares the category); flag 0x80000 cleared, 0x40 kept
  Sulfuron Harbinger
  - Wristguards of Stability 19146 (Leather wrist 65 / 60, Strength 29, Stamina 11): now Agility, Crit, Versatility;
    Strength goes
  - Shadowstrike 17074 (Polearm, two-hand 63 / 58, 3.1 s, 59.4 DPS, no stats, Chance on hit Drain Life 21170 at 2 procs
    a minute, Use 21180 "Summon Thunderstrike" in category 1150 for 60 sec): now Agility, Cooldown Haste (Solo); both
    stock slots go; Equip: Drain Life rebuilt on potency (FX 11) and a Use that turns it into the same tier's
    Thunderstrike (category 1150, 60 sec, as stock); required level 58 to 60
  - Thunderstrike 17223 (stock twin of Shadowstrike, 63 / 58, Chain Lightning 21179, Use 21181 back to Shadowstrike):
    the same shape; Equip: Chain Lightning rebuilt on potency (FX 12) and the Use back to the same tier's Shadowstrike;
    required level 58 to 60. Not on the list, no loot (G6); the 87th row of the stage
  Golemagg
  - Azuresong Mageblade 17103 (Sword, main-hand 71 / 60, 2.4 s, 52.5 DPS, Intellect 12, Crit 14, Spell Power 40,
    Stamina 12): now Intellect, Crit, Cooldown Haste
  - Obsidian Edged Blade 18822 (Sword, two-hand 68 / 60, 3.4 s, 64.7 DPS, Strength 20, Expertise 9, Stamina 21): now
    Strength, Mastery, Cooldown Haste; Expertise goes
  - Staff of Dominance 18842 (Staff, two-hand 70 / 60, 2.9 s, 51.9 DPS, Intellect 20, Spirit 8, Crit 8, Spell Power 22,
    Stamina 22): now Intellect, Versatility, Proc Chance
  - Blastershot Launcher 17072 (Gun 70 / 60, 2.6 s, 49.2 DPS, Crit 16, Stamina 12): now Agility, Mastery, Proc Chance;
    no ammo

The two stock rows that carry the unique-equipped flag 0x80000 and an effect (Shard of the Flame, Talisman) lose it and
take the shared limit category instead; the one that carries it and no effect (Seal of the Archmagus) keeps it on every
tier, as the earlier stages' rings do. None of the 15 alters carries a random property, a suffix or a class or race
restriction (pinned before the write run).

**Effects** (six items, `spells=` naming a spell of molten_core_effects.py, declared at the Heroic tier (76 Epic) with
`scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit category across
its tiers): Shazzrah's Gate Shard (Equip proc), Shard of the Flame (Equip proc), Talisman of Ephemeral Power (Use),
Shadowstrike (Equip proc and the transform Use), Thunderstrike (Equip proc and the transform Use) and Link of the
Burning Chain (Use). The six limit categories are 1255 to 1260 in declaration order of Section 13 (written by the write
run, never here).

**Weapon cells.** No weapon declares a `budget_mult=`: the weapons keep the live role cells (the bucket-step check
passes each on its cell), and the effect weapons pay 0.7 of it. Normal lifts (G10 / Q10 A, `tier_extra_dps`) are
declared only where a Normal tier reads more than 10% under its stock DPS, never above the item's own Heroic DPS; the
report and the lib test pin every weapon's built DPS per tier.

**Sockets** (G17): one per boss on an add that is a standalone armor piece; red on damage and healing gear; the bonus is
a stock +4 rating by the first secondary (Mastery and Cooldown Haste take Haste, Versatility and Proc take Crit):

    Shazzrah        Belt of the Blink Step (new)             red   +4 Haste   (Mastery first)
    Baron Geddon    Girdle of the Second Detonation (new)    red   +4 Haste   (Haste first)
    Sulfuron        Pauldrons of the Flame Standard (new)    red   +4 Haste   (Mastery first)
    Golemagg        Corehound Leash Girdle (new)             red   +4 Crit    (Crit first)

No weapon, trinket, relic, neck, ring, off-hand or alter carries a socket (the alters keep their stock shape).

**The 17 new items** copy a stock look (`like=`, look only: class, subclass, display, material, sheath, inventory type,
delay) and are Bind on Pickup Epic at 66 with required level 60. The donors are GEAR-FACTS 5's picks rechecked at launch
(HANDOFF 14.8) with two changes: Link of the Burning Chain takes Mark of Tyranny 13966 (a stock rare trinket) because
the proposed The Black Book 19337 is named in the Blackwing Lair stock inventory (a raid drop the T2 design will
handle), and Magmaforged Vambraces take Frozen Steel Vambraces 19112 because the proposed Bracers of Might 16861 is a
Molten Core drop (the stock Warrior T1 bracers sit in the raid's loot: "never a stock Molten Core drop" binds this
stage). Every donor is free in every other declaration, not one of this stage's 58 bases, not a crafted-set look, not a
quest-reward alter, not named in the Molten Core or T1 raid designs, not one of the two BWL ids (19339, 19342) and not
a stock drop of map 409 (live creature_loot_template and references, 2026-12-22). The visuals are unverified offline.
Relics show an icon only; the Totem takes a stock shaman totem look. The gun needs no ammo (`ammo_type=NO_AMMO`).
"""

from lib.dsl.items import Quality, Socket, equip_spell, item, use_spell

from .ladders import RAID_T1
from .molten_core_effects import (
    burning_chain_224625,
    ephemeral_power_224618,
    shadowstrike_224619,
    shard_of_the_flame_224616,
    shazzrahs_gate_shard_224614,
    summon_shadowstrike_224624,
    summon_thunderstrike_224621,
    thunderstrike_224622,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
EPIC = Quality.EPIC  # G1: the Normal tier is Epic as well, every stock row is lifted or lowered to 66
ILVL = 66  # T1 raid Normal; stock levels run 62 to 74
REQUIRED_LEVEL = 60  # a new item would default to ilvl - 5 = 61, above the level 60 cap
NO_AMMO = 0  # a bow, gun or crossbow needs no ammo (hunter rework Q3); ranged_weapons.py skips owned entries

# The stock 0x80000 (unique-equipped) flag is cleared on the two effect trinkets that carry it: the limit category
# replaces it (HANDOFF 12.1). The Talisman's stock flags are 0x80040: bit 0x40 stays.
NO_SET = {"itemset": 0}  # G8: Shard of the Flame leaves set 241 on every tier
SHARD_FLAGS = {"Flags": 0}
TALISMAN_FLAGS = {"Flags": 0x40}

R = Socket.RED

# ---------------------------------------------------------------------------------------------------------------------
# Shazzrah (8 items: 4 alters, 4 new)

# Leather hands: Agility, Versatility, Cooldown Haste; Strength and Expertise go; the 8 Fire and 5 Shadow resistance are
# cleared.
item("mc_aged_core_leather_gloves", base=18823, ilvl=ILVL, quality=EPIC, fire_res=0, shadow_res=0, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="CDH/Versatility")
# New: Leather waist, Agility, Mastery, Versatility; the look of 21609 (Regenerating Belt of Vek'nilash). One red
# socket, +4 Haste.
item("mc_belt_of_the_blink_step", name="Belt of the Blink Step", like=21609, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Mastery/Versatility", sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Leather legs: Intellect, Versatility, Proc Chance; required level 59 to 60; the 10 Fire resistance is cleared. Its
# stock Equip 21365 folds into the budget.
item("mc_salamander_scale_pants", base=18875, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, fire_res=0,
     ladder=RAID_T1, primary="Intellect (Solo)", secondary="Versatility/Proc")
# Mail head: Intellect, Mastery, Cooldown Haste; required level 57 to 60.
item("mc_helm_of_the_lifegiver", base=18870, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, ladder=RAID_T1,
     primary="Intellect (Solo)", secondary="Mastery/CDH")
# New: Mail wrist, Intellect, Crit, Proc Chance; the look of 19582 (Windtalker's Wristguards).
item("mc_bracers_of_the_linked_gate", name="Bracers of the Linked Gate", like=19582, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Crit/Proc")
# New: Neck, Crit, Cooldown Haste (no primary); the look of 19491 (Amulet of the Darkmoon).
item("mc_pendant_of_the_counterspell", name="Pendant of the Counterspell", like=19491, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary=None, secondary="Crit/CDH", primary_share=0)
# New: Trinket, Intellect, Proc Chance. Equip: an Arcane burst on the target (FX 8). The look of 17909 (Frostwolf
# Insignia Rank 6).
item("mc_shazzrahs_gate_shard", name="Shazzrah's Gate Shard", like=17909, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(shazzrahs_gate_shard_224614, scale="budget"),))
# Held in off-hand: Intellect, Mastery, Proc Chance.
item("mc_fire_runed_grimoire", base=19142, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Mastery/Proc")

# ---------------------------------------------------------------------------------------------------------------------
# Baron Geddon (8 items: 5 alters, 3 new)

# Cloth waist: Intellect, Cooldown Haste, Proc Chance.
item("mc_mana_igniting_cord", base=19136, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Proc/CDH")
# New: Leather wrist, Spirit, Mastery, Cooldown Haste; the look of 19587 (Forest Stalker's Bracers).
item("mc_cinderhide_wristwraps", name="Cinderhide Wristwraps", like=19587, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)", secondary="Mastery/CDH")
# New: Mail waist, Intellect, Haste, Proc Chance; the look of 18676 (Sash of the Windreaver). One red socket, +4 Haste.
item("mc_girdle_of_the_second_detonation", name="Girdle of the Second Detonation", like=18676, ilvl=ILVL,
     quality=EPIC, required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Haste/Proc", sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Plate hands: Strength, Crit, Proc Chance. Its stock Equip 15813 folds into the budget.
item("mc_flameguard_gauntlets", base=19143, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Crit/Proc")
# Ring: Crit, Mastery, Cooldown Haste (three secondaries, no primary). Its stock Equip 21361 folds into the budget; the
# five 6-point resistances are cleared; keeps the stock unique-equipped flag.
item("mc_seal_of_the_archmagus", base=17110, ilvl=ILVL, quality=EPIC, fire_res=0, nature_res=0, frost_res=0,
     shadow_res=0, arcane_res=0, ladder=RAID_T1, primary=None, secondary="Crit/Mastery/CDH", primary_share=0)
# Trinket: Versatility, Mastery (no primary). Equip: Versatility for 15 sec when struck or healed (FX 9); the stock
# Vitality 23210 is replaced, set 241 is cleared (G8) and so is the stock unique-equipped flag.
item("mc_shard_of_the_flame", base=17082, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary=None,
     secondary="Mastery/Versatility", primary_share=0, **NO_SET, **SHARD_FLAGS,
     spells=(equip_spell(shard_of_the_flame_224616, scale="budget"),))
# Trinket: Intellect, Crit (Solo). Use: Intellect for 15 sec, 90 sec cooldown (FX 10, G11); the stock Use 23271 is
# replaced; the stock unique-equipped flag is cleared.
item("mc_talisman_of_ephemeral_power", base=18820, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit (Solo)", **TALISMAN_FLAGS,
     spells=(use_spell(ephemeral_power_224618, scale="budget"),))
# New: Totem, Agility, Proc Chance (stats only, no spell); the look of 29389 (Totem of the Pulsing Earth).
item("mc_totem_of_the_living_bomb", name="Totem of the Living Bomb", like=29389, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Proc (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Sulfuron Harbinger (8 list items: 2 alters and 6 new, and Thunderstrike)

# New: Cloth shoulder, Spirit, Mastery, Cooldown Haste; the look of 32108 (Chancellor's Silk Amice).
item("mc_mantle_of_the_dark_mending", name="Mantle of the Dark Mending", like=32108, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)", secondary="Mastery/CDH")
# Leather wrist: Agility, Crit, Versatility; Strength goes.
item("mc_wristguards_of_stability", base=19146, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Crit/Versatility")
# New: Plate shoulder, Strength, Mastery, Proc Chance; the look of 20184 (Defiler's Lamellar Spaulders). One red socket,
# +4 Haste.
item("mc_pauldrons_of_the_flame_standard", name="Pauldrons of the Flame Standard", like=20184, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Mastery/Proc",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# New: Cloak, Strength, Versatility, Proc Chance; the look of 20068 (Deathguard's Cloak).
item("mc_drape_of_the_harbinger", name="Drape of the Harbinger", like=20068, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Versatility/Proc")
# New: Dagger, main-hand, Spirit, Mastery, Cooldown Haste; the look of 20070 (Sageclaw).
item("mc_flamewaker_priests_kris", name="Flamewaker Priest's Kris", like=20070, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Spirit (Solo)", secondary="Mastery/CDH")
# New: Axe, one-hand, Agility, Versatility, Proc Chance; the look of 21242 (Blessed Qiraji War Axe).
item("mc_flamewakers_hatchet", name="Flamewaker's Hatchet", like=21242, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Versatility/Proc")
# New: Sword, one-hand, Strength, Crit, Versatility; the look of 29124 (Vindicator's Brand).
item("mc_harbingers_flameblade", name="Harbinger's Flameblade", like=29124, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Crit/Versatility")
# Polearm, two-hand: Agility, Cooldown Haste (Solo). Chance on hit Drain Life 21170 and the Use 21180 are replaced
# (FX 11): an Equip proc, and a Use that turns it into the same tier's Thunderstrike (category 1150, 60 sec, as stock).
# Required level 58 to 60.
item("mc_shadowstrike", base=17074, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="CDH (Solo)",
     spells=(equip_spell(shadowstrike_224619, scale="budget"),
             use_spell(summon_thunderstrike_224621, scale="budget")))
# Thunderstrike (the stock twin, not on the list, no loot source, G6): the same shape; Chain Lightning 21179 and the Use
# 21181 are replaced (FX 12): an Equip proc, and a Use back to the same tier's Shadowstrike. Required level 58 to 60.
item("mc_thunderstrike", base=17223, ilvl=ILVL, quality=EPIC, required_level=REQUIRED_LEVEL, ladder=RAID_T1,
     primary="Agility (Solo)", secondary="CDH (Solo)",
     spells=(equip_spell(thunderstrike_224622, scale="budget"),
             use_spell(summon_shadowstrike_224624, scale="budget")))

# ---------------------------------------------------------------------------------------------------------------------
# Golemagg (8 items: 4 alters, 4 new)

# New: Mail waist, Agility, Crit, Cooldown Haste; the look of 16572 (General's Chain Girdle). One red socket, +4 Crit.
item("mc_corehound_leash_girdle", name="Corehound Leash Girdle", like=16572, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Agility (Solo)", secondary="Crit/CDH",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# New: Plate wrist, Strength, Crit, Versatility; the look of 19112 (Frozen Steel Vambraces).
item("mc_magmaforged_vambraces", name="Magmaforged Vambraces", like=19112, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Crit/Versatility")
# New: Trinket, Strength, Cooldown Haste. Use: Strength for 15 sec (FX 13). The look of 13966 (Mark of Tyranny).
item("mc_link_of_the_burning_chain", name="Link of the Burning Chain", like=13966, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="CDH (Solo)",
     spells=(use_spell(burning_chain_224625, scale="budget"),))
# New: Mace, one-hand, Strength, Dodge, Parry (a tank weapon); the look of 18866 (High Warlord's Bludgeon).
item("mc_golemaggs_knuckle", name="Golemagg's Knuckle", like=18866, ilvl=ILVL, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=RAID_T1, primary="Strength (Solo)", secondary="Dodge/Parry")
# Sword, main-hand: Intellect, Crit, Cooldown Haste.
item("mc_azuresong_mageblade", base=17103, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Crit/CDH")
# Sword, two-hand: Strength, Mastery, Cooldown Haste; Expertise goes.
item("mc_obsidian_edged_blade", base=18822, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Strength (Solo)",
     secondary="Mastery/CDH")
# Staff, two-hand: Intellect, Versatility, Proc Chance.
item("mc_staff_of_dominance", base=18842, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Intellect (Solo)",
     secondary="Versatility/Proc")
# Gun, ranged: Agility, Mastery, Proc Chance; no ammo, no socket.
item("mc_blastershot_launcher", base=17072, ilvl=ILVL, quality=EPIC, ladder=RAID_T1, primary="Agility (Solo)",
     secondary="Mastery/Proc", ammo_type=NO_AMMO)
