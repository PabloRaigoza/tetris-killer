#!/usr/bin/env python3
"""Opening book: from the EMPTY board, reach the hold-only winning region.

The clean-stack model cannot start from an empty board when the first two pieces
are S and Z (either one leaves a gap on a flat floor). Here we search the real
cell grid, including tucks (sliding a piece sideways under an overhang), for a
short forced line into a state the K=0 table marks as winning.

Everything the bot needs is visible: the placements for a prefix x1..xL use only
x1..xL, and with 5 previews the bot sees x1..x6 (and can deduce x7) before its
first move. So no adversary choice happens inside the opening, and the book is a
plain existence search per first-bag prefix.

Moves allowed here (a subset of real SRS play, so the result is sound):
  rotate only in open air above the stack, then any left/right/down steps.

usage: opening.py table_k0.bin [out.json]
"""
import sys, json, itertools
from play_check import ROT, PIECES, WIDTH, ROWS, Table, drops, clean_heights

MAXLEN = 7       # longest prefix tried (uses pieces of the first bag only)
MAX_DEFECT = 2   # covered empty cells tolerated mid-opening


def placements(grid, piece):
    """All lock positions reachable by rotating in open air, then left/right/down.
    yields (new_grid, cells) -- never with a line clear (caller checks)."""
    top = ROWS - 4
    seen_final = set()
    for ri, cells in enumerate(ROT[piece]):
        w = max(x for x, y in cells) + 1
        def fits(x0, y0):
            return all(0 <= x0 + x < WIDTH and y0 + y >= 0 and not (grid[y0 + y] >> (x0 + x)) & 1
                       for x, y in cells)
        frontier = [(x0, top) for x0 in range(WIDTH - w + 1) if fits(x0, top)]
        seen = set(frontier)
        while frontier:
            x0, y0 = frontier.pop()
            for nx, ny in ((x0 - 1, y0), (x0 + 1, y0), (x0, y0 - 1)):
                if (nx, ny) not in seen and fits(nx, ny):
                    seen.add((nx, ny)); frontier.append((nx, ny))
            if not fits(x0, y0 - 1):
                abs_cells = tuple(sorted((x0 + x, y0 + y) for x, y in cells))
                if abs_cells in seen_final:
                    continue
                seen_final.add(abs_cells)
                g = list(grid)
                for x, y in abs_cells:
                    g[y] |= 1 << x
                yield tuple(g), abs_cells


def defects(grid):
    """number of empty cells below a filled cell in columns 0..8; None if the well is touched
    or a row is complete."""
    full = (1 << WIDTH) - 1
    n = 0
    for r in range(ROWS):
        if grid[r] == full or (grid[r] >> 9) & 1:
            return None
    for c in range(9):
        seen = False
        for r in range(ROWS - 1, -1, -1):
            if (grid[r] >> c) & 1:
                seen = True
            elif seen:
                n += 1
    return n


def win0(tab, grid, a, b, R):
    """Is (grid, pieces {a,b} in hand, bag R) winning for the K=0 strategy?"""
    if clean_heights(grid) is None:
        return False
    for place, keep in ((a, b), (b, a)):
        for g, n in drops(grid, PIECES[place]):
            if n not in (0, 4):
                continue
            hs = clean_heights(g)
            if hs is not None and tab.bit(hs, keep, [], R):
                return True
    return False


def solve_prefix(tab, prefix):
    """prefix: tuple of piece indices x1..xL (L>=2). Returns list of placements or None."""
    L = len(prefix)
    used = 0
    for p in prefix:
        used |= 1 << p
    R = (127 & ~used) or 127
    target_placed = L - 2
    dead = set()

    def rec(grid, hold, i, placed):
        # in hand: hold and prefix[i]
        cur = prefix[i]
        if placed == target_placed:
            return [] if win0(tab, grid, hold, cur, R) else None
        key = (grid, hold, i)
        if key in dead:
            return None
        for place, keep in ((cur, hold), (hold, cur)):
            for g, cells in placements(grid, PIECES[place]):
                d = defects(g)
                if d is None or d > MAX_DEFECT:
                    continue
                if max(y for x, y in cells) > 6:
                    continue
                r = rec(g, keep, i + 1, placed + 1)
                if r is not None:
                    return [(PIECES[place], cells)] + r
            if cur == hold:
                break
        dead.add(key)
        return None

    return rec(tuple([0] * ROWS), prefix[0], 1, 0)


def main():
    tab = Table(sys.argv[1])
    assert tab.K == 0
    out = sys.argv[2] if len(sys.argv) > 2 else None
    book = {}
    pending = [p for p in itertools.permutations(range(7), 2)]
    for L in range(2, MAXLEN + 1):
        nxt = []
        solved = 0
        for pre in pending:
            line = solve_prefix(tab, pre)
            if line is not None:
                book["".join(PIECES[p] for p in pre)] = line
                solved += 1
            else:
                nxt += [pre + (p,) for p in range(7) if p not in pre]
        # share of the 5040 first-bag orders covered by prefixes solved at this length
        import math
        cover = sum(math.factorial(7 - len(k)) for k in book) / 5040
        print(f"prefix length {L}: tried {len(pending)}, solved {solved}, "
              f"first-bag orders covered {cover:.4%}", flush=True)
        pending = nxt
        if not pending:
            break
    if pending and len(pending[0]) > MAXLEN:
        print("UNSOLVED first-bag orders:", ["".join(PIECES[p] for p in pre) for pre in pending][:50])
    else:
        print("ALL 5040 first-bag orders reach the hold-only winning region")
    if out:
        json.dump(book, open(out, "w"))
        print("book written to", out, "entries", len(book))


if __name__ == "__main__":
    main()
