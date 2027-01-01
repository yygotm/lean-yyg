"""Inject the path experiment into a fresh private copy only."""
from pathlib import Path
k=Path("kernel.hpp")
s=k.read_text()
at='    Id project(Expr projection, unsigned depth, bool delta);'
assert s.count(at)==1
s=s.replace(at,at+'\n    uint64_t path_hits=0;\n#include "select_path.hpp"')
s=s.replace('void finish() const {','void finish() const {\n        std::cerr<<"path_hits="<<path_hits<<"\\n";')
k.write_text(s)
p=Path('inductive.hpp')
s=p.read_text()
at='    auto constructor = terms[body];\n    bool applied = constructor.op == Op::App;'
assert s.count(at)==1
s=s.replace(at,'''    auto constructor = terms[body];
    if(constructor.op==Op::Proj && terms[constructor.c].op==Op::Bound &&
       terms[constructor.c].a<count && !spine_expired && !in_deferred_body){
        return select_path(structure,field,constructor,args[terms[constructor.c].a],depth+1);
    }
    bool applied = constructor.op == Op::App;''')
p.write_text(s)
