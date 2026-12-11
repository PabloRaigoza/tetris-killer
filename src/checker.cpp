// Standalone certificate checker for "Tetris-only forever" (7-bag, hold, no previews needed).
// It knows nothing about how the certificate was found. It only knows Tetris:
//   * a 10-wide board stored as 10 column bitmasks (bit y = cell at height y),
//   * the 7 tetrominoes as cell sets, rotated by code,
//   * the 7-bag rule and hold.
//
// The certificate lists a set W of situations (board, piece in hold, pieces left in the bag),
// each meaning "the bot has just placed a piece, and this is what it now faces".
// The checker proves that W is a trap the bot can stay in forever:
//   1. For every situation in W and EVERY piece the bag may deal next, the bot (choosing
//      between the dealt piece and the held one) has a plain hard drop that clears 0 or 4
//      lines, keeps the stack at most MAXH high, and lands in a situation of W again.
//   2. The opening: from the empty board, for each of the 42 possible first two pieces, the
//      listed opening moves are physically legal, clear nothing, and every deal leads to
//      another opening position or to a position with a move into W.
// By induction the bot never clears 1-3 lines and never tops out, whatever the bag order.
// The bot's rule is simply: play any hard drop that lands in W.
//
// usage: checker strategy.toc2
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <map>
#include <set>
#include <tuple>
#include <unordered_map>
#include <algorithm>
#include <omp.h>
using namespace std;
typedef array<uint32_t,10> Board;          // column bitmasks
typedef vector<pair<int,int>> Cells;
static const int MAXH = 16, TOP = 20;      // pieces enter at row 20; the stack never exceeds MAXH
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
// every board a plain hard drop of piece p can produce with 0 or 4 lines cleared
static void hard_drops(const Board& from, int p, vector<Board>& out) {
  out.clear();
  for (auto& c : ROT[p]) for (int x0 = 0; x0 < 10; x0++) { if (!fits(from, c, x0, TOP)) continue;
    int y = TOP; while (fits(from, c, x0, y-1)) y--;
    Board g = from; for (auto& q : c) g[x0+q.first] |= 1u << (y+q.second);
    int n = clear_lines(g); if ((n == 0 || n == 4) && height(g) <= MAXH) out.push_back(g); }
}
// opening moves may also slide: rotate in open air, then left/right/down steps; no line clear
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
// ---- certificate ----
static uint32_t NB; static vector<array<uint8_t,9>> HB;        // listed boards as 9 column heights
static vector<uint64_t> W;                                      // 14 words per board, bit (hold*128 + bag)
static unordered_map<uint64_t,uint32_t> INDEX;                  // packed heights -> board number
static inline bool inW(uint32_t j, int o, int R) { int i = o*128+R; return W[14ull*j + (i>>6)] >> (i&63) & 1; }
static Board board_of(uint32_t j) { Board b; for (int x = 0; x < 9; x++) b[x] = (1u << HB[j][x]) - 1; b[9] = 0; return b; }
// number of a real board in the list, or -1 (boards with holes, or anything in the well, are never listed)
static long find_board(const Board& g) {
  if (g[9]) return -1; uint64_t k = 0;
  for (int x = 0; x < 9; x++) { int h = __builtin_popcount(g[x]); if (g[x] != (1u << h) - 1) return -1; k = k << 4 | h; }
  auto it = INDEX.find(k); return it == INDEX.end() ? -1 : (long)it->second;
}
// the bot holds a and b (one held, one just dealt), bag has R left: is there a hard drop into W?
static bool has_move(const Board& g, int a, int b, int R) {
  vector<Board> d;
  for (int t = 0; t < 2; t++) { int place = t ? b : a, keep = t ? a : b; hard_drops(g, place, d);
    for (auto& x : d) { long j = find_board(x); if (j >= 0 && inW(j, keep, R)) return true; } }
  return false;
}
static uint32_t rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: checker strategy.toc2\n"); return 1; }
  build_rot();
  FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
  vector<uint8_t> M; { uint8_t buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) M.insert(M.end(), buf, buf+n); } fclose(f);
  if (M.size() < 28 || memcmp(M.data(), "TOC2", 4)) { puts("bad file"); return 1; }
  int H = M[4], D = M[5]; NB = rd32(&M[8]); uint32_t NS = rd32(&M[12]), LB = rd32(&M[16]), LS = rd32(&M[20]), NO = rd32(&M[24]);
  if (H > MAXH || (uint64_t)28 + LB + LS > M.size()) { puts("bad header"); return 1; }
  // boards: walk all valid height vectors in lexicographic order, keep the listed ones
  { HB.resize(NB); const uint8_t* p = &M[28]; const uint8_t* end = p + LB; uint32_t j = 0; uint64_t skip = 0; bool have = false; int h[9];
    auto next_gap = [&]() { if (j >= NB || p >= end) { have = false; return; } skip = 0; int sh = 0; while (p < end) { uint8_t c = *p++; skip |= (uint64_t)(c & 127) << sh; sh += 7; if (!(c & 128)) break; } have = true; };
    next_gap();
    auto rec = [&](auto&& self, int i, int sum) -> void {
      if (!have) return;
      if (i == 9) { if (sum & 3) return; if (skip) { skip--; return; } for (int x = 0; x < 9; x++) HB[j][x] = h[x]; j++; next_gap(); return; }
      int lo = i ? max(0, h[i-1]-D) : 0, hi = i ? min(H, h[i-1]+D) : H;
      for (int g = lo; g <= hi && have; g++) { h[i] = g; self(self, i+1, sum+g); } };
    rec(rec, 0, 0);
    if (j != NB || p != end) { puts("bad board list"); return 1; } }
  for (uint32_t j = 0; j < NB; j++) { uint64_t k = 0; for (int x = 0; x < 9; x++) k = k << 4 | HB[j][x]; INDEX[k] = j; }
  if (INDEX.size() != NB) { puts("duplicate boards"); return 1; }
  // states
  { W.assign(14ull*NB, 0); const uint8_t* p = &M[28+LB]; const uint8_t* end = p + LS; uint64_t ns = 0; bool ok = true;
    for (uint32_t j = 0; j < NB && ok; j++) { if (p >= end) { ok = false; break; } int hm = *p++; if (hm == 0 || hm > 127) ok = false;
      for (int o = 0; o < 7 && ok; o++) if (hm >> o & 1) { int prev = 0; for (;;) { if (p >= end) { ok = false; break; } int c = *p++, R = c & 127; if (R <= prev) { ok = false; break; } prev = R;
        int i = o*128+R; W[14ull*j + (i>>6)] |= 1ull << (i&63); ns++; if (c & 128) break; } } }
    if (!ok || p != end || ns != NS) { puts("bad state list"); return 1; } }
  printf("certificate: %u situations on %u boards, %u opening positions, %zu bytes\n", NS, NB, NO, M.size());
  // ---- 1. W is closed ----
  uint64_t bad = 0, checked = 0, deals = 0; int maxh = 0;
  #pragma omp parallel for schedule(dynamic, 1024) reduction(+:bad,checked,deals) reduction(max:maxh)
  for (uint32_t j = 0; j < NB; j++) {
    Board from = board_of(j); maxh = max(maxh, height(from));
    vector<long> tgt[7]; vector<Board> d;        // boards of the list reachable by a hard drop of each piece
    for (int p = 0; p < 7; p++) { hard_drops(from, p, d); for (auto& g : d) { long t = find_board(g); if (t >= 0) tgt[p].push_back(t); } }
    for (int o = 0; o < 7; o++) for (int R = 1; R < 128; R++) if (inW(j, o, R)) { bool ok = height(from) <= MAXH;
      for (int r = 0; ok && r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1 << r); if (!R2) R2 = 127; bool mv = false; deals++;
        for (long t : tgt[o]) if (inW(t, r, R2)) { mv = true; break; }          // place the held piece, keep the new one
        if (!mv) for (long t : tgt[r]) if (inW(t, o, R2)) { mv = true; break; } // place the new piece, keep the hold
        ok = mv; }
      if (!ok) bad++; checked++; }
  }
  printf("region: %llu situations checked against %llu deals, %llu failures, tallest stack %d\n",
         (unsigned long long)checked, (unsigned long long)deals, (unsigned long long)bad, maxh);
  // ---- 2. opening ----
  struct Raw { Board g, h; int a, b, R, keep; }; vector<Raw> raw; set<tuple<Board,int,int,int>> OPEN;
  { const uint8_t* p = &M[28+LB+LS]; const uint8_t* end = M.data() + M.size(); bool ok = true;
    for (uint32_t i = 0; i < NO && ok; i++) { Raw w; w.g.fill(0); w.h.fill(0); if (end - p < 5) { ok = false; break; }
      w.a = p[0]; w.b = p[1]; w.R = p[2]; w.keep = p[3]; p += 4;
      for (int k = 0; k < 2 && ok; k++) { if (p >= end) { ok = false; break; } int n = *p++; if (n > MAXH || end - p < 2*n) { ok = false; break; }
        for (int y = 0; y < n; y++) { int row = p[0] | p[1] << 8; p += 2; if (row >> 10) ok = false; for (int x = 0; x < 10; x++) if (row >> x & 1) (k ? w.h : w.g)[x] |= 1u << y; } }
      if (w.a > 6 || w.b > 6 || w.R > 127) ok = false;
      raw.push_back(w); OPEN.insert({w.g, min(w.a, w.b), max(w.a, w.b), w.R}); }
    if (!ok || p != end) { puts("bad opening list"); return 1; } }
  auto known = [&](const Board& g, int a, int b, int R) { return OPEN.count({g, min(a, b), max(a, b), R}) || has_move(g, a, b, R); };
  uint64_t obad = 0;
  for (auto& w : raw) { int place = w.keep == w.a ? w.b : w.a; bool ok = (w.keep == w.a || w.keep == w.b) && w.R >= 1 && slide_ok(w.g, place, w.h) && height(w.h) <= MAXH;
    for (int p = 0; ok && p < 7; p++) if (w.R >> p & 1) { int R2 = w.R & ~(1 << p); if (!R2) R2 = 127; ok = known(w.h, w.keep, p, R2); }
    if (!ok) obad++; }
  Board empty; empty.fill(0); int starts = 0;
  for (int a = 0; a < 7; a++) for (int b = 0; b < 7; b++) if (a != b) { starts++; if (!known(empty, a, b, 127 & ~(1<<a) & ~(1<<b))) obad++; }
  printf("opening: %zu positions and %d starting deals checked, %llu failures\n", raw.size(), starts, (unsigned long long)obad);
  bool good = bad == 0 && obad == 0 && checked == NS;
  puts(good ? "VERIFIED: from the empty board, every line clear is a Tetris, forever, for every 7-bag order"
            : "FAILED");
  return good ? 0 : 2;
}
