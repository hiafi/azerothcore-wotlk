"""
The Razorfen Kraul warrens boss list items (gear stage RKG-LIST-W, after the Wailing Caverns Pit and Stormwind Stockade
precedents): the 23 approved list items of Earthcaller Halmgar (rare), Agathelos the Raging, the Blind Hunter (rare),
Charlga Razorflank and The Tainted Blood (docs/dungeons/razorfen-kraul-rework.md ## Loot "Loot list", ruling 36; copied
in docs/dungeons/dungeon-loot-vanilla.md "### Razorfen Kraul"). 10 are stock items (alters) and 13 are new. The other 21
list items (Roogug, Death Speaker Jargba, Aggem Thorncurse, Overlord Ramtusk) are razorfen_kraul_trunk.py. Out of scope
here: every loot table, chest and loot mode (the dungeon build's loot work package: the rares' own groups, Charlga's
list, The Tainted Blood's group on its new entry), the effect spell (razorfen_kraul_effects.py), the three hard mode
items (razorfen_kraul_hard_mode.py), the quest rewards (`rfkq_`, razorfen_kraul_x_quest_rewards.py) and the creatures.
No set (the tracker: "No sets"), so no item here carries an `itemset`.

Razorfen Kraul is a level 22-32 Finder dungeon (bosses 26-27), so Normal drops Rare at the item's own level, Heroic is
66 Epic with the Heroic flag, then the three empowered steps (ladders.py `VANILLA_DUNGEON`). A stock entry is the
ladder's Normal tier (`base=`) and keeps its stock level and required level; all ten are Rare and Bind on Pickup today.
A new item takes its boss's highest stock item level (the Gnomeregan G1 B rule, ruled for Dire Maul as G1 A and for
Mutanus as Wailing Caverns G1 A), required level = item level - 5, `quality=RARE`, Bind on Pickup: Agathelos 35 / 30
(Swinetusk Shank), Charlga 36 / 31 (her stock rows need only 27 and 30, exactly as Mutanus's adds did). **The Tainted
Blood has no stock item** (QUESTIONS G1, ruled A by the user 2026-12-10): the nearest stocked boss on the route,
Overlord Ramtusk's 34 / 29. One module constant per boss (below) is the item level. The two rares (Halmgar, the Blind
Hunter) have no new item.

Boss counts: Earthcaller Halmgar 2 (2 stock), Agathelos the Raging 6 (2 + 4), the Blind Hunter 3 (3), Charlga
Razorflank 8 (3 + 5), The Tainted Blood 4 (4 new); 23 in all, 10 alters and 13 new items.

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. The ring and the neck carry secondaries only (`primary=None`, share 0). **One shape is missing
today: Crone's Bloodsoaked Leggings (Spirit; Mastery, Cooldown Haste, Crit) names `Crit/Mastery/CDH`, the new shape 109
(kind 1, Even, stats 32, 22, 24, no rule) that the integration work package adds in
`data/sql/updates/pending_db_world/itemization_templates_v2/rev_razorfen_kraul_gear_shapes.sql`**; until it lands that
one declaration does not resolve (its lib test cases skip it, `generate.py --check` names it). Every other combination
exists: Crit/Haste, Crit/Mastery, Crit/Versatility, Haste/Mastery, Haste/Versatility, Haste/CDH, Mastery/CDH,
Versatility/Proc, Mastery/Versatility, Dodge/Mastery 59, Dodge/Versatility 87, Haste/Mastery/Proc 95,
Crit/Haste/Mastery 42 and the Solo shapes.

**Alters** (each stock entry stays the Normal tier; none changes class, subclass or slot; all ten have no random
property, no suffix, no resistance, no class restriction, no spell slot, no item set; live item_template read
2026-12-10):
  - Whisperwind Headdress 6688 (Leather head 32 / 27, Intellect 4, Spirit 4, Spell Power 8, Stamina 12): the Intellect
    and Spell Power lines go, now Spirit, Crit, Haste
  - Wind Spirit Staff 6689 (Staff 32 / 27, delay 3.3 s, Intellect 3, Spirit 10, Stamina 12): the Intellect line goes,
    now Spirit, Mastery, Crit
  - Ferine Leggings 6690 (Leather legs 34 / 29, Strength 8, Agility 8, Stamina 12): the Strength line goes (Strength on
    leather), now Agility, Haste, Mastery, Proc Chance (shape 95)
  - Swinetusk Shank 6691 (Dagger 35 / 30, delay 1.5 s, Spirit 7, Stamina 7, Flags 0x80000): now Spirit, Haste; a
    caster dagger, so the caster main-hand cell (below); the stock unique-equipped flag stays on every tier (G7 A)
  - Nightstalker Bow 6696 (Bow 32 / 27, delay 1.7 s, Agility 4, Stamina 7): now Agility, Crit, Haste; no ammo; the bow
    cell (below)
  - Batwing Mantle 6697 (Cloth shoulder 32 / 27, Spirit 3, Intellect 6, Spell Power 2, Stamina 9): the Intellect and
    Spell Power lines go, now Spirit, Haste, Mastery
  - Stygian Bone Amulet 6695 (neck 32 / 27, Spirit 9, Stamina 7, Flags 0x40): the Spirit line goes (a primary on a
    neck), now Versatility, Proc Chance (secondaries only); the stock Flags 64 (player cast, harmless) stay (G7)
  - Agamaggan's Clutch 6693 (ring 36 / 27, Spirit 10, Stamina 7, Flags 0x80000): the Spirit line goes, now Crit,
    Mastery (secondaries only); the stock unique-equipped flag stays on every tier (G7 A: one per tier, a Normal and a
    Heroic copy can still be worn together)
  - Heart of Agamaggan 6694 (shield 36 / 27, armor 776, block 17, Spirit 6, Stamina 7): was a Spirit shield, now a
    caster shield: Intellect, Haste, Cooldown Haste (Kresh's Back's shape); stays a shield
  - Pronged Reaver 6692 (one-hand axe 36 / 30, delay 2.4 s, Spirit 3, Strength 4, Stamina 7, Flags 0x80000): the Spirit
    line goes, now Strength, Mastery, Versatility; the stock unique-equipped flag stays on every tier (G7 A)

**Effects** (one item, `spells=` naming its spell of razorfen_kraul_effects.py, declared at the Heroic tier (66 Epic)
with `scale="budget"` where the effect module says so; it pays the 0.7 effect discount on every tier and shares one
unique-equipped limit category across its tiers): Draught of the Boar God (a Use: drink, raising your healing while the
blood burns you a little; Intellect, Haste under QUESTIONS G3 A, ruled by the user 2026-12-10; the list says Spirit).
No stock row here has a spell slot, so nothing is absorbed or kept.

**Weapon-tier role cells.** Swinetusk Shank (a Spirit caster dagger below level 60) declares the 60-100 physical cell
(0.445) on every tier like the earlier caster main-hands (wailing_caverns_pit.py Dreamfang, stormwind_stockade.py
Stormcaller's Knucklebone): item level 35 would otherwise read the 1-59 cell on the Normal tier and the 60-100 one from
Heroic up, a step the ladder check refuses over 1.5x. Nightstalker Bow takes BOW_MULT 0.405 (a bow below 60: the
Stockade / Uldaman / Blackrock precedent; the check refuses it without, 1.51x). Bloodletter's Throwing Knives declare
`extra_dps=THROWN_BASELINE_DPS` (0.0, the Blackrock Spire fix pass): the 60-100 thrown cell (+11% DPS) would otherwise
leave the Heroic tier 2 Agility and 2 Mastery (7 and 7 with the baseline DPS; Normal reads the same either way). The
staff, the shield, the held off-hand, the two-hander, the one-hand axe and the fist weapon keep their own cells (the
bucket-step check passes them); the lib test pins the built weapon DPS (the report compares it with the stock rows').

**Relics** (`like=` a stock relic of the same subclass): stats only, no Equip; class 4, subclass 8 (idol), InventoryType
28 verified live. Idol of the Raging Boar is an Agility idol (the feral relic).

**Look donors** (`like=` copies the look columns: class, subclass, display, material, sheath, slot, delay; never a stat
or a spell; each donor is free in every other declaration and not a crafted-set look; the visuals are unverified
offline): Goreproof Girdle Symbolic Belt 14827, Boarhide Stompers Scaled Leather Boots 9828, Agathelos's Tusk Hurd
Smasher 13198, Idol of the Raging Boar Idol of Savagery 27990 (the twin of Dire Maul's donor 27989), Crone's Bloodsoaked
Leggings Sanguine Trousers 14379, Razorflank's Thornmail Spiked Chain Breastplate 15518, Kraulthorn Greatsword
Stonecutter Claymore 3197, Charlga's Fetish Swampchill Fetish 1992, Draught of the Boar God Tidal Charm 1404, Clotted
Band Spinel Ring 11970, Bloodwarded Vambraces Embossed Plate Bracers 9972, Oozeslick Cloak Scaled Cloak
9831, Bloodletter's Throwing Knives Heavy Throwing Dagger 29009. No plate waist or wrist, fist weapon or idol below
item level 40 exists in vanilla (the idols start at 57), so those looks are higher-level items (look only).

**Weapons.** Agathelos's Tusk, the Kraulthorn Greatsword and the knives take their speed from their donors. The
Nightstalker Bow needs no ammo (`ammo_type=NO_AMMO`, ranged_weapons.py, hunter-rework Q3); the thrown weapon has no
ammo (hunters cannot shoot it, ruling 40).

**Sockets** (the doc names none: designer questions in the STAGE-RKG-LIST-W report). The shared rule
(boss-rework-systems.md section 2; wailing_caverns_pit.py): about one standalone armor piece or one-hand weapon per boss
carries 1 from Heroic up; two-handers, trinkets, jewelry, relics, shields, held off-hands, ranged weapons, the thrown
weapon and the rares' lists none; the first socket is red on damage and healing gear and blue on tank gear; the bonus
is a stock +4 rating (2874 Crit, 3267 Haste, 2871 Dodge), by the item's first secondary (Mastery, Versatility and Proc
Chance take Haste or Crit: no enchant exists for them). Picks, one per boss that has a new item:

    Agathelos the Raging  Goreproof Girdle (Plate Tank waist)               blue   +4 Dodge
    Charlga Razorflank    Razorflank's Thornmail (Mail Intellect chest)      red    +4 Crit
    The Tainted Blood     Bloodwarded Vambraces (Plate Intellect wrist)      red    +4 Haste
"""

