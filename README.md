# Tetris, beaten: the first machine-checked proof of all-Tetris play forever

**As far as I know, this is the world's first proof that 7-bag Tetris can be played forever
clearing nothing but Tetrises** — with hold, zero previews, from the empty board, against every
possible order of the bags.

I built a bot that plays guideline Tetris (10 columns, 7-bag randomizer, hold) so that **every
line clear is a Tetris**, forever, for **every** possible order of the bags. It comes with a
certificate that anyone can check in about a second.

- It needs **no previews**: the bot sees only the piece it is dealt and the piece in hold.
- The stack never rises above **12 rows**.
- "All Tetris line clears" under 7-bag is listed as an open question on the Hard Drop and
  tetris.wiki "Playing forever" pages. I answer it here with a computer-checked proof
  (hold, zero previews, from the empty board).

**Live page:** `docs/index.html` (GitHub Pages: set Pages to serve the `docs/` folder). It shows the
bot playing a live game with falling pieces, lights up the boards of the certificate as the bot
visits them, lets you deal the pieces yourself, and re-checks the whole proof in your browser.

## The winning region in 3D

[![The winning region as a tower of 20 floors](docs/graph.png)](docs/graph.html)

`docs/graph.html` is an interactive version (drag to rotate, point at a dot to see its board).
Every dot is one board of the certificate. The layout:

- **Up** is the number of pieces on the board. Placing a piece climbs one floor; a Tetris drops
  nine floors. The region spans 20 floors.
- **Across a floor** is the shape of the stack: one direction is tilt (left side taller or right
  side taller), the other is bowl or dome (edges taller or middle taller). Flat stacks sit in
  the middle.
- **Brightness** is how many situations (hold piece, bag contents) the certificate stores on
  that board.

## The current certificate

`cert/strategy.toc2` (the same bytes are in `docs/strategy.bin`):

| | |
|---|---|
| situations (board, hold piece, pieces left in the bag) | 777,994 |
| distinct boards | 181,347 |
| opening positions before the stack is clean | 29 |
| file size | 1,148,336 bytes |
| tallest stack | 12 rows |

This is the smallest region I have found so far, not a proven minimum. `logs/` records how it shrank:
155,464,695 states in the first certificate (990 MB) down to the file above.

## Check it yourself

```
make check
```

needs only `g++` (C++17). It builds and runs two independent checkers:

| Checker | What it replays | Rules implementation |
|---|---|---|
| `src/checker.cpp` | every situation against every piece the bag can deal, on a cell grid | pieces as rotated cell sets, plain hard drops, column bitmasks |
| `src/checker_srs.cpp` | the same, as controller inputs | spawn position, SRS rotation with wall kicks, shift, hard drop, hold; row bitmasks |
| `docs/index.html` | the same, in the browser ("Check every situation") | JavaScript, written separately |

Expected output:

```
certificate: 777994 situations on 181347 boards, 29 opening positions, 1148336 bytes
region: 777994 situations checked against 2326386 deals, 0 failures, tallest stack 12
opening: 29 positions and 42 starting deals checked, 0 failures
VERIFIED: from the empty board, every line clear is a Tetris, forever, for every 7-bag order
```

`make test` flips single bits of the certificate and confirms the checker rejects them.

### What the checkers prove

The certificate lists a set **W** of situations. A situation is what the bot faces just after a
move: the board, the piece in hold, and the set of pieces the current bag has not dealt yet.

1. **W is closed.** For every situation in W and every piece the bag may deal next, the bot can
   hard-drop either the dealt piece or the held one so that zero or exactly four lines clear and
   the result is again in W.
2. **The opening reaches W.** For each of the 42 possible first two pieces, the listed opening
   moves are legal, clear nothing, and every deal leads to another opening position or to a
   position with a move into W. (A flat floor does not fit S or Z without a gap, so the first
   moves are listed explicitly; some slide a piece under an overhang.)

By induction the bot never clears one, two or three lines and never tops out. Its whole rule is
"play any drop that lands in W". The checkers know nothing about how I found W.

## Certificate format (TOC2)

Little-endian. Pieces are numbered I O T S Z J L = 0..6; a bag set is a 7-bit mask.

