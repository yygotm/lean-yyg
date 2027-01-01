"""Validate and summarize one or more logs from body-census.patch."""

import argparse
from pathlib import Path
import sys


def require(ok, description):
    if not ok:
        raise ValueError(description)


def percentage(n, d):
    return f"{100*n/d:.2f}%" if d else "n/a"


def summarize(path):
    tables = {name: {} for name in ("site", "reason", "subtree", "bin", "impact", "size_part")}
    single = {}
    top = []
    with path.open() as stream:
        for line in stream:
            if not line.strip():
                continue
            kind, *fields = line.split()
            if kind in tables:
                key = fields[0]
                require(key not in tables[kind], f"duplicate {kind} {key}")
                tables[kind][key] = tuple(map(int, fields[1:]))
            elif kind in ("apps", "batch"):
                require(kind not in single, f"duplicate {kind}")
                single[kind] = tuple(map(int, fields))
            elif kind == "body":
                site = fields[0]
                node, epoch, work, calls, changed, same, other, high, depth, fuel, occupied = map(int, fields[1:])
                require(calls == 1 + changed + same + other, "argument counts disagree")
                require(depth + fuel + occupied <= work and high <= work, "inconsistent work")
                require(not top or top[-1][3] >= work, "unsorted bodies")
                top.append((site, node, epoch, work, calls, changed, same, other, high))

    work, queries, hits, collisions, skipped = single["batch"]
    sites, bins = tables["site"], tables["bin"]
    require(len(sites) == 10 and len(bins) == 7, "missing rows")
    require(len(tables["reason"]) == 12 and len(tables["subtree"]) == 3, "missing breakdown")
    for name, row in sites.items():
        require(row[0] + sum(row[5:8]) == row[1], f"argument count for {name}")
    calls = sum(row[1] for row in sites.values())
    keys = sum(row[0] for row in sites.values())
    require(len(top) == min(keys, 10000), "truncated top list")
    require(sum(row[2] for row in sites.values()) == work, "unattributed work")
    require(tuple(map(sum, zip(*bins.values()))) == (calls, work, queries, hits, collisions),
            "size bins disagree")
    require(tuple(map(sum, zip(*tables["subtree"].values())))[:3] == (queries, hits, collisions),
            "subtree cache totals disagree")
    direct = [row for name, row in sites.items() if name not in {"scoped", "fused-type", "fused-beta"}]
    require(tuple(map(sum, zip(*tables["reason"].values()))) ==
            (sum(r[1] for r in direct), sum(r[2] for r in direct)), "cache miss reasons disagree")
    attempts, misses, probes, found = single["apps"]
    require(attempts >= misses >= probes >= found, "application counters disagree")
    impacts = tables["impact"]
    if impacts:
        require(impacts.keys() == sites.keys(), "impact sites disagree")
        for name, (walks, eligible, independent) in impacts.items():
            require(0 <= walks <= sites[name][5] and 0 <= independent <= eligible <= sites[name][2],
                    f"inconsistent dependency counts for {name}")
            require(walks or not eligible, f"work without a walk for {name}")
        changed_calls, affected_work, free_work = map(sum, zip(*impacts.values()))
    sizes = tables["size_part"]
    if sizes:
        require(impacts and sizes.keys() == set("0123456"), "missing subtree size bins or impacts")
        bounds = (0, 1, 2, 4, 8, 24, 96)
        for i, lower in enumerate(bounds):
            count, steps, at_cache, complete = sizes[str(i)]
            require(count >= 0 and 0 <= at_cache <= steps and 0 <= complete <= steps,
                    f"inconsistent subtree counts in bin {i}")
            upper = bounds[i+1]-1 if i+1 < len(bounds) else work
            require(lower*count <= steps <= upper*count, f"size outside bin {i}")
        require(sum(row[1] for row in sizes.values()) == free_work, "subtree work disagrees with impacts")
        large = sizes["5"][1] + sizes["6"][1]
        recorded = sizes["5"][2] + sizes["6"][2]
    print(f"{path.name}  {keys:,} keys, {calls:,} walks, {work:,} steps, {skipped:,} root hits")
    if impacts:
        print(f"impact {changed_calls:,} walks, {free_work:,}/{affected_work:,} independent steps "
              f"({percentage(free_work, affected_work)} of eligible, {percentage(free_work, work)} of batch)")
    if sizes:
        print(f"size >=24 steps {large:,} ({percentage(large, free_work)} of independent), "
              f"past cache threshold {recorded:,} ({percentage(recorded, work)} of batch)")
    print("top", *(f"{n}={percentage(sum(t[3] for t in top[:n]), work)}" for n in (1, 10, 100, 1000, 10000)))
    print("sites", *(f"{site}={percentage(row[2], work)}" for site, row in
                     sorted(sites.items(), key=lambda x: -x[1][2]) if row[2]))
    print(f"app-index {found:,}/{probes:,} ({percentage(found, probes)}), "
          f"probes per construction {percentage(probes, attempts)}")
    small, small_hits, _, _ = tables["subtree"]["0"]
    print(f"batch hits {percentage(hits, queries)}, collisions {percentage(collisions, queries)}, "
          f"small App hits {percentage(small_hits, small)}")
    for site, node, epoch, steps, visits, changed, same, other, high in top[:3]:
        print(f"  {site} id={node} generation={epoch} steps={steps:,} walks={visits:,} "
              f"changed={changed:,} same={same:,} new_epoch={other:,} max={high:,}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("logs", nargs="+", type=Path)
    args = parser.parse_args()
    if sys.platform != "linux":
        parser.error("Run on Linux.")
    for path in args.logs:
        summarize(path)
