"""Separate construction from walks in a diagnostic copy, never a release build."""
from pathlib import Path
import sys

if sys.platform != "linux":
    raise SystemExit("Linux only")
src, dst = map(Path,sys.argv[1:3])
if sys.argv[3] not in ("events", "split"):
    raise ValueError(sys.argv[3])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path = dst/"kernel.hpp"
code = path.read_text()


def replace(marker, value):
    global code
    if code.count(marker) != 1:
        raise ValueError((marker, code.count(marker)))
    code = code.replace(marker, value)


def before(marker, value):
    replace(marker, value+marker)


before("    Id keyed_application(Id a,Id b) {", r"""
    struct Counts {
        uint64_t probes=0,hits=0,durable=0,found=0,alloc=0;
        uint64_t eq=0,eq_hit=0,eq_repeat=0,norm=0,norm_hit=0,norm_repeat=0;
        std::set<std::tuple<Id,Id,Id>> pairs;
        std::set<std::pair<Id,Id>> normals;
    } cost;
""")
before("        if (++epoch == 0) {", "        cost.pairs.clear(); cost.normals.clear();\n")
before('        std::cerr<<"groups="', r'''        std::cerr<<"counts "<<cost.probes<<" "<<cost.hits<<" "<<cost.durable<<" "<<cost.found<<" "<<cost.alloc
                 <<" "<<cost.eq<<" "<<cost.eq_hit<<" "<<cost.eq_repeat<<" "<<cost.norm<<" "<<cost.norm_hit<<" "<<cost.norm_repeat<<"\n";
''')
before("        const uint64_t pair=(uint64_t(a)<<32)|b;", "        ++cost.probes;\n")
before("            return slot.term;\n        }\n        const auto left=terms[a];", "            ++cost.hits;\n")
before("            Id saved=match_node(Op::App,a,b,c);", "            ++cost.durable;\n")
before("                slot={pair,epoch,saved};", "                ++cost.found;\n")
before("        const auto right=terms[b];\n        Id id=static_cast<Id>(terms.size());",
       """        Id fresh=append_pair(a,b,c,left);
        slot={pair,epoch,fresh};
        return fresh;
    }
    [[gnu::noinline]] Id append_pair(Id a,Id b,Id c,Expr left) {
        ++cost.alloc;
""")
replace("        slot={pair,epoch,id};\n","")
before("        auto& slot = cache_slot(equality_cache, wide_equality, key, mode);", "        ++cost.eq;\n")
before("            cache_event(Cache::Defeq, true, true);", "            ++cost.eq_hit;\n")
before("        cache_event(Cache::Defeq, false, slot.epoch == epoch);",
       "        cost.eq_repeat+=!cost.pairs.emplace(a,b,mode).second;\n")
before("\n            cache_event(Cache::Whnf, true, true);", "\n            ++cost.norm_hit; ++cost.norm;")
before("        cache_event(Cache::Whnf, false, slot.epoch == epoch);",
       "        ++cost.norm; cost.norm_repeat+=!cost.normals.emplace(id,mode).second;\n")
for name in ("keyed_application", "make_node", "match_node", "open", "execute_plan", "planned_open"):
    key = "    Id "+name+"("
    replace(key, "    [[gnu::noinline]] Id "+name+"(")
if sys.argv[3] == "split":
    code = "\n".join(row for row in code.split("\n") if not row.strip().startswith(
        ("++cost.", "cost.pairs.", "cost.eq_repeat", 'std::cerr<<"counts "', '<<" "<<cost.eq')))
    code = code[:code.index("    struct Counts {")] + code[code.index("    } cost;")+len("    } cost;"):]
path.write_text("#include <set>\n"+code)
