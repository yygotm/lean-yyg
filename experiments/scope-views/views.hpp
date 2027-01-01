// A lexical spine consists of closed locals and source arguments scoped
// over those locals. A domain sees only the immutable prefix already checked.
// These spans never escape the C++ frame which owns the backing arrays.
struct Lex {
    Id term;
    std::span<const Id> env, outside;
};
bool use_views=false, touched_views=false;
uint64_t view_calls=0, view_exact=0, view_force=0, view_retry=0;
#ifdef VIEW_COUNTS
uint64_t view_created=0, view_forced_nodes=0;
#endif
bool resolve_lex(Lex& v, unsigned& shift) const {
    while (terms[v.term].op==Op::Bound && terms[v.term].a>=shift) {
        auto i=terms[v.term].a-shift;
        if(i>=v.env.size()) return false;
        v={v.env[v.env.size()-1-i],v.outside,{}};
        // An argument is closed in its own environment, not under any
        // intervening Pi or lambda in the function type.
        shift=0;
    }
    return true;
}
bool lex_same(Lex a,Lex b,unsigned sa,unsigned sb,unsigned& left) const {
    if(!left) return false;
    --left;
    if(!resolve_lex(a,sa) || !resolve_lex(b,sb)) return false;
    const auto x=terms[a.term], y=terms[b.term];
    if(a.term==b.term && x.loose<=std::min(sa,sb)) return true;
    if(x.op!=y.op) return false;
    switch(x.op) {
    case Op::App: case Op::Pi: case Op::Lam:
        if(!lex_same({x.a,a.env,a.outside},{y.a,b.env,b.outside},sa,sb,left)) return false;
        a.term=x.b;
        b.term=y.b;
        return lex_same(a,b,sa+(x.op!=Op::App),sb+(y.op!=Op::App),left);
    case Op::Bound: return x.a==y.a && x.a<sa && y.a<sb;
    case Op::Sort: return x.a==y.a;
    case Op::Const:
        if(x.a!=y.a || x.c!=y.c || x.c>left) return false;
        left-=x.c;
        for(Id i=0;i<x.c;++i) if(arguments[x.b+i]!=arguments[y.b+i]) return false;
        return true;
    default: return false;
    }
}
Id force_lex(Lex v,unsigned depth) {
    if(!terms[v.term].loose) return v.term;
    ++view_force;
    if(v.env.size()<terms[v.term].loose) throw Decline("incomplete lexical scope");
#ifdef VIEW_COUNTS
    auto before=terms.size();
#endif
    auto args=v.env.last(terms[v.term].loose);
    std::array<Id,telescope_chunk> values;
    if(!v.outside.empty()) {
        if(args.size()>values.size()) throw Decline("view width");
        for(size_t i=0;i<args.size();++i)
            values[i]=open_sequence(args[i],v.outside,OpenSite::Binder,depth+1);
        args=std::span(values).first(args.size());
    }
    Id result=open_sequence(v.term,args,OpenSite::Apply,depth+1);
#ifdef VIEW_COUNTS
    view_forced_nodes+=terms.size()-before;
#endif
    return result;
}
void lex_compare(Lex actual,Lex expected,unsigned depth) {
    if(spine_expired) throw SpineSearchLimit{};
    unsigned left=32;
    if(lex_same(actual,expected,0,0,left)) {
        ++view_exact;
#ifdef VIEW_ORACLE
        auto a=force_lex(actual,depth+1),b=force_lex(expected,depth+1);
        if(!same_shape(a,b,depth+1)) std::abort();
#endif
        return;
    }
    Id a=force_lex(actual,depth+1);
    Id b=force_lex(expected,depth+1);
    check_types(a,b,depth);
}
void lex_check(Id term,std::span<const Id> scope,Lex target,unsigned depth,unsigned levels) {
    ++view_calls;
    auto e=terms[term];
    // Infer the head once. Keep both the dependent domains and the
    // codomain suspended while checking each child in the source scope.
    if(levels && e.op==Op::App && e.loose && e.loose<=scope.size()) {
        std::array<Id,telescope_chunk> args;
        unsigned n=0;
        Id h=term;
        while(terms[h].op==Op::App && n<args.size()){
            args[n++]=terms[h].b;
            h=terms[h].a;
        }
        if(n>=2 && (terms[h].op==Op::Const || terms[h].op==Op::Bound)) {
            auto fn=force_lex({h,scope,{}},depth+1);
            Id cursor=infer(fn,depth+1);
            Id probe=cursor;
            unsigned i=0;
            while(i<n && terms[probe].op==Op::Pi){ ++i; probe=terms[probe].b; }
            if(i==n){
                std::reverse(args.begin(),args.begin()+n);
                for(i=0;i<n;++i){
                    step(depth,Work::Infer);
                    auto pi=terms[cursor];
                    lex_check(args[i],scope,{pi.a,std::span(args).first(i),scope},depth+1,levels-1);
                    cursor=pi.b;
                }
                return lex_compare({cursor,std::span(args).first(n),scope},target,depth+1);
            }
        }
    }
    Id v=force_lex({term,scope,{}},depth+1);
    if(terms[v].op==Op::Lam)
        return check_type(v,force_lex(target,depth+1),depth+1);
    Id actual=infer(v,depth+1);
    lex_compare({actual,{},{}},target,depth+1);
}
void check_body(const Decl& declaration) {
    if(!batch_binders || !batch_checked_application || first_failure!=AttemptFailure::Count ||
       defer_closed_whnf || defer_scoped_whnf || iterative_application || scoped_input_typing)
        return ordinary_body(declaration);
    touched_views=false;
    use_views=true;
    struct Clear { bool& flag; ~Clear(){flag=false;} } clear{use_views};
    try { return ordinary_body(declaration); }
    catch(const Invalid&) { if(!touched_views) throw; }
    catch(const Decline&) { if(!touched_views) throw; }
    // ordinary_body always rolls back its scratch arena on failure.
    ++view_retry;
    use_views=false;
    first_failure=AttemptFailure::Count;
    ordinary_body(declaration);
}
