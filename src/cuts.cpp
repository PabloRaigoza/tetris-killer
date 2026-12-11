// cuts: lower bounds on the size of ANY strategy in the clean-stack model (H=12, D=3, hold, no previews).
//
// A strategy region is a non-empty closed set W of situations (board, hold, bag): for every
// situation in W and every piece the bag can deal, some drop lands in W again.
// A set C of situations is a CUT if no closed set avoids it, i.e. the greatest closed set inside
// (all winning situations minus C) is empty. Every strategy contains at least one situation of
// every cut, so k pairwise disjoint cuts prove "every strategy has at least k situations", and
// cuts that sit on pairwise different boards prove the same for boards.
//
// usage: cuts floors            each floor (pieces on the board) on its own
//        cuts windows           floors outside [a,b] removed: which floor ranges can hold a strategy
//        cuts floorbag Fa Fb    each (floor F, bag R) for F in Fa..Fb
//        cuts holdclass f R     class (floor mod 10 = f, bag R): is a single hold piece enough inside it?
#include "model.h"
#include <omp.h>
#include <string>
using namespace std; typedef uint32_t u32;
static const int WS = 28;                       // u32 words per board: hold o -> words 4o..4o+3, bit = bag R
static u64 N; static vector<u32> WIN, A; static vector<uint16_t> stamp; static vector<uint8_t> FL;
static const u32 MW[5] = {0xAAAAAAAAu, 0xCCCCCCCCu, 0xF0F0F0F0u, 0xFF00FF00u, 0xFFFF0000u};
// greatest closed set inside the current A (in place). Returns number of situations left.
static u64 solve(bool quiet) {
  fill(stamp.begin(), stamp.end(), 0); int sweep = 0; u64 changed = 1;
  while (changed) { sweep++; changed = 0;
    #pragma omp parallel reduction(+:changed)
    { u64 succ[7][64]; int ns[7]; u32 BP[7*WS];
      #pragma omp for schedule(dynamic, 2048)
      for (u64 s = 0; s < N; s++) { u32* As = &A[s*WS]; bool any = false; for (int w = 0; w < WS; w++) if (As[w]) { any = true; break; } if (!any) continue;
        int h[NC]; unrank(s, h); bool need = sweep == 1;
        for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!need) for (int j = 0; j < ns[p]; j++) if (stamp[succ[p][j]] >= sweep-1) { need = true; break; } }
        if (!need) continue;
        for (int p = 0; p < 7; p++) { u32* Bp = &BP[p*WS]; if (ns[p] == 0) { memset(Bp, 0, WS*4); continue; } memcpy(Bp, &A[succ[p][0]*WS], WS*4);
          for (int j = 1; j < ns[p]; j++) { const u32* x = &A[succ[p][j]*WS]; for (int w = 0; w < WS; w++) Bp[w] |= x[w]; } }
        bool ch = false;
        for (int o = 0; o < 7; o++) { u32* a = As + o*4; if (!(a[0] | a[1] | a[2] | a[3])) continue; u32 w[4] = {a[0], a[1], a[2], a[3]};
          for (int r = 0; r < 7; r++) { const u32* x1 = &BP[r*WS + o*4]; const u32* x2 = &BP[o*WS + r*4]; u32 xx[4], y[4]; for (int k = 0; k < 4; k++) xx[k] = x1[k] | x2[k];
            if (r < 5) { u32 m = MW[r]; int sh = 1 << r; for (int k = 0; k < 4; k++) y[k] = ((xx[k] & ~m) << sh) | ~m; }
            else if (r == 5) { y[0] = ~0u; y[1] = xx[0]; y[2] = ~0u; y[3] = xx[2]; } else { y[0] = ~0u; y[1] = ~0u; y[2] = xx[0]; y[3] = xx[1]; }
            if (xx[3] >> 31) y[r < 5 ? 0 : r - 4] |= 1u << (r < 5 ? (1 << r) : 0);
            w[0] &= y[0]; w[1] &= y[1]; w[2] &= y[2]; w[3] &= y[3]; }
          w[0] &= ~1u; if (w[0] != a[0] || w[1] != a[1] || w[2] != a[2] || w[3] != a[3]) { a[0] = w[0]; a[1] = w[1]; a[2] = w[2]; a[3] = w[3]; ch = true; } }
        if (ch) { stamp[s] = sweep; changed++; } } }
    if (!quiet) { fprintf(stderr, "\r  sweep %d changed %llu      ", sweep, (unsigned long long)changed); } }
  u64 bits = 0;
  #pragma omp parallel for reduction(+:bits)
  for (u64 s = 0; s < N; s++) for (int w = 0; w < WS; w++) bits += __builtin_popcount(A[s*WS+w]);
  return bits; }
