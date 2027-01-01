    // Evaluate a bounded head path before constructing an instantiated body.
    // The original argument span is environment zero. A linked frame stores
    // a closure in its *defining* scope, independent of its use site.
    uint64_t env_calls=0, env_beta=0, env_let=0, env_proj=0, env_iota=0, env_alloc=0;
#ifdef SCOPECHECK_HEAD_ORACLE
    bool shadow=false;
    uint64_t oracle_ids=0, oracle_shapes=0, oracle_extra=0, oracle_cancel=0;
#endif
    Id head_open(Id root, std::span<const Id> values, unsigned depth, bool delta) {
        auto item=terms[root];
        if (!item.loose || item.loose>values.size() || values.size()>32 ||
            depth>=max_depth/2 || iterative_substitution || in_deferred_body ||
            spine_expired || !batch_beta || !in_declaration
#ifdef SCOPECHECK_HEAD_ORACLE
            || shadow
#endif
        ) return open_many(root,values,depth);
        if (item.op==Op::App) {
            auto h=terms[item.c];
            if (h.op==Op::Const && !recursors.contains(h.a))
                return open_many(root,values,depth);
        } else if (item.op!=Op::Proj && item.op!=Op::Let) return open_many(root,values,depth);
        for (Id v:values) if (terms[v].loose) return open_many(root,values,depth);
        Id result=walk_head(root,values,depth);
        if (result==missing) return open_many(root,values,depth);
#ifdef SCOPECHECK_HEAD_ORACLE
        // Diagnostic build only. Charge shadow normalization to a separate
        // bounded budget. Never label a cancelled or interrupted probe equal.
        if (spine_expired) ++oracle_cancel;
        else {
            struct Reset {
                Kernel& k;
                unsigned outer_fuel, floor;
                ~Reset() {
                    k.shadow=false;
                    k.fuel=outer_fuel;
                    k.spine_fuel_floor=floor;
                }
            } reset{*this,fuel,spine_fuel_floor};
            shadow=true;
            fuel=work_budget;
            spine_fuel_floor=0;
            ++oracle_cancel;
            try {
                auto start=terms.size();
                Id original=open_many(root,values,depth);
                oracle_extra+=terms.size()-start;
                Id a=whnf(original,depth+1,delta), b=whnf(result,depth+1,delta);
                if (a==b) ++oracle_ids;
                else if (same_shape(a,b,depth+1)) ++oracle_shapes;
                else {
                    std::cerr<<"head closure WHNF disagreement "<<root<<" "<<a<<" "<<b<<'\n';
                    std::abort();
                }
                --oracle_cancel;
            } catch (const Decline&) {
                // This check supplies no evidence in either direction.
            }
        }
#else
        (void)delta;
#endif
        return result;
    }

    Id walk_head(Id root,std::span<const Id> values,unsigned depth) {
        struct Ref {Id term, env;};
        struct Binding {Ref value; Id prev, cached;};
        std::array<Binding,32> frames;
        std::array<Ref,32> stack;
        Id used=0, n=0;
        auto resolve=[&](Ref ref) {
            // Frame links point strictly backwards. Actual arguments are
            // closed in the de Bruijn sense, including those carrying locals.
            while (terms[ref.term].op==Op::Bound) {
                auto k=terms[ref.term].a, env=ref.env;
                while (env && k) { env=frames[env-1].prev; --k; }
                if (!env) {
                    if (k>=values.size()) return Ref{missing,0};
                    return Ref{values[values.size()-1-k],0};
                }
                ref=frames[env-1].value;
            }
            return ref;
        };
        auto split=[&](Ref v,auto& args,Id& count) {
            for (;;) {
                v=resolve(v);
                if (v.term==missing || terms[v.term].op!=Op::App) return v;
                if (count==args.size()) return Ref{missing,0};
                const auto e=terms[v.term];
                args[count++]={e.b,v.env};
                v.term=e.a;
            }
        };
        Ref current{root,0};
        unsigned beta=0,zeta=0,proj=0,iota=0;
        for (unsigned steps=0;steps<32;++steps) {
            current=split(current,stack,n);
            if (current.term==missing) return missing;
            const auto h=terms[current.term];
            if ((h.op==Op::Lam && n) || h.op==Op::Let) {
                if (used==frames.size()) return missing;
                const bool lam=h.op==Op::Lam;
                frames[used]={lam ? stack[--n] : Ref{h.b,current.env},current.env,missing};
                current={lam ? h.b : h.c,++used};
                lam ? ++beta : ++zeta;
                step(depth,lam ? Work::Beta : Work::Whnf);
            } else if (h.op==Op::Proj) {
                auto it=structures.find(h.a);
                if (it==structures.end() || h.b>=it->second.fields) break;
                const auto& s=it->second;
                std::array<Ref,32> args;
                Id m=0;
                auto ctor=split({h.c,current.env},args,m);
                if (ctor.term==missing || terms[ctor.term].op!=Op::Const ||
                    terms[ctor.term].a!=s.ctor || m!=s.parameters+s.fields) break;
                current=args[s.fields-1-h.b];
                ++proj;
                step(depth,Work::Whnf);
            } else if (h.op==Op::Const && n && batch_iota) {
                auto it=recursors.find(h.a);
                if (it==recursors.end()) break;
                const auto& r=it->second;
                if (r.indices || r.prefix+1>n) break;
                Id at=n-1-static_cast<Id>(r.prefix);
                std::array<Ref,32> args;
                Id m=0;
                auto ctor=split(stack[at],args,m);
                if (ctor.term==missing || terms[ctor.term].op!=Op::Const) break;
                auto rule=std::find_if(r.rules.begin(),r.rules.end(),
                    [&](const Rule& x){return x.ctor==terms[ctor.term].a;});
                if (rule==r.rules.end() || rule->head_minor>=r.prefix ||
                    m!=r.constructor_parameters+rule->fields || at+rule->fields>stack.size()) break;
                static_cast<void>(constant(h));
                current=stack[n-1-rule->head_minor];
                n=at;
                for (Id i=0;i<rule->fields;++i) stack[n++]=args[i];
                ++iota;
                step(depth,Work::Iota);
            } else break;
            if (spine_expired) return missing;
        }
        if (!(beta+zeta+proj+iota)) return missing;
        auto before=terms.size();
        auto force=[&](auto&& self,Ref ref)->Id {
            if (!terms[ref.term].loose) return ref.term;
            ref=resolve(ref);
            if (ref.term==missing) return missing;
            size_t count=terms[ref.term].loose;
            if (!count) return ref.term;
            if (!ref.env) return open_many(ref.term,values,depth+1);
            std::array<Id,64> actuals;
            if (count>actuals.size()) return missing;
            size_t i=count;
            for (Id env=ref.env;env && i;env=frames[env-1].prev) {
                auto& b=frames[env-1];
                if (b.cached==missing) b.cached=self(self,b.value);
                if (b.cached==missing) return missing;
                actuals[--i]=b.cached;
            }
            if (i>values.size()) return missing;
            std::copy(values.end()-i,values.end(),actuals.begin());
            return open_many(ref.term,std::span(actuals).first(count),depth+1);
        };
        Id out=force(force,current);
        if (out==missing) return missing;
        while (n) {
            Id arg=force(force,stack[--n]);
            if (arg==missing) return missing;
            out=apply(out,arg);
        }
        ++env_calls; env_beta+=beta; env_let+=zeta; env_proj+=proj; env_iota+=iota;
        env_alloc+=terms.size()-before;
        return out;
    }
