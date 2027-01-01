"""Specialize only uncached applications. Run on a copy of early."""
from pathlib import Path
p=Path("kernel.hpp")
s=p.read_text()
def after(anchor,body):
    global s
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+body)

at='    Id whnf(Id id, unsigned depth, bool delta, bool hold = false) {'
assert s.count(at)==1
s=s.replace(at,'''#include "head.hpp"
    bool fixed_application(Id id, bool delta) const {
        auto h=classify(terms[terms[id].c]);
        return rigid(h) || (!delta && h==HeadKey::Definition);
    }
'''+at)
after('        cache_event(Cache::Whnf, false, slot.epoch == epoch);', '''
        // Read the current environment on this miss. A constructor-like
        // declaration can have a reduction rule in a later environment.
        if (op==Op::App && !in_deferred_body && !spine_expired && fixed_application(id,delta)) {
#ifdef CHECK_RIGID
            auto cut=spine_search_cutoffs;
            Id actual=whnf_uncached(id,depth,delta,hold);
            if (cut==spine_search_cutoffs && !spine_expired && !cancel_whnf && actual!=id)
                std::abort();
            if (cut==spine_search_cutoffs && !spine_expired && !cancel_whnf)
                slot={epoch,id,actual,mode};
            return actual;
#else
            auto cut=spine_search_cutoffs;
            step(depth,Work::Whnf);
            if (cancel_whnf) return interrupted_whnf(id);
            if (cut==spine_search_cutoffs && !spine_expired)
                slot={epoch,id,id,mode};
            return id;
#endif
        }''')
p.write_text(s)
