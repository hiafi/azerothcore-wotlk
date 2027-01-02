#!/usr/bin/env python3
"""
Seeds and reports `source/items/socket_picks.lock` (lib/socket_picks.py: the format and the rulings).

    python3 apps/dbc-tools/socket_picks_lock.py           # coverage report, what a seed would append
    python3 apps/dbc-tools/socket_picks_lock.py --seed    # append the missing lines to the lock

Read-only on everything but the lock, which is append-only: a seed run never rewrites or removes a line, so hand edits
stay. Run it after a new dungeon's item list and loot module are in.

**Groups.** A group is one boss's list (the items of its `boss_loot()` / `loot_pool()` declarations); items without one
(quest rewards, crafted sets) go by source and item level. Each group is filled to half of its pieces, hand-picked
`sockets=` items included, and the rounding carries over to the next group of the same dungeon.

**Which pieces.** Never set pieces, hard mode items, trinkets or relics, nor a piece whose sockets would cost more than
MAX_COST_SHARE of its stat budget (MAX_COST_SHARE_LEVELING below item level 60), leave a stat line at 0, or put a higher
tier's stats below a lower one's. Among the rest the slot, then the role (damage and healing or tank) least covered so
far goes first, a piece that can also carry the socket on its Normal tier before one that cannot.

**Colors** (docs/Systems.md "Sockets and gems"): red on damage and healing gear, blue on tank gear; a piece with no
primary stat (jewelry) takes the color of its first secondary. A two-hander has a second socket in the color of its
first secondary. The bonus is the first secondary's rating.
"""

from __future__ import annotations

import argparse
import collections
import sys
import zlib
from dataclasses import dataclass, field
from pathlib import Path

TOOL_ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOL_ROOT))

from lib import crafting_gems_data as gems  # noqa: E402
from lib import item_emit, item_variants, socket_picks, source, spell_tables  # noqa: E402
from lib.dsl import items as items_dsl  # noqa: E402

MAX_COST_SHARE = 0.45  # from item level 60: one-handers, shields and ranged weapons have small stat budgets
MAX_COST_SHARE_LEVELING = 0.35
SLOT_NAMES = {1: "head", 2: "neck", 3: "shoulder", 5: "chest", 20: "chest", 6: "waist", 7: "legs", 8: "feet",
              9: "wrist", 10: "hands", 11: "finger", 16: "back", 14: "shield", 23: "offhand", 13: "one-hand",
              21: "one-hand", 22: "one-hand", 17: "two-hand", 15: "ranged", 25: "ranged", 26: "ranged"}
TWO_HAND = 17
TANK_STATS = {gems.DODGE, gems.PARRY, gems.BLOCK}
YELLOW_STATS = {gems.CRIT, gems.HASTE, gems.MASTERY, gems.VERSATILITY}
STAT_KEY = {stat: key for key, (stat, _enchant) in socket_picks.BONUS.items()}
LETTER = {"yellow": "Y", "blue": "B"}
HEADER = """\
# Socket picks (user rulings 2027-01-02; lib/socket_picks.py has the rules, socket_picks_lock.py seeded the lines).
#   <item key> <colors> <bonus> <normal>  # <name> -- <group>: <slot>
# <colors>: R / Y / B per socket, or = for an item with its own sockets= (then <bonus> is = too); <normal>: how many of
# them the Normal tier (or the only tier) carries. Append-only for the seeder; edit or delete lines by hand freely, but
# a deleted line may be seeded again: to keep an item without sockets, swap its line with another item's of its group.
"""


