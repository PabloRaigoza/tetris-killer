// Forward closure: every state the bot's fixed policy can reach from the opening's entry
// states, under ALL bag orders (hold, 0 previews). Reports how many states / boards the
// whole strategy ever visits, and checks that each has a move (i.e. the set is closed).
// usage: closure table.bin entry_states.txt [policy: 0=low/flat, 1=prefer visited]
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <vector>
#include <array>
#include <algorithm>
using namespace std;
typedef uint64_t u64;
static int K, H, D, Wt; static const int NC = 9;
struct Ori { int w; int b[4]; int t[4]; };
static const vector<vector<Ori>> ORI = {
  {{4,{0,0,0,0},{1,1,1,1}}, {1,{0},{4}}}, {{2,{0,0},{2,2}}},
  {{3,{0,0,0},{1,2,1}}, {3,{1,0,1},{2,2,2}}, {2,{1,0},{2,3}}, {2,{0,1},{3,2}}},
  {{3,{0,0,1},{1,2,2}}, {2,{1,0},{3,2}}}, {{3,{1,0,0},{2,2,1}}, {2,{0,1},{2,3}}},
  {{3,{0,0,0},{2,1,1}}, {3,{1,1,0},{2,2,2}}, {2,{0,0},{1,3}}, {2,{0,2},{3,3}}},
  {{3,{0,0,0},{1,1,2}}, {3,{0,1,1},{2,2,2}}, {2,{0,0},{3,1}}, {2,{2,0},{3,3}}},
};
static u64 cnt[NC][32][4];
static void build_cnt() {
  for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) cnt[NC-1][h][m] = (m == 0);
  for (int i = NC-2; i >= 0; i--) for (int h = 0; h <= H; h++) for (int m = 0; m < 4; m++) {
    u64 c = 0; for (int g = max(0, h-D); g <= min(H, h+D); g++) c += cnt[i+1][g][(m+g)&3]; cnt[i][h][m] = c; }
}
static bool valid(const int* h) { int s = 0; for (int i = 0; i < NC; i++) { if (h[i] < 0 || h[i] > H) return false; if (i && abs(h[i]-h[i-1]) > D) return false; s += h[i]; } return (s&3)==0; }
static u64 rank_of(const int* h) { u64 r = 0; int m = 0; for (int i = 0; i < NC; i++) { int lo = i ? max(0, h[i-1]-D) : 0; for (int g = lo; g < h[i]; g++) r += cnt[i][g][(m+g)&3]; m = (m+h[i])&3; } return r; }
static int successors(const int* h, int p, u64* out) {
  int n = 0; int g[NC];
  for (const Ori& o : ORI[p]) for (int c = 0; c + o.w <= NC; c++) {
    int y = h[c]-o.b[0]; bool ok = true;
    for (int i = 1; i < o.w; i++) if (h[c+i]-o.b[i] != y) { ok = false; break; }
    if (!ok) continue; memcpy(g, h, sizeof(g));
    for (int i = 0; i < o.w; i++) g[c+i] = y+o.t[i];
    if (valid(g)) out[n++] = rank_of(g);
  }
  if (p == 0) { int mn = 99; for (int i = 0; i < NC; i++) mn = min(mn, h[i]);
    if (mn >= 4) { for (int i = 0; i < NC; i++) g[i] = h[i]-4; if (valid(g)) out[n++] = rank_of(g); } }
  return n;
}
static int PI[7][7];
int main(int argc, char** argv) {
  FILE* f = fopen(argv[1], "rb"); int hdr[4]; fread(hdr, 4, 4, f); K = hdr[0]; H = hdr[1]; D = hdr[2]; Wt = hdr[3];
  u64 N; fread(&N, 8, 1, f);
  vector<array<uint8_t,NC>> SURF(N); fread(SURF.data(), NC, N, f);
  vector<u64> A(N*Wt); fread(A.data(), 8, N*Wt, f); fclose(f);
  int policy = argc > 3 ? atoi(argv[3]) : 0;
  build_cnt();
  int np = 0; for (int a = 0; a < 7; a++) for (int b = a; b < 7; b++) PI[a][b] = PI[b][a] = np++;
  const int BW = 28*128/64; // words per surface
  vector<int32_t> slot(N, -1); vector<u64> vis, pend; vector<uint8_t> dirty(N, 0); vector<u64> work;
  vector<uint32_t> score(N, 0);
  auto getslot = [&](u64 s) { if (slot[s] < 0) { slot[s] = vis.size()/BW; vis.resize(vis.size()+BW, 0); pend.resize(pend.size()+BW, 0); } return (u64)slot[s]*BW; };
  u64 nstates = 0;
  auto add = [&](u64 s, int a, int b, int R) {
    u64 base = getslot(s); int i = PI[a][b]*128 + R;
    if (vis[base + (i>>6)] >> (i&63) & 1) return;
    vis[base + (i>>6)] |= 1ULL << (i&63); pend[base + (i>>6)] |= 1ULL << (i&63); nstates++;
    if (!dirty[s]) { dirty[s] = 1; work.push_back(s); }
  };
  auto Abit = [&](u64 s, int o, int R) { int i = o*128+R; return (A[s*Wt + (i>>6)] >> (i&63)) & 1; };
  for (u64 s = 0; s < N; s++) { int mx = 0, bp = 0; for (int i = 0; i < NC; i++) { mx = max(mx, (int)SURF[s][i]); if (i) bp += abs(SURF[s][i]-SURF[s][i-1]); } score[s] = mx*256 + bp; }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R; u64 nentry = 0;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) { add(rank_of(hh), a, b, R); nentry++; }
  fclose(e);
  u64 stuck = 0, tetr = 0; int maxh = 0;
  int pa[28], pb[28]; for (int x = 0; x < 7; x++) for (int y = x; y < 7; y++) { pa[PI[x][y]] = x; pb[PI[x][y]] = y; }
  while (!work.empty()) {
    u64 s = work.back(); work.pop_back(); dirty[s] = 0;
    int h[NC]; for (int i = 0; i < NC; i++) h[i] = SURF[s][i];
    u64 succ[7][64]; int ns[7]; for (int p = 0; p < 7; p++) ns[p] = successors(h, p, succ[p]);
    u64 base = (u64)slot[s]*BW;
    for (int w = 0; w < BW; w++) while (pend[base+w]) {
      int bt = __builtin_ctzll(pend[base+w]); pend[base+w] &= pend[base+w]-1;
      int i = w*64+bt, pr = i >> 7, Rr = i & 127; int x = pa[pr], y = pb[pr];
      u64 best = ~0ULL, bs = 0; int keep = -1;
      for (int t = 0; t < 2; t++) { int place = t ? y : x, kp = t ? x : y;
        for (int j = 0; j < ns[place]; j++) { u64 s2 = succ[place][j]; if (!Abit(s2, kp, Rr)) continue;
          u64 sc = ((u64)(policy == 1 && slot[s2] < 0) << 36) | ((u64)score[s2] << 24 >> 24 << 0);
          sc = (sc << 24) | (s2 & 0xffffff);
          if (sc < best) { best = sc; bs = s2; keep = kp; } }
        if (x == y) break; }
      if (keep < 0) { stuck++; continue; }
      if (score[bs] < score[s] && SURF[bs][0] + 4 == h[0]) tetr++;
      maxh = max(maxh, (int)(score[bs] >> 8));
      for (int r = 0; r < 7; r++) if (Rr >> r & 1) { int R2 = Rr & ~(1<<r); if (!R2) R2 = 127; add(bs, keep, r, R2); }
      base = (u64)slot[s]*BW;
    }
    if ((nstates & 0xfffff) < 64) { fprintf(stderr, "\rstates %llu surfaces %zu queue %zu   ", (unsigned long long)nstates, vis.size()/BW, work.size()); }
  }
  printf("\nentry states %llu\nreachable states (board, pieces in hand, bag): %llu\ndistinct boards: %zu\nstates with no winning move: %llu\ntallest stack: %d\n",
         (unsigned long long)nentry, (unsigned long long)nstates, vis.size()/BW, (unsigned long long)stuck, maxh);
  puts(stuck == 0 ? "CLOSED: the strategy never leaves this set" : "NOT CLOSED");
  if (argc > 4 && stuck == 0 && policy == 0) {
    // ---- write the certificate: every reached state with its move, self-contained ----
    u64 nb = vis.size()/BW; vector<u64> surfOf(nb);
    for (u64 q = 0; q < N; q++) if (slot[q] >= 0) surfOf[slot[q]] = q;
    FILE* o = fopen(argv[4], "wb"); fwrite("TOC1", 1, 4, o);
    uint32_t h32 = H, nb32 = nb; fwrite(&h32, 4, 1, o); fwrite(&nb32, 4, 1, o); fwrite(&nstates, 8, 1, o);
    for (u64 j = 0; j < nb; j++) fwrite(SURF[surfOf[j]].data(), 1, NC, o);
    u64 off = 0; for (u64 j = 0; j <= nb; j++) { fwrite(&off, 8, 1, o); if (j < nb) for (int w = 0; w < BW; w++) off += __builtin_popcountll(vis[j*BW+w]); }
    static u64 nodes[32][8], tet[32][8], hist[32], bper[32];
    vector<uint8_t> buf;
    for (u64 j = 0; j < nb; j++) {
      u64 q = surfOf[j]; int h[NC], sum = 0, mx = 0; for (int i = 0; i < NC; i++) { h[i] = SURF[q][i]; sum += h[i]; mx = max(mx, h[i]); }
      bper[sum/4]++;
      u64 succ[7][64]; int ns[7]; for (int p = 0; p < 7; p++) ns[p] = successors(h, p, succ[p]);
      buf.clear();
      for (int w = 0; w < BW; w++) { u64 bits = vis[j*BW+w]; while (bits) {
        int bt = __builtin_ctzll(bits); bits &= bits-1; int i = w*64+bt, pr = i >> 7, Rr = i & 127; int x = pa[pr], y = pb[pr];
        u64 best = ~0ULL, bs = 0; int which = -1;
        for (int t = 0; t < 2; t++) { int place = t ? y : x, kp = t ? x : y;
          for (int k = 0; k < ns[place]; k++) { u64 s2 = succ[place][k]; if (!Abit(s2, kp, Rr)) continue;
            u64 sc = ((u64)score[s2] << 24) | (s2 & 0xffffff); if (sc < best) { best = sc; bs = s2; which = t; } }
          if (x == y) break; }
        int s2sum = 0; for (int c = 0; c < NC; c++) s2sum += SURF[bs][c];
        int c7 = __builtin_popcount(Rr); nodes[sum/4][c7]++; if (s2sum < sum) tet[sum/4][c7]++; hist[mx]++;
        uint32_t sidx = slot[bs]; uint8_t rec[6] = {(uint8_t)(x | y << 3 | which << 6), (uint8_t)Rr};
        memcpy(rec+2, &sidx, 4); buf.insert(buf.end(), rec, rec+6);
      } }
      fwrite(buf.data(), 1, buf.size(), o);
    }
    fclose(o); printf("certificate written to %s\n", argv[4]);
    if (argc > 5) { FILE* js = fopen(argv[5], "w"); fprintf(js, "{\"states\":%llu,\"boards\":%llu,\"nodes\":[", (unsigned long long)nstates, (unsigned long long)nb);
      bool first = true; for (int n = 0; n < 32; n++) for (int c = 1; c <= 7; c++) if (nodes[n][c]) { fprintf(js, "%s[%d,%d,%llu,%llu]", first ? "" : ",", n, c, (unsigned long long)nodes[n][c], (unsigned long long)tet[n][c]); first = false; }
      fprintf(js, "],\"height_hist\":["); for (int i = 0; i <= H; i++) fprintf(js, "%s%llu", i ? "," : "", (unsigned long long)hist[i]);
      fprintf(js, "],\"boards_per_level\":["); for (int i = 0; i < 28; i++) fprintf(js, "%s%llu", i ? "," : "", (unsigned long long)bper[i]);
      fprintf(js, "]}\n"); fclose(js); }
  }
}
