#!/usr/bin/env python3
"""Independent certificate checker for a solver table.

Checks the closure property that makes the table a proof:
  for every table entry (surface s', hold o, previews q1..qK, bag R) marked winning,
  and for EVERY piece r the bag can deal next (r in R),
  the bot has a legal clean move (placing current-or-hold) whose result is again
  an entry marked winning.
Safety is structural: the only moves considered never clear 1-3 lines, never make
a hole and never exceed the height cap. A closed non-empty set therefore means
Tetris-only play can continue forever from any entry in it.

Shares no code with solver.cpp: moves are derived from piece cell sets.
usage: verify_table.py table.bin
"""
import sys, itertools
import numpy as np
from play_check import ROT, PIECES, load

path = sys.argv[1]
K, H, D, key, A = load(path)
N, W = A.shape
surf = np.memmap(path, dtype=np.uint8, mode="r", offset=24, shape=(N, 9))
print(f"K={K} H={H} D={D} surfaces={N} words={W}")

# moves from cell sets: per rotation, per column the underside and top
MOVES = []
for p in PIECES:
    lst = []
    for cells in ROT[p]:
        w = max(x for x, y in cells) + 1
        bot = [min(y for x, y in cells if x == j) for j in range(w)]
        top = [max(y for x, y in cells if x == j) + 1 for j in range(w)]
        for j in range(w):  # each column of a tetromino is a contiguous run
            assert top[j] - bot[j] == sum(1 for x, y in cells if x == j)
        lst.append((w, bot, top))
    MOVES.append(lst)


def ranks(hs):
    """hs: (n,9) int array -> (valid mask, rank index)"""
    ok = (hs.min(axis=1) >= 0) & (hs.max(axis=1) <= H)
    ok &= (np.abs(np.diff(hs, axis=1)).max(axis=1) <= D)
    ok &= (hs.sum(axis=1) % 4 == 0)
    k = np.zeros(len(hs), dtype=np.uint64)
    hc = np.clip(hs, 0, 15).astype(np.uint64)
    for i in range(9):
        k = (k << np.uint64(4)) | hc[:, i]
    idx = np.searchsorted(key, k)
    idx = np.minimum(idx, N - 1)
    ok &= key[idx] == k
    return ok, idx


def getbit(M, i):
    return (M[:, i >> 6] >> np.uint64(i & 63)) & np.uint64(1) != 0


def index(o, qs, R):
    i = o
    for q in qs:
        i = i * 7 + q
    return i * 128 + R


CH = 100000
bad = 0
total_bits = 0
for s0 in range(0, N, CH):
    hs = np.asarray(surf[s0:s0 + CH]).astype(np.int16)
    n = len(hs)
    Ac = np.asarray(A[s0:s0 + CH])
    B = np.zeros((7, n, W), dtype=np.uint64)
    for p in range(7):
        for (w, bot, top) in MOVES[p]:
            for c in range(9 - w + 1):
                base = hs[:, c] - bot[0]
                fit = np.ones(n, dtype=bool)
                for j in range(1, w):
                    fit &= (hs[:, c + j] - bot[j]) == base
                if not fit.any():
                    continue
                g = hs[fit].copy()
                for j in range(w):
                    g[:, c + j] = base[fit] + top[j]
                ok, idx = ranks(g)
                rows = np.nonzero(fit)[0][ok]
                B[p][rows] |= A[idx[ok]]
        if p == 0:  # Tetris: I in the well when every stack column is >= 4
            fit = hs.min(axis=1) >= 4
            if fit.any():
                ok, idx = ranks(hs[fit] - 4)
                rows = np.nonzero(fit)[0][ok]
                B[p][rows] |= A[idx[ok]]
    for o in range(7):
        for tail in itertools.product(range(7), repeat=K):
            for R in range(1, 128):
                a = getbit(Ac, index(o, tail, R))
                if not a.any():
                    continue
                total_bits += int(a.sum())
                cond = np.ones(n, dtype=bool)
                for r in range(7):
                    if not (R >> r) & 1:
                        continue
                    R2 = R & ~(1 << r) or 127
                    x = tail + (r,)
                    cur, rest = x[0], x[1:]
                    cond &= getbit(B[o], index(cur, rest, R2)) | getbit(B[cur], index(o, rest, R2))
                bad += int((a & ~cond).sum())
    print(f"  checked surfaces {s0 + n}/{N}  winning entries so far {total_bits}  violations {bad}", flush=True)

print(f"winning entries: {total_bits}, closure violations: {bad}")
print("CERTIFICATE VALID" if bad == 0 and total_bits > 0 else "CERTIFICATE INVALID")
