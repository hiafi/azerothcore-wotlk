"""
Loot ladders for dungeon items (item variants plan v2, sections 3 and 8, stage IV5).

A ladder is the tiers one item climbs. The first tier of a ladder takes the item's own level: the stock row of a
`base=` item, or the `ilvl=` / `quality=` / `required_level=` of a new one. Every other tier gives all three.
Tier names are the lock file's tier column (`item_ids.lock`): a shipped name never changes. Labels are the green
tooltip line under the item name; the Heroic tier carries the stock Heroic flag (0x8), which the client prints
itself, so it has no label table entry.

Tier item levels (user ruling 2026-11-06): the vanilla dungeon ladder is Normal at the item's stock level (Rare),
Heroic 66 (Epic), then three empowered steps at 76, 86 and 96. Hard mode items are a separate list with their own
ladder one half step above: 71, 81, 91, 101. The empowered tiers are minted now, not deferred (decision 3); their loot
wiring belongs to the empowered stage (dungeon-difficulties E4/E5).

"Chthonic" spelling confirmed by the user 2026-11-06. Normal tiers carry no sockets (user 2026-11-06)
except what source/items/socket_picks.lock gives them from item level 35 up (user 2027-01-02, lib/socket_picks.py).

`step=` is each tier's `item_budget_variant.tier` (R1 N1), the same number for the same step on every ladder:
0 Normal, 1 Heroic, 2 / 3 / 4 the Molten / Draconic / Chthonic Empowered tiers. The hard mode ladder starts at Heroic,
so its steps are 1-4 too, and the empowered module (E5) looks both ladders up as (base entry, step).
"""

from lib.dsl.items import Quality, ladder, tier

REQUIRED_LEVEL = 60  # every Heroic and Empowered tier needs level 60 (the dungeon is a level 60 heroic)
HARD_MODE_SUFFIX = " Hard Mode"

EPIC = Quality.EPIC
HM = HARD_MODE_SUFFIX

# Effect scaling (IV10 per-tier copies, wave 1 integration 2026-11-06; user intent: effects scale with item level like the
# item's stats): a `scale="budget"` effect's declared numbers are the Heroic tier's (66 Epic). The Normal tier, at each
# item's own stock level, gets a copy scaled down by budget(normal) / budget(66), the empowered tiers copies scaled up.
VANILLA_DUNGEON = ladder(
    "vanilla_dungeon",
    effect_reference="heroic",
    # Normal: the dungeon at its stock level range. Level, quality (Rare) and required level are the item's own.
    normal=tier(step=0, label="Normal", sockets=False),  # user 2026-11-06: sockets from heroic up
    heroic=tier(step=1, ilvl=66, quality=EPIC, required_level=REQUIRED_LEVEL, heroic_flag=True, label="Heroic"),
    empowered_1=tier(step=2, ilvl=76, quality=EPIC, required_level=REQUIRED_LEVEL, label="Molten Empowered"),
    empowered_2=tier(step=3, ilvl=86, quality=EPIC, required_level=REQUIRED_LEVEL, label="Draconic Empowered"),
    empowered_3=tier(step=4, ilvl=96, quality=EPIC, required_level=REQUIRED_LEVEL, label="Chthonic Empowered"),
)

# Hard mode bonus list: separate items (not variants of the heroic list), no Heroic flag (decision 2), so every tier
# gets a label of its own. It starts at Heroic, so its first step is 1. Effects are declared at its 71 tier.
VANILLA_HARD_MODE = ladder(
    "vanilla_hard_mode",
    effect_reference="heroic_hm",
    heroic_hm=tier(step=1, ilvl=71, quality=EPIC, required_level=REQUIRED_LEVEL, label="Heroic" + HM),
    empowered_1_hm=tier(step=2, ilvl=81, quality=EPIC, required_level=REQUIRED_LEVEL, label="Molten Empowered" + HM),
    empowered_2_hm=tier(step=3, ilvl=91, quality=EPIC, required_level=REQUIRED_LEVEL, label="Draconic Empowered" + HM),
    empowered_3_hm=tier(step=4, ilvl=101, quality=EPIC, required_level=REQUIRED_LEVEL, label="Chthonic Empowered" + HM),
)