@dataclass
class Piece:
    key: str
    name: str
    group: str
    module: str
    slot: str
    inv_type: int
    tank: bool
    secondaries: list[int]
    has_primary: bool
    effect: bool
    decl: object
    tiers: list = field(default_factory=list)  # item_emit.TierRows that may carry a socket (item level 35 up)
    tables: dict = None
    catalog: dict = None
    socketed: bool = False

    @property
    def order(self) -> int:
        return zlib.crc32(self.key.encode())

    def colors(self, count: int) -> str:
        first = "Y" if not self.secondaries or self.secondaries[0] in YELLOW_STATS else "B"
        lead = "B" if self.tank else ("R" if self.has_primary else first)
        return (lead + first)[:count]

    @property
    def bonus(self) -> str:
        for stat in self.secondaries:
            if stat in STAT_KEY:
                return STAT_KEY[stat]
        return "parry" if self.tank else "haste"

    def _stats(self, rows, count: int):
        row = dict(rows.row)
        for n in range(1, 4):
            row[f"socketColor_{n}"] = 2 if n <= count else 0
        breakdown = item_emit._breakdown(row, {"entry": rows.tier.entry, **rows.tier.itemization}, self.tables,
                                         self.catalog)
        return breakdown, {a["stat_type"]: a["rounded"] for a in breakdown["allocations"]}

    def fits(self, rows, count: int) -> bool:
        if count == 0:
            return True
        share = MAX_COST_SHARE if rows.tier.ilvl >= socket_picks.FULL_BONUS_ILVL else MAX_COST_SHARE_LEVELING
        plain, before = self._stats(rows, 0)
        socketed, after = self._stats(rows, count)
        cost_row = self.tables["item_weapon_dps_cost"].get((1,)) or {"cost": 1.0}
        stat_budget = plain["budget"] - plain["dps_delta"] * cost_row["cost"]  # a weapon's extra DPS comes off first
        if stat_budget <= 0 or socketed["socket_budget_cost"] > share * stat_budget:
            return False
        if self.decl.free_dps:
            # `_free_dps_mult` raises budget_mult to fund the socket too, and the DSL holds it to 2.
            scale = (plain["curve_budget"] * plain["slot_mult"] * plain["quality_mult"] * plain["set_discount"])
            if plain["budget_mult"] + (socketed["socket_budget_cost"] + 1) / scale > 2:
                return False
        return all(after.get(stat, 0) > 0 for stat, value in before.items() if value > 0)

    def split(self) -> tuple[list, list]:
        """(the Normal tier's rows, the rows of the tiers above it)."""
        return ([t for t in self.tiers if t.tier.number == 0], [t for t in self.tiers if t.tier.number > 0])

    def counts(self, want: int) -> tuple[int, int]:
        """(sockets on the tiers above Normal, sockets on the Normal tier) the piece can carry, `want` at most."""
        normal, higher = self.split()
        for count in range(want, 0, -1):
            if not all(self.fits(rows, count) for rows in higher):
                continue
            low = next((n for n in range(count, 0, -1) if normal and all(self.fits(r, n) for r in normal)), 0)
            if not higher:
                return low, low
            if not normal:
                return count, 0
            # Heroic must not read below Normal: give up the Normal socket never, the Heroic pick if it drops a stat.
            _, normal_stats = self._stats(normal[0], low)
            _, heroic_stats = self._stats(higher[0], count)
            if all(heroic_stats.get(stat, 0) >= value for stat, value in normal_stats.items()):
                return count, low
        return 0, 0


def load():
    ids_cfg = source.load_ids(TOOL_ROOT / "source" / "ids.yaml")
    rows = spell_tables.load_live_item_template_rows()
    merged = items_dsl.load_items_dir(TOOL_ROOT / "source" / "items", ids_cfg=ids_cfg,
                                      live_data=spell_tables.dsl_live_data({}, rows))
    expansion = item_variants.expand(merged["item_declarations"], ids_cfg=ids_cfg, live_rows=rows,
                                     columns=spell_tables.ITEM_TEMPLATE_COLUMNS, socket_picks_text="")
    if expansion.errors:
        raise SystemExit("\n".join(expansion.errors[:20]))
    emission = item_emit.build(expansion)
    return merged, expansion, emission


def pieces(merged, expansion, emission) -> list[Piece]:
    boss = {}
    for entry in merged["loot_declarations"]:
        decl = entry["_decl"]
        for key in decl.items:
            boss.setdefault(key, f"{entry['_source_file']}:{decl.lootid or decl.reference}" if "_source_file" in entry
                            else str(decl.lootid or decl.reference))
    in_set = {key for entry in merged["item_set_declarations"] if entry["id"][0] == "set"
              for key in entry["_decl"].items}
    by_entry = emission.by_entry()
    out = []
    for item in expansion.items:
        decl = item.decl
        slot = SLOT_NAMES.get(item.inventory_type)
        rows = [by_entry[t.entry] for t in item.tiers]
        if slot is None or "hard_mode" in decl.ladder.name or decl.key in in_set:
            continue
        if any(int(r.row.get("itemset") or 0) for r in rows):
            continue
        rows = [r for r in rows if r.tier.ilvl >= socket_picks.MIN_SOCKET_ILVL]
        if not rows:
            continue
        allocations = rows[-1].breakdown["allocations"]
        secondaries = [a["stat_type"] for a in allocations if not a["is_primary"]]
        module = decl.key.split("_")[0]
        group = boss.get(decl.key)
        if group is None:
            level = rows[0].tier.ilvl
            group = f"{module} ilvl {level if module == 'craft' else level // 5 * 5}"
        out.append(Piece(
            key=decl.key, name=str(rows[-1].row["name"]), group=group, module=module, slot=slot,
            inv_type=item.inventory_type,
            tank=bool(TANK_STATS & set(secondaries)) or decl.extra_stamina > 0 or decl.weapon_role == "tank",
            secondaries=secondaries, has_primary=any(a["is_primary"] for a in allocations),
            effect=any(int(rows[-1].row.get(f"spellid_{n}") or 0) for n in range(1, 6)), decl=decl, tiers=rows,
            tables=expansion.tables, catalog=expansion.catalog, socketed=bool(decl.sockets),
        ))
    return out


