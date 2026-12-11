"""Exact minimum strategy for a small game written by ./bin/small.

A strategy is a set S of states that contains the start and is closed: for every state in S and
every piece its bag can deal, at least one legal result is in S. This finds the smallest S with
an exact solver (OR-tools CP-SAT) and says whether optimality was proven.

usage: minstrat.py graph.bin [seconds] [threads]
"""
import sys, struct, time
from math import lcm
from ortools.sat.python import cp_model

def load(path):
    b = open(path, "rb").read(); n, K, W = struct.unpack_from("<III", b, 0); p = 12; S = []
    for v in range(n):
        R, hold, bid = struct.unpack_from("<III", b, p); p += 12; brd, = struct.unpack_from("<Q", b, p); p += 8; slots = []
        for i in range(K):
            c, = struct.unpack_from("<I", b, p); p += 4; slots.append(struct.unpack_from("<%dI" % c, b, p)); p += 4 * c
        S.append((R, hold, brd, slots))
    return n, K, W, S

def solve(path, seconds=600, threads=16, quiet=False):
    n, K, W, S = load(path); m = cp_model.CpModel(); x = [m.NewBoolVar("") for _ in range(n)]
    m.Add(x[0] == 1)
    for v, (R, hold, brd, slots) in enumerate(S):
        for i in range(K):
            if R >> i & 1: m.AddBoolOr([x[t] for t in slots[i]] + [x[v].Not()])
    m.Minimize(sum(x)); s = cp_model.CpSolver(); s.parameters.max_time_in_seconds = seconds; s.parameters.num_workers = threads
    t0 = time.time(); st = s.Solve(m); name = s.StatusName(st)
    if st not in (cp_model.OPTIMAL, cp_model.FEASIBLE): return dict(status=name, n=n)
    chosen = [v for v in range(n) if s.Value(x[v])]
    return dict(status=name, n=n, K=K, W=W, best=len(chosen), bound=int(round(s.BestObjectiveBound())), boards=len({S[v][2] for v in chosen}),
                count=lcm(W, K) // K * (2 ** K - 1), secs=time.time() - t0, chosen=chosen, S=S)

if __name__ == "__main__":
    r = solve(sys.argv[1], float(sys.argv[2]) if len(sys.argv) > 2 else 600, int(sys.argv[3]) if len(sys.argv) > 3 else 16)
    if "best" not in r: print(r["status"]); sys.exit(1)
    print(f"{sys.argv[1]}: {r['n']} winning states; smallest strategy {r['best']} states on {r['boards']} boards; "
          f"{'PROVEN MINIMUM' if r['status'] == 'OPTIMAL' else 'not proven, lower bound %d' % r['bound']}; counting bound {r['count']}; {r['secs']:.1f}s")
    if len(sys.argv) > 4:
        W, K = r["W"], r["K"]
        for v in r["chosen"]:
            R, hold, brd, _ = r["S"][v]; rows = []
            y = 0
            while brd >> (y * W): rows.append("".join("#" if brd >> (y * W + x) & 1 else "." for x in range(W))); y += 1
            print(f"state {v}: hold {hold if hold < K else '-'} bag {R:0{K}b}  board (bottom row first): {' '.join(rows) or 'empty'}")
