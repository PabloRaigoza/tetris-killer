// Guideline replay checker for the compact certificate (TOC2). Same claim as checker.cpp, but
// every move is replayed as controller inputs on a guideline-rules engine written here from
// the published rules:
//   10 columns, 20 visible rows (+ buffer rows), pieces spawn in rows 21-22 in spawn
//   orientation, Super Rotation System (states 0,R,2,L with the standard wall-kick tables),
//   left / right / soft drop / hard drop / hold, lines clear when full, 7-bag.
// Region moves must be reproducible as: [hold] rotate clockwise k times, shift, hard drop.
// Opening moves may use any input sequence (found by search), e.g. soft drop then slide.
// Shares no rules code with checker.cpp (rows instead of columns, SRS boxes instead of cell sets).
// usage: checker_srs strategy.toc2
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
static const int ROWS = 40, VISIBLE = 20;
typedef array<uint16_t, ROWS> Field;                 // rows bottom-up, bit x = column x
struct Shape { int n; int c[4][4][2]; };            // [rotation][cell] = (cx, cy) inside the n x n box, cy down
static Shape SH[7];
static const int ST0[7][4][2] = {                    // I O T S Z J L in spawn orientation
  {{0,1},{1,1},{2,1},{3,1}}, {{0,0},{1,0},{0,1},{1,1}}, {{1,0},{0,1},{1,1},{2,1}},
  {{1,0},{2,0},{0,1},{1,1}}, {{0,0},{1,0},{1,1},{2,1}}, {{0,0},{0,1},{1,1},{2,1}}, {{2,0},{0,1},{1,1},{2,1}} };
static const int BOXN[7] = {4, 2, 3, 3, 3, 3, 3};
// wall kicks (dx right, dy up), indexed [from state][cw=0 / ccw=1][test]
static const int KJ[4][2][5][2] = {
 {{{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}, {{0,0},{1,0},{1,1},{0,-2},{1,-2}}},      // 0->R, 0->L
 {{{0,0},{1,0},{1,-1},{0,2},{1,2}},     {{0,0},{1,0},{1,-1},{0,2},{1,2}}},       // R->2, R->0
 {{{0,0},{1,0},{1,1},{0,-2},{1,-2}},    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}},   // 2->L, 2->R
 {{{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},  {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}}} };  // L->0, L->2
static const int KI[4][2][5][2] = {
 {{{0,0},{-2,0},{1,0},{-2,-1},{1,2}},   {{0,0},{-1,0},{2,0},{-1,2},{2,-1}}},     // 0->R, 0->L
 {{{0,0},{-1,0},{2,0},{-1,2},{2,-1}},   {{0,0},{2,0},{-1,0},{2,1},{-1,-2}}},     // R->2, R->0
 {{{0,0},{2,0},{-1,0},{2,1},{-1,-2}},   {{0,0},{1,0},{-2,0},{1,-2},{-2,1}}},     // 2->L, 2->R
 {{{0,0},{1,0},{-2,0},{1,-2},{-2,1}},   {{0,0},{-2,0},{1,0},{-2,-1},{1,2}}} };   // L->0, L->2
static void build() { for (int p = 0; p < 7; p++) { int n = SH[p].n = BOXN[p]; memcpy(SH[p].c[0], ST0[p], sizeof(ST0[p]));
  for (int r = 1; r < 4; r++) for (int i = 0; i < 4; i++) { SH[p].c[r][i][0] = n-1-SH[p].c[r-1][i][1]; SH[p].c[r][i][1] = SH[p].c[r-1][i][0]; } } }
struct Piece { int p, r, x, y; };                    // box top-left at column x, row y
static bool fits(const Field& f, const Piece& q) { for (int i = 0; i < 4; i++) { int x = q.x+SH[q.p].c[q.r][i][0], y = q.y-SH[q.p].c[q.r][i][1];
  if (x < 0 || x > 9 || y < 0 || y >= ROWS || (f[y] >> x & 1)) return false; } return true; }
static Piece spawn(int p) { return {p, 0, p == 1 ? 4 : 3, 21}; }
static bool move(const Field& f, Piece& q, int dx, int dy) { Piece t = q; t.x += dx; t.y += dy; if (!fits(f, t)) return false; q = t; return true; }
static bool rotate(const Field& f, Piece& q, int ccw) { if (q.p == 1) return true; int to = (q.r + (ccw ? 3 : 1)) & 3; auto K = q.p == 0 ? KI : KJ;
  for (int k = 0; k < 5; k++) { Piece t = {q.p, to, q.x + K[q.r][ccw][k][0], q.y + K[q.r][ccw][k][1]}; if (fits(f, t)) { q = t; return true; } } return false; }
