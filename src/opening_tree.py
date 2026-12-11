#!/usr/bin/env python3
"""Extract the explicit opening strategy: every position the bot can face from the empty
board (hold, 0 previews, all bag-legal deals) until it is inside the table's winning region.
Writes the entry states (leaves) for the forward-closure program.
usage: opening_tree.py table_k0.bin leaves.txt tree.json"""
import sys, json, itertools
from play_check import PIECES, ROWS, Table, clean_heights
from opening import win0
from bot import Bot, bag_left, OPENING_DEPTH

tab = Table(sys.argv[1]); bot = Bot(tab)
leaves = set(); nodes = {}
def walk(grid, hold, dealt):
    cur = dealt[-1]; R = bag_left(dealt)
    key = (grid, hold, cur, R)
    if key in nodes: return
    if win0(tab, grid, hold, cur, R):
        hs = clean_heights(grid)
        leaves.add((tuple(hs), min(hold, cur), max(hold, cur), R)); nodes[key] = None; return
    mv = None
    for d in range(1, OPENING_DEPTH + 1):
        mv = bot.opening_move(grid, hold, dealt, d)
        if mv: break
    assert mv, "opening not forced"
    g, _, keep = mv
    nodes[key] = (g, keep)
    for r in range(7):
        if R >> r & 1: walk(g, keep, dealt + (r,))
for a, b in itertools.permutations(range(7), 2):
    walk(tuple([0] * ROWS), a, (a, b))
inner = {k: v for k, v in nodes.items() if v}
print(f"opening: {len(inner)} positions before entering the region, {len(leaves)} distinct entry states")
with open(sys.argv[2], "w") as f:
    for hs, a, b, R in sorted(leaves):
        f.write(" ".join(map(str, hs)) + f" {a} {b} {R}\n")
json.dump([dict(grid=[r for r in k[0] if r], hold=PIECES[k[1]], cur=PIECES[k[2]], bag=k[3],
                after=[r for r in v[0] if r], keep=PIECES[v[1]]) for k, v in inner.items()],
          open(sys.argv[3], "w"))
