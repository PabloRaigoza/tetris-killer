// gpu_minimize: GPU search for a smaller winning region (board-removal local search).
//
// Idea (same shape as a replica local search): the GPU holds R copies ("replicas") of the
// current winning set A = gfp(boards in use). Each replica deletes a different random batch
// of boards, re-solves the greatest fixpoint with data-parallel sweeps, and checks that the
// opening's entry states still win. Surviving batches are then unioned (a second round tests
// unions of random subsets) and the best survivor becomes the new base.
//   * A batch of ONE board that fails is "essential" for good: the fixpoint is monotone in
//     the board set, so it stays essential as the set shrinks. When every board is essential
//     the board set is irredundant (no single board can be removed).
//   * Board update is bit-parallel: a board's 7x128 state bits are recomputed with 128-bit
//     shifts and masks (one shift per piece the bag may deal), not bit by bit.
// Every few rounds the CPU re-closes the region from the entry states (minimize.cpp's
// prefer-used closure) and saves it when it is smaller than the best so far.
//
// Two modes. "boards" (default) works on gfp(table restricted to the boards in use) and deletes
// whole boards. "states" starts from a closed set W itself and deletes single situations; when
// its pool is empty no single situation can be removed from W.
//
// usage: gpu_minimize table.bin entry_states.txt out.w minutes [seed] [start.w] [boards|states]
// The result is a .w file; it proves nothing until encode + checker accept it.
#define MINIMIZE_NO_MAIN
#include "minimize.cpp"
#include <cuda_runtime.h>
#include <string>
typedef uint32_t u32;
#define CK(x) do { cudaError_t e_ = (x); if (e_ != cudaSuccess) { fprintf(stderr, "CUDA error %s at line %d\n", cudaGetErrorString(e_), __LINE__); exit(9); } } while (0)

// new state bits of one board from BP[p][q] = OR over boards reachable by placing p of their plane q
__host__ __device__ inline void recompute(const u32* BP /*[7][7][4]*/, const u32* old /*[28]*/, u32* out /*[28]*/) {
  const u32 MW[5] = {0xAAAAAAAAu, 0xCCCCCCCCu, 0xF0F0F0F0u, 0xFF00FF00u, 0xFFFF0000u};
  for (int o = 0; o < 7; o++) {
    u32 w0 = old[o*4], w1 = old[o*4+1], w2 = old[o*4+2], w3 = old[o*4+3];
    for (int r = 0; r < 7; r++) {
      const u32* x1 = BP + (o*7 + r)*4; const u32* x2 = BP + (r*7 + o)*4;      // place o keep r | place r keep o
      u32 x[4] = {x1[0]|x2[0], x1[1]|x2[1], x1[2]|x2[2], x1[3]|x2[3]};
      u32 y[4];                                                                 // y[R] = x[R without r] for R containing r, else 1
      if (r < 5) { u32 m = MW[r]; int sh = 1 << r; for (int k = 0; k < 4; k++) y[k] = ((x[k] & ~m) << sh) | ~m; }
      else if (r == 5) { y[0] = ~0u; y[1] = x[0]; y[2] = ~0u; y[3] = x[2]; }
      else { y[0] = ~0u; y[1] = ~0u; y[2] = x[0]; y[3] = x[1]; }
      if (x[3] >> 31) y[r < 5 ? 0 : r - 4] |= 1u << (r < 5 ? (1 << r) : 0);  // R = {r}: bag refills to 127
      w0 &= y[0]; w1 &= y[1]; w2 &= y[2]; w3 &= y[3];
    }
    out[o*4] = w0 & ~1u; out[o*4+1] = w1; out[o*4+2] = w2; out[o*4+3] = w3;
  }
}
struct Dev { u32 *A, *succOff, *succDst, *predOff, *predDst, *roff, *rlist, *eoff, *ecand, *cnt; uint8_t *dc, *dn; int *dead, *changed; u32 nb, R, ne; int sm; };

