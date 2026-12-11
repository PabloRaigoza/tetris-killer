// engine_test: cross-check engine.h against the heights model (model.h) and measure what the
// richer move sets add.  usage: engine_test [boards=200000] [seed=1]
#include "../src/model.h"
#include "../src/engine.h"
#include <random>
#include <set>
using namespace std;
int main(int argc, char** argv) {
  int nb = argc > 1 ? atoi(argv[1]) : 200000; mt19937_64 rng(argc > 2 ? atoll(argv[2]) : 1);
  build_cnt(); eng::init(); u64 N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  eng::Limits L; L.maxh = 12; L.holes = 0; L.well = 9;
  u64 mism = 0, pairs = 0, same12 = 0, cmp12 = 0; vector<eng::Move> mv;
  for (int t = 0; t < nb; t++) { int h[NC]; unrank(rng() % N, h); eng::Field f = eng::from_heights(h);
    for (int p = 0; p < 7; p++) { u64 sc[64]; int n = successors(h, p, sc); set<u64> a(sc, sc+n), b[3];
      for (int mode = 0; mode < 3; mode++) { eng::moves(f, p, (eng::Mode)mode, L, mv);
        for (auto& m : mv) { int g[NC]; bool clean = true; for (int x = 0; x < 9; x++) { g[x] = 0; for (int y = 0; y < eng::ROWS; y++) if (m.f[y] >> x & 1) g[x] = y+1; }
          if (clean && valid(g)) b[mode].insert(rank_of(g)); } }
      pairs++; if (a != b[0]) mism++; cmp12 += 2; same12 += (b[1] == b[0]) + (b[2] == b[0]); } }
  printf("hole-free boards, well 9: %llu (board, piece) pairs; HARD vs heights model mismatches: %llu\n", (unsigned long long)pairs, (unsigned long long)mism);
  printf("on hole-free boards SLIDE and SPIN give the same hole-free results as HARD in %llu of %llu cases\n", (unsigned long long)same12, (unsigned long long)cmp12);
  // what the richer moves add once covered cells are allowed: play random legal moves with holes <= 2
  eng::Limits L2; L2.maxh = 12; L2.holes = 2; L2.well = -1; u64 cnt_[3] = {0, 0, 0}, pos = 0;
  for (int g = 0; g < 2000; g++) { eng::Field f; f.fill(0);
    for (int step = 0; step < 40; step++) { int p = rng() % 7; size_t n[3]; vector<eng::Move> keep;
      for (int mode = 0; mode < 3; mode++) { eng::moves(f, p, (eng::Mode)mode, L2, mv); n[mode] = mv.size(); if (mode == 2) keep = mv; }
      if (keep.empty()) break; pos++; for (int m = 0; m < 3; m++) cnt_[m] += n[m]; f = keep[rng() % keep.size()].f; } }
  printf("random play with up to 2 covered cells, %llu positions: placements per piece  HARD %.2f  SLIDE %.2f  SPIN %.2f\n",
         (unsigned long long)pos, (double)cnt_[0]/pos, (double)cnt_[1]/pos, (double)cnt_[2]/pos);
  return mism ? 1 : 0;
}
