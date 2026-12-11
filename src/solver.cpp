// Exact solver for the "Tetris-only forever" safety game on clean 9-0 stacks.
//
// Model (every restriction is on the BOT, so a win here is a win in real Tetris):
//   - 10-wide board, column 9 is the well and stays empty.
//   - Stack = 9 column heights, no holes, no overhangs. A piece may only be
//     placed where its underside fits the surface exactly (a plain hard drop).
//   - The only line clear allowed is an I piece dropped in the well when all 9
//     columns are >= 4 high (a Tetris). Any 1-3 line clear never happens.
//   - Heights stay in [0,H], adjacent differences within [-D,D].
//   - 7-bag randomizer, hold, K previews. The randomizer is adversarial.
//
// State before the bot moves: (surface, {hold,current}, previews q1..qK, R)
//   R = set of pieces still undealt in the current bag (never empty; an
//   exhausted bag is immediately replaced by a full one).
// We store, per surface s, the bit vector
//   A[s][o,q1..qK,R] = "bot just placed a piece reaching s, holds o, sees
//                       q1..qK, bag has R left; for EVERY next reveal r in R
//                       the bot still wins".
// Greatest fixpoint, computed by in-place monotone sweeps.
//
// usage: solver K H D [out_table]
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
#include <omp.h>
using namespace std;
typedef uint64_t u64;

static int K, H, D;
static bool NOHOLD = false; // 5th arg "nohold": no hold piece; state = (surface, current, previews, R)
static const int NC = 9;
static const char* PN = "IOTSZJL";

struct Ori { int w; int b[4]; int t[4]; };
// b = underside offset per column, t = top offset per column
static const vector<vector<Ori>> ORI = {
  /*I*/ {{4,{0,0,0,0},{1,1,1,1}}, {1,{0},{4}}},
  /*O*/ {{2,{0,0},{2,2}}},
  /*T*/ {{3,{0,0,0},{1,2,1}}, {3,{1,0,1},{2,2,2}}, {2,{1,0},{2,3}}, {2,{0,1},{3,2}}},
  /*S*/ {{3,{0,0,1},{1,2,2}}, {2,{1,0},{3,2}}},
  /*Z*/ {{3,{1,0,0},{2,2,1}}, {2,{0,1},{2,3}}},
  /*J*/ {{3,{0,0,0},{2,1,1}}, {3,{1,1,0},{2,2,2}}, {2,{0,0},{1,3}}, {2,{0,2},{3,3}}},
  /*L*/ {{3,{0,0,0},{1,1,2}}, {3,{0,1,1},{2,2,2}}, {2,{0,0},{3,1}}, {2,{2,0},{3,3}}},
};

// ---- surface ranking -------------------------------------------------------
static u64 cnt[NC][32][4]; // cnt[i][h][m]: completions of cols i+1.. given col i = h, sum so far mod 4 = m
static void build_cnt() {
  for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) cnt[NC-1][h][m] = (m == 0);
  for (int i = NC-2; i >= 0; i--)
    for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) {
      u64 c = 0;
      for (int g = max(0, h-D); g <= min(H, h+D); g++) c += cnt[i+1][g][(m+g)&3];
      cnt[i][h][m] = c;
    }
}
static inline bool valid(const int* h) {
  int s = 0;
  for (int i = 0; i < NC; i++) {
    if (h[i] < 0 || h[i] > H) return false;
    if (i && abs(h[i]-h[i-1]) > D) return false;
    s += h[i];
  }
  return (s & 3) == 0;
}
static inline u64 rank_of(const int* h) { // h must be valid
  u64 r = 0; int m = 0;
  for (int i = 0; i < NC; i++) {
    int lo = i ? max(0, h[i-1]-D) : 0;
    for (int g = lo; g < h[i]; g++) r += cnt[i][g][(m+g)&3];
    m = (m + h[i]) & 3;
  }
  return r;
}
static vector<array<uint8_t,NC>> SURF;
static void enumerate(int i, int* h, int m) {
  if (i == NC) { if (m == 0) { array<uint8_t,NC> a; for (int j=0;j<NC;j++) a[j]=h[j]; SURF.push_back(a);} return; }
  int lo = i ? max(0, h[i-1]-D) : 0, hi = i ? min(H, h[i-1]+D) : H;
  for (int g = lo; g <= hi; g++) { h[i] = g; enumerate(i+1, h, (m+g)&3); }
}

