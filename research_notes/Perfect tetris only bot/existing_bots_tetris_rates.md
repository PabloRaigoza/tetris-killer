# Existing state-of-the-art Tetris bots and their Tetris rates (as of Dec 2026)

Scope note: "NES rules" = no hold, 1 preview, non-bag RNG, gravity/tap-speed limits. "Guideline rules" = 7-bag, hold, SRS, 5-6 previews. The target setting for the planned bot is guideline/7-bag. Headline result of this research: **no source found reports a measured tetris rate for any of the named bots (StackRabbit, BetaTetris, Cold Clear, MisaMino, Zetris, Blockfish), and no bot was found that is explicitly built for 100% tetris-only play.** Most details below on internals come from reading the repos' source files directly, because the READMEs are thin.

---

## 1. Simple baselines ("Stanford"-style feature bots, Lee Yiyuan, Dellacherie, BCTS, etc.): what they optimize and why tetris rate is low

### Takeaway
All classic baselines are one-piece (or two-piece) greedy placers with a linear evaluation over 4-20 board features, tuned (by hand, GA, cross-entropy, CMA-ES, or policy iteration) to maximize **total lines cleared / survival** under a scoring function of one point per line. Nothing in the objective rewards 4-line clears over singles, and several (Lee, Dellacherie's "eroded cells") directly reward any immediate line clear, so they clear lines as early as possible and keep the stack low rather than building a 4-deep well.

### Cited Findings
- The survey "The Game of Tetris in Machine Learning" (Algorta & Şimşek, 2019) states that most research implementations "use the original scoring function, where a single point is allocated to each cleared line", i.e. tetrises are not rewarded. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- Same survey: the most common approach is "a linear evaluation function, where each possible placement of the Tetrimino is evaluated to select the placement with the highest value". — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- Same survey's abstract: existing solutions "fall far short of what can be achieved by expert players playing without time pressure". — [arXiv 1905.01652](https://arxiv.org/abs/1905.01652)
- **Pierre Dellacherie (hand-tuned, reported by Fahey 2003)**: six features: holes, landing height, row transitions, column transitions, cumulative wells, eroded cells (cleared lines x cells of the placed piece in those lines). Evaluation: `-4*holes - cumulative wells - row transitions - column transitions - landing height + eroded cells`. Average 660,000 lines on 20x10; one-piece (no next-piece knowledge). Note "cumulative wells" is a *penalty*: the function actively discourages deep wells, the opposite of tetris stacking. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Böhm et al. (2005)**, GA, agent knows current + next piece: 480,000,000 lines (linear) / 34,000,000 (exponential) on the standard grid. Features include pile height, connected holes, cleared lines, max well depth, sum of well depths, landing height, row/column transitions. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Szita & Lőrincz (2006)**, noisy cross-entropy on Dellacherie features: ~350,000 lines (348,895 in the survey's Table 1). — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Thiery & Scherrer (2009), BCTS** ("building controllers for Tetris"): Dellacherie features + hole depth + rows with holes, tuned by cross-entropy; 35,000,000 lines on average. With the extra "pattern diversity" feature (feature set "DT") BCTS won the 2008 Reinforcement Learning Competition. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Boumaza (2009)**, CMA-ES: weights "very close to Dellacherie's", also 35,000,000 lines on average. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Gabillon et al. (2013), CBMPI** (classification-based modified policy iteration, rollouts + CMA-ES): 51,000,000 lines; "first reinforcement learning algorithm that has a performance comparable with that of the genetic algorithms". — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- Earlier RL results are tiny by comparison: Tsitsiklis & Van Roy 1996 ~30 lines (16x10), Bertsekas & Tsitsiklis 1996 2,800 (19x10), Lagoudakis 2002 ~2,000, Kakade 2002 ~5,000, Farias & Van Roy 2006 4,274. — [arXiv 1905.01652](https://arxiv.org/pdf/1905.01652)
- **Lee Yiyuan, "Tetris AI - The (Near) Perfect Bot" (2013)**: four features with GA-tuned weights: aggregate height -0.510066, complete lines +0.760666, holes -0.35663, bumpiness -0.184483. GA: population 1000 unit vectors, fitness = total lines cleared over 100 games of at most 500 pieces, tournament selection, 5% mutation, 30% replacement. Uses one lookahead piece. The bot "had cleared 2,183,277 lines" after ~2 weeks before being stopped (not a measured ceiling). — [codemyroad.wordpress.com](https://codemyroad.wordpress.com/2013/04/14/tetris-ai-the-near-perfect-player/)
- **Stanford CS221 final paper (Thawsitt Naing, "Tetris AI")**: per search-result summary, uses a genetic algorithm to tune weights for the same four heuristics (aggregate height, complete lines, holes, bumpiness), i.e. a re-implementation of the Lee Yiyuan design; it cites a Stanford CS231n project (Stevens & Pradhan) that used a CNN to estimate a Q function. I did not fetch the PDF itself; details are from the search snippet only. — [thawsitt.me CS221 paper](https://thawsitt.me/files/Tetris_AI_CS221_final_paper.pdf)
- **meatfighter "Nintendo Tetris AI Revisited"** (NES rules, level 19+ speed): 17-feature linear evaluation tuned by particle swarm optimization; two-piece search (current + next, BFS move generation); fitness = average of best 33 of 100 runs of the level 19-28 plateau (chosen to favour aggression/score, not survival). Over ~1.7 million simulated runs: mean score 816,379, median 989,200, max 1,313,600, and "a probability of 47% of maxing out the score prior to level 29". No tetris rate reported. Distributed as a Java jar plugin for Nintaco. — [meatfighter.com](https://meatfighter.com/tetrisairevisited/)

### Inferences
- These bots are the wrong starting point for a tetris-only bot: the fitness (lines cleared) is indifferent to clear size, "complete lines" (Lee) and "eroded cells" (Dellacherie) reward *any* clear immediately, and wells are penalised. Their tetris rate is incidental and presumably low; nobody measures it because it is not the objective.
- The score-optimizing NES bots (meatfighter, StackRabbit, BetaTetris) are the first family where tetrises matter, because NES scoring pays 1200x(level+1) for a tetris versus 40x for a single (formula quoted in a secondary guide surfaced by search; not primary-verified here).
- The huge line counts (10^7-10^8) show that survival with a 10x20 board is easy for a simple linear heuristic; the hard part for a tetris-only bot is not survival per se but never being forced to burn.

### Gaps
- No source reports the tetris rate of Dellacherie / BCTS / Lee Yiyuan / El-Tetris bots. El-Tetris was not researched (no source fetched); it is commonly described as Dellacherie's features with re-tuned weights, but that is unverified here.
- No Stanford CS229 Tetris report was located; the CS221 and CS231n reports were identified only through search snippets, not read.
- All survey numbers are for "one point per line" Tetris with uniform random pieces, no hold; none are for 7-bag.

---

## 2. StackRabbit (Greg Cannon) for NES Tetris

### Takeaway
StackRabbit is a C++ search-plus-heuristic agent: a hand-designed, statistically tuned static evaluation guides Monte-Carlo playouts over sampled future piece sequences (the RNG is treated as a chance node, not an adversary). Its evaluation explicitly prices burns (non-tetris line clears) as a cost and tetrises as a flat bonus, plus "guaranteed" and "likely" future burns, so it trades burns against risk rather than forbidding them. No published tetris rate was found.

### Cited Findings
- Repo description: "An AI for playing NES Tetris at a high level. Based primarily on search & heuristic, with high quality board evaluation through value iteration." Backend is C++17 (`src/backend`), with a zero-dependency C++ HTTP server, a WASM build, an FCEUX Lua client and a Python console client for real hardware. 469 stars, 883 commits at fetch time. — [GitHub: GregoryCannon/StackRabbit](https://github.com/GregoryCannon/StackRabbit)
- Search: because the piece selector is not adversarial, alpha-beta "doesn't apply here"; instead it samples many possible sequences. Example: "3000 playouts at depth 10, for each of 8 promising moves". Live play settings: `playoutCount = 400`, `playoutLength = 6`, because the agent "is only guaranteed to get 160ms (10 frames) of thinking time". In-depth analysis: `playoutCount = 3000`, `playoutLength = 10`. At depth 3 or less it can do "a fully exhaustive search over all possible upcoming sequences". — [StackRabbit README](https://github.com/GregoryCannon/StackRabbit/blob/master/README.md)
- The static evaluation was "created and tuned with a combination of intentional design... statistical tuning, A/B testing, and years of experimentation" and its main purpose is to "guide the agent during playouts, not so much to give definitive ratings to positions by themselves". — [StackRabbit README](https://github.com/GregoryCannon/StackRabbit/blob/master/README.md)
- Evaluation factors (from `eval.cpp`, weight values live elsewhere): `surfaceFactor` (base-7 rank lookup of the surface shape via `rateSurface`, i.e. the value-iteration "ranks"), `avgHeightFactor` (squared excess over `scareHeight`), `lineClearFactor`, `holeFactor`, `holeWeightFactor`, `guaranteedBurnsFactor`, `likelyBurnsFactor`, `inaccessibleLeftFactor` / `inaccessibleRightFactor` (tap-speed reachability), `coveredWellFactor`, `highCol9Factor`, `tetrisReadyFactor`, `builtOutLeftFactor`, `unableToBurnFactor`, `killscreenFactor`. — [StackRabbit eval.cpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/eval.cpp)
- Burn handling (from `eval.cpp`): a tetris is scored as a flat `tetrisCoef`; a 1-3 line clear is scored as `burnCoef * numLinesCleared` (a penalty normally; multiplied by -0.25, i.e. turned into a reward, when `shouldRewardLineClears` is set, e.g. killscreen/lineout modes). Future burns are also priced: `guaranteedBurnsFactor` counts covered-well cells and rows with "hole weight"; `likelyBurnsFactor` estimates burns when the well is column 9. `tetrisReadyFactor` is a flat bonus when four rows are full except the well and well height <= 16. There is an alternate `evalForPerfectPlay` used if `SHOULD_PLAY_PERFECT` is set (not inspected). — [StackRabbit eval.cpp](https://github.com/GregoryCannon/StackRabbit/blob/master/src/backend/eval.cpp)
- NES constraints are modelled: DAS / hypertap / rolling via an `inputFrameTimeline` string (e.g. "X....." = 10 Hz), and tap-speed-dependent reachability terms in the eval. Piece sequences are treated as equally likely "aside from quirks of the NES RNG". — [StackRabbit README](https://github.com/GregoryCannon/StackRabbit/blob/master/README.md)
- Record run (secondary press sources, not the repo): score 102,252,920 at level 237 with 3,112 lines in about 1 h 5 min, ending in a game crash. — [techeblog](https://www.techeblog.com/ai-artificial-intelligence-nes-tetris-game-stackrabbit/); [Nintendo Life](https://www.nintendolife.com/news/2022/01/random-an-ai-broke-tetris-on-nes-and-itrs-compelling-viewing)
- BetaTetris's author says "StackRabbit is more aggressive than BetaTetris in pre-29 play" and "may outperform BetaTetris in most of the games in this phase", but that this cannot be confirmed for lack of statistics. — [GitHub: betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)

### Inferences
- What limits StackRabbit from 100% tetrises is structural to NES rules, not just tuning: no hold, one preview, and an RNG that can produce long I-piece droughts mean the expected-value-optimal policy must sometimes burn to stay alive; the eval encodes this as a finite `burnCoef` rather than a hard constraint. A 7-bag + hold setting removes the drought problem (an I arrives at most 12 pieces apart), which is why a hard "never burn" constraint is plausible there but not on NES.
- StackRabbit's decomposition is directly reusable for a tetris-only bot: (a) a surface-shape value table (ranks over column-height-difference patterns computed by value iteration), (b) explicit "guaranteed future burn" detection (covered well, holes in rows), (c) playouts over sampled sequences. In a 7-bag setting the playouts can sample only bag-consistent sequences, which is a far smaller space.
- "Depth <= 3 exhaustive" on NES means 7^3 sequences; with 7-bag and 5 previews, far deeper exact look-ahead is affordable.

### Gaps
- No measured tetris rate for StackRabbit was found in the README, repo page, or press coverage. Greg Cannon's YouTube videos likely state rates per tap-speed setting but were not accessible via text search. Unverified.
- Actual weight values (`tetrisCoef`, `burnCoef`, etc.) and how the surface ranks were computed (value-iteration details) were not retrieved.
- `evalForPerfectPlay` / `SHOULD_PLAY_PERFECT` was not inspected; it may be a no-burn or perfect-transition mode and is worth reading in the source.

---

## 3. Guideline (7-bag, hold, SRS) bots: Cold Clear, Cold Clear 2, MisaMino, Zetris, Blockfish, TBP ecosystem

### Takeaway
The strongest open guideline bots are versus bots tuned for attack (T-spins, back-to-back, combos, perfect clears), not for tetris purity. Cold Clear / Cold Clear 2 use an MCTS-like best-first expansion over a transposition-aware DAG, with expectation over the remaining bag for unseen pieces and a hand-featured linear evaluation; their weights already penalise 1-3 line clears and reward tetrises, so they are the closest existing base for a tetris-only bot, but they still take non-tetris clears whenever the evaluation prefers them.

### Cited Findings

**Cold Clear (MinusKelvin) - Rust, MPL-2.0, archived Jan 22 2024**
- Self-described "Modern Tetris Versus bot"; Rust library with a C API (`c-api/coldclear.h`); repo folders `bot`, `battle`, `libtetris`, `optimizer`, `opening-book`, `tbp`, `cc-client`; 277 stars; archived (read-only) Jan 22, 2024. — [GitHub: MinusKelvin/cold-clear](https://github.com/MinusKelvin/cold-clear)
- Search structure (from `dag.rs` header/comments): the file "implements the DAG" that stores think results and drives "Monte Carlo Tree Search". Nodes are grouped in "generations" ("all of the nodes that involve placing a specific number of pieces"); each generation is tied to a piece of the next queue; if that piece is unknown the generation is "speculated", and "there are never known generations following the first speculated generation". When a new piece is revealed a speculated generation becomes known in place. — [cold-clear dag.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)
- Bag speculation and backup (from `dag.rs` comments): "The eval of a speculated node should be the expected value" over the pieces still in the bag (each equally likely); worst-case is tracked for death. For known nodes it does not simply take the best child ("We don't just take the eval of the best move"). Leaf selection is stochastic: children are weighted relative to the minimum evaluation and one is sampled ("Choose a node randomly (the Monte-Carlo part)"); dead children get zero weight. — [cold-clear dag.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)
- Hold handling (from `dag.rs`): hold is folded into the state as a "reserve piece": if hold is empty the reserve is the next piece and the generation piece is the one after; if hold is full the reserve is the hold piece. A `reserve_is_hold` flag distinguishes the two cases that reach the same board. — [cold-clear dag.rs](https://github.com/MinusKelvin/cold-clear/blob/master/bot/src/dag.rs)
- Options defaults (from `lib.rs`): `mode = ZeroG`, `spawn_rule = Row19Or20`, `use_hold = true`, `speculate = true`, `pcloop = None`, `min_nodes = 0`, `max_nodes = 4_000_000_000`, `threads = 1`. There is a separate `modes::pcloop` (perfect-clear loop) mode. — [cold-clear lib.rs](https://raw.githubusercontent.com/MinusKelvin/cold-clear/master/bot/src/lib.rs)
- Default evaluation weights (`Standard::default()`): back_to_back 52, bumpiness -24, bumpiness_sq -7, row_transitions -5, height -39, top_half -150, top_quarter -511, jeopardy -11, cavity_cells -173, cavity_cells_sq -3, overhang_cells -34, overhang_cells_sq -1, covered_cells -17, covered_cells_sq -1, tslot [8, 148, 192, 407], well_depth 57, max_well_depth 17, well_column [20, 23, 20, 50, 59, 21, 59, 10, -10, 24], move_time -3, wasted_t -152, b2b_clear 104, **clear1 -143, clear2 -100, clear3 -58, clear4 390**, tspin1 121, tspin2 410, tspin3 602, mini_tspin1 -158, mini_tspin2 -93, perfect_clear 999, combo_garbage 150. `fast_config()` has clear1 -122, clear2 -174, clear3 +11, clear4 424, well_depth 158. — [cold-clear evaluation/standard.rs](https://raw.githubusercontent.com/MinusKelvin/cold-clear/master/bot/src/evaluation/standard.rs)
- Well logic (same file): the well is the lowest column; `well_depth` is multiplied by the number of consecutive rows above the well floor in which every other column is filled, capped at `max_well_depth`; a per-column `well_column` bonus is added; the well column is excluded from bumpiness. `use_bag` (true by default) uses bag contents to count how many T pieces are coming for T-slot evaluation. — [cold-clear evaluation/standard.rs](https://raw.githubusercontent.com/MinusKelvin/cold-clear/master/bot/src/evaluation/standard.rs)
- A fan blog claims Cold Clear "plans 14 moves ahead by looking through thousands of possibilities", beat Zetris and top Puyo Puyo Tetris players at reduced speed, prioritises "perfect Tetrises over T-spins" when under garbage pressure, and breaks B2B only to survive or for large downstack combos. These are one observer's interpretations, not measurements; no APM/PPS or tetris-rate numbers are given. — [galactoidtetris.wordpress.com](https://galactoidtetris.wordpress.com/2021/02/06/learning-to-play-like-cold-clear/)

**Cold Clear 2 (MinusKelvin) - Rust, MIT/Apache-2.0**
- README: a from-scratch rewrite of Cold Clear implementing the Tetris Bot Protocol; features: column-major bitboards, multithreaded search, a transposition-aware game tree, and tree expansion "inspired by MCTS". — [cold-clear-2 README](https://raw.githubusercontent.com/MinusKelvin/cold-clear-2/main/README.md)
- `bot.rs`: one search mode, `Freestyle`; config has `freestyle_weights` and `freestyle_exploitation: f64` loaded from `default.json`; statistics count `nodes`, `selections`, `expansions`; a `speculate` option exists. — [cold-clear-2 bot.rs](https://raw.githubusercontent.com/MinusKelvin/cold-clear-2/main/src/bot.rs)
- `freestyle.rs`: on expansion, if the next piece is known the possibilities are just that piece; if unknown it falls back to `state.bag`, expanding a child set for every piece still in the bag; `Eval::average` takes the mean over those (with -1000.0 for dead ends). Moves are generated for `next | reserve` (hold swap skipped when both are the same piece). Positional features: `has_back_to_back`, `tslot`, `holes`, `cell_coveredness` (capped by `max_cell_covered_height`), `tetris_well_depth`, `height`, `height_upper_half` (>10), `height_upper_quarter` (>15), `row_transitions`. Reward features: `perfect_clear`, `back_to_back_clear`, `normal_clears[5]`, `mini_spin_clears[3]`, `spin_clears[4]`, `combo_attack`, `wasted_t`, `softdrop`. — [cold-clear-2 freestyle.rs](https://raw.githubusercontent.com/MinusKelvin/cold-clear-2/main/src/bot/freestyle.rs)
- Derivatives exist: "Frostetra", a bot "descended from Cold Clear 2" speaking the "Stacker Bot Protocol", and a WASM port (nao-jy/cold-clear-2-wasm). Seen in search results only. — [GitHub: ruelalarcon/frostetra](https://github.com/ruelalarcon/frostetra)

**MisaMino (misakamm) - Windows, TOJ ruleset**
- Single-player game simulating versus against an AI; Tetris Online Japan rules; 10x20, 6 next previews; "the level 6 AI uses all 6 previews"; default style aims for T-spins and downstack combos; configurable via `misamino.ini` to play 4-wide, avoid hold, or prefer combos; can do T-spin triples because move generation considers sonic drops followed by moves and SRS kicks. The wiki claims the AI likely beats any human at equal speed above ~1 piece per second. Latest version 1.4.5; released July 15, 2013. — [Hard Drop wiki: MisaMino](https://harddrop.com/wiki/MisaMino)
- Author's forum statement (via search snippet): different playing styles come from different parameters in the AI's evaluation function, and adding a PC-detection evaluation item would make it a perfect-clear bot. — [Hard Drop forum: The T-spin AI bot (MisaMino)](https://harddrop.com/forums/index.php?topic=5292)
- The GitHub repo has no README/description (folders `tetris_ai`, `dllai`; 116 stars, 2 commits). — [GitHub: misakamm/MisaMino](https://github.com/misakamm/MisaMino)

**Zetris (mat1jaczyyy)**
- "MisaMino-based TETR.IO and Puyo Puyo Tetris bot", BSD-3-Clause, Windows (virtual gamepad driver for PPT). User-configurable "styles" (editable evaluation parameter sets), speed, number of previews considered, and "Intelligence" = search width. Online play intentionally unsupported "to prevent cheating". 84 stars, 590 commits. — [GitHub: mat1jaczyyy/Zetris](https://github.com/mat1jaczyyy/Zetris)

**Blockfish (iitalics) - Rust**
- A bot for Cheese Race (clear 100 garbage lines), intended as a placement-review tool; "tends to outperform even highly skilled players" and "has already beaten the world record for least-pieces 100L cheese race"; goal of reaching "piece counts as low as 160 or 150". Optimizes piece count for downstacking, not tetrises. — [GitHub: iitalics/blockfish](https://github.com/iitalics/blockfish)

**Tetris Bot Protocol (TBP)**
- Aims to be a common bot/frontend interface in the spirit of UCI for chess; motivation: projects duplicate interfacing code, often kept private over cheating concerns. Bots named in the spec intro: Zetris/MisaMino, Cold Clear, Tetras, Wataame, Hikari. — [tbp-spec README](https://raw.githubusercontent.com/tetris-bot-protocol/tbp-spec/master/README.md)

### Inferences
- Cold Clear's design answers most "how to use bag knowledge" questions concretely: (1) known queue = deterministic layers; (2) beyond the queue, branch on every piece left in the bag and back up the *mean*; (3) treat hold as a "reserve piece" so the state is (board, reserve, bag-set), which makes transpositions common and a DAG worthwhile.
- Cold Clear's default weights already express "non-tetris clears are bad" (clear1/2/3 = -143/-100/-58 vs clear4 = +390), but these are soft penalties competing with T-spin rewards (tspin2 +410, tspin3 +602) and height/jeopardy terms. A tetris-only variant would need to (a) make 1-3 line clears illegal (prune those moves) or infinitely negative, (b) zero the tslot/tspin terms, and (c) treat "forced burn or death" as the terminal loss. No evidence was found that anyone has published such a configuration.
- For tetris-only play the expectation backup used by Cold Clear may be the wrong operator: if the requirement is "never burn", a worst-case (min over bag orders) or probability-of-failure backup is more appropriate than the mean of a heuristic score. Cold Clear already tracks worst-case for death, which suggests the hook exists.
- MisaMino/Zetris "styles" show the community approach to behaviour change is re-weighting an evaluation; none of the documented styles is tetris-only.

### Gaps
- No published pieces-per-second, nodes-per-second, or search-depth benchmarks were found for Cold Clear / Cold Clear 2 / MisaMino in the sources read ("14 moves ahead" is an unverified fan claim).
- No tetris-rate statistics for any guideline bot were found.
- MisaMino's actual search algorithm (beam width, pruning) and evaluation terms were not retrieved (repo has no docs; source not read).
- Lemon Tea, "Wordle"/other named TBP bots, tetr.io's own bots, Tetras, Wataame, Hikari: no details retrieved beyond names. MinusKelvin's blog was not located by search.
- Cold Clear 2 `default.json` weight values and the `dag` select/backup code (role of `freestyle_exploitation`) were not read.

---

## 4. Bots or modes built for tetris-only / 100% tetris rate; tetris rates of top bots and humans; 40-line sprint as an all-tetris benchmark

### Takeaway
No bot explicitly built for tetris-only (100% tetris rate) play under 7-bag was found, and no published tetris-rate number for a top bot was found. The closest existing practice is human 40-line sprint, where top runs are exactly 10 tetrises in the minimum 100 pieces (about 14 bags) using 9-0 or 6-3 stacking - a finite existence proof that 100% tetris rate is achievable over 100 pieces with hold + previews, though not a proof for indefinite play or all bag orders.

### Cited Findings
- 40 LINES minimum is 100 pieces (40 x 10 = 400 minoes / 4); a 100-piece run must end in an All Clear. The world record listed is 0:13.263 by Kwikscoper at 7.54 PPS with 100% finesse / 0 faults; the run was a 10-Quad run lasting around 14 bags, with 4-5 I pieces placed in the main stack. — [TETR.IO wiki: 40 LINES](https://tetrio.wiki.gg/wiki/40_LINES)
- Stacking methods for sprint: **9-0** (well in column 10) is simpler to stack but harder to apply perfect finesse to; **6-3** (well in column 7) saves inputs via DAS preservation but is harder because "lookahead matters more" and splitting the stack reduces valid placements. Fastest 9-0 sprint listed: 14.905 s (Wwuly). — [TETR.IO wiki: 40 LINES](https://tetrio.wiki.gg/wiki/40_LINES)
- TETR.IO has 40L achievements that are constraint modes: "1-8 Stacking" (40 lines using 10 Quads in column 2 or 9), "Mr. Boardwide" (a Quad in each of the 10 columns), "10PC" (only All Clears), "20TSD" (only T-spin doubles), "Snake Eyes" (only singles). There is no dedicated tetris-only record page. — [TETR.IO wiki: 40 LINES](https://tetrio.wiki.gg/wiki/40_LINES)
- Sprint advice: 6-3 offers better keys-per-piece (KPP) but is harder to maintain; 9-0 is easier to maintain; ~3.0 KPP is a good target (from search snippet of the FAQ, not fetched in full). — [winternebs TETRIS-FAQ: sprint](https://winternebs.github.io/TETRIS-FAQ/sprint/)
- Hard Drop "Tetris stacking": "a tetris requires 10 pieces, so for roughly every 2nd tetris, you have an I block to spare" under 7-bag; "make sure to keep an I in reserve to compensate for inconsistent stacking"; "Stack flat, but not too flat, to allow for S and Z tetrominoes"; "Try not to build empty columns greater than 2 cells deep" (they demand an I that is needed for the tetris); stack so you do not need a duplicate of a piece just used; leave the far-right column open. — [Hard Drop wiki: Tetris stacking](https://harddrop.com/wiki/Tetris_stacking)
- Hard Drop "Playing forever": with a 7-bag randomizer, hold, and at least 3 previews there is a constructive loop strategy for playing indefinitely: board split into left 4 columns (S/T/Z loop, repeats every 4 bags), right 4 columns (L/J/O loop, repeats every bag, ideally 5 previews), and middle 2 columns (I loop: "This pattern loops every 2 bags", alternating I pieces between columns 5 and 6). It is bag-level worst-case reasoning with example runs, not a formal proof, and it is a survival loop, not a tetris-only loop (only the first 100k characters of the page were read). — [Hard Drop wiki: Playing forever](https://harddrop.com/wiki/Playing_forever)
- Complexity result (MIT Hardness Group, FUN 2026): "Tetris clearing with SRS is NP-hard even if the piece sequence must be able to be generated from the 7-bag randomizer" (offline, given full sequence and an adversarial starting board), and the results "are the first to work in modern Tetris games with a holding feature". — [LIPIcs FUN 2026.32](https://drops.dagstuhl.de/storage/00lipics/lipics-vol366-fun2026/html/LIPIcs.FUN.2026.32/LIPIcs.FUN.2026.32.html); [arXiv 2603.09958](https://arxiv.org/abs/2603.09958)
- NES/classic "tetris rate" is a standard tracked statistic (percentage of cleared lines that were part of a tetris); the TAUS ROM mod adds a "TRT" stat and CTM hacks track tetris rate and droughts. A community rule of thumb says ~60% tetris rate from an 18 start suffices for a maxout. All from search snippets only; unverified against the pages. — [github.com/ejona86/taus](https://www.github.com/ejona86/taus); [biggieblog.com](https://biggieblog.com/keeping-classic-tetris-interesting/)

### Inferences
- Piece budget arithmetic for tetris-only 7-bag play (derived from the cited "10 pieces per tetris" and one I per bag): every tetris removes 40 cells = 10 pieces, of which exactly one must be the vertical I in the well. In 10 bags (70 pieces, 280 cells) there are 7 tetrises and 10 I pieces, so 3 of every 10 I pieces (30%) must be placed *in the stack* (the other 9 columns), either flat or vertical, without creating holes. This matches the sprint WR's "4-5 I pieces in the main stack" over ~14 bags (14 I pieces, 10 tetrises). The non-I 60 pieces per 10 bags plus 3 I pieces must tile 9 columns x 28 rows = 252 cells exactly, hole-free.
- Human sprint is evidence for feasibility but with caveats: runs last only 100 pieces, players reset bad queues, and nothing requires the board to be reusable afterwards. An unbounded tetris-only bot needs a *steady-state* guarantee, closer to the Hard Drop "playing forever" loop style of argument (region decomposition + worst-case bag orders with hold) than to sprint play.
- The 9-0 vs 6-3 distinction is about finesse/keypresses and human speed; for a bot with no input cost, 9-0 (single contiguous 9-wide stack) maximises valid placements and is the natural choice, consistent with the wiki's note that 6-3 "reduces valid placements".
- The NP-hardness result concerns offline clearing from an adversarial board, so it does not preclude a simple always-succeeding online strategy from an empty board; but it warns that exact search from arbitrary messy boards can blow up.
- Since no bot or paper claims 100% tetris rate under 7-bag with look-ahead, a bot (or proof) achieving it indefinitely appears to be novel, as far as this search could determine.

### Gaps
- No source found gives tetris rates for top classic (NES) humans (e.g. CTWC players) or for StackRabbit/BetaTetris; searches returned only prize/placement data.
- No source found for a "tetris-only 40L" bot result, or for whether any bot (e.g. Cold Clear with modified weights) can sustain 100% tetrises; community Discords (TETR.IO, bot-dev servers) probably hold this but are not searchable.
- Whether a guaranteed (all bag orders) infinite tetris-only strategy exists with hold + N previews is not answered by any source found; the remaining 174k characters of the "Playing forever" page were not read and may contain relevant variants.
- The "60% tetris rate for a maxout" heuristic and the TAUS/CTM details were seen only in search snippets.

---

## 5. Neural / RL approaches (BetaTetris and others) and comparison with StackRabbit

### Takeaway
BetaTetris (Adrien Wu, NES rules) is the strongest documented neural agent: an actor-critic RL network, later combined with a 1.5 TB expectimax tablebase over ~3.5 billion boards; it is evaluated on average score (about 2.43M in its simulated format), not tetris rate, and controls burns through an "aggression" parameter (and, in the Aggro model, a game-over probability assigned to each burned line). No AlphaZero-style or deep-RL agent for guideline (7-bag + hold) Tetris with published tetris-rate results was found.

### Cited Findings
- Old BetaTetris: "An actor-critic neural network agent playing NES Tetris with tapping speed and reaction time limitations"; featured in the Classic Tetris AI Exhibition; aggression adjusted via a `step-points` parameter (100 / 360 / 2000 depending on format); repo description mentions a "misdrop model". Average scores (training RNG): Drought 651,144; Killscreen 1,157,282; Human possible 1,135,835 (1,149,681 on real NES RNG); No limits 2,027,194; 12 Hz Killscreen 48,372. Core in C++, training/server in Python, FCEUX Lua script. — [GitHub: BetaTetris/beta-tetris](https://github.com/adrien1018/beta-tetris)
- BetaTetris Tablebase: "NES Tetris agent incorporating a tablebase to brute-force optimal moves on a predefined set of boards"; expectimax gives highest average score per (board, line count, current piece), provably optimal only on the restricted "Tetris Limited" variant; board set ~3.5 billion boards collected from millions of earlier-version games; tablebase files ~1.5 TB. Hybrid: before level 37 the tablebase chooses the placement if its expected score exceeds a threshold, otherwise the NN does (NN handles digs); after level 37 the NN alone. — [GitHub: betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Results (v0.1.0; 30 Hz tapping, 300 ms reaction, level-39 double killscreen, level-49 line cap; 2000 games for tablebase/NN, 1100 for hybrid): average lines 369.4 / 392.1 / 399.9; average score 2,170,127 / 2,342,345 / 2,426,105; score std dev 410,438 / 423,790 / 270,280; 1st-percentile score 615,600 / 484,120 / 1,788,340; pre-29 average score 1,280,030 / 1,228,906 / 1,293,916 (tablebase / NN / hybrid). — [GitHub: betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- Author's claim: as of December 2023 BetaTetris is "likely the strongest bot in terms of average score" in that format, while "StackRabbit is more aggressive than BetaTetris in pre-29 play" and may outperform it there (unconfirmed, no statistics). — [GitHub: betatetris-tablebase](https://github.com/adrien1018/betatetris-tablebase)
- BetaTetris Playground: current version "trained on an 18-start, level 39 double killscreen, and level 49 force stop format" with an actor-critic RL algorithm; two models, Normal and Aggro; Aggro is trained "by assigning a game over probability to each burned line", so it plays dirtier at high aggression. Per-position "scoring potential" estimates are exposed. — [BetaTetris Playground](https://betatetris.github.io/btpg/)
- The BetaTetris stats page provides only raw CSV downloads (58 MB short-form; 772 MB / 506 MB full data) keyed by tap speed, adjustment delay and aggression; it states no summary tetris rate. — [BetaTetris stats](https://betatetris.github.io/btpg/stats/)
- The same author has a PPO-trained no-rotation Tetris agent (seen in search results only). — [GitHub: adrien1018/noro-tetris-ai](https://github.com/adrien1018/noro-tetris-ai)

### Inferences
- An approximate lines-based sanity figure can be derived but not a tetris rate: the hybrid's 399.9 average lines and 2.43M score do not determine tetris rate without the per-level breakdown; the raw CSVs on the stats page are the place to compute it.
- BetaTetris's "game-over probability per burned line" trick is a neat way to make an RL agent burn-averse without a hard rule: in a tetris-only bot the analogous design is burn = terminal state with reward 0 (probability 1), turning the problem into pure "survive without burning" maximisation, which fits value-iteration / tablebase methods well.
- The tablebase idea is much more tractable in the tetris-only 7-bag setting than on NES: with a 9-0 stack and no holes allowed, the state can be reduced to (9-column surface profile modulo cleared rows, hold piece, bag subset, visible queue), which is the same kind of surface abstraction StackRabbit's ranks and BetaTetris's board set exploit.
- Evidence suggests deep RL has been necessary on NES mainly for messy recoveries ("digs"); a tetris-only bot that never creates holes has no dig states, weakening the case for a neural network versus exact search.

### Gaps
- No tetris rate for BetaTetris found in READMEs or the playground pages (would require processing the CSVs).
- Network architecture and exact RL algorithm details (beyond "actor-critic") were not retrieved.
- No AlphaZero-style/deep-RL agent for guideline Tetris with credible published results was found in this search; the many GitHub DQN/PPO hobby projects surfaced (e.g. nuno-faria/tetris-ai) target lines-cleared on simplified rules and were not examined.

---

## 6. Per-bot summary: published numbers, repos, language

### Takeaway
Published numbers are almost entirely scores or lines; tetris rate, PPS and nodes/depth are generally unpublished. The table below collects what was actually sourced.

### Cited Findings
| Bot | Rules | Method | Language | Published numbers | Tetris rate | Source |
|---|---|---|---|---|---|---|
| Dellacherie | 1 pt/line, 1-piece | hand-tuned 6-feature linear | n/a | 660,000 lines avg | not reported | [survey](https://arxiv.org/pdf/1905.01652) |
| BCTS / DT (Thiery & Scherrer) | 1 pt/line, 1-piece | cross-entropy, 8-9 features | n/a | 35,000,000 lines avg | not reported | [survey](https://arxiv.org/pdf/1905.01652) |
| CBMPI (Gabillon et al.) | 1 pt/line, 1-piece | classification-based policy iteration | n/a | 51,000,000 lines | not reported | [survey](https://arxiv.org/pdf/1905.01652) |
| Böhm et al. | 1 pt/line, 2-piece | GA, linear | n/a | 480,000,000 lines | not reported | [survey](https://arxiv.org/pdf/1905.01652) |
| Lee Yiyuan | 1-piece lookahead | GA, 4 features | JavaScript (web demo; language not confirmed here) | 2,183,277 lines before stopped | not reported | [codemyroad](https://codemyroad.wordpress.com/2013/04/14/tetris-ai-the-near-perfect-player/) |
| meatfighter Nintendo Tetris AI | NES lvl 19+ | PSO, 17 features, 2-piece search | Java (jar) | mean 816,379; 47% max-out before lvl 29 | not reported | [meatfighter](https://meatfighter.com/tetrisairevisited/) |
| StackRabbit | NES | heuristic eval + sampled playouts (400x6 live, 3000x10 analysis) | C++17 (+Lua, Python) | 102,252,920 pts / 3,112 lines / lvl 237 (press) | not found | [repo](https://github.com/GregoryCannon/StackRabbit), [techeblog](https://www.techeblog.com/ai-artificial-intelligence-nes-tetris-game-stackrabbit/) |
| BetaTetris (hybrid) | NES, 30 Hz | actor-critic NN + expectimax tablebase | C++ / Python / Lua | avg 2,426,105 pts, 399.9 lines | not found | [repo](https://github.com/adrien1018/betatetris-tablebase) |
| Cold Clear | guideline versus | MCTS-like DAG, bag expectation, linear eval | Rust (C API) | max_nodes default 4e9; clear4 +390 vs clear1 -143 | not found | [repo](https://github.com/MinusKelvin/cold-clear), [weights](https://raw.githubusercontent.com/MinusKelvin/cold-clear/master/bot/src/evaluation/standard.rs) |
| Cold Clear 2 | guideline versus | transposition-aware tree, MCTS-inspired, bitboards, multithreaded | Rust | none | not found | [README](https://raw.githubusercontent.com/MinusKelvin/cold-clear-2/main/README.md) |
| MisaMino | TOJ versus | multi-preview search (6 previews), style-parameterised eval | not stated | "beats any human at equal speed >1 PPS" (wiki claim) | not found | [Hard Drop wiki](https://harddrop.com/wiki/MisaMino) |
| Zetris | PPT / TETR.IO | MisaMino engine, styles | not stated (Visual Studio solution) | none | not found | [repo](https://github.com/mat1jaczyyy/Zetris) |
| Blockfish | Cheese race | not described in README | Rust | beat least-pieces 100L cheese WR | n/a | [repo](https://github.com/iitalics/blockfish) |
| Human 40L sprint WR | guideline | 6-3 / 9-0 stacking | n/a | 13.263 s, 7.54 PPS, 100 pieces, 10 quads | 100% (10 quads = 40 lines) | [TETR.IO wiki](https://tetrio.wiki.gg/wiki/40_LINES) |

### Inferences
- The only sourced "100% tetris rate" data point is human 40-line sprint (100 pieces). Everything else optimizes lines, score, or versus attack.
- Best components to borrow: Cold Clear's state/DAG/bag-speculation machinery (Rust, permissive licence for CC2), StackRabbit's burn-aware evaluation and surface ranks, BetaTetris's tablebase/expectimax idea for a restricted board set.

### Gaps
- Tetris rate, PPS, nodes/sec and depth are missing for essentially every bot; "not found" in the table means no source was located, not that the figure does not exist.
- Lee Yiyuan's implementation language and Zetris/MisaMino languages are not confirmed by the pages read.
- Lemon Tea, tetr.io-specific bots, and other TBP bots (Tetras, Wataame, Hikari) were not researched beyond their names.
