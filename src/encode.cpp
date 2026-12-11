// encode: write the compact certificate (TOC2) from a .w state set and the opening text.
// usage: encode in.w opening.txt out.toc2
//
// TOC2 layout (little-endian):
//   "TOC2", u8 H, u8 D, u16 0, u32 boards, u32 states, u32 len_boards, u32 len_states, u32 openings
//   boards section : one LEB128 varint per board = number of valid boards skipped since the
//                    previous listed board, in lexicographic order of the 9 heights.
//                    Valid = heights 0..H, neighbours differ by <= D, sum % 4 == 0.
//   states section : per board, a byte with bit o set when some state holds piece o; then for
//                    each such o (ascending) the bag masks R (ascending), one byte each, the
//                    last one of the list with bit 7 set.
//   opening section: per position u8 hold, cur, R, keep, n, n x u16 rows, m, m x u16 rows after
//                    the move (rows bottom-up, bit x = column x).
#include "model.h"
using namespace std;
static void put(vector<uint8_t>& v, u64 x, int n) { for (int i = 0; i < n; i++) v.push_back(x >> (8*i) & 255); }
int main(int argc, char** argv) {
  if (argc < 4) { fprintf(stderr, "usage: encode in.w opening.txt out.toc2\n"); return 1; }
  build_cnt();
  FILE* f = fopen(argv[1], "rb"); if (!f) { perror(argv[1]); return 1; }
  uint32_t nb; if (fread(&nb, 4, 1, f) != 1) return 1;
  vector<uint8_t> bs, ss, os; u64 ns = 0; long long prev = -1;
  for (uint32_t j = 0; j < nb; j++) { uint32_t r; u64 m[14]; if (fread(&r, 4, 1, f) != 1 || fread(m, 8, 14, f) != 14) return 1;
    if ((long long)r <= prev) { fprintf(stderr, "boards not sorted\n"); return 1; }
    u64 gap = r - prev - 1; prev = r; while (gap >= 128) { bs.push_back(gap & 127 | 128); gap >>= 7; } bs.push_back(gap);
    int hm = 0; for (int o = 0; o < 7; o++) for (int R = 1; R < 128; R++) { int i = o*128+R; if (m[i>>6] >> (i&63) & 1) hm |= 1 << o; }
    ss.push_back(hm);
    for (int o = 0; o < 7; o++) if (hm >> o & 1) { int last = 0; for (int R = 1; R < 128; R++) { int i = o*128+R; if (m[i>>6] >> (i&63) & 1) last = R; }
      for (int R = 1; R <= last; R++) { int i = o*128+R; if (m[i>>6] >> (i&63) & 1) { ss.push_back(R | (R == last ? 128 : 0)); ns++; } } } }
  fclose(f);
  FILE* e = fopen(argv[2], "r"); if (!e) { perror(argv[2]); return 1; } int a, b, R, keep, n; uint32_t no = 0;
  while (fscanf(e, "%d %d %d %d %d", &a, &b, &R, &keep, &n) == 5) { os.push_back(a); os.push_back(b); os.push_back(R); os.push_back(keep);
    for (int k = 0; k < 2; k++) { if (k && fscanf(e, "%d", &n) != 1) return 1; os.push_back(n); for (int y = 0; y < n; y++) { int row; if (fscanf(e, "%d", &row) != 1) return 1; put(os, row, 2); } }
    no++; }
  fclose(e);
  vector<uint8_t> out = {'T','O','C','2', (uint8_t)H, (uint8_t)D, 0, 0};
  put(out, nb, 4); put(out, ns, 4); put(out, bs.size(), 4); put(out, ss.size(), 4); put(out, no, 4);
  out.insert(out.end(), bs.begin(), bs.end()); out.insert(out.end(), ss.begin(), ss.end()); out.insert(out.end(), os.begin(), os.end());
  FILE* o = fopen(argv[3], "wb"); fwrite(out.data(), 1, out.size(), o); fclose(o);
  printf("%s: %u boards, %llu states, %u opening positions, %zu bytes\n", argv[3], nb, (unsigned long long)ns, no, out.size());
  return 0;
}
