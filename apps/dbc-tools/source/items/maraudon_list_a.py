"""
The Maraudon list A items (gear stage MARG-LIST-A, after the Razorfen Downs and Blackfathom Deeps precedents): the 16
approved list items of the first four bosses of the route, Noxxion, Razorlash, Lord Vyletongue and Meshlok the
Harvester (the rare), the Orange and Purple crystal sections (docs/dungeons/maraudon-rework.md ## Loot, decision 42;
copied in docs/dungeons/dungeon-loot-vanilla.md "### Maraudon"; the gear HANDOFF section 3.1). 13 are stock items
(alters) and 3 are new. Lists B (Celebras, Rotgrip, Landslide) and C (Gizlock, Theradras) are the other work packages'
files (maraudon_list_b.py, maraudon_list_c.py). Out of scope here: every loot table and loot mode (the dungeon build's
loot work package: each boss's group on its lootid, Meshlok's on 12237), the hard mode items
(maraudon_hard_mode.py), the list effects (maraudon_effects.py), the quest rewards and the hard mode trigger. No set:
the tracker says "No sets".

Maraudon is a level 39-53 Finder dungeon (bosses level 44-48), so Normal drops Rare at the item's own level, Heroic is
66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the
ladder's Normal tier (`base=`) and keeps its stock level and required level; all thirteen are Rare and Bind on Pickup
today, with no suffix, no set and no limit category (live item_template read 2026-12-16; FlagsExtra 0, AllowableRace
-1 and AllowableClass -1 on all thirteen, B28 checked: no faction or class bit). A new item takes its boss's highest
stock item level (the Gnomeregan G1 B rule), required level = item level - 5, `quality=RARE`, Bind on Pickup. Meshlok
(the rare) has no add. One module constant per boss (below) is the item level, one line to change.

Boss counts: Noxxion 4 (3 stock + 1 new), Razorlash 5 (4 + 1), Lord Vyletongue 4 (3 + 1), Meshlok 3 (3 + 0); 16 in
all, 13 alters and 3 new items. Normal level of a new item: Noxxion 51 / 46 (Reabsorbed Grips), Razorlash 51 / 46
(Reaping Hook), Vyletongue 50 / 45 (Smokeglass Band: the stock Satyr's Lash, Leggings and Sash are 50 with required
44, so the add needs one level more, as Amnennar's did at Razorfen Downs).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring and the generic trinket carry secondaries only (`primary=None`, share 0). Every
combination of the table is live (Haste/Versatility 35, Crit/Versatility 32, Haste/CDH 38, Haste/Mastery 33,
Crit/Mastery 30, Crit/CDH 37, CDH/Versatility 74, Crit (Solo) 25, Mastery (Solo) 27 and the Solo primaries): no shape
is added.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; no suffix, no set; live
item_template read 2026-12-16):
  - Noxious Shooter 17745 (Wand 51 / 46, InventoryType 26, delay 1600, 51.87-96.32 Nature, Stamina 8 and a crit line of
    value 0): the dead crit line goes, now Intellect, Haste, Versatility (shape 35); the Nature damage stays; the
    Normal tier keeps the stock DPS 46.31 as far as the Heroic tier allows (G4 A, below)
  - Heart of Noxxion 17744 (Trinket 51 / 46, Nature resistance 10, stock Use 21954 Dispel Poison, 5 min item
    cooldown): **`keep_spells=True`** (G13 A: the stock Use stays on every tier, one stock spell, nothing scaled; bots
    never press it, it has no aura effect) and **`nature_res=0`** (the Gnomeregan precedent; not noted in the doc,
    HANDOFF section 10), now Haste, Versatility (no primary); a kept effect pays the 0.7 discount and takes a
    unique-equipped limit category shared by its tiers
  - Noxxion's Shackles 17746 (Plate wrist 51 / 46, Strength 16, Stamina 8): no dead line, now Strength, Crit,
    Versatility
  - Vinerot Sandals 17748 (Cloth feet 51 / 46, Intellect 7, Spirit 7, Spell Power 8, Stamina 10): the Intellect and
    spell power lines go (a Spirit piece), now Spirit, Haste, Mastery (shape 33)
  - Phytoskin Spaulders 17749 (Leather shoulder 51 / 46, Agility 13, Strength 8, Stamina 10): the Strength line goes,
    now Agility, Crit, Mastery (shape 30)
  - Chloromesh Girdle 17750 (Cloth waist 51 / 46, Spell Power 25, Stamina 10, no primary): the spell power line goes,
    now Intellect, Crit, Cooldown Haste (shape 37)
  - Brusslehide Leggings 17751 (Leather legs 51 / 46, Intellect 28, Stamina 14, Nature resistance 15, an empty
    spell slot): **`nature_res=0`** (not noted in the doc), now Intellect, Haste, Versatility (shape 35)
  - Satyr's Lash 17752 (Dagger, one-hand 50 / 44, delay 1700, 39-74, no stats, Flags 524288 unique-equipped, Chance on
    hit Shadow Bolt 18205 at 2 procs a minute, shared with item 3194): now Agility, Mastery; **the stock Shadow Bolt
    slot goes and the rebuilt one takes it** (below); the stock unique-equipped flag stays (G19 A)
  - Infernal Trickster Leggings 17754 (Mail legs 50 / 44, Agility 14, Intellect 6, Hit 6, Stamina 14, an empty spell
    slot): the Intellect and Hit lines go, now Agility, Haste, Versatility (shape 35)
  - Satyrmane Sash 17755 (Cloth waist 50 / 44, Intellect 12, Spell Power 9, Stamina 10): the Intellect and spell power
    lines go (a Spirit piece), now Spirit, Versatility, Cooldown Haste (shape 74)
  - Bloomsprout Headpiece 17767 (Mail head 51 / 46, Agility 28, Stamina 14, Equip 14089 +36 attack power): the Equip
    folds into the budget (`absorbed_spell_slots`, the default; the stock spell is shared and never edited), now
    Agility, Crit, Mastery (shape 30)
  - Fungus Shroud Armor 17742 (Leather chest 51 / 46, Agility 28, Stamina 14): no dead line, now Agility, Haste,
    Versatility (shape 35)
  - Nature's Embrace 17741 (Cloth chest 51 / 46, InventoryType 20, Spell Power 33, Stamina 14, Equip 18378 mana per
    5 sec in slot 2): the spell power line goes and the Equip folds into the budget (the same rule), now Spirit, Crit,
    Versatility (shape 32)

**Effects** (declared at the Heroic tier (66 Epic) with `scale="budget"`, from maraudon_effects.py): Satyr's Lash
(Equip: Chance on hit, the Shadow Bolt rebuilt on potency, G7 A) drops its stock slot (18205) and takes the rebuilt
spell in its place, the Blackfathom Deeps Bite of Serra'kis and Razorfen Downs Glutton's Cleaver way (the stock spell
is never edited: 18205 is also on item 3194). Heart of Noxxion keeps its stock Use as is (above). Each effect item
pays the 0.7 effect discount on every tier and shares one unique-equipped limit category across its tiers (G18 A).

**Weapon-tier role cells.** Reaping Hook (an Agility two-hand polearm) and Satyr's Lash (an Agility one-hand dagger)
keep the live role cells; the wand keeps the wand cell. No declared multiplier is needed: the bucket-step check passed
all three (the lib test pins the declared multipliers and the built weapon DPS). **Normal DPS floor** (G4 A, ruled by
the user 2026-12-16): a Normal tier more than 10% under its stock DPS is lifted to stock with `tier_extra_dps=`, paid
from the stat budget, never above the item's own Heroic tier DPS (the report lists each weapon).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and in the gear's other lists, in the quest reward lock, not
a crafted-set look, not named in the Sunken Temple, Molten Core or T1 raid designs, not a stock boss drop of Sunken
Temple (map 109) or Molten Core (map 409) and not one of the two BWL ids on the T2 donor checklist; the visuals are
unverified offline): Reabsorbed Grips Mar Alom's Grip 12547, Reaping Hook Stoneraven 13059, Smokeglass Band Burning
Obsidian Band 4988. The three look twins of G20 that wear this list's looks (Zul'Farrak's Shadra's Chitin Vambraces,
Sandtempered Sandals and Dowser's Spaulders) are unchanged: the alters change stats only.

**Weapons.** The polearm takes its speed from its donor (3.3 s); the wand (1.6 s) and the dagger (1.7 s) keep their
stock speed.

**Sockets** (the doc names none: designer question in the STAGE-MARG-LIST-A report; G14 A). The shared rule
(boss-rework-systems.md section 2; razorfen_downs_south.py): about one standalone armor piece or one-hand weapon per
boss carries 1 from Heroic up, on an add (the alters keep their stock shape); two-handers, trinkets, jewelry, shields,
ranged weapons and the wand none; the first socket is red on damage and healing gear and blue on tank gear; the bonus
is a stock +4 rating (2874 Crit, 3267 Haste, 2871 Dodge) by the item's first secondary (Mastery and Cooldown Haste take
Haste; Versatility and Proc Chance take Crit). Picks:

    Noxxion      Reabsorbed Grips (Leather Spirit hands)     red    +4 Haste
    Razorlash    none (the add is a polearm)
    Vyletongue   none (the add is a ring)
    Meshlok      none (no add)
"""

