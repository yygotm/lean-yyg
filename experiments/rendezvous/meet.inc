    // Attempt a common reduct before computing two independent normal forms.
    // Never publish the intermediate IDs as WHNFs. Only the equality of the
    // enclosing, original pair can be recorded by compare_cached.
    uint64_t meet_trials = 0, meet_steps = 0, meet_exact = 0, meet_spines = 0;
    uint64_t meet_direct = 0, meet_direct_ok = 0;

    bool meet_constants(Id& a, Id& b, unsigned depth, bool proofs) {
        if (!batch_beta || in_deferred_body || cancel_whnf || spine_expired ||
            iterative_substitution || hold_blocked_arithmetic || hold_large_nat_iterations ||
            staged_delta || lazy_delta || ranked_lazy_delta || extended_lazy_delta ||
            depth >= max_depth / 2 || fuel < 512) return false;
        auto eligible = [&](Expr e) -> const Decl* {
            if (certified_numeric_head(e)) return nullptr;
            const Decl* def = env.find(e.a);
            if (!def || def->kind != DeclKind::Def || e.c != def->params.size() ||
                def->value == missing || terms[def->value].op != Op::Lam) return nullptr;
            return def;
        };
        for (unsigned turn = 0; turn < 5; ++turn) {
            if (spine_expired || cancel_whnf) return false;
            const auto x = terms[a], y = terms[b];
            if (x.op != Op::App || y.op != Op::App || x.loose || y.loose) return false;
            const auto l = terms[x.c], r = terms[y.c];
            if (l.op != Op::Const || r.op != Op::Const) return false;
            if (l.a == r.a) {
                // A name match is only a stopping point. Check the universes
                // and the entire dependent argument list using the kernel.
                if (turn && compare_spines(a,b,depth+1,proofs) && !spine_expired) {
                    ++meet_spines;
                    return true;
                }
                return false;
            }
            const auto* ld = eligible(l);
            const auto* rd = eligible(r);
            if (!ld && !rd) return false;
            if (!turn) ++meet_trials;
            // Later definitions can depend on earlier ones, never conversely.
            const bool left = ld && (!rd || env.order(l.a) > env.order(r.a));
            Id& side = left ? a : b;
            const auto& slot = cache_slot(normal_cache, wide_normal, side * 2654435761u, 1u);
            Id next = missing;
            if (memoize_conversion && slot.epoch == epoch && slot.term == side && slot.mode == 1u) {
                next = slot.result;
            } else {
                if (terms[terms[side].a].op != Op::App) return false;
                step(depth,Work::Whnf);
                if (spine_expired || cancel_whnf) return false;
                next = reduce_beta_group(side,depth+1,true);
            }
            if (next == missing || next == side || spine_expired || cancel_whnf) return false;
            ++meet_steps;
            side = next;
            if (a == b) {
                ++meet_exact;
                return true;
            }
        }
        return false;
    }
