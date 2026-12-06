"""
The Zul'Gurub tier set tokens (the gear stage of the Zul'Gurub build; designer source docs/dungeons/zul-gurub-rework.md
## Loot "Approved list" rulings 150, 151, 157, 158 and 161, docs/dungeons/raid-sets-t1.md; user rulings Z11 A and Z12 A
2026-12-03): five tokens, one per slot, each in a Normal, a Heroic and a Hard Mode tier, fifteen item_template rows.

Which slot (the T1 sets' head, chest, hands and feet drop in Molten Core; Zul'Gurub holds wrist, waist, shoulders and
legs, ruling 157, and the Zandalar jewelry's neck, ruling 161):

    Wristband of the Gurubashi     wrist      Jeklik   entries 70630-70632   costs 3092-3094   look 22369
    Waistcord of the Gurubashi     waist      Venoxis  entries 70633-70635   costs 3095-3097   look 22370
    Mantle of the Gurubashi        shoulders  Mar'li   entries 70636-70638   costs 3098-3100   look 29762
    Legwraps of the Gurubashi      legs       Thekal   entries 70639-70641   costs 3101-3103   look 22366
    Pendant of the Zandalar Tribe  neck       Arlokk   entries 70642-70644   costs 3104-3106   look 19787

Each triple is (Normal, Heroic, Hard Mode). Entries sit in the `item_set_token` block (ids.yaml, widened to 70699 by
the gear stage's WP-0: 70600-70603, 70610 and 70620-70623 are items.csv rows inside the block, not tokens) and the
costs in `item_extended_cost` (3000-3199, live ends at 3091). The boss a token drops from is the build's loot work
(L-1 and L-2: the Normal token on a normal kill, the Heroic one on a heroic kill, the Hard Mode one on a hard mode
kill, an extra entry on the priest's list).

**One token of a tier buys the piece of that tier in its slot** (the vendor matches the tier name on both ladders:
`RAID_T1_SET`'s `normal`, `heroic`, `heroic_hm` are the dungeon ladders' names), so the tokens drop and wait in bags
until the tier sets build writes the 17 sets, their pieces and the vendors (outside this stage). No class
restriction: `AllowableClass` and `AllowableRace` are forced to -1 and the bought piece carries the class check.

**Quality: Epic on every tier** (Z11 A said "Rare then Epic" because a token follows its piece; with Z1 B the piece is
Epic on every tier, so the token is too; a confirm question for the user). Item levels 66, 76, 81; required level 60;
Bind on Pickup, stack 1, copied from the look donor (a stock class 15 token: the Desecrated family; the neck takes the
Zandalar enchant item 19787's look). The donors are free: none is another declaration's `like=`; Haunted, Molten and
Zealot's took 22354, 22361 and 22368, so the shoulders use the T4 token 29762. The Normal and Hard Mode tiers each
write a tier label row (10 lines), Heroic takes the flag.

**Neck token** (Z12 A): `lib/dsl/sets.py` `ARMOR_SLOTS` has `2: "neck"` (WP-0), so a neck token and, later, a neck
piece of the Zandalar jewelry are accepted.
"""

from lib.dsl.items import Quality
from lib.dsl.sets import set_token

from .ladders import RAID_T1_SET

EPIC = Quality.EPIC  # every tier: the token follows its piece, and the piece is Epic on all three tiers (Z1 B)
ILVL = 66  # the Normal tier (T1 raid Normal); the ladder sets 76 and 81
REQUIRED_LEVEL = 60

TOKEN_DESCRIPTION = "Turn it in at a tier set quartermaster for the matching piece of any T1 set."
# The neck is not a piece of a T1 set but of the Zandalar jewelry (ruling 161), which the tier set quartermasters sell
# as well (raid-sets-t1.md): the handoff's description names a "T1 set", so the neck's reads "Zandalar" (a designer
# question in the stage report, built as default).
NECK_DESCRIPTION = "Turn it in at a tier set quartermaster for the matching Zandalar neck."

# Slot order (entries and costs run slot-major over the tiers): (slot key, name, InventoryType, stock token look, text).
SLOTS = (
    ("wrist", "Wristband of the Gurubashi", 9, 22369, TOKEN_DESCRIPTION),  # Desecrated Bindings
    ("waist", "Waistcord of the Gurubashi", 6, 22370, TOKEN_DESCRIPTION),  # Desecrated Belt
    ("shoulders", "Mantle of the Gurubashi", 3, 29762, TOKEN_DESCRIPTION),  # Pauldrons of the Fallen Hero
    ("legs", "Legwraps of the Gurubashi", 7, 22366, TOKEN_DESCRIPTION),  # Desecrated Leggings
    ("neck", "Pendant of the Zandalar Tribe", 2, 19787, NECK_DESCRIPTION),  # Presence of Sight
)
TOKEN_KEYS = tuple(f"zg_token_{slot[0]}" for slot in SLOTS)
TOKEN_ENTRY_BASE = 70630
TOKEN_COST_BASE = 3092

_TIERS = tuple(t.name for t in RAID_T1_SET.tiers)  # normal, heroic, heroic_hm

for _i, (_slot, _name, _inv_type, _look, _text) in enumerate(SLOTS):
    set_token(
        f"zg_token_{_slot}", name=_name, slots=(_inv_type,), ladder=RAID_T1_SET, like=_look, ilvl=ILVL, quality=EPIC,
        required_level=REQUIRED_LEVEL, description=_text,
        entries={t: TOKEN_ENTRY_BASE + len(_TIERS) * _i + n for n, t in enumerate(_TIERS)},
        costs={t: TOKEN_COST_BASE + len(_TIERS) * _i + n for n, t in enumerate(_TIERS)},
    )
