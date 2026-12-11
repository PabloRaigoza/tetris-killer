// lns_helper: serves sub-problems of "smallest strategy inside a universe" to small/lns.py.
// universe.w = every situation that may be used; current.w = a strategy inside it (closed, serves the entries).
// Command "floors a b" / "rand permille seed": free every universe situation on the chosen boards, keep the rest of
// the current strategy fixed, and write the clauses that keep the whole thing a strategy:
//   free situation v, deal r, no fixed reply   ->  (not v) or (some free reply)
//   fixed situation, deal r, no fixed reply    ->  (some free reply)        (same for entry states)
// Reply on stdout: u32 nvars, u32 nlits, int32 lits[nlits] (clauses end with 0, literal = +-(var+1)), u8 hint[nvars].
// Command "set" + nvars bytes installs the solver's answer; "save path" writes the current strategy as .w.
#define MINIMIZE_NO_MAIN
#include "../src/minimize.cpp"
static vector<int32_t> fbase; static vector<uint8_t> isfree, FL; static vector<uint32_t> freeB;
static inline int32_t vid(u64 s, int o, int R) { int b = o*128+R; const u64* m = &A[s*W14]; int c = 0; for (int w = 0; w < b/64; w++) c += __builtin_popcountll(m[w]); c += __builtin_popcountll(m[b/64] & ((1ull << (b%64)) - 1)); return fbase[s] + c; }
static void readw(const char* p, vector<u64>& T, vector<uint32_t>* boards) { FILE* f = fopen(p, "rb"); uint32_t nb, rk; if (!f || fread(&nb, 4, 1, f) != 1) { perror(p); exit(1); }
  for (uint32_t j = 0; j < nb; j++) { if (fread(&rk, 4, 1, f) != 1 || fread(&T[(u64)rk*W14], 8, W14, f) != (size_t)W14) exit(1); if (boards) boards->push_back(rk); } fclose(f); }
