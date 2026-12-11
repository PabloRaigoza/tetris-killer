// grow: build a strategy outward from the entry states inside the full winning table,
// choosing every reply by a look-ahead cost: how many NEW situations the reply would force.
// (minimize.cpp shrinks a big closed set by deletion; this builds a small one directly.)
//
// usage: grow table.bin entry_states.txt out.w depth [floorLo floorHi] [seed]
//   depth 1: cost = 1 + number of deals the reply cannot answer inside the set built so far
//   depth 2: each unanswered deal costs the cheapest depth-1 reply to it, and so on
#define MINIMIZE_NO_MAIN
#include "minimize.cpp"
static int DEPTH = 1; static vector<uint32_t> noise;
static int cost(u64 s, int o, int R, int d, int bound) {          // o = hold, R = bag left; 0 if already in the set
  if (Abit(Wn, s, o, R)) return 0; if (d == 0) return 1;
  int h[NC]; heights(s, h); u64 succ[7][64]; int ns[7]; bool got[7] = {0,0,0,0,0,0,0}; int c = 1;
  auto gen = [&](int p) { if (!got[p]) { ns[p] = successors(h, p, succ[p]); got[p] = true; } };
  for (int r = 0; r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1 << r); if (!R2) R2 = 127; bool found = false; int best = 1 << 20;
    for (int t = 0; t < 2 && !found; t++) { int place = t ? o : r, kp = t ? r : o; gen(place);
      for (int j = 0; j < ns[place]; j++) if (Abit(Wn, succ[place][j], kp, R2)) { found = true; break; } if (o == r) break; }
    if (found) continue;
    if (d == 1) best = 1;
    else for (int t = 0; t < 2; t++) { int place = t ? o : r, kp = t ? r : o;
      for (int j = 0; j < ns[place]; j++) { u64 s2 = succ[place][j]; if (!Abit(A, s2, kp, R2)) continue; int x = cost(s2, kp, R2, d-1, best); if (x < best) best = x; } if (o == r) break; }
    c += best; if (c >= bound) return c; }
  return c; }
