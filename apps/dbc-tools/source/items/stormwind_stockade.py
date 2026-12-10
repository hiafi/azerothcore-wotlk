"""
The Stormwind Stockade boss list items (wave 5 dungeon items, after the Uldaman, Gnomeregan and Zul'Farrak precedents):
the 34 approved list items of the six encounters (docs/dungeons/stormwind-stockade-rework.md ## Loot "Loot list",
approved 2026-11-30, rulings 3, 40, 41, 42 and 47; copied in docs/dungeons/dungeon-loot-vanilla.md "### Stormwind
Stockade"). Out of scope here: the 3 Bazil Thredd hard mode items (stormwind_stockade_hard_mode.py), the quest items
(the heads, the hand, Red Wool Bandana) and the quest reward items (the build's quests work package writes them with
the quest SQL: HANDOFF section 1.2), the trash world drops, Defias Renegade Ring and the loot tables (the build's loot
work package wires them: Bruegal's three stay rare drops, ruling 3).

The Stockade is a leveling dungeon (bosses 24-25, the Finder band 20-30). Normal drops Rare at the boss's item level
(the Gnomeregan G1 B rule: a new item takes the highest stock item level among the stock items that stay on that boss,
required level the item level - 5). Four of the six bosses have no stock item, so their level is a ruling (QUESTIONS
G1): the default built (A, recommended, not yet ruled by the user) is the dungeon's top stock level, Kam's 27 / 22, for
all of them, a one-line constant per boss below. Heroic is 66 Epic with the Heroic flag, then the three empowered
steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the ladder's Normal tier (`base=`) and keeps its stock level
and required level: the four stock items stay on their stock bosses (Bruegal's three 26 / 21, Kam's Walking Stick
27 / 22), so none is moved or re-leveled. New items copy a stock look (`like=`, look only) and are Bind on Pickup. All
four stock entries are Rare and Bind on Pickup already.

Bosses (counts): Targorr the Dread 6, Bruegal Ironknuckle (rare) 3, Dextren Ward 6, Kam Deepfury 6, Hamhock 6, Bazil
Thredd 7 (34 in all; 4 altered stock entries, 30 new items). New items' Normal level: Targorr 27 / 22, Dextren 27 / 22,
Kam 27 / 22, Hamhock 27 / 22, Bazil 27 / 22.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring and the neck carry secondaries only (`primary=None`, share 0), and so does Thredd's
Last Smoke Bomb, a tank trinket with no primary (the Ringside Bell / Deadman's Hand precedent). The three other
trinkets carry the doc's primary (Spirit, Intellect, Agility) and a Solo secondary, with their effect.

**Shapes.** Two combinations have no Even shape: Crit / Mastery / Proc (The Last Word, Stonemason's Leggings), which
take the existing 68 "Proc/Crit/Mastery, Proc lead" (a Proc lead split), and Parry / Mastery with no primary (Thredd's
Last Smoke Bomb), whose only shape, 76 "Parry/Mastery", requires a Strength primary and so fails against a primary-less
item. The second is the one new shape this list needs (the integration adds it in the one pending itemization file;
SMOKE_BOMB_SHAPE below is the one-line switch):
  - "Parry/Mastery (Any)"  secondary, Even pair (14, 22), no rule: the rule-free copy of 76 Parry/Mastery, like
                          89 Dodge/Mastery (Any) and 83 Parry/Versatility (Any): Thredd's Last Smoke Bomb
Every other shape exists (Crit/Haste 29, Crit/Mastery 30, Crit/Versatility 32, Haste/Mastery 33, Haste/Versatility 35,
Haste/Proc 40, Crit/Proc 39, Mastery/Proc 75, Crit/Haste/Mastery 42, Parry/Mastery 76, Block/Crit 61, Dodge/Versatility
87, Parry/Versatility (Any) 83, Proc/Crit/Mastery 68 and the Solo shapes).

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot):
  - Jimmied Handcuffs 3228 (Mail wrist, Strength 6 and Stamina 6): Strength goes (no archetype wears Strength mail);
    now Agility, Haste, Proc Chance
  - Prison Shank 2941 (dagger, Agility 4 and Stamina 6): Agility, Crit and the new bleed proc (QUESTIONS G10 A, the
    stormwind_stockade_effects.py spell)
  - Iron Knuckles 2942 (fist weapon, no stats): Agility, Proc Chance; keeps its stock Chance on hit, Pummel 13491
  - Kam's Walking Stick 2280 (staff, Intellect 5, Spell Power 7, Stamina 11): the Spell Power line (stat 45) and
    Intellect go (the doc's table calls the Intellect line Spirit): now Spirit, Haste, Versatility

**Kept stock effect** (`keep_spells=True`, the stock row's only spell slot; the stock spell is the same on every tier,
a stock spell cannot scale, and an effect item pays 0.7 of the budget, itemization-changes.md section 3): Iron Knuckles'
Pummel 13491 (Chance on hit, 2 procs a minute: an interrupt plus a school damage effect that rolls 0, target enemy;
only this item uses the spell). It interrupts, which QUESTIONS G9 A keeps (Targorr's Execution is an interrupt check
by design, ruling 13).

**New effects** (five items, `spells=` naming a spell of stormwind_stockade_effects.py, declared at the Heroic tier
(66 Epic) with `scale="budget"`; each pays the 0.7 effect discount on every tier and shares one unique-equipped limit
category across its tiers): Token of the Reprieve (Equip, a Crit buff when a heal lands on an ally below 30%), Morbent's
Last Draught (Use, 2 min), Thandol Span Charge (Equip, a fuse on the target), Thredd's Last Smoke Bomb (Use, 2 min) and
Prison Shank (Equip, a bleed proc aura). The Uses carry the doc's 2 min cooldown on the spell itself, so the item
columns keep the spell's own (-1) and every tier's copy has it (Gnomeregan G2 A).

**Weapon-tier role cells.** The bow (below level 60) declares the 60-100 bow cell (0.405) on every tier, as Baelog's
Shortbow, Scarlet Monastery's longbow and Blackrock's bows did, and Stormcaller's Knucklebone (an Intellect caster
one-hand mace, level 27) declares the 60-100 physical cell (0.445) on every tier like the earlier dungeons' caster
main-hands (uldaman.py Hallshaper's Chisel; G8 there): a level below 60 would otherwise read the 1-59 cell on the Normal
tier and the 60-100 one from Heroic up, a step the ladder check refuses over 1.5x. The staff, the two two-handers, the
wand, the shield, the thrown weapon, the sword, the dagger and the fist weapon keep their own cells.

**Stat changes and cleared columns.** Every doc stat has a point on every tier (tested on the materialized rows). The
four stock rows carry no random property, suffix, resistance, set or limit category.

**Ranged weapons.** The longbow declares `ammo_type=NO_AMMO` (0) as Baelog's Shortbow does
(source/world/ranged_weapons.py skips every entry an item declaration owns, so each declaration states it for every
minted tier); the thrown weapon has no ammo (hunters cannot shoot a thrown weapon, ruling 40).

**Sockets** (the doc names no per-item pick: designer questions in the STAGE-SG-LIST report). The shared rule
(boss-rework-systems.md section 2; deadmines.py): about one standalone armor piece or weapon per boss carries 1, a
two-hander 2 (none here), trinkets, jewelry and the thrown weapon never, Normal tiers none (ladders.py). The first
socket is red on damage and healing gear and blue on tank gear. The socket bonus is a stock +4 rating (2874 Crit, 3267
Haste, 2871 Dodge): no enchant exists for Mastery, Versatility or Proc Chance, so a first secondary of those takes
Haste or Crit. Bruegal's rare list holds none (it is not a boss list, the Gnomeregan Ambassador precedent). Picks, one
per boss:

    Targorr the Dread    Executioner's Hood (Leather Agility head)          red    +4 Crit
    Dextren Ward         Gnawed Greaves (Plate Strength feet)               red    +4 Haste
    Kam Deepfury         Powder-burned Spaulders (Plate Strength shoulder)  red    +4 Crit
    Hamhock              Catcher's Gauntlets (Plate Tank hands)             blue   +4 Dodge
    Bazil Thredd         Smoke-filter Cowl (Cloth Spirit head)              red    +4 Crit
"""

