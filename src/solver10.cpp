// solver10: the same safety game as solver.cpp (7-bag, hold, 0 previews, hole-free stacks,
// plain hard drops that fit the surface exactly, every line clear is 4 lines), but on all
// 10 columns, so the well can sit anywhere or move.
//
//   solver10 H D fixed C [out]   well fixed in column C (0..9): nothing is ever placed there
//                                except the I that clears 4 lines. Neighbour-difference <= D is
//                                applied to the 9 stack columns in order, skipping the well.
//                                C = 9 is exactly solver.cpp's model (use it as a cross-check).
//   solver10 H D split C [out]   like fixed, but the columns left and right of the well are two
//                                independent stacks: no height rule across the well.
//   solver10 H D dyn [out]       no fixed well. Board = 10 heights with at least one empty
//                                column. Any exact-fit hard drop is allowed if afterwards the
//                                lowest column is 0 (no clear) or 4 (a 4-line clear). Empty
//                                columns are skipped by the neighbour-difference rule.
//   add "count" as last argument to print the number of surfaces and stop.
// In a hole-free board the number of complete rows is the lowest column, which is why the
// "only 4-line clears" rule is just "lowest column is 0 or 4 after every drop".
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
#include <omp.h>
#include <string>
using namespace std;
typedef uint64_t u64; typedef uint32_t u32;
static const int NCOL = 10; static int H, D, WELL = -1; static bool DYN = false, SPLIT = false;
struct Ori { int w; int b[4]; int t[4]; };
static const vector<vector<Ori>> ORI = {
  {{4,{0,0,0,0},{1,1,1,1}}, {1,{0},{4}}}, {{2,{0,0},{2,2}}},
  {{3,{0,0,0},{1,2,1}}, {3,{1,0,1},{2,2,2}}, {2,{1,0},{2,3}}, {2,{0,1},{3,2}}},
  {{3,{0,0,1},{1,2,2}}, {2,{1,0},{3,2}}}, {{3,{1,0,0},{2,2,1}}, {2,{0,1},{2,3}}},
  {{3,{0,0,0},{2,1,1}}, {3,{1,1,0},{2,2,2}}, {2,{0,0},{1,3}}, {2,{0,2},{3,3}}},
  {{3,{0,0,0},{1,1,2}}, {3,{0,1,1},{2,2,2}}, {2,{0,0},{3,1}}, {2,{2,0},{3,3}}},
};
// scanning automaton: prev = last constraining height + 1 (0 = none yet), m = sum mod 4, z = saw an empty column
static u64 cnt[NCOL+1][34][4][2];
static inline bool step(int i, int g, int& prev, int& m, int& z) {   // false if height g is not allowed in column i
  if (!DYN) { if (i == WELL) { if (SPLIT) prev = 0; return g == 0; } if (prev && abs(g - (prev-1)) > D) return false; prev = g+1; m = (m+g)&3; return true; }
  if (g == 0) { z = 1; return true; }
  if (prev && abs(g - (prev-1)) > D) return false; prev = g+1; m = (m+g)&3; return true;
}
static void build_cnt() {
  for (int p = 0; p <= H+1; p++) for (int m = 0; m < 4; m++) for (int z = 0; z < 2; z++) cnt[NCOL][p][m][z] = (m == 0) && (!DYN || z);
  for (int i = NCOL-1; i >= 0; i--) for (int p = 0; p <= H+1; p++) for (int m = 0; m < 4; m++) for (int z = 0; z < 2; z++) { u64 c = 0;
    for (int g = 0; g <= H; g++) { int p2 = p, m2 = m, z2 = z; if (step(i, g, p2, m2, z2)) c += cnt[i+1][p2][m2][z2]; } cnt[i][p][m][z] = c; }
}
static inline bool rank_of(const int* h, u64& r) {     // false if h is not a valid surface
  r = 0; int p = 0, m = 0, z = 0;
  for (int i = 0; i < NCOL; i++) { if (h[i] < 0 || h[i] > H) return false;
    for (int g = 0; g < h[i]; g++) { int p2 = p, m2 = m, z2 = z; if (step(i, g, p2, m2, z2)) r += cnt[i+1][p2][m2][z2]; }
    if (!step(i, h[i], p, m, z)) return false; }
  return m == 0 && (!DYN || z);
}
static inline void unrank(u64 r, int* h) { int p = 0, m = 0, z = 0;
  for (int i = 0; i < NCOL; i++) for (int g = 0; ; g++) { int p2 = p, m2 = m, z2 = z; if (!step(i, g, p2, m2, z2)) continue;
    u64 c = cnt[i+1][p2][m2][z2]; if (r < c) { h[i] = g; p = p2; m = m2; z = z2; break; } r -= c; } }
