// gfp_on: all winning situations that use only the boards of the given region files (their union).
// This is the largest universe a strategy on those boards can live in; minregion.py then finds the
// exact smallest strategy inside it.
// usage: gfp_on table.bin entry_states.txt out.w in1.w [in2.w ...]
#define MINIMIZE_NO_MAIN
#include "minimize.cpp"
int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: gfp_on table.bin entry_states.txt out.w in1.w [in2.w ...]\n"); return 1; }
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); for (int i = 0; i < NC; i++) SURF[s][i] = h[i]; }
  vector<u64> ORIG(N*W14);
  { FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; } int hdr[4]; u64 n2;
    if (fread(hdr, 4, 4, f) != 4 || fread(&n2, 8, 1, f) != 1 || n2 != N) return 1;
    fseek(f, NC*N, SEEK_CUR); if (fread(ORIG.data(), 8, N*W14, f) != N*W14) return 1; fclose(f); }
  FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
  while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R});
  fclose(e); vector<uint32_t> boards;
  for (int i = 4; i < argc; i++) { FILE* f = fopen(argv[i], "rb"); uint32_t nb, rk; u64 m[W14]; if (!f || fread(&nb, 4, 1, f) != 1) { perror(argv[i]); return 1; }
    for (uint32_t j = 0; j < nb; j++) { if (fread(&rk, 4, 1, f) != 1 || fread(m, 8, W14, f) != (size_t)W14) return 1; boards.push_back(rk); } fclose(f); }
  sort(boards.begin(), boards.end()); boards.erase(unique(boards.begin(), boards.end()), boards.end());
  A.assign(N*W14, 0); stampv.assign(N, 0); load(boards, ORIG.data(), nullptr);
  if (!resolve()) { fprintf(stderr, "these boards do not hold a strategy for the entry states\n"); return 2; }
  FILE* o = fopen(argv[3], "wb"); uint32_t nb = 0; fwrite(&nb, 4, 1, o); u64 st = 0;
  for (uint32_t s : boards) { u64 c = 0; for (int w = 0; w < W14; w++) c += __builtin_popcountll(A[(u64)s*W14+w]); if (!c) continue; nb++; st += c; fwrite(&s, 4, 1, o); fwrite(&A[(u64)s*W14], 8, W14, o); }
  fseek(o, 0, SEEK_SET); fwrite(&nb, 4, 1, o); fclose(o);
  printf("%zu boards given, %u hold winning situations, %llu situations in all\n", boards.size(), nb, (unsigned long long)st); return 0; }
