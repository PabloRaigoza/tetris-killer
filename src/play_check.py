#!/usr/bin/env python3
"""Independent replay of a solver table on a real 10x20 cell grid.

Shares no code with solver.cpp. Pieces are cell sets rotated programmatically,
placement is a physical hard drop, line clears are detected on the grid.
The player only consults the table to choose among physically generated moves.

usage: play_check.py table.bin [pieces] [seed]
"""
import sys, random
import numpy as np

PIECES = "IOTSZJL"
BASE = {  # (x, y) cells, y up
    "I": [(0, 0), (1, 0), (2, 0), (3, 0)],
    "O": [(0, 0), (1, 0), (0, 1), (1, 1)],
    "T": [(0, 0), (1, 0), (2, 0), (1, 1)],
    "S": [(0, 0), (1, 0), (1, 1), (2, 1)],
    "Z": [(0, 1), (1, 1), (1, 0), (2, 0)],
    "J": [(0, 0), (1, 0), (2, 0), (0, 1)],
    "L": [(0, 0), (1, 0), (2, 0), (2, 1)],
}


def rotations(cells):
    out, cur = [], cells
    for _ in range(4):
        mx = min(x for x, y in cur); my = min(y for x, y in cur)
        norm = tuple(sorted((x - mx, y - my) for x, y in cur))
        if norm not in out:
            out.append(norm)
        cur = [(y, -x) for x, y in cur]
    return out


ROT = {p: rotations(c) for p, c in BASE.items()}
WIDTH, ROWS = 10, 24


def load(path):
    with open(path, "rb") as f:
        K, H, D, W = np.fromfile(f, dtype=np.int32, count=4)
        N = int(np.fromfile(f, dtype=np.uint64, count=1)[0])
        off = f.tell()
    surf = np.memmap(path, dtype=np.uint8, mode="r", offset=off, shape=(N, 9))
    A = np.memmap(path, dtype=np.uint64, mode="r", offset=off + 9 * N, shape=(N, int(W)))
    key = np.zeros(N, dtype=np.uint64)
    for i in range(9):
        key = (key << np.uint64(4)) | surf[:, i].astype(np.uint64)
    assert np.all(key[1:] > key[:-1])
    return int(K), int(H), int(D), key, A


def drops(grid, piece):
    """All physical hard-drop results: yields (new_grid, lines_cleared)."""
    for cells in ROT[piece]:
        w = max(x for x, y in cells) + 1
        for x0 in range(WIDTH - w + 1):
            y0 = ROWS - 4
            def fits(yy):
                return all(yy + y >= 0 and not (grid[yy + y] >> (x0 + x)) & 1 for x, y in cells)
            if not fits(y0):
                continue
            while fits(y0 - 1):
                y0 -= 1
            g = list(grid)
            for x, y in cells:
                g[y0 + y] |= 1 << (x0 + x)
            full = (1 << WIDTH) - 1
            kept = [r for r in g if r != full]
            n = len(g) - len(kept)
            yield tuple(kept + [0] * n), n


def clean_heights(grid):
    """Heights of columns 0..8 if the board is hole-free with an empty well, else None."""
    hs = []
    for c in range(9):
        h = 0
        while h < ROWS and (grid[h] >> c) & 1:
            h += 1
        if any((grid[r] >> c) & 1 for r in range(h, ROWS)):
            return None
        hs.append(h)
    if any((grid[r] >> 9) & 1 for r in range(ROWS)):
        return None
    return hs


class Table:
    def __init__(self, path):
        self.K, self.H, self.D, self.key, self.A = load(path)

    def bit(self, hs, hold, queue, R):
        if max(hs) > self.H:
            return False
        k = 0
        for h in hs:
            k = (k << 4) | h
        i = int(np.searchsorted(self.key, np.uint64(k)))
        if i >= len(self.key) or int(self.key[i]) != k:
            return False
        idx = hold
        for q in queue:
            idx = idx * 7 + q
        idx = idx * 128 + R
        return bool((int(self.A[i, idx >> 6]) >> (idx & 63)) & 1)


def bag_stream(rng):
    while True:
        b = list(range(7)); rng.shuffle(b)
        for p in b:
            yield p


def play(tab, npieces, seed):
    rng = random.Random(seed)
    K = tab.K
    stats = dict(pieces=0, tetrises=0, other_clears=0, max_h=0, games=0, bad_starts=0)
    while stats["pieces"] < npieces:
        stream = bag_stream(rng)
        dealt = 0
        def deal():
            nonlocal dealt
            p = next(stream); dealt += 1
            return p
        seen_in_bag = lambda: dealt % 7
        grid = tuple([0] * ROWS)
        hold = deal()
        queue = [deal() for _ in range(K + 1)]  # queue[0] = current
        bagpieces = [hold] + queue
        def R_now(history):
            d = len(history) % 7
            used = 0
            for p in history[len(history) - d:]:
                used |= 1 << p
            return 127 & ~used
        history = list(bagpieces)
        # the opening must itself be a winning table entry (after the reveal that filled the queue)
        stats["games"] += 1
        alive = True
        placed = 0
        while alive and stats["pieces"] < npieces:
            R = R_now(history)
            cur = queue[0]
            rest = queue[1:]
            choice = None
            for place, keep in ((cur, hold), (hold, cur)):
                for g, n in drops(grid, PIECES[place]):
                    if n not in (0, 4):
                        continue
                    hs = clean_heights(g)
                    if hs is None:
                        continue
                    if tab.bit(hs, keep, rest, R):
                        choice = (g, n, keep); break
                if choice:
                    break
            if choice is None:
                if placed == 0:
                    stats["bad_starts"] += 1
                    alive = False
                    break
                print("STUCK: table said winning but no move found", file=sys.stderr)
                print(grid, hold, queue, R, file=sys.stderr)
                sys.exit(1)
            grid, n, hold = choice
            stats["pieces"] += 1
            placed += 1
            if n == 4:
                stats["tetrises"] += 1
            hs = clean_heights(grid)
            stats["max_h"] = max(stats["max_h"], max(hs))
            nxt = deal(); history.append(nxt)
            queue = rest + [nxt]
    return stats


if __name__ == "__main__":
    path = sys.argv[1]
    n = int(sys.argv[2]) if len(sys.argv) > 2 else 200000
    seed = int(sys.argv[3]) if len(sys.argv) > 3 else 1
    tab = Table(path)
    print(f"table K={tab.K} H={tab.H} D={tab.D} surfaces={len(tab.key)}")
    st = play(tab, n, seed)
    print(st)
    lines = 4 * st["tetrises"]
    print(f"lines cleared {lines}, all by Tetris; cells placed {4*st['pieces']}")
