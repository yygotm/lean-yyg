"""Summarize the paired runs and verify diagnostic equivalence on Linux."""
import csv
import json
from pathlib import Path
import re
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
variants = ("wide", "linear", "forks", "orleans")
probes = json.loads((Path(sys.argv[1])/"checks.json").read_text())
if len(probes) != 51 or set(probes.values()) != {0, 1, 2}:
    raise ValueError("probe coverage")
for tag in variants[1:3]:
    if json.loads((Path(tag)/"checks.json").read_text()) != probes:
        raise ValueError(tag)
out = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
out.writerow(("sample tag instructions_u user_s sys_s wall_s rss_KiB change ratio_orleans "
              "roots all_nodes new_in_hole visits apps bounds node_share").split())
for sample in ("short", "middle"):
    rows = {}
    for tag in variants:
        raw = Path(tag+"."+sample).read_text()
        n, = re.findall(r"^(\d+);;instructions:u;", raw, re.M)
        stats, = re.findall(r"^user=([\d.]+) sys=([\d.]+) wall=([\d.]+) rss_kib=(\d+) exit=0$", raw, re.M)
        if not int(n):
            raise ValueError(tag)
        rows[tag] = (int(n), stats)
    for tag, (n, stats) in rows.items():
        details = ["-"]*7
        if tag in ("linear", "forks"):
            diag = (Path(tag+"-diag")/sample).read_text().splitlines()
            perf = Path(tag+"."+sample).read_text().splitlines()
            if [s for s in diag if not s.startswith("cost ")] != perf[:-2]:
                raise ValueError((sample, tag, "diagnostic mismatch"))
            roots, = [int(s.split("=")[1]) for s in diag if s.startswith("single=")]
            cost, = [s for s in diag if s.startswith("cost ")]
            total, new, visits, apps, bounds = map(int, cost.split()[1:])
            if not (0 < new <= total and 0 < roots <= visits and apps+bounds <= visits):
                raise ValueError(cost)
            details = [roots, total, new, visits, apps, bounds, f"{new/total:.3%}"]
        out.writerow([sample, tag, n, *stats, f"{n/rows['wide'][0]-1:+.3%}",
                      f"{n/rows['orleans'][0]:.4f}", *details])
