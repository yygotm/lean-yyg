// Only the diagnostic shadow mode needs a perf counter.
// The input and the verified prefix are identical for each pair.
inline unsigned experiment_mode=0; // 0 reference, 1 shadow, 2 integrated, 3 train both
struct PairMeter {
    int fd=-1;
    uint64_t empty=0;
    PairMeter() {
        perf_event_attr attr{};
        attr.type=PERF_TYPE_HARDWARE;
        attr.size=sizeof(attr);
        attr.config=PERF_COUNT_HW_INSTRUCTIONS;
        attr.exclude_kernel=1;attr.exclude_hv=1;
        fd=int(syscall(SYS_perf_event_open,&attr,0,-1,-1,0));
        if(fd<0) {std::perror("perf_event_open");std::exit(3);}
        for(int i=0;i<512;++i) {
            auto a=read_counter();
            empty+=read_counter()-a;
        }
    }
    ~PairMeter(){if(fd>=0) ::close(fd);}
    [[gnu::noinline]] uint64_t read_counter() const {
        uint64_t v=0;
        if(::read(fd,&v,sizeof(v))!=sizeof(v)) std::exit(3);
        return v;
    }
};
template<class Input>
struct Replay {
    using Core=ContextCore<Input>;
    const Input& in;
    Core core;
    std::unique_ptr<PairMeter> meter;
    struct Stats {
        uint64_t n=0, old=0, fresh=0, apps=0, arguments=0, inputs=0, hit=0, whnf=0,
                 beta=0, delta=0, eq=0;
    };
    Stats counts[Core::Count]{};
    uint64_t thms=0, successes=0;
    std::unordered_set<Id> all_inputs, single;
    std::vector<Id> todo;
    std::unordered_set<Id> visited;
    explicit Replay(const Input& in):in(in),core(in) {
        if(experiment_mode==1) meter.reset(new PairMeter);
    }
    // Count a maximal syntactic application once per declaration. Shared
    // prefixes count only when also used as an argument or standalone term.
    size_t chains(const Decl& d) {
        visited.clear();single.clear();todo.clear();
        auto push=[&](Id id,bool fn=false){
            if(!fn && in.terms[id].op==Op::App) single.insert(id);
            if(visited.insert(id).second) todo.push_back(id);
        };
        push(d.type);
        if(d.value!=missing) push(d.value);
        while(!todo.empty()) {
            auto e=in.terms[todo.back()];todo.pop_back();
            switch(e.op) {
                case Op::App:push(e.a,true);push(e.b);break;
                case Op::Let:push(e.c);[[fallthrough]];
                case Op::Pi:case Op::Lam:push(e.a);push(e.b);break;
                case Op::Proj:push(e.c);break;
                default:break;
            }
        }
        all_inputs.insert(single.begin(),single.end());
        return single.size();
    }
    template<class Verify>
    void pair(const Decl& d,Verify original) {
        uint64_t a=0,b=0,c=0;
        if(meter) a=meter->read_counter();
        auto r=core.run(d);
        if(meter) b=meter->read_counter();
        if(experiment_mode!=2 || r!=Core::Proved) {
            try {original();}
            catch(...) {
                if(r==Core::Proved) std::cerr<<"context-disagreement name="<<d.name<<'\n';
                throw;
            }
        }
        if(meter) c=meter->read_counter();
        auto& s=counts[r];++s.n;
        if(d.kind==DeclKind::Thm) {
            ++thms;
            successes+=(r==Core::Proved);
        }
        if(meter) {
            s.old+=c-b;s.fresh+=b-a;
            s.apps+=core.calls;s.arguments+=core.args;
            s.hit+=core.type_hits;s.whnf+=core.whnfs;s.delta+=core.unfolds;
            s.beta+=core.betas;s.eq+=core.comparisons;
            if(r==Core::Proved) s.inputs+=chains(d);
        }
    }
    void report() const {
        std::cerr<<"context mode="<<experiment_mode<<" thms="<<thms<<" solved_thms="<<successes
                 <<" union="<<all_inputs.size()<<" empty512="<<(meter?meter->empty:0)<<'\n';
        for(unsigned r=0;r<Core::Count;++r) {
            auto& s=counts[r];
            std::cerr<<"context "<<Core::labels[r]<<" n="<<s.n<<" old="<<s.old<<" new="<<s.fresh
                     <<" apps="<<s.apps<<" args="<<s.arguments<<" roots="<<s.inputs
                     <<" memo="<<s.hit<<" whnf="<<s.whnf<<" beta="<<s.beta<<" delta="<<s.delta
                     <<" eq="<<s.eq<<'\n';
        }
    }
};
