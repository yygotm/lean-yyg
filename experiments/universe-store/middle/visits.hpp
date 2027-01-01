    // Diagnostic only. Read the original name IDs, never checker outcomes.
    struct Visits {
        std::unordered_set<Id> watch, inferred;
        bool active = false;
        uint64_t source = 0, infer = 0, miss = 0, check = 0, whnf = 0, compare = 0;
        uint64_t checked = 0, input = 0, substitute = 0, applied = 0;
        Visits() {
            if (auto path = std::getenv("SCOPECHECK_VISIT_IDS")) {
                std::ifstream in(path);
                for (Id x; in >> x;) watch.insert(x);
                if (!in.eof() || watch.empty()) std::abort();
            }
        }
    } visits;
    void start_visits(const Decl& d) {
        auto& v = visits;
        v.active = d.kind == DeclKind::Thm && v.watch.contains(d.name);
        if (!v.active) return;
        v.inferred.clear();
        v.infer = v.miss = v.check = v.whnf = v.compare = 0;
        v.checked = v.input = v.substitute = v.applied = 0;
        std::vector<Id> pending{d.type,d.value};
        std::unordered_set<Id> seen;
        while (!pending.empty()) {
            Id id = pending.back();
            pending.pop_back();
            if (id == missing || !seen.insert(id).second) continue;
            auto t=terms[id];
            switch (t.op) {
            case Op::Let: pending.push_back(t.c); [[fallthrough]];
            case Op::App: case Op::Pi: case Op::Lam:
                pending.push_back(t.a); pending.push_back(t.b); break;
            case Op::Proj: pending.push_back(t.c); break;
            default: break;
            }
        }
        v.source=seen.size();
    }
    void finish_visits(const Decl& d, bool ok) {
        auto& v=visits;
        if (!v.active) return;
        v.active=false;
        std::cerr<<"visit "<<d.name<<" "<<ok<<" "<<v.source<<" "<<v.infer<<" "<<v.miss
                 <<" "<<v.inferred.size()<<" "<<v.input<<" "<<v.check<<" "<<v.whnf
                 <<" "<<v.compare<<" "<<v.checked<<" "<<v.substitute<<" "<<v.applied<<"\n";
    }
