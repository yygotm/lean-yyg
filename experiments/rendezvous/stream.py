"""Generate a two-sided evaluator from the same reduction rules as the control."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst=map(Path,sys.argv[1:])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path=dst/"kernel.hpp"
text=path.read_text()
start=text.index("            if (profiling && depth >= max_depth - 32",text.index('    Id whnf_uncached('))
end=text.index("        } while (true);",start)
body=text[start:end]
if (body.count("continue;")!=8 or not body.endswith("            id = result;\n") or
    any(word in body for word in ["while (","for (","path->","first ="])):
    raise ValueError("review the updated WHNF loop before extracting a turn")
code=Path(__file__).with_name("stream.inc").read_text().replace(
    "// AYU_SINGLE_TURN",body.replace("continue;","return suspend(id);"))
def before(marker,insert):
    global text
    if text.count(marker)!=1:
        raise ValueError(marker)
    text=text.replace(marker,insert+marker)

before("    bool compare_uncached(Id a, Id b, unsigned depth, bool proofs, bool delta) {",code+"\n")
before("        if (delta && staged_delta) {","""        if (delta && checking_types && testing_body && batch_binders &&
            batch_checked_application && !framed && !staged_delta &&
            !lazy_delta && !extended_lazy_delta && !ranked_lazy_delta &&
            !hold_blocked_arithmetic && !spine_expired) {
            if (paired_normalize(a,b,depth+1,proofs)) return true;
            if (spine_expired) return false;
        }
""")
before('        std::cerr<<"groups="',r'''        std::cerr << "meet trials=" << stream_pairs << " steps=" << stream_turns
                  << " exact=" << stream_exact << " aligned=" << stream_aligned << "\n";
''')
path.write_text(text)
