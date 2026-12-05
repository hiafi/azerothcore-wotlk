"""
The Zul'Gurub hard mode items (docs/dungeons/zul-gurub-rework.md ## Loot, the six "Hard mode" tables; the gear HANDOFF
section 5.2 and rulings Z1-Z17 in zul-gurub-gear.ORCH-NOTES.md): sixteen new items, one per hard mode kill from the
priest's own list (six from Hakkar's). ZGG-FX1 declares the Jeklik, Venoxis and Mar'li items; ZGG-FX2 appends Thekal,
Arlokk and Hakkar below the last section. No loot tables here (the build's L-1 and L-2 wire them); the 112 list items
are zul_gurub.py.

Every item is on the one-tier hard mode ladder (`raid_t1_hard_mode`: 81 Epic, required level 60, label "Hard Mode";
ladders.py), Bind on Pickup, pays 0.7 of the budget (the effect discount, the default) and is **not** unique-equipped
(Z15 A: one tier, nothing to dedupe). Keys `zghm_`. The look of each is a stock item (`like=`, GEAR-FACTS section 5's
first picks, Z14 A; unverified in game).

Shapes are `item_shape.name` strings; every item also gets the budget's baseline Stamina, so only the primary and the
secondaries are listed. A trinket without a primary (Shadra's Spinneret) carries secondaries only (`primary=None`,
share 0, the "(Any)" tank pair as Heart of the Scale). No new shape is needed.

**Effects**: zul_gurub_hard_mode_effects.py (`zul_gurub_items` 216420-216499). One tier, so the effects are declared
flat at 81: no `scale=`, no copies.

**Sockets** (Z3 B, GEAR-FACTS section 5): one on every hard mode item but the two trinkets, the ring and the neck; red
on damage and healing gear (blue on the Bulwark, FX-2), the bonus the item's first secondary's stock +4 where one
exists (Haste 3267), else Crit 2874.
"""

from lib.dsl.items import Socket, equip_spell, hit_spell, item, use_spell

from .ladders import RAID_T1_HARD_MODE
from .zul_gurub_hard_mode_effects import (
    bethekks_shroud_216454,
    blood_drink_216460,
    bloodletters_longbow_216465,
    broodmothers_silk_leggings_216430,
    bulwark_of_the_five_loa_216469,
    censer_of_serenity_216425,
    heartspike_of_the_blood_god_216462,
    hethiss_shed_fang_216423,
    hireeks_screech_216420,
    mark_of_arlokk_equip_216457,
    scepter_of_the_soulflayer_216476,
    shadras_spinneret_216429,
    shirvallahs_oath_216450,
    staff_of_the_blood_pledge_216467,
    tigers_rend_216452,
    wings_of_vengeance_216421,
)

BONUS_CRIT_4 = 2874   # stock SpellItemEnchantment, +4 Crit
BONUS_HASTE_4 = 3267  # stock SpellItemEnchantment, +4 Haste
BONUS_DODGE_4 = 2871  # stock SpellItemEnchantment, +4 Dodge (the Bulwark's blue socket)

BOP = 1  # ITEM_BIND_ON_ACQUIRE: a new boss item binds when picked up, whatever the item it looks like does

# --- Jeklik ----------------------------------------------------------------------------------------------------------

# Trinket, Use (2 min): 10 sec of casts that cannot be interrupted or pushed back. No socket.
item("zghm_hireeks_screech", name="Hir'eek's Screech", like=19953, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Intellect (Solo)", secondary="Haste (Solo)",
     spells=(use_spell(hireeks_screech_216420),))
# Cloak, Equip: attacks may send a bat diving through the target (Physical, split along a line). Red, +4 Haste.
item("zghm_wings_of_vengeance", name="Wings of Vengeance", like=17102, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="Haste/Proc",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(wings_of_vengeance_216421),))

# --- Venoxis ---------------------------------------------------------------------------------------------------------

