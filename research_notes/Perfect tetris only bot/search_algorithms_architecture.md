# Search algorithms and architecture for a perfect / provably-correct "Tetris-only" bot

Scope: guideline-style Tetris (10x20 visible board, 7-bag, SRS, hold, up to 5-6 previews). The goal is a bot whose every line clear is a 4-line Tetris and which never tops out. Techniques from NES or other rulesets are flagged as such.

Conventions used in these notes:
- "Source code read" means I shallow-cloned the repository on 2026-12-10 and read the file directly. Commits: cold-clear-2 `ed8b193` (2022-06-29), cold-clear `279edd7` (2022-01-18), solution-finder `0e7c935` (2024-01-26), StackRabbit `a1d0cb7` (2026-11-22).
- "Own derivation" marks arithmetic or reasoning I did myself. It is not a sourced fact. The counting script is at `/tmp/claude-1000/s/250921639557/scratchpad/calc/counts.py` (session scratchpad, may be cleaned up); its outputs are reproduced below.
- "9-0 stack" means 9 stack columns plus one empty well column at a wall.

---

## 1. Board representation and move generation

### Takeaway
Modern engines store the board as ten column-wise `u64` bitboards (Cold Clear 2) or a single row-major 60-bit `long` for fields of at most 6 rows (solution-finder), and generate placements with a shortest-path search (Dijkstra on soft-drop count) over (x, y, rotation) states using SRS kick tables, seeded from all hard-drop positions when the stack is low. I found no published nodes-per-second figures for any of these engines.

### Cited Findings

