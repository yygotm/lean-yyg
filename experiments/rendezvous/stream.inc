    // Keep two suspended WHNF computations on this comparison's own stack.
    // The expression at a suspension is equal to its input but is not
    // necessarily normal. Only a completed result may enter the normal cache.
    uint64_t stream_pairs=0, stream_turns=0, stream_exact=0, stream_aligned=0;
    struct Rail {
        Id original, current;
        bool done;
    };

    Id one_turn(Id id, unsigned depth, bool& done) {
        constexpr bool delta=true, hold=false;
        done=true;
        auto suspend=[&](Id t) {done=false;return t;};
        // AYU_SINGLE_TURN
        return suspend(id);
    }

    bool paired_normalize(Id& a,Id& b,unsigned depth,bool proofs) {
        const auto xx=terms[a], yy=terms[b];
        if (xx.op!=Op::App || yy.op!=Op::App || xx.loose || yy.loose ||
            xx.c==yy.c || !memoize_conversion || memoize_whnf_path || in_deferred_body ||
            cancel_whnf || spine_expired || depth>=max_depth/2) return false;
        const auto x=terms[xx.c], y=terms[yy.c];
        if (x.op!=Op::Const || y.op!=Op::Const || x.a==y.a) return false;
        ++stream_pairs;
        Rail left{a,a,false},right{b,b,false};
        const auto cuts=spine_search_cutoffs, cycles=eta_cycle_cutoffs;
        auto cache = [&](Id t)->Normal& {
            return cache_slot(normal_cache,wide_normal,t*2654435761u,1u);
        };
        auto advance = [&](Rail& rail) {
            const auto slot=cache(rail.current);
            if (slot.epoch==epoch && slot.term==rail.current && slot.mode==1) {
                rail.current=slot.result;
                rail.done=true;
            } else {
                ++stream_turns;
                rail.current=one_turn(rail.current,depth,rail.done);
            }
        };
        bool take_left=env.order(x.a)>env.order(y.a);
        for(unsigned i=0;i<6 && !(left.done && right.done);++i) {
            if (left.done) take_left=false;
            if (right.done) take_left=true;
            advance(take_left ? left : right);
            if (spine_expired || cancel_whnf) return false;
            if (left.current==right.current) {
                ++stream_exact;
                return true;
            }
            const auto p=terms[left.current], q=terms[right.current];
            if (p.op!=Op::App || q.op!=Op::App) break;
            const auto h=terms[p.c], k=terms[q.c];
            if (h.op!=Op::Const || k.op!=Op::Const) break;
            if (h.a==k.a) {
                if (compare_spines(left.current,right.current,depth+1,proofs) && !spine_expired) {
                    ++stream_aligned;
                    return true;
                }
                break;
            }
            take_left=env.order(h.a)>env.order(k.a);
        }
        if (spine_expired || cancel_whnf) return false;
        auto finish = [&](Rail rail) {
            Id normal = rail.done ? rail.current : whnf(rail.current,depth,true);
            if (cuts==spine_search_cutoffs && cycles==eta_cycle_cutoffs &&
                !spine_expired && !cancel_whnf)
                cache(rail.original)={epoch,rail.original,normal,1u};
        };
        finish(left);
        if (!spine_expired && !cancel_whnf) finish(right);
        return false;
    }
