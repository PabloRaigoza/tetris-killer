// Guideline replay checker. Every move in the certificate is replayed as controller inputs on
// a guideline-rules engine written here from the published rules:
//   10x20 visible field (+ buffer rows), pieces spawn in rows 21-22 in spawn orientation,
//   Super Rotation System (rotation states 0,R,2,L with the standard wall-kick tables),
//   left / right / soft drop / hard drop / hold, lines clear when full, 7-bag.
// Region moves must be reproducible as: [hold] rotate xk, shift xm, hard drop.
// Opening moves may use any input sequence (found by search), e.g. soft drop then slide.
// usage: checker_srs strategy.bin opening.txt
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <map>
#include <set>
#include <tuple>
#include <algorithm>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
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
// region moves: rotate k times (cw), shift, hard drop
static bool simple_inputs(const Field& from, int p, const Field& to) {
  Piece s = spawn(p); if (!fits(from, s)) return false;
  for (int k = 0; k < 4; k++) { Piece q = s; bool ok = true; for (int i = 0; i < k && ok; i++) ok = rotate(from, q, 0); if (!ok) continue;
    for (int dir = -1; dir <= 1; dir += 2) { Piece t = q; for (int m = 0; m < 10; m++) { if (m && !move(from, t, dir, 0)) break;
      Piece d = t; while (move(from, d, 0, -1)); Field g = from; int n = lock(g, d); if ((n == 0 || n == 4) && g == to && !topped(g)) return true; } } }
  return false;
}
// opening moves: any inputs
static bool any_inputs(const Field& from, int p, const Field& to) {
  Piece s = spawn(p); if (!fits(from, s)) return false; set<tuple<int,int,int>> seen; vector<Piece> st = {s}; seen.insert({s.r, s.x, s.y});
  while (!st.empty()) { Piece q = st.back(); st.pop_back();
    for (int a = 0; a < 5; a++) { Piece t = q; bool ok = a == 0 ? move(from, t, -1, 0) : a == 1 ? move(from, t, 1, 0) : a == 2 ? move(from, t, 0, -1) : rotate(from, t, a - 3);
      if (ok && seen.insert({t.r, t.x, t.y}).second) st.push_back(t); }
    Piece d = q; if (!move(from, d, 0, -1)) { Field g = from; if (lock(g, q) == 0 && g == to && !topped(g)) return true; } }
  return false;
}
static const uint8_t* M; static uint32_t NB; static const uint8_t* BRD; static const uint64_t* OFF; static const uint8_t* REC;
static Field field_of(uint32_t j) { Field f; f.fill(0); for (int x = 0; x < 9; x++) for (int y = 0; y < BRD[9*j+x]; y++) f[y] |= 1 << x; return f; }
static inline uint32_t key_of(const uint8_t* r) { return ((uint32_t)((r[0] & 7)*8 + (r[0] >> 3 & 7)) << 7) | r[1]; }
static bool listed(uint32_t j, int a, int b, int R) { if (a > b) swap(a, b); uint32_t k = ((uint32_t)(a*8+b) << 7) | R; uint64_t lo = OFF[j], hi = OFF[j+1];
  while (lo < hi) { uint64_t m = (lo+hi)/2; uint32_t km = key_of(REC+6*m); if (km == k) return true; if (km < k) lo = m+1; else hi = m; } return false; }
int main(int argc, char** argv) {
  build(); int fd = open(argv[1], O_RDONLY); struct stat st; fstat(fd, &st);
  M = (const uint8_t*)mmap(nullptr, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); memcpy(&NB, M+8, 4); uint64_t NS; memcpy(&NS, M+12, 8);
  BRD = M+20; OFF = (const uint64_t*)(BRD + 9ull*NB); REC = (const uint8_t*)(OFF + NB + 1);
  uint64_t bad = 0, checked = 0;
  #pragma omp parallel for schedule(dynamic, 512) reduction(+:bad,checked)
  for (uint32_t j = 0; j < NB; j++) { Field from = field_of(j);
    for (uint64_t i = OFF[j]; i < OFF[j+1]; i++) { const uint8_t* r = REC+6*i; int a = r[0] & 7, b = r[0] >> 3 & 7, which = r[0] >> 6 & 1, R = r[1]; uint32_t sj; memcpy(&sj, r+2, 4);
      int place = which ? b : a, keep = which ? a : b; bool ok = sj < NB && simple_inputs(from, place, field_of(sj));
      for (int p = 0; ok && p < 7; p++) if (R >> p & 1) { int R2 = R & ~(1 << p); if (!R2) R2 = 127; ok = listed(sj, keep, p, R2); }
      bad += !ok; checked++; } }
  printf("region: %llu states replayed with guideline inputs (rotate, shift, hard drop), %llu failures\n", (unsigned long long)checked, (unsigned long long)bad);
  map<Field, uint32_t> INDEX; for (uint32_t j = 0; j < NB; j++) { int mx = 0; for (int x = 0; x < 9; x++) mx = max(mx, (int)BRD[9*j+x]); if (mx <= 4) INDEX[field_of(j)] = j; }
  struct Raw { Field g, h; int a, b, R, keep; }; vector<Raw> raw; set<tuple<Field,int,int,int>> OPEN;
  FILE* f = fopen(argv[2], "r"); int a, b, R, keep, n;
  while (fscanf(f, "%d %d %d %d %d", &a, &b, &R, &keep, &n) == 5) { Raw w; w.a = a; w.b = b; w.R = R; w.keep = keep; w.g.fill(0); w.h.fill(0);
    for (int y = 0; y < n; y++) { int row; fscanf(f, "%d", &row); w.g[y] = row; } fscanf(f, "%d", &n); for (int y = 0; y < n; y++) { int row; fscanf(f, "%d", &row); w.h[y] = row; }
    raw.push_back(w); OPEN.insert({w.g, min(a, b), max(a, b), R}); }
  auto known = [&](const Field& g, int x, int y, int Rr) { if (x > y) swap(x, y); if (OPEN.count({g, x, y, Rr})) return true; auto it = INDEX.find(g); return it != INDEX.end() && listed(it->second, x, y, Rr); };
  uint64_t obad = 0;
  for (auto& w : raw) { int place = w.keep == w.a ? w.b : w.a; bool ok = any_inputs(w.g, place, w.h);
    for (int p = 0; ok && p < 7; p++) if (w.R >> p & 1) { int R2 = w.R & ~(1 << p); if (!R2) R2 = 127; ok = known(w.h, w.keep, p, R2); } obad += !ok; }
  Field empty; empty.fill(0); for (a = 0; a < 7; a++) for (b = 0; b < 7; b++) if (a != b && !known(empty, a, b, 127 & ~(1<<a) & ~(1<<b))) obad++;
  printf("opening: %zu positions replayed with guideline inputs, 42 starting deals, %llu failures\n", raw.size(), (unsigned long long)obad);
  bool good = !bad && !obad && checked == NS; puts(good ? "VERIFIED under guideline mechanics (spawn, SRS, hold, 7-bag)" : "FAILED"); return good ? 0 : 2;
}
