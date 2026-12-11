#!/usr/bin/env python3
"""Extract data for the visual: aggregate graph of ALL states + an explorable sample
(breadth-first from the empty board). usage: viz_data.py cert/ out.json [sample_size]"""
import sys, json, itertools, collections
import numpy as np
d = sys.argv[1]; N_SAMPLE = int(sys.argv[3]) if len(sys.argv) > 3 else 2500
P = "IOTSZJL"
raw = np.memmap(d + "/strategy.bin", dtype=np.uint8, mode="r")
NB = int(raw[8:12].view(np.uint32)[0]); NS = int(raw[12:20].view(np.uint64)[0])
BRD = raw[20:20 + 9 * NB].reshape(NB, 9)
o0 = 20 + 9 * NB
OFF = np.frombuffer(raw[o0:o0 + 8 * (NB + 1)].tobytes(), dtype=np.uint64)
REC = raw[o0 + 8 * (NB + 1):].reshape(NS, 6)
key = np.zeros(NB, dtype=np.uint64)
for i in range(9): key = (key << np.uint64(4)) | BRD[:, i].astype(np.uint64)
order = np.argsort(key); skey = key[order]
def board_index(hs):
    k = 0
    for h in hs: k = (k << 4) | h
    i = int(np.searchsorted(skey, np.uint64(k)))
    return int(order[i]) if i < NB and int(skey[i]) == k else None
def record(j, a, b, R):
    a, b = min(a, b), max(a, b); k = ((a * 8 + b) << 7) | R
    lo, hi = int(OFF[j]), int(OFF[j + 1])
    while lo < hi:
        m = (lo + hi) // 2; r = REC[m]; km = (((int(r[0]) & 7) * 8 + (int(r[0]) >> 3 & 7)) << 7) | int(r[1])
        if km == k: return r
        if km < k: lo = m + 1
        else: hi = m
    return None
def rows_of(hs):
    return [sum(1 << c for c in range(9) if hs[c] > y) for y in range(max(hs))] if max(hs) else []
def heights_if_clean(rows):
    hs = []
    for c in range(9):
        h = 0
        while h < len(rows) and rows[h] >> c & 1: h += 1
        if any(rows[y] >> c & 1 for y in range(h, len(rows))): return None
        hs.append(h)
    return None if any(r >> 9 & 1 for r in rows) else hs
opening = {}
for line in open(d + "/opening.txt"):
    v = list(map(int, line.split())); a, b, R, keep, n = v[:5]; g = v[5:5 + n]; m = v[5 + n]; h = v[6 + n:6 + n + m]
    opening[(tuple(g), min(a, b), max(a, b), R)] = (h, keep)
def lookup(rows, a, b, R):
    """-> (after_rows, placed, keep, tetris, phase) or None"""
    a, b = min(a, b), max(a, b)
    if (tuple(rows), a, b, R) in opening:
        h, keep = opening[(tuple(rows), a, b, R)]
        return h, (b if keep == a else a), keep, False, "opening"
    hs = heights_if_clean(rows) if rows else [0] * 9
    j = board_index(hs)
    r = record(j, a, b, R)
    which = int(r[0]) >> 6 & 1; sj = int(np.frombuffer(r[2:6].tobytes(), dtype=np.uint32)[0])
    hs2 = [int(x) for x in BRD[sj]]
    return rows_of(hs2), (b if which else a), (a if which else b), sum(hs2) < sum(hs), "region"
ids = {}; states = []; q = collections.deque()
FORCE = False
def sid(rows, a, b, R):
    k = (tuple(rows), min(a, b), max(a, b), R)
    if k not in ids:
        if len(ids) >= N_SAMPLE and not FORCE: return -1
        ids[k] = len(ids); states.append(None); q.append(k)
    return ids[k]
def drain():
    while q:
        k = q.popleft(); rows, a, b, R = k
        after, placed, keep, tet, phase = lookup(list(rows), a, b, R)
        kids = {}
        for r in range(7):
            if R >> r & 1: kids[P[r]] = sid(after, keep, r, (R & ~(1 << r)) or 127)
        states[ids[k]] = dict(g=list(rows), a=P[a], b=P[b], R=R, to=after, put=P[placed], keep=P[keep], t=int(tet), ph=phase[0], kids=kids)
starts = [sid([], a, b, 127 & ~(1 << a) & ~(1 << b)) for a, b in itertools.combinations(range(7), 2)]
drain()
n_bfs = len(states)
# ---- a closed sub-graph: the randomizer may only deal each bag in order PI or reversed ----
import random
def subgraph(pi, cap):
    """nodes = real states reachable when every bag is dealt as pi or reversed(pi). -> (keys, edges) or None"""
    def nxt(R):
        if R == 127: return [pi[0], pi[6]]
        S = 127 ^ R; k = bin(S).count("1")
        if S == sum(1 << x for x in pi[:k]): return [pi[k]]
        if S == sum(1 << x for x in pi[7 - k:]): return [pi[6 - k]]
        return []
    seen = {}; order = []; edges = []; dq = collections.deque()
    def node(k):
        if k not in seen: seen[k] = len(order); order.append(k); dq.append(k)
        return seen[k]
    for a, b in ((pi[0], pi[1]), (pi[6], pi[5])): node(((), min(a, b), max(a, b), 127 & ~(1 << a) & ~(1 << b)))
    while dq:
        if len(order) > cap: return None
        k = dq.popleft(); rows, a, b, R = k
        after, placed, keep, tet, phase = lookup(list(rows), a, b, R)
        for r in nxt(R):
            k2 = (tuple(after), min(keep, r), max(keep, r), (R & ~(1 << r)) or 127)
            edges.append((seen[k], node(k2), r))
    return order, edges
rng = random.Random(5); best = None
for _ in range(int(sys.argv[4]) if len(sys.argv) > 4 else 40):
    pi = list(range(7)); rng.shuffle(pi)
    g = subgraph(pi, (len(best[1][0]) if best else 300000))
    if g and (best is None or len(g[0]) < len(best[1][0])): best = (pi, g); print("order", "".join(P[x] for x in pi), "nodes", len(g[0]), flush=True)
pi, (gorder, edges) = best
FORCE = True
gid = [sid(list(k[0]), k[1], k[2], k[3]) for k in gorder]
drain()
graph = dict(order="".join(P[x] for x in pi), nodes=gid, edges=[[gid[u], gid[v], P[r]] for u, v, r in edges])
stats = json.load(open(d + "/stats.json"))
json.dump(dict(stats=stats, starts=starts, states=states, graph=graph, n_bfs=n_bfs, opening_positions=len(opening)), open(sys.argv[2], "w"), separators=(",", ":"))
print("graph nodes", len(gid), "edges", len(edges)); print("sample states", len(states), "opening in sample", sum(s["ph"] == "o" for s in states))
