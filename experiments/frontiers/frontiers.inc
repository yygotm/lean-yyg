    // Scratch terms form a DAG in allocation order. Only scope consumers
    // request the largest local index plus one. The input and pinned arenas
    // contain no locals. Use a separate memo for each declaration attempt.
    mutable std::vector<Id> scope_memo, scope_pending;
    Id frontier_of(Id root) const {
        if (durable(root)) return 0;
        auto i=root-source_terms;
        if (i<scope_memo.size() && scope_memo[i]!=missing) return scope_memo[i];
        return compute_frontier(root);
    }

    [[gnu::noinline]] Id compute_frontier(Id root) const {
        if (root>=terms.size() || !in_declaration)
            throw Decline("local dependency outside declaration");
        if (root-source_terms>=scope_memo.size())
            scope_memo.resize(terms.size()-source_terms,missing);
        scope_pending.clear();
        scope_pending.push_back(root);
        while (!scope_pending.empty()) {
            const Id id=scope_pending.back();
            Id result=0;
            const auto e=terms[id];
            auto child=[&](Id ref) {
                if (durable(ref)) return true;
                if (ref>=id) throw Decline("invalid scope dependency");
                Id value=scope_memo[ref-source_terms];
                if (value==missing) {
                    scope_pending.push_back(ref);
                    return false;
                }
                result=std::max(result,value);
                return true;
            };
            switch(e.op) {
            case Op::Local: result=e.a+1; break;
            case Op::Let:
                if (!child(e.c)) continue;
                [[fallthrough]];
            case Op::App: case Op::Lam: case Op::Pi:
                if (!child(e.a) || !child(e.b)) continue;
                break;
            case Op::Proj:
                if (!child(e.c)) continue;
                break;
            default: break;
            }
            if (result==missing) throw Decline("local dependency limit");
#ifdef AYU_AUDIT_SCOPE
            if (result!=local_frontiers.at(id-source_terms)) std::abort();
            ++scope_checks;
#endif
            scope_memo[id-source_terms]=result;
            scope_pending.pop_back();
        }
        return scope_memo[root-source_terms];
    }
