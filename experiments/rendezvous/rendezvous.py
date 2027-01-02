"""Build a private source copy. The unmodified checker remains the retry path."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
src, dst, mode = sys.argv[1:]
if mode not in ("paired","direct","together"):
    raise ValueError(mode)
src,dst = Path(src), Path(dst)
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path=dst/"kernel.hpp"
text=path.read_text()
def before(marker,code):
    global text
    if text.count(marker)!=1:
        raise ValueError(marker)
    text=text.replace(marker,code+marker)

before("    bool compare_uncached(Id a, Id b, unsigned depth, bool proofs, bool delta) {",
       Path(__file__).with_name("meet.inc").read_text()+"\n")
before('        std::cerr<<"groups="',r'''        std::cerr << "meet trials=" << meet_trials << " steps=" << meet_steps
                  << " exact=" << meet_exact << " aligned=" << meet_spines
                  << " direct=" << meet_direct << " direct_ok=" << meet_direct_ok << "\n";
''')
if mode!="direct":
    before("        if (delta && staged_delta) {", """        if (delta && checking_types && testing_body && batch_binders &&
            batch_checked_application && !framed && terms[a].op == Op::App && terms[b].op == Op::App) {
            Id left = a, right = b;
            if (meet_constants(left,right,depth+1,proofs)) return true;
            if (spine_expired) return false;
            // A stalled pair may contain useful reductions, but the original
            // cache keys are preferable when completing full normalization.
        }
""")
if mode!="paired":
    before("                if (!framed && compare(first, second, depth + 1, false, false)) return;", """                if (first == second && !spine_expired) return;
                if (testing_body && batch_binders && batch_checked_application &&
                    !framed && !in_deferred_body && !spine_expired && !spine_fuel_floor &&
                    terms[first].op==Op::App && terms[second].op==Op::App &&
                    terms[terms[first].c].op==Op::Const && terms[terms[second].c].op==Op::Const) {
                    // Start at the strong comparison. If it cannot prove the
                    // conversion, the ordinary two-stage path is still available.
                    struct Restore {
                        bool& flag;
                        bool saved;
                        ~Restore(){ flag=saved; }
                    } restore{checking_types,checking_types};
                    checking_types=true;
                    ++meet_direct;
                    if (compare(first,second,depth+1,true,true) && !spine_expired) {
                        ++meet_direct_ok;
                        return;
                    }
                }
""")
path.write_text(text)
