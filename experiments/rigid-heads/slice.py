"""Experiment on a fresh selector-src copy. Slice before emitting the plan."""
from pathlib import Path

path = Path("inductive.hpp")
s = path.read_text()
start = s.index("    auto binders=rule->fields+nrec;")
end = s.index("\n}", start)
previous = s[start:end]
replacement = r"""    auto exact = [&]() -> Id {
@old@
    };
    if (Id fast=exact(); fast!=missing) return fast;
    // The checked iota equation calls precisely one minor with fields
    // followed by recursive hypotheses. Determine what its body consumes
    // before compiling any argument/body substitution instructions.
    if (iterative_substitution || in_deferred_body || spine_expired ||
        cancel_whnf || depth>=max_depth/2 || rule->fields+nrec>24) return missing;
    Id branch=minor;
    for(size_t i=0;i<rule->fields+nrec;++i){
        auto binder=terms[branch];
        if(binder.op!=Op::Lam) return missing;
        branch=binder.b;
    }
    if (nrec) {
        // Check under nested binders, including domains and let values.
        // Unknown or exhausted is always a request to fall back.
        unsigned left=64;
        auto independent=[&](auto&& self, Id id, unsigned cut)->bool{
            if (!left) return false;
            --left;
            auto x=terms[id];
            if (x.loose<=cut) return true;
            switch(x.op){
            case Op::Bound: return x.a<cut || x.a-cut>=nrec;
            case Op::App: return self(self,x.a,cut) && self(self,x.b,cut);
            case Op::Lam: case Op::Pi:
                return self(self,x.a,cut) && self(self,x.b,cut+1);
            case Op::Let:
                return self(self,x.a,cut) && self(self,x.b,cut) && self(self,x.c,cut+1);
            case Op::Proj: return self(self,x.c,cut);
            default: return false;
            }
        };
        if(!independent(independent,branch,0)) return missing;
    }
    std::array<Id,56> env_args;
    if(values.size()+rule->fields+nrec>env_args.size()) return missing;
    size_t used=0;
    for(Id x:values) env_args[used++]=x;
    for(size_t i=rule->fields;i>0;--i) env_args[used++]=fields[i-1];
    // Keep de Bruijn offsets. No reference can reach these dead slots.
    for(size_t i=0;i<nrec;++i) env_args[used++]=major;
    step(depth,Work::Iota);
    for(size_t i=0;i<rule->fields+nrec;++i) step(depth,Work::Beta);
    if(definition) branch=instantiate(branch,definition->params,universe_start,depth+1);
    Id result=open_many(branch,std::span(env_args).first(used),depth+1);
    ++direct_iota_steps;
    ++simultaneous_iota;
    return result;"""
assert "++direct_iota_steps;" in previous
path.write_text(s[:start] + replacement.replace("@old@", "\n".join(
    "    " + line for line in previous.splitlines())) + s[end:])
