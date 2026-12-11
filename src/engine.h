// engine.h: guideline placement engine on a real cell grid, for the solvers that go beyond
// "hole-free stack + plain hard drop". The checkers do not include this file.
//
// Field  : rows bottom-up, bit x = column x (0..9).
// Moves  : HARD  = spawn, rotate, shift, hard drop
//          SLIDE = rotate at spawn height, then any left / right / down steps (tucks under overhangs)
//          SPIN  = any guideline inputs: left, right, soft drop, rotate either way with SRS wall
//                  kicks at any time (includes every T-spin, S/Z/J/L/I spin and kick-tuck)
// A placement is kept only if it clears 0 or 4 lines and the result satisfies the Limits.
#pragma once
#include <cstdint>
#include <cstring>
#include <array>
#include <vector>
#include <algorithm>
namespace eng {
static const int ROWS = 24;
typedef std::array<uint16_t, ROWS> Field;
enum Mode { HARD = 0, SLIDE = 1, SPIN = 2 };
struct Limits { int maxh = 12;      // tallest column after the move
                int holes = 0;      // max empty cells that have a filled cell above them in the same column
                int well = -1; };   // fixed well column (kept empty except by the 4-line clear), or -1 for none
struct Shape { int n; int c[4][4][2]; };
static Shape SH[7];
static const int ST0[7][4][2] = {   // I O T S Z J L in spawn orientation, (cx, cy) in the box, cy down
  {{0,1},{1,1},{2,1},{3,1}}, {{0,0},{1,0},{0,1},{1,1}}, {{1,0},{0,1},{1,1},{2,1}},
  {{1,0},{2,0},{0,1},{1,1}}, {{0,0},{1,0},{1,1},{2,1}}, {{0,0},{0,1},{1,1},{2,1}}, {{2,0},{0,1},{1,1},{2,1}} };
static const int BOXN[7] = {4, 2, 3, 3, 3, 3, 3};
static const int KJ[4][2][5][2] = {   // wall kicks (dx right, dy up), [from state][cw=0 / ccw=1][test]
 {{{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}, {{0,0},{1,0},{1,1},{0,-2},{1,-2}}},
 {{{0,0},{1,0},{1,-1},{0,2},{1,2}},     {{0,0},{1,0},{1,-1},{0,2},{1,2}}},
 {{{0,0},{1,0},{1,1},{0,-2},{1,-2}},    {{0,0},{-1,0},{-1,1},{0,-2},{-1,-2}}},
 {{{0,0},{-1,0},{-1,-1},{0,2},{-1,2}},  {{0,0},{-1,0},{-1,-1},{0,2},{-1,2}}} };
static const int KI[4][2][5][2] = {
 {{{0,0},{-2,0},{1,0},{-2,-1},{1,2}},   {{0,0},{-1,0},{2,0},{-1,2},{2,-1}}},
 {{{0,0},{-1,0},{2,0},{-1,2},{2,-1}},   {{0,0},{2,0},{-1,0},{2,1},{-1,-2}}},
 {{{0,0},{2,0},{-1,0},{2,1},{-1,-2}},   {{0,0},{1,0},{-2,0},{1,-2},{-2,1}}},
 {{{0,0},{1,0},{-2,0},{1,-2},{-2,1}},   {{0,0},{-2,0},{1,0},{-2,-1},{1,2}}} };
static void init() { for (int p = 0; p < 7; p++) { int n = SH[p].n = BOXN[p]; memcpy(SH[p].c[0], ST0[p], sizeof(ST0[p]));
  for (int r = 1; r < 4; r++) for (int i = 0; i < 4; i++) { SH[p].c[r][i][0] = n-1-SH[p].c[r-1][i][1]; SH[p].c[r][i][1] = SH[p].c[r-1][i][0]; } } }
struct Piece { int p, r, x, y; };
static inline bool fits(const Field& f, const Piece& q) { for (int i = 0; i < 4; i++) { int x = q.x+SH[q.p].c[q.r][i][0], y = q.y-SH[q.p].c[q.r][i][1];
  if (x < 0 || x > 9 || y < 0 || y >= ROWS || (f[y] >> x & 1)) return false; } return true; }
static inline Piece spawn(int p) { return {p, 0, p == 1 ? 4 : 3, 21}; }
static inline bool shift(const Field& f, Piece& q, int dx, int dy) { Piece t = q; t.x += dx; t.y += dy; if (!fits(f, t)) return false; q = t; return true; }
static inline bool rotate(const Field& f, Piece& q, int ccw) { if (q.p == 1) return true; int to = (q.r + (ccw ? 3 : 1)) & 3; auto K = q.p == 0 ? KI : KJ;
  for (int k = 0; k < 5; k++) { Piece t = {q.p, to, q.x + K[q.r][ccw][k][0], q.y + K[q.r][ccw][k][1]}; if (fits(f, t)) { q = t; return true; } } return false; }
static inline int lock(Field& f, const Piece& q) { for (int i = 0; i < 4; i++) f[q.y-SH[q.p].c[q.r][i][1]] |= 1 << (q.x+SH[q.p].c[q.r][i][0]);
  int n = 0, w = 0; for (int y = 0; y < ROWS; y++) { if (f[y] == 1023) n++; else f[w++] = f[y]; } for (; w < ROWS; w++) f[w] = 0; return n; }
static inline int height(const Field& f) { int h = 0; for (int y = 0; y < ROWS; y++) if (f[y]) h = y+1; return h; }
static inline int holes(const Field& f) { int n = 0; uint16_t above = 0; for (int y = ROWS-1; y >= 0; y--) { n += __builtin_popcount(above & ~f[y] & 1023); above |= f[y]; } return n; }
struct Move { Field f; int lines; Piece at; };
// all distinct results of placing piece p on field `from`
static inline void moves(const Field& from, int p, Mode mode, const Limits& L, std::vector<Move>& out) {
  out.clear(); Piece s = spawn(p); if (!fits(from, s)) return;
  static thread_local std::vector<uint32_t> seenKey; seenKey.clear();
  auto consider = [&](const Piece& q) {            // q rests on something
    uint8_t c[4]; for (int i = 0; i < 4; i++) c[i] = (q.y-SH[p].c[q.r][i][1])*10 + q.x+SH[p].c[q.r][i][0];
    std::sort(c, c+4); uint32_t key = c[0] | c[1] << 8 | c[2] << 16 | (uint32_t)c[3] << 24;
    if (std::find(seenKey.begin(), seenKey.end(), key) != seenKey.end()) return; seenKey.push_back(key);
    Move m; m.f = from; m.at = q; m.lines = lock(m.f, q);
    if (m.lines != 0 && m.lines != 4) return;
    if (height(m.f) > L.maxh || holes(m.f) > L.holes) return;
    if (L.well >= 0) { if (m.lines == 0) { for (int i = 0; i < 4; i++) if (c[i] % 10 == L.well) return; } }
    out.push_back(m); };
  if (mode == HARD) {
    for (int k = 0; k < 4; k++) { Piece q = s; bool ok = true; for (int i = 0; i < k && ok; i++) ok = rotate(from, q, 0); if (!ok) continue;
      for (int dir = -1; dir <= 1; dir += 2) { Piece t = q; for (int m = 0; m < 10; m++) { if (m && !shift(from, t, dir, 0)) break; Piece d = t; while (shift(from, d, 0, -1)); consider(d); } } }
    return; }
  static thread_local std::vector<Piece> st; static thread_local uint8_t seen[4][16][ROWS+4]; memset(seen, 0, sizeof seen); st.clear();
  auto push = [&](const Piece& q) { uint8_t& v = seen[q.r][q.x+4][q.y]; if (!v) { v = 1; st.push_back(q); } };
  if (mode == SLIDE) { for (int k = 0; k < 4; k++) { Piece q = s; bool ok = true; for (int i = 0; i < k && ok; i++) ok = rotate(from, q, 0); if (ok) push(q); } }
  else push(s);
  while (!st.empty()) { Piece q = st.back(); st.pop_back(); Piece t;
    t = q; if (shift(from, t, -1, 0)) push(t); t = q; if (shift(from, t, 1, 0)) push(t);
    t = q; if (shift(from, t, 0, -1)) push(t); else consider(q);
    if (mode == SPIN) { t = q; if (rotate(from, t, 0)) push(t); t = q; if (rotate(from, t, 1)) push(t); } }
}
static inline Field from_heights(const int* h, int ncols = 9) { Field f; f.fill(0); for (int x = 0; x < ncols; x++) for (int y = 0; y < h[x]; y++) f[y] |= 1 << x; return f; }
}
