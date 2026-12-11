// small: the complete "every line clear is 4 lines" game on a small board, from the empty board,
// on a real cell grid (covered cells allowed), so that the exact minimum strategy can be computed.
//
// Game   : width w (any column can be the well), nothing may ever lock at row >= cap,
//          bag = one of each piece in the given set, hold (starts empty), no previews, hard drops
//          (rotate, shift, drop). A move is legal if it clears 0 or exactly 4 lines.
// State  : what the bot faces after its move: (board, hold piece or none, pieces left in the bag).
// Output : does a strategy exist from the empty board; the winning states reachable from the
//          start; and (optionally) that graph, for the exact minimiser (minstrat.py).
//
// usage: small W PIECES CAP [max_states] [graph.bin|-] [max_covered_cells]      e.g.  small 4 ILJ 8
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <algorithm>
#include <unordered_map>
using namespace std; typedef uint64_t u64; typedef uint32_t u32;
static int W, CAP, K, HOLES = 99; static vector<int> PCS;                 // PCS[i] = piece index 0..6 (I O T S Z J L)
static const int BASE[7][4][2] = { {{0,0},{1,0},{2,0},{3,0}}, {{0,0},{1,0},{0,1},{1,1}}, {{0,0},{1,0},{2,0},{1,1}}, {{0,0},{1,0},{1,1},{2,1}},
                                   {{1,0},{2,0},{0,1},{1,1}}, {{0,0},{1,0},{2,0},{0,1}}, {{0,0},{1,0},{2,0},{2,1}} };   // y up
struct Ori { int c[4][2]; int w; };
static vector<Ori> ORI[7];
static void build_ori() { for (int p = 0; p < 7; p++) { int c[4][2]; memcpy(c, BASE[p], sizeof c); vector<vector<pair<int,int>>> seen;
  for (int r = 0; r < 4; r++) { int mx = 99, my = 99; for (auto& q : c) { mx = min(mx, q[0]); my = min(my, q[1]); } vector<pair<int,int>> v; for (auto& q : c) v.push_back({q[0]-mx, q[1]-my}); sort(v.begin(), v.end());
    if (find(seen.begin(), seen.end(), v) == seen.end()) { seen.push_back(v); Ori o; o.w = 0; for (int i = 0; i < 4; i++) { o.c[i][0] = v[i].first; o.c[i][1] = v[i].second; o.w = max(o.w, v[i].first+1); } ORI[p].push_back(o); }
    for (auto& q : c) { int x = q[0]; q[0] = -q[1]; q[1] = x; } } } }
// board: bit (y*W + x). all placements of piece p -> resulting boards (0 or 4 lines cleared, all cells below CAP)
static void moves(u64 b, int p, vector<u64>& out) { out.clear(); int colh[8]; u64 rowmask = (1ull << W) - 1;
  for (int x = 0; x < W; x++) { colh[x] = 0; for (int y = CAP-1; y >= 0; y--) if (b >> (y*W+x) & 1) { colh[x] = y+1; break; } }
  for (const Ori& o : ORI[p]) for (int x0 = 0; x0 + o.w <= W; x0++) { int y0 = 0; for (int i = 0; i < 4; i++) y0 = max(y0, colh[x0+o.c[i][0]] - o.c[i][1]);
    u64 nb = b; bool ok = true; for (int i = 0; i < 4; i++) { int y = y0 + o.c[i][1]; if (y >= CAP) { ok = false; break; } nb |= 1ull << (y*W + x0 + o.c[i][0]); } if (!ok) continue;
    int full = 0; u64 res = 0; int wy = 0; for (int y = 0; y < CAP; y++) { u64 row = nb >> (y*W) & rowmask; if (row == rowmask) full++; else { res |= row << (wy*W); wy++; } }
    if (full != 0 && full != 4) continue;
    if (HOLES < 99) { int nh = 0; u64 above = 0; for (int y = CAP-1; y >= 0; y--) { u64 row = res >> (y*W) & rowmask; nh += __builtin_popcountll(above & ~row & rowmask); above |= row; } if (nh > HOLES) continue; }
    if (find(out.begin(), out.end(), res) == out.end()) out.push_back(res); } }
