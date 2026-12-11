// fsolve: forward-search solver for the "every line clear is 4 lines" safety game on real
// cell grids (engine.h), so it can use slides and spins, boards with covered cells, and a
// well anywhere. It explores only what the bot's own choices reach, from the empty board.
//
// Piece-level game (K = 0 or 1 previews): a state is what the bot faces after its move:
//   (board, hold piece or none, preview piece if K=1, pieces left in the bag).
//   The bag reveals one piece; the bot answers with one placement (or, with an empty hold,
//   by stashing the piece). The bot starts with an empty hold.
// Search: every state picks one answer per revealed piece, preferring states already in the
// set, then cleaner / lower / flatter boards. A state with no answer for some piece is LOST;
// everything that chose it picks again. The result is a closed set (a strategy) or, if the
// start is LOST, a proof that no strategy exists inside the given limits.
//
// usage: fsolve K hold|nohold hard|slide|spin MAXH HOLES WELL(-1 = anywhere) [max_states]
#include "engine.h"
#include <cstdio>
#include <cstdlib>
#include <unordered_map>
#include <chrono>
using namespace std; typedef uint64_t u64; typedef uint32_t u32;
static const u32 NONE = ~0u;
struct BKey { uint16_t r[16]; bool operator==(const BKey& o) const { return !memcmp(r, o.r, 32); } };
struct BHash { size_t operator()(const BKey& k) const { u64 h = 1469598103934665603ull; for (int i = 0; i < 16; i++) { h ^= k.r[i]; h *= 1099511628211ull; } return h ^ (h >> 29); } };
static vector<BKey> BK; static vector<u32> BScore; static unordered_map<BKey, u32, BHash> BIdx;
struct BSucc { u32 off[8]; bool done = false; }; static vector<BSucc> BS; static vector<u32> POOL;
static eng::Mode MODE; static eng::Limits LIM; static int K; static bool HOLD;
static u32 intern(const eng::Field& f) { BKey k; for (int i = 0; i < 16; i++) k.r[i] = f[i];
  auto it = BIdx.find(k); if (it != BIdx.end()) return it->second;
  int hs[10], mx = 0, bump = 0; for (int x = 0; x < 10; x++) { hs[x] = 0; for (int y = 0; y < 16; y++) if (f[y] >> x & 1) hs[x] = y+1; mx = max(mx, hs[x]); }
  int lo = 99; for (int x = 0; x < 10; x++) lo = min(lo, hs[x]); for (int x = 1; x < 10; x++) if (hs[x] > lo && hs[x-1] > lo) bump += abs(hs[x]-hs[x-1]);
  u32 id = BK.size(); BK.push_back(k); BScore.push_back(eng::holes(f)*4096 + mx*64 + min(bump, 63)); BS.emplace_back(); BIdx.emplace(k, id); return id; }
static void ensure(u32 b) { if (BS[b].done) return; eng::Field f; f.fill(0); for (int i = 0; i < 16; i++) f[i] = BK[b].r[i]; vector<eng::Move> mv; u32 off[8];
  for (int p = 0; p < 7; p++) { off[p] = POOL.size(); eng::moves(f, p, MODE, LIM, mv); for (auto& m : mv) { u32 t = intern(m.f); POOL.push_back(t); } } off[7] = POOL.size();
  memcpy(BS[b].off, off, sizeof off); BS[b].done = true; }
