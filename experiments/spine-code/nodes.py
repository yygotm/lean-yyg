"""Count materialized nodes in an independent diagnostic build."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst=map(Path,sys.argv[1:])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path=dst/"kernel.hpp"
code=path.read_text()
def before(marker,extra):
    global code
    if code.count(marker)!=1:
        raise ValueError(marker)
    code=code.replace(marker,extra+marker)
before("    Id execute_plan(const Plan& p,", "    uint64_t nodes=0, from_plan=0;\n")
before("        auto& old=previous[(p.term*2654435761u)>>18];", "        const auto enter=terms.size();\n")
before("        return registers[first_out+p.length-1];","        from_plan+=terms.size()-enter;\n")
before("        terms.resize(saved.terms);","        nodes+=terms.size()-saved.terms;\n")
before('        std::cerr<<"groups="',r'''        std::cerr<<"nodes="<<nodes<<" from_plan="<<from_plan<<"\n";
''')
path.write_text(code)