static int lock(Field& f, const Piece& q) { for (int i = 0; i < 4; i++) f[q.y-SH[q.p].c[q.r][i][1]] |= 1 << (q.x+SH[q.p].c[q.r][i][0]);
  int n = 0, w = 0; for (int y = 0; y < ROWS; y++) { if (f[y] == 1023) n++; else f[w++] = f[y]; } for (; w < ROWS; w++) f[w] = 0; return n; }
static bool topped(const Field& f) { for (int y = VISIBLE; y < ROWS; y++) if (f[y]) return true; return false; }
// region moves: spawn, rotate k times clockwise, shift, hard drop; 0 or 4 lines; nothing above the visible field
static void simple_moves(const Field& from, int p, vector<Field>& out) {
  out.clear(); Piece s = spawn(p); if (!fits(from, s)) return;
  for (int k = 0; k < 4; k++) { Piece q = s; bool ok = true; for (int i = 0; i < k && ok; i++) ok = rotate(from, q, 0); if (!ok) continue;
    for (int dir = -1; dir <= 1; dir += 2) { Piece t = q; for (int m = 0; m < 10; m++) { if (m && !move(from, t, dir, 0)) break;
      Piece d = t; while (move(from, d, 0, -1)); Field g = from; int n = lock(g, d); if ((n == 0 || n == 4) && !topped(g)) out.push_back(g); } } }
}
// opening moves: any inputs, no line clear
static bool any_inputs(const Field& from, int p, const Field& to) {
  Piece s = spawn(p); if (!fits(from, s)) return false; set<tuple<int,int,int>> seen; vector<Piece> st = {s}; seen.insert({s.r, s.x, s.y});
  while (!st.empty()) { Piece q = st.back(); st.pop_back();
    for (int a = 0; a < 5; a++) { Piece t = q; bool ok = a == 0 ? move(from, t, -1, 0) : a == 1 ? move(from, t, 1, 0) : a == 2 ? move(from, t, 0, -1) : rotate(from, t, a - 3);
      if (ok && seen.insert({t.r, t.x, t.y}).second) st.push_back(t); }
    Piece d = q; if (!move(from, d, 0, -1)) { Field g = from; if (lock(g, q) == 0 && g == to && !topped(g)) return true; } }
  return false;
}
// ---- certificate ----
static uint32_t NB; static vector<array<uint8_t,9>> HB; static vector<uint64_t> W; static unordered_map<uint64_t,uint32_t> INDEX;
static inline bool inW(uint32_t j, int o, int R) { int i = o*128+R; return W[14ull*j + (i>>6)] >> (i&63) & 1; }
static Field field_of(uint32_t j) { Field f; f.fill(0); for (int x = 0; x < 9; x++) for (int y = 0; y < HB[j][x]; y++) f[y] |= 1 << x; return f; }
static long find_field(const Field& f) {          // listed board number, or -1 (holes or a used well are never listed)
  int h[9] = {0}; for (int y = 0; y < ROWS; y++) { if (f[y] >> 9 & 1) return -1; for (int x = 0; x < 9; x++) if (f[y] >> x & 1) { if (h[x] != y) return -1; h[x] = y+1; } }
  uint64_t k = 0; for (int x = 0; x < 9; x++) { if (h[x] > 15) return -1; k = k << 4 | h[x]; }
  auto it = INDEX.find(k); return it == INDEX.end() ? -1 : (long)it->second;
}
static bool has_move(const Field& g, int a, int b, int R) { vector<Field> d;
  for (int t = 0; t < 2; t++) { int place = t ? b : a, keep = t ? a : b; simple_moves(g, place, d);
    for (auto& x : d) { long j = find_field(x); if (j >= 0 && inW(j, keep, R)) return true; } }
  return false; }