static u64 grow() {
  for (uint32_t s : touched) { memset(&Wn[(u64)s*W14], 0, W14*8); memset(&pend[(u64)s*W14], 0, W14*8); seen[s] = 0; }
  touched.clear(); vector<u64> work; u64 nstates = 0; double t0 = omp_get_wtime(), tl = t0;
  auto add = [&](u64 s, int o, int R) { int i = o*128+R; u64& w = Wn[s*W14+(i>>6)]; if (w >> (i&63) & 1) return;
    if (!seen[s]) { seen[s] = 1; touched.push_back(s); }
    w |= 1ULL << (i&63); pend[s*W14+(i>>6)] |= 1ULL << (i&63); nstates++; if (!dirty[s]) { dirty[s] = 1; work.push_back(s); } };
  auto choose = [&](int* h, int a, int b, int R2) { struct C { u64 s; int kp; u64 key; }; C cand[128]; int nc = 0; u64 sc[64];
    for (int t = 0; t < 2; t++) { int place = t ? b : a, kp = t ? a : b; int n = successors(h, place, sc);
      for (int j = 0; j < n; j++) if (Abit(A, sc[j], kp, R2)) { if (Abit(Wn, sc[j], kp, R2)) return make_pair(sc[j], kp); cand[nc++] = {sc[j], kp, 0}; }
      if (a == b) break; }
    if (!nc) { fprintf(stderr, "grow stuck\n"); exit(3); }
    #pragma omp parallel for schedule(dynamic, 1) if (DEPTH > 1)
    for (int i = 0; i < nc; i++) { u64 c = cost(cand[i].s, cand[i].kp, R2, DEPTH, 1 << 20); u64 onb = seen[cand[i].s] ? 0 : 1;
      cand[i].key = (c << 44) | (onb << 43) | ((u64)(score[cand[i].s] + noise[cand[i].s]) << 24) | (cand[i].s & 0xffffff); }
    int bi = 0; for (int i = 1; i < nc; i++) if (cand[i].key < cand[bi].key) bi = i;
    return make_pair(cand[bi].s, cand[bi].kp); };
  for (auto& e : entries) { int h[NC]; heights(e.s, h); auto [bs, kp] = choose(h, e.a, e.b, e.R); add(bs, kp, e.R); }
  while (!work.empty()) { u64 s = work.back(); work.pop_back(); dirty[s] = 0; int h[NC]; heights(s, h);
    for (int w = 0; w < W14; w++) while (pend[s*W14+w]) { u64& pw = pend[s*W14+w]; int bt = __builtin_ctzll(pw); pw &= pw-1;
      int i = w*64+bt, o = i >> 7, R = i & 127;
      for (int r = 0; r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1<<r); if (!R2) R2 = 127; auto [bs, kp] = choose(h, o, r, R2); add(bs, kp, R2); } }
    if (omp_get_wtime() - tl > 30) { tl = omp_get_wtime(); fprintf(stderr, "  [%.0fs] %llu situations, %zu boards, %zu boards waiting\n", tl - t0, (unsigned long long)nstates, touched.size(), work.size()); } }
  return nstates; }
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: grow table.bin entry_states.txt out.w depth [floorLo floorHi] [seed]\n"); return 1; }
  DEPTH = atoi(argv[4]); int flo = argc > 6 ? atoi(argv[5]) : 0, fhi = argc > 6 ? atoi(argv[6]) : 99; u64 seed = argc > 7 ? atoll(argv[7]) : 0;
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); for (int i = 0; i < NC; i++) SURF[s][i] = h[i]; }
  A.resize(N*W14);
  { FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; } int hdr[4]; u64 n2;
    if (fread(hdr, 4, 4, f) != 4 || fread(&n2, 8, 1, f) != 1) return 1;
    if (hdr[0] != 0 || hdr[1] != H || hdr[2] != D || hdr[3] != W14 || n2 != N) { fprintf(stderr, "table is not K=0 H=%d D=%d\n", H, D); return 1; }
    fseek(f, NC*N, SEEK_CUR); if (fread(A.data(), 8, N*W14, f) != N*W14) return 1; fclose(f); }
  score.resize(N); noise.assign(N, 0); mt19937_64 rng(seed);
  for (u64 s = 0; s < N; s++) { int mx = 0, bp = 0, sum = 0; for (int i = 0; i < NC; i++) { mx = max(mx, (int)SURF[s][i]); sum += SURF[s][i]; if (i) bp += abs(SURF[s][i]-SURF[s][i-1]); } score[s] = mx*256+bp;
    if (seed) noise[s] = rng() % 1024; int fl = sum / 4; bool any = false; for (int w = 0; w < W14; w++) any |= A[s*W14+w] != 0;
    if (fl < flo || fl > fhi) memset(&A[s*W14], 0, W14*8); else if (any) allowed.push_back(s); }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); stampv.assign(N, 0); pop.assign(N, 0); Wn.assign(N*W14, 0); pend.assign(N*W14, 0); dirty.assign(N, 0); seen.assign(N, 0);
  if (flo > 0 || fhi < 99) { if (!resolve()) { fprintf(stderr, "no strategy inside floors %d..%d that serves the entries\n", flo, fhi); return 2; } }
  if (!entries_ok()) { fprintf(stderr, "input does not win the entry states\n"); return 2; }
  double t0 = omp_get_wtime(); grow(); Sparse S = take(); printf("grown (depth %d): %llu situations on %zu boards  (%.0fs)\n", DEPTH, (unsigned long long)S.states, S.boards.size(), omp_get_wtime()-t0); fflush(stdout);
  vector<u64> FULL = A; vector<uint32_t> fullAllowed = allowed;
  for (int it = 0; it < 40; it++) { set_pop(S); load(S.boards, nullptr, &S.m); closure(1); Sparse T = take(); if (T.states >= S.states) break; S = move(T); }
  printf("after re-closing inside itself: %llu situations on %zu boards\n", (unsigned long long)S.states, S.boards.size());
  FILE* o = fopen(argv[3], "wb"); uint32_t nb = S.boards.size(); fwrite(&nb, 4, 1, o);
  for (uint32_t q = 0; q < nb; q++) { fwrite(&S.boards[q], 4, 1, o); fwrite(&S.m[(u64)q*W14], 8, W14, o); } fclose(o); return 0; }
