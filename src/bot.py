#!/usr/bin/env python3
"""Tetris-only bot: 7-bag, hold, previews. Plays from the empty board on a real grid.

  opening  : forced search on the real grid (tucks allowed) into the winning region
  midgame  : any move the solver table marks as winning; ties broken by a stack-shape score

The guarantee does not use the previews at all (the table is for hold + 0 previews).
Previews are only shown, so the same bot is valid for any preview count.

usage: bot.py table_k0.bin [games] [pieces_per_game] [seed] [--show]
"""
import sys, random
from play_check import PIECES, ROWS, WIDTH, Table, drops, clean_heights, bag_stream
from opening import placements, defects, win0, MAX_DEFECT

OPENING_DEPTH = 6


def bag_left(dealt):
    d = len(dealt) % 7
    used = 0
    for p in dealt[len(dealt) - d:]:
        used |= 1 << p
    return 127 & ~used


class Bot:
    def __init__(self, tab):
        self.tab = tab
        self.memo = {}

    # ---- opening: forced win into the table's region, bag-adversarial ----
    def forced(self, grid, hold, dealt, depth):
        cur = dealt[-1]
        R = bag_left(dealt)
        key = (grid, hold, cur, R)
        m = self.memo.get(key)
        if m and m[0] >= depth:
            return m[1]
        if win0(self.tab, grid, hold, cur, R):
            self.memo[key] = (99, True); return True
        if depth == 0:
            return False
        res = self.opening_move(grid, hold, dealt, depth) is not None
        self.memo[key] = (99 if res else depth, res)
        return res

    def opening_move(self, grid, hold, dealt, depth):
        cur = dealt[-1]
        R = bag_left(dealt)
        for place, keep in ((cur, hold), (hold, cur)):
            for g, cells in placements(grid, PIECES[place]):
                d = defects(g)
                if d is None or d > MAX_DEFECT or max(y for x, y in cells) > 6:
                    continue
                if all(self.forced(g, keep, dealt + (r,), depth - 1) for r in range(7) if R >> r & 1):
                    return g, 0, keep
            if cur == hold:
                break
        return None

    # ---- midgame: table lookup ----
    def table_move(self, grid, hold, dealt):
        cur = dealt[-1]
        R = bag_left(dealt)
        best = None
        for place, keep in ((cur, hold), (hold, cur)):
            for g, n in drops(grid, PIECES[place]):
                if n not in (0, 4):
                    continue
                hs = clean_heights(g)
                if hs is None or not self.tab.bit(hs, keep, [], R):
                    continue
                score = (max(hs), sum(abs(a - b) for a, b in zip(hs, hs[1:])))
                if best is None or score < best[0]:
                    best = (score, (g, n, keep))
        return best[1] if best else None

    def move(self, grid, hold, dealt):
        """returns (new_grid, lines_cleared, new_hold); raises if the guarantee is broken."""
        cur = dealt[-1]
        if win0(self.tab, grid, hold, cur, bag_left(dealt)):
            mv = self.table_move(grid, hold, dealt)
        else:
            mv = None
            for depth in range(1, OPENING_DEPTH + 1):
                mv = self.opening_move(grid, hold, dealt, depth)
                if mv:
                    break
        if mv is None:
            raise RuntimeError("no winning move -- guarantee broken")
        return mv


def show(grid, hold, queue):
    top = max([i for i, r in enumerate(grid) if r] + [3]) + 1
    for r in range(top, -1, -1):
        print("|" + "".join("#" if (grid[r] >> c) & 1 else "." for c in range(WIDTH)) + "|")
    print("+" + "-" * WIDTH + f"+ hold={PIECES[hold]} next={''.join(PIECES[p] for p in queue)}")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    tab = Table(args[0])
    games = int(args[1]) if len(args) > 1 else 20
    per = int(args[2]) if len(args) > 2 else 2000
    seed = int(args[3]) if len(args) > 3 else 1
    verbose = "--show" in sys.argv
    PREVIEWS = 5
    bot = Bot(tab)
    rng = random.Random(seed)
    tot = dict(pieces=0, tetrises=0, other_clears=0, max_h=0, opening_moves=0)
    for gi in range(games):
        stream = bag_stream(rng)
        grid = tuple([0] * ROWS)
        hold = next(stream)                    # first action: hold the first piece
        dealt = (hold, next(stream))           # stream as the bot's guarantee sees it (no previews)
        queue = [next(stream) for _ in range(PREVIEWS)]
        for _ in range(per):
            in_region = win0(tab, grid, hold, dealt[-1], bag_left(dealt))
            g, n, hold = bot.move(grid, hold, dealt)
            # physical line-clear check for opening moves too
            full = (1 << WIDTH) - 1
            kept = [r for r in g if r != full]
            n_real = len(g) - len(kept) + n
            grid = tuple(kept + [0] * (len(g) - len(kept)))
            tot["pieces"] += 1
            tot["opening_moves"] += (not in_region)
            if n_real == 4:
                tot["tetrises"] += 1
            elif n_real:
                tot["other_clears"] += 1
            tot["max_h"] = max(tot["max_h"], max([i + 1 for i, r in enumerate(grid) if r] + [0]))
            queue.append(next(stream))
            dealt = dealt + (queue.pop(0),)
            if len(dealt) > 28:
                dealt = dealt[len(dealt) - 14 - len(dealt) % 7:]
            if verbose and gi == 0 and tot["pieces"] <= 40:
                show(grid, hold, [dealt[-1]] + queue)
    print(tot)
    lines = 4 * tot["tetrises"]
    print(f"{games} games from the empty board, {tot['pieces']} pieces: {tot['tetrises']} Tetrises, "
          f"{tot['other_clears']} other clears, tetris rate "
          f"{'100%' if tot['other_clears'] == 0 and lines else 'n/a'}, tallest stack {tot['max_h']}")


if __name__ == "__main__":
    main()