// state key: board | hold+1 | preview+1 | bag
static inline u64 skey(u32 b, int hold, int q, int R) { return (u64)b << 16 | (u64)(hold+1) << 12 | (u64)(q+1) << 8 | R; }
static unordered_map<u64, u32> SIdx; static vector<u64> SK; static vector<uint8_t> LOST; static vector<array<u32,7>> CH; static vector<vector<u32>> PRED; static vector<u32> work;
static u32 make_state(u64 k) { u32 id = SK.size(); SK.push_back(k); LOST.push_back(0); CH.push_back({NONE,NONE,NONE,NONE,NONE,NONE,NONE}); PRED.emplace_back(); SIdx.emplace(k, id); work.push_back(id); return id; }
// pick an answer for state X when the bag reveals r
static u32 choose(u32 X, int r) {
  u64 k = SK[X]; u32 b = k >> 16; int hold = (int)(k >> 12 & 15) - 1, q = (int)(k >> 8 & 15) - 1, R = k & 127; int R2 = R & ~(1 << r); if (!R2) R2 = 127;
  u64 bestKey = 0; u64 bestRank = ~0ull; bool found = false;
  auto cand = [&](u32 b2, int h2, int q2) { u64 ck = skey(b2, h2, q2, R2); auto it = SIdx.find(ck); u64 rank;
    if (it != SIdx.end()) { if (LOST[it->second]) return; rank = BScore[b2]; } else rank = (1ull << 40) | BScore[b2];
    if (rank < bestRank) { bestRank = rank; bestKey = ck; found = true; } };
  if (K == 1 && q < 0) cand(b, hold, r);                       // first preview arrives, nothing to place yet
  else { int cur = K ? q : r, q2 = K ? r : -1; ensure(b);
    for (u32 e = BS[b].off[cur]; e < BS[b].off[cur+1]; e++) cand(POOL[e], hold, q2);
    if (HOLD) { if (hold >= 0) { for (u32 e = BS[b].off[hold]; e < BS[b].off[hold+1]; e++) cand(POOL[e], cur, q2); } else cand(b, cur, q2); } }
  if (!found) return NONE;
  auto it = SIdx.find(bestKey); u32 t = it != SIdx.end() ? it->second : make_state(bestKey);
  CH[X][r] = t; PRED[t].push_back(X); return t;
}
int main(int argc, char** argv) {
  if (argc < 7) { fprintf(stderr, "usage: fsolve K hold|nohold hard|slide|spin MAXH HOLES WELL [max_states]\n"); return 1; }
  K = atoi(argv[1]); HOLD = !strcmp(argv[2], "hold"); MODE = !strcmp(argv[3], "hard") ? eng::HARD : !strcmp(argv[3], "slide") ? eng::SLIDE : eng::SPIN;
  LIM.maxh = atoi(argv[4]); LIM.holes = atoi(argv[5]); LIM.well = atoi(argv[6]); u64 maxStates = argc > 7 ? atoll(argv[7]) : 40000000;
  if (K != 0 && K != 1) { fprintf(stderr, "piece-level search handles K = 0 or 1\n"); return 1; }
  eng::init(); auto t0 = chrono::steady_clock::now(); auto el = [&] { return chrono::duration<double>(chrono::steady_clock::now()-t0).count(); };
  eng::Field e; e.fill(0); u32 X0 = make_state(skey(intern(e), -1, -1, 127)); u64 lostN = 0, expanded = 0; bool budget = false; vector<u32> ls;
  while (!work.empty() && !LOST[X0]) { u32 X = work.back(); work.pop_back(); if (LOST[X]) continue; int R = SK[X] & 127; bool dead = false;
    for (int r = 0; r < 7 && !dead; r++) if (R >> r & 1) { u32 c = CH[X][r]; if (c != NONE && !LOST[c]) continue; if (choose(X, r) == NONE) dead = true; }
    expanded++;
    if (dead) { ls.push_back(X); LOST[X] = 1;
      while (!ls.empty()) { u32 Z = ls.back(); ls.pop_back(); lostN++; vector<u32> pr; pr.swap(PRED[Z]);
        for (u32 Y : pr) { if (LOST[Y]) continue; int RY = SK[Y] & 127; for (int r = 0; r < 7; r++) if ((RY >> r & 1) && CH[Y][r] == Z) { if (choose(Y, r) == NONE) { LOST[Y] = 1; ls.push_back(Y); break; } } } } }
    if ((expanded & 0xfffff) == 0) { fprintf(stderr, "\r[%5.0fs] states %zu  lost %llu  boards %zu  queue %zu   ", el(), SK.size(), (unsigned long long)lostN, BK.size(), work.size()); }
    if (SK.size() > maxStates) { budget = true; break; } }
  fprintf(stderr, "\n");
  printf("K=%d %s %s maxh=%d holes<=%d well=%d: ", K, HOLD ? "hold" : "nohold", argv[3], LIM.maxh, LIM.holes, LIM.well);
  if (budget) { printf("UNDETERMINED (state budget %llu reached; %llu lost, %zu boards, %.0fs)\n", (unsigned long long)maxStates, (unsigned long long)lostN, BK.size(), el()); return 3; }
  if (LOST[X0]) { printf("NO STRATEGY inside these limits (exhaustive: %zu states examined, %zu boards, %.0fs)\n", SK.size(), BK.size(), el()); return 2; }
  // the strategy = everything reachable from the start through the chosen answers
  vector<uint8_t> in(SK.size(), 0); vector<u32> st = {X0}; in[X0] = 1; u64 ns = 0, bad = 0; unordered_map<u32, int> boards; int maxh = 0, maxholes = 0;
  while (!st.empty()) { u32 X = st.back(); st.pop_back(); ns++; u32 b = SK[X] >> 16; boards[b]++; int R = SK[X] & 127;
    for (int r = 0; r < 7; r++) if (R >> r & 1) { u32 c = CH[X][r]; if (c == NONE || LOST[c]) { bad++; continue; } if (!in[c]) { in[c] = 1; st.push_back(c); } } }
  for (auto& kv : boards) { maxh = max(maxh, (int)(BScore[kv.first] >> 6 & 63)); maxholes = max(maxholes, (int)(BScore[kv.first] >> 12)); }
  printf("%s  strategy: %llu states on %zu boards, tallest %d, most covered cells %d  (searched %zu states, %llu lost, %.0fs)\n",
         bad ? "INCONSISTENT" : "WIN", (unsigned long long)ns, boards.size(), maxh, maxholes, SK.size(), (unsigned long long)lostN, el());
  return bad ? 4 : 0;
}
