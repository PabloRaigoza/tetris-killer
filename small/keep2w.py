import sys, numpy as np
ranks = np.frombuffer(open(sys.argv[4],"rb").read()[4:], dtype=np.dtype([("r","<u4"),("w","<u8",14)]))["r"]
buf = open(sys.argv[1],'rb').read(); n, ne = np.frombuffer(buf[:8], dtype=np.uint32); keep = set(np.load(sys.argv[2]).tolist()); p = 8; out = {}
for v in range(n):
    b = int(np.frombuffer(buf, dtype=np.uint32, count=1, offset=p)[0]); o = buf[p+4]; R = buf[p+5]; p += 6
    for r in range(7):
        if R >> r & 1: c = int(np.frombuffer(buf, dtype=np.uint32, count=1, offset=p)[0]); p += 4 + 4*c
    if v in keep:
        w = out.setdefault(b, np.zeros(14, np.uint64)); i = o*128 + R; w[i >> 6] |= np.uint64(1 << (i & 63))
with open(sys.argv[3],'wb') as f:
    f.write(np.uint32(len(out)).tobytes())
    for b in sorted(out): f.write(np.uint32(ranks[b]).tobytes()); f.write(out[b].tobytes())
print(len(out), "boards", len(keep), "situations")