# One-hand dagger, Equip: melee hits leave a stacking Venom. One red socket, +4 Crit (Mastery has no stock enchant).
item("zghm_hethiss_shed_fang", name="Hethiss's Shed Fang", like=19346, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="Mastery (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(hethiss_shed_fang_216423),))
# Held in off-hand, Equip: heals may cleanse a poison and bless the ground for 6 sec. One red socket, +4 Crit.
item("zghm_censer_of_serenity", name="Censer of Serenity", like=19315, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Spirit (Solo)", secondary="Mastery/CDH",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(censer_of_serenity_216425),))

# --- Mar'li ----------------------------------------------------------------------------------------------------------

# Trinket, Use (2 min): 6 sec of 40% less damage taken. Secondaries only. No socket.
item("zghm_shadras_spinneret", name="Shadra's Spinneret", like=19955, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary=None, secondary="Dodge/Versatility (Any)", primary_share=0,
     spells=(use_spell(shadras_spinneret_216429),))
# Cloth legs, Equip: damaging spells may hatch a spiderling that bites the target for 10 sec. One red socket, +4 Crit.
item("zghm_broodmothers_silk_leggings", name="Broodmother's Silk Leggings", like=16922, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Crit/Mastery",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(broodmothers_silk_leggings_216430),))

# --- Thekal (ZGG-FX2) ------------------------------------------------------------------------------------------------

# Ring, Equip: critical strikes stack the Tiger's Blessing (Haste rating, 3 stacks). Secondaries only. No socket.
item("zghm_shirvallahs_oath", name="Shirvallah's Oath", like=21677, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary=None, secondary="Mastery/Proc", primary_share=0,
     spells=(equip_spell(shirvallahs_oath_216450),))
# Main-hand fist weapon, Equip: melee hits may gather the tiger's fury; three stacks Rend the target (G-12 B). One red
# socket, +4 Haste.
item("zghm_tigers_rend", name="Tiger's Rend", like=12795, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="Haste (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(tigers_rend_216452),))

# --- Arlokk ----------------------------------------------------------------------------------------------------------

# Leather head, Equip: every 20 sec in combat the next attack ambushes for Shadow damage (G-13 B and C). Red, +4 Crit.
item("zghm_bethekks_shroud", name="Bethekk's Shroud", like=16908, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="Crit/Versatility",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(bethekks_shroud_216454),))
# Neck, Equip: attacks and spells may mark the target; a shadow panther bites it. Secondaries only. No socket.
item("zghm_mark_of_arlokk", name="Mark of Arlokk", like=21664, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary=None, secondary="Crit/Mastery", primary_share=0,
     spells=(equip_spell(mark_of_arlokk_equip_216457),))

# --- Hakkar ----------------------------------------------------------------------------------------------------------

# Two-hand sword, Chance on hit at 3 procs per minute (G-18 B: the stock list weapons' family, the Jeklik's Crusher
# two-hander rate; one tier, so no scale=): drinks the target's blood (Shadow damage, a heal). The look of the stock
# Zin'rokh 19854 (a `base=` entry of zul_gurub.py, same model). One red socket, +4 Crit.
item("zghm_zinrokh_devourer_of_worlds", name="Zin'rokh, Devourer of Worlds", like=19854, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Strength (Solo)", secondary="Crit/Haste",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(hit_spell(blood_drink_216460, ppm=3),))
# Main-hand dagger, Equip: damaging spells may give Corrupted Blood, which jumps to nearby enemies in the fight.
# One red socket, +4 Crit (Versatility has no stock enchant).
item("zghm_heartspike_of_the_blood_god", name="Heartspike of the Blood God", like=21416, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Versatility (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(heartspike_of_the_blood_god_216462),))
# Bow, Equip: shots may open a 12 sec bleed. One red socket, +4 Crit (Proc Chance has no stock enchant).
item("zghm_bloodletters_longbow", name="Bloodletter's Longbow", like=17069, bonding=BOP, ladder=RAID_T1_HARD_MODE,
     unique_equip=False, primary="Agility (Solo)", secondary="Proc (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(bloodletters_longbow_216465),))
# Staff, Equip: spells may call Hakkar's Favor, a Shadow burst on a damaging spell's target or a heal on a heal's
# (G-19 B). One red socket, +4 Crit.
item("zghm_staff_of_the_blood_pledge", name="Staff of the Blood Pledge", like=21128, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Intellect (Solo)", secondary="Mastery/Proc",
     sockets=(Socket.RED,), socket_bonus=BONUS_CRIT_4,
     spells=(equip_spell(staff_of_the_blood_pledge_216467),))
# Shield, Equip: a block may call one of the five loa for 10 sec. One blue socket (tank gear), +4 Dodge.
item("zghm_bulwark_of_the_five_loa", name="Bulwark of the Five Loa", like=19348, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Strength (Solo)", secondary="Dodge/Parry",
     sockets=(Socket.BLUE,), socket_bonus=BONUS_DODGE_4,
     spells=(equip_spell(bulwark_of_the_five_loa_216469),))
# Main-hand mace, Equip: heals may siphon a nearby enemy and heal the five most injured allies. Red, +4 Haste.
item("zghm_scepter_of_the_soulflayer", name="Scepter of the Soulflayer", like=17105, bonding=BOP,
     ladder=RAID_T1_HARD_MODE, unique_equip=False, primary="Spirit (Solo)", secondary="Haste (Solo)",
     sockets=(Socket.RED,), socket_bonus=BONUS_HASTE_4,
     spells=(equip_spell(scepter_of_the_soulflayer_216476),))