from lib.dsl.items import Quality, Socket, equip_spell, item

from .ladders import VANILLA_DUNGEON
from .maraudon_effects import satyrs_lash_218947

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_HASTE_4 = 3267

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-16); required level is the item level - 5 (the DSL default).
# Meshlok (the rare) has no new item. Change a boss's level here, one line.
NOXXION = 51     # Noxious Shooter, Heart of Noxxion and Noxxion's Shackles 51 / 46
RAZORLASH = 51   # Vinerot Sandals, Phytoskin Spaulders, Chloromesh Girdle and Brusslehide Leggings 51 / 46
VYLETONGUE = 50  # Satyr's Lash, Infernal Trickster Leggings and Satyrmane Sash 50 / 44

R = Socket.RED

# Noxious Shooter's Normal DPS fraction (G4 A, ruled by the user 2026-12-16): the wand cell cuts the item level 51 Rare
# baseline (40.07) by 20% to 32.06, 31% under the stock 17745 (51.87-96.32 at 1.6 s = 46.31), and the stock DPS already
# tops the Heroic tier's wand cell (45.71), so the lift is capped there: +14% of the baseline is 45.68, a hair under the
# Heroic tier. The DPS is paid from the stat budget (extra_dps= rules), so the Normal tier reads Intellect 2, Haste 1,
# Versatility 1 (against 11 / 5 / 5 without the lift); Heroic and the empowered tiers keep the wand cell.
SHOOTER_NORMAL_DPS = 0.14

