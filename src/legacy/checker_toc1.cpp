// Standalone certificate checker for "Tetris-only forever" (7-bag, hold, no previews needed).
// Knows nothing about how the certificate was found. It only knows Tetris:
//   * a 10-wide board stored as 10 column bitmasks (bit y = cell at height y),
//   * the 7 tetrominoes as cell sets, rotated by code,
//   * the 7-bag rule and hold.
// It checks that the certificate is a closed strategy starting at the empty board:
//   1. every one of the 42 possible first-two-piece deals is a listed state;
//   2. in every listed state the listed move is physically legal, clears 0 or 4 lines,
//      and keeps the stack at most MAXH high;
//   3. after that move, for EVERY piece the bag can deal next, the resulting state is listed.
// Then by induction the bot never clears 1-3 lines and never tops out.
// usage: checker strategy.bin opening.txt
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <map>
#include <set>
#include <algorithm>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <omp.h>
using namespace std;
typedef array<uint32_t,10> Board;          // column bitmasks
typedef vector<pair<int,int>> Cells;
static const int MAXH = 16, TOP = 20;      // spawn area is clear if the stack is <= MAXH
static const int BASE[7][4][2] = {          // I O T S Z J L, (x,y), y up
  {{0,0},{1,0},{2,0},{3,0}}, {{0,0},{1,0},{0,1},{1,1}}, {{0,0},{1,0},{2,0},{1,1}},
  {{0,0},{1,0},{1,1},{2,1}}, {{0,1},{1,1},{1,0},{2,0}}, {{0,0},{1,0},{2,0},{0,1}}, {{0,0},{1,0},{2,0},{2,1}} };