from lib.dsl.items import Quality, Socket, item, use_spell

from .ladders import VANILLA_DUNGEON
from .razorfen_kraul_effects import blood_of_the_boar_god_218664

# Socket bonus enchants (stock SpellItemEnchantment ids, +4 each; see the module docstring).
BONUS_CRIT_4 = 2874
BONUS_HASTE_4 = 3267
BONUS_DODGE_4 = 2871

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does
RARE = Quality.RARE  # every new Normal tier is Rare (the stock rows are Rare already)

# Bows, guns and crossbows need no ammo (source/world/ranged_weapons.py, hunter-rework Q3). An item() declaration owns
# its entry, so it sets the column itself; the minted tiers copy it.
NO_AMMO = 0

# The Normal item level of a new item per boss (the Gnomeregan G1 B rule): the highest stock item level among the stock
# items that stay on the boss (live item_template 2026-12-10); required level is the item level - 5 (the DSL default).
# Change a boss's level here, one line.
AGATHELOS = 35       # Swinetusk Shank 35 / 30 (Ferine Leggings 34 / 29)
CHARLGA = 36         # Agamaggan's Clutch, Heart of Agamaggan and Pronged Reaver 36 (required 27, 27 and 30)
TAINTED_BLOOD = 34   # G1 A (user 2026-12-10): no stock item; Overlord Ramtusk's 34 / 29, the nearest stocked boss

