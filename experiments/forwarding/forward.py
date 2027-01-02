"""Compose two redexes in a private stream source tree. Linux only."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst,mode=sys.argv[1:]
if mode not in ("slots","parts"):
    raise ValueError(mode)
src,dst=Path(src),Path(dst)
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())

def before(file,marker,addition):
    path=dst/file
    text=path.read_text()
    if text.count(marker)!=1:
        raise ValueError(marker)
    path.write_text(text.replace(marker,addition+marker))

before("kernel.hpp","    Id reduce_beta_group(Id expression, unsigned depth, bool delta);",
       Path(__file__).with_name("forward.inc").read_text()+"\n")
before("kernel.hpp",'        std::cerr<<"groups="',r'''        std::cerr<<"forward hits="<<forward_hits<<" links="<<forward_links
                 <<" parts="<<forward_parts<<" local="<<forward_local<<"\n";
''')
before("inductive.hpp","    if (beta_closures) {","""    if (delta && count==consumed) {
        result=forward_redex<COMPOUND>(body,spine_arguments,depth+1);
        if (result!=missing) { ++simultaneous_beta; return result; }
    }
""".replace("COMPOUND",str(mode=="parts").lower()))
