"""
Socket picks (user rulings 2027-01-02): which `item()` gear carries sockets on top of the hand-picked `sockets=` ones.

Rulings: about half of each boss's standalone (non-set) pieces carry a socket; sockets start at item level 35 (they
started at Heroic before); armor, jewelry and weapons may carry one, trinkets and relics never; set pieces and hard mode
items stay as declared. Every pick is a line of `source/items/socket_picks.lock`, seeded by `socket_picks_lock.py`:

    <item key> <colors> <bonus> <normal>  # <name> -- <why>

- `<colors>`: one letter per socket, R / Y / B, or `=` for an item whose declaration has `sockets=` already (the line
  then only says what its Normal tier carries).
- `<bonus>`: the socket bonus stat (a `BONUS` key), or `=` with `=` colors.
- `<normal>`: how many of the sockets (the first ones) the ladder's step 0 tier carries, 0 for none. It overrides
  `tier(sockets=False)`; a one-tier ladder (quest rewards, crafted sets) is its step 0 tier. Every tier above step 0
  carries all of them.

The socket bonus is +4 from item level 60 and +2 below it (LEVELING_BONUS): bonuses are not priced into the budget, and
a free +4 is a quarter of an item level 35 piece's stats.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path

from . import crafting_gems_data as gems
from .dsl.items import Socket

LOCK_PATH = Path(__file__).resolve().parents[1] / "source" / "items" / "socket_picks.lock"

MIN_SOCKET_ILVL = 35
FULL_BONUS_ILVL = 60  # item_gem_value_curve and the gems step here too: a socket is worth 4 points below, 8 from it
DECLARED = "="
COLORS = {"R": int(Socket.RED), "Y": int(Socket.YELLOW), "B": int(Socket.BLUE)}


def _custom_bonus(stat: int) -> int:
    return gems.SOCKET_BONUS_ENCHANT + gems.SOCKET_BONUS_STATS.index(stat)


# Stat name -> (ITEM_MOD, the +4 bonus enchant): stock rows where stock has one, else crafting rework C5's.
BONUS = {
    "crit": (gems.CRIT, 2874), "haste": (gems.HASTE, 3267), "dodge": (gems.DODGE, 2871), "parry": (gems.PARRY, 3359),
    "block": (gems.BLOCK, 2972), "mastery": (gems.MASTERY, _custom_bonus(gems.MASTERY)),
    "versatility": (gems.VERSATILITY, _custom_bonus(gems.VERSATILITY)),
    "cooldown_haste": (gems.COOLDOWN_HASTE, _custom_bonus(gems.COOLDOWN_HASTE)),
    "proc_chance": (gems.PROC_CHANCE, _custom_bonus(gems.PROC_CHANCE)),
}
# The +4 enchant -> the +2 one of the same stat.
LEVELING_BONUS = {enchant: gems.LEVELING_SOCKET_BONUS_ENCHANT + gems.LEVELING_SOCKET_BONUS_STATS.index(stat)
                  for stat, enchant in BONUS.values()}


class SocketPickError(ValueError):
    pass


@dataclass(frozen=True)
class SocketPick:
    key: str
    colors: tuple[int, ...] | None  # None: the declaration's own sockets=
    bonus: int | None  # the +4 enchant; None: the declaration's own socket_bonus=
    normal: int

    def tier_sockets(self, decl, step: int, ilvl: int) -> tuple[tuple[int, ...], int | None]:
        """(socket colors, bonus enchant) of `decl`'s tier."""
        colors = self.colors if self.colors is not None else tuple(decl.sockets or ())
        bonus = self.bonus if self.colors is not None else decl.socket_bonus
        if step == 0:
            colors = colors[:self.normal]
        if not colors:
            return (), None
        if ilvl < FULL_BONUS_ILVL and bonus:
            bonus = LEVELING_BONUS.get(bonus, bonus)
        return colors, bonus


def parse_lock(text: str) -> dict[str, SocketPick]:
    out: dict[str, SocketPick] = {}
    for number, raw in enumerate(text.splitlines(), 1):
        fields = raw.split("#", 1)[0].split()
        if not fields:
            continue
        where = f"{LOCK_PATH.name} line {number}"
        if len(fields) != 4:
            raise SocketPickError(f"{where}: expected <key> <colors> <bonus> <normal>, got {raw!r}")
        key, letters, stat, normal = fields
        if key in out:
            raise SocketPickError(f"{where}: {key!r} is listed twice")
        if not normal.isdigit() or int(normal) > 3:
            raise SocketPickError(f"{where}: normal count {normal!r} must be 0-3")
        if letters == DECLARED or stat == DECLARED:
            if letters != stat:
                raise SocketPickError(f"{where}: `=` stands for both the colors and the bonus")
            out[key] = SocketPick(key, None, None, int(normal))
            continue
        if not set(letters) <= set(COLORS) or len(letters) > 3:
            raise SocketPickError(f"{where}: colors {letters!r} must be 1-3 letters of {'/'.join(COLORS)}")
        if stat not in BONUS:
            raise SocketPickError(f"{where}: bonus {stat!r} must be one of {', '.join(BONUS)}")
        if int(normal) > len(letters):
            raise SocketPickError(f"{where}: {normal} sockets on the Normal tier, but the item has {len(letters)}")
        out[key] = SocketPick(key, tuple(COLORS[c] for c in letters), BONUS[stat][1], int(normal))
    return out


def problem(pick: SocketPick, decl) -> str | None:
    """Why `pick` does not fit its declaration, or None."""
    if pick.colors is None:
        if not decl.sockets:
            return "its socket pick is `=`, but the declaration has no sockets="
        if pick.normal > len(decl.sockets):
            return f"its socket pick puts {pick.normal} sockets on the Normal tier, more than the declaration has"
    elif decl.sockets is not None:
        return "it has both sockets= and a socket pick with colors; keep one"
    return None