**Cold Clear 2 (guideline, Rust)**
- The README lists four technical features: "Column-major bitboards", "Multithreaded search", "Transposition-aware game tree", "MCTS-inspired tree expansion". — [cold-clear-2 README](https://github.com/MinusKelvin/cold-clear-2)
- The board is `pub struct Board { pub cols: [u64; 10] }`. Placing a piece sets `cols[x] |= 1 << y`. Full lines are detected by AND-folding the ten columns (`self.cols.iter().fold(!0, |a, b| a & b)`), and removed by a per-column `clear_lines(c, lines)`. (Source code read.) — [cold-clear-2 src/data.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/data.rs)
- The search state is `GameState { board, bag: EnumSet<Piece>, reserve: Piece, back_to_back: bool, combo: u8 }`. It derives `Hash`/`Eq`, so the whole struct is the transposition key. "reserve" unifies the hold piece and the next piece: on `advance`, if the placed piece is not the `next` piece, `reserve` becomes `next`. (Source code read.) — [cold-clear-2 src/data.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/data.rs)
- Move generation (`find_moves(board, piece) -> Vec<(Placement, u32)>`) is a Dijkstra search: a `BinaryHeap` of intermediate positions keyed by soft-drop count, an `AHashMap<Placement, u32>` of best costs, and a `CollisionMaps::new(board, piece)` built once per call. Each expanded position generates: drop to floor, shift left, shift right, rotate CW, rotate CCW (each through a 5-entry SRS kick table built at compile time by `piece_lut!`/`rotation_lut!`). Lock positions are deduplicated by `canonical_form()`. The returned `u32` is the minimum soft-drop distance for that placement. (Source code read.) — [cold-clear-2 src/movegen.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/movegen.rs)
- "Fast mode": if every column has height below 16 (`c.leading_zeros() > 64 - 16`), the generator skips simulating movement from spawn. It seeds the search with every unobstructed (rotation, x) at y = 19, hard-drops each, and only explores further from the landed positions (positions "above the stack" are pruned). Otherwise it starts from the spawn location (x = 4, y = 19, or y = 20 if obstructed) and returns no moves if spawn is blocked. (Source code read.) — [cold-clear-2 src/movegen.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/movegen.rs)
- The transposition table is a `StateMap`: 4096 shards (`SHARD_INDEX_BITS = 12`), each a `RwLock<IntMap<u64, V>>`, keyed by the ahash of the `GameState`. (Source code read.) — [cold-clear-2 src/map.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/map.rs)
- A criterion benchmark for `find_moves` exists (boards named "empty" and "tspin", all 7 pieces), but the repo publishes no results. (Source code read.) — [cold-clear-2 benches/movegen.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/benches/movegen.rs)

**Cold Clear 1 (guideline, Rust)**
- The board is row-major: `Board<R = u16> { cells: ArrayVec<[R; 40]>, column_heights: [i32; 10], combo, b2b_bonus, hold_piece, next_pieces, bag: EnumSet<Piece> }`. (Source code read.) — [cold-clear libtetris/src/board.rs](https://github.com/MinusKelvin/cold-clear/blob/master/libtetris/src/board.rs)
- The author's memory comparison for hashing boards in the DAG: naive `[[bool; 10]; 40]` 400 bytes; simple bitboard `[u16; 40]` 80 bytes; compact bitboard 50 bytes; bitboard slice omitting empty rows about 36 bytes; compact slice about 28 bytes; a run-length scheme about 25-32 bytes. — [cold-clear bot/src/dag.rs header comment](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)

**solution-finder (guideline, Java)**
- `SmallField` holds a field of height at most 6 in one `long xBoard`, row-major, with bit order "(0,0), (1,0), ..., (9,0), (0,1), ..." from the least significant bit, i.e. 60 bits. Larger fields use `MiddleField` / `LargeField`. (Source code read.) — [solution-finder core/field/SmallField.java](https://github.com/knewjade/solution-finder/blob/main/src/main/java/core/field/SmallField.java)
- knewjade's write-up on enumerating perfect clears says the packing stage uses column-wise bitboards so that horizontal shifts are `<<` and collision checks are `x & y == 0`. — [knewjade gist, Tetris Advent Calendar 2017](https://gist.github.com/knewjade/0a44ae8178526746477e5830bd38107c)
- sfinder exposes reachability modes through `--drop`: `softdrop` (soft drop plus rotation-in, unrestricted), `harddrop` (hard drop only), `180`, and `t-softdrop` (T soft drop, others hard drop). Kick tables are loaded from a properties file (`--kicks srs` by default). — [sfinder percent docs](https://solution-finder.readthedocs.io/)

**Other**
- wirelyre/tetra-tools contains `srs-4l` ("4-line bitboards, implementing SRS"), `legal-boards` ("compute all possible 10-piece perfect clears"), and `compute` ("multicore utility library"). — [wirelyre/tetra-tools](https://github.com/wirelyre/tetra-tools)
- BetaTetris tablebase (NES ruleset) packs each board as 200 bits in 25 bytes and requires BMI2 and AVX2. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- StackRabbit (NES ruleset) stores the board as `unsigned int board[20]` (one int per row) plus `int surfaceArray[10]` of column heights. (Source code read.) — [StackRabbit src/backend/eval.cpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/eval.cpp)
- Tetris Bot Protocol (TBP) is the JSON protocol Cold Clear 2 speaks; its `start` message carries `hold`, `queue`, `combo`, `back_to_back`, `board` and a `randomizer` field that can be `seven_bag` with a `bag_state`. (Source code read: `lib.rs` matches on `Randomizer::SevenBag { bag_state }`.) — [cold-clear-2 src/lib.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/lib.rs); spec at [tetris-bot-protocol/tbp-spec](https://github.com/tetris-bot-protocol/tbp-spec)

### Inferences
- For a Tetris-only 9-0 bot that forbids holes and overhangs, the full bitboard is redundant: a hole-free, overhang-free stack is fully described by 9 column heights (plus the well height, which is 0 between Tetrises). Move generation collapses to "for each piece, rotation and x, check that the piece's bottom profile matches the surface exactly", which is a table lookup on adjacent height differences. No kick/spin/tuck logic is needed for the clean-placement subset, because every such placement is a straight hard drop.
- A general SRS move generator is still needed for two things: (a) confirming that each hard drop is actually reachable from spawn when the stack is tall (Cold Clear 2 only trusts the "start above the stack" shortcut when all columns are below 16), and (b) an optional extended move set (tucks/spins under overhangs) if the clean-only game turns out not to be winnable.
- Restricting the bot to a subset of legal moves is sound for a guarantee: a winning strategy in the restricted game is also a winning strategy in the real game, as long as every restricted move is legal and reachable in the real game. Restricting the adversary (piece sequence) is never sound.

### Gaps
- Nodes per second: I found no published figure for Cold Clear, Cold Clear 2, sfinder or StackRabbit. One search returned nothing relevant; the Cold Clear 2 criterion benchmark exists but has no published output. I did not build and run it.
- MinusKelvin blog posts on move generation / Cold Clear design: a search did not surface any; the design documentation I found is the long header comment in Cold Clear 1's `dag.rs` and the source itself.
- I did not read tetra-tools source, so its board-graph construction and counts are not covered beyond the README one-liners.

---

## 2. Look-ahead search under 7-bag (sequence counts, hold, expectimax vs minimax, Cold Clear's speculation)

### Takeaway
Under 7-bag the unseen future is a small, exactly enumerable chance process: at most 7 possible next pieces, 5040 orders per bag, and the randomizer's hidden state is just "which pieces remain in the current bag". Cold Clear handles pieces beyond the queue by "speculation": it expands a child list for each piece still possible in the bag and backs up the average over those pieces of the best child (expectimax); a proof-oriented bot would replace the average with a minimum (worst case over bag orders).

### Cited Findings
- 7-bag: "The seven tetrominoes are shuffled and drawn from the bag one by one"; there are 7! = 5,040 permutations. — [tetris.wiki Random Generator](https://tetris.wiki/Random_Generator)
- "The Random Generator can produce a run of no more than 12 tetrominoes between one I piece and the next." — [tetris.wiki Random Generator](https://tetris.wiki/Random_Generator)
- "runs of S and Z tetrominoes are limited to a length of 4"; four consecutive snakes across two bags has total probability 1/441. — [tetris.wiki Random Generator](https://tetris.wiki/Random_Generator)
- Cold Clear 2 enables speculation only when the frontend declares a 7-bag randomizer (`let speculate = matches!(start.randomizer, Randomizer::SevenBag { .. })`); with an unknown randomizer the bag is treated as all 7 pieces. The initial bag state is reconstructed by walking the visible queue backwards. (Source code read.) — [cold-clear-2 src/lib.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/lib.rs)
- Cold Clear 2's DAG is organised as one layer per piece placed. A layer is either `Known` (its piece is in the visible queue) or `Speculated`. When a new piece is revealed, the first speculated layer is converted (`despeculate`); the code has a `// TODO: backprop despeculated values` at that point. (Source code read.) — [cold-clear-2 src/dag.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/dag.rs)
- In a speculated layer, each node stores children grouped by speculated piece (`PackedChildren` with `start_indices: [u16; 8]`), each group sorted by evaluation. The node's value is `E::average(bag.iter().map(|p| children[p].first().cached_eval))`, i.e. the mean over pieces still in the bag of the best child for that piece. (Source code read.) — [cold-clear-2 src/dag/speculated.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/dag/speculated.rs)
- In `average`, a piece with no legal child contributes -1000.0. (Source code read.) — [cold-clear-2 src/bot/freestyle.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/bot/freestyle.rs)
- Selection (the "MCTS-inspired" part) in a speculated layer: pick the next piece uniformly at random from the node's bag, then pick child index `((-ln(s) / exploration) % len)` with `s` uniform in (0,1), over the eval-sorted child list. So better-ranked children are sampled exponentially more often. Default `freestyle_exploitation` is 0.693... (ln 2). Backpropagation walks parent links (`parents: &[(u64, Placement, Piece)]`) and only continues upward when a node's value changes. (Source code read.) — [cold-clear-2 src/dag/speculated.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/dag/speculated.rs); [default.json](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/default.json)
- Cold Clear 1 describes the same idea: "A generation contains all of the nodes that involve placing a specific number of pieces on the board"; "If the associated piece is not known, the generation is a speculated generation"; "The eval of a speculated node should be the expected value". It also documents the three hold cases (hold disabled; hold empty, so the reserve is the next piece; hold full) and notes that the same board with the same reserve piece can be reached with hold empty or full, distinguished by `reserve_is_hold`. — [cold-clear bot/src/dag.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)
- Cold Clear 1's file header calls its structure "the DAG structure Cold Clear uses to store think results and facilitate the Monte Carlo Tree Search". — [cold-clear bot/src/dag.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)
- sfinder pattern syntax for enumerating sequences: `*` is any of 7 pieces; `*p3` is 7P3 = 210 ordered draws; `*!` = `*p7` = 5040; `I, [TIJLSZO]p4` = 840 sequences; elements are concatenated with commas and counts multiply (so `*!,*!` is two full bags). — [sfinder patterns docs](https://solution-finder.readthedocs.io/)
- sfinder enumerates hold reorderings explicitly: `ForwardOrderLookUp` is documented in a code comment as "enumerate all piece sequences obtainable from the given sequence by using hold"; the construction starts with 2 orders for depth 2 and doubles the candidate list for each additional piece (place it, or hold it). (Source code read.) — [solution-finder common/order/ForwardOrderLookUp.java](https://github.com/knewjade/solution-finder/blob/main/src/main/java/common/order/ForwardOrderLookUp.java)
- StackRabbit (NES, no hold, 1 preview, non-bag RNG) notes that the piece sequence is non-adversarial, so alpha-beta does not apply, and that "At lower depth (depth 3 or less), Stackrabbit can do a fully exhaustive search over all possible upcoming sequences"; deeper it samples playouts ("3000 playouts at depth 10, for each of 8 promising moves"; live play uses `playoutCount = 400`, `playoutLength = 6`). — [StackRabbit README](https://github.com/GregoryCannon/StackRabbit)

### Inferences
All of the following are **own derivations** (script output unless noted).

- **Number of possible continuations.** With the bag state known, the number of distinct sequences for the next n unseen pieces, by number of pieces o already drawn from the current bag (o = 0..6):

  | n | o=0 | o=1 | o=2 | o=3 | o=4 | o=5 | o=6 |
  |---|---|---|---|---|---|---|---|
  | 1 | 7 | 6 | 5 | 4 | 3 | 2 | 1 |
  | 2 | 42 | 30 | 20 | 12 | 6 | 2 | 7 |
  | 3 | 210 | 120 | 60 | 24 | 6 | 14 | 42 |
  | 5 | 2,520 | 720 | 120 | 168 | 252 | 420 | 840 |
  | 7 | 5,040 | 5,040 | 5,040 | 5,040 | 5,040 | 5,040 | 5,040 |
  | 10 | 1,058,400 | 604,800 | 302,400 | 120,960 | 30,240 | 70,560 | 211,680 |
  | 14 | 25,401,600 (= 5040^2) for every o | | | | | | |
  | 21 | 128,024,064,000 (= 5040^3) for every o | | | | | | |

  Any window of exactly 7k pieces has 5040^k continuations regardless of offset. The branching factor of the chance node is at most 7 and averages 4 over a bag, far below the 7 of a memoryless randomizer.

- **Hold reorderings.** From a fixed queue of n pieces with empty hold, the number of distinct placement orders reachable with hold is 2^(n-1) (verified by brute force for n = 1..8: 1, 2, 4, 8, 16, 32, 64, 128). This matches sfinder's doubling construction. Equivalent statement: at each step the player places either the current piece or the hold piece, so hold gives a "choose 1 of 2" buffer and can delay any single piece arbitrarily long, but cannot bring a piece forward past what is visible.

- **Information state of the randomizer.** What the bot knows is (visible window of w = 1 + previews pieces, set of pieces already drawn from the bag that the next unseen piece comes from, hold). Distinct (window, drawn-set) combinations, and the same multiplied by 8 hold options (7 pieces or empty; an upper bound):

  | previews | window w | queue-info states | x 8 hold |
  |---|---|---|---|
  | 0 | 1 | 448 | 3,584 |
  | 1 | 2 | 1,393 | 11,144 |
  | 2 | 3 | 3,948 | 31,584 |
  | 3 | 4 | 11,424 | 91,392 |
  | 4 | 5 | 39,480 | 315,840 |
  | 5 | 6 | 160,020 | 1,280,160 |
  | 6 | 7 | 640,080 | 5,120,640 |

  Sanity check for w = 1: sum over r = 1..6 of C(7,r)*r, plus 7 for the empty-bag case, = 448.

- **Expectimax vs minimax vs beam.** For maximising average attack (Cold Clear's goal) the mean over bag pieces is correct. For a "never burns, never tops out" guarantee the right backup operator is AND over the possible next pieces (a boolean minimax): a state is safe only if for every piece the bag can produce there is a safe reply. Beam search with speculation can only ever provide evidence, because pruned branches are not examined.
- **More previews can only help.** A strategy that works with k previews also works with k+1 (ignore the extra information). So a closure proof found with few previews (small information state, smaller table) transfers upward to the 5-6 preview target. Conversely, failure to find a winning set with few previews says nothing about 5 previews.
- With 5 previews + hold the bot always sees 6 pieces and usually knows the 7th by elimination (when the window ends one short of a bag boundary), so within-bag uncertainty is often zero; the real uncertainty is the order of the next bag.

### Gaps
- I did not find a write-up by MinusKelvin explaining why averaging (rather than something risk-sensitive) was chosen; the behaviour above is from code only.
- I did not verify whether Cold Clear 2's known-layer selection differs materially from the speculated-layer rule (`dag/known.rs` was not read in full).

---

## 3. Exhaustive / guaranteed approaches (sfinder, AND-OR graphs, safety games, retrograde analysis, proof-number search, tablebases)

### Takeaway
sfinder's `percent` is a "for each piece sequence, does there exist a solution" computation with memoisation across hold-equivalent sequences; it is exhaustive over sequences but finite-horizon. The Tetris-only-forever claim is an infinite-horizon safety game ("for all piece reveals there exists a placement that stays in the safe set"), whose winning region is the greatest fixpoint of a controllable-predecessor operator; BetaTetris's NES tablebase is the closest existing Tetris precedent (backward expectimax over an explicit closed board set, with everything outside the set treated as a loss).

### Cited Findings

**solution-finder**
- Commands: `percent` "Calculate the probability of getting a perfect clear from a specified field"; `path` "Output all the operations for a perfect clear from a specified field"; `setup` "Outputs all the operations to fill according to a specified form"; `cover` "Calculate the coverage of piece sequences for specified operations". — [knewjade/solution-finder README](https://github.com/knewjade/solution-finder)
- `percent` options include `--hold` (default use), `--clear-line` (default 4), `--drop` (default softdrop), `--tree-depth` (default 3; prints success rate per leading-piece prefix), `--failed-count` (default 100), `--threads`. — [sfinder percent docs](https://solution-finder.readthedocs.io/)
- Caveat from the docs: sfinder only uses the minimum number of pieces needed (if a PC needs 5 pieces, it uses 6 with hold and 5 without), so supplying longer patterns can make the displayed percentage differ from expectations; a warning is printed. — [sfinder percent docs](https://solution-finder.readthedocs.io/)
- How `percent` works per sequence (source code read): each target sequence is a `Task`. It (1) looks the sequence up in a shared `ConcurrentVisitedTree` (a trie keyed by piece, storing SUCCEED / FAILED / NO_RESULT); (2) if unknown, runs `CheckerUsingHold.check`, a depth-first search (stack via `pollLast`) that stops at the first perfect clear found; (3) stores the result; (4) on success, takes the placement order of the found solution and uses `OrderLookup.reverseBlocks` to compute every draw order that could produce that placement order via hold, marking all of them SUCCEED in the trie. — [solution-finder concurrent/checker/invoker/using_hold/Task.java](https://github.com/knewjade/solution-finder/blob/main/src/main/java/concurrent/checker/invoker/using_hold/Task.java); [CheckerUsingHold.java](https://github.com/knewjade/solution-finder/blob/main/src/main/java/searcher/checker/CheckerUsingHold.java); [ConcurrentVisitedTree.java](https://github.com/knewjade/solution-finder/blob/main/src/main/java/common/tree/ConcurrentVisitedTree.java)
- `cover`: given one or more fixed builds (fumens with one locked piece per page), enumerates all piece orders for which the build can be completed exactly as specified, and reports the fraction of the pattern covered by the set of builds. — [sfinder cover docs](https://solution-finder.readthedocs.io/)
- `setup`: enumerates all ways to fill specified cells from a field, with optional "margin" cells that may or may not be filled (`--fill i --margin o`). — [sfinder setup docs](https://solution-finder.readthedocs.io/)
- `path`: enumerates all PC solutions for a pattern in two forms, "unique" (distinct piece placements) and "minimal" (a reduced set covering the same sequences; the docs warn it is not strictly the minimum cover). — [sfinder path docs](https://solution-finder.readthedocs.io/)
- knewjade's enumeration of all 4-line, 10-piece perfect clears from an empty field: 23,737,025 solutions under SRS; 8,760,290 of them plausible within 7-bag constraints; there are 764 distinct piece placements inside a 4x10 box. The method is two-stage: first enumerate all tilings (packings) ignoring buildability, using a decomposition of the field into 4x3 regions (width 3 because an I piece always fits within two adjacent regions; 2^12 = 4096 region states; dynamic programming from full to empty); then check each tiling for buildability under SRS and line clears. — [knewjade gist](https://gist.github.com/knewjade/0a44ae8178526746477e5830bd38107c)
- The same write-up lists why naive ordered backtracking is poor: order matters (7^10 sequences), different orders give identical boards, and different piece sets can give identical boards. — [knewjade gist](https://gist.github.com/knewjade/0a44ae8178526746477e5830bd38107c)

**Tablebase precedent (NES ruleset, no hold, 1 preview, non-bag RNG)**
- BetaTetris tablebase stores, for "any given board, line count, and current piece", the expectimax value, over a fixed board set. The 2023 agent used "approximately 3.5 billion boards" collected from "millions of games played by previous BetaTetris versions" with "No filtering". — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Boards outside the set are treated as an immediate top-out, which makes the tablebase agent conservative; it is "perfect" only in the restricted game the README calls "Tetris Limited". — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Pipeline: `preprocess`, `build-edges` (compute valid moves between boards), `evaluate` (values computed "from the last to the first piece", i.e. backward over piece count), `move` / `move-merge`, `threshold`. Board set constraints: no duplicates, even number of filled cells. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Cost figures: 24 MB RAM per million boards; 250-450 MB disk per million boards for strategy generation and 6 GB per million for full value + standard deviation output; about 7 minutes per million boards on a fast SSD; the hybrid agent's files are about 1.5 TB. It assumes a "Markov-style RNG (which means the distribution of the next piece only depends on the current piece)". — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Reported play (30 Hz, 300 ms reaction): tablebase alone averages 369.4 lines / 2,170,127 points; neural net 392.1 / 2,342,345; hybrid 399.9 / 2,426,105. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- StackRabbit (NES) ships a precomputed value table over 9-column surfaces (see section 4) and describes itself as "Based primarily on search & heuristic, with high quality board evaluation through value iteration". — [GregoryCannon/StackRabbit](https://github.com/GregoryCannon/StackRabbit)

**General game-solving literature**
- Safety games: the winning region for the controller is the greatest fixpoint of the controllable-predecessor operator (the largest set from which the controller can stay safe forever); dually, the controller wins iff the initial state is outside the least fixpoint `mu X. (U ∪ UPre(X))`, the attractor of the unsafe set U. Classical explicit-state algorithms iterate set computations to a fixpoint and yield the exact winning region. — as summarised in search results for [Compositional Algorithms for Succinct Safety Games (arXiv:1602.01174)](https://arxiv.org/pdf/1602.01174) and [L. Doyen, lecture slides](https://lsv.ens-paris-saclay.fr/~doyen/talks/movep.pdf). Caveat: I read search-result summaries, not the papers; attribution of each sentence to a specific one of these documents is unverified.
- Proof-number search (Allis) maps a game to an AND/OR tree; proved nodes have proof number 0 and disproof number infinity, unknown leaves 1 and 1; at OR nodes the proof number is the minimum over children and the disproof number the sum, reversed at AND nodes; selection follows the child with the lowest proof number at OR nodes and lowest disproof number at AND nodes. — [Wikipedia: Proof-number search](https://en.wikipedia.org/wiki/Proof-number_search)
- df-pn is the depth-first, memory-light variant and "has a notorious problem of infinite loops when applied to domains with repetitions"; computing true proof/disproof numbers on arbitrary DAGs is NP-hard. — search-result summaries of [Kishimoto, Winands, Müller, Saito, "Game-Tree Search Using Proof Numbers: The First Twenty Years"](https://webdocs.cs.ualberta.ca/%7emmueller/ps/ICGA2012PNS.pdf) and related arXiv papers (e.g. [arXiv:2103.16692](https://arxiv.org/pdf/2103.16692)); not read in full.
- Complexity context: Tetris clearing and survival are NP-hard even with one piece type (any tetromino except O) under SRS, and as a corollary Tetris clearing is NP-hard when the sequence must be generable by a 7k-bag randomizer. This is for offline, fully known sequences on arbitrary boards. — [Brunner, Demaine, Hendrickson, Li, "Tetris is Hard with Just One Piece Type", arXiv:2603.09958](https://arxiv.org/abs/2603.09958)

### Inferences
All **own derivation / design reasoning**.

- **Formal model.** Tetris-only-forever is a two-player turn-based safety game on a finite graph:
  - Player (OR) state: (board, hold, visible queue, bag-remaining set). Moves: place the current piece or the hold piece at a legal reachable location.
  - Environment (AND) state: after a placement, the randomizer reveals one new preview piece from the bag-remaining set.
  - Unsafe: any line clear of 1-3 lines, any hole/overhang (if the clean-stack restriction is imposed), any height above a bound H (chosen well below 20 so spawn and movement are never obstructed).
  - Winning region W = greatest fixpoint of X -> Safe ∩ { s : exists move m, for all reveals p, succ(s, m, p) in X }.
  - The claim "100% Tetris rate forever" is proved iff the start state (empty board, empty hold, each possible first window) is in W. The strategy is: always move to a successor inside W. The certificate is the set W itself.
- **Algorithm.** Standard backward elimination, the safety-game analogue of retrograde analysis: mark all unsafe states lost; keep, for each player state, a count of moves not yet refuted; a move is refuted when any of its environment successors is lost; a player state is lost when its count reaches 0; propagate through a predecessor index (or re-sweep until no change). Cost is linear in the number of edges per sweep. Unlike chess endgame tablebases there are no terminal "wins" to seed from: everything not eliminated at the fixpoint is winning.
- **Forward alternative.** Instead of the whole space, grow a closed set forward from the empty board: depth-first search for an AND-OR solution graph where every environment branch leads back to an already-accepted state (cycle = success in a safety game). This is the same idea as BetaTetris's "closed board set", but with membership certified rather than sampled. Proof-number search could order the expansion, but its known weakness with repetitions (cycles) matters here because the whole point is to find cycles; a plain DFS with a "provisionally safe" set and backtracking on refutation (as in solving safety games on-the-fly) is the simpler fit.
- **How sfinder's ideas transfer.**
  - Its per-sequence "exists a solution" check with hold-equivalence memoisation is the finite-horizon core of the AND-OR check: "for all bag orders (AND), exists a placement sequence (OR)".
  - `cover` answers "which draw orders does this fixed build handle"; a set of builds whose covers union to 100% of `*!` (5040 orders, or the 25.4M two-bag orders) is exactly a one-step strategy certificate. The Tetris-only analogue is: for a given surface S and queue state, a small set of "fills" (ways to add 9 stack pieces to complete 4 rows) whose combined cover is 100% and whose end surfaces are again in the certified set.
  - Its two-stage packing-then-buildability split transfers directly: enumerate tilings of the next 4x9 block (or of the region between two surfaces) by region DP, then check ordering constraints (a piece must be supported and droppable). For clean hard-drop-only stacking, buildability is a partial order ("piece A must precede piece B if B rests on A"), so "does hold + this draw order admit a linear extension" is cheap to test.
  - Important difference: sfinder decides per full sequence with the whole sequence known (offline). The bot only sees previews, so sequences that share a visible prefix must share the same first move. sfinder percentages therefore upper-bound what an online player can achieve; the safety-game formulation handles this correctly.
- **BetaTetris lesson.** Treating "outside the table" as loss gives a sound (never over-optimistic) evaluation. In a pure safety setting this means: any closed set found is a valid proof even if the true winning region is larger.

### Gaps
- I found no prior work that solves, or attempts to solve, guideline Tetris "Tetris-only forever" as a safety game or tablebase. One web search for a 100%-Tetris-rate bot returned only general bots (e.g. a hobby bot "trying to use only Tetris"), nothing with a guarantee.
- I did not read sfinder's `path`/`setup` implementation (the `searcher/pack` package), so the description of the packing algorithm comes from the 2017 gist, which may predate later changes.
- The safety-game and proof-number citations are from search summaries and Wikipedia; the primary papers (Allis 1994; Thomas / Grädel-Thomas-Wilke on infinite games) were not fetched.
- betatetris-tablebase's README does not say how many of its 3.5 billion boards are right-well clean stacks, nor does it give edge counts.

---

## 4. State-space size estimates (hole-free 9-0 surfaces)

### Takeaway
A hole-free 9-column stack is 9 heights, so the surface space is tiny by game-solving standards: StackRabbit already ships a lookup table over all 7^8 = 5,764,801 surfaces with adjacent height differences clamped to +-3, and my counts put bounded-height clean surfaces between about 10^6 and 10^8. Multiplying by the queue/hold information state (10^4 with 1 preview, 10^6 with 5 previews) gives roughly 10^10 to 10^14 game states, which is feasible to enumerate as a bitset for small preview counts and borderline for 5 previews without further reduction.

### Cited Findings
- StackRabbit (NES ruleset) encodes a surface as the 8 adjacent height differences of the 9 non-well columns. The compiled table is `surfaceRanksChunked[5764801]` (5,764,801 = 7^8), indexed by a base-7 number built from differences clamped to [-3, +3]; differences beyond +-3 are clamped and penalised separately via an `excessGap` term times `extremeGapCoef`. The last difference (column 8 to 9) is special-cased when the well is column 9 (values below -2 are clamped to -2). Each entry is one byte, packed 8 per `unsigned long long`, rescaled as `byte / 255 * 33.8`. (Source code read.) — [StackRabbit src/backend/eval.cpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/eval.cpp); [src/data/ranks_base_7.hpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/data/ranks_base_7.hpp)
- An alternative raw table is declared as `short surfaceRanksRaw[43046721]` (43,046,721 = 9^8, i.e. differences in [-4, +4]). (Source code read.) — [StackRabbit src/data/ranks_output.hpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/data/ranks_output.hpp)
- The StackRabbit repo description attributes board evaluation quality to "value iteration". — [GregoryCannon/StackRabbit](https://github.com/GregoryCannon/StackRabbit)
- General Tetris state space (any board, one current piece) is estimated at 7 x 2^200. — [Algorta & Şimşek, "The Game of Tetris in Machine Learning"](https://ar5iv.labs.arxiv.org/html/1905.01652)
- BetaTetris enumerates 3.5 billion boards at 25 bytes each and processes them at about 7 minutes per million boards with 24 MB RAM per million. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- knewjade's 4x3-region DP has 4096 states per region; all 10-piece 4-line PCs total 23,737,025. — [knewjade gist](https://gist.github.com/knewjade/0a44ae8178526746477e5830bd38107c)

### Inferences
All **own derivations** (exact counts from a transfer-matrix script).

- **Difference-only encoding (unbounded height), 9 columns:** (2D+1)^8 surfaces for max adjacent difference D: D=1: 6,561; D=2: 390,625; D=3: 5,764,801; D=4: 43,046,721. The D=3 and D=4 values match StackRabbit's two table sizes.
- **Relative surfaces (lowest column normalised to 0), max relative height R, max adjacent difference D:**

  | R | D<=1 | D<=2 | D<=3 | D<=4 | D unbounded |
  |---|---|---|---|---|---|
  | 2 | 2,851 | 19,171 | 19,171 | 19,171 | 19,171 |
  | 3 | 4,999 | 82,327 | 242,461 | 242,461 | 242,461 |
  | 4 | 6,049 | 176,473 | 813,445 | 1,690,981 | 1,690,981 |
  | 6 | 6,539 | 314,351 | 2,696,251 | 9,264,115 | 30,275,911 |
  | 8 | 6,561 | 370,861 | 4,239,511 | 20,604,255 | 253,202,761 |
  | 12 | 6,561 | 390,235 | 5,534,191 | 36,069,935 | 5,444,719,021 |

  (Unbounded-D column is (R+1)^9 - R^9.)
- **Why "subtract full rows" is not a free canonicalisation here.** In 9-0 play, rows that are full across the 9 stack columns stay on the board until an I piece arrives, so the number of pending full rows m = min height is part of the state (it determines whether an I placed in the well makes a Tetris, and it counts toward the height limit). Two equivalent encodings: (relative surface, m), or absolute heights.
- **Absolute heights 0..H with the cell-count invariant.** Every piece adds 4 cells to the stack and every Tetris removes 36, so the stack cell count is always a multiple of 4 (assuming I pieces enter the well only as Tetrises). Counts of height vectors in [0,H]^9 with sum divisible by 4:

  | H | D<=2 | D<=3 | D<=4 | D unbounded |
  |---|---|---|---|---|
  | 6 | 212,289 | 1,366,584 | 3,982,022 | 10,088,402 |
  | 8 | 392,541 | 3,312,473 | 12,843,851 | 96,855,123 |
  | 10 | 584,754 | 5,783,439 | 26,686,813 | 589,486,923 |
  | 12 | 779,658 | 8,510,038 | 44,038,420 | 2,651,124,844 |
  | 16 | 1,170,255 | 14,212,147 | 84,065,711 | 29,646,969,125 |

  The invariant cuts the space by almost exactly 4x (e.g. H=12, D<=3: 34,039,495 total vs 8,510,038 with sum divisible by 4).
- **Mirror symmetry.** With the well fixed on one side, reflecting the 9 stack columns is not a symmetry of the position by itself (the well moves). Reflecting the whole board together with swapping J<->L and S<->Z in the queue, hold and bag is a symmetry, and halves the combined (surface x queue) space, but only if the well side is also allowed to mirror. For a fixed-right-well bot there is no mirror reduction.
- **Combined game-state estimates** (surface count x queue-info x hold from section 2; upper bounds since many hold/queue combinations are unreachable):
  - H<=12, D<=3 (8.5 x 10^6 surfaces) x 1 preview (11,144) ≈ 9.5 x 10^10 states ≈ 12 GB as a 1-bit-per-state table.
  - Same surfaces x 2 previews (31,584) ≈ 2.7 x 10^11 ≈ 34 GB of bits.
  - Same surfaces x 5 previews (1,280,160) ≈ 1.1 x 10^13 ≈ 1.4 TB of bits: not in-memory on a workstation, but in the range BetaTetris handled on disk (its files were about 1.5 TB).
  - H<=8, D<=2 (392,541 surfaces) x 5 previews ≈ 5 x 10^11 ≈ 63 GB of bits.
- **Reduction levers (design reasoning):**
  1. Prove with fewer previews than the bot really has (monotonicity, section 2).
  2. Forward-reachable closure instead of the full product space: only states reachable under the candidate strategy need storing. BetaTetris's 3.5 x 10^9 explicit boards shows this scale is practical.
  3. Tighten D and H: human-style clean stacking keeps adjacent differences small; if a closed set exists inside D<=2, the table is 20x smaller than D<=3.
  4. Coarser decision epochs: evaluate only at bag boundaries or at "just took a Tetris" moments and treat the within-epoch placement problem as an sfinder-style exists-check over the 5040 orders.
  5. Per-state successor generation is cheap: at most 2 pieces to choose from (current or hold) x at most about 34 clean placements (own estimate: up to 4 rotations x 9 columns minus fit failures), then at most 7 reveals.
- If overhangs/holes must be admitted (tucks, spins), the 9-heights encoding breaks and the space reverts to bitboards; the tablebase approach then needs a sampled closed set as in BetaTetris rather than full enumeration.

### Gaps
- No source gives a count of 9-column surfaces for guideline Tetris; all counts above are mine and depend on the chosen bounds H and D. Whether a non-empty winning region exists inside any of these bounds is unknown until the fixpoint is actually computed.
- I did not find documentation of how StackRabbit's rank table was generated (which pieces, what transition model, how many iterations); "value iteration" is stated without detail in the repo description, and the generating code is not in the files I read.

---

## 5. Stacking theory for clean 9-0 stacking (bag orders, parity, dependencies, cell arithmetic)

### Takeaway
The cell arithmetic forces a fixed long-run ratio: 10 bags (70 pieces, 280 cells) per 7 Tetrises, so exactly 3 of every 10 I pieces must be placed in the stack rather than the well, and "flat" boards can only recur after multiples of 9 stack pieces. Checkerboard parity is changed only by T pieces (by +-2) and is unchanged by a Tetris, so T placements must alternate colour over time. Published "playing forever" constructions exist for 7-bag + hold + 3 previews, but they are perfect-clear loops, not Tetris-only loops, and I found no published proof or disproof for Tetris-only play.

### Cited Findings
- Hard Drop "Playing forever": conditions are Random Generator (7-bag), Hold, and at least 3 piece previews. Method: "S, T, and Z will be placed to the left, L, J, and O will be placed to the right, and I pieces will fill the middle", i.e. left 4 columns STZ, right 4 columns LJO, middle 2 columns I. — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever)
- Loop lengths on that page: STZ loop 4 bags (two variants, needing T before S or T before Z; hold often needed to fix order); LJO loop 1 bag (several constructions depending on order; "at least 5 previews" to choose a construction, or 3 previews plus hold with advanced techniques); I loop 2 bags, alternating I in columns 5 and 6 "to reap tetrises"; plus LO + IJ balancing loops because after 4 bags the STZ and LJO sides have 12 rows each but the I column pair only 8. — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever)
- The full cycle: the standard method for 12 bags, the balancing method for 4 bags and the reverse balancing method for 4 bags, "then you will clear the entire screen allowing you to start over again and play indefinitely" (12 + 4 + 4 = 20 bags = 140 pieces; the wiki has a related "140-block loop" page). — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever); [Hard Drop wiki: 140-block loop](https://harddrop.com/wiki/140-block_loop)
- The page's correctness argument is a worst-case analysis of bag orders (patterns like `H?XX?X?`, where H must be held), with special handling for the first bag; it is not a formal proof. A talk-page comment notes the hold moves are not fully spelled out. — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever); [Talk:Playing forever](https://harddrop.com/wiki/Talk:Playing_forever)
- Checkerboard parity: "I, O, L, J, S and Z pieces will always take 2 black squares and 2 white squares"; a T takes 3 of one colour and 1 of the other, changing the difference by 2. — [Hard Drop wiki: Parity](https://harddrop.com/wiki/Parity)
- "Placing the center of 3 successive T pieces on the same color will unbalance your stack"; "An unbalanced playfield leaves only a few options to place J, L and O pieces without creating holes." — [Hard Drop wiki: Parity](https://harddrop.com/wiki/Parity)
- The colour difference is invariant except when a T is played, a line is cleared, or garbage arrives; clearing a Tetris "will not affect the difference between black and white squares"; cells that drop an odd number of rows change colour. — [Hard Drop wiki: Parity](https://harddrop.com/wiki/Parity)
- Community view: the only ways to change parity are a T piece or clearing an odd number of lines, and strong players mostly judge stacks by intuition rather than computing parity. — [winternebs TETRIS-FAQ](https://winternebs.github.io/TETRIS-FAQ/general)
- 9-0 definition: stacking with a side well, 9 columns of stack and 0 on the other side. — [Hard Drop wiki glossary](https://harddrop.com/wiki/Cell)
- Under a memoryless uniform randomizer every game ends with probability 1, because an alternating S/Z sequence eventually occurs and forces a loss (Burgiel 1997; such a game ends before about 70,000 pieces of the alternating sequence). — [Hard Drop wiki: Deadly piece sequence](https://harddrop.com/wiki/Deadly_piece_sequence); [Chalkdust: Cheating at Tetris](https://chalkdustmagazine.com/features/cheating-at-tetris/); [Algorta & Şimşek](https://ar5iv.labs.arxiv.org/html/1905.01652)
- Under 7-bag, S/Z runs are limited to 4 and the I drought to 12 pieces. — [tetris.wiki Random Generator](https://tetris.wiki/Random_Generator)

### Inferences
All **own derivations**.

- **Cell arithmetic (checked).**
  - One bag = 7 pieces x 4 cells = 28 cells: 4 from the I piece, 24 from the other six.
  - One Tetris removes 4 rows x 10 = 40 cells: 36 from the 9 stack columns and 4 that are the I piece in the well.
  - Steady state requires 28 N = 40 T, i.e. 7 N = 10 T. Smallest solution: N = 10 bags, T = 7 Tetrises (280 cells).
  - 10 bags contain 10 I pieces; only 7 can be used as Tetris pieces. So **3 of every 10 I pieces (30%) must be placed in the 9-column stack**. Check on stack cells: 60 non-I pieces x 4 = 240, plus 3 I pieces x 4 = 12, total 252 = 7 x 36.
  - If every I went to the well, the stack would lose 36 cells per bag but only gain 24; that is impossible in the long run (the stack would empty and I pieces would arrive with fewer than 4 full rows). So "I always goes in the well" is not a valid policy; the bot must regularly place I pieces flat or upright in the stack.
  - Throughput: 7 Tetrises per 70 pieces = one Tetris per 10 pieces on average = 0.4 lines per piece, which is the maximum possible for any play that keeps the board bounded (4 cells per piece / 10 cells per line).
  - Stack pieces per 10 bags: 63 = 7 x 9, i.e. each 4-row, 9-wide block (36 cells) consumes exactly 9 stack pieces.
- **Flat states and cycle lengths.**
  - A perfectly flat 9-column stack of height h has 9h cells, which must be a multiple of 4, so h is a multiple of 4. Flat states therefore occur only after a multiple of 9 stack pieces.
  - One bag supplies 6 non-I pieces (24 cells) or 7 pieces (28 cells) to the stack; neither is a multiple of 36. So there is **no one-bag flat-to-flat loop** in 9-0 stacking, unlike the one-bag LJO loop on 4 columns in the Hard Drop construction.
  - General condition for a flat board of height 4m at a bag boundary after N bags and T Tetrises: 28 N = 40 T + 36 m, i.e. 7 N = 10 T + 9 m. Small solutions: (N, T, m) = (4, 1, 2), (7, 4, 1), (10, 7, 0). An empty board at a bag boundary first recurs at N = 10.
  - A closed winning set does not need to revisit flat or empty boards at all; these periods only matter for designing human-style loops.
- **The Hard Drop column partition does not transfer to Tetris-only 9-0.** Its I loop needs two I pieces per Tetris (2-wide middle), so 10 I pieces yield at most 5 Tetrises = 200 cells per 10 bags against 280 cells supplied; the remaining 80 cells must leave via other clears (or other pieces must enter the middle columns). So that construction necessarily includes non-Tetris clears or mixed fills. Likewise a fixed 4 + 4 + 1 partition (STZ / LJO / one I column) fails: per 10 bags the two 4-wide sections each gain 120 cells = 30 rows, but only 28 rows are cleared. Pieces must mix across column groups.
- **Checkerboard parity on the 9 stack columns.**
  - Colour cell (column i, row r) by (i + r) mod 2. A column of odd height has one surplus cell of its bottom cell's colour; even height is balanced. So for a hole-free stack the imbalance is D = (number of odd-height columns among columns 1, 3, 5, 7, 9) - (number of odd-height columns among 2, 4, 6, 8), and D lies in [-4, +5].
  - A Tetris removes four full 9-cell rows (5+4+5+4 vs 4+5+4+5 = 18 vs 18) and shifts everything above by 4 rows, which preserves colours. So D is unchanged by a Tetris (consistent with the wiki statement).
  - Only T pieces change D, by exactly +-2 (all other pieces, including I in either orientation, cover 2 + 2).
  - Consequences: (a) the bot can never place more than 4 T pieces in a row with the same colour sign (from -4 to +4 is four steps; a fifth would exceed +5); (b) between two flat boards (D = 0) the T pieces must split evenly between the two signs, so the number of T pieces between flat boards is even; (c) since each bag has exactly one T, flat boards can only recur an even number of bags' worth of T placements apart (hold can shift one T across a boundary).
  - D is a cheap evaluation feature and a cheap pruning rule: |D| close to its extreme means the surface has many odd columns of one column parity, i.e. a comb-like surface that only accepts L/J/I upright or T.
- **Piece dependencies in clean stacking (surface shapes each piece needs, hard drop, no holes).**
  - O: two adjacent columns of equal height.
  - I: flat run of 4 (horizontal), or any single column (vertical; always fits, but raises one column by 4, typically creating bumpiness; D<=3 bounds forbid it except into a depth >=1 dip).
  - S / Z: a step of exactly 1 in the right direction with a flat pair (horizontal), or a step of exactly 1 the other way (vertical).
  - L / J: flat run of 3 (horizontal flat side down), a flat pair (vertical, long side down), a step of exactly 2 (vertical, hook over the step), or a 1-step pattern for the horizontal hook-down orientation.
  - T: flat run of 3, a 1-step either way (vertical), or a 1-deep single-column notch (pointing down).
  - An "I-dependency" is a single-column dip of depth >= 3 (only a vertical I fills it cleanly); the well itself is the one intended I-dependency. Two simultaneous I-dependencies outside the well are dangerous given only one I per bag and a drought of up to 12 pieces.
  - A surface with no flat pair cannot take an O; a perfectly flat surface cannot take S or Z cleanly. So the bot wants surfaces that keep at least one flat pair and at least one +1 and one -1 step available, which is the usual human "keep the stack flat but not too flat" advice.
- **How hold + previews resolve bad orders.** Hold lets the bot defer one piece indefinitely and reorder within the visible window (2^(n-1) orders, section 2). The worst structural cases are S and Z arriving back to back (up to 4 snakes in a row across a bag boundary, per the cited limit) on a surface lacking the right steps, and O with no flat pair. Holding an I early is valuable (it guarantees the next Tetris and removes drought risk) but occupies the hold slot so nothing else can be deferred; the 30% of I pieces that go into the stack give some slack here.
- **Height budget.** With at most 12 pieces between consecutive I pieces (cited) and each piece adding 4 cells to a 9-wide stack, the stack rises at most 48 / 9 ≈ 5.3 rows between I arrivals. Starting a drought with fewer than 4 pending rows therefore never forces more than about 9-10 rows of height, far below 20. Top-out is not the binding constraint in 9-0 Tetris-only play; surface compatibility is.

### Gaps
- "Which 7-piece bag orders can always be placed flat on 9 columns": I found no source that answers this, and by the arithmetic above a single bag cannot end flat on 9 columns anyway. The right question (which surfaces admit a clean continuation for all bag orders) has no published answer that I found; it is exactly what the fixpoint computation would produce.
- I could not retrieve the four.lol stacking pages; 9-0 / 6-3 human theory here comes from the Hard Drop wiki, a community FAQ and search summaries. The Hard Drop Parity page was only partly read (first 100k characters of a long page); its sections on column parity and perfect clears were not extracted.
- The last third of the Hard Drop "Playing forever" page (open questions; loops without perfect clear; 20G and no-preview variants) was not read. It may contain statements relevant to non-PC loops.
- Whether the Hard Drop loop's clears are all Tetrises is not stated in the parts I read; my arithmetic says they cannot all be.
- The piece-fit rules above are my own summary from piece geometry, not a cited table.

---

## 6. Heuristic approaches to maximise Tetris rate when a proof is infeasible

### Takeaway
Existing engines already contain every ingredient: Cold Clear's evaluation has explicit terms for holes/cavities, overhangs, covered cells, bumpiness, row transitions, well depth and per-clear-type rewards (Tetris positive, 1-3 line clears negative), and StackRabbit has a "play perfect" weight set whose only non-zero term is a burn penalty of -1000 plus a precomputed surface-quality table. A Tetris-only bot is the limiting case: burns are illegal moves rather than penalised ones, and the evaluation only has to rank clean surfaces.

### Cited Findings
- Cold Clear 1 `Standard` evaluation fields and defaults: `back_to_back` 52, `bumpiness` -24, `bumpiness_sq` -7, `row_transitions` -5, `height` -39, `top_half` -150, `top_quarter` -511, `jeopardy` -11, `cavity_cells` -173, `cavity_cells_sq` -3, `overhang_cells` -34, `overhang_cells_sq` -1, `covered_cells` -17, `covered_cells_sq` -1, `tslot` [8, 148, 192, 407], `well_depth` 57, `max_well_depth` 17, `well_column: [i32; 10]`, plus rewards `clear1`..`clear4`, T-spin clears, `perfect_clear`, `combo_garbage`, `move_time`, `wasted_t`, and a `use_bag` flag. (Source code read.) — [cold-clear bot/src/evaluation/standard.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/evaluation/standard.rs)
- Cold Clear 2 default weights: `holes` -1.5, `cell_coveredness` -0.2 (capped by `max_cell_covered_height` 6), `row_transitions` -0.2, `height` -0.4, `height_upper_half` -1.5, `height_upper_quarter` -5.0, `tetris_well_depth` +0.3, `softdrop` -0.2, `normal_clears` [0, -2.0, -1.5, -1.0, +3.5] for 0-4 lines, `has_back_to_back` +0.5, `back_to_back_clear` +1.0, `wasted_t` -1.5, `perfect_clear` 15.0. (Source code read.) — [cold-clear-2 src/default.json](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/default.json)
- Cold Clear 2 separates a per-move `Reward` (clears, soft drops, wasted T) from a positional `Eval`, and combines them additively along a path (`Evaluation: Add<Reward>`). (Source code read.) — [cold-clear-2 src/dag.rs](https://github.com/MinusKelvin/cold-clear-2/blob/main/src/dag.rs)
- Cold Clear 1's repository includes an `optimizer` crate with `mutate.rs` and `battle.rs` modules (weights tuned by mutation and self-play battles, judging by the module names; I did not read the code). — [cold-clear repo](https://github.com/MinusKelvin/cold-clear)
- StackRabbit (NES) weight sets: `MAIN_WEIGHTS` has `burnCoef` -9, `holeCoef` -50, `coveredWellCoef` -10, `tetrisCoef` +50, `tetrisReadyCoef` +6, `surfaceCoef` 1, `avgHeightCoef` -6, `deathCoef` -2000, `extremeGapCoef` -3, `inaccessibleRightCoef` -200. `PLAY_PERFECT_WEIGHTS` sets `burnCoef` to -1000 and every other listed coefficient to 0. (Source code read.) — [StackRabbit src/backend/params.hpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/params.hpp)
- StackRabbit's eval also counts "guaranteed burns" (covered well cells and rows with holes) and a covered-well factor that scales with the cube of the well's height ratio. (Source code read.) — [StackRabbit src/backend/eval.cpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/eval.cpp)
- StackRabbit search budget: live play 400 playouts of length 6 within about 160 ms; analysis 3000 playouts at depth 10 for each of 8 promising moves; exhaustive over all sequences at depth 3 or less. The static eval's "main purpose is to guide the agent during playouts". — [StackRabbit README](https://github.com/GregoryCannon/StackRabbit)
- Classical feature sets (single-line-scoring Tetris, no hold, usually no preview): Dellacherie uses holes, landing height, row transitions, column transitions, cumulative wells, eroded cells; BCTS (Thiery & Scherrer) adds hole depth and rows with holes; DT adds pattern diversity (number of distinct adjacent height-difference patterns with magnitude below 3). — [Algorta & Şimşek](https://ar5iv.labs.arxiv.org/html/1905.01652)
- Reported average lines cleared on 20x10: Dellacherie hand-tuned 660,000; Szita & Lörincz cross-entropy about 350,000; Boumaza CMA-ES 35,000,000; Thiery & Scherrer BCTS with cross-entropy 35,000,000; Gabillon et al. CBMPI 51,000,000; Böhm et al. genetic algorithm 480,000,000 with a two-piece (next piece known) controller, not comparable to the others. — [Algorta & Şimşek](https://ar5iv.labs.arxiv.org/html/1905.01652)
- The survey's open challenges: features are hand-designed; deep RL from raw inputs had cleared at most a couple hundred lines; multi-line scoring "likely makes linear evaluation insufficient" and hierarchical actions such as setting up a well for a four-line clear could help. — [Algorta & Şimşek](https://ar5iv.labs.arxiv.org/html/1905.01652)
- BetaTetris (NES) combines a neural net with the tablebase; the hybrid's 1st-percentile score (1,788,340) is far above either component alone (615,600 tablebase, 484,120 NN), i.e. the exact table mainly removes rare disasters. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)

### Inferences
Design reasoning, **own**.

- **Hard constraints instead of penalties.** Generate only moves that (a) clear 0 or 4 lines and (b) keep the stack hole-free and overhang-free. Then "burn" and "hole" features vanish from the evaluation and the search tree shrinks (about 2 pieces x at most ~34 clean placements per ply). Relax (b) only as a fallback mode with a large penalty.
- **Evaluation features for clean 9-0 surfaces** (all computable from 9 heights): sum of |adjacent differences| and its square (Cold Clear's bumpiness terms); number of differences beyond +-2 (StackRabbit's excess-gap idea); count of depth >= 3 single-column dips (I-dependencies); max height and pending full rows; "accommodation" count = how many of the 7 pieces have at least one clean placement, and how many have two or more (a direct proxy for one-ply safety; the survey's "pattern diversity" feature is a close published relative); checkerboard imbalance D (section 5); whether hold contains I; position in bag and whether this bag's I has been seen.
- **Best single feature if a partial table exists:** distance-to-failure from a truncated fixpoint. Run the backward elimination of section 3 on a reduced model (for example 1 preview, D<=3). Each surviving or eliminated state gets the iteration at which it was eliminated ("loses in at most k reveals against the worst bag order") or "never". This is the Tetris-only analogue of StackRabbit's rank table and BetaTetris's tablebase value, and is far more informative than hand weights.
- **Search shape.** Because the chance branching is small and exactly known, exhaustive AND-OR search over the visible queue plus the rest of the current bag is affordable: with 5 previews the visible 6 pieces are deterministic (2^5 = 32 hold orders x placements, heavily transposed on the 9-height state), and the next bag adds at most 5040 orders. A sensible design is: exact search over the visible queue, then worst-case (min) or CVaR-style backup over the unseen bag remainder using the evaluation, rather than Cold Clear's mean. Beam search is acceptable for the deterministic visible part only if the beam is wide enough never to drop the eventually-chosen line; on a state space this small, a transposition table over (heights, hold, queue index) likely makes a beam unnecessary.
- **Learned value functions.** The published successes for single-line Tetris are black-box optimisation of linear weights (cross-entropy, CMA-ES) and classification-based policy iteration (CBMPI); the survey says raw-input deep RL lagged. For this problem the input is 9 small integers plus queue features, so a small MLP or NNUE-style incrementally-updated net trained to predict "eliminated at iteration k" labels from the reduced-model fixpoint, or survival time in adversarial playouts, is plausible; this is my suggestion and I found no source that has done it for guideline Tetris-only play.
- **Testing protocol.**
  1. Monte Carlo: millions of random bags with a legal-move-only harness; the pass criterion is zero non-Tetris clears and zero dead ends (states with no legal clean move). Zero failures in n independent pieces bounds the per-piece failure rate below about 3/n at 95% confidence (rule of three), so 10^9 pieces gives < 3 x 10^-9 per piece; it can never give 0.
  2. Adversarial sequence search: treat the randomizer as an opponent restricted to bag-legal choices and search (DFS / beam / the same AND-OR machinery with roles swapped) for a bag-order sequence that drives the bot into a dead end. Because the bot is deterministic, this is a single-agent reachability search over (bot state, bag state), and it can be made exhaustive: enumerating the bot's reachable state graph under all bag orders either finds a counterexample or terminates with a closed reachable set, which is the proof (section 7).
  3. Regression suite: keep every counterexample sequence found as a permanent test.

### Gaps
- No source reports a measured Tetris rate for Cold Clear, Cold Clear 2 or any guideline bot under a no-burn constraint; I found no benchmark of "Tetris-only" play at all.
- I did not read Cold Clear's optimizer code, so the tuning method (population size, fitness) is unconfirmed.
- AlphaZero-style or NNUE approaches for guideline Tetris: nothing found in this pass beyond BetaTetris's NES neural net; no details on its architecture were extracted.
- HATETRIS-style adversarial search work (appeared in search results) was not examined.

---

## 7. Practical verification of a "100% Tetris rate forever" claim

### Takeaway
Statistical testing can only bound the failure rate; the only way to establish "forever" is a closure certificate: a finite set of states containing the start state such that from every state in the set, for every piece the 7-bag can reveal, the bot's move leads back into the set without a non-Tetris clear. Because the bot is deterministic and the state space is finite, this certificate can be produced by exhaustive enumeration of the bot's reachable states and checked by an independent, much simpler program.

### Cited Findings
- Checkers: about 5 x 10^20 positions; the 2007 proof evaluated about 10^14 of them and established a draw with perfect play. It is a weak solution (covers play from the start position) and combined backward-computed endgame databases with forward best-first search. — [Schaeffer et al., "Checkers Is Solved", Science 2007](https://www.cse.sc.edu/~mgv/csce580sp17/gradPres/schaeffer_CheckersIsSolved_Science2007.pdf); [IEEE Spectrum: Checkers Solved](https://spectrum.ieee.org/checkers-solved)
- Proof-number search and its variants are described as the dominant technique family for game solving over the two decades to 2012. — [Kishimoto et al., ICGA 2012 survey](https://webdocs.cs.ualberta.ca/%7emmueller/ps/ICGA2012PNS.pdf) (search summary)
- For safety games, explicit-state fixpoint algorithms compute the exact winning region, "which answers the realizability question". — search summary of [arXiv:1602.01174](https://arxiv.org/pdf/1602.01174) and related papers (not read in full)
- BetaTetris's correctness argument for its restricted game: values are computed backward per piece and, by linearity of expectation, per-move optimality gives overall optimality; the author also documents a bug found later (scoring used the pre-clear level), a reminder that the generator itself needs checking. — [adrien1018/betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- sfinder provides independent tooling relevant to checking: `verify kicks` ("Check confirmation of the kick property file") and exhaustive pattern expansion via `util seq`. — [knewjade/solution-finder README](https://github.com/knewjade/solution-finder)
- "Playing forever" on the Hard Drop wiki is an example of a human-readable strategy-closure argument for 7-bag + hold + 3 previews (a finite loop plus case analysis of bag orders), presented without a formal or machine-checked proof. — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever)
- Offline Tetris survival/clearing is NP-hard even under 7k-bag-generable sequences, so there is no shortcut from general theory; any guarantee must come from the structure of a specific strategy on the standard board. — [arXiv:2603.09958](https://arxiv.org/abs/2603.09958)

### Inferences
Design reasoning, **own**.

- **Two kinds of proof.**
  1. Existence proof (solve the game): compute the greatest-fixpoint winning region W of the safety game (section 3). If the start states are in W, some strategy achieves Tetris-only forever. This also yields a strategy (stay in W).
  2. Verification of a given bot: enumerate the set R of states reachable from the start when the bot plays its fixed policy and the randomizer plays every bag-legal piece. If R is finite, exhausted, and contains no state where the bot burns, creates a forbidden shape, exceeds the height limit, or has no move, the specific bot is proved correct. This needs no fixpoint, only a BFS with a visited set, and is the cheapest route when a strong heuristic bot already exists. If it fails, the failing path is a concrete counterexample sequence.
- **The two combine.** Use heuristic search to propose moves; run (2); on each counterexample, patch by backing up "this state is losing" (the elimination step of (1)) and re-searching from its predecessors. This is counterexample-guided strategy repair and converges to a closed set if one exists within the move restrictions.
- **Certificate checking.** The certificate is the list of states in R (or W) with the chosen move per state. An independent checker needs only: a rules implementation (piece shapes, gravity/landing for hard drops, line clears, 7-bag successor sets, hold semantics, preview count), and a loop asserting for each (state, reveal) that the successor is in the set and no 1-3 line clear occurred. It should be written separately from the bot (different language or author) and cross-validated against an existing engine's rules (for example replaying sampled lines through a TBP frontend or sfinder).
- **Model-vs-game gaps that a proof must close explicitly:**
  - Reachability of every chosen placement from spawn under SRS within the real board height (trivial for hard drops if the stack height bound is well below the spawn row; Cold Clear 2 uses a 16-row threshold for its analogous shortcut).
  - The exact preview count and hold rules of the target client (hold once per piece; initial empty hold; first-bag handling).
  - The start: empty board, empty hold, every possible first window.
  - Whether the randomizer is truly 7-bag with independent uniform bags; the proof is worst-case over bag orders so it does not depend on uniformity, only on the bag structure.
  - Timing/gravity/lock delay are outside the combinatorial model; the claim is "under unlimited thinking time per piece" unless separately engineered.
- **What statistics can and cannot show.** n failure-free pieces bound the per-piece failure probability at roughly 3/n (95%). Rare failing configurations (e.g. a specific two-bag order hit from a specific surface: 1 in 25,401,600 per two-bag window at a given state) can easily survive 10^8-piece tests. Monte Carlo is the right tool for finding bugs fast and for estimating Tetris rate of an imperfect bot, not for the "forever" claim.
- **Negative results are also provable.** If the fixpoint for a given restriction (e.g. clean hard-drop-only, D<=3, H<=12, k previews) is empty or excludes the start state, then no strategy exists under that restriction, and the elimination order gives an explicit adversarial bag sequence strategy. That would justify widening the move set (tucks, spins, temporary overhangs) or the bounds.

### Gaps
- I found no machine-checked or exhaustive closure proof for any guideline-Tetris infinite-play strategy (including the PC-loop "playing forever" method); the existing arguments are wiki-style case analyses.
- Other solved-game precedents usually cited alongside checkers (Connect Four, Awari, Nine Men's Morris via retrograde analysis) were not retrieved in this pass, so they are not cited here.
- Primary sources for safety-game algorithms were not read directly; the statements above rely on search summaries.
- No source quantifies how often real clients deviate from the idealised model (e.g. preview count, initial hold rules per client); this must be pinned to the specific target game.