from lib.dsl.items import Socket, equip_spell, item, use_spell

from .ladders import VANILLA_DUNGEON
from .stormwind_stockade_effects import (
    morbents_last_draught_216502,
    prison_shank_216508,
    thandol_span_charge_216503,
    thredds_last_smoke_bomb_216506,
    token_of_the_reprieve_216500,
)

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-05). Four of the six bosses have no stock item: QUESTIONS G1
# (not yet ruled; the default built is A, the dungeon's top stock level, Kam's). Change a boss's level here, one line.
# Required level is the item level - 5 (the DSL default). Bruegal's three stock items keep 26 / 21 (no new item).
TARGORR = 27   # no stock loot: G1 A, the dungeon's top stock level
DEXTREN = 27   # no stock loot: G1 A
KAM = 27       # Kam's Walking Stick 27 / 22
HAMHOCK = 27   # no stock loot: G1 A
BAZIL = 27     # no stock loot: G1 A

# The one shape this list needs that does not exist yet (see the module docstring): Parry and Mastery with no rule, for
# a tank trinket with no primary. When the integration adds it nothing here changes; a primary-less Parry/Mastery needs
# it because the stock 76 requires a Strength primary.
SMOKE_BOMB_SHAPE = "Parry/Mastery (Any)"

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself and the minted tiers copy it.
NO_AMMO = 0

