"""Read the default, single-event Callgrind 3.26 profiles from this experiment."""
import re
import sys
from collections import Counter
from pathlib import Path

ENTRY = ('arena::Kernel::check(arena::Decl)',
         'arena::Export::inductive(unsigned int)',
         'arena::Export::quotient(unsigned int)')

def summarize(path):
    lines = path.read_text().splitlines()
    assert lines.count('events: Ir') == 1
    names = {}
    for line in lines:
        match = re.match(r'c?fn=\((\d+)\) (.*)', line)
        if match:
            names[match[1]] = match[2]
    calls, own = Counter(), Counter()
    for i, line in enumerate(lines):
        if line.startswith('totals:'):
            total = int(line.split()[1])
        match = re.match(r'(c?)fn=\((\d+)\)', line)
        if match:
            if match[1]:
                callee = names[match[2]]
            else:
                caller = names[match[2]]
        if re.match(r'^[0-9+*-]', line):
            cost = int(line.split()[1])
            if lines[i-1].startswith('calls='):
                if callee in ENTRY:
                    calls[callee] += cost
            else:
                own[caller] += cost
    assert sum(own.values()) == total and set(calls) == set(ENTRY)
    print(path.name, total)
    for name in ENTRY:
        print(name, calls[name])
    print('other', total-sum(calls.values()))
    for name, weight in own.most_common(6):
        print('self', weight, round(100*weight/total, 2), name)

if __name__ == '__main__':
    for arg in sys.argv[1:]:
        summarize(Path(arg))
