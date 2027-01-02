    // The body already has the outer constant's universe substitution.
    // Its arguments have not been substituted yet. When that substitution
    // exposes another redex, compose the environments without building its spine.
    uint64_t forward_hits=0,forward_links=0,forward_parts=0,forward_local=0;

    template<bool compound>
    Id forward_redex(Id body, std::span<const Id> outer, unsigned depth) {
        auto top=terms[body];
        if (top.op!=Op::App || !top.loose || top.loose>outer.size() ||
            !batch_binders || !batch_checked_application || !testing_body ||
            in_deferred_body || iterative_substitution || cancel_whnf || spine_expired ||
            hold_large_nat_iterations || hold_blocked_arithmetic ||
            depth>=max_depth/2 || fuel<512) return missing;

        Id head=top.c;
        auto h=terms[head];
        bool local=h.op==Op::Bound;
        if (local) {
            if (h.a>=outer.size()) return missing;
            head=outer[outer.size()-1-h.a];
            h=terms[head];
        }
        if (h.loose) return missing;
        Id next=head;
        const Decl* def=nullptr;
        if (h.op==Op::Const) {
            if (certified_numeric_head(h) || h.a==nat_add || h.a==nat_mul ||
                h.a==nat_pow || h.a==nat_ble || h.a==nat_beq) return missing;
            def=env.find(h.a);
            if (!def || def->kind!=DeclKind::Def || def->value==missing ||
                h.c!=def->params.size() ||
                (hold_predicate_projections && held_predicate_projection(*def))) return missing;
            next=def->value;
        } else if (h.op!=Op::Lam) return missing;

        // Require every application node to match a syntactic lambda.
        // Mapping is simultaneous. Never substitute the callee's universes
        // into caller-supplied arguments or capture an outer free index.
        std::array<Id,16> stack;
        size_t n=0;
        Id cursor=body;
        while(terms[cursor].op==Op::App) {
            if (n==stack.size() || terms[next].op!=Op::Lam) return missing;
            auto arg=terms[cursor].b;
            auto p=terms[arg];
            if (p.op==Op::Bound) {
                if (p.a>=outer.size() || terms[outer[outer.size()-1-p.a]].loose) return missing;
            } else if (p.loose && !compound) return missing;
            stack[stack.size()-1-n++]=arg;
            next=terms[next].b;
            cursor=terms[cursor].a;
        }
        if (cursor!=top.c || next==missing || terms[next].loose>n) return missing;
        if constexpr(compound) {
            for (Id arg:outer) if (terms[arg].loose) return missing;
        }
        step(depth,Work::Whnf);
        for (size_t i=0;i<n;++i) step(depth,Work::Beta);
        if (def) {
            delta_event(h);
            next=instantiate(next,def->params,h.b,depth+1);
        }
        auto args=std::span(stack).last(n).last(terms[next].loose);
        for (Id& id:args) {
            auto p=terms[id];
            if (p.op==Op::Bound) id=outer[outer.size()-1-p.a];
            else if (p.loose) {
                ++forward_parts;
                id=open_many(id,outer,depth+1);
            }
        }
        Id result=args.empty()?next:open_many(next,args,depth+1);
        ++forward_hits;
        forward_local+=local;
        forward_links+=n;
        return result;
    }
