"""
The Molten Core tier set tokens (the gear stage of the Molten Core build; designer source
docs/dungeons/molten-core-rework.md ## Loot "Approved list" ruling 102, docs/dungeons/raid-sets-t1.md; gear rulings G2,
G3, G14, G18): four tokens, one per slot, each in a Normal, a Heroic and a Hard Mode tier, twelve item_template rows.
The Zul'Gurub tokens (zul_gurub_tokens.py) are the precedent: same ladder, same shape.

Which slot (the T1 sets' head, chest, hands and feet drop in Molten Core; Zul'Gurub holds the other four, ruling 157):

    Helm of the Firelord        head   Garr      entries 70645-70647   costs 3107-3109   look 29760
    Chestguard of the Firelord  chest  Golemagg  entries 70648-70650   costs 3110-3112   look 30237
    Gauntlets of the Firelord   hands  Gehennas  entries 70651-70653   costs 3113-3115   look 22371
    Sabatons of the Firelord    feet   Shazzrah  entries 70654-70656   costs 3116-3118   look 22372

Each triple is (Normal, Heroic, Hard Mode). Entries sit in the `item_set_token` block (ids.yaml, 70500-70699) and the
costs in `item_extended_cost` (3000-3199). The names are G14 A (the designer names none; "of the Firelord" after the
Cinder of the Firelord and the Cache of the Firelord). The boss a token drops from is the build's loot work (ruling
102: head on Garr, chest on Golemagg, hands on Gehennas, feet on Shazzrah, as an extra entry on that boss's list; the
Hard Mode token is bought for 30 embers, cost 3120 in molten_core_vendor.py, no vendor row until the sets exist).

**One token of a tier buys the piece of that tier in its slot** (the vendor matches the tier name on both ladders:
`RAID_T1_SET`'s `normal`, `heroic`, `heroic_hm` are the dungeon ladders' names), so the tokens drop and wait in bags
until the tier sets build writes the sets, their pieces and the vendors (outside this stage). The costs here are those
piece prices (one token each), not ember prices. No class restriction: `AllowableClass` and `AllowableRace` are forced
to -1 and the bought piece carries the class check. Every spell column is zero (`lib/dsl/sets.py` forces it: a token
never copies its donor's Use).

**Quality: Epic on every tier** (the token follows its piece, which is Epic on all three tiers; G1, Zul'Gurub Z11 A
with Z1 B). Item levels 66, 76, 81; required level 60; Bind on Pickup, stack 1, copied from the look donor (a stock
class 15 token). The donors (GEAR-FACTS 8.1, rechecked 2026-12-22) are free: none is another declaration's `like=`,
none a crafting look donor, none named in an unbuilt design; Haunted, Molten and Zealot's took the Desecrated pieces
22354, 22361 and 22368. The Normal and Hard Mode tiers each write a tier label row (8 lines), Heroic takes the flag.
"""

from lib.dsl.items import Quality
from lib.dsl.sets import set_token

from .ladders import RAID_T1_SET

EPIC = Quality.EPIC  # every tier: the token follows its piece, and the piece is Epic on all three tiers (G1)
ILVL = 66  # the Normal tier (T1 raid Normal); the ladder sets 76 and 81
REQUIRED_LEVEL = 60

TOKEN_DESCRIPTION = "Turn it in at a tier set quartermaster for the matching piece of any T1 set."

# Slot order (entries and costs run slot-major over the tiers): (slot key, name, InventoryTypes, stock token look).
SLOTS = (
    ("head", "Helm of the Firelord", (1,), 29760),  # Helm of the Fallen Champion
    ("chest", "Chestguard of the Firelord", (5, 20), 30237),  # Chestguard of the Vanquished Defender
    ("hands", "Gauntlets of the Firelord", (10,), 22371),  # Desecrated Gloves
    ("feet", "Sabatons of the Firelord", (8,), 22372),  # Desecrated Sandals
)
TOKEN_KEYS = tuple(f"mc_token_{slot[0]}" for slot in SLOTS)
TOKEN_ENTRY_BASE = 70645
TOKEN_COST_BASE = 3107

_TIERS = tuple(t.name for t in RAID_T1_SET.tiers)  # normal, heroic, heroic_hm

for _i, (_slot, _name, _inv_types, _look) in enumerate(SLOTS):
    set_token(
        f"mc_token_{_slot}", name=_name, slots=_inv_types, ladder=RAID_T1_SET, like=_look, ilvl=ILVL, quality=EPIC,
        required_level=REQUIRED_LEVEL, description=TOKEN_DESCRIPTION,
        entries={t: TOKEN_ENTRY_BASE + len(_TIERS) * _i + n for n, t in enumerate(_TIERS)},
        costs={t: TOKEN_COST_BASE + len(_TIERS) * _i + n for n, t in enumerate(_TIERS)},
    )
