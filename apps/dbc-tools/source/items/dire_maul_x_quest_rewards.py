"""
The Dire Maul quest reward items (.agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md 4.Q and section 7 #35 A,
ruled "as recommended" 2026-12-07; the dungeon doc's quest walkthrough, hub ruling 119, and ruling 130 for the five
choices; the gear stage's QUESTIONS G18 A for the secondaries): the five epic choices of **Lethtendris's Web**
(7488 for the Alliance, 7489 for the Horde; open world, quest level 57, XP difficulty 9), on the one-tier
`quest_reward` ladder (ladders.py), the same item stat system and rules as the stock quest rewards of quest_rewards.py
(docs/plans/quest-reward-itemization/ rulings 2, 6, 10, 11, 18, 19, 24) and the earlier dungeon quest rewards
(stormwind_stockade_dungeon_quests.py, uldaman_dungeon_quests.py):

- item level 60 for all five: the walkthrough's "its stock item level 60" (Lorespinner is already 60 in
  quest_rewards.lock; the quest level is 57, so quest level + 5 would be 62, which the blue cap of 60 would hold at 60
  anyway, and an epic keeps its level);
- epic, Bind on Pickup, no required level (ruling 10: the quest already gates by level), a pair of secondaries and a
  60% primary share (ruling 19);
- one choice per role, each a different slot: **Lorespinner** (dagger, Intellect, Haste / Mastery: the caster's),
  **Weaver's Slippers** (cloth boots, Spirit, Crit / Mastery: the healer's), **Webbreaker Bulwark** (shield, Strength,
  Parry / Mastery: the tank's), **Webcutter** (one-handed sword, Agility, Crit / Mastery: the Agility melee's) and
  **Strand of the Web** (cloak, Strength, Haste / Mastery: the Strength melee's). Ruling 24: no tank stat on the
  cloak, the Intellect dagger or the Spirit boots; the shield's Strength and Parry are G18 A and ruling 130 ("Strength
  and Parry, for tanks"); every healer piece is cloth.

**Lorespinner (18491) is a stock item.** Its `quest_rewards.lock` line (blue, item level 57 -> 60, the stock
Int + Spirit + Spell Power shape, Haste / Mastery with the Haste lead) was deleted and the item is declared here
instead, one owner per entry: epic at item level 60, Intellect only (ruling 130's "Intellect, for casters"; the
Spirit now belongs to the healer's slippers), Haste / Mastery (G18 A). Its key stays `qr_18491`: item_ids.lock records
`18491 qr_18491 normal base`, and a lock line is never edited (a new key on the same stock entry is refused as a
second owner). The dagger's DPS rises from the blue curve (39.46 at item level 60, one-handed) to the epic one
(43.74), +10.8%.

The four new items take the next four ids of item_ids.lock's `item_minted` block in declaration order. The files of
source/items load in alphabetical order, so this one is named `dire_maul_x_...` to sort after `dire_maul_west.py` (the
gear stage's last file) and before `gnomeregan.py`: the gear's 513 ids stay as verified (75604-76116) and these four
follow them (76117-76120). A name that sorted earlier would shift the gear's sets and West ids.
The SQL (rev_dungeon_quests_dire_maul.sql) sets the minted ids as literals and guards each reward UPDATE on the
expected item name, and lib/test_dire_maul_quest_rewards.py pins the ids against item_ids.lock once the write run has
minted them (the deploy gate: run it between the write run and db-import with DMAULQ_REQUIRE_MINTED=1).

Each new item looks like a stock item of the same slot and level range (`like=`: class, subclass, display, material,
inventory type, sheath, delay): Arachnidian Footpads, Rock Golem Bulwark, Hanzo Sword and Arachnidian Cape. The
names and the looks are placeholders until the designer says otherwise. Keys are `dmaulq_<name>`.
"""

from lib.dsl.items import item

from .ladders import QUEST_REWARD

REQUIRED_LEVEL = 0   # ruling 10
BOP = 1              # ITEM_BIND_ON_ACQUIRE
EPIC = 4
PAIR_SHARE = 6000    # ruling 19: an epic with a pair of secondaries
ILEVEL_WEB = 60      # the walkthrough: "at its stock item level 60"

# The caster's dagger: the stock Lorespinner 18491, epic. Its key is the id lock's (see the docstring).
item("qr_18491", base=18491, ladder=QUEST_REWARD, ilvl=ILEVEL_WEB, quality=EPIC, required_level=REQUIRED_LEVEL,
     primary="Intellect (Solo)", secondary="Haste/Mastery", primary_share=PAIR_SHARE, unique_equip=False)

# The healer's cloth boots (the look is Arachnidian Footpads). Spirit, Crit / Mastery.
item("dmaulq_weavers_slippers", name="Weaver's Slippers", like=14290, ilvl=ILEVEL_WEB, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary="Spirit (Solo)",
     secondary="Crit/Mastery", primary_share=PAIR_SHARE, unique_equip=False)

# The tank's shield (the look is Rock Golem Bulwark). Strength, Parry / Mastery (G18 A and ruling 130: "Strength and
# Parry, for tanks").
item("dmaulq_webbreaker_bulwark", name="Webbreaker Bulwark", like=11785, ilvl=ILEVEL_WEB, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary="Strength (Solo)",
     secondary="Parry/Mastery", primary_share=PAIR_SHARE, unique_equip=False)

# The Agility melee's one-handed sword (the look is Hanzo Sword, 1.5 s). Agility, Crit / Mastery.
item("dmaulq_webcutter", name="Webcutter", like=8190, ilvl=ILEVEL_WEB, quality=EPIC, required_level=REQUIRED_LEVEL,
     bonding=BOP, ladder=QUEST_REWARD, primary="Agility (Solo)", secondary="Crit/Mastery", primary_share=PAIR_SHARE,
     unique_equip=False)

# The Strength melee's cloak (the look is Arachnidian Cape). Strength, Haste / Mastery (ruling 24: no tank stat).
item("dmaulq_strand_of_the_web", name="Strand of the Web", like=14292, ilvl=ILEVEL_WEB, quality=EPIC,
     required_level=REQUIRED_LEVEL, bonding=BOP, ladder=QUEST_REWARD, primary="Strength (Solo)",
     secondary="Haste/Mastery", primary_share=PAIR_SHARE, unique_equip=False)
