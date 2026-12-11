"""How far from the true minimum does the big-board pipeline land? Run the same recipe on a small game
whose minimum is proven: delete boards one at a time (random order) while the start still wins, until
no board can go; then take the exact smallest strategy on the boards that are left.
usage: calibrate.py graph.bin seeds"""
import sys, random
from ortools.sat.python import cp_model
from minstrat import load
n, K, W, S = load(sys.argv[1])
needs = []; pred = [[] for _ in range(n)]            # needs[j] = (state, successors)
for v, (R, hold, brd, slots) in enumerate(S):
    for i in range(K):
        if R >> i & 1:
            j = len(needs); needs.append((v, slots[i]))
            for t in set(slots[i]): pred[t].append(j)
byboard = {}
for v in range(n): byboard.setdefault(S[v][2], []).append(v)
def shape(b):
    hs = [0] * W; y = 0; cells = 0
    while b >> (y * W):
        for c in range(W):
            if b >> (y * W + c) & 1: hs[c] = y + 1; cells += 1
        y += 1
    return max(hs), sum(abs(hs[i] - hs[i+1]) for i in range(W - 2)), cells
MODE = sys.argv[3] if len(sys.argv) > 3 else "random"
def run(seed):
    rng = random.Random(seed); alive = [True] * n; cnt = [len(set(s)) for _, s in needs]; boards = list(byboard); rng.shuffle(boards); kept = 0
    if MODE == "tall": boards.sort(key=lambda b: -(shape(b)[0] * 100 + shape(b)[1]))
    if MODE == "bumpy": boards.sort(key=lambda b: -(shape(b)[1] * 100 + shape(b)[0]))
    if MODE == "cells": boards.sort(key=lambda b: -shape(b)[2])
    if MODE == "few": boards.sort(key=lambda b: len(byboard[b]))
    if MODE == "many": boards.sort(key=lambda b: -len(byboard[b]))
    changed = True
    while changed:
        changed = False
        for b in boards:
            if b == S[0][2] or not any(alive[v] for v in byboard[b]): continue
            log = []; stack = [v for v in byboard[b] if alive[v]]; ok = True
            for v in stack: alive[v] = False; log.append(('a', v))
            while stack and ok:
                v = stack.pop()
                for j in pred[v]:
                    cnt[j] -= 1; log.append(('c', j))
                    if cnt[j] == 0 and alive[needs[j][0]]:
                        u = needs[j][0]; alive[u] = False; log.append(('a', u)); stack.append(u)
                        if u == 0: ok = False; break
            if ok: changed = True
            else:
                for k, x in reversed(log):
                    if k == 'a': alive[x] = True
                    else: cnt[x] += 1
    ids = [v for v in range(n) if alive[v]]; m = cp_model.CpModel(); x = {v: m.NewBoolVar("") for v in ids}; m.Add(x[0] == 1)
    for v, s in needs:
        if alive[v]: m.AddBoolOr([x[t] for t in set(s) if alive[t]] + [x[v].Not()])
    m.Minimize(sum(x.values())); sol = cp_model.CpSolver(); sol.parameters.max_time_in_seconds = 60; sol.parameters.num_workers = 4; st = sol.Solve(m)
    return len(ids), len({S[v][2] for v in ids}), int(sol.ObjectiveValue()), sol.StatusName(st)
res = [run(s) for s in range(int(sys.argv[2]))]
print(sys.argv[1].split('/')[-1], MODE, "after board deletion (states, boards, exact min inside):", sorted(r[2] for r in res), "largest leftover", max(r[0] for r in res), flush=True)
