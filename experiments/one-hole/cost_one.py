"""Count allocations separately from the instructions:u measurements."""
from pathlib import Path
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
src, dst = map(Path, sys.argv[1:])
dst.mkdir()
for f in [*src.glob("*.hpp"), src/"main.cpp", src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path = dst/"kernel.hpp"
code = path.read_text()


def before(marker, extra):
    global code
    if code.count(marker) != 1:
        raise ValueError(marker)
    code = code.replace(marker, extra+marker)


before("    uint64_t single_roots=0;", """
    uint64_t all_nodes=0,hole_nodes=0,hole_visits=0,hole_apps=0,hole_bounds=0;
    struct HoleTally {
        Kernel& k;
        size_t start;
        ~HoleTally() { k.hole_nodes+=k.terms.size()-start; }
    };
""")
before("            ++single_roots;", "            HoleTally tally{*this,terms.size()};\n")
before("        if (e.loose!=cutoff+1) return open", """        ++hole_visits;
        hole_bounds+=e.op==Op::Bound;
        hole_apps+=e.op==Op::App;
""")
before("        terms.resize(saved.terms);", "        all_nodes+=terms.size()-saved.terms;\n")
before('        std::cerr<<"single="', r'''        std::cerr<<"cost "<<all_nodes<<" "<<hole_nodes<<" "<<hole_visits<<" "<<hole_apps<<" "<<hole_bounds<<"\n";
''')
path.write_text(code)
