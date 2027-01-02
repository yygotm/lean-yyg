    // At entry loose == cutoff+1, and replacement has no loose indices.
    // A child either does not mention this hole, or inherits the invariant.
    // Even under binders the replacement is unchanged.
    uint64_t single_roots=0;
    static constexpr bool fork_cache = FORK_SETTING;
    template<bool Root>
    Id fill_hole(Id id, Id replacement, Id cutoff, unsigned depth) {
        const auto e=terms[id];
        if (e.loose<=cutoff) return id;
        if (e.loose!=cutoff+1) return open(id,replacement,cutoff,depth);
        if (e.op==Op::Bound) {
            if (e.a!=cutoff) return open(id,replacement,cutoff,depth);
            step(depth,Work::Open);
            return replacement;
        }
        Opened* slot=nullptr;
        if (!fork_cache || Root || e.op!=Op::App ||
            (terms[e.a].loose>cutoff && terms[e.b].loose>cutoff)) {
            Id key=(id*2654435761u)^(replacement*2246822519u)^(cutoff*3266489917u);
            slot=&cache_slot(open_cache,wide_open,key);
            if (slot->epoch==epoch && slot->term==id &&
                slot->replacement==replacement && slot->cutoff==cutoff) {
                ++reused_open;
                return slot->result;
            }
        }
        step(depth,Work::Open);
        const auto sub=[&](Id child,Id scope) {
            return fill_hole<false>(child,replacement,scope,depth+1);
        };
        Id out;
        switch (e.op) {
        case Op::App: {
            Id f=terms[e.a].loose>cutoff ? sub(e.a,cutoff) : e.a;
            Id x=terms[e.b].loose>cutoff ? sub(e.b,cutoff) : e.b;
            out=apply(f,x);
            break;
        }
        case Op::Lam: case Op::Pi:
            out=rebuild(id,sub(e.a,cutoff),sub(e.b,cutoff+1));
            break;
        case Op::Let:
            out=rebuild(id,sub(e.a,cutoff),sub(e.b,cutoff),sub(e.c,cutoff+1));
            break;
        case Op::Proj:
            out=rebuild(id,e.a,e.b,sub(e.c,cutoff));
            break;
        default: return id;
        }
        if (slot) *slot={epoch,id,replacement,cutoff,out};
        return out;
    }
