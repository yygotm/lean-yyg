"""Install the compiled language in a fresh copy of ayu-fixed."""
from pathlib import Path
import sys
if sys.platform!="linux" or sys.argv[1:] not in (["vm"],["native"],["only"]):
    raise SystemExit("Linux: link.py {vm|native|only}")
mode=sys.argv[1]
s=Path("kernel.hpp").read_text()
def once(old,new):
    global s
    if s.count(old)!=1:
        raise ValueError(old)
    s=s.replace(old,new)
once("#pragma once", '#pragma once\n#include "machine.h"')
anchor="    Id planned_open(Id root,std::span<const Id> values,unsigned depth) {"
once(anchor, r'''
    uint64_t tape_runs=0;
    struct Evaluation {
        Kernel& k;
        std::span<const Id> values;
        Id substitute(Id i,Id cut,Id depth) {
            Id off=i-cut;
            if (off>=values.size()) return k.make(Op::Bound,i-Id(values.size()));
            Id value=values[values.size()-1-off];
            return cut && k.terms[value].loose ? k.lift(value,0,cut,depth+1) : value;
        }
        Id visit(Id id,Id cut,unsigned depth) {
            auto e=k.terms[id];
            if (e.loose<=cut) return id;
            if (e.op==Op::Bound) {
                k.step(depth,Work::BatchSubstitute);
                return substitute(e.a,cut,depth);
            }
            return k.cached_batch_open(id,cut,false,[&] {
                k.step(depth,Work::BatchSubstitute);
                switch (e.op) {
#include "direct.inc"
                    default: std::abort();
                }
            });
        }
        Id run(Id root,unsigned depth) {
            static_assert(std::endian::native==std::endian::little);
            static_assert(sizeof(BatchOpen)==16 && sizeof(Expr)==16 && max_depth==1024);
            static_assert(batch_open_cache_bits==12 && batch_open_threshold==0);
            Machine ctx{this,reinterpret_cast<const unsigned char*>(k.terms.data_),
                reinterpret_cast<unsigned char*>(k.batch_open_cache.data()),values.data(),
                Id(values.size()),k.batch_open_stamp,k.spine_fuel_floor,&k.fuel,&k.reused_batch_open,
                [](void *v,Id id,Id a,Id b,Id c){return static_cast<Evaluation*>(v)->k.rebuild(id,a,b,c);},
                [](void *v,Id i,Id cut,Id d){return static_cast<Evaluation*>(v)->substitute(i,cut,d);},
                [](void *v,Id d){static_cast<Evaluation*>(v)->k.step(d,Work::BatchSubstitute);}};
            return execute_tape(&ctx,k.tape_stack.data(),root,depth);
        }
    };
    std::vector<Frame> tape_stack=std::vector<Frame>(1024);
''' + anchor)
entry="            return open_batch_term(root,values,0,depth);"
operation="visit(root,0,depth)" if mode=="native" else "run(root,depth)"
once(entry, '''            if (prune_substitution && memoize_batch_open && !iterative_substitution &&
                !batch_open_until_cache && !measure_steps && !measure_batch_calls) {
                ++tape_runs;
                return Evaluation{*this,values}.'''+operation+''';
            }
'''+entry)
if mode=="only":
    once("        Id n=terms[root].loose;", "        return walk();\n        Id n=terms[root].loose;")
once('        std::cerr<<"compiled="',r'''        std::cerr<<"tape_runs="<<tape_runs<<'\n';
        std::cerr<<"compiled="''')
Path("kernel.hpp").write_text(s)
