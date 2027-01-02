"""Build two closed-hole walkers from the wide sources in separate directories."""
from pathlib import Path
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
source, output, mode = sys.argv[1:]
if mode not in ("linear", "forks"):
    raise ValueError(mode)
src, dst = Path(source), Path(output)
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


walker = Path(__file__).with_name("single.inc").read_text()
before("    Id open_at(OpenSite site, Id id, Id replacement,",
       walker.replace("FORK_SETTING", str(mode == "forks").lower())+"\n")
before("        if (!measure_open_sites) return open(id, replacement, 0, depth);", """
        if (in_declaration && testing_body && batch_binders && batch_checked_application &&
            !iterative_open && !iterative_substitution && !in_deferred_body &&
            !spine_expired && memoize_open && prune_substitution && !measure_open_sites &&
            terms[id].loose==1 && !terms[replacement].loose) {
            ++single_roots;
            return fill_hole<true>(id,replacement,0,depth);
        }
""")
before('        std::cerr<<"groups="', '        std::cerr<<"single="<<single_roots<<"\\n";\n')
path.write_text(code)
