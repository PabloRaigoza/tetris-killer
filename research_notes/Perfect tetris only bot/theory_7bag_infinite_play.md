# Theory of 7-bag Tetris: can "Tetris-only" play be provably sustained forever?

Reading notes on method: wiki and forum pages were read through a fetch tool that summarises long pages, so quotes from tetris.wiki / harddrop.com are as relayed by that tool and some long pages were only partly read (flagged below). The Demaine-Hohenberger-Liben-Nowell paper and the Gehnen-Venier paper were read directly from the PDF text. Burgiel's paper and Brzustowski's thesis were NOT read first-hand (UBC blocked the fetch); everything about them is via secondary sources, named in each bullet.

Headline: I found no proof, computation, or even a concrete community claim that Tetris-only (100% Tetris rate) infinite play is possible or impossible under 7-bag. Both wikis list "All tetris line clears" as an open question on their "Playing forever" pages.

## 1. Known results on losing/winning Tetris (Burgiel, Brzustowski) and how 7-bag changes them

### Takeaway
With an unrestricted (adversarial or memoryless-random) piece source, the player provably loses: alternating S/Z sequences kill any player on a 10-wide board, even with full knowledge of the sequence. The 7-bag randomizer excludes those sequences (S/Z runs are at most 4, I-gaps at most 12), and that is the only reason perpetual survival is possible in guideline Tetris.

