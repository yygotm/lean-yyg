// Conservative matching. Failure always means "not established".
struct Form {
    Id body;
    std::span<const Id> values;
    const Decl* owner;
    Id first;
};
struct Fuel {
    unsigned left;
    bool exhausted=false;
    bool tick() {
        if (!left) { exhausted=true; return false; }
        --left;
        return true;
    }
};
struct UniverseView { Id id; const Decl* d; Id start; };
bool deref(UniverseView& v) const {
    const auto x=levels[v.id];
    if(!x.polymorphic || !v.d){v.d=nullptr; return true;}
    if(x.kind!=LevelKind::Param) return true;
    for(size_t i=0;i<v.d->params.size();++i)
        if(v.d->params[i]==x.a){
            v={arguments[v.start+i],nullptr,0};
            return true;
        }
    return false;
}
bool match_level_view(UniverseView x,UniverseView y,Fuel& fuel) const {
    if(!deref(x) || !deref(y)) return false;
    if(x.id==y.id && !x.d && !y.d) return true;
    if(!fuel.tick()) return false;
    auto l=levels[x.id],r=levels[y.id];
    if(l.kind!=r.kind) return false;
    if(l.kind==LevelKind::Zero) return true;
    if(l.kind==LevelKind::Param) return !x.d && !y.d && l.a==r.a;
    return match_level_view({l.a,x.d,x.start},{r.a,y.d,y.start},fuel) &&
        (l.kind==LevelKind::Succ || match_level_view({l.b,x.d,x.start},{r.b,y.d,y.start},fuel));
}
bool read_bound(Form& v,unsigned& cutoff) const {
    auto e=terms[v.body];
    if(e.op!=Op::Bound || e.a<cutoff) return true;
    auto n=e.a-cutoff;
    if(n>=v.values.size()) return false;
    Id id=v.values[v.values.size()-1-n];
    if(terms[id].loose) return false;
    v={id,{},nullptr,0};
    cutoff=0;
    return true;
}
bool match_form(Form l,Form r,unsigned cl,unsigned cr,Fuel& fuel) const {
    if(!read_bound(l,cl)||!read_bound(r,cr)) return false;
    auto x=terms[l.body],y=terms[r.body];
    if(l.body==r.body && x.loose<=std::min(cl,cr) &&
       (!x.polymorphic || (!l.owner && !r.owner))) return true;
    if(!fuel.tick() || x.op!=y.op) return false;
    auto child=[&](Id a,Id b,bool binder){
        return match_form({a,l.values,l.owner,l.first},{b,r.values,r.owner,r.first},
                          cl+binder,cr+binder,fuel);
    };
    auto universe=[&](Id a,Id b) {
        return match_level_view({a,l.owner,l.first},{b,r.owner,r.first},fuel);
    };
    switch(x.op) {
    case Op::Bound: return x.a==y.a && x.a<cl && y.a<cr;
    case Op::App: return child(x.a,y.a,false) && child(x.b,y.b,false);
    case Op::Lam: case Op::Pi: return child(x.a,y.a,false) && child(x.b,y.b,true);
    case Op::Proj: return x.a==y.a && x.b==y.b && child(x.c,y.c,false);
    case Op::Sort: return universe(x.a,y.a);
    case Op::Const:
        if(x.a!=y.a || x.c!=y.c) return false;
        for(Id i=0;i<x.c;++i)
            if(!fuel.tick() || !universe(arguments[x.b+i],arguments[y.b+i])) return false;
        return true;
    default: return false;
    }
}
