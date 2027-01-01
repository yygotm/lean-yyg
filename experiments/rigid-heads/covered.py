"""Select an all-covered, closed-argument substitution kernel for the cold walk."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
a="    Id planned_open(Id root,std::span<const Id> values,unsigned depth) {"
assert s.count(a)==1
s=s.replace(a,'''    // Every exposed index is covered by the span and each replacement
    // is closed with respect to de Bruijn indices. The pointer denotes
    // one past its end. Entering a binder moves the index origin only.
    Id covered_child(Id id, const Id* end, Id cutoff, unsigned depth) {
        auto e=terms[id];
        if (e.loose<=cutoff) { ++pruned; return id; }
        if (e.op==Op::Bound) {
            step(depth, Work::BatchSubstitute);
            return *(end-1-(e.a-cutoff));
        }
        return cached_batch_open(id,cutoff,false,[&]{
            return covered_node(id,end,cutoff,depth);
        });
    }
    Id covered_node(Id id, const Id* end, Id cutoff, unsigned depth) {
        step(depth,Work::BatchSubstitute);
        auto e=terms[id];
        auto child=[&](Id v,Id k){return covered_child(v,end,k,depth+1);};
        switch(e.op) {
        case Op::App: {
            Id b=child(e.b,cutoff);
            Id a=child(e.a,cutoff);
            return make_node<true>(Op::App,a,b,0);
        }
        case Op::Lam: case Op::Pi: {
            Id b=child(e.b,cutoff+1);
            return make(e.op,child(e.a,cutoff),b);
        }
        case Op::Proj: return make(Op::Proj,e.a,e.b,child(e.c,cutoff));
        case Op::Let: {
            Id c=child(e.c,cutoff+1), b=child(e.b,cutoff);
            return make(Op::Let,child(e.a,cutoff),b,c);
        }
        default: throw Decline("unexpected term in covered substitution");
        }
    }
'''+a)
a='''        unsigned before=fuel;
        Id result=walk();
        if (!spine_expired && before-fuel>=8 && before-fuel<=16384) {
            for (Id a:args) if (terms[a].loose) return result;'''
b='''        if (!memoize_batch_open) return walk();
        for (Id a:args) if (terms[a].loose) return walk();
        unsigned before=fuel;
        begin_batch_open();
        Id result=covered_child(root,args.data()+args.size(),0,depth);
        if (!spine_expired && before-fuel>=8 && before-fuel<=16384) {'''
assert s.count(a)==1
p.write_text(s.replace(a,b))
