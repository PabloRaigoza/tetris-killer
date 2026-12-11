"""Smallest closed sub-region of a region graph (from region_graph) that still serves every entry state.
usage: minregion.py graph seconds threads out_ids.npy"""
import sys, time, numpy as np
from ortools.sat.python import cp_model
a = np.fromfile(sys.argv[1], dtype=np.uint8); n, ne = np.frombuffer(a[:8].tobytes(), dtype=np.uint32); buf = a.tobytes(); p = 8
m = cp_model.CpModel(); x = [m.NewBoolVar("") for _ in range(n)]; boards = np.zeros(n, np.uint32); rd = lambda off, c: np.frombuffer(buf, dtype=np.uint32, count=c, offset=off)
for v in range(n):
    boards[v] = rd(p, 1)[0]; R = buf[p + 5]; p += 6
    for r in range(7):
        if R >> r & 1:
            c = int(rd(p, 1)[0]); ids = rd(p + 4, c); p += 4 + 4 * c; m.AddBoolOr([x[t] for t in ids] + [x[v].Not()])
for e in range(ne):
    c = int(rd(p, 1)[0]); ids = rd(p + 4, c); p += 4 + 4 * c; m.AddBoolOr([x[t] for t in ids])
for v in range(n): m.AddHint(x[v], 1)
m.Minimize(sum(x)); s = cp_model.CpSolver(); s.parameters.max_time_in_seconds = float(sys.argv[2]); s.parameters.num_workers = int(sys.argv[3]); s.parameters.log_search_progress = True
print("model built", n, flush=True); st = s.Solve(m); print("STATUS", s.StatusName(st))
if st in (cp_model.OPTIMAL, cp_model.FEASIBLE):
    keep = np.array([v for v in range(n) if s.Value(x[v])], np.uint32); np.save(sys.argv[4], keep)
    print(f"RESULT {len(keep)} situations on {len(set(boards[keep].tolist()))} boards (from {n}); proven lower bound inside this region {int(s.BestObjectiveBound())}")
