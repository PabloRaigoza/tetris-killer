// minimize: shrink a winning set to a small closed set of post-move states.
//
// A set W of post-move states (board s, hold o, bag remainder R) is CLOSED when for every
// (s,o,R) in W and every piece r the bag can deal (r in R), the bot -- holding o, given r --
// has a placement of o or r that lands in W again. Any closed W containing a reply to every
// entry state is a complete strategy: "play any placement that lands in W".
//
// Input : a solver table (greatest fixpoint, .bin) plus the opening's entry states.
// Output: a .w file (sparse list of boards with their 889-bit state masks).
// Steps : 1. forward closure from the entry states under a set-shrinking policy (prefer
//            states already used, then boards used most), repeated until it stops shrinking;
//         2. BIG := greatest fixpoint of the input restricted to the boards still in use;
//            repeatedly delete a random batch of boards from BIG, re-solve, re-close, and
//            keep the result when the closed set got smaller.
//
// usage: minimize table.bin entry_states.txt out.w minutes [seed]
#include "model.h"
#include <omp.h>
#include <random>
#include <chrono>
using namespace std;
static const int W14 = 14;                       // 7*128 bits per board
static u64 N;
static vector<array<uint8_t,NC>> SURF;
static vector<u64> A;                            // current winning set (closed or a superset being re-solved)
static vector<uint32_t> stampv; static uint32_t G = 1;
static vector<uint32_t> allowed;                 // boards with any state
static vector<uint32_t> score;
struct Entry { u64 s; int a, b, R; }; static vector<Entry> entries;
static inline bool Abit(const vector<u64>& T, u64 s, int o, int R) { int i = o*128+R; return (T[s*W14 + (i>>6)] >> (i&63)) & 1; }
static void heights(u64 s, int* h) { for (int i = 0; i < NC; i++) h[i] = SURF[s][i]; }

static bool entry_wins(const Entry& e) {
  int h[NC]; heights(e.s, h); u64 sc[64];
  for (int t = 0; t < 2; t++) { int place = t ? e.b : e.a, kp = t ? e.a : e.b; int n = successors(h, place, sc);
    for (int j = 0; j < n; j++) if (Abit(A, sc[j], kp, e.R)) return true; }
  return false;
}
static bool entries_ok() { for (auto& e : entries) if (!entry_wins(e)) return false; return true; }

// sweep A down to the greatest fixpoint inside itself; false as soon as an entry is lost
static bool resolve() {
  u64 changed = 1;
  while (changed) { G++; changed = 0;
    #pragma omp parallel reduction(+:changed)
    { u64 B[7*W14]; u64 succ[7][64]; int ns[7];
      #pragma omp for schedule(dynamic, 1024)
      for (size_t q = 0; q < allowed.size(); q++) { u64 s = allowed[q]; u64* As = &A[s*W14];
        bool any = false; for (int w = 0; w < W14; w++) if (As[w]) { any = true; break; } if (!any) continue;
        int h[NC]; heights(s, h); bool need = false;
        for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!need) for (int j = 0; j < ns[p]; j++) if (stampv[succ[p][j]] >= G-1) { need = true; break; } }
        if (!need) continue;
        for (int p = 0; p < 7; p++) { u64* Bp = &B[p*W14]; memset(Bp, 0, W14*8); for (int j = 0; j < ns[p]; j++) { const u64* Ax = &A[succ[p][j]*W14]; for (int w = 0; w < W14; w++) Bp[w] |= Ax[w]; } }
        bool ch = false;
        for (int w = 0; w < W14; w++) { u64 bits = As[w], keep = bits;
          while (bits) { int b = __builtin_ctzll(bits); bits &= bits-1; int idx = w*64+b, R = idx & 127, o = idx >> 7; bool wn = R != 0;
            for (int r = 0; r < 7 && wn; r++) if (R >> r & 1) { int R2 = R & ~(1<<r); if (!R2) R2 = 127;
              int i1 = r*128+R2, i2 = o*128+R2; wn = (B[o*W14 + (i1>>6)] >> (i1&63) & 1) || (B[r*W14 + (i2>>6)] >> (i2&63) & 1); }
            if (!wn) keep &= ~(1ULL<<b); }
          if (keep != As[w]) { As[w] = keep; ch = true; } }
        if (ch) { stampv[s] = G; changed++; } } }
    if (!entries_ok()) return false; }
  return true;
}

