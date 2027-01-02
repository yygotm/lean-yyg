"""Generate isolated stream variants for Linux. No checker input is used."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
source,output,variant=sys.argv[1:]
src,dst=Path(source),Path(output)
if variant not in ("lazy","audit","keys","both","wide","edges","witness"):
    raise ValueError(variant)
audit=variant in ("audit","witness")
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path=dst/"kernel.hpp"
text=path.read_text()

def change(old,new):
    global text
    if text.count(old)!=1:
        raise ValueError(old)
    text=text.replace(old,new)

if variant!="keys":
    if audit:
        text="#define AYU_AUDIT_SCOPE\n"+text
        change('        std::cerr<<"groups="',
               '        std::cerr<<"scope_checks="<<scope_checks<<"\\n";\n        std::cerr<<"groups="')
        change('    std::vector<Id> local_frontiers;',
               '    mutable uint64_t scope_checks=0;\n    std::vector<Id> local_frontiers;')
    marker="        local_frontiers.clear();"
    change(marker,"        scope_memo.clear();\n"+(marker if audit else ""))
    start=text.index("            Id frontier = 0;\n            switch (op)")
    stop=text.index("            local_frontiers.push_back(frontier);",start)+len("            local_frontiers.push_back(frontier);")
    if audit:
        change(text[start:stop],text[start:stop].replace("frontier_of(","eager_frontier("))
        change("    Id frontier_of(Id id) const {","    Id eager_frontier(Id id) const {")
        change("    Id eager_frontier(Id id) const {",Path(__file__).with_name("frontiers.inc").read_text()+
               "    Id eager_frontier(Id id) const {")
    else:
        change(text[start:stop],"")
        change("    std::vector<Id> local_frontiers;","")
        prior=next(line for line in text.splitlines() if line.startswith("    Id frontier_of(Id id) const {"))
        change(prior,Path(__file__).with_name("frontiers.inc").read_text())

if variant in ("keys","both","wide","witness"):
    change("    // Specialize the dominant binary case",
           Path(__file__).with_name("keys.inc").read_text()+"    // Specialize the dominant binary case")
    change("        if constexpr (application) op = Op::App;", """        if constexpr (application) {
            if (in_declaration && intern_temporary && temporary_cache_ways==1)
                return keyed_application(a,b);
            op = Op::App;
        }""")
    change("            temporary_cache.fill({});","""            temporary_cache.fill({});
            std::fill(app_keys.begin(),app_keys.end(),AppKey{});""")
    if variant=="witness":
        change("        local_frontiers.push_back(std::max(frontier_of(a),frontier_of(b)));",
               "        local_frontiers.push_back(std::max(eager_frontier(a),eager_frontier(b)));")
        change("    mutable uint64_t scope_checks=0;", "    mutable uint64_t scope_checks=0, scope_created=0;")
        change("        local_frontiers.clear();",
               "        scope_created+=local_frontiers.size();\n        local_frontiers.clear();")
        change('<<scope_checks<<"\\n";', '<<scope_checks<<" created="<<scope_created<<"\\n";')
    elif variant!="keys":
        change("        local_frontiers.push_back(std::max(frontier_of(a),frontier_of(b)));","")
    if variant in ("wide","witness"):
        change("std::vector<AppKey>(1u<<16)","std::vector<AppKey>(1u<<20)")
        change("0x9e3779b97f4a7c15ULL)>>48","0x9e3779b97f4a7c15ULL)>>44")
if variant=="edges":
    marker="    Id rebuild(Id id, Id a, Id b = 0, Id c = 0) {"
    change(marker,"""    Id rebuild_edge(Id id, const Expr& e, Id a, Id b) {
        if (a==e.a && b==e.b) return id;
        return make_node<true>(Op::App,a,b,0);
    }
"""+marker)
    for fn in ("lift","open"):
        key="case Op::App: return rebuild(id, "+fn+"("
        change(key,key.replace("rebuild(id,","rebuild_edge(id, e,"))
    ind=dst/"inductive.hpp"
    buf=ind.read_text()
    for key,arg in (("case Op::App: return rebuild(id, visit(","item"),
                    ("case Op::App:\n        return rebuild(id, open_batch_term(","e")):
        if buf.count(key)!=1:
            raise ValueError(key)
        buf=buf.replace(key,key.replace("rebuild(id,","rebuild_edge(id, "+arg+","))
    ind.write_text(buf)
path.write_text(text)