# Heroic-only dungeon set (scarlet-gear handoff section 1, user ruling 2026-11-19: the Zealot's family). The tokens
# drop only on heroic, so the pieces and tokens start at Heroic: VANILLA_DUNGEON's tiers from step 1 up, same names,
# levels, flag and labels, no Normal tier. Like the hard mode ladder its first tier is the variant base, so the
# empowered module looks it up as (Heroic entry, step 2-4). A normal lootid cannot drop it (lib/loot_tables.py
# own_level_tier finds no tier), which is the point.
VANILLA_HEROIC_SET = ladder(
    "vanilla_heroic_set",
    effect_reference="heroic",
    heroic=tier(step=1, ilvl=66, quality=EPIC, required_level=REQUIRED_LEVEL, heroic_flag=True, label="Heroic"),
    empowered_1=tier(step=2, ilvl=76, quality=EPIC, required_level=REQUIRED_LEVEL, label="Molten Empowered"),
    empowered_2=tier(step=3, ilvl=86, quality=EPIC, required_level=REQUIRED_LEVEL, label="Draconic Empowered"),
    empowered_3=tier(step=4, ilvl=96, quality=EPIC, required_level=REQUIRED_LEVEL, label="Chthonic Empowered"),
)

# Quest rewards (docs/plans/quest-reward-itemization/, stage QR1): one tier, the stock item itself re-leveled and
# re-statted in place (source/items/quest_rewards.py, one item(base=...) per quest_rewards.lock line). The item level,
# quality and required level are each item's own (its lock line). No tooltip line (ruling 20): label=None.
QUEST_REWARD = ladder("quest_reward", normal=tier(step=0, label=None))

# T1 world bosses (docs/plans/world-bosses-t1-gear/): Azuregos and Lord Kazzak, raid T1 normal at item level 66. One
# tier (open-world bosses have no heroic, spec ruling 46); each item passes its own level, Epic quality and required
# level. Raids have no other ladder yet. Tooltip line "Normal" (gear G2 A).
WORLD_BOSS_T1 = ladder("world_boss_t1", normal=tier(step=0, label="Normal"))

# Zul'Gurub gear (.agents/plans/zul-gurub-gear/, user rulings Z1 B, Z2 B, Z3 B 2026-12-03). T1 raid: Normal 66,
# Heroic 76, hard mode 81, all Epic. Three ladders, because the lists differ in tiers:
#   RAID_T1       the 112 list items. Each declaration passes ilvl=66 and quality Epic on its first tier (the stock
#                 row's own level and quality are replaced); Heroic is the minted 76 copy with the stock 0x8 flag. A
#                 `scale="budget"` effect is declared at the Heroic tier (76 Epic) and the Normal tier carries a copy
#                 scaled by budget(66 Epic) / budget(76 Epic), about 0.91. Sockets on both tiers (Z3 B): no
#                 `sockets=False` here.
#   RAID_T1_HARD_MODE  the 16 hard mode items, one tier at 81 Epic, label "Hard Mode" (Z2 B, not "Heroic Hard Mode").
#                 Its effects are declared flat at 81 (no scale=, no copies).
#   RAID_T1_SET   the 15 tokens now (5 slots x 3 tiers) and the 17 sets' pieces later. The tier names normal, heroic
#                 and heroic_hm equal the dungeon ladders', so a vendor prices a piece by the token of the same tier
#                 name. Tokens are Epic on every tier (they follow the piece).
# Steps follow the dungeon numbering (0 Normal, 1 Heroic, 2 the hard mode tier on the set ladder); nothing reads raid
# steps today. The label "Hard Mode" is a new string for the generated ItemTierLabels table; the client prints any.
RAID_T1 = ladder(
    "raid_t1",
    effect_reference="heroic",
    normal=tier(step=0, label="Normal"),
    heroic=tier(step=1, ilvl=76, quality=EPIC, required_level=REQUIRED_LEVEL, heroic_flag=True, label="Heroic"),
)
RAID_T1_HARD_MODE = ladder(
    "raid_t1_hard_mode",
    heroic_hm=tier(step=1, ilvl=81, quality=EPIC, required_level=REQUIRED_LEVEL, label="Hard Mode"),
)
RAID_T1_SET = ladder(
    "raid_t1_set",
    normal=tier(step=0, label="Normal"),
    heroic=tier(step=1, ilvl=76, quality=EPIC, required_level=REQUIRED_LEVEL, heroic_flag=True, label="Heroic"),
    heroic_hm=tier(step=2, ilvl=81, quality=EPIC, required_level=REQUIRED_LEVEL, label="Hard Mode"),
)