// Forward closure inside A from the entry states, result in Wn (only boards in `touched`).
// mode 0: lowest/flattest target. mode 1: prefer states already in the new set, then boards
// in use, then boards with most states last round, then lowest/flattest.
static vector<u64> Wn, pend; static vector<uint32_t> pop; static vector<uint8_t> dirty, seen; static vector<uint32_t> touched;
static u64 closure(int mode) {
  for (uint32_t s : touched) { memset(&Wn[(u64)s*W14], 0, W14*8); memset(&pend[(u64)s*W14], 0, W14*8); seen[s] = 0; }
  touched.clear(); vector<u64> work; u64 nstates = 0;
  auto add = [&](u64 s, int o, int R) { int i = o*128+R; u64& w = Wn[s*W14+(i>>6)]; if (w >> (i&63) & 1) return;
    if (!seen[s]) { seen[s] = 1; touched.push_back(s); }
    w |= 1ULL << (i&63); pend[s*W14+(i>>6)] |= 1ULL << (i&63); nstates++; if (!dirty[s]) { dirty[s] = 1; work.push_back(s); } };
  auto choose = [&](int* h, u64 succ[7][64], int* ns, int a, int b, int R2, bool have) {
    u64 best = ~0ULL, bs = 0; int keep = -1;
    for (int t = 0; t < 2; t++) { int place = t ? b : a, kp = t ? a : b; u64 loc[64]; u64* sc = have ? succ[place] : loc; int n = have ? ns[place] : successors(h, place, loc);
      for (int j = 0; j < n; j++) { u64 s2 = sc[j]; if (!Abit(A, s2, kp, R2)) continue;
        u64 key;
        if (mode == 0) key = ((u64)score[s2] << 32) | s2;
        else { u64 in = Abit(Wn, s2, kp, R2) ? 0 : 1; u64 onb = (seen[s2] || pop[s2]) ? 0 : 1;
               u64 pp = 0xfffff - min<u64>(0xfffff, pop[s2]);
               key = (in << 63) | (onb << 62) | (pp << 40) | ((u64)score[s2] << 24) | (s2 & 0xffffff); }
        if (key < best) { best = key; bs = s2; keep = kp; } }
      if (a == b) break; }
    if (keep < 0) { fprintf(stderr, "closure stuck\n"); exit(3); }
    return make_pair(bs, keep); };
  for (auto& e : entries) { int h[NC]; heights(e.s, h); auto [bs, kp] = choose(h, nullptr, nullptr, e.a, e.b, e.R, false); add(bs, kp, e.R); }
  while (!work.empty()) { u64 s = work.back(); work.pop_back(); dirty[s] = 0; int h[NC]; heights(s, h);
    u64 succ[7][64]; int ns[7]; for (int p = 0; p < 7; p++) ns[p] = successors(h, p, succ[p]);
    for (int w = 0; w < W14; w++) while (pend[s*W14+w]) { u64& pw = pend[s*W14+w]; int bt = __builtin_ctzll(pw); pw &= pw-1;
      int i = w*64+bt, o = i >> 7, R = i & 127;
      for (int r = 0; r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1<<r); if (!R2) R2 = 127; auto [bs, kp] = choose(h, succ, ns, o, r, R2, true); add(bs, kp, R2); } } }
  return nstates;
}
// the best closed set found so far, sparse
struct Sparse { vector<uint32_t> boards; vector<u64> m; u64 states = 0; };
static Sparse take() { Sparse S; S.boards = touched; sort(S.boards.begin(), S.boards.end()); S.m.resize(S.boards.size()*W14);
  for (size_t q = 0; q < S.boards.size(); q++) { memcpy(&S.m[q*W14], &Wn[(u64)S.boards[q]*W14], W14*8); for (int w = 0; w < W14; w++) S.states += __builtin_popcountll(S.m[q*W14+w]); }
  return S; }
static void set_pop(const Sparse& S) { fill(pop.begin(), pop.end(), 0); for (size_t q = 0; q < S.boards.size(); q++) { uint32_t c = 0; for (int w = 0; w < W14; w++) c += __builtin_popcountll(S.m[q*W14+w]); pop[S.boards[q]] = c; } }
// A := X on the given boards, empty elsewhere
static void load(const vector<uint32_t>& boards, const u64* X /* dense N*14 or null */, const vector<u64>* sparse) {
  for (uint32_t s : allowed) { memset(&A[(u64)s*W14], 0, W14*8); stampv[s] = G; }
  allowed = boards;
  for (size_t q = 0; q < boards.size(); q++) { u64 s = boards[q]; memcpy(&A[s*W14], X ? &X[s*W14] : &(*sparse)[q*W14], W14*8); stampv[s] = G; }
}

