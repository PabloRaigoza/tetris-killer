#!/usr/bin/env python3
"""Opening as a true game: with hold and K previews, can the bot FORCE its way from
the empty board into the hold-only winning region, whatever the randomizer deals?

Unlike opening.py this does not assume the first bag is visible: after every
placement the randomizer adversarially reveals one more piece (bag-legal).

usage: opening_game.py table_k0.bin K [maxdepth]
"""
import sys, itertools
from play_check import PIECES, ROWS, Table
from opening import placements, defects, win0, MAX_DEFECT

tab = Table(sys.argv[1])
K = int(sys.argv[2])
MAXD = int(sys.argv[3]) if len(sys.argv) > 3 else 6
memo = {}


def bag_left(dealt, upto):
    """pieces of the current bag not yet dealt, after the first `upto` pieces of the stream."""
    d = upto % 7
    used = 0
    for p in dealt[upto - d:upto]:
        used |= 1 << p
    return 127 & ~used  # d == 0 -> 127 (a fresh bag)


def bot_wins(grid, hold, dealt, depth):
    """dealt: tuple of all pieces dealt so far; the last K+1 are current + previews."""
    cur = dealt[len(dealt) - K - 1]
    R0 = bag_left(dealt, len(dealt) - K)        # bag as the K=0 strategy would see it
    key = (grid, hold, dealt[len(dealt) - K - 1:], bag_left(dealt, len(dealt)), R0)
    if key in memo and memo[key][0] >= depth:
        return memo[key][1]
    if win0(tab, grid, hold, cur, R0):
        memo[key] = (99, True); return True
    if depth == 0:
        return False
    Rnow = bag_left(dealt, len(dealt))
    res = False
    for place, keep in ((cur, hold), (hold, cur)):
        for g, cells in placements(grid, PIECES[place]):
            d = defects(g)
            if d is None or d > MAX_DEFECT or max(y for x, y in cells) > 6:
                continue
            if all(bot_wins(g, keep, dealt + (r,), depth - 1) for r in range(7) if Rnow >> r & 1):
                res = True; break
        if res or cur == hold:
            break
    memo[key] = (depth if not res else 99, res)
    return res


lost = []
starts = list(itertools.permutations(range(7), K + 2))
for st in starts:
    ok = False
    for depth in range(0, MAXD + 1):
        if bot_wins(tuple([0] * ROWS), st[0], st, depth):
            ok = True; break
    if not ok:
        lost.append("".join(PIECES[p] for p in st))
print(f"hold + {K} previews: {len(starts) - len(lost)} / {len(starts)} opening deals are forced wins "
      f"(search depth {MAXD})")
if lost:
    print("not won:", lost[:40])
