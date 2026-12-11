#!/usr/bin/env python3
"""Convert the opening tree (JSON from opening_tree.py) to the text form the encoder reads.
One line per position: hold cur R keep n rows... m rows_after...
(pieces I O T S Z J L = 0..6, R = bag mask, rows bottom-up, bit x = column x)
usage: opening_txt.py opening_tree.json opening.txt"""
import sys, json
P = "IOTSZJL"
with open(sys.argv[2], "w") as f:
    for e in json.load(open(sys.argv[1])):
        f.write(" ".join(map(str, [P.index(e["hold"]), P.index(e["cur"]), e["bag"], P.index(e["keep"]),
                                    len(e["grid"]), *e["grid"], len(e["after"]), *e["after"]])) + "\n")
