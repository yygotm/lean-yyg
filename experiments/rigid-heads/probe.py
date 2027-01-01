"""Count actual step calls, exhaustion sites, and delta events. No budget changes."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def after(anchor,body):
    global s
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+body)
after('    void delta_event(Expr constant) {','\n        ++observed_delta;')
after('    void step(unsigned depth, Work work = Work::Other) {','''
        ++observed[size_t(work)];
        if (depth>=max_depth) ++ceilings[size_t(work)];''')
after('    enum class Cache : size_t { Open, Specialization, Whnf, Defeq, Infer, BatchOpen, Temporary, Close, Count };',r'''
    uint64_t observed_delta=0;
    std::array<uint64_t,size_t(Work::Count)> observed{},ceilings{};
    ~Kernel() {
        std::cerr<<"probe delta="<<observed_delta;
        for (size_t i=0;i<observed.size();++i) {
            std::cerr<<" "<<work_names[i]<<"="<<observed[i];
            if (ceilings[i]) std::cerr<<" limit_"<<work_names[i]<<"="<<ceilings[i];
        }
        std::cerr<<" plan_ops="<<plan_ops<<" skipped="<<skipped<<" plan_work="<<plan_work
                 <<" batch_charge="<<charged_batch_work<<"\n";
    }''')
p.write_text(s)
