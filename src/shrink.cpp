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
#include <omp.h>
#include <random>
#include <chrono>
// shrink: greedily remove boards from the winning region while the opening's entry states
// stay winning. Re-solves the fixpoint incrementally after each removal batch.
// usage: shrink table.bin entry_states.txt out_table.bin minutes
static u64 N; static vector<array<uint8_t,NC>> SURF; static vector<u64> A; static vector<uint32_t> stamp; static uint32_t G = 1;
static vector<uint32_t> allowed; static vector<uint32_t> score;
struct Entry { u64 s; int a, b, R; }; static vector<Entry> entries;
static inline bool Abit(u64 s, int o, int R) { int i = o*128+R; return (A[s*14 + (i>>6)] >> (i&63)) & 1; }
static bool win(u64 s, int a, int b, int R) {
  int h[NC]; for (int i = 0; i < NC; i++) h[i] = SURF[s][i]; u64 sc[64];
  for (int t = 0; t < 2; t++) { int place = t ? b : a, kp = t ? a : b; int n = successors(h, place, sc);
    for (int j = 0; j < n; j++) if (Abit(sc[j], kp, R)) return true; }
  return false;
}
static bool entries_ok() { for (auto& e : entries) if (!win(e.s, e.a, e.b, e.R)) return false; return true; }
static bool resolve() {   // sweep to the fixpoint; false as soon as an entry state is lost
  const int W = 14; u64 changed = 1;
  while (changed) { G++; changed = 0;
    #pragma omp parallel reduction(+:changed)
    { u64 B[7*14]; u64 succ[7][64]; int ns[7];
      #pragma omp for schedule(dynamic, 2048)
      for (size_t q = 0; q < allowed.size(); q++) { u64 s = allowed[q]; u64* As = &A[s*W];
        bool any = false; for (int w = 0; w < W; w++) if (As[w]) { any = true; break; } if (!any) continue;
        int h[NC]; for (int i = 0; i < NC; i++) h[i] = SURF[s][i]; bool need = false;
        for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!need) for (int j = 0; j < ns[p]; j++) if (stamp[succ[p][j]] >= G-1) { need = true; break; } }
        if (!need) continue;
        for (int p = 0; p < 7; p++) { u64* Bp = &B[p*W]; memset(Bp, 0, W*8); for (int j = 0; j < ns[p]; j++) { const u64* Ax = &A[succ[p][j]*W]; for (int w = 0; w < W; w++) Bp[w] |= Ax[w]; } }
        bool ch = false;
        for (int w = 0; w < W; w++) { u64 bits = As[w], keep = bits;
          while (bits) { int b = __builtin_ctzll(bits); bits &= bits-1; int idx = w*64+b, R = idx & 127, o = idx >> 7; bool wn = R != 0;
            for (int r = 0; r < 7 && wn; r++) if (R >> r & 1) { int R2 = R & ~(1<<r); if (!R2) R2 = 127;
              int i1 = r*128+R2, i2 = o*128+R2; wn = (B[o*W + (i1>>6)] >> (i1&63) & 1) || (B[r*W + (i2>>6)] >> (i2&63) & 1); }
            if (!wn) keep &= ~(1ULL<<b); }
          if (keep != As[w]) { As[w] = keep; ch = true; } }
        if (ch) { stamp[s] = G; changed++; } } }
    if (!entries_ok()) return false; }
  return true;
}
static u64 closure(vector<uint8_t>& used) {   // states reachable under the low/flat policy
  const int BW = 56; vector<int32_t> slot(N, -1); vector<u64> vis, pend; vector<uint8_t> dirty(N, 0); vector<u64> work; u64 nstates = 0;
  int pa[28], pb[28]; for (int x = 0; x < 7; x++) for (int y = x; y < 7; y++) { pa[PI[x][y]] = x; pb[PI[x][y]] = y; }
  auto add = [&](u64 s, int a, int b, int R) { if (slot[s] < 0) { slot[s] = vis.size()/BW; vis.resize(vis.size()+BW, 0); pend.resize(pend.size()+BW, 0); }
    u64 base = (u64)slot[s]*BW; int i = PI[a][b]*128+R; if (vis[base+(i>>6)] >> (i&63) & 1) return;
    vis[base+(i>>6)] |= 1ULL << (i&63); pend[base+(i>>6)] |= 1ULL << (i&63); nstates++; if (!dirty[s]) { dirty[s] = 1; work.push_back(s); } };
  for (auto& e : entries) add(e.s, e.a, e.b, e.R);
  while (!work.empty()) { u64 s = work.back(); work.pop_back(); dirty[s] = 0; int h[NC]; for (int i = 0; i < NC; i++) h[i] = SURF[s][i];
    u64 succ[7][64]; int ns[7]; for (int p = 0; p < 7; p++) ns[p] = successors(h, p, succ[p]);
    for (int w = 0; w < BW; w++) while (pend[(u64)slot[s]*BW+w]) { u64& pw = pend[(u64)slot[s]*BW+w]; int bt = __builtin_ctzll(pw); pw &= pw-1;
      int i = w*64+bt, pr = i >> 7, Rr = i & 127, x = pa[pr], y = pb[pr]; u64 best = ~0ULL, bs = 0; int keep = -1;
      for (int t = 0; t < 2; t++) { int place = t ? y : x, kp = t ? x : y;
        for (int j = 0; j < ns[place]; j++) { u64 s2 = succ[place][j]; if (!Abit(s2, kp, Rr)) continue; u64 sc = ((u64)score[s2] << 24) | (s2 & 0xffffff); if (sc < best) { best = sc; bs = s2; keep = kp; } }
        if (x == y) break; }
      if (keep < 0) { fprintf(stderr, "closure stuck\n"); exit(3); }
      for (int r = 0; r < 7; r++) if (Rr >> r & 1) { int R2 = Rr & ~(1<<r); if (!R2) R2 = 127; add(bs, keep, r, R2); } } }
  used.assign(N, 0); for (u64 q = 0; q < N; q++) used[q] = slot[q] >= 0; return nstates;
}
int main(int argc, char** argv) {
  FILE* f = fopen(argv[1], "rb"); int hdr[4]; fread(hdr, 4, 4, f); K = hdr[0]; H = hdr[1]; D = hdr[2]; Wt = hdr[3];
  fread(&N, 8, 1, f); SURF.resize(N); fread(SURF.data(), NC, N, f); A.resize(N*14); fread(A.data(), 8, N*14, f); fclose(f);
  double minutes = atof(argv[4]); build_cnt(); auto t0 = chrono::steady_clock::now();
  auto el = [&] { return chrono::duration<double>(chrono::steady_clock::now()-t0).count()/60; };
  int np = 0; for (int a = 0; a < 7; a++) for (int b = a; b < 7; b++) PI[a][b] = PI[b][a] = np++;
  score.resize(N); for (u64 s = 0; s < N; s++) { int mx = 0, bp = 0; for (int i = 0; i < NC; i++) { mx = max(mx, (int)SURF[s][i]); if (i) bp += abs(SURF[s][i]-SURF[s][i-1]); } score[s] = mx*256+bp; }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); stamp.assign(N, 0);
  vector<uint8_t> used; u64 ns;
  auto restrict_to_closure = [&] { ns = closure(used); allowed.clear();
    for (u64 s = 0; s < N; s++) { if (used[s]) allowed.push_back(s); else { bool any = false; for (int w = 0; w < 14; w++) if (A[s*14+w]) { any = true; A[s*14+w] = 0; } if (any) stamp[s] = G; } }
    if (!resolve()) { fprintf(stderr, "restricting to the closure lost an entry?!\n"); exit(4); }
    printf("[%5.1f min] boards %zu  states %llu\n", el(), allowed.size(), (unsigned long long)ns); fflush(stdout); };
  restrict_to_closure();
  mt19937_64 rng(12345); double f1 = 0.2, f2 = 0.1; bool ordered = true; vector<u64> backup;
  while (el() < minutes) {
    vector<uint32_t> cand; size_t n = allowed.size();
    if (ordered) { vector<uint32_t> idx(allowed); size_t k = max<size_t>(1, n*f1);
      nth_element(idx.begin(), idx.begin()+k, idx.end(), [&](uint32_t x, uint32_t y) { return score[x] > score[y]; }); cand.assign(idx.begin(), idx.begin()+k); }
    else { for (uint32_t s : allowed) if ((rng() >> 11) * (1.0/9007199254740992.0) < f2) cand.push_back(s); }
    bool isentry;
    vector<uint32_t> c2; for (uint32_t s : cand) { isentry = false; for (auto& en : entries) if (en.s == s) isentry = true; if (!isentry) c2.push_back(s); } cand.swap(c2);
    if (cand.empty()) break;
    backup = A;
    for (uint32_t s : cand) { memset(&A[(u64)s*14], 0, 14*8); stamp[s] = G; }
    bool ok = resolve();
    printf("[%5.1f min] %s remove %zu of %zu boards: %s\n", el(), ordered ? "tall/bumpy-first" : "random", cand.size(), n, ok ? "ok" : "fails"); fflush(stdout);
    if (ok) { vector<uint8_t>().swap(used); vector<u64>().swap(backup); restrict_to_closure(); if (!ordered) f2 = min(0.3, f2*1.3); }
    else { A = backup; if (ordered) { f1 /= 2; if (f1 < 0.01) ordered = false; } else { f2 /= 2; if (f2 < 0.002) break; } }
  }
  vector<u64>().swap(backup); restrict_to_closure();
  FILE* o = fopen(argv[3], "wb"); fwrite(hdr, 4, 4, o); fwrite(&N, 8, 1, o); fwrite(SURF.data(), NC, N, o); fwrite(A.data(), 8, N*14, o); fclose(o);
  printf("final: boards %zu states %llu, table written to %s\n", allowed.size(), (unsigned long long)ns, argv[3]);
}