// test one candidate: remove(s, o) returns the mask of bag words to clear on board s for hold o (or removes all if whole)
template <class F> static u64 test(F&& removeBag) {      // removeBag(s, R) -> true if (s, any hold, R) is removed
  A = WIN;
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { u32* a = &A[s*WS]; bool any = false; for (int w = 0; w < WS; w++) any |= a[w] != 0; if (!any) continue;
    u32 m[4] = {0, 0, 0, 0}; bool some = false; for (int R = 1; R < 128; R++) if (removeBag(s, R)) { m[R >> 5] |= 1u << (R & 31); some = true; }
    if (some) for (int o = 0; o < 7; o++) for (int k = 0; k < 4; k++) a[o*4+k] &= ~m[k]; }
  return solve(true); }
// like test, but the predicate also sees the hold piece: rem(s, o, R) -> remove situation (s, o, R)
template <class F> static u64 test3(F&& rem) {
  A = WIN;
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { u32* a = &A[s*WS]; bool any = false; for (int w = 0; w < WS; w++) any |= a[w] != 0; if (!any) continue;
    for (int o = 0; o < 7; o++) for (int R = 1; R < 128; R++) if ((a[o*4 + (R >> 5)] >> (R & 31) & 1) && rem(s, o, R)) a[o*4 + (R >> 5)] &= ~(1u << (R & 31)); }
  return solve(true); }
int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: cuts floors | windows | floorbag Fa Fb\n"); return 1; }
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  FL.resize(N); stamp.resize(N); double t0 = omp_get_wtime();
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); int sum = 0; for (int i = 0; i < NC; i++) sum += h[i]; FL[s] = sum / 4; }
  A.assign(N*WS, ~0u); u64 all = solve(false); WIN = A; int fmax = 0; for (u64 s = 0; s < N; s++) fmax = max(fmax, (int)FL[s]);
  fprintf(stderr, "\n"); printf("all winning situations: %llu  (%.0fs)  floors 0..%d\n", (unsigned long long)all, omp_get_wtime()-t0, fmax); fflush(stdout);
  if (all != 1753092046ull) { printf("unexpected total, stopping\n"); return 2; }
  string mode = argv[1];
  if (mode == "floors") {
    for (int F = 0; F <= fmax; F++) { double t1 = omp_get_wtime(); u64 left = test([&](u64 s, int) { return FL[s] == F; });
      printf("remove floor %2d: %llu situations left  %s  (%.0fs)\n", F, (unsigned long long)left, left ? "" : "CUT", omp_get_wtime()-t1); fflush(stdout); } }
  else if (mode == "windows") {
    for (int width = 10; width <= fmax + 1; width++) { bool anyw = false;
      for (int a = 0; a + width - 1 <= fmax; a++) { int b = a + width - 1; double t1 = omp_get_wtime(); u64 left = test([&](u64 s, int) { return FL[s] < a || FL[s] > b; });
        printf("floors %2d..%2d only (width %d): %llu situations  %s  (%.0fs)\n", a, b, width, (unsigned long long)left, left ? "STRATEGY EXISTS" : "none", omp_get_wtime()-t1); fflush(stdout); anyw |= left != 0; }
      if (anyw && width >= 14) break; } }
  else if (mode == "floorbag") { int Fa = atoi(argv[2]), Fb = atoi(argv[3]); int cuts = 0, tot = 0;
    for (int F = Fa; F <= Fb; F++) for (int R0 = 1; R0 < 128; R0++) { double t1 = omp_get_wtime(); u64 left = test([&](u64 s, int R) { return FL[s] == F && R == R0; }); tot++; cuts += left == 0;
      printf("remove floor %2d bag %3d: %llu left  %s  (%.0fs)  cuts so far %d / %d\n", F, R0, (unsigned long long)left, left ? "" : "CUT", omp_get_wtime()-t1, cuts, tot); fflush(stdout); } }
  else if (mode == "holdclass") {   // class = (floor mod 10 = f, bag R). Can a strategy keep ONE hold piece inside the class? If not for all 7, the class needs >= 2 situations.
    int f = atoi(argv[2]), R0 = atoi(argv[3]); int fails = 0;
    for (int o0 = 0; o0 < 7; o0++) { double t1 = omp_get_wtime(); u64 left = test3([&](u64 s, int o, int R) { return FL[s] % 10 == f && R == R0 && o != o0; });
      printf("class floor%%10=%d bag %3d, only hold %d allowed: %llu left  %s  (%.0fs)\n", f, R0, o0, (unsigned long long)left, left ? "possible" : "IMPOSSIBLE", omp_get_wtime()-t1); fflush(stdout); fails += left == 0; }
    printf("class floor%%10=%d bag %d: %s\n", f, R0, fails == 7 ? "needs at least 2 situations (no single hold piece suffices)" : "one hold piece may suffice"); }
  return 0; }
