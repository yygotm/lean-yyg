// Independent partial type checker. The input DAG and checked declarations
// are read-only. No constructor for an expression is exposed to this code.
// Included in namespace arena after the export data types are defined.
template<class Input>
class ContextCore {
    using U = uint32_t;
    static constexpr U local=0xffffffffu, sort=local-1, nat=local-2;
    struct V {
        U id, ctx, us;
        bool operator==(const V&) const = default;
    };
    struct Binding { V value; U parent; };
    struct Univ { LevelKind op; U a,b; };
    struct Inst { const Decl* decl; U start; };
    struct Memo { U epoch=0; V key{}, value{}; };
    struct Cell { U epoch=0, id=0; };
    struct Special { U epoch=0, id=0, us=0, answer=0; };

    std::vector<Binding> bindings;
    std::vector<V> locals, stack;
    std::vector<Univ> universe;
    std::vector<U> actual;
    std::vector<Inst> mappings;
    std::array<Cell,1024> uslots{};
    std::array<Special,2048> levels{};
    std::array<Memo,8192> types{};
    const Input& in;
    U generation=0, fuel=0;
    static constexpr U budget=200000, limit=256;
public:
    enum Reason { Proved, Unsupported, Conversion, Missing, Universe, Budget, Depth, Lambda, Projection, Count };
    static constexpr const char* labels[]={"proved","unsupported","conversion","missing","universe","budget","depth","lambda","projection"};
    uint64_t calls=0, args=0, type_hits=0, whnfs=0, unfolds=0, betas=0, comparisons=0;
    explicit ContextCore(const Input& in):in(in) {}
private:
    [[noreturn]] static void stop(Reason r){throw r;}
    void tick(U depth=0) {
        if (depth>=limit) stop(Depth);
        if (!fuel) stop(Budget);
        --fuel;
    }
    // Only universe values are interned. Equality is sufficient, never
    // necessary: unsupported equations are deliberately left to the host.
    U level(LevelKind op,U a,U b=0) {
        if(op==LevelKind::IMax) {
            if(!b) return 0;
            if(a==b || !a) return b;
            if(universe[b].op==LevelKind::Succ) op=LevelKind::Max;
        }
        if(op==LevelKind::Max) {
            if(!a || a==b) return b;
            if(!b) return a;
            if(a>b) std::swap(a,b);
        }
        auto &s=uslots[(a*131u+b*73u+U(op))&1023];
        if(s.epoch==generation) {
            auto z=universe[s.id];
            if(z.op==op && z.a==a && z.b==b) return s.id;
        }
        U i=U(universe.size());
        universe.push_back({op,a,b});
        s={generation,i};
        return i;
    }
    U resolve(U id,U us,U depth) {
        if(id==0) return 0;
        auto& m=levels[(id+us*257u)&2047];
        if(m.epoch==generation && m.id==id && m.us==us) return m.answer;
        tick(depth);
        auto l=in.levels[id];
        U result=0;
        switch(l.kind) {
            case LevelKind::Zero: break;
            case LevelKind::Param: {
                auto s=mappings[us];
                auto& names=s.decl->params;
                auto pos=std::find(names.begin(),names.end(),l.a);
                if(pos==names.end()) stop(Universe);
                result=actual[s.start+U(pos-names.begin())];
                break;
            }
            case LevelKind::Succ: result=level(l.kind,resolve(l.a,us,depth+1)); break;
            case LevelKind::Max: case LevelKind::IMax: {
                U a=resolve(l.a,us,depth+1);
                U b=resolve(l.b,us,depth+1);
                result=level(l.kind,a,b);
                break;
            }
            default:stop(Universe);
        }
        m={generation,id,us,result};
        return result;
    }
    U instantiate(const Decl& d,Expr c,U outer,U depth) {
        if(d.params.size()!=c.c) stop(Universe);
        if(!c.c) return 0;
        U start=U(actual.size());
        for(U i=0;i<c.c;++i) {
            tick();
            actual.push_back(resolve(in.arguments[c.b+i],outer,depth+1));
        }
        mappings.push_back({&d,start});
        return U(mappings.size()-1);
    }
    V view(U id,U ctx,U us) const {
        auto e=in.terms[id];
        return {id,e.loose?ctx:0,e.polymorphic?us:0};
    }
    V sub(V v,U child) const {return view(child,v.ctx,v.us);}
    V enter(V parent,U child,V arg) {
        if(!in.terms[child].loose) return view(child,0,parent.us);
        bindings.push_back({arg,parent.ctx});
        return view(child,U(bindings.size()-1),parent.us);
    }
    V fresh(V domain) {
        locals.push_back(domain);
        return {local,U(locals.size()-1),0};
    }
    V lookup(U ctx,U i) {
        while(i--) {
            tick();
            if(!ctx) stop(Missing);
            ctx=bindings[ctx].parent;
        }
        if(!ctx) stop(Missing);
        return bindings[ctx].value;
    }
    V chase(V v) {
        while(v.id<nat) {
            auto e=in.terms[v.id];
            if(e.op==Op::Bound) {tick();v=lookup(v.ctx,e.a);}
            else if(e.op==Op::Let) {tick();v=enter(v,e.c,sub(v,e.b));}
            else break;
        }
        return v;
    }
    // Stack suffix [base,end) stores arguments in reverse order. Beta
    // extends the lexical environment and never rewrites the body.
    V reduce(V v,U base,U depth) {
        ++whnfs;
        for(;;) {
            tick(depth);
            v=chase(v);
            if(v.id>=nat) return v;
            auto e=in.terms[v.id];
            if(e.op==Op::App) {
                stack.push_back(sub(v,e.b));
                v=sub(v,e.a);
            } else if(e.op==Op::Lam && stack.size()>base) {
                ++betas;
                v=enter(v,e.b,stack.back());stack.pop_back();
            } else if(e.op==Op::Const) {
                auto d=in.env.find(e.a);
                if(!d || d->kind!=DeclKind::Def || d->value==missing) return v;
                ++unfolds;
                v=view(d->value,0,instantiate(*d,e,v.us,depth));
            } else return v;
        }
    }
    V expose(V v,Op wanted,U depth) {
        v=chase(v);
        if(v.id<nat && in.terms[v.id].op==wanted) return v;
        if(v.id==sort && wanted==Op::Sort) return v;
        U base=U(stack.size());
        v=reduce(v,base,depth);
        if(stack.size()!=base) stop(Conversion);
        if(v.id==sort && wanted==Op::Sort) return v;
        if(v.id>=nat || in.terms[v.id].op!=wanted) stop(Conversion);
        return v;
    }
    U sort_level(V v,U depth) {
        return v.id==sort ? v.ctx : resolve(in.terms[v.id].a,v.us,depth);
    }
    bool same_head(V a,V b,U depth) {
        if(a==b) return true;
        if(a.id==local || b.id==local) return false;
        if(a.id==nat || b.id==nat) {
            V other=a.id==nat?b:a;
            if(other.id>=nat) return false;
            auto c=in.terms[other.id];
            return c.op==Op::Const && c.a==in.nat_name && c.c==0;
        }
        if(a.id==sort || b.id==sort) {
            V other=a.id==sort?b:a;
            if(other.id!=sort && in.terms[other.id].op!=Op::Sort) return false;
            return sort_level(a,depth)==sort_level(b,depth);
        }
        auto x=in.terms[a.id], y=in.terms[b.id];
        if(x.op!=y.op) return false;
        switch(x.op) {
            case Op::Const:
                if(x.a!=y.a || x.c!=y.c) return false;
                for(U i=0;i<x.c;++i) {
                    tick();
                    if(resolve(in.arguments[x.b+i],a.us,depth)!=resolve(in.arguments[y.b+i],b.us,depth))
                        return false;
                }
                return true;
            case Op::Nat:return x.a==y.a;
            case Op::Sort:return resolve(x.a,a.us,depth)==resolve(y.a,b.us,depth);
            case Op::Pi: case Op::Lam: {
                V domain=sub(a,x.a);
                if(!equal(domain,sub(b,y.a),depth+1)) return false;
                V var=fresh(domain);
                return equal(enter(a,x.b,var),enter(b,y.b,var),depth+1);
            }
            default:return false;
        }
    }
    bool equal(V a,V b,U depth) {
        ++comparisons;
        if(a==b) return true;
        tick(depth);
        a=chase(a);b=chase(b);
        if(a==b) return true;
        if(a.id<nat && b.id<nat) {
            auto x=in.terms[a.id],y=in.terms[b.id];
            if(x.op==Op::App && y.op==Op::App && equal(sub(a,x.a),sub(b,y.a),depth+1)
                    && equal(sub(a,x.b),sub(b,y.b),depth+1)) return true;
            if(x.op==Op::Const && y.op==Op::Const && same_head(a,b,depth)) return true;
        }
        U base=U(stack.size());
        V f=reduce(a,base,depth+1);
        U mid=U(stack.size());
        V g=reduce(b,mid,depth+1);
        U end=U(stack.size());
        bool ok=end-mid==mid-base && same_head(f,g,depth+1);
        for(U i=0;ok && i<mid-base;++i)
            ok=equal(stack[mid-i-1],stack[end-i-1],depth+1);
        stack.resize(base);
        return ok;
    }
    U is_type(V v,U depth) {
        auto t=expose(infer(v,depth+1),Op::Sort,depth+1);
        return sort_level(t,depth+1);
    }
    void check(V v,V expected,U depth) {
        tick(depth);
        // Lambda checking is bidirectional. Inferring a bare lambda
        // would require a new Pi, so that case goes to the fallback.
        while(v.id<nat && in.terms[v.id].op==Op::Lam) {
            tick();
            auto x=in.terms[v.id];
            auto p=expose(expected,Op::Pi,depth+1);
            auto y=in.terms[p.id];
            V dom=sub(v,x.a);
            is_type(dom,depth+1);
            if(!equal(dom,sub(p,y.a),depth+1)) stop(Conversion);
            V var=fresh(dom);
            v=enter(v,x.b,var);
            expected=enter(p,y.b,var);
        }
        if(!equal(infer(v,depth+1),expected,depth+1)) stop(Conversion);
    }
    V infer(V v,U depth) {
        tick(depth);
        if(v.id==local) return locals[v.ctx];
        if(v.id>=nat) stop(Unsupported);
        auto e=in.terms[v.id];
        if(e.op==Op::Bound) return infer(lookup(v.ctx,e.a),depth+1);
        auto& m=types[(v.id*2654435761u+v.ctx*31u+v.us*17u)>>19];
        if(m.epoch==generation && m.key==v) {++type_hits;return m.value;}
        V answer{};
        switch(e.op) {
            case Op::Const: {
                const auto* d=in.env.find(e.a);
                if(!d) stop(Missing);
                answer=view(d->type,0,instantiate(*d,e,v.us,depth));
                break;
            }
            case Op::Sort:
                answer={sort,level(LevelKind::Succ,resolve(e.a,v.us,depth+1)),0};
                break;
            case Op::Pi: {
                V dom=sub(v,e.a);
                U u=is_type(dom,depth+1);
                U w=is_type(enter(v,e.b,fresh(dom)),depth+1);
                answer={sort,level(LevelKind::IMax,u,w),0};
                break;
            }
            case Op::Let: {
                V dom=sub(v,e.a), val=sub(v,e.b);
                is_type(dom,depth+1);
                check(val,dom,depth+1);
                answer=infer(enter(v,e.c,val),depth+1);
                break;
            }
            case Op::App: {
                ++calls;
                U base=U(stack.size());
                V fn=v;
                do {
                    tick();
                    ++args;
                    auto a=in.terms[fn.id];
                    stack.push_back(sub(fn,a.b));
                    fn=sub(fn,a.a);
                } while(in.terms[fn.id].op==Op::App);
                answer=infer(fn,depth+1);
                while(stack.size()>base) {
                    V arg=stack.back();stack.pop_back();
                    V p=expose(answer,Op::Pi,depth+1);
                    auto pi=in.terms[p.id];
                    check(arg,sub(p,pi.a),depth+1);
                    answer=enter(p,pi.b,arg);
                }
                break;
            }
            case Op::Nat: case Op::BigNat:
                if(!in.nat_certified) stop(Unsupported);
                answer={nat,0,0};
                break;
            case Op::Lam:stop(Lambda);
            case Op::Proj:stop(Projection);
            default:stop(Unsupported);
        }
        m={generation,v,answer};
        return answer;
    }
public:
    Reason run(const Decl& d) {
        if(++generation==0) {
            uslots.fill({});levels.fill({});types.fill({});generation=1;
        }
        calls=args=type_hits=whnfs=unfolds=betas=comparisons=0;
        bindings.clear();locals.clear();stack.clear();
        mappings.clear();actual.clear();universe.clear();
        bindings.push_back({{},0});
        universe.push_back({LevelKind::Zero,0,0});
        mappings.push_back({&d,0});
        fuel=budget;
        try {
            if(d.params.size()>128) stop(Budget);
            for(U i=0;i<d.params.size();++i) {
                U x=d.params[i];
                if(!x || std::find(d.params.begin(),d.params.begin()+i,x)!=d.params.begin()+i) stop(Universe);
                actual.push_back(level(LevelKind::Param,x));
            }
            V type=view(d.type,0,0);
            U u=is_type(type,0);
            if(d.kind==DeclKind::Thm && u!=0) stop(Universe);
            if(d.value!=missing) check(view(d.value,0,0),type,0);
            else if(d.kind!=DeclKind::Axiom) stop(Missing);
            return Proved;
        } catch(Reason r) {return r;}
    }
};
