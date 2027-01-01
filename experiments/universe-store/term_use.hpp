// Diagnostic side table. IDs and allocation order in the checker are unchanged.
struct TermUse : DualArena<Expr,1u<<28,1u<<26> {
    enum Caller : uint8_t { Other, Whnf, Infer, Checked, CheckType, Compare, CallerCount };
    enum Maker : uint8_t { None, Single, Batch, Program, Universe, Fused, Shift, MakerCount };
    enum Use : unsigned { Built=1, Sub=2, Direct=4, Head=8, Pair=16, Deep=32,
                          Type=64, Key=128, ChildKey=256, Read=512, Both=1024, MaskCount=2048 };
    Caller caller=Other;
    Maker maker=None;
    bool building=false;
    template<typename T> struct Scope {
        T& slot;
        T saved;
        Scope(T& s,T v) : slot(s), saved(s) { slot=v; }
        ~Scope() { slot=saved; }
    };
    static constexpr const char* callers[]={"other","whnf","infer","checked","check","compare"};
    static constexpr const char* makers[]={"none","single","batch","program","universe","fused","lift"};
    struct Entry { Caller source; Maker via; uint16_t mask; };
    mutable std::vector<Entry> live;
    std::vector<uint64_t> counts=std::vector<uint64_t>(unsigned(CallerCount)*MakerCount*MaskCount);
    Id base=0;
    void start_use() {
        if (!live.empty() || building || maker!=None || caller!=Other) std::abort();
        base=count;
    }
    void created(Id id) {
        if (id!=base+live.size()) std::abort();
        live.push_back({caller,maker,0});
    }
    void mark(size_t id,unsigned mask) const {
        if (id-base<live.size()) live[id-base].mask |= mask;
    }
    void cache(Id id) const { mark(id,Key); }
    void child_keys(Op op,Id a,Id b,Id c) const {
        switch (op) {
        case Op::Let: mark(c,ChildKey); [[fallthrough]];
        case Op::Lam: case Op::Pi: case Op::App:
            mark(a,ChildKey); mark(b,ChildKey);
            if (op==Op::App) mark(c,ChildKey);
            break;
        case Op::Proj: mark(c,ChildKey); break;
        default: break;
        }
    }
    const Expr& shell(Id id) const { mark(id,Read|Head); return data_[id]; }
    void touch(size_t id) const {
        mark(id,Read | (building ? Built : maker!=None ? Sub : Direct));
    }
    const Expr& operator[](size_t id) const { touch(id); return data_[id]; }
    Expr& operator[](size_t id) { touch(id); return data_[id]; }
    void finish_use() {
        if (count!=base+live.size()) std::abort();
        for (auto [who,via,mask]:live)
            if (via!=None) ++counts[(unsigned(who)*MakerCount+via)*MaskCount+mask];
        live.clear();
    }
    void report() const {
        for (int i=0;i<CallerCount;++i)
            for (int j=1;j<MakerCount;++j)
                for (int k=0;k<MaskCount;++k)
                    if (auto n=counts[(i*MakerCount+j)*MaskCount+k])
                        std::cerr<<"term_use "<<callers[i]<<' '<<makers[j]<<' '<<k<<' '<<n<<'\n';
    }
};