def seed(all_pieces: list[Piece], locked: dict) -> list[str]:
    """The lines to append."""
    lines = []
    total, done = collections.Counter(), collections.Counter()  # coverage so far by (module, slot) and by role
    carry = collections.Counter()
    groups = collections.defaultdict(list)
    for piece in all_pieces:
        piece.socketed = piece.socketed or piece.key in locked
        groups[(piece.module, piece.group)].append(piece)
    for (module, group), members in groups.items():
        for piece in members:
            _count(piece, total, done)
            if piece.decl.sockets and piece.key not in locked:
                # A hand-picked piece: only its Normal tier is open, when the ladder leaves it out.
                normal, _ = piece.split()
                if normal and not any(r.tier.sockets for r in normal):
                    low = next((n for n in range(len(piece.decl.sockets), 0, -1) if piece.fits(normal[0], n)), 0)
                    if low:
                        lines.append(f"{piece.key} = = {low}  # {piece.name} -- {group}: {piece.slot}")
        want = len(members) / 2 + carry[module]
        need = max(0, int(want + 0.5) - sum(p.socketed for p in members))
        options = {}
        for piece in members:
            if not piece.socketed:
                counts = piece.counts(2 if piece.inv_type == TWO_HAND else 1)
                if counts[0]:
                    options[piece.key] = (piece, counts)
        for _ in range(need):
            if not options:
                break
            piece, (count, low) = min(options.values(), key=lambda o: _score(o, total, done))
            del options[piece.key]
            piece.socketed = True
            _cover(piece, done)
            lines.append(f"{piece.key} {piece.colors(count)} {piece.bonus} {low}"
                         f"  # {piece.name} -- {group}: {piece.slot}")
        carry[module] = max(-1.0, min(1.0, want - sum(p.socketed for p in members)))
    return lines


def _keys(piece: Piece):
    return (piece.slot, (piece.module, piece.slot), ("role", piece.module, piece.tank))


def _count(piece: Piece, total, done) -> None:
    for key in _keys(piece):
        total[key] += 1
    if piece.socketed:
        _cover(piece, done)


def _cover(piece: Piece, done) -> None:
    for key in _keys(piece):
        done[key] += 1


def _score(option, total, done):
    piece, (_count_, low) = option
    slot, module_slot, role = (done[k] / total[k] for k in _keys(piece))
    normal, _ = piece.split()
    return (0.5 * bool(normal and not low) + 0.25 * piece.effect + slot + module_slot + 0.5 * role, piece.order)


def report(all_pieces: list[Piece], picks: dict) -> list[str]:
    out = []
    tiers, slots, colors = (collections.defaultdict(lambda: [0, 0]) for _ in range(3))
    for piece in all_pieces:
        pick = picks.get(piece.key)
        for rows in piece.tiers:
            if pick is not None:
                count = len(pick.tier_sockets(piece.decl, rows.tier.number, rows.tier.ilvl)[0])
            else:
                count = len(piece.decl.sockets or ()) if rows.tier.sockets else 0
            band = ("35-44" if rows.tier.ilvl < 45 else "45-59" if rows.tier.ilvl < 60 else "60-65"
                    if rows.tier.ilvl < 66 else "66 up")
            tiers[band][0] += 1
            tiers[band][1] += bool(count)
            if rows is piece.tiers[-1]:
                slots[piece.slot][0] += 1
                slots[piece.slot][1] += bool(count)
                tiers[f"module {piece.module}"][0] += 1
                tiers[f"module {piece.module}"][1] += bool(count)
    for name, table in (("standalone pieces by item level / source", tiers), ("top tier by slot", slots)):
        out.append(f"{name}:")
        out += [f"  {key:<16}{done:>5} / {total:<5} {100 * done / total:.0f}%"
                for key, (total, done) in sorted(table.items())]
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--seed", action="store_true", help="append the missing lines to the lock")
    args = parser.parse_args(argv)
    path = socket_picks.LOCK_PATH
    text = path.read_text(encoding="utf-8") if path.is_file() else HEADER
    merged, expansion, emission = load()
    if emission.errors:
        print("\n".join(emission.errors[:20]))
        return 1
    found = pieces(merged, expansion, emission)
    lines = seed(found, socket_picks.parse_lock(text))
    new_text = text + "".join(line + "\n" for line in lines)
    print("\n".join(report(found, socket_picks.parse_lock(new_text))))
    print(f"{len(lines)} line(s) {'appended' if args.seed else 'to append (run with --seed)'}")
    if args.seed and lines:
        path.write_text(new_text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
