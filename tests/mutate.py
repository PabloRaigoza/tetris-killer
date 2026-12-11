#!/usr/bin/env python3
"""Mutation test: change one byte of the certificate and confirm the checker rejects it.
A changed byte can, rarely, describe another valid certificate (for example an extra
situation that happens to be closed too), so "accepted" is reported, not treated as a bug;
what must never happen is that most corruptions pass.
usage: mutate.py checker strategy.toc2 [trials] [seed]"""
import sys, random, subprocess, struct, tempfile, os
chk, path = sys.argv[1], sys.argv[2]
trials = int(sys.argv[3]) if len(sys.argv) > 3 else 60
rng = random.Random(int(sys.argv[4]) if len(sys.argv) > 4 else 1)
data = open(path, "rb").read()
nb, ns, lb, ls, no = struct.unpack_from("<5I", data, 8)
sections = {"boards": (28, 28 + lb), "states": (28 + lb, 28 + lb + ls), "opening": (28 + lb + ls, len(data))}
assert subprocess.run([chk, path], capture_output=True).returncode == 0, "the unmodified certificate must verify"
tally = {}
with tempfile.TemporaryDirectory() as d:
    tmp = os.path.join(d, "m.toc2")
    for t in range(trials):
        name = ("boards", "states", "opening")[t % 3]
        lo, hi = sections[name]
        i = rng.randrange(lo, hi)
        m = bytearray(data); m[i] ^= 1 << rng.randrange(8)
        open(tmp, "wb").write(m)
        rc = subprocess.run([chk, tmp], capture_output=True).returncode
        key = (name, "rejected" if rc else "ACCEPTED")
        tally[key] = tally.get(key, 0) + 1
for (name, res), n in sorted(tally.items()):
    print(f"{name:8s} {res:9s} {n}")
acc = sum(n for (_, r), n in tally.items() if r == "ACCEPTED")
print(f"{trials - acc} of {trials} single-bit corruptions rejected")
sys.exit(0 if acc * 10 <= trials else 1)
