"""Exact-solver local search for the smallest strategy inside a universe of situations (10-column board).
Each step frees every situation on a band of floors (or a random set of boards), keeps the rest of the
current strategy fixed, and lets CP-SAT find the smallest way to fill the freed part. The result is always
a valid strategy no larger than before. The .w it saves proves nothing until encode + the checkers accept it.
usage: lns.py universe.w current.w out.w [seconds_per_step] [threads] [band_width] [passes] [first_floor]"""
import sys, subprocess, struct, time, numpy as np
from ortools.sat.python import cp_model
uni, cur, out = sys.argv[1:4]; secs = float(sys.argv[4]) if len(sys.argv) > 4 else 300; thr = int(sys.argv[5]) if len(sys.argv) > 5 else 16
width = int(sys.argv[6]) if len(sys.argv) > 6 else 2; passes = int(sys.argv[7]) if len(sys.argv) > 7 else 3
h = subprocess.Popen(["./bin/lns_helper", uni, cur, "tables/entry_states.txt"], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
def step(cmd):
    t0 = time.time(); h.stdin.write((cmd + "\n").encode()); h.stdin.flush(); nv, nl = struct.unpack("<II", h.stdout.read(8))
    lits = np.frombuffer(h.stdout.read(4 * nl), dtype=np.int32); hint = np.frombuffer(h.stdout.read(nv), dtype=np.uint8)
    if nv == 0: h.stdin.write(b"set\n"); h.stdin.flush(); h.stdout.readline(); return None
    m = cp_model.CpModel(); x = [m.NewBoolVar("") for _ in range(nv)]; ends = np.flatnonzero(lits == 0); a = 0; L = lits.tolist()
    for e in ends.tolist():
        m.AddBoolOr([x[l - 1] if l > 0 else x[-l - 1].Not() for l in L[a:e]]); a = e + 1
    for v in range(nv): m.AddHint(x[v], int(hint[v]))
    m.Minimize(sum(x)); s = cp_model.CpSolver(); s.parameters.max_time_in_seconds = secs; s.parameters.num_workers = thr; st = s.Solve(m)
    if st in (cp_model.OPTIMAL, cp_model.FEASIBLE): val = bytes(int(s.Value(x[v])) for v in range(nv))
    else: val = hint.tobytes()
    h.stdin.write(b"set\n" + val); h.stdin.flush(); tot, nb = map(int, h.stdout.readline().split())
    print(f"{cmd:14s} free {nv:8d} clauses {len(ends):8d}  part {int(hint.sum()):7d} -> {sum(val):7d} ({s.StatusName(st)})  total {tot} on {nb} boards  {time.time()-t0:.0f}s", flush=True)
    h.stdin.write(f"save {out}\n".encode()); h.stdin.flush(); h.stdout.readline(); return tot
top = int(sys.argv[8]) if len(sys.argv) > 8 else 27
rnd = sys.argv[9].split(':') if len(sys.argv) > 9 else None   # rand:permille:steps -> random board sets instead of floor bands
if rnd:
    for i in range(int(rnd[2])): step(f"rand {rnd[1]} {1000 + i}")
    passes = 0
for p in range(passes):
    for f in range(top if p == 0 else 27, -1, -1): step(f"floors {f} {f + width - 1}")
