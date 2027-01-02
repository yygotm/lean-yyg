"""Index parent applications by one scratch child, with exact ordered validation."""
from pathlib import Path
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
src, dst = map(Path,sys.argv[1:3])
if sys.argv[3] not in ("first","latest"):
    raise ValueError(sys.argv[3])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path = dst/"kernel.hpp"
code = path.read_text()


def before(marker, extra):
    global code
    if code.count(marker) != 1:
        raise ValueError(marker)
    code = code.replace(marker, extra+marker)


before("            std::fill(app_keys.begin()", "            std::fill(parents.begin(),parents.end(),AppKey{});\n")
before("    Id keyed_application(Id a,Id b) {", """
    // source_terms is constant within this generation. Outliers use the
    // ordinary pair table. No scratch access before matching epoch and pair.
    std::vector<AppKey> parents=std::vector<AppKey>(1u<<16);
    uint64_t parent_queries=0,parent_hits=0;
""")
pick = ("local_a ? a : b" if sys.argv[3]=="first"
        else "local_a && (!local_b || a>b) ? a : b")
before("        auto& slot=app_keys[(pair*", """
        const bool local_a=!durable(a),local_b=!durable(b);
        if (local_a || local_b) {
            const Id index=(PICK)-source_terms;
            if (index<parents.size()) {
                ++parent_queries;
                auto& link=parents[index];
                if (link.epoch==epoch && link.pair==pair) {
#ifdef VERIFY_PARENT
                    if (link.term>=terms.size() || terms[link.term].op!=Op::App ||
                        terms[link.term].a!=a || terms[link.term].b!=b) std::abort();
#endif
                    ++parent_hits;
                    ++reused_temporary;
                    return link.term;
                }
                const auto left=terms[a],right=terms[b];
                const Id id=static_cast<Id>(terms.size());
                terms.emplace_back(Op::App,std::max<Id>(left.loose,right.loose),
                                   left.polymorphic||right.polymorphic,a,b,left.op==Op::App ? left.c:a);
                link={pair,epoch,id};
                return id;
            }
        }
""".replace("PICK",pick))
before('        std::cerr<<"groups="',
       '        std::cerr<<"parents="<<parent_queries<<" hits="<<parent_hits<<"\\n";\n')
path.write_text(code)