static uint32_t rd32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
int main(int argc, char** argv) {
  if (argc < 2) { fprintf(stderr, "usage: checker_srs strategy.toc2\n"); return 1; }
  build();
  FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
  vector<uint8_t> M; { uint8_t buf[65536]; size_t n; while ((n = fread(buf, 1, sizeof buf, f)) > 0) M.insert(M.end(), buf, buf+n); } fclose(f);
  if (M.size() < 28 || memcmp(M.data(), "TOC2", 4)) { puts("bad file"); return 1; }
  int H = M[4], D = M[5]; NB = rd32(&M[8]); uint32_t NS = rd32(&M[12]), LB = rd32(&M[16]), LS = rd32(&M[20]), NO = rd32(&M[24]);
  if (H > 15 || (uint64_t)28 + LB + LS > M.size()) { puts("bad header"); return 1; }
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
  { W.assign(14ull*NB, 0); const uint8_t* p = &M[28+LB]; const uint8_t* end = p + LS; uint64_t ns = 0; bool ok = true;
    for (uint32_t j = 0; j < NB && ok; j++) { if (p >= end) { ok = false; break; } int hm = *p++; if (hm == 0 || hm > 127) ok = false;
      for (int o = 0; o < 7 && ok; o++) if (hm >> o & 1) { int prev = 0; for (;;) { if (p >= end) { ok = false; break; } int c = *p++, R = c & 127; if (R <= prev) { ok = false; break; } prev = R;
        int i = o*128+R; W[14ull*j + (i>>6)] |= 1ull << (i&63); ns++; if (c & 128) break; } } }
    if (!ok || p != end || ns != NS) { puts("bad state list"); return 1; } }
  uint64_t bad = 0, checked = 0, deals = 0;
  #pragma omp parallel for schedule(dynamic, 512) reduction(+:bad,checked,deals)
  for (uint32_t j = 0; j < NB; j++) { Field from = field_of(j); vector<long> tgt[7]; vector<Field> d;
    for (int p = 0; p < 7; p++) { simple_moves(from, p, d); for (auto& g : d) { long t = find_field(g); if (t >= 0) tgt[p].push_back(t); } }
    for (int o = 0; o < 7; o++) for (int R = 1; R < 128; R++) if (inW(j, o, R)) { bool ok = true;
      for (int r = 0; ok && r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1 << r); if (!R2) R2 = 127; bool mv = false; deals++;
        for (long t : tgt[o]) if (inW(t, r, R2)) { mv = true; break; }
        if (!mv) for (long t : tgt[r]) if (inW(t, o, R2)) { mv = true; break; }
        ok = mv; }
      bad += !ok; checked++; } }
  printf("region: %llu situations, %llu deals replayed with guideline inputs (rotate, shift, hard drop), %llu failures\n",
         (unsigned long long)checked, (unsigned long long)deals, (unsigned long long)bad);
  struct Raw { Field g, h; int a, b, R, keep; }; vector<Raw> raw; set<tuple<Field,int,int,int>> OPEN;
  { const uint8_t* p = &M[28+LB+LS]; const uint8_t* end = M.data() + M.size(); bool ok = true;
    for (uint32_t i = 0; i < NO && ok; i++) { Raw w; w.g.fill(0); w.h.fill(0); if (end - p < 5) { ok = false; break; }
      w.a = p[0]; w.b = p[1]; w.R = p[2]; w.keep = p[3]; p += 4;
      for (int k = 0; k < 2 && ok; k++) { if (p >= end) { ok = false; break; } int n = *p++; if (n > VISIBLE || end - p < 2*n) { ok = false; break; }
        for (int y = 0; y < n; y++) { int row = p[0] | p[1] << 8; if (row >> 10) ok = false; (k ? w.h : w.g)[y] = row & 1023; p += 2; } }
      if (w.a > 6 || w.b > 6 || w.R > 127) ok = false;
      raw.push_back(w); OPEN.insert({w.g, min(w.a, w.b), max(w.a, w.b), w.R}); }
    if (!ok || p != end) { puts("bad opening list"); return 1; } }
  auto known = [&](const Field& g, int x, int y, int Rr) { return OPEN.count({g, min(x, y), max(x, y), Rr}) || has_move(g, x, y, Rr); };
  uint64_t obad = 0;
  for (auto& w : raw) { int place = w.keep == w.a ? w.b : w.a; bool ok = (w.keep == w.a || w.keep == w.b) && w.R >= 1 && any_inputs(w.g, place, w.h);
    for (int p = 0; ok && p < 7; p++) if (w.R >> p & 1) { int R2 = w.R & ~(1 << p); if (!R2) R2 = 127; ok = known(w.h, w.keep, p, R2); } obad += !ok; }
  Field empty; empty.fill(0); for (int a = 0; a < 7; a++) for (int b = 0; b < 7; b++) if (a != b && !known(empty, a, b, 127 & ~(1<<a) & ~(1<<b))) obad++;
  printf("opening: %zu positions replayed with guideline inputs, 42 starting deals, %llu failures\n", raw.size(), (unsigned long long)obad);
  bool good = !bad && !obad && checked == NS; puts(good ? "VERIFIED under guideline mechanics (spawn, SRS, hold, 7-bag)" : "FAILED"); return good ? 0 : 2;
}