static u64 count(const vector<u64>& T, size_t* nb) { u64 c = 0; size_t b = 0; for (uint32_t s : allowed) { u64 x = 0; for (int w = 0; w < W14; w++) x += __builtin_popcountll(T[(u64)s*W14+w]); c += x; b += x != 0; } if (nb) *nb = b; return c; }
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: lns_helper universe.w current.w entry_states.txt\n"); return 1; }
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N); FL.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); int sum = 0; for (int i = 0; i < NC; i++) { SURF[s][i] = h[i]; sum += h[i]; } FL[s] = sum / 4; }
  A.assign(N*W14, 0); Wn.assign(N*W14, 0); readw(argv[1], A, &allowed); readw(argv[2], Wn, nullptr);
  for (u64 i = 0; i < N*W14; i++) if (Wn[i] & ~A[i]) { fprintf(stderr, "current strategy is not inside the universe\n"); return 2; }
  FILE* e = fopen(argv[3], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); fbase.assign(N, -1); isfree.assign(N, 0); size_t nb; u64 st = count(Wn, &nb); fprintf(stderr, "helper ready: universe %llu situations on %zu boards; current %llu on %zu\n", (unsigned long long)count(A, nullptr), allowed.size(), (unsigned long long)st, nb);
  char line[256];
  while (fgets(line, sizeof line, stdin)) {
    int fa, fb, pm; long seed; char path[200];
    if (sscanf(line, "floors %d %d", &fa, &fb) == 2 || sscanf(line, "rand %d %ld", &pm, &seed) == 2) {
      bool fl = line[0] == 'f'; mt19937_64 rng(fl ? 1 : seed); for (uint32_t s : freeB) { isfree[s] = 0; fbase[s] = -1; } freeB.clear(); uint32_t nv = 0;
      for (uint32_t s : allowed) if (fl ? (FL[s] >= fa && FL[s] <= fb) : (int)(rng() % 1000) < pm) { isfree[s] = 1; fbase[s] = nv; freeB.push_back(s); for (int w = 0; w < W14; w++) nv += __builtin_popcountll(A[(u64)s*W14+w]); }
      vector<uint8_t> hint(nv, 0); vector<vector<int32_t>> CL(omp_get_max_threads());
      // returns true if the need is already met by a fixed situation; otherwise fills lits with the free replies
      auto need = [&](u64 succ[7][64], int* ns, int o, int r, int R2, vector<int32_t>& lits) { lits.clear();
        for (int t = 0; t < 2; t++) { int place = t ? o : r, kp = t ? r : o;
          for (int j = 0; j < ns[place]; j++) { u64 s2 = succ[place][j]; if (!Abit(A, s2, kp, R2)) continue; if (isfree[s2]) lits.push_back(vid(s2, kp, R2) + 1); else if (Abit(Wn, s2, kp, R2)) return true; }
          if (o == r) break; }
        return false; };
      #pragma omp parallel
      { vector<int32_t>& cl = CL[omp_get_thread_num()]; vector<int32_t> lits; u64 succ[7][64]; int ns[7];
        #pragma omp for schedule(dynamic, 256)
        for (size_t q = 0; q < allowed.size(); q++) { u64 s = allowed[q]; const u64* m = isfree[s] ? &A[s*W14] : &Wn[s*W14]; bool any = false; for (int w = 0; w < W14; w++) any |= m[w] != 0; if (!any) continue;
          int h[NC]; heights(s, h); bool touch = isfree[s]; for (int p = 0; p < 7; p++) { ns[p] = successors(h, p, succ[p]); if (!touch) for (int j = 0; j < ns[p]; j++) if (isfree[succ[p][j]]) { touch = true; break; } }
          if (!touch) continue;
          for (int w = 0; w < W14; w++) { u64 bits = m[w]; while (bits) { int bt = __builtin_ctzll(bits); bits &= bits-1; int i = w*64+bt, o = i >> 7, R = i & 127; int32_t v = isfree[s] ? vid(s, o, R) : -1;
            if (v >= 0 && Abit(Wn, s, o, R)) hint[v] = 1;
            for (int r = 0; r < 7; r++) if (R >> r & 1) { int R2 = R & ~(1<<r); if (!R2) R2 = 127; if (need(succ, ns, o, r, R2, lits)) continue;
              if (v >= 0) cl.push_back(-(v+1)); else if (lits.empty()) { fprintf(stderr, "current strategy is not closed\n"); exit(3); }
              cl.insert(cl.end(), lits.begin(), lits.end()); cl.push_back(0); } } } } }
      vector<int32_t> all; for (auto& c : CL) all.insert(all.end(), c.begin(), c.end());
      for (auto& en : entries) { int h[NC]; heights(en.s, h); u64 sc[64]; vector<int32_t> lits; bool fixed = false;
        for (int t = 0; t < 2 && !fixed; t++) { int place = t ? en.b : en.a, kp = t ? en.a : en.b; int n = successors(h, place, sc);
          for (int j = 0; j < n; j++) { u64 s2 = sc[j]; if (!Abit(A, s2, kp, en.R)) continue; if (isfree[s2]) lits.push_back(vid(s2, kp, en.R) + 1); else if (Abit(Wn, s2, kp, en.R)) { fixed = true; break; } } }
        if (!fixed) { if (lits.empty()) { fprintf(stderr, "an entry is not served\n"); exit(3); } all.insert(all.end(), lits.begin(), lits.end()); all.push_back(0); } }
      uint32_t nl = all.size(); fwrite(&nv, 4, 1, stdout); fwrite(&nl, 4, 1, stdout); fwrite(all.data(), 4, nl, stdout); fwrite(hint.data(), 1, nv, stdout); fflush(stdout); }
    else if (!strncmp(line, "set", 3)) { uint32_t nv = 0; for (uint32_t s : freeB) for (int w = 0; w < W14; w++) nv += __builtin_popcountll(A[(u64)s*W14+w]);
      vector<uint8_t> val(nv); if (fread(val.data(), 1, nv, stdin) != nv) return 4; uint32_t v = 0;
      for (uint32_t s : freeB) for (int w = 0; w < W14; w++) { u64 bits = A[(u64)s*W14+w], nw = 0; while (bits) { int bt = __builtin_ctzll(bits); bits &= bits-1; if (val[v++]) nw |= 1ull << bt; } Wn[(u64)s*W14+w] = nw; }
      size_t nb2; u64 c = count(Wn, &nb2); printf("%llu %zu\n", (unsigned long long)c, nb2); fflush(stdout); }
    else if (sscanf(line, "save %199s", path) == 1) { FILE* o = fopen(path, "wb"); uint32_t nb2 = 0; fwrite(&nb2, 4, 1, o);
      for (uint32_t s : allowed) { bool any = false; for (int w = 0; w < W14; w++) any |= Wn[(u64)s*W14+w] != 0; if (!any) continue; nb2++; fwrite(&s, 4, 1, o); fwrite(&Wn[(u64)s*W14], 8, W14, o); }
      fseek(o, 0, SEEK_SET); fwrite(&nb2, 4, 1, o); fclose(o); printf("saved\n"); fflush(stdout); } }
  return 0; }
