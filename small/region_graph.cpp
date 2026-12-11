// region_graph: write a region file (.w) as a graph for the exact minimiser (minregion.py).
// usage: region_graph in.w entry_states.txt out.graph
// out: u32 n, u32 nEntry; per state: u32 boardIndex, u8 hold, u8 R, then for each piece r in R (ascending): u32 count, ids;
//      per entry: u32 count, ids (at least one of these states must be kept)
#include "../src/model.h"
#include <unordered_map>
using namespace std;
int main(int argc, char** argv) { build_cnt(); FILE* f = fopen(argv[1], "rb"); uint32_t nb; if (fread(&nb, 4, 1, f) != 1) return 1;
  vector<uint32_t> rk(nb); vector<u64> m((size_t)nb*14); unordered_map<uint32_t, uint32_t> idx; vector<uint32_t> base(nb+1);
  for (uint32_t q = 0; q < nb; q++) { if (fread(&rk[q], 4, 1, f) != 1 || fread(&m[(size_t)q*14], 8, 14, f) != 14) return 1; idx[rk[q]] = q; } fclose(f);
  auto in = [&](uint32_t q, int o, int R) { int b = o*128+R; return (m[(size_t)q*14 + b/64] >> (b%64)) & 1; };
  auto sid = [&](uint32_t q, int o, int R) { int b = o*128+R; uint32_t c = 0; for (int w = 0; w < b/64; w++) c += __builtin_popcountll(m[(size_t)q*14+w]); c += __builtin_popcountll(m[(size_t)q*14 + b/64] & ((1ull << (b%64)) - 1)); return base[q] + c; };
  uint32_t n = 0; for (uint32_t q = 0; q < nb; q++) { base[q] = n; for (int w = 0; w < 14; w++) n += __builtin_popcountll(m[(size_t)q*14+w]); }
  struct E { u64 s; int a, b, R; }; vector<E> ent; { FILE* e = fopen(argv[2], "r"); int h[NC]; for (;;) { bool ok = true; for (int i = 0; i < NC; i++) if (fscanf(e, "%d", &h[i]) != 1) ok = false; E x; if (!ok || fscanf(e, "%d %d %d", &x.a, &x.b, &x.R) != 3) break; x.s = rank_of(h); ent.push_back(x); } fclose(e); }
  FILE* o = fopen(argv[3], "wb"); uint32_t ne = ent.size(); fwrite(&n, 4, 1, o); fwrite(&ne, 4, 1, o); u64 edges = 0, sc[64]; vector<uint32_t> s;
  for (uint32_t q = 0; q < nb; q++) { int h[NC]; unrank(rk[q], h); vector<uint32_t> succ[7]; for (int p = 0; p < 7; p++) { int k = successors(h, p, sc); for (int j = 0; j < k; j++) { auto it = idx.find((uint32_t)sc[j]); if (it != idx.end()) succ[p].push_back(it->second); } }
    for (int hd = 0; hd < 7; hd++) for (int R = 1; R < 128; R++) if (in(q, hd, R)) { fwrite(&q, 4, 1, o); fputc(hd, o); fputc(R, o);
      for (int r = 0; r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1 << r); if (!R2) R2 = 127; s.clear(); for (uint32_t t : succ[r]) if (in(t, hd, R2)) s.push_back(sid(t, hd, R2)); for (uint32_t t : succ[hd]) if (in(t, r, R2)) s.push_back(sid(t, r, R2));
        sort(s.begin(), s.end()); s.erase(unique(s.begin(), s.end()), s.end()); uint32_t c = s.size(); if (!c) { fprintf(stderr, "input is not closed\n"); return 2; } fwrite(&c, 4, 1, o); fwrite(s.data(), 4, c, o); edges += c; } } }
  for (auto& x : ent) { int h[NC]; unrank(x.s, h); s.clear(); for (int t = 0; t < 2; t++) { int place = t ? x.b : x.a, kp = t ? x.a : x.b; int k = successors(h, place, sc); for (int j = 0; j < k; j++) { auto it = idx.find((uint32_t)sc[j]); if (it != idx.end() && in(it->second, kp, x.R)) s.push_back(sid(it->second, kp, x.R)); } }
    uint32_t c = s.size(); if (!c) { fprintf(stderr, "an entry state has no move into the region\n"); return 3; } fwrite(&c, 4, 1, o); fwrite(s.data(), 4, c, o); }
  fclose(o); printf("%u states, %u entries, %llu edges\n", n, ne, (unsigned long long)edges); return 0; }