static unordered_map<u64, u32> BIDX; static vector<u64> BRD; static vector<vector<u32>> BMV;   // BMV[b*K + i] = boards after placing PCS[i]
static u32 intern(u64 b) { auto it = BIDX.find(b); if (it != BIDX.end()) return it->second; u32 id = BRD.size(); BRD.push_back(b); BIDX.emplace(b, id); for (int i = 0; i < K; i++) BMV.emplace_back(); return id; }
static vector<uint8_t> BDONE;
static void expand(u32 b) { if (b < BDONE.size() && BDONE[b]) return; vector<u64> mv; vector<vector<u32>> res(K);
  for (int i = 0; i < K; i++) { moves(BRD[b], PCS[i], mv); for (u64 nb : mv) res[i].push_back(intern(nb)); }
  for (int i = 0; i < K; i++) BMV[(size_t)b*K+i] = res[i]; if (BDONE.size() < BRD.size()) BDONE.resize(BRD.size(), 0); BDONE[b] = 1; }
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: small W PIECES CAP [max_states] [graph.bin]\n"); return 1; }
  W = atoi(argv[1]); string ps = argv[2]; CAP = atoi(argv[3]); u64 maxStates = argc > 4 ? atoll(argv[4]) : 30000000; K = ps.size(); if (argc > 6) HOLES = atoi(argv[6]);
  if (W * CAP > 64 || W > 8) { fprintf(stderr, "W*CAP must be <= 64\n"); return 1; }
  for (char ch : ps) PCS.push_back(string("IOTSZJL").find(ch)); build_ori(); const int FULL = (1 << K) - 1;
  // states: key = board<<11 | hold(0..K, K = none)<<7 | R
  unordered_map<u64, u32> SIDX; vector<u64> SK; vector<u32> EOFF, EDGE;      // per state K+1 offsets into EDGE (slot i = dealt piece i; empty if not in R)
  auto sid = [&](u32 b, int h, int R) { u64 k = (u64)b << 11 | (u64)h << 7 | R; auto it = SIDX.find(k); if (it != SIDX.end()) return it->second; u32 id = SK.size(); SK.push_back(k); SIDX.emplace(k, id); return id; };
  sid(intern(0), K, FULL); bool over = false;
  for (u32 v = 0; v < SK.size(); v++) { u64 k = SK[v]; u32 b = k >> 11; int h = k >> 7 & 15, R = k & 127; expand(b); if (h < K) {} 
    for (int i = 0; i < K; i++) { EOFF.push_back(EDGE.size()); if (!(R >> i & 1)) continue; int R2 = R & ~(1 << i); if (!R2) R2 = FULL;
      for (u32 nb : BMV[(size_t)b*K+i]) EDGE.push_back(sid(nb, h, R2));
      if (h == K) EDGE.push_back(sid(b, i, R2)); else if (h != i) for (u32 nb : BMV[(size_t)b*K+h]) EDGE.push_back(sid(nb, i, R2)); }
    if (SK.size() > maxStates) { over = true; break; } }
  if (over) { printf("w=%d pieces=%s cap=%d holes<=%d: TOO BIG (more than %llu reachable states)\n", W, ps.c_str(), CAP, HOLES, (unsigned long long)maxStates); return 3; }
  EOFF.push_back(EDGE.size()); size_t n = SK.size();
  // greatest closed set: repeat sweeps (late states first) until stable
  vector<uint8_t> live(n, 1); bool ch = true; int sweeps = 0;
  while (ch) { ch = false; sweeps++; for (size_t v = n; v-- > 0;) if (live[v]) { int R = SK[v] & 127; for (int i = 0; i < K; i++) if (R >> i & 1) { bool any = false; for (u32 e = EOFF[v*K+i]; e < EOFF[v*K+i+1]; e++) if (live[EDGE[e]]) { any = true; break; } if (!any) { live[v] = 0; ch = true; break; } } } }
  size_t nlive = 0; for (size_t v = 0; v < n; v++) nlive += live[v];
  if (!live[0]) { printf("w=%d pieces=%s cap=%d holes<=%d: NO STRATEGY  (%zu reachable states, %zu boards, %zu winning but not from the start)\n", W, ps.c_str(), CAP, HOLES, n, BRD.size(), nlive); return 2; }
  // winning states reachable from the start through winning states
  vector<u32> id(n, ~0u), order; order.push_back(0); id[0] = 0;
  for (size_t q = 0; q < order.size(); q++) { u32 v = order[q]; for (u32 e = EOFF[(size_t)v*K]; e < EOFF[(size_t)v*K+K]; e++) { u32 t = EDGE[e]; if (live[t] && id[t] == ~0u) { id[t] = order.size(); order.push_back(t); } } }
  // a quick strategy (upper bound): prefer states already chosen, then earliest discovered
  vector<uint8_t> in(order.size(), 0); vector<u32> st = {0}; in[0] = 1; size_t greedy = 0;
  while (!st.empty()) { u32 q = st.back(); st.pop_back(); greedy++; u32 v = order[q]; int R = SK[v] & 127;
    for (int i = 0; i < K; i++) if (R >> i & 1) { u32 best = ~0u; bool have = false; for (u32 e = EOFF[(size_t)v*K+i]; e < EOFF[(size_t)v*K+i+1]; e++) { u32 t = EDGE[e]; if (!live[t]) continue; if (in[id[t]]) { have = true; break; } best = min(best, id[t]); }
      if (!have) { in[best] = 1; st.push_back(best); } } }
  int lcm = W; while (lcm % K) lcm += W;
  size_t boardsUsed = 0; { vector<uint8_t> bu(BRD.size(), 0); for (u32 v : order) bu[SK[v] >> 11] = 1; for (auto x : bu) boardsUsed += x; }
  printf("w=%d pieces=%s cap=%d holes<=%d: STRATEGY EXISTS  reachable %zu, winning from start %zu states on %zu boards, quick strategy %zu states, counting bound %d\n",
         W, ps.c_str(), CAP, HOLES, n, order.size(), boardsUsed, greedy, lcm / K * ((1 << K) - 1));
  if (argc > 5 && strcmp(argv[5], "-")) { FILE* f = fopen(argv[5], "wb"); u32 hdr[3] = {(u32)order.size(), (u32)K, (u32)W}; fwrite(hdr, 4, 3, f);
    for (u32 v : order) { u64 k = SK[v]; u32 meta[3] = {(u32)(k & 127), (u32)(k >> 7 & 15), (u32)(k >> 11)}; fwrite(meta, 4, 3, f); u64 brd = BRD[k >> 11]; fwrite(&brd, 8, 1, f);
      for (int i = 0; i < K; i++) { vector<u32> s; for (u32 e = EOFF[(size_t)v*K+i]; e < EOFF[(size_t)v*K+i+1]; e++) if (live[EDGE[e]]) s.push_back(id[EDGE[e]]); sort(s.begin(), s.end()); s.erase(unique(s.begin(), s.end()), s.end()); u32 c = s.size(); fwrite(&c, 4, 1, f); fwrite(s.data(), 4, c, f); } }
    fclose(f); }
  return 0; }
