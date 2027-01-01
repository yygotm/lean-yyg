"""Reduce only exact projections of a reconstructed recursor branch."""
from pathlib import Path
p=Path('inductive.hpp')
s=p.read_text()
def replace(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
replace('if (direct_iota && owner < declared && member.indices == 0 &&',
        'if (owner < declared && member.indices == 0 &&')
replace('if (beta_iota_branch && batch_iota) {','if (batch_iota && !spine_expired) {')
start=s.index('    if (reduction.indices != 0 || reduction.constructor_parameters != 0')
end=s.index('    const auto* recursor = env.find(rec.a);',start)
s=s[:start]+'''    if (reduction.indices || reduction.rules.empty()) return missing;
'''+s[end:]
start=s.index('    auto major = terms[whnf(materialize(args[0])')
end=s.index('\n}',start)
s=s[:start]+'''    if (terms[args[0]].op!=Op::Bound || terms[args[0]].a>=values.size()) return missing;
    Id major=whnf(materialize(args[0]),depth+1,delta);
    if (spine_expired || cancel_whnf) return missing;
    auto h=terms[major];
    const auto ctor=h.op==Op::App ? terms[h.c] : h;
    if (ctor.op!=Op::Const) return missing;
    auto rule=std::find_if(reduction.rules.begin(),reduction.rules.end(),
        [&](const auto& r){return r.ctor==ctor.a;});
    if (rule==reduction.rules.end() || rule->direct_minor>=reduction.prefix) return missing;
    std::array<Id,24> fields;
    auto arity=reduction.constructor_parameters+rule->fields;
    if (arity>fields.size()) return missing;
    for (size_t i=0;i<arity;++i) {
        if (h.op!=Op::App) return missing;
        fields[i]=h.b;
        h=terms[h.a];
    }
    if (h.op!=Op::Const) return missing;
    // The checked computation equation applies this minor to fields
    // followed by recursive results. Recognize only the exact form
    // lambda fields recursiveResults. outerBranch fields.
    Id minor=args[reduction.prefix-rule->direct_minor];
    auto nrec=rule->direct_recursive_fields.size();
    auto binders=rule->fields+nrec;
    if (binders>fields.size()) return missing;
    if (terms[minor].op==Op::Bound && !nrec) binders=0;
    auto item=terms[minor];
    for (size_t i=0;i<binders;++i) {
        if (item.op!=Op::Lam) return missing;
        item=terms[item.b];
    }
    if (binders) for (size_t i=0;i<rule->fields;++i) {
        if (item.op!=Op::App) return missing;
        auto arg=terms[item.b];
        if (arg.op!=Op::Bound || arg.a!=nrec+i) return missing;
        item=terms[item.a];
    }
    if (item.op!=Op::Bound || item.a<binders || item.a-binders>=values.size()) return missing;
    Id branch=values[values.size()-1-(item.a-binders)];
    step(depth,Work::Iota);
    for (size_t i=rule->fields;i>0;--i) {
        step(depth,Work::Iota);
        branch=apply(branch,fields[i-1]);
    }
    ++direct_iota_steps;
    ++simultaneous_iota;
    return branch;'''+s[end:]
p.write_text(s)
