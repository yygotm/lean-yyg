// Diagnostic only. The four low bits classify observable consumers.
struct TracedTerms : DualArena<Expr,1u<<28,1u<<26> {
    using Base=DualArena<Expr,1u<<28,1u<<26>;
    using Base::Base;
    enum Operation { Other, Open, Batch, Plan, Universe, Fused, Lift, Close };
    enum Context { Outside, Conversion, Reduction, Inference, Checking };
    enum Flags { Read=1, Intern=2, Parent=4, Compare=8 };
    struct Set {
        unsigned &field, saved;
        Set(unsigned& f,unsigned value): field(f),saved(f) {f=value;}
        ~Set(){field=saved;}
    };
    unsigned op=Other, context=Outside, rebuilt=0;
    mutable std::vector<uint16_t> tags;
    std::vector<uint64_t> counts=std::vector<uint64_t>(8*5*2*16*16);
    Id first=missing, generation=0;
    uint64_t starts=0, ends=0, unwinds=0, hits=0, restarts=0;
    void begin(Id epoch) {
        if (!epoch || generation==epoch || first!=missing || !tags.empty()) std::abort();
        first=count;
        generation=epoch;
        ++starts;
    }
    void finish(Id saved) {
        if (first==missing || first!=saved || count-first!=tags.size()) std::abort();
        for (auto t:tags) ++counts[t];
        tags.clear();
        first=missing;
        ++ends;
    }
    void touch(size_t id,unsigned flags) const {
        if (id>=first && id<count) tags[id-first]|=flags;
    }
    Expr& operator[](size_t id) {touch(id,Read);return Base::operator[](id);}
    const Expr& operator[](size_t id) const {touch(id,Read);return Base::operator[](id);}
    template<class... A> void emplace_back(A... args) {
        Base::emplace_back(args...);
        if (first==missing) return;
        const auto& e=Base::operator[](count-1);
        tags.push_back(((((op*5+context)*2+rebuilt)*16+unsigned(e.op))*16));
        switch(e.op) {
        case Op::Let: touch(e.c,Parent); [[fallthrough]];
        case Op::Lam: case Op::Pi: case Op::App: touch(e.a,Parent);touch(e.b,Parent);break;
        case Op::Proj: touch(e.c,Parent);break;
        default:break;
        }
    }
    void report() const {
        std::cerr<<"attempts "<<starts<<" "<<ends<<" "<<unwinds<<" "<<restarts<<" "<<hits<<"\n";
        for (size_t i=0;i<counts.size();++i) if(counts[i])
            std::cerr<<"life "<<i<<" "<<counts[i]<<"\n";
    }
};