// successors of surface h when placing piece p (ranks). returns count.
static inline int successors(const int* h, int p, u64* out) {
  int n = 0; int g[NC];
  for (const Ori& o : ORI[p]) {
    for (int c = 0; c + o.w <= NC; c++) {
      int y = h[c] - o.b[0]; bool ok = true;
      for (int i = 1; i < o.w; i++) if (h[c+i] - o.b[i] != y) { ok = false; break; }
      if (!ok) continue;
      memcpy(g, h, sizeof(g));
      for (int i = 0; i < o.w; i++) g[c+i] = y + o.t[i];
      if (valid(g)) out[n++] = rank_of(g);
    }
  }
  if (p == 0) { // Tetris
    int mn = 99; for (int i = 0; i < NC; i++) mn = min(mn, h[i]);
    if (mn >= 4) { for (int i = 0; i < NC; i++) g[i] = h[i]-4; if (valid(g)) out[n++] = rank_of(g); }
  }
  return n;
}

int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: solver K H D [out]\n"); return 1; }
  K = atoi(argv[1]); H = atoi(argv[2]); D = atoi(argv[3]);
  const char* outf = argc > 4 && strcmp(argv[4], "-") ? argv[4] : nullptr;
  NOHOLD = argc > 5 && !strcmp(argv[5], "nohold");
  build_cnt();
  { int h[NC]; enumerate(0, h, 0); }
  const u64 N = SURF.size();
  u64 pow7K = 1; for (int i = 0; i < K; i++) pow7K *= 7;   // 7^K
  u64 seqn = NOHOLD ? pow7K : pow7K * 7;                    // (o,q1..qK) or (q1..qK)
  const u64 NB = seqn * 128, W = NB / 64;
  if (NOHOLD) printf("mode: NO HOLD\n");
  printf("K=%d H=%d D=%d surfaces=%llu bits/surface=%llu table=%.2f GB\n", K, H, D,
         (unsigned long long)N, (unsigned long long)NB, N*W*8/1e9);
  fflush(stdout);
  // sanity: rank is the identity on the enumeration
  for (u64 s = 0; s < N; s += max<u64>(1, N/1000)) {
    int h[NC]; for (int i=0;i<NC;i++) h[i]=SURF[s][i];
    if (rank_of(h) != s) { fprintf(stderr, "rank mismatch\n"); return 2; }
  }
  vector<u64> A(N*W, ~0ULL);
  vector<uint16_t> stamp(N, 0);

  int sweep = 0; u64 changed = 1;
  double t0 = omp_get_wtime();
  while (changed) {
    sweep++; changed = 0; u64 recomputed = 0;
    #pragma omp parallel reduction(+:changed,recomputed)
    {
      vector<u64> B(7*W), nw(W);
      u64 succ[7][64]; int ns[7];
      #pragma omp for schedule(dynamic, 2048)
      for (u64 s = 0; s < N; s++) {
        u64* As = &A[s*W];
        bool any = false; for (u64 w = 0; w < W; w++) if (As[w]) { any = true; break; }
        if (!any) continue;
        int h[NC]; for (int i=0;i<NC;i++) h[i]=SURF[s][i];
        bool need = (sweep == 1);
        for (int p = 0; p < 7; p++) {
          ns[p] = successors(h, p, succ[p]);
          if (!need) for (int j = 0; j < ns[p]; j++) if (stamp[succ[p][j]] >= sweep-1) { need = true; break; }
        }
        if (!need) continue;
        recomputed++;
        for (int p = 0; p < 7; p++) {
          u64* Bp = &B[p*W]; memset(Bp, 0, W*8);
          for (int j = 0; j < ns[p]; j++) { const u64* Ax = &A[succ[p][j]*W]; for (u64 w = 0; w < W; w++) Bp[w] |= Ax[w]; }
        }
        bool ch = false;
        for (u64 w = 0; w < W; w++) {
          u64 bits = As[w], keep = bits;
          while (bits) {
            int b = __builtin_ctzll(bits); bits &= bits-1;
            u64 idx = w*64 + b;
            int R = idx & 127; u64 sq = idx >> 7;       // sq = (o,q1..qK) base 7, o most significant
            if (R == 0) { keep &= ~(1ULL<<b); continue; }
            int o = NOHOLD ? 0 : sq / pow7K; u64 tail = NOHOLD ? sq : sq % pow7K;   // tail = q1..qK
            bool win = true;
            for (int r = 0; r < 7 && win; r++) if (R >> r & 1) {
              int R2 = R & ~(1<<r); if (!R2) R2 = 127;
              u64 x = tail*7 + r;                        // q1..qK,r  (K+1 digits)
              int cur = x / pow7K; u64 rest = x % pow7K; // cur = first, rest = K digits
              u64 i1 = (((u64)cur*pow7K + rest) << 7) | R2; // place o, hold cur
              u64 i2 = (((u64)o  *pow7K + rest) << 7) | R2; // place cur, hold o
              if (NOHOLD) { u64 i0 = (rest << 7) | R2; win = B[cur*W + (i0>>6)] >> (i0&63) & 1; continue; }
              bool w1 = B[o*W + (i1>>6)] >> (i1&63) & 1;
              bool w2 = B[cur*W + (i2>>6)] >> (i2&63) & 1;
              win = w1 || w2;
            }
            if (!win) keep &= ~(1ULL<<b);
          }
          if (keep != As[w]) { As[w] = keep; ch = true; }
        }
        if (ch) { stamp[s] = sweep; changed++; }
      }
    }
    printf("sweep %d: recomputed %llu, changed %llu  (%.1fs)\n", sweep,
           (unsigned long long)recomputed, (unsigned long long)changed, omp_get_wtime()-t0);
    fflush(stdout);
  }

  // ---- report ----
  u64 alive = 0, bitsum = 0;
  for (u64 s = 0; s < N; s++) { bool any=false; for (u64 w=0;w<W;w++){ bitsum += __builtin_popcountll(A[s*W+w]); any |= A[s*W+w]!=0; } alive += any; }
  printf("surfaces with any winning state: %llu / %llu, winning bits %llu\n",
         (unsigned long long)alive, (unsigned long long)N, (unsigned long long)bitsum);
  // start: empty board, bot holds the first piece c, sees q1..qK. All of c,q1..qK come from
  // the first bag (distinct, needs K+1 <= 7).
  int h0[NC] = {0}; u64 s0 = rank_of(h0);
  u64 tot = 0, won = 0;
  if (NOHOLD) {
    u64 sq1 = pow7K * 7;
    for (u64 sq = 0; sq < sq1; sq++) {            // x1 (current), x2..x_{K+1} (previews)
      int mask = 0; bool distinct = true; u64 t = sq;
      for (int i = 0; i <= K; i++) { int d = t % 7; t /= 7; if (mask >> d & 1) distinct = false; mask |= 1<<d; }
      if (!distinct) continue;
      int R = 127 & ~mask; if (!R) R = 127;
      int cur = sq / pow7K; u64 idx = ((sq % pow7K) << 7) | R;
      u64 sc[64]; int n = successors(h0, cur, sc); bool w = false;
      for (int j = 0; j < n; j++) w |= A[sc[j]*W + (idx>>6)] >> (idx&63) & 1;
      tot++; won += w;
    }
  } else
  for (u64 sq = 0; sq < seqn; sq++) {
    int mask = 0; bool distinct = true; u64 t = sq;
    for (int i = 0; i <= K; i++) { int d = t % 7; t /= 7; if (mask >> d & 1) distinct = false; mask |= 1<<d; }
    if (!distinct) continue;
    int R = 127 & ~mask; if (!R) R = 127;
    u64 idx = (sq << 7) | R;
    tot++; bool w = A[s0*W + (idx>>6)] >> (idx&63) & 1; won += w;
  }
  printf("START (empty board): %llu / %llu opening queues are winning\n",
         (unsigned long long)won, (unsigned long long)tot);
  printf(won == tot ? "RESULT: WIN  -- Tetris-only forever is forced in this model\n"
                    : "RESULT: NOT WON in this restricted model\n");
  if (outf) {
    FILE* f = fopen(outf, "wb");
    int hdr[4] = {K, H, D, (int)W}; fwrite(hdr, sizeof(int), 4, f);
    fwrite(&N, 8, 1, f); fwrite(SURF.data(), NC, N, f); fwrite(A.data(), 8, N*W, f); fclose(f);
    printf("table written to %s\n", outf);
  }
  return 0;
}