#ifndef MINIMIZE_NO_MAIN
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: minimize table.bin entry_states.txt out.w minutes [seed]\n"); return 1; }
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); for (int i = 0; i < NC; i++) SURF[s][i] = h[i]; }
  vector<u64> ORIG(N*W14);
  { FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; } int hdr[4]; u64 n2;
    if (fread(hdr, 4, 4, f) != 4 || fread(&n2, 8, 1, f) != 1) return 1;
    if (hdr[0] != 0 || hdr[1] != H || hdr[2] != D || hdr[3] != W14 || n2 != N) { fprintf(stderr, "table is not K=0 H=%d D=%d\n", H, D); return 1; }
    fseek(f, NC*N, SEEK_CUR); if (fread(ORIG.data(), 8, N*W14, f) != N*W14) return 1; fclose(f); }
  A = ORIG; for (u64 s = 0; s < N; s++) { bool any = false; for (int w = 0; w < W14; w++) any |= A[s*W14+w] != 0; if (any) allowed.push_back(s); }
  double minutes = atof(argv[4]); mt19937_64 rng(argc > 5 ? atoll(argv[5]) : 12345);
  auto t0 = chrono::steady_clock::now(); auto el = [&] { return chrono::duration<double>(chrono::steady_clock::now()-t0).count()/60; };
  score.resize(N); for (u64 s = 0; s < N; s++) { int mx = 0, bp = 0; for (int i = 0; i < NC; i++) { mx = max(mx, (int)SURF[s][i]); if (i) bp += abs(SURF[s][i]-SURF[s][i-1]); } score[s] = mx*256+bp; }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); stampv.assign(N, 0); pop.assign(N, 0); Wn.assign(N*W14, 0); pend.assign(N*W14, 0); dirty.assign(N, 0); seen.assign(N, 0);
  if (!entries_ok()) { fprintf(stderr, "input does not win the entry states\n"); return 2; }
  Sparse best;
  auto save = [&] { FILE* o = fopen(argv[3], "wb"); uint32_t nb = best.boards.size(); fwrite(&nb, 4, 1, o);
    for (uint32_t q = 0; q < nb; q++) { fwrite(&best.boards[q], 4, 1, o); fwrite(&best.m[(u64)q*W14], 8, W14, o); } fclose(o); };
  auto report = [&](const char* what, const Sparse& S) { printf("[%6.1f min] %-34s boards %8zu  states %9llu\n", el(), what, S.boards.size(), (unsigned long long)S.states); fflush(stdout); };
  // refine: iterate "A := closure" under the prefer-used policy until it stops shrinking
  auto refine = [&](Sparse S) { for (int it = 0; it < 40; it++) { set_pop(S); load(S.boards, nullptr, &S.m); closure(1); Sparse T = take(); if (T.states >= S.states) break; S = move(T); } return S; };

  closure(0); best = take(); report("closure, low/flat policy", best);
  best = refine(best); report("refined (prefer used)", best); save();
  // removal rounds on BIG = gfp(ORIG restricted to the boards in use)
  double fr = 0.05; int fails = 0;
  while (el() < minutes && fails < 40) {
    load(best.boards, ORIG.data(), nullptr); if (!resolve()) { fprintf(stderr, "restriction lost an entry?!\n"); return 4; }
    for (uint32_t s : allowed) if ((rng() >> 11) * (1.0/9007199254740992.0) < fr) { memset(&A[(u64)s*W14], 0, W14*8); stampv[s] = G; }
    bool ok = resolve(); char msg[96];
    if (ok) { set_pop(best); closure(1); Sparse T = refine(take()); ok = T.states < best.states; if (ok) best = move(T); }
    snprintf(msg, sizeof msg, "remove boards %.3f%%: %s", fr*100, ok ? "ok" : "fails"); report(msg, best);
    if (ok) { save(); fr = min(0.3, fr*1.5); fails = 0; } else { fr = max(2e-5, fr/2); fails++; }
  }
  save(); report("final", best); return 0;
}
#endif