# Weapon-tier role cells (uldaman.py, scarlet_monastery.py, the Blackrock gear review's S2): a caster main-hand or a bow
# below level 60 would take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check
# refuses over 1.5x. The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445
# physical InventoryType 15 ilvl 60-100: a bow below level 60 (uldaman.py, scarlet_monastery.py, blackrock_depths.py)
BOW_MULT = 0.405

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Targorr the Dread (six new items 27 / 22: G1 A, no stock loot)

# Strength two-hand axe: Strength, Crit, Proc Chance, Mastery (no Even trio exists: 68, a Proc lead split).
item("stockade_the_last_word", name="The Last Word", like=1680, ilvl=TARGORR, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Proc/Crit/Mastery, Proc lead")
# Leather Agility head; one red socket, Crit bonus.
item("stockade_executioners_hood", name="Executioner's Hood", like=1280, ilvl=TARGORR, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Haste", sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Plate Tank legs: Strength, Parry, Mastery.
item("stockade_chopping_block_legplates", name="Chopping Block Legplates", like=8093, ilvl=TARGORR, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Mastery")
item("stockade_death_row_shackles", name="Death Row Shackles", like=2421, ilvl=TARGORR, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Proc")
item("stockade_condemned_mans_cord", name="Condemned Man's Cord", like=3593, ilvl=TARGORR, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Versatility")
# Intellect healer trinket. Equip: a heal on an ally below 30% (the wearer counts, G7 A) may grant Crit for 10 sec.
item("stockade_token_of_the_reprieve", name="Token of the Reprieve", like=4031, ilvl=TARGORR, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(token_of_the_reprieve_216500, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Bruegal Ironknuckle, a rare (the three stock items keep 26 / 21; no socket on a rare list)

# Strength on mail goes (no archetype wears it): Agility, Haste, Proc Chance.
item("stockade_jimmied_handcuffs", base=3228, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Proc")
# Agility, Crit and a new bleed proc (G10 A: its own scaling spell, not the boss's).
item("stockade_prison_shank", base=2941, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit (Solo)",
     spells=(equip_spell(prison_shank_216508, scale="budget"),))
# No stats today: Agility, Proc Chance. Keeps its stock Chance on hit, Pummel (13491; it interrupts, G9 A).
item("stockade_iron_knuckles", base=2942, keep_spells=True, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Proc (Solo)")

# ---------------------------------------------------------------------------------------------------------------------
# Dextren Ward (six new items 27 / 22: G1 A, no stock loot)

item("stockade_gravedust_vestments", name="Gravedust Vestments", like=10762, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Haste/Mastery")
item("stockade_corpse_handlers_gloves", name="Corpse-handler's Gloves", like=10765, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Mastery")
# Plate Strength feet; one red socket, Haste bonus.
item("stockade_gnawed_greaves", name="Gnawed Greaves", like=14828, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Haste", sockets=(R,),
     socket_bonus=BONUS_HASTE_4)
# A wand (Intellect, Mastery): its own cell.
item("stockade_wards_powder_pipe", name="Ward's Powder Pipe", like=5238, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery (Solo)")
# A ring: secondaries only.
item("stockade_risen_inmates_manacle", name="Risen Inmate's Manacle", like=1980, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Haste/Proc", primary_share=0)
# Intellect trinket. Use: Intellect for 15 sec, 2 min.
item("stockade_morbents_last_draught", name="Morbent's Last Draught", like=4030, ilvl=DEXTREN, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste (Solo)",
     spells=(use_spell(morbents_last_draught_216502, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Kam Deepfury (five new items 27 / 22; the stock staff keeps 27 / 22)

# The Spell Power line (stat 45) and the Intellect line go: Spirit, Haste, Versatility.
item("stockade_kams_walking_stick", base=2280, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Versatility")
# Strength shield (the Block / Crit pair); an off-hand takes no socket.
item("stockade_dark_iron_riot_shield", name="Dark Iron Riot Shield", like=9918, ilvl=KAM, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Block/Crit")
# Plate Strength shoulder; one red socket, Crit bonus.
item("stockade_powder_burned_spaulders", name="Powder-burned Spaulders", like=14946, ilvl=KAM, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Crit/Versatility",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
item("stockade_fuse_cord_belt", name="Fuse-cord Belt", like=7485, ilvl=KAM, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Proc")
item("stockade_sappers_blast_goggles", name="Sapper's Blast Goggles", like=3891, ilvl=KAM, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery/Proc")
# Agility trinket. Equip: landed attacks may light a fuse on the target; 3 sec later it blasts, 5 yd.
item("stockade_thandol_span_charge", name="Thandol Span Charge", like=10577, ilvl=KAM, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Proc (Solo)",
     spells=(equip_spell(thandol_span_charge_216503, scale="budget"),))

# ---------------------------------------------------------------------------------------------------------------------
# Hamhock (six new items 27 / 22: G1 A, no stock loot)

item("stockade_the_ham_hock", name="The Ham Hock", like=1679, ilvl=HAMHOCK, bonding=BOP, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Haste/Versatility")
# An Intellect caster one-hand mace below level 60: the 60-100 physical cell on every tier (the Chisel precedent).
item("stockade_stormcallers_knucklebone", name="Stormcaller's Knucklebone", like=10571, ilvl=HAMHOCK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Proc", budget_mult=CASTER_MAIN_HAND_MULT)
item("stockade_static_charged_hauberk", name="Static-charged Hauberk", like=2417, ilvl=HAMHOCK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Proc")
# Plate Tank hands: Strength, Dodge, Versatility; one blue socket, Dodge bonus.
item("stockade_catchers_gauntlets", name="Catcher's Gauntlets", like=14905, ilvl=HAMHOCK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge/Versatility",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Strength tank cloak: Parry and Versatility (a cloak takes the rule-free pair, as Uldaman's Granite-shell Bracers).
item("stockade_tossed_guardsmans_cloak", name="Tossed Guardsman's Cloak", like=8120, ilvl=HAMHOCK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Parry/Versatility (Any)")
# A neck: secondaries only.
item("stockade_hamhocks_bone_necklace", name="Hamhock's Bone Necklace", like=6695, ilvl=HAMHOCK, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Haste/Proc", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Bazil Thredd (seven new items 27 / 22: G1 A, no stock loot)

item("stockade_thredds_riot_blade", name="Thredd's Riot Blade", like=886, ilvl=BAZIL, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Haste (Solo)")
# A bow below level 60: the 60-100 bow cell on every tier; needs no ammo. Three secondaries on the Normal tier's thin
# budget (item level 27) leave Haste at 0 points (Heroic up has all three): a designer question in the report.
item("stockade_wardens_riot_longbow", name="Warden's Riot Longbow", like=3028, ilvl=BAZIL, bonding=BOP,
     ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Haste/Mastery",
     budget_mult=BOW_MULT)
# Cloth Spirit head; one red socket, Crit bonus.
item("stockade_smoke_filter_cowl", name="Smoke-filter Cowl", like=5608, ilvl=BAZIL, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Versatility", sockets=(R,),
     socket_bonus=BONUS_CRIT_4)
item("stockade_insurgents_mantle", name="Insurgent's Mantle", like=6685, ilvl=BAZIL, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Mastery/Proc")
# Leather Agility legs: Agility, Mastery, Proc Chance, Crit (68 again: a Proc lead split).
item("stockade_stonemasons_leggings", name="Stonemason's Leggings", like=1934, ilvl=BAZIL, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Proc/Crit/Mastery, Proc lead")
# A tank trinket with no primary: Parry, Mastery. Use: smoke at your feet for 8 sec, 2 min.
item("stockade_thredds_last_smoke_bomb", name="Thredd's Last Smoke Bomb", like=10720, ilvl=BAZIL, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary=SMOKE_BOMB_SHAPE, primary_share=0,
     spells=(use_spell(thredds_last_smoke_bomb_216506, scale="budget"),))
# The thrown weapon: Agility, Versatility; no ammo, no socket (hunters cannot shoot it, ruling 40).
item("stockade_cutthroats_throwing_knives", name="Cutthroat's Throwing Knives", like=29010, ilvl=BAZIL,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Versatility (Solo)")
