    // A type in the caller's universe scope, with a stack-local telescope.
    // The last actual replaces #0. Only closed actuals enter these views.
    struct TypeView {
        Id body;
        std::span<const Id> env;
    };
    struct VerifiedView { Id epoch, term, body, count; };
    std::vector<VerifiedView> verified_views{16384};
    uint64_t joint_exact = 0, joint_miss = 0, joint_hits = 0, joint_saved = 0;

    bool expose_variable(TypeView& v, unsigned cutoff) const {
        auto e = terms[v.body];
        if (e.op == Op::Bound && e.a >= cutoff) {
            size_t index = e.a - cutoff;
            if (index >= v.env.size()) return false;
            v = {v.env[v.env.size() - index - 1], {}};
            if (terms[v.body].loose) return false;
        }
        return true;
    }

    // Positive structural certificates only. A miss, including exhausted
    // lookahead, resumes ordinary conversion with both substitutions made.
    bool view_equal(TypeView l, TypeView r, unsigned cutoff, unsigned& budget) const {
        if (!budget) return false;
        --budget;
        if (!expose_variable(l, cutoff) || !expose_variable(r, cutoff)) return false;
        auto x = terms[l.body], y = terms[r.body];
        if (l.body == r.body && x.loose <= cutoff) return true;
        if (x.op != y.op) return false;
        switch (x.op) {
        case Op::App: case Op::Pi: case Op::Lam:
            return view_equal({x.a,l.env}, {y.a,r.env}, cutoff, budget) &&
                   view_equal({x.b,l.env}, {y.b,r.env}, cutoff + (x.op != Op::App), budget);
        case Op::Bound: return x.a == y.a && x.a < cutoff;
        case Op::Sort: return x.a == y.a;
        case Op::Const:
            if (x.a != y.a || x.c != y.c || x.c > budget) return false;
            budget -= x.c;
            for (Id i=0; i<x.c; ++i)
                if (arguments[x.b+i] != arguments[y.b+i]) return false;
            return true;
        default: return false;
        }
    }
    Id realize_view(TypeView v, unsigned depth) {
        return open_sequence(v.body, v.env, OpenSite::Apply, depth);
    }
    bool joint_match(TypeView actual, TypeView expected, unsigned depth) {
        unsigned budget = 32;
        if (!view_equal(actual, expected, 0, budget)) {
            ++joint_miss;
            return false;
        }
#ifdef SCOPECHECK_JOINT_ORACLE
        auto a = realize_view(actual, depth);
        auto b = realize_view(expected, depth);
        if (!same_shape(a, b, depth)) std::abort();
#else
        (void)depth;
#endif
        ++joint_exact;
        return true;
    }
    bool joint_enabled() const {
        return testing_body && batch_infer_application && batch_checked_application &&
               memoize_inference && !iterative_application && !scoped_input_typing &&
               !in_deferred_body && !spine_expired && !spine_fuel_floor;
    }
    // Unlike a cached comparison, this stores the checked result type.
    // Recover its environment from the immutable application's last n args.
    // No pointer into a caller's stack survives the call.
    void check_view(Id term, TypeView target, unsigned depth) {
        auto e = terms[term];
        if (e.op == Op::Lam || !joint_enabled() || e.loose) {
            check_type(term, realize_view(target, depth+1), depth);
            return;
        }
        Id actual = missing;
        if (e.op == Op::App && terms[e.a].op == Op::App && terms[terms[e.a].a].op == Op::App) {
            auto key = term * 2654435761u;
            auto& slot = inference_cache[key >> inference_shift];
            if (slot.epoch == epoch && slot.term == term) {
                ++reused;
                actual = slot.type;
            } else {
                auto& memo = verified_views[key >> 18];
                if (memo.epoch == epoch && memo.term == term) {
                    ++joint_hits;
                    std::array<Id,24> args;
                    Id cursor=term;
                    for (Id i=memo.count; i; --i) {
                        args[i-1]=terms[cursor].b;
                        cursor=terms[cursor].a;
                    }
                    TypeView v{memo.body,std::span(args).first(memo.count)};
                    if (joint_match(v,target,depth+2)) return;
                    actual=realize_view(v,depth+2);
                } else {
                    step(depth+1,Work::Infer);
                    bool matched=false;
                    actual=infer_application_telescope(term,depth+1,&target,&matched);
                    if (matched) return;
                }
                if (actual!=missing && !spine_expired) slot={epoch,term,actual};
            }
        }
        if (actual==missing) actual=infer(term,depth+1);
        if (!target.env.empty() && joint_match({actual,{}},target,depth+2)) return;
        check_types(actual,realize_view(target,depth+1),depth);
    }
