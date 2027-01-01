"""Summarize per-allocation observations from use.patch on Linux."""

import argparse
import collections
from pathlib import Path
import sys


BUILT, SUB, DIRECT, HEAD, PAIR, DEEP, TYPE, KEY, CHILD, READ, BOTH = (
    1 << n for n in range(11)
)


def bucket(m):
    for flag, label in (
        (DEEP | BOTH, "comparison"),
        (PAIR, "pair_only"),
        (TYPE, "typing"),
        (DIRECT, "other_read"),
        (HEAD, "head"),
        (SUB, "substitution"),
        (BUILT, "construction"),
        (KEY | CHILD, "only_keys"),
    ):
        if m & flag:
            return label
    if m:
        raise ValueError(f"unclassified mask {m}")
    return "unobserved"


def observations(path):
    finished = False
    seen = set()
    for line in path.read_text().splitlines():
        if line.startswith("lines="):
            finished = True
        if not line.startswith("term_use "):
            continue
        _, caller, maker, mask, count = line.split()
        key = caller, maker, int(mask)
        if key in seen or not 0 <= key[-1] < 2048 or int(count) <= 0:
            raise ValueError(f"invalid or duplicate entry in {path}: {line}")
        seen.add(key)
        yield caller, maker, int(mask), int(count)
    if not finished or not seen:
        raise ValueError(f"incomplete usage log {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", type=Path, nargs="+")
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run on Linux.")
    if len({p.resolve() for p in args.logs}) != len(args.logs):
        parser.error("duplicate log")
    counts = collections.defaultdict(collections.Counter)
    cross = collections.defaultdict(collections.Counter)
    for path in args.logs:
        for caller, maker, mask, n in observations(path):
            cross[caller, maker][mask] += n
            for label in ("all", "caller/" + caller, "maker/" + maker, "input/" + path.name):
                counts[label][mask] += n
    for label, masks in sorted(counts.items()):
        total = sum(masks.values())
        print(label, f"{total:,}")
        unique = collections.Counter()
        for m, n in masks.items():
            unique[bucket(m)] += n
        if sum(unique.values()) != total:
            raise ValueError("bad partition")
        for name, n in sorted(unique.items()):
            print("  exclusive", name, f"{n:,}", f"{100*n/total:.3f}%")
        for name, match in (
            ("whnf", lambda m: m & HEAD),
            ("compare", lambda m: m & PAIR),
            ("uncached", lambda m: m & DEEP),
            ("app_both", lambda m: m & BOTH),
            ("key", lambda m: m & KEY),
            ("child_key", lambda m: m & CHILD),
            ("no_expr_read", lambda m: not m & READ),
            ("no_consumer", lambda m: not m & (DIRECT | HEAD | PAIR | TYPE | BOTH)),
            ("no_consumer_or_key", lambda m: not m & (DIRECT | HEAD | PAIR | TYPE | BOTH | KEY)),
            ("only_build_or_sub_no_keys", lambda m: not m & (DIRECT | HEAD | PAIR | TYPE | BOTH | KEY | CHILD)),
        ):
            n = sum(v for m, v in masks.items() if match(m))
            print("  marginal", name, f"{n:,}", f"{100*n/total:.3f}%")
    rows = []
    for (caller, maker), masks in cross.items():
        no_user = sum(v for m, v in masks.items() if not m & (DIRECT | HEAD | PAIR | TYPE | BOTH))
        no_key = sum(v for m, v in masks.items() if not m & (DIRECT | HEAD | PAIR | TYPE | BOTH | KEY))
        rows.append((no_key, no_user, sum(masks.values()), caller, maker))
    if sum(row[2] for row in rows) != sum(counts["all"].values()):
        raise ValueError("bad cross-tabulation")
    print("caller maker total no_consumer no_consumer_or_key share_of_no_consumer_or_key")
    eligible = sum(row[0] for row in rows)
    for no_key, no_user, n, caller, maker in sorted(rows, reverse=True):
        print(caller, maker, f"{n:,}", f"{no_user:,}", f"{no_key:,}", f"{100*no_key/max(eligible,1):.3f}%")


if __name__ == "__main__":
    main()
