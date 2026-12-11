// Shared model for the solver-side tools (pack, and anything new). The checkers do NOT
// include this file: they re-implement the rules on a real cell grid on purpose.
//
// Board  : 9 stack column heights (column 9 is the always-empty well), hole-free.
//          0 <= h <= H, |h[i]-h[i+1]| <= D, sum(h) % 4 == 0.
// Pieces : I O T S Z J L = 0..6.
// Post-move state (s, o, R): the bot has just placed a piece reaching board s, holds o,
//          and R (7-bit mask, never 0) is what the bag can still deal.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
typedef uint64_t u64;
static const int NC = 9;
static int H = 12, D = 3;
struct Ori { int w; int b[4]; int t[4]; };   // b = underside offset per column, t = top offset
static const std::vector<std::vector<Ori>> ORI = {
  /*I*/ {{4,{0,0,0,0},{1,1,1,1}}, {1,{0},{4}}},
  /*O*/ {{2,{0,0},{2,2}}},
  /*T*/ {{3,{0,0,0},{1,2,1}}, {3,{1,0,1},{2,2,2}}, {2,{1,0},{2,3}}, {2,{0,1},{3,2}}},
  /*S*/ {{3,{0,0,1},{1,2,2}}, {2,{1,0},{3,2}}},
  /*Z*/ {{3,{1,0,0},{2,2,1}}, {2,{0,1},{2,3}}},
  /*J*/ {{3,{0,0,0},{2,1,1}}, {3,{1,1,0},{2,2,2}}, {2,{0,0},{1,3}}, {2,{0,2},{3,3}}},
  /*L*/ {{3,{0,0,0},{1,1,2}}, {3,{0,1,1},{2,2,2}}, {2,{0,0},{3,1}}, {2,{2,0},{3,3}}},
};
static u64 cnt[NC][32][4];
static void build_cnt() {
  for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) cnt[NC-1][h][m] = (m == 0);
  for (int i = NC-2; i >= 0; i--) for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) {
    u64 c = 0; for (int g = std::max(0, h-D); g <= std::min(H, h+D); g++) c += cnt[i+1][g][(m+g)&3];
    cnt[i][h][m] = c; }
}
static inline bool valid(const int* h) {
  int s = 0;
  for (int i = 0; i < NC; i++) { if (h[i] < 0 || h[i] > H) return false; if (i && abs(h[i]-h[i-1]) > D) return false; s += h[i]; }
  return (s & 3) == 0;
}
static inline u64 rank_of(const int* h) {
  u64 r = 0; int m = 0;
  for (int i = 0; i < NC; i++) { int lo = i ? std::max(0, h[i-1]-D) : 0;
    for (int g = lo; g < h[i]; g++) r += cnt[i][g][(m+g)&3];
    m = (m + h[i]) & 3; }
  return r;
}
static inline void unrank(u64 r, int* h) {
  int m = 0;
  for (int i = 0; i < NC; i++) { int lo = i ? std::max(0, h[i-1]-D) : 0, g = lo;
    while (r >= cnt[i][g][(m+g)&3]) { r -= cnt[i][g][(m+g)&3]; g++; }
    h[i] = g; m = (m + g) & 3; }
}
// all boards reachable by placing piece p on board h (ranks). I in the well = Tetris.
static inline int successors(const int* h, int p, u64* out) {
  int n = 0; int g[NC];
  for (const Ori& o : ORI[p]) for (int c = 0; c + o.w <= NC; c++) {
    int y = h[c] - o.b[0]; bool ok = true;
    for (int i = 1; i < o.w; i++) if (h[c+i] - o.b[i] != y) { ok = false; break; }
    if (!ok) continue;
    memcpy(g, h, sizeof(g));
    for (int i = 0; i < o.w; i++) g[c+i] = y + o.t[i];
    if (valid(g)) out[n++] = rank_of(g);
  }
  if (p == 0) { int mn = 99; for (int i = 0; i < NC; i++) mn = std::min(mn, h[i]);
    if (mn >= 4) { for (int i = 0; i < NC; i++) g[i] = h[i]-4; if (valid(g)) out[n++] = rank_of(g); } }
  return n;
}