__global__ void k_init(Dev d) { u64 i = (u64)blockIdx.x * blockDim.x + threadIdx.x; if (i >= (u64)d.R * d.nb) return; u32 b = i % d.nb;
  const u32* src = d.A + ((u64)d.R * d.nb + b) * 28; u32* dst = d.A + i * 28; for (int w = 0; w < 28; w++) dst[w] = src[w]; d.dc[i] = 0; d.dn[i] = 0; }
__global__ void k_remove(Dev d, u32 total) { u32 i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= total) return;
  u32 lo = 0, hi = d.R; while (hi - lo > 1) { u32 m = (lo + hi) / 2; if (d.roff[m] <= i) lo = m; else hi = m; }   // replica of list item i
  u32 b = d.sm ? d.rlist[i] >> 10 : d.rlist[i]; u64 base = (u64)lo * d.nb; u32* a = d.A + (base + b) * 28;
  if (d.sm) { u32 bit = d.rlist[i] & 1023; atomicAnd(&a[bit >> 5], ~(1u << (bit & 31))); } else for (int w = 0; w < 28; w++) a[w] = 0;
  for (u32 e = d.predOff[b]; e < d.predOff[b+1]; e++) d.dc[base + d.predDst[e]] = 1; }
__global__ void k_sweep(Dev d, int nrep) { u64 i = (u64)blockIdx.x * blockDim.x + threadIdx.x; if (i >= (u64)nrep * d.nb) return;
  u32 rep = i / d.nb, b = i % d.nb; if (!d.dc[i] || d.dead[rep]) return; d.dc[i] = 0;
  u64 base = (u64)rep * d.nb; u32* a = d.A + i * 28; u32 old[28]; bool any = false; for (int w = 0; w < 28; w++) { old[w] = a[w]; any |= old[w] != 0; }
  if (!any) return;
  u32 BP[196];
  for (int p = 0; p < 7; p++) { u32 acc[28]; for (int w = 0; w < 28; w++) acc[w] = 0;
    for (u32 e = d.succOff[b*7+p]; e < d.succOff[b*7+p+1]; e++) { const u32* x = d.A + (base + d.succDst[e]) * 28; for (int w = 0; w < 28; w++) acc[w] |= x[w]; }
    for (int w = 0; w < 28; w++) BP[p*28+w] = acc[w]; }
  u32 nw[28]; recompute(BP, old, nw); bool ch = false; for (int w = 0; w < 28; w++) if (nw[w] != old[w]) { a[w] = nw[w]; ch = true; }
  if (ch) { for (u32 e = d.predOff[b]; e < d.predOff[b+1]; e++) d.dn[base + d.predDst[e]] = 1; *d.changed = 1; } }
__global__ void k_entry(Dev d, int nrep) { u32 i = blockIdx.x * blockDim.x + threadIdx.x; if (i >= (u32)nrep * d.ne) return; u32 rep = i / d.ne, e = i % d.ne;
  if (d.dead[rep]) return; u64 base = (u64)rep * d.nb; bool ok = false;
  for (u32 c = d.eoff[e]; c < d.eoff[e+1] && !ok; c++) ok = d.A[(base + d.ecand[3*c]) * 28 + d.ecand[3*c+1]] & d.ecand[3*c+2];
  if (!ok) d.dead[rep] = 1; }
__global__ void k_count(Dev d, int nrep) { u64 i = (u64)blockIdx.x * blockDim.x + threadIdx.x; if (i >= (u64)nrep * d.nb) return; u32 rep = i / d.nb;
  if (d.dead[rep]) return; const u32* a = d.A + i * 28; u32 any = 0, pc = 0; for (int w = 0; w < 28; w++) { any |= a[w]; pc += __popc(a[w]); } if (any) atomicAdd(&d.cnt[rep], d.sm ? pc : 1u); }
__global__ void k_adopt(Dev d, u32 rep) { u32 b = blockIdx.x * blockDim.x + threadIdx.x; if (b >= d.nb) return;
  const u32* src = d.A + ((u64)rep * d.nb + b) * 28; u32* dst = d.A + ((u64)d.R * d.nb + b) * 28; for (int w = 0; w < 28; w++) dst[w] = src[w]; }