# ---------------------------------------------------------------------------------------------------------------------
# Noxxion (stock item level 51 / 46; one new item 51 / 46)

# Wand (Nature), a dead crit line (0) goes: Intellect, Haste, Versatility. Normal lifted toward the stock DPS, capped at
# the Heroic tier (G4 A). No socket (the wand carries none).
item("mara_noxious_shooter", base=17745, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility", tier_extra_dps={"normal": SHOOTER_NORMAL_DPS})
# Generic trinket, no primary: Haste, Versatility. Keeps its stock Use, Dispel Poison (G13 A); the Nature resistance 10
# goes (not noted in the doc).
item("mara_heart_of_noxxion", base=17744, keep_spells=True, nature_res=0, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Haste/Versatility", primary_share=0)
# Plate wrist, Strength today: no dead line. Strength, Crit, Versatility.
item("mara_noxxions_shackles", base=17746, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Crit/Versatility")
# Leather hands, a healer piece: Spirit, Haste, Cooldown Haste; one red socket, Haste bonus (G14 A).
item("mara_reabsorbed_grips", name="Reabsorbed Grips", like=12547, ilvl=NOXXION, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/CDH",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)

# ---------------------------------------------------------------------------------------------------------------------
# Razorlash (stock item level 51 / 46; one new item 51 / 46)

# Cloth feet, was Intellect, Spirit and spell power: the Intellect and spell power lines go. Spirit, Haste, Mastery.
item("mara_vinerot_sandals", base=17748, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery")
# Leather shoulder, was Agility and Strength: the Strength line goes. Agility, Crit, Mastery.
item("mara_phytoskin_spaulders", base=17749, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Mastery")
# Cloth waist, spell power only today (no primary): the spell power line goes. Intellect, Crit, Cooldown Haste.
item("mara_chloromesh_girdle", base=17750, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Crit/CDH")
# Leather legs, Intellect with Nature resistance 15: the resistance goes (not noted in the doc). Intellect, Haste,
# Versatility.
item("mara_brusslehide_leggings", base=17751, nature_res=0, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/Versatility")
# Two-hand polearm, the wave's second: Agility, Crit. No socket (two-handers carry none).
item("mara_reaping_hook", name="Reaping Hook", like=13059, ilvl=RAZORLASH, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Lord Vyletongue (stock item level 50 / 44; one new item 50 / 45)

# Dagger, no stats today: Agility, Mastery. Chance on hit: sends a shadowy bolt at the enemy (G7 A, rebuilt on
# potency); the stock Shadow Bolt 18205 is dropped.
item("mara_satyrs_lash", base=17752, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Mastery (Solo)",
     spells=(equip_spell(satyrs_lash_218947, scale="budget"),))
# Mail legs, was Agility, Intellect and Hit: the Intellect and Hit lines go. Agility, Haste, Versatility.
item("mara_infernal_trickster_leggings", base=17754, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
# Cloth waist, was Intellect and spell power: a Spirit healer piece now. Spirit, Versatility, Cooldown Haste.
item("mara_satyrmane_sash", base=17755, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="CDH/Versatility")
# A ring: secondaries only (Haste, Cooldown Haste; shape 38). No socket (jewelry carries none).
item("mara_smokeglass_band", name="Smokeglass Band", like=4988, ilvl=VYLETONGUE, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Haste/CDH", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Meshlok the Harvester, the rare (stock item level 51 / 46; no new item: three alters)

# Mail head, Agility with an attack power Equip (14089, absorbed into the budget): Agility, Crit, Mastery.
item("mara_bloomsprout_headpiece", base=17767, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Mastery")
# Leather chest, Agility today: no dead line. Agility, Haste, Versatility.
item("mara_fungus_shroud_armor", base=17742, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Versatility")
# Cloth chest, spell power with a mana per 5 Equip (18378, absorbed): a Spirit healer piece. Spirit, Crit, Versatility.
item("mara_natures_embrace", base=17741, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Versatility")