static vector<Cells> ROT[7];
static void build_rot() {
  for (int p = 0; p < 7; p++) { Cells c; for (auto& q : BASE[p]) c.push_back({q[0], q[1]});
    for (int k = 0; k < 4; k++) { int mx = 99, my = 99; for (auto& q : c) { mx = min(mx, q.first); my = min(my, q.second); }
      Cells n; for (auto& q : c) n.push_back({q.first-mx, q.second-my}); sort(n.begin(), n.end());
      if (find(ROT[p].begin(), ROT[p].end(), n) == ROT[p].end()) ROT[p].push_back(n);
      for (auto& q : c) q = {q.second, -q.first}; } }
}
static bool fits(const Board& b, const Cells& c, int x0, int y0) {
  for (auto& q : c) { int x = x0+q.first, y = y0+q.second; if (x < 0 || x > 9 || y < 0 || (b[x] >> y & 1)) return false; } return true;
}
static int clear_lines(Board& b) {       // remove full rows, return how many
  uint32_t full = ~0u; for (int x = 0; x < 10; x++) full &= b[x];
  int n = __builtin_popcount(full);
  for (int y = 31; y >= 0; y--) if (full >> y & 1) for (int x = 0; x < 10; x++) { uint32_t lo = b[x] & ((1u<<y)-1); b[x] = lo | ((b[x] >> (y+1)) << y); }
  return n;
}
static int height(const Board& b) { int h = 0; for (int x = 0; x < 10; x++) if (b[x]) h = max(h, 32-__builtin_clz(b[x])); return h; }
// hard drop only: does dropping piece p straight down somewhere turn `from` into `to` with 0 or 4 lines?
static bool hard_drop_ok(const Board& from, int p, const Board& to) {
  for (auto& c : ROT[p]) for (int x0 = 0; x0 < 10; x0++) { if (!fits(from, c, x0, TOP)) continue;
    int y = TOP; while (fits(from, c, x0, y-1)) y--;
    Board g = from; for (auto& q : c) g[x0+q.first] |= 1u << (y+q.second);
    int n = clear_lines(g); if ((n == 0 || n == 4) && g == to) return true; }
  return false;
}
// opening moves may also slide: rotate in open air, then left/right/down steps
static bool slide_ok(const Board& from, int p, const Board& to) {
  for (auto& c : ROT[p]) { set<pair<int,int>> seen; vector<pair<int,int>> st;
    for (int x0 = 0; x0 < 10; x0++) if (fits(from, c, x0, TOP)) { st.push_back({x0, TOP}); seen.insert({x0, TOP}); }
    while (!st.empty()) { auto [x0, y] = st.back(); st.pop_back();
      int nx[3] = {x0-1, x0+1, x0}, ny[3] = {y, y, y-1};
      for (int k = 0; k < 3; k++) if (!seen.count({nx[k], ny[k]}) && fits(from, c, nx[k], ny[k])) { seen.insert({nx[k], ny[k]}); st.push_back({nx[k], ny[k]}); }
      if (!fits(from, c, x0, y-1)) { Board g = from; for (auto& q : c) g[x0+q.first] |= 1u << (y+q.second);
        Board g2 = g; if (clear_lines(g2) == 0 && g == to) return true; } } }
  return false;
}
// ---- certificate (main part) ----
static const uint8_t* M; static uint32_t NB; static const uint8_t* BRD; static const uint64_t* OFF; static const uint8_t* REC;
static Board board_of(uint32_t j) { Board b; for (int x = 0; x < 9; x++) b[x] = (1u << BRD[9*j+x]) - 1; b[9] = 0; return b; }
static inline uint32_t key_of(const uint8_t* r) { return ((uint32_t)((r[0] & 7)*8 + (r[0] >> 3 & 7)) << 7) | r[1]; }
static bool listed(uint32_t j, int a, int b, int R) {
  if (a > b) swap(a, b); uint32_t k = ((uint32_t)(a*8+b) << 7) | R; uint64_t lo = OFF[j], hi = OFF[j+1];
  while (lo < hi) { uint64_t m = (lo+hi)/2; uint32_t km = key_of(REC+6*m); if (km == k) return true; if (km < k) lo = m+1; else hi = m; }
  return false;
}
static map<Board,uint32_t> INDEX;          // only needed for the handful of opening exits
struct ONode { Board after; int keep; };
static map<tuple<Board,int,int,int>, ONode> OPEN;
static bool known(const Board& g, int a, int b, int R) {
  if (a > b) swap(a, b);
  if (OPEN.count({g, a, b, R})) return true;
  auto it = INDEX.find(g); return it != INDEX.end() && listed(it->second, a, b, R);
}
int main(int argc, char** argv) {
  if (argc < 3) { fprintf(stderr, "usage: checker strategy.bin opening.txt\n"); return 1; }
  build_rot();
  int fd = open(argv[1], O_RDONLY); struct stat st; fstat(fd, &st);
  M = (const uint8_t*)mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  if (memcmp(M, "TOC1", 4)) { puts("bad file"); return 1; }
  memcpy(&NB, M+8, 4); uint64_t NS; memcpy(&NS, M+12, 8);
  BRD = M+20; OFF = (const uint64_t*)(BRD + 9ull*NB); REC = (const uint8_t*)(OFF + NB + 1);
  if ((uint64_t)st.st_size != 20 + 9ull*NB + 8ull*(NB+1) + 6*NS || OFF[NB] != NS) { puts("bad sizes"); return 1; }
  printf("certificate: %llu states on %u boards\n", (unsigned long long)NS, NB);
  uint64_t bad = 0, checked = 0, tetrises = 0; int maxh = 0;
  #pragma omp parallel for schedule(dynamic, 1024) reduction(+:bad,checked,tetrises) reduction(max:maxh)
  for (uint32_t j = 0; j < NB; j++) {
    Board from = board_of(j); maxh = max(maxh, height(from)); if (height(from) > MAXH) bad++;
    uint32_t prev = 0; bool firstrec = true;
    for (uint64_t i = OFF[j]; i < OFF[j+1]; i++) { const uint8_t* r = REC+6*i;
      int a = r[0] & 7, b = r[0] >> 3 & 7, which = r[0] >> 6 & 1, R = r[1]; uint32_t sj; memcpy(&sj, r+2, 4);
      uint32_t k = key_of(r); bool ok = a <= b && b < 7 && R >= 1 && R <= 127 && sj < NB && (firstrec || k > prev); prev = k; firstrec = false;
      if (ok) { int place = which ? b : a, keep = which ? a : b; Board to = board_of(sj);
        ok = hard_drop_ok(from, place, to);
        if (ok && __builtin_popcount(to[0]) < __builtin_popcount(from[0])) tetrises++;
        for (int p = 0; ok && p < 7; p++) if (R >> p & 1) { int R2 = R & ~(1 << p); if (!R2) R2 = 127; ok = listed(sj, keep, p, R2); } }
      if (!ok) bad++; checked++; }
  }
  printf("main part: %llu states checked, %llu failures, tallest stack %d, %llu states whose move is a Tetris\n",
         (unsigned long long)checked, (unsigned long long)bad, maxh, (unsigned long long)tetrises);
  // ---- opening ----
  for (uint32_t j = 0; j < NB; j++) { Board b = board_of(j); if (height(b) <= 4) INDEX[b] = j; }
  FILE* f = fopen(argv[2], "r"); int a, b, R, keep, n; uint64_t obad = 0;
  struct Raw { Board g, h; int a, b, R, keep; }; vector<Raw> raw;
  while (fscanf(f, "%d %d %d %d %d", &a, &b, &R, &keep, &n) == 5) { Raw w; w.a = a; w.b = b; w.R = R; w.keep = keep; w.g.fill(0); w.h.fill(0);
    for (int y = 0; y < n; y++) { int row; fscanf(f, "%d", &row); for (int x = 0; x < 10; x++) if (row >> x & 1) w.g[x] |= 1u << y; }
    fscanf(f, "%d", &n); for (int y = 0; y < n; y++) { int row; fscanf(f, "%d", &row); for (int x = 0; x < 10; x++) if (row >> x & 1) w.h[x] |= 1u << y; }
    raw.push_back(w); OPEN[{w.g, min(a, b), max(a, b), R}] = {w.h, keep}; }
  for (auto& w : raw) { int place = w.keep == w.a ? w.b : w.a; bool ok = (w.keep == w.a || w.keep == w.b) && w.R >= 1 && slide_ok(w.g, place, w.h) && height(w.h) <= MAXH;
    for (int p = 0; ok && p < 7; p++) if (w.R >> p & 1) { int R2 = w.R & ~(1 << p); if (!R2) R2 = 127; ok = known(w.h, w.keep, p, R2); }
    if (!ok) obad++; }
  Board empty; empty.fill(0); int starts = 0;
  for (a = 0; a < 7; a++) for (b = 0; b < 7; b++) if (a != b) { starts++; if (!known(empty, a, b, 127 & ~(1<<a) & ~(1<<b))) obad++; }
  printf("opening: %zu positions and %d starting deals checked, %llu failures\n", raw.size(), starts, (unsigned long long)obad);
  bool good = bad == 0 && obad == 0 && checked == NS;
  puts(good ? "VERIFIED: from the empty board, every line clear is a Tetris, forever, for every 7-bag order"
            : "FAILED");
  return good ? 0 : 2;
}
