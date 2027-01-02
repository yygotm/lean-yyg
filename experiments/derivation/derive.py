"""Instrument an isolated copy of our context-core experiment."""
from pathlib import Path
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")


def change(name, old, new, times=1):
    p = Path(name)
    text = p.read_text()
    if text.count(old) != times:
        raise ValueError(old)
    p.write_text(text.replace(old, new))


def core(old, new, times=1):
    change("context.hpp", old, new, times)


# Universe IDs are equality witnesses. Eviction from the tiny direct map
# must not assign a second ID to an old value in another declaration.
change("kernel.hpp","#pragma once","#pragma once\n#include <map>")
core("std::array<Cell,1024> uslots{};", """std::array<Cell,1024> uslots{};
    std::map<std::array<U,3>,U> interned;""")
core("""        universe.push_back({op,a,b});""", """        auto [it,added]=interned.try_emplace(std::array<U,3>{U(op),a,b},i);
        if(!added) { s={bank,it->second};return it->second; }
        universe.push_back({op,a,b});""")
core("struct Inst { const Decl* decl; U start; };", "struct Inst { U start,count; };")
core("    U resolve(U id,", '#include "reuse.inc"\n    U resolve(U id,')
for var in ("s", "m"):
    core(var + ".epoch==generation", var + ".epoch==bank", 1 if var=="s" else 2)
# types[] is the original per-attempt memo, separate from the certificate store.
core("if(m.epoch==bank && m.key==v)", "if(m.epoch==generation && m.key==v)")
core("s={generation,i};", "s={bank,i};")
core("m={generation,id,us,result};", "m={bank,id,us,result};")
core("""                auto& names=s.decl->params;
                auto pos=std::find(names.begin(),names.end(),l.a);
                if(pos==names.end()) stop(Universe);
                result=actual[s.start+U(pos-names.begin())];""",
     """                auto first=names.begin()+s.start;
                auto last=first+s.count;
                auto pos=std::find(first,last,l.a);
                if(pos==last) stop(Universe);
                result=actual[s.start+U(pos-first)];""")
core("""        mappings.push_back({&d,start});
        return U(mappings.size()-1);""", """        return freeze(d,start);""")
core("""        locals.push_back(domain);
        return {local,U(locals.size()-1),0};""", "        return parameter(domain);")
core("""        bindings.clear();locals.clear();stack.clear();
        mappings.clear();actual.clear();universe.clear();
        bindings.push_back({{},0});
        universe.push_back({LevelKind::Zero,0,0});
        mappings.push_back({&d,0});""", """        prepare();
        U start=U(actual.size());""")
core("V type=view(d.type,0,0);", "U us=freeze(d,start);\n            V type=view(d.type,0,us);")
core("view(d.value,0,0)", "view(d.value,0,us)")
core("            return Proved;", "            committed.back()=1;\n            return Proved;")
# A failed attempt may stop halfway through appending an assignment.
core("} catch(Reason r) {return r;}", """} catch(Reason r) {
            actual.resize(names.size());
            return r;
        }""")
core("""            case Op::App: {
                ++calls;""", """            case Op::App: {
                if(obtain(v,answer)) break;
                ++calls;""")
core("""                    answer=enter(p,pi.b,arg);
                }
                break;""", """                    answer=enter(p,pi.b,arg);
                }
                give(v,answer);
                break;""")
change("meter.hpp","beta=0, delta=0, eq=0;", """beta=0, delta=0, eq=0, across=0, changed=0, consult=0, operations=0, derived=0;""")
change("meter.hpp","        if(meter) {\n            s.old", """        s.across+=core.across; s.changed+=core.changed; s.derived+=core.derived;
        s.consult+=core.consult; s.operations+=core.operations;
        if(meter) {
            s.old""")
change("meter.hpp",'<<" eq="<<s.eq', '''<<" eq="<<s.eq<<" cross="<<s.across<<" different="<<s.changed
                     <<" queries="<<s.consult<<" compiled="<<s.operations<<" hits="<<s.derived''')
