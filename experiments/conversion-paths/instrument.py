"""Attach counters to a fresh depth-comparison tree."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def inject(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s=s.replace(a,b)

at='    void finish() const {'
inject(at,'#include "meter.hpp"\n'+at+'\n        meter.finish();')
at='    void set_params(const std::vector<Id>& params) {'
inject(at,at+'''
        if(meter.current || meter.whnf) std::abort();
        if(meter.seen.bucket_count()>8192) decltype(meter.seen){}.swap(meter.seen);
        else if(!meter.seen.empty()) meter.seen.clear();''')
inject('        --fuel;', '        meter.charge(1,work);\n        --fuel;')
inject('fuel -= visits;', 'meter.charge(visits,Work::UniverseCompare);fuel -= visits;')
at='    void delta_event(Expr constant) {'
inject(at,at+'\n        if(meter.current) ++meter.all.unfold;')
at='    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {'
inject(at,at+'\n        NormalScope reduction(meter);')
assert s.count('compare_uncached(a, b, depth, proofs, delta)')==2
s=s.replace('compare_uncached(a, b, depth, proofs, delta)','traced_compare(a, b, depth, proofs, delta)')
at='            cache_event(Cache::Defeq, true, true);'
inject(at,at+'\n            ++meter.hits;')
at='    bool compare_spines(Id a, Id b, unsigned depth, bool proofs) {'
inject(at,at+'''
        PathScope branch(meter);
        Bill prev=meter.failed_probes;
        struct BillProbe {
            Meter& m;
            PathScope& branch;
            Bill prior;
            ~BillProbe(){
                if(!branch.ok){m.failed_probes=prior;m.failed_probes.add(m.all-branch.before);}
            }
        } accounting{meter,branch,prev};
        bool result=raw_spines(a,b,depth,proofs);
        branch.ok=result && !spine_expired;
        return result;
    }
    bool raw_spines(Id a, Id b, unsigned depth, bool proofs) {''')
at='    void check_body(const Decl& declaration) {'
inject(at,at+'\n        Bill started=meter.all, prior_failure=meter.failed;')
at='            if (measure_check_attempts || (prioritize_retries && first_failure == AttemptFailure::Count)) {'
inject(at,'''            meter.retry.add(meter.all-started);
            meter.attempt_failed.add(meter.failed-prior_failure);
'''+at)
inject('fuel-=slot.cost;', 'meter.charge(slot.cost,Work::Universe);fuel-=slot.cost;')
inject('fuel-=p.work;', 'meter.charge(p.work,Work::BatchSubstitute);fuel-=p.work;')
p.write_text(s)
p=Path('inductive.hpp')
s=p.read_text()
inject('fuel -= slot.work;','meter.charge(slot.work,Work::BatchSubstitute);fuel -= slot.work;')
p.write_text(s)
