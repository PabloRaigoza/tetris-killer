// peel: coarse board deletion from the FULL winning table, highest floors first.
// (On small boards with proven minimums, deleting the fullest boards first was the deletion order
// that reached the true minimum; see small/calibrate.py.)
// Tries to delete a whole floor (boards holding the same number of pieces); when that loses an
// entry state, splits the floor into random halves, down to chunks of MINCHUNK boards.
// Output: the boards still alive, with all their winning situations (.w) -> input for gpu_minimize.
// usage: peel table.bin entry_states.txt out.w [seed] [minchunk]
#define MINIMIZE_NO_MAIN
#include "minimize.cpp"
#include <functional>
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: peel table.bin entry_states.txt out.w [seed] [minchunk]\n"); return 1; }
  mt19937_64 rng(argc > 4 ? atoll(argv[4]) : 1); size_t MINCHUNK = argc > 5 ? atoll(argv[5]) : 2048;
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); for (int i = 0; i < NC; i++) SURF[s][i] = h[i]; }
  A.resize(N*W14);
  { FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; } int hdr[4]; u64 n2;
    if (fread(hdr, 4, 4, f) != 4 || fread(&n2, 8, 1, f) != 1 || n2 != N) return 1;
    fseek(f, NC*N, SEEK_CUR); if (fread(A.data(), 8, N*W14, f) != N*W14) return 1; fclose(f); }
  vector<vector<uint32_t>> byfloor(40);
  for (u64 s = 0; s < N; s++) { bool any = false; for (int w = 0; w < W14; w++) any |= A[s*W14+w] != 0; if (!any) continue; allowed.push_back(s); int sum = 0; for (int i = 0; i < NC; i++) sum += SURF[s][i]; byfloor[sum/4].push_back(s); }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); stampv.assign(N, 0); if (!entries_ok()) { fprintf(stderr, "input does not win the entry states\n"); return 2; }
  double t0 = omp_get_wtime(); vector<u64> snap; int trials = 0;
  auto alive = [&](uint32_t s) { for (int w = 0; w < W14; w++) if (A[(u64)s*W14+w]) return true; return false; };
  auto countAlive = [&] { size_t c = 0; for (uint32_t s : allowed) c += alive(s); return c; };
  function<void(vector<uint32_t>&, int)> go = [&](vector<uint32_t>& v, int F) {
    vector<uint32_t> live; for (uint32_t s : v) if (alive(s)) live.push_back(s); if (live.empty()) return;
    snap = A; for (uint32_t s : live) { memset(&A[(u64)s*W14], 0, W14*8); stampv[s] = G; } trials++;
    bool ok = resolve();
    if (ok) { printf("[%5.0fs] floor %2d: deleted a chunk of %zu boards; %zu boards alive\n", omp_get_wtime()-t0, F, live.size(), countAlive()); fflush(stdout); return; }
    A = snap; if (live.size() <= MINCHUNK) return;
    shuffle(live.begin(), live.end(), rng); vector<uint32_t> l(live.begin(), live.begin() + live.size()/2), r(live.begin() + live.size()/2, live.end()); go(l, F); go(r, F); };
  for (int F = 39; F >= 0; F--) if (!byfloor[F].empty()) { go(byfloor[F], F); printf("[%5.0fs] floor %2d done: %zu boards alive, %d trials\n", omp_get_wtime()-t0, F, countAlive(), trials); fflush(stdout); }
  FILE* o = fopen(argv[3], "wb"); uint32_t nb = countAlive(); fwrite(&nb, 4, 1, o); u64 st = 0;
  for (uint32_t s : allowed) if (alive(s)) { fwrite(&s, 4, 1, o); fwrite(&A[(u64)s*W14], 8, W14, o); for (int w = 0; w < W14; w++) st += __builtin_popcountll(A[(u64)s*W14+w]); } fclose(o);
  printf("final: %u boards alive, %llu winning situations on them\n", nb, (unsigned long long)st); return 0; }