### Cited Findings
- Brzustowski (1992, UBC MSc thesis "Can you win at Tetris?") models the machine as an adversary and defines winning as surviving indefinitely; it builds winning strategies for some piece subsets and proves none exist for others (abstract as relayed by search result; primary not readable) — [UBC Open Collections](https://open.library.ubc.ca/collections/831/items/1.0079748)
- Brzustowski positive results, as summarised by Demaine et al.: a perpetual loss-avoiding strategy exists "in any (sufficiently large) even-width gameboard using any one-piece pieceset, or any two of the pieces {I, Sq, RG, LG}"; the strategies for {I, LG}, {I, RG}, {RG, LG} "rely on the one-piece lookahead"; on odd-width boards strategies exist for {I}, {RG}, {LG}, {T} — [Demaine, Hohenberger, Liben-Nowell, arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Brzustowski negative results, same summary: perpetual loss-avoidance is impossible for {RS}, {LS}, {Sq} on odd-width boards; and "in any size board, if the machine can adversarially choose the next piece (following the lookahead piece) in reaction to the player's moves, then the machine can force an eventual loss using any pieceset that contains {LS, RS}" — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Burgiel (Mathematical Gazette, July 1997) strengthened this "for gameboards of width 2n for odd n, showing that an alternating sequence of LS's and RS's will eventually cause a loss, regardless of the way in which the player places them", which implies loss with probability one when pieces are i.i.d. with non-zero mass on both snakes — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Bound attributed to Burgiel: on 10x20 with no hold, an alternating S/Z game "will always end before 70,000 Tetrominoes have been played"; the wiki's derivation is at most 120 "special" S/Z placements, at most 240 pieces before a special placement or a hole, giving 290 x 240 = 69,600. The page calls this "just an upper bound" and says "a maximum of 5000 pieces is more realistic" — [Hard Drop wiki, Deadly piece sequence](https://harddrop.com/wiki/Deadly_piece_sequence)
- Width dependence per the same wiki page: odd widths lose to any S/Z/O-only sequence; even widths not divisible by 4 lose to S/Z alternation; for widths divisible by 4 plain S/Z alternation "can be survived forever" using separate lanes — [Hard Drop wiki, Deadly piece sequence](https://harddrop.com/wiki/Deadly_piece_sequence)
- Gehnen and Venier (FUN 2024) improve Burgiel: "an instance with just 435 pieces is sufficient to force every player to lose on a standard-size board with ten columns and twenty rows" (Theorem 14, an S/Z sequence against an offline player), and Theorem 15: "For any empty board with a width of at least two, there is a piece sequence that forces an offline player to lose" (closing the width 0 mod 4 case) — [Tetris Is Not Competitive, LIPIcs FUN 2024](https://drops.dagstuhl.de/storage/00lipics/lipics-vol291-fun2024/LIPIcs.FUN.2024.16/LIPIcs.FUN.2024.16.pdf)
- Same paper: there are sequences that force any online player with any finite lookahead to lose while an offline player survives, so no c-competitive online algorithm exists for the survival/line-clear objectives studied (Theorem 12) — [LIPIcs FUN 2024](https://drops.dagstuhl.de/storage/00lipics/lipics-vol291-fun2024/LIPIcs.FUN.2024.16/LIPIcs.FUN.2024.16.pdf)
- Same paper on 7-bag: if pieces must come "in a sequence of permutations of the seven different piece types (the so-called 7-bag randomizer) then some commercial game variants have loss-avoiding strategies", citing the Hard Drop "Playing forever" page as its only source — [LIPIcs FUN 2024](https://drops.dagstuhl.de/storage/00lipics/lipics-vol291-fun2024/LIPIcs.FUN.2024.16/LIPIcs.FUN.2024.16.pdf)
- 7-bag structural bounds: "a maximum of 12 tetrominoes between one I and the next I"; "a run of S and Z tetrominoes is limited to a maximum of 4"; probability of four consecutive snakes across a bag seam is 1/441 — [Hard Drop wiki, Random Generator](https://harddrop.com/wiki/Random_Generator)
- The wiki states pseudorandom bag generators "will not create fixed sequences containing such a long chain of S and Z pieces" and that with bag randomizer, Hold and 3 previews you can play forever, adding that "a similar setup even works with 0 previews" — [Hard Drop wiki, Deadly piece sequence](https://harddrop.com/wiki/Deadly_piece_sequence)

### Inferences
- In Brzustowski's notation as quoted by Demaine et al., LS/RS are the snakes (S/Z), LG/RG the "guns" (J/L), Sq is O. This mapping is my reading, not stated in the sources I saw.
- All the loss proofs need arbitrarily long S/Z-dominated stretches. A 7-bag adversary must emit I, O, T, L, J once per 7 pieces, so none of Burgiel / Brzustowski / Gehnen-Venier constructions apply. The 7-bag adversary still has real power: 5040 orders per bag, chosen adaptively.
- The S/Z loss arguments are parity/lane arguments on even widths. Any Tetris-only strategy still has to absorb one S and one Z per bag without ever clearing a non-Tetris line, so snake handling is the likely hard core of a proof.

### Gaps
- Burgiel's and Brzustowski's exact theorem statements and proofs were not read first-hand. Wikipedia's phrase that Brzustowski showed the game is "statistically doomed" is a loose paraphrase and conflicts in tone with the adversarial, per-pieceset results reported by Demaine et al.
- No source found analysing which loss constructions survive under bag constraints other than 7-bag (14-bag etc.).

## 2. "Playing forever" proofs/loops for 7-bag: what they guarantee

### Takeaway
The wikis give explicit constructive loops (not peer-reviewed proofs) for perpetual play under 7-bag + hold + 3 or more previews. All of them use non-Tetris clears: the classic 20-bag loop mixes Tetrises with smaller clears and ends in a perfect clear, and the "loop without perfect clear" clears 6 Tetrises and 4 Singles per 10 bags. None states a numeric stack-height bound.

### Cited Findings
- Stated preconditions of the classic method: Random Generator (7-bag), Hold, and "at least 3 piece previews" — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever)
- Layout: S/T/Z in the left 4 columns, L/J/O in the right 4, I in the middle 2. STZ loop repeats every 4 bags, LJO every bag, I loop every 2 bags ("alternate putting the I tetromino in columns 5 and 6 to reap tetrises"; "No use of Hold or piece previews is required" for the I loop) — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever)
- Hold is used mainly to reorder S/T/Z (for example "The Z piece must drop after T"); "At least 5 previews are required to choose the appropriate construction" for LJO, with "advanced techniques" using Hold to get down to 3 previews — [Hard Drop wiki, Playing forever](https://harddrop.com/wiki/Playing_forever)
- Balancing: after 4 bags "the I loop will have only placed 8 rows compared to the 12 rows placed by both the STZ and LJO loops", fixed by LO + IJ balancing loops; "If you play the standard method for 12 bags, the balancing method for 4 bags, and finally the reverse balancing method ... for 4 bags, then you will clear the entire screen". The figure is described as a "10x56 cell tiling" (20 bags = 140 pieces) — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever)
- 5-bag loop: "A shorter but far more complicated algorithm for Playing Forever in 5 bags was discovered by QM in 2014"; "It requires 4 piece previews to guarantee success"; uses Hold; includes non-Tetris clears (a T "single and skim" is mentioned) — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever); original thread linked there: [Hard Drop forums, A Shorter Loop for Playing Forever](http://harddrop.com/forums/index.php?showtopic=7096&st=0&p=83947&#entry83947)
- "Loop without Perfect Clear": needs 7-bag, Hold, 5 previews "(if not specified otherwise)", sonic/soft drop and a "high enough playfield"; per 10 bags it clears 28 lines as "6 Tetrises and 4 Singles"; T pieces are held and placed in pairs; every 10 bags 2 T and 2 J go into the I section "to clear exactly one line" — [Hard Drop wiki, Playing forever](https://harddrop.com/wiki/Playing_forever)
- Loop-length constraint stated there: loops must be a multiple of 5 bags (cells placed must equal cells cleared), and with the 4-bag STZ pattern the minimum is 20 bags — [Hard Drop wiki, Playing forever](https://harddrop.com/wiki/Playing_forever)
- Open questions, verbatim list: "All tetris line clears", "High gravity (solved)", "A shorter loop than 140 pieces", "No hold piece", "No soft drops (with 0g gravity)", "14-piece bag randomizer", "9x18 grid", "63-piece bag randomizer" — [Hard Drop wiki, Playing forever](https://harddrop.com/wiki/Playing_forever); tetris.wiki lists "All tetris line clears", "High gravity (solved)", "No hold piece", "14-piece bag randomizer" — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever)
- Rigor objections on the talk page: Colour Thief (June 2007) wrote "the current proof does not present a systematic way of choosing where to place the pieces", i.e. the proof was not airtight, then proposed balancing rules over a 20-bag cycle; Tepples identified worst-case orders (for example TLSZIxx needing 4 previews); Lardarse (2008) asked for a proof or brute-force check of shorter loops; no computation is reported — [Hard Drop wiki, Talk:Playing forever](https://harddrop.com/wiki/Talk:Playing_forever)
- The Hard Drop page is reported to contain further non-PC variants ("20G loop", "no-previews loop", "40 Lines Sprint") — [Hard Drop wiki, 140-block loop](https://harddrop.com/wiki/140-block_loop)

### Inferences
- 35 pieces = 140 cells = 14 rows, so the 5-bag loop is a guaranteed 14-line perfect clear cycle; the 20-bag loop is a 56-line cycle. Stack height is therefore bounded by construction (at most 14 rows of material plus transient for the 5-bag loop, far more for the 20-bag one), but no page gives a figure or checks it against a 20-row field.
- These are human-checkable case analyses over bag orders, maintained on wikis. They have been cited in peer-reviewed work (Gehnen-Venier) but I found no formal or machine-checked verification.
- The "Loop without PC" is the closest existing thing to Tetris-only play (6 of 10 clears are Tetrises, 24 of 28 lines). Its 4 Singles per 10 bags exist to balance cells: see arithmetic in section 3.

### Gaps
- The "no-previews loop" and "20G loop" sections of the Hard Drop page were not read (page is about 275k characters; the middle was only partly retrieved). The claim "a similar setup even works with 0 previews" is therefore sourced only to the one-line statement on the Deadly piece sequence page.
- No stated maximum stack height for any loop.
- No hold-free loop: listed as open on both wikis.

## 3. Is Tetris-only (100% Tetris rate) infinite play under 7-bag proven possible or impossible?

### Takeaway
No. I found no proof, no exhaustive computation, and no detailed community construction either way, for any combination of previews / hold / rotation system. The only explicit statements are the wikis listing "All tetris line clears" as an unsolved exercise.

### Cited Findings
- "All tetris line clears" is listed under Open questions as "left as an exercise for the reader" — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever) and [Hard Drop wiki, Playing forever](https://harddrop.com/wiki/Playing_forever)
- The Talk page for Playing forever contains no discussion of Tetris-only play (per the portion retrieved, about 100k of 107k characters) — [Hard Drop wiki, Talk:Playing forever](https://harddrop.com/wiki/Talk:Playing_forever)
- Closest forum material: Blitz's 2013 parity thread says skimming changes field parity and is "dealt with by doing only tetrises", and that T pieces are the remaining parity problem, addressed by using Hold to place two T pieces consecutively. Evidence offered is two 100-line games and one 40-line game, not a proof. Posters note the Playing Forever loop also pairs its T pieces — [Hard Drop forums, Hold that T piece! A parity experiment](https://harddrop.com/forums/index.php?topic=5013)
- Related sustainability claim for a different clear mix: with ST stacking "a Tetris must be made every 5 T-Spin Doubles (5 bags = 35 pieces = 140 filled cells = 14 cleared lines = 5 TSDs + 1 Tetris)" (as relayed by search snippet) — [Hard Drop wiki, Infinite TST](https://harddrop.com/wiki/Infinite_TST); forum thread [Sustainability of ST/ZT stacking](https://harddrop.com/forums/index.php?topic=3563)
- For a single piece type, a positive infinite-survival theorem exists: with board height at least 2k-1 and the top k-1 rows empty, one can survive an infinite sequence of 1xk pieces (Theorem 1) — [MIT Hardness Group, Tetris Is Hard with Just One Piece Type, FUN 2026](https://drops.dagstuhl.de/storage/00lipics/lipics-vol366-fun2026/html/LIPIcs.FUN.2026.32/LIPIcs.FUN.2026.32.html)

### Inferences
- Cell arithmetic (mine): a bag places 28 cells; a Tetris removes 40. Steady state needs exactly 7 Tetrises per 10 bags (280 cells), so only 7 of every 10 I pieces may clear; the other 3 must be buried in the stack without completing any row. The cycle length of any periodic Tetris-only scheme is a multiple of 10 bags (70 pieces), versus 5 bags when smaller clears are allowed. The wiki's non-PC loop (6 Tetrises + 4 Singles per 10 bags) is exactly one Tetris short of this.
- Checkerboard parity (mine, standard argument): on an even-width board every full row has equal colours, so line clears never repair colour imbalance; only T pieces change it (by 2 each). One T arrives per bag, so a Tetris-only strategy must alternate T colour classes on average. This is a constraint, not an obstruction; it matches the T-pairing folklore in the forum thread.
- Drought arithmetic (mine): at most 12 non-I pieces = 48 cells between consecutive I pieces, i.e. about 5.3 rows of a 9-wide stack, so a 9-0 stack with a clean well cannot be starved of I pieces. The difficulty is not I supply but keeping the 9-wide stack hole-free against adversarial S/Z/T/O orderings with limited previews, with zero tolerance for a single non-Tetris clear.
- Tetris-only is strictly harder than survival: any clear of 1-3 lines is a loss condition, so standard "skim to fix" recovery is unavailable. Whether hold + k previews suffices is exactly a finite safety-game question (section 6) once a height cap is fixed.
- Rotation system matters little for a clean 9-0 stack (no spins needed), but SRS kicks and soft-drop tucks enlarge the move set and can only help the player.

### Gaps
- No Reddit, tetr.io, four.lol, or knewjade/sfinder material on Tetris-only infinite loops was found; two targeted extended searches returned nothing relevant. Absence of search hits is weak evidence; Discord-based communities are not indexed.
- No source for a named "9-0 stacking loop" with a proof.
- Unknown: minimal previews, whether hold is necessary, minimal height cap. Treat all as open.

## 4. Perfect clear (PC) loops under 7-bag and the tooling

### Takeaway
PC success is computed by exhaustive enumeration over the possible piece queues (for example 840 four-piece prefixes, 5040 full bags) with solution-finder; published rates for the standard opener are well below 100%. Guaranteed PC cycles do exist in the long form (the 5-bag / 20-bag playing-forever loops end in a perfect clear), but I found no source establishing a 100% guaranteed loop of short (4-line) consecutive PCs.

### Cited Findings
- Perfect Clear Opener: holding I through bag 1, "there is a chance of 84.6 % (711/840) to succeed in theory"; with I placed vertically, "61.2 % (514/840)"; the 840 cases are the ordered first 4 pieces of the second bag. Rates conditional on the first piece range from 43.33% to 98.33% — [Hard Drop wiki, Perfect Clear Opener](https://harddrop.com/wiki/Perfect_Clear_Opener)
- The same page says only that "there is a good chance to get another Perfect Clear within the next 2 or 4 lines"; no guarantee is claimed — [Hard Drop wiki, Perfect Clear Opener](https://harddrop.com/wiki/Perfect_Clear_Opener)
- sfinder `percent`: computes "the probability of getting a perfect clear from a specified field"; inputs are a fumen field, `--patterns` ("Determines the queues checked by sfinder"), `--clear-line` (default 4), hold on by default, drop type (softdrop default), kicks default srs; sample output "success = 61.19% (514/840)" with "Searching pattern size ( no dup. ) = 840"; it prints failing queues (`--failed-count`) and a per-first-piece success tree (`--tree-depth`) — [sfinder docs (hsterts)](https://hsterts.github.io/h-docs/sfinder/percent); official docs at [solution-finder.readthedocs.io](https://solution-finder.readthedocs.io/en/latest/)
- One wiki opener is listed with a "97.94% (4936/5040)" PC rate over all 5040 bag orders (search snippet; the specific setup was not verified) — [Hard Drop wiki, Perfect Clear Setups](https://harddrop.com/wiki/Perfect_Clear_Setups)
- Community loop documents claim setups with "100% chance to PC" at specific points and loops guaranteeing "1 PC every 28L" (search snippet only; document could not be fetched) — [community Google Doc](https://docs.google.com/document/d/1JZ-Prc5PvYNUkFnfRuFsfhxWxP0hXKujsvf7b3cSLGo/export?format=pdf)
- QM's 5-bag loop is described as the minimum-length playing-forever loop ending in a perfect clear, guaranteed with Hold and 4 previews — [tetris.wiki, Playing forever](https://tetris.wiki/Playing_forever)

### Inferences
- The sfinder framing is: fix a field, enumerate every queue consistent with the bag pattern, and for each queue decide by search whether some placement order (with hold) achieves the goal. "Success %" is the fraction of queues with full-knowledge solutions. That is an offline, per-queue quantifier order (for all queues, exists a solution knowing the queue). A provable bot needs the stronger online order: a single strategy that works given only the visible previews. sfinder percentages are therefore upper bounds on what an online strategy can guarantee.
- The same exhaustive-over-permutations method transfers directly to Tetris-only: replace "field empty" by "field returns to a canonical set of shapes with only Tetris clears" and enumerate over bag orders and seam states.
- "PC looping is not guaranteed" for short PCs is consistent with the sub-100% opener rates but is not something I can cite as a proven statement.

### Gaps
- No primary knewjade source was read (GitHub page not fetched); the description comes from third-party docs.
- No citable exhaustive result on the maximum achievable consecutive 4-line PC probability, nor a proof that it is below 100%. Community figures circulate but I did not find a source to verify.

## 5. Complexity results and their relevance

### Takeaway
Offline Tetris (known finite sequence, arbitrary starting board) is NP-complete and inapproximable, even on 8-column boards, even with one piece type, and even when the sequence is 7-bag-legal. These are worst-case results about crafted initial boards; they do not make solving the online 10-wide safety game from an empty board infeasible, since a constant-size board is polynomial in sequence length.

### Cited Findings
- Demaine, Hohenberger, Liben-Nowell define the offline version (finite known sequence) and prove NP-completeness of maximising rows cleared, pieces placed, Tetrises, or minimising max height; rows cleared / pieces survived are inapproximable within p^(1-eps), and height within 2-eps — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Their rationale: "it is only easier to play Tetris with complete knowledge of the future, so the difficulty of playing the offline version suggests the difficulty of playing the online version"; and "a relatively simple dynamic program solves the case of a constant-size gameboard in time polynomial in the number of pieces" — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Their reduction needs "a complicated initial gameboard"; complexity from an empty board is listed as "A major open question", as is online play with uniformly random pieces — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Asif et al. (JIP 2020): survival and clearing remain NP-complete with only 8 columns or only 4 rows; 2-column and 1-row Tetris are polynomial; 3-7 columns with tetrominoes remain open — [arXiv 2009.14336](https://arxiv.org/abs/2009.14336)
- MIT Hardness Group (FUN 2026, arXiv March 2026): clearing and survival under SRS are NP-hard with a single tetromino type (any except O), disproving a long-standing conjecture about I-only Tetris for SRS; Theorem 14: clearing with SRS is NP-hard even if the sequence must be generable by the 7-bag randomizer, also with hold or permutation allowed, extending to 7k-bag — [arXiv 2603.09958](https://arxiv.org/abs/2603.09958); [LIPIcs FUN 2026](https://drops.dagstuhl.de/storage/00lipics/lipics-vol366-fun2026/html/LIPIcs.FUN.2026.32/LIPIcs.FUN.2026.32.html)
- That paper studies finite sequences and leaves the complexity of infinite sequences open — [LIPIcs FUN 2026](https://drops.dagstuhl.de/storage/00lipics/lipics-vol366-fun2026/html/LIPIcs.FUN.2026.32/LIPIcs.FUN.2026.32.html)

### Inferences
- NP-hardness is in the number of pieces with board size growing or with adversarial initial boards. For a fixed 10 x H board the game graph is finite; hardness shows up as a large constant (2^(10H) boards), not as an asymptotic barrier.
- The 7-bag NP-hardness result tells us that "is this given messy board recoverable with these bag-legal pieces" is hard in general, which argues for a bot that never leaves a small, verified set of clean stack shapes instead of searching arbitrary boards.

### Gaps
- No complexity result found for the online/adversarial (game) version under bag constraints, or for the Tetris-only objective.

## 6. Formalisation as an adversarial game; prior exact solutions

### Takeaway
The natural model is a two-player safety game on a finite graph: the bot picks placements, the adversary picks each newly revealed piece subject to bag constraints, and the bot wins if it never tops out and never makes a 1-3 line clear. Prior exact solutions of adversarial Tetris exist only for one-line reachability goals against an unconstrained adversary (qntm for widths 4-8, a3nm for width 10), not for infinite survival and not for 7-bag.

### Cited Findings
- qntm solved by brute-force minimax whether an adversary choosing every piece can prevent the player from ever making one line (HATETRIS-style rules): AI wins on odd widths (endless O) and at low heights; player wins at width 4 from height 5, width 6 from height 6, width 8 from height 7; width 10 was left unsolved ("disappointed not to have been able to solve Tetris for width 10") — [qntm, Solving Tetris in C](https://qntm.org/tetris)
- a3nm (April 2022) solved width 10 under a restricted move set ("only rotate and then drop pieces vertically", no previews required): the player can always complete one of the bottom 6 rows, needing at most 13 pieces, while the adversary can deny the bottom 5 rows — [a3nm, Can you be sure to clear a line at Tetris?](https://a3nm.net/blog/adversarial_tetris.html)
- a3nm's method: minimax with memoisation; state compressed to ten 4-bit column heights plus a 16-bit mask of "sacrificed" rows in a 64-bit integer; about 18 billion possible states, roughly 2 billion explored (750 million with pruning); about 1 hour and 20-30 GB RAM for existence; the winning strategy was minimised to a 5,250-state automaton (one move per piece type per state) checked by an independent `verify.cpp` — [a3nm blog](https://a3nm.net/blog/adversarial_tetris.html)
- a3nm lists as open whether the player can guarantee clearing two or more lines at once, noting "Only O-pieces prevent scoring three or four lines at once" against a free adversary, and stresses the result is about one line, not indefinite play — [a3nm blog](https://a3nm.net/blog/adversarial_tetris.html)
- Adversary-in-reaction model in the literature: Brzustowski's machine chooses "the next piece (following the lookahead piece) in reaction to the player's moves" — [arXiv cs/0210020](https://arxiv.org/pdf/cs/0210020)
- Gehnen-Venier explicitly pose the open direction: guideline games with "a 7-bag randomizer, three pieces of lookahead, and one piece of hold" have a loss-avoiding strategy, and "How can the game be restricted such that a preview of one, three, or infinite many pieces starts making a difference?" and whether hold changes competitiveness — [LIPIcs FUN 2024](https://drops.dagstuhl.de/storage/00lipics/lipics-vol291-fun2024/LIPIcs.FUN.2024.16/LIPIcs.FUN.2024.16.pdf)

### Inferences
- Suggested state: (board with height cap H, current piece, hold piece or empty, preview queue of length p, set of pieces still undealt in the bag currently being revealed). The adversary's move is choosing the piece that enters the far end of the preview queue from the undealt set (refilled to all 7 when empty). Randomizer-side information is at most 127 non-empty bag subsets times queue contents; the board dominates the state count.
- Winning condition: safety. Bad states are top-out (exceeding H) and any transition clearing 1, 2, or 3 lines. The bot's winning region is the greatest fixpoint W of: s in W iff for every adversary reveal there exists a placement (or hold) leading into W. Tetris-only infinite play with p previews and hold is possible iff the initial state is in W. A positive answer for cap H is a proof for all taller fields; a negative answer for cap H is only relative to H.
- A full fixpoint over 2^(10H) boards is infeasible directly, but two things make this tractable in the a3nm style: (a) restrict the bot to a canonical family of boards (for example hole-free 9-wide stacks with bounded bumpiness plus an empty well column, stored as column-height profiles modulo cleared rows), compute the fixpoint inside that family; (b) emit the resulting strategy as a finite automaton and verify it with an independent checker that enumerates every adversary reveal. A restricted family that is closed under the strategy is a sound proof of possibility; failure inside a restricted family proves nothing about impossibility.
- An impossibility proof would need either an exhaustive search over all boards up to a height cap or a parity/potential argument in the style of Burgiel, adapted to bag-legal sequences. No such argument is known.
- Because sfinder-style results quantify per queue with full knowledge, they cannot be reused directly as game solutions; they are useful as fast oracles for pruning (if no offline solution exists for a queue, no online one does).
- Narrow-board warm-ups (width 4, 6, 8 with a reduced bag) are cheap ways to test the pipeline, but parity behaviour differs by width mod 4 (see section 1), so conclusions will not transfer automatically to width 10.

### Gaps
- No literature found that solves an infinite-survival (safety) game for Tetris with a bag-constrained adversary, on any board width, with or without the Tetris-only restriction. qntm and a3nm solve reachability of one line against an unconstrained adversary under simplified movement.
- No source uses the "safety game" / model-checking vocabulary for Tetris; the framing above is my own synthesis.
- Rovatsou and Lagoudakis, "Minimax Search and Reinforcement Learning for Adversarial Tetris" surfaced in search but was not read; it appears to be heuristic, not exact.