```
"TOC2", u8 H, u8 D, u16 0, u32 boards, u32 situations, u32 len_boards, u32 len_states, u32 openings
boards  : one LEB128 varint per board = how many valid boards are skipped since the previous
          listed one, in lexicographic order of the 9 column heights
          (valid: heights 0..H, neighbours differ by at most D, sum divisible by 4)
states  : per board, one byte with bit o set if some situation holds piece o; then for each such
          o, ascending, the bag masks, one byte each, the last one with bit 7 set
opening : per position u8 hold, cur, bag, keep, n, n x u16 rows, m, m x u16 rows after the move
          (rows bottom-up, bit x = column x)
```

The board is 9 stack columns plus the right-hand column, which stays empty except for the I
piece that scores the Tetris. Boards in W have no holes, so 9 heights describe them.

## How I found it

| Step | Program | Result |
|---|---|---|
| Solve the safety game on clean 9-column stacks (heights <= 12, neighbours differ by <= 3) as a greatest fixpoint | `src/solver.cpp` | 8,331,625 boards with a winning state |
| Search the opening on the real cell grid | `src/opening.py`, `opening_tree.py`, `opening_txt.py` | 29 positions, 86 entry states |
| Delete boards while the entry states stay winning | `src/shrink.cpp` | 675,547 boards |
| Close the region from the entry states, preferring states already in use; delete more boards, re-solve, repeat | `src/minimize.cpp` | 403,751 boards, 3,488,041 situations |
| Same search on the GPU: hundreds of replicas each delete different boards and re-solve with bit-parallel sweeps | `src/gpu_minimize.cu` | 229,366 boards, 2,019,725 situations |
| Start again from the full table and delete the fullest boards first (whole floors on the CPU, then the GPU in the same order) | `src/peel.cpp`, `src/gpu_minimize.cu` with `ORDER=floor` | 178,152 boards, 939,224 situations |
| Exact solver (CP-SAT) on bands of floors: free every winning situation on the band, keep the rest fixed, take the proven smallest fill | `src/gfp_on.cpp`, `small/lns_helper.cpp`, `small/lns.py` | 178,395 boards, 835,097 situations (3-floor bands), then 178,411 boards, 818,172 (6-floor bands) |
| Exact smallest closed sub-region of that result | `small/region_graph.cpp`, `small/minregion.py`, `small/keep2w.py` | 178,411 boards, 817,464 situations |
| Second fullest-first GPU run (other seed), union of both board sets, exact band solver on the union, then exact pruning | same tools | 181,347 boards, 777,994 situations |
| Write the compact file | `src/encode.cpp` | 1.2 MB |

`make regen` reruns the CPU pipeline from nothing (about 25 minutes on 16+ cores, 5 GB of RAM).
The GPU step is optional and needs CUDA:

```
make bin/gpu_minimize
./bin/gpu_minimize tables/k0_small.bin tables/entry_states.txt tables/gpu_best.w 600 1 tables/region.w
./bin/encode tables/gpu_best.w cert/opening.txt cert/strategy.toc2 && make check
```

A result from any of the search programs counts only after `make check` accepts the encoded file.

I also tried other restricted models with the solver (hold, no previews): height caps 11 and 10 with
neighbour difference 3 also have a winning region; cap 9 does not; neighbour difference 2 does not;
no hold with 0 or 1 preview (cap 12) does not. A failure rules out only that restricted family.

## Limits of the claim

- The proof is about the placement puzzle: unlimited thinking time, no gravity or lock-delay pressure.
- `checker_srs.cpp` is my own implementation of the guideline rules, not a third-party engine.
- I have not proven the region minimal, and I did not minimise the opening (29 positions).

## Layout

```
cert/       strategy.toc2 (the certificate), opening.txt (its opening, as text)
docs/       the web page, the 3D graph page and a copy of the certificate (GitHub Pages root)
src/        solver, shrink, minimize, gpu_minimize, encode, the two checkers, opening search (Python)
src/legacy/ tools for the first, 990 MB certificate format
tests/      mutation test
tables/     small inputs kept in git; the big tables are regenerated
logs/       run logs
reports/    literature review
```