# Thrown weapons (blackrock_spire.py fix pass): the 60-100 thrown cell (+11% DPS) was fit on TBC thrown items that carry
# no stats, so the Heroic tier spent its budget on DPS. The vanilla thrown cell keeps the baseline DPS: extra_dps=0.
THROWN_BASELINE_DPS = 0.0

# Weapon-tier role cells (wailing_caverns_pit.py, uldaman.py, blackrock_spire.py): a caster one-hand or a bow below
# level 60 would take the 1-59 cell on its Normal tier and the 60-100 cell from Heroic up, a step the ladder check
# refuses over 1.5x. The 60-100 cell is declared on every tier instead, so the step is the budget curve's alone.
# physical InventoryType 13 ilvl 60-100: caster weapons take the physical budget (level60-stat-curve 1.8)
CASTER_MAIN_HAND_MULT = 0.445
# physical InventoryType 15 ilvl 60-100 (item_role_cells.lock)
BOW_MULT = 0.405

R, B = Socket.RED, Socket.BLUE

# ---------------------------------------------------------------------------------------------------------------------
# Earthcaller Halmgar, rare (stock item level 32 / 27; no new item)

# Leather head: the Intellect and Spell Power lines go. Spirit, Crit, Haste.
item("rfk_whisperwind_headdress", base=6688, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Haste")
# Staff (two-hand caster): the Intellect line goes. Spirit, Mastery, Crit.
item("rfk_wind_spirit_staff", base=6689, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Crit/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# Agathelos the Raging (stock item level 35 / 30; four new items 35 / 30)

# Leather legs, was Strength and Agility: Agility, Haste, Mastery, Proc Chance (shape 95).
item("rfk_ferine_leggings", base=6690, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Haste/Mastery/Proc")
# A Spirit caster dagger below level 60: the 60-100 physical cell on every tier. Keeps its stock unique-equipped flag.
item("rfk_swinetusk_shank", base=6691, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste (Solo)", budget_mult=CASTER_MAIN_HAND_MULT)
# Plate Tank waist: Strength, Dodge, Mastery (shape 59); one blue socket, Dodge bonus.
item("rfk_goreproof_girdle", name="Goreproof Girdle", like=14827, ilvl=AGATHELOS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Dodge/Mastery",
     sockets=(B,), socket_bonus=BONUS_DODGE_4)
# Leather Tank feet: Agility, Dodge, Versatility (shape 87).
item("rfk_boarhide_stompers", name="Boarhide Stompers", like=9828, ilvl=AGATHELOS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Dodge/Versatility")
# Fist weapon, one-hand: Agility, Crit.
item("rfk_agathelos_tusk", name="Agathelos's Tusk", like=13198, ilvl=AGATHELOS, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit (Solo)")
# The feral idol (stats only, no Equip): Agility, Crit, Mastery.
item("rfk_idol_of_the_raging_boar", name="Idol of the Raging Boar", like=27990, ilvl=AGATHELOS, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Mastery")

# ---------------------------------------------------------------------------------------------------------------------
# The Blind Hunter, rare (stock item level 32 / 27; no new item)

# Bow, no ammo, the 60-100 bow cell on every tier: Agility, Crit, Haste.
item("rfk_nightstalker_bow", base=6696, ammo_type=NO_AMMO, ladder=VANILLA_DUNGEON,
     primary="Agility (Solo)", secondary="Crit/Haste", budget_mult=BOW_MULT)
# Cloth shoulder: the Intellect and Spell Power lines go. Spirit, Haste, Mastery.
item("rfk_batwing_mantle", base=6697, ladder=VANILLA_DUNGEON,
     primary="Spirit (Solo)", secondary="Haste/Mastery")
# A neck: the Spirit line goes, secondaries only. Keeps its stock Flags 64.
item("rfk_stygian_bone_amulet", base=6695, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Versatility/Proc", primary_share=0)

# ---------------------------------------------------------------------------------------------------------------------
# Charlga Razorflank (stock item level 36 / 27-30; five new items 36 / 31)

# A ring: the Spirit line goes, secondaries only. Keeps its stock unique-equipped flag.
item("rfk_agamaggans_clutch", base=6693, ladder=VANILLA_DUNGEON,
     primary=None, secondary="Crit/Mastery", primary_share=0)
# Was a Spirit shield: a caster shield now (Kresh's Back's shape). Intellect, Haste, Cooldown Haste.
item("rfk_heart_of_agamaggan", base=6694, ladder=VANILLA_DUNGEON,
     primary="Intellect (Solo)", secondary="Haste/CDH")
# One-hand axe: the Spirit line goes. Strength, Mastery, Versatility. Keeps its stock unique-equipped flag.
item("rfk_pronged_reaver", base=6692, ladder=VANILLA_DUNGEON,
     primary="Strength (Solo)", secondary="Mastery/Versatility")
# Cloth legs: Spirit, Crit, Mastery, Cooldown Haste: the new shape 109 (Crit/Mastery/CDH), added by the integration
# work package (module docstring).
item("rfk_crones_bloodsoaked_leggings", name="Crone's Bloodsoaked Leggings", like=14379, ilvl=CHARLGA, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Mastery/CDH")
# Mail chest, an Intellect caster piece: Intellect, Crit, Mastery, Haste (shape 42); one red socket, Crit bonus.
item("rfk_razorflanks_thornmail", name="Razorflank's Thornmail", like=15518, ilvl=CHARLGA, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Crit/Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_CRIT_4)
# Strength two-hand sword: Strength, Haste, Versatility.
item("rfk_kraulthorn_greatsword", name="Kraulthorn Greatsword", like=3197, ilvl=CHARLGA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Strength (Solo)", secondary="Haste/Versatility")
# Held in off-hand (InventoryType 23): Spirit, Crit, Versatility.
item("rfk_charlgas_fetish", name="Charlga's Fetish", like=1992, ilvl=CHARLGA, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Spirit (Solo)", secondary="Crit/Versatility")
# Healer trinket (G3 A: Intellect, not the list's Spirit). Use: drink, raising your healing done for 15 sec while the
# blood burns you a little, 2 min cooldown (Blood of the Boar God 218664, a percent: one spell for every tier, no
# copies). Intellect, Haste. No socket.
item("rfk_draught_of_the_boar_god", name="Draught of the Boar God", like=1404, ilvl=CHARLGA, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste (Solo)",
     spells=(use_spell(blood_of_the_boar_god_218664),))

# ---------------------------------------------------------------------------------------------------------------------
# The Tainted Blood (no stock item; four new items 34 / 29: G1 A)

# A ring: secondaries only (Mastery, Cooldown Haste: shape 84).
item("rfk_clotted_band", name="Clotted Band", like=11970, ilvl=TAINTED_BLOOD, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary=None, secondary="Mastery/CDH", primary_share=0)
# Plate Intellect wrist: Intellect, Haste, Mastery; one red socket, Haste bonus.
item("rfk_bloodwarded_vambraces", name="Bloodwarded Vambraces", like=9972, ilvl=TAINTED_BLOOD, quality=RARE,
     bonding=BOP, ladder=VANILLA_DUNGEON, primary="Intellect (Solo)", secondary="Haste/Mastery",
     sockets=(R,), socket_bonus=BONUS_HASTE_4)
# Cloak: Agility, Crit, Versatility.
item("rfk_oozeslick_cloak", name="Oozeslick Cloak", like=9831, ilvl=TAINTED_BLOOD, quality=RARE, bonding=BOP,
     ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Crit/Versatility")
# The thrown weapon: Agility, Mastery; baseline DPS on every tier (above); no ammo, no socket (hunters cannot shoot it,
# ruling 40).
item("rfk_bloodletters_throwing_knives", name="Bloodletter's Throwing Knives", like=29009, ilvl=TAINTED_BLOOD,
     quality=RARE, bonding=BOP, ladder=VANILLA_DUNGEON, primary="Agility (Solo)", secondary="Mastery (Solo)",
     extra_dps=THROWN_BASELINE_DPS)
