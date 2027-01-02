"""Lower adjacent applications to a two-argument bytecode in a private copy."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
source,output,mode=sys.argv[1:]
if mode not in ("packed","joint","online"):
    raise ValueError(mode)
src,dst=Path(source),Path(output)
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

impl=Path(__file__).with_name("pair.inc").read_text()
if mode=="joint":
    impl+=Path(__file__).with_name("joint.inc").read_text()
    before("            temporary_cache.fill({});","            std::fill(chains.begin(),chains.end(),Combined{});\n")
else:
    impl+="""    Id apply_chain(Id f,Id x,Id y) {
        ++executed_pairs;
        return apply(apply(f,x),y);
    }
"""
if mode=="online":
    impl=impl[:impl.index("    std::array<Id,max_emit> relocated;")]+impl[impl.index("    Id apply_chain("):]
    before("        auto visit=[&](Id child,Id scope){return emit_ref", "        size_t before_left=0;\n")
    before("            a=visit(e.a,cutoff);","            before_left=program.size();\n")
    before("        program.push_back({a,b,c,e.op,mask,missing});","""        // Arguments are emitted before the function. Only consume a
        // freshly emitted last instruction. Nothing else can refer to that
        // register yet, except its producer's memo entry, which we evict.
        if (e.op==Op::App && program.size()>before_left &&
            a==(reg_bit|(first_out+index-1)) && program.back().kind==Op::App) {
            auto& prev=refs[((e.a*2654435761u)^(cutoff*2246822519u))>>19];
            if (prev.stamp==compile_stamp && prev.value==a) prev.stamp=0;
            auto& tail=program.back();
            tail.kind=apply_two;
            tail.c=b;
            tail.mask=mask;
            ref={compile_stamp,id,cutoff,a};
            ++folded;
            return a;
        }
""")
else:
    before("        ++compiled;","        pack(p);\n")
before("    bool compile_plan(Plan& p) {",impl)
before("            else if (e.kind==Op::Proj) result=make(Op::Proj,e.a,e.b,read(e.c));",
       "            else if (e.kind==apply_two) result=apply_chain(read(e.a),read(e.b),read(e.c));\n")
before('        std::cerr<<"groups="',r'''        std::cerr<<"packed="<<folded<<" executed="<<executed_pairs<<" reused="<<pair_hits<<"\n";
''')
path.write_text(code)