template <class T> static T* dalloc(size_t n) { T* p; CK(cudaMalloc(&p, n * sizeof(T))); return p; }
template <class T> static void up(T* d, const std::vector<T>& h) { if (!h.empty()) CK(cudaMemcpy(d, h.data(), h.size() * sizeof(T), cudaMemcpyHostToDevice)); }
static inline u32 blocks(u64 n) { return (u32)((n + 255) / 256); }

int main(int argc, char** argv) {
  if (argc < 5) { fprintf(stderr, "usage: gpu_minimize table.bin entry_states.txt out.w minutes [seed] [start.w] [boards|states]\n"); return 1; }
  const bool SM = argc > 7 && !strcmp(argv[7], "states");
  build_cnt(); N = 0; for (int h = 0; h <= H; h++) N += cnt[0][h][h&3];
  SURF.resize(N);
  #pragma omp parallel for
  for (u64 s = 0; s < N; s++) { int h[NC]; unrank(s, h); for (int i = 0; i < NC; i++) SURF[s][i] = h[i]; }
  vector<u64> ORIG(N*W14);
  { FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; } int hdr[4]; u64 n2;
    if (fread(hdr, 4, 4, f) != 4 || fread(&n2, 8, 1, f) != 1 || n2 != N) return 1;
    fseek(f, NC*N, SEEK_CUR); if (fread(ORIG.data(), 8, N*W14, f) != N*W14) return 1; fclose(f); }
  double minutes = atof(argv[4]); mt19937_64 rng(argc > 5 ? atoll(argv[5]) : 1);
  auto t0 = chrono::steady_clock::now(); auto el = [&] { return chrono::duration<double>(chrono::steady_clock::now()-t0).count()/60; };
  score.resize(N); for (u64 s = 0; s < N; s++) { int mx = 0, bp = 0; for (int i = 0; i < NC; i++) { mx = max(mx, (int)SURF[s][i]); if (i) bp += abs(SURF[s][i]-SURF[s][i-1]); } score[s] = mx*256+bp; }
  { FILE* e = fopen(argv[2], "r"); int hh[NC], a, b, R;
    while (fscanf(e, "%d %d %d %d %d %d %d %d %d %d %d %d", hh,hh+1,hh+2,hh+3,hh+4,hh+5,hh+6,hh+7,hh+8,&a,&b,&R) == 12) entries.push_back({rank_of(hh), a, b, R}); fclose(e); }
  A.assign(N*W14, 0); stampv.assign(N, 0); pop.assign(N, 0); Wn.assign(N*W14, 0); pend.assign(N*W14, 0); dirty.assign(N, 0); seen.assign(N, 0);
  Sparse best;
  auto save = [&] { FILE* o = fopen(argv[3], "wb"); uint32_t nb = best.boards.size(); fwrite(&nb, 4, 1, o);
    for (uint32_t q = 0; q < nb; q++) { fwrite(&best.boards[q], 4, 1, o); fwrite(&best.m[(u64)q*W14], 8, W14, o); } fclose(o); };
  auto report = [&](const char* what, const Sparse& S) { printf("[%6.1f min] %-40s boards %8zu  states %9llu\n", el(), what, S.boards.size(), (unsigned long long)S.states); fflush(stdout); };
  auto refine = [&](Sparse S) { for (int it = 0; it < 40; it++) { set_pop(S); load(S.boards, nullptr, &S.m); closure(1); Sparse T = take(); if (T.states >= S.states) break; S = std::move(T); } return S; };
  if (argc > 6) { FILE* f = fopen(argv[6], "rb"); uint32_t nb; if (!f || fread(&nb, 4, 1, f) != 1) return 1; best.boards.resize(nb); best.m.resize((u64)nb*W14);
      for (uint32_t j = 0; j < nb; j++) { if (fread(&best.boards[j], 4, 1, f) != 1 || fread(&best.m[(u64)j*W14], 8, W14, f) != (size_t)W14) return 1; for (int w = 0; w < W14; w++) best.states += __builtin_popcountll(best.m[(u64)j*W14+w]); }
      fclose(f); report("start set", best); }
  else { for (u64 s = 0; s < N; s++) { bool any = false; for (int w = 0; w < W14; w++) any |= ORIG[s*W14+w] != 0; if (any) allowed.push_back(s); }
      for (uint32_t s : allowed) memcpy(&A[(u64)s*W14], &ORIG[(u64)s*W14], W14*8);
      closure(0); best = refine(take()); report("closure + refine of the input", best); }
  const bool FLOOR = !SM && getenv("ORDER") && !strcmp(getenv("ORDER"), "floor");   // ORDER=floor: delete the fullest boards first, close only at the end
  int curF = 39; double Kmin = getenv("KMIN") ? atof(getenv("KMIN")) : 256;
  vector<uint8_t> floorOf(N); for (u64 s = 0; s < N; s++) { int sum = 0; for (int i = 0; i < NC; i++) sum += SURF[s][i]; floorOf[s] = sum / 4; }
  vector<uint8_t> essential(N, 0); vector<int32_t> cidx(N, -1); vector<u64> ESS; if (SM) ESS.assign(N*W14, 0);   // essential boards / situations
  size_t freeB, totalB; CK(cudaMemGetInfo(&freeB, &totalB));

  bool done = false;
  while (!done) {
    // ---- build an instance from the boards of `best`: base = gfp(ORIG restricted to them) ----
    if (SM) load(best.boards, nullptr, &best.m);
    else { load(best.boards, ORIG.data(), nullptr); if (!resolve()) { fprintf(stderr, "restriction lost an entry?!\n"); return 4; } }
    vector<uint32_t> B = best.boards; u32 nb = B.size(); for (u32 j = 0; j < nb; j++) cidx[B[j]] = j;
    vector<u32> so(nb*7+1, 0), sd, po(nb+1, 0), pd;
    { vector<vector<u32>> pl(nb);
      for (u32 j = 0; j < nb; j++) { int h[NC]; heights(B[j], h); u64 sc[64];
        for (int p = 0; p < 7; p++) { int n = successors(h, p, sc); for (int k = 0; k < n; k++) { int32_t t = cidx[sc[k]]; if (t >= 0) { sd.push_back(t); pl[t].push_back(j); } } so[j*7+p+1] = sd.size(); } }
      for (u32 j = 0; j < nb; j++) { sort(pl[j].begin(), pl[j].end()); pl[j].erase(unique(pl[j].begin(), pl[j].end()), pl[j].end()); pd.insert(pd.end(), pl[j].begin(), pl[j].end()); po[j+1] = pd.size(); } }
    vector<u32> eo(1, 0), ec;
    for (auto& e : entries) { int h[NC]; heights(e.s, h); u64 sc[64];
      for (int t = 0; t < 2; t++) { int place = t ? e.b : e.a, kp = t ? e.a : e.b; int n = successors(h, place, sc);
        for (int k = 0; k < n; k++) { int32_t c = cidx[sc[k]]; if (c >= 0) { int i = kp*128+e.R; ec.push_back(c); ec.push_back(i >> 5); ec.push_back(1u << (i & 31)); } } }
      eo.push_back(ec.size()/3); }
    Dev d; d.nb = nb; d.ne = entries.size(); d.sm = SM;
    size_t fixed = (sd.size() + pd.size() + so.size() + po.size() + ec.size()) * 4 + ((size_t)nb * 112) + (64u << 20);
    double budget = freeB * 0.90; if (getenv("GPU_GB")) budget = min(budget, atof(getenv("GPU_GB")) * 1e9);   // GPU_GB=14 caps the GPU memory used
    d.R = min<size_t>(2048, (size_t)((budget - fixed) / ((double)nb * (112 + 2 + 0.2))));
    if (d.R < 8) { fprintf(stderr, "not enough GPU memory\n"); return 5; }
    u32 R = d.R; d.A = dalloc<u32>((u64)(R+1)*nb*28); d.succOff = dalloc<u32>(so.size()); d.succDst = dalloc<u32>(sd.size()); d.predOff = dalloc<u32>(po.size()); d.predDst = dalloc<u32>(pd.size());
    size_t RLMAX = (SM ? (size_t)best.states * 2 : (size_t)nb * 64) + 4096; d.roff = dalloc<u32>(R+1); d.rlist = dalloc<u32>(RLMAX); d.eoff = dalloc<u32>(eo.size()); d.ecand = dalloc<u32>(ec.size()); d.cnt = dalloc<u32>(R);
    d.dc = dalloc<uint8_t>((u64)R*nb); d.dn = dalloc<uint8_t>((u64)R*nb); d.dead = dalloc<int>(R); d.changed = dalloc<int>(1);
    up(d.succOff, so); up(d.succDst, sd); up(d.predOff, po); up(d.predDst, pd); up(d.eoff, eo); up(d.ecand, ec);
    vector<u32> a32((u64)nb*28);     // host copy of the base
    { for (u32 j = 0; j < nb; j++) memcpy(&a32[(u64)j*28], &A[(u64)B[j]*W14], 112);
      // self-test of the bit-parallel update: the CPU fixpoint must be a fixpoint of recompute()
      u64 bad = 0;
      #pragma omp parallel for reduction(+:bad)
      for (u32 j = 0; j < nb; j++) { u32 BP[196] = {0}; for (int p = 0; p < 7; p++) for (u32 e = so[j*7+p]; e < so[j*7+p+1]; e++) for (int w = 0; w < 28; w++) BP[p*28+w] |= a32[(u64)sd[e]*28+w];
        u32 nw[28]; recompute(BP, &a32[(u64)j*28], nw); bad += memcmp(nw, &a32[(u64)j*28], 112) != 0; }
      if (bad) { fprintf(stderr, "self-test failed: %llu boards differ between CPU fixpoint and bit-parallel update\n", (unsigned long long)bad); return 6; }
      CK(cudaMemcpy(d.A + (u64)R*nb*28, a32.data(), a32.size()*4, cudaMemcpyHostToDevice)); }
    printf("[%6.1f min] instance: %u boards, %zu edges, %u replicas, self-test ok\n", el(), nb, sd.size(), R); fflush(stdout);
    u32 alive = SM ? (u32)best.states : nb;
    // run one batch of trials: lists[r] = boards replica r deletes. returns survivors' alive-board counts (0 = dead)
    auto trial = [&](const vector<vector<u32>>& lists) { vector<u32> ro(R+1, 0), rl; for (u32 r = 0; r < R; r++) { if (r < lists.size()) rl.insert(rl.end(), lists[r].begin(), lists[r].end()); ro[r+1] = rl.size(); }
      if (rl.size() > RLMAX) { fprintf(stderr, "removal list too long\n"); exit(7); }
      up(d.roff, ro); up(d.rlist, rl); CK(cudaMemset(d.dead, 0, R*sizeof(int))); CK(cudaMemset(d.cnt, 0, R*4));
      k_init<<<blocks((u64)R*nb), 256>>>(d); if (!rl.empty()) k_remove<<<blocks(rl.size()), 256>>>(d, (u32)rl.size());
      for (int sweep = 0; ; sweep++) { CK(cudaMemset(d.changed, 0, sizeof(int))); k_sweep<<<blocks((u64)R*nb), 256>>>(d, R); swap(d.dc, d.dn); k_entry<<<blocks((u64)R*d.ne), 256>>>(d, R);
        int ch; CK(cudaMemcpy(&ch, d.changed, sizeof(int), cudaMemcpyDeviceToHost)); if (!ch) break; }
      k_count<<<blocks((u64)R*nb), 256>>>(d, R); vector<u32> c(R); CK(cudaMemcpy(c.data(), d.cnt, R*4, cudaMemcpyDeviceToHost)); CK(cudaGetLastError()); return c; };
    double K = 64, lastck = el(); int rounds = 0; u64 trials = 0; bool rebuilt = false;
    while (!rebuilt && !done) {
      bool timeup = el() >= minutes;
      vector<u32> pool;
      for (u32 j = 0; j < nb; j++) { const u32* a = &a32[(u64)j*28];
        if (!SM) { bool any = false; for (int w = 0; w < 28; w++) any |= a[w] != 0; if (any && !essential[B[j]]) pool.push_back(j); }
        else { const u32* es = (const u32*)&ESS[(u64)B[j]*W14]; for (int w = 0; w < 28; w++) { u32 v = a[w] & ~es[w]; while (v) { int bt = __builtin_ctz(v); v &= v-1; pool.push_back(j << 10 | (w*32+bt)); } } } }
      bool finished = pool.empty();
      if (FLOOR && !finished) {       // coarse-to-fine passes, each from the fullest floor down: work on one floor until batches of Kmin fail there
        for (;;) { vector<u32> pf; for (u32 j : pool) if (floorOf[B[j]] == curF) pf.push_back(j);
          if (!pf.empty()) { pool.swap(pf); break; }
          if (--curF < 0) { curF = 39; Kmin = Kmin / 4; printf("[%6.1f min] next pass, batches down to %d; boards alive %u\n", el(), max(1, (int)Kmin), alive); fflush(stdout); } K = 4096; } }
      if (!finished && !timeup) {
        shuffle(pool.begin(), pool.end(), rng);
        size_t pos = 0; vector<vector<u32>> lists(R); int kint = max(1, (int)K); if (FLOOR) kint = max(1, min(kint, (int)(pool.size() / R)));
        for (u32 r = 0; r < R; r++) { int k = (r % 4 == 0 || pool.size() < (size_t)R * kint) ? 1 : kint; for (int q = 0; q < k; q++) { lists[r].push_back(pool[pos]); pos = (pos + 1) % pool.size(); } }
        vector<u32> c = trial(lists); trials += R; vector<u32> okr; u32 nk = 0, okk = 0, n1 = 0, ok1 = 0, ess = 0;
        for (u32 r = 0; r < R; r++) { bool ok = c[r] > 0; if (lists[r].size() == 1) { n1++; ok1 += ok; if (!ok) { u32 it = lists[r][0]; if (SM) { u32 bit = it & 1023; ESS[(u64)B[it >> 10]*W14 + (bit >> 6)] |= 1ull << (bit & 63); } else essential[B[it]] = 1; ess++; } } else { nk++; okk += ok; } if (ok) okr.push_back(r); }
        if (nk) { if (okk * 2 > nk) K = min(K * 2, FLOOR ? 65536.0 : 4096.0); else if (okk * 10 < nk) K = max(1.0, K / 2); }
        if (FLOOR && K < Kmin) { if (--curF < 0) { curF = 39; Kmin = Kmin / 4; printf("[%6.1f min] next pass, batches down to %d; boards alive %u\n", el(), max(1, (int)Kmin), alive); fflush(stdout); } K = 4096; }
        u32 bestr = ~0u, bestc = ~0u; vector<vector<u32>> ul(R);
        if (okr.size() == 1) { bestr = okr[0]; bestc = c[bestr]; }
        else if (okr.size() > 1) {      // union round: replica 0 = all surviving batches, then random subsets, last = the single best
          u32 single = okr[0]; for (u32 r : okr) if (c[r] < c[single]) single = r;
          static const double PR[6] = {1.0, 0.9, 0.75, 0.5, 0.25, 0.1};
          for (u32 r = 0; r < R; r++) { if (r == R-1) { ul[r] = lists[single]; continue; } double p = PR[r % 6];
            for (u32 q : okr) if (p >= 1 || (rng() >> 11) * (1.0/9007199254740992.0) < p) ul[r].insert(ul[r].end(), lists[q].begin(), lists[q].end());
            sort(ul[r].begin(), ul[r].end()); ul[r].erase(unique(ul[r].begin(), ul[r].end()), ul[r].end()); }
          vector<u32> c2 = trial(ul); trials += R; for (u32 r = 0; r < R; r++) if (c2[r] > 0 && c2[r] < bestc) { bestc = c2[r]; bestr = r; } }
        if (bestr != ~0u) { k_adopt<<<blocks(nb), 256>>>(d, bestr); alive = bestc; CK(cudaMemcpy(a32.data(), d.A + (u64)R*nb*28, a32.size()*4, cudaMemcpyDeviceToHost)); }
        rounds++;
        if (rounds % 10 == 0 || bestr == ~0u) { printf("[%6.1f min] round %d: batch %d ok %u/%u, single ok %u/%u (+%u essential), pool %zu, %s alive %u\n", el(), rounds, kint, okk, nk, ok1, n1, ess, pool.size(), SM ? "situations" : "boards", alive); fflush(stdout); }
      }
      if (FLOOR && !finished && !timeup) {              // floor order: never cut down to a closure early; just drop dead boards from the instance
        if (alive <= 0.7 * nb) { Sparse T; for (u32 j = 0; j < nb; j++) { bool any = false; for (int w = 0; w < 28; w++) any |= a32[(u64)j*28+w] != 0; if (!any) continue; T.boards.push_back(B[j]); size_t q = T.m.size(); T.m.resize(q + W14); memcpy(&T.m[q], &a32[(u64)j*28], 112); for (int w = 0; w < W14; w++) T.states += __builtin_popcountll(T.m[q+w]); }
          report("instance rebuilt on the boards alive", T); best = std::move(T); rebuilt = true; }
        if (el() - lastck >= 5) { lastck = el(); std::string tmp = std::string(argv[3]) + ".alive.tmp", fin = std::string(argv[3]) + ".alive"; FILE* o = fopen(tmp.c_str(), "wb"); uint32_t c = 0; fwrite(&c, 4, 1, o);   // checkpoint: restart with this file as start.w
          for (u32 j = 0; j < nb; j++) { bool any = false; for (int w = 0; w < 28; w++) any |= a32[(u64)j*28+w] != 0; if (!any) continue; c++; fwrite(&B[j], 4, 1, o); fwrite(&a32[(u64)j*28], 4, 28, o); }
          fseek(o, 0, SEEK_SET); fwrite(&c, 4, 1, o); fclose(o); rename(tmp.c_str(), fin.c_str()); }
        continue; }
      if (finished || timeup || el() - lastck >= 4) {   // CPU: re-close from the entries inside the GPU's base
        for (uint32_t s : allowed) memset(&A[(u64)s*W14], 0, W14*8); allowed.clear();
        for (u32 j = 0; j < nb; j++) { bool any = false; for (int w = 0; w < 28; w++) any |= a32[(u64)j*28+w] != 0; if (any) { memcpy(&A[(u64)B[j]*W14], &a32[(u64)j*28], 112); allowed.push_back(B[j]); } }
        if (!entries_ok()) { fprintf(stderr, "GPU base does not win the entries?!\n"); return 8; }
        set_pop(best); closure(1); Sparse T = refine(take()); char msg[96]; snprintf(msg, sizeof msg, "closure of GPU base (%llu trials)%s", (unsigned long long)trials, finished ? (SM ? ", NO SINGLE SITUATION REMOVABLE" : ", NO SINGLE BOARD REMOVABLE") : ""); report(msg, T);
        bool improved = T.states < best.states; if (improved) { best = std::move(T); save(); rebuilt = true; }
        if (timeup || (finished && !improved)) done = true;
        lastck = el();
      }
    }
    for (u32 j = 0; j < nb; j++) cidx[B[j]] = -1;
    cudaFree(d.A); cudaFree(d.succOff); cudaFree(d.succDst); cudaFree(d.predOff); cudaFree(d.predDst); cudaFree(d.roff); cudaFree(d.rlist); cudaFree(d.eoff); cudaFree(d.ecand); cudaFree(d.cnt); cudaFree(d.dc); cudaFree(d.dn); cudaFree(d.dead); cudaFree(d.changed);
  }
  save(); report("final", best); return 0;
}
