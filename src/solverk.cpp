// solverk: exact solver with K previews, with or without hold (well fixed in column 9, the
// model of solver.cpp), using the bit-parallel update. Greatest fixpoint, in-place sweeps.
//
// State after the bot's move: (surface, [hold o,] previews q1..qK, R = pieces left in the bag).
// The bag then reveals r in R; the queue becomes q1..qK,r and its first piece is the current one.
//   hold   : place current keep o -> (o, rest, R\r)   or   place o keep current -> (current, rest, R\r)
//   no hold: place current        -> (rest, R\r)
// Memory: 7^(K+hold) * 16 bytes per surface.
// usage: solverk K H D hold|nohold [count]
#include "model.h"
#include <omp.h>
typedef uint32_t u32; using namespace std;
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: solverk K H D hold|nohold [count]\n"); return 1; }
  int K = atoi(argv[1]); H = atoi(argv[2]); D = atoi(argv[3]); bool HOLD = !strcmp(argv[4], "hold");
  build_cnt(); u64 N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  u64 P7K = 1; for (int i = 0; i < K; i++) P7K *= 7; const u64 T = HOLD ? P7K*7 : P7K, WS = T*4;   // tuples, u32 words per surface
  printf("K=%d H=%d D=%d %s  surfaces=%llu  table=%.2f GB\n", K, H, D, HOLD ? "hold" : "NO HOLD", (unsigned long long)N, N*WS*4/1e9); fflush(stdout);
  if (argc > 5) return 0;
  vector<u32> A(N*WS, ~0u); vector<uint16_t> stamp(N, 0);
  static const u32 MW[5] = {0xAAAAAAAAu, 0xCCCCCCCCu, 0xF0F0F0F0u, 0xFF00FF00u, 0xFFFF0000u};
  int sweep = 0; u64 changed = 1; double t0 = omp_get_wtime();
  while (changed) { sweep++; changed = 0; u64 recomputed = 0;
    #pragma omp parallel reduction(+:changed,recomputed)
    { u64 succ[7][64]; int ns[7]; vector<u32> BP(7*WS);
      #pragma omp for schedule(dynamic, 1024)
      for (u64 s = 0; s < N; s++) { u32* As = &A[s*WS]; bool any = false; for (u64 w = 0; w < WS; w++) if (As[w]) { any = true; break; } if (!any) continue;
        int h[NC]; unrank(s, h); bool need = sweep == 1;
        for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!need) for (int j = 0; j < ns[p]; j++) if (stamp[succ[p][j]] >= sweep-1) { need = true; break; } }
        if (!need) continue; recomputed++;
        for (int p = 0; p < 7; p++) { u32* Bp = &BP[p*WS]; if (ns[p] == 0) { memset(Bp, 0, WS*4); continue; } memcpy(Bp, &A[succ[p][0]*WS], WS*4);
          for (int j = 1; j < ns[p]; j++) { const u32* x = &A[succ[p][j]*WS]; for (u64 w = 0; w < WS; w++) Bp[w] |= x[w]; } }
        bool ch = false;
        for (u64 t = 0; t < T; t++) { u32* a = As + t*4; if (!(a[0] | a[1] | a[2] | a[3])) continue;
          int o = HOLD ? t / P7K : 0; u64 tail = HOLD ? t % P7K : t; u32 w[4] = {a[0], a[1], a[2], a[3]};
          for (int r = 0; r < 7; r++) { u64 x = tail*7 + r; int cur = x / P7K; u64 rest = x % P7K; u32 xx[4];
            if (HOLD) { const u32* x1 = &BP[cur*WS + (o*P7K + rest)*4]; const u32* x2 = &BP[o*WS + (cur*P7K + rest)*4]; for (int k = 0; k < 4; k++) xx[k] = x1[k] | x2[k]; }
            else { const u32* x1 = &BP[cur*WS + rest*4]; for (int k = 0; k < 4; k++) xx[k] = x1[k]; }
            u32 y[4];
            if (r < 5) { u32 m = MW[r]; int sh = 1 << r; for (int k = 0; k < 4; k++) y[k] = ((xx[k] & ~m) << sh) | ~m; }
            else if (r == 5) { y[0] = ~0u; y[1] = xx[0]; y[2] = ~0u; y[3] = xx[2]; } else { y[0] = ~0u; y[1] = ~0u; y[2] = xx[0]; y[3] = xx[1]; }
            if (xx[3] >> 31) y[r < 5 ? 0 : r - 4] |= 1u << (r < 5 ? (1 << r) : 0);
            w[0] &= y[0]; w[1] &= y[1]; w[2] &= y[2]; w[3] &= y[3]; }
          w[0] &= ~1u; if (w[0] != a[0] || w[1] != a[1] || w[2] != a[2] || w[3] != a[3]) { a[0] = w[0]; a[1] = w[1]; a[2] = w[2]; a[3] = w[3]; ch = true; } }
        if (ch) { stamp[s] = sweep; changed++; } } }
    printf("sweep %d: recomputed %llu, changed %llu  (%.1fs)\n", sweep, (unsigned long long)recomputed, (unsigned long long)changed, omp_get_wtime()-t0); fflush(stdout); }
  u64 alive = 0, bits = 0;
  #pragma omp parallel for reduction(+:alive,bits)
  for (u64 s = 0; s < N; s++) { u64 c = 0; for (u64 w = 0; w < WS; w++) c += __builtin_popcount(A[s*WS+w]); bits += c; alive += c != 0; }
  printf("surfaces with any winning state: %llu / %llu, winning bits %llu\n", (unsigned long long)alive, (unsigned long long)N, (unsigned long long)bits);
  // start from the empty board: the first K+1 pieces x0..xK are visible (all from the first bag, distinct)
  int h0[NC] = {0}; u64 s0 = rank_of(h0); u64 tot = 0, won = 0; u64 seqs = P7K*7;
  for (u64 sq = 0; sq < seqs; sq++) { int mask = 0; bool distinct = true; u64 t = sq; for (int i = 0; i <= K; i++) { int d = t % 7; t /= 7; if (mask >> d & 1) distinct = false; mask |= 1 << d; }
    if (!distinct) continue; int R = 127 & ~mask; if (!R) R = 127; tot++; bool w = false;
    if (HOLD) w = A[s0*WS + sq*4 + (R>>5)] >> (R&31) & 1;                       // first piece goes to hold, sees the next K
    else { int cur = sq / P7K; u64 rest = sq % P7K; u64 sc[64]; int n = successors(h0, cur, sc); for (int j = 0; j < n && !w; j++) w = A[sc[j]*WS + rest*4 + (R>>5)] >> (R&31) & 1; }
    won += w; }
  printf("START (empty board): %llu / %llu visible opening queues are winning without an opening book\n", (unsigned long long)won, (unsigned long long)tot);
  puts(alive == 0 ? "RESULT: no winning region in this model" : won == tot ? "RESULT: WIN from the empty board" : "RESULT: winning region exists; some starts need an opening");
  return 0;
}