static inline int successors(const int* h, int p, u64* out) {
  int n = 0; int g[NCOL];
  for (const Ori& o : ORI[p]) for (int c = 0; c + o.w <= NCOL; c++) {
    bool inwell = !DYN && c <= WELL && WELL < c + o.w;
    if (inwell && !(p == 0 && o.w == 1)) continue;                 // fixed well: only the vertical I goes there
    int y = h[c] - o.b[0]; bool ok = true;
    for (int i = 1; i < o.w; i++) if (h[c+i] - o.b[i] != y) { ok = false; break; }
    if (!ok) continue;
    memcpy(g, h, sizeof(g)); for (int i = 0; i < o.w; i++) g[c+i] = y + o.t[i];
    int mn = 99; for (int i = 0; i < NCOL; i++) mn = min(mn, g[i]);
    if (mn == 4) { for (int i = 0; i < NCOL; i++) g[i] -= 4; } else if (mn != 0) continue;      // 1-3 (or 5+) lines: forbidden
    if (inwell && mn != 4) continue;
    u64 r; if (rank_of(g, r)) { bool dup = false; for (int k = 0; k < n; k++) dup |= out[k] == r; if (!dup) out[n++] = r; }
  }
  return n;
}
// bit-parallel update of one surface's 7x128 state bits (same routine as gpu_minimize.cu)
static inline void recompute(const u32* BP, const u32* old, u32* out) {
  const u32 MW[5] = {0xAAAAAAAAu, 0xCCCCCCCCu, 0xF0F0F0F0u, 0xFF00FF00u, 0xFFFF0000u};
  for (int o = 0; o < 7; o++) { u32 w0 = old[o*4], w1 = old[o*4+1], w2 = old[o*4+2], w3 = old[o*4+3];
    for (int r = 0; r < 7; r++) { const u32* x1 = BP + (o*7 + r)*4; const u32* x2 = BP + (r*7 + o)*4;
      u32 x[4] = {x1[0]|x2[0], x1[1]|x2[1], x1[2]|x2[2], x1[3]|x2[3]}, y[4];
      if (r < 5) { u32 m = MW[r]; int sh = 1 << r; for (int k = 0; k < 4; k++) y[k] = ((x[k] & ~m) << sh) | ~m; }
      else if (r == 5) { y[0] = ~0u; y[1] = x[0]; y[2] = ~0u; y[3] = x[2]; } else { y[0] = ~0u; y[1] = ~0u; y[2] = x[0]; y[3] = x[1]; }
      if (x[3] >> 31) y[r < 5 ? 0 : r - 4] |= 1u << (r < 5 ? (1 << r) : 0);
      w0 &= y[0]; w1 &= y[1]; w2 &= y[2]; w3 &= y[3]; }
    out[o*4] = w0 & ~1u; out[o*4+1] = w1; out[o*4+2] = w2; out[o*4+3] = w3; }
}
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: solver10 H D fixed C [out] | solver10 H D dyn [out]   (+ \"count\")\n"); return 1; }
  H = atoi(argv[1]); D = atoi(argv[2]); DYN = !strcmp(argv[3], "dyn"); SPLIT = !strcmp(argv[3], "split"); int ai = 4; if (!DYN) WELL = atoi(argv[ai++]);
  bool countonly = !strcmp(argv[argc-1], "count"); const char* outf = (ai < argc && !countonly) ? argv[ai] : nullptr;
  build_cnt(); const u64 N = cnt[0][0][0][0];
  printf("model: %s H=%d D=%d  surfaces=%llu  table=%.2f GB\n", DYN ? "dynamic well" : (string(SPLIT ? "split stacks, well in column " : "well fixed in column ") + to_string(WELL)).c_str(), H, D, (unsigned long long)N, N*112/1e9); fflush(stdout);
  if (countonly) return 0;
  vector<u32> A(N*28, ~0u); vector<uint16_t> stamp(N, 0);
  int sweep = 0; u64 changed = 1; double t0 = omp_get_wtime();
  while (changed) { sweep++; changed = 0; u64 recomputed = 0;
    #pragma omp parallel reduction(+:changed,recomputed)
    { u64 succ[7][64]; int ns[7]; u32 BP[196], nw[28];
      #pragma omp for schedule(dynamic, 4096)
      for (u64 s = 0; s < N; s++) { u32* As = &A[s*28]; bool any = false; for (int w = 0; w < 28; w++) if (As[w]) { any = true; break; } if (!any) continue;
        int h[NCOL]; unrank(s, h); bool need = sweep == 1;
        for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!need) for (int j = 0; j < ns[p]; j++) if (stamp[succ[p][j]] >= sweep-1) { need = true; break; } }
        if (!need) continue; recomputed++;
        memset(BP, 0, sizeof BP); for (int p = 0; p < 7; p++) for (int j = 0; j < ns[p]; j++) { const u32* x = &A[succ[p][j]*28]; for (int w = 0; w < 28; w++) BP[p*28+w] |= x[w]; }
        recompute(BP, As, nw); if (memcmp(nw, As, 112)) { memcpy(As, nw, 112); stamp[s] = sweep; changed++; } } }
    printf("sweep %d: recomputed %llu, changed %llu  (%.1fs)\n", sweep, (unsigned long long)recomputed, (unsigned long long)changed, omp_get_wtime()-t0); fflush(stdout); }
  u64 alive = 0, bits = 0;
  #pragma omp parallel for reduction(+:alive,bits)
  for (u64 s = 0; s < N; s++) { u64 c = 0; for (int w = 0; w < 28; w++) c += __builtin_popcount(A[s*28+w]); bits += c; alive += c != 0; }
  printf("surfaces with any winning state: %llu / %llu, winning bits %llu\n", (unsigned long long)alive, (unsigned long long)N, (unsigned long long)bits);
  int h0[NCOL] = {0}; u64 s0; rank_of(h0, s0); int won = 0; char wl[8] = {0};
  for (int c = 0; c < 7; c++) { int i = c*128 + (127 & ~(1 << c)); bool w = A[s0*28 + (i>>5)] >> (i&31) & 1; won += w; wl[c] = w ? "IOTSZJL"[c] : '-'; }
  printf("START (empty board, first piece in hold): %d / 7 first pieces are winning without an opening [%s]\n", won, wl);
  // how many of the 42 first-two-piece deals have a move from the empty board straight into the region
  int h[NCOL] = {0}, d2 = 0; for (int a = 0; a < 7; a++) for (int b = 0; b < 7; b++) if (a != b) { int R = 127 & ~(1<<a) & ~(1<<b); bool w = false; u64 sc[64];
    for (int t = 0; t < 2 && !w; t++) { int place = t ? b : a, kp = t ? a : b; int n = successors(h, place, sc); for (int j = 0; j < n && !w; j++) { int i = kp*128+R; w = A[sc[j]*28 + (i>>5)] >> (i&31) & 1; } }
    d2 += w; }
  printf("START deals with a direct move into the region: %d / 42\n", d2);
  if (outf) { FILE* f = fopen(outf, "wb"); int hdr[4] = {DYN ? 110 : 100 + WELL, H, D, 14}; fwrite(hdr, 4, 4, f); fwrite(&N, 8, 1, f); fwrite(A.data(), 4, N*28, f); fclose(f); printf("table written to %s\n", outf); }
  return 0;
}
