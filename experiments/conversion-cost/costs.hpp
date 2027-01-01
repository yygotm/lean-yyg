    // Instrumentation only. No result is read by the kernel.
    struct Costs {
        enum Route { NoChange, Reduced, Delta, Retry, RetryDelta, Interrupted, Count };
        struct Row {
            uint64_t calls=0, work=0, opened=0, failed=0, failed_opens=0;
            uint64_t limited=0, cheap=0, identical=0, cutoffs=0;
            void add(const Row& r) {
                calls+=r.calls; work+=r.work; opened+=r.opened; failed+=r.failed;
                failed_opens+=r.failed_opens; limited+=r.limited; cheap+=r.cheap;
                identical+=r.identical; cutoffs+=r.cutoffs;
            }
            void print() const {
                std::cerr<<' '<<calls<<' '<<work<<' '<<opened<<' '<<failed<<' '<<failed_opens
                         <<' '<<limited<<' '<<cheap<<' '<<identical<<' '<<cutoffs<<'\n';
            }
        };
        struct Summary {
            Row rows[Count]{};
            uint64_t bodies=0,work=0,opened=0,nested=0;
        } whole[2]{}, one{};
        std::unordered_set<Id> sample;
        Id name=missing;
        bool active=false,selected=false,root=false;
        uint64_t delta=0,changed=0;
        unsigned start=0;
        Row current{};
        Costs() {
            if (auto path=std::getenv("SCOPECHECK_COST_IDS")) {
                std::ifstream file(path);
                for (Id id; file>>id;) sample.insert(id);
                if (!file.eof() || sample.empty()) std::abort();
            }
        }
        void begin(const Decl& d,unsigned fuel) {
            if (active || root) std::abort();
            one={};
            name=d.name;
            selected=d.kind==DeclKind::Thm && sample.contains(name);
            start=fuel;
            active=true;
        }
        void end(bool accepted,unsigned fuel) {
            if (!active || root || fuel>start) std::abort();
            active=false;
            auto& all=whole[accepted];
            ++all.bodies;
            all.work+=start-fuel;
            all.opened+=one.opened;
            all.nested+=one.nested;
            uint64_t used=0;
            for (unsigned i=0;i<Count;++i) {
                used+=one.rows[i].work;
                all.rows[i].add(one.rows[i]);
            }
            if (used>start-fuel) std::abort();
            if (selected) std::cerr<<"cost_body "<<name<<' '<<accepted<<' '<<start-fuel<<' '
                                   <<one.opened<<' '<<one.nested<<'\n';
        }
        void print() const {
            for (int ok=0;ok<2;++ok) {
                auto& a=whole[ok];
                std::cerr<<"cost_all "<<ok<<' '<<a.bodies<<' '<<a.work<<' '<<a.opened<<' '<<a.nested<<'\n';
                for (unsigned i=0;i<Count;++i) {
                    std::cerr<<"cost_class "<<ok<<' '<<i;
                    a.rows[i].print();
                }
            }
        }
    } costs;
    // Charge only outermost failed intervals. If a parent also fails,
    // replace all descendant charges by the enclosing interval.
    struct CostBranch {
        Kernel& k;
        unsigned fuel;
        uint64_t delta,changed,cuts,failed,failed_opens,limited;
        bool ok=false;
        explicit CostBranch(Kernel& k):k(k),fuel(k.fuel),delta(k.costs.delta),
            changed(k.costs.changed),cuts(k.spine_search_cutoffs),
            failed(k.costs.current.failed),failed_opens(k.costs.current.failed_opens),
            limited(k.costs.current.limited) {}
        ~CostBranch() {
            auto& c=k.costs;
            if (ok || !c.root || (delta==c.delta && changed==c.changed)) return;
            if (k.fuel>fuel) std::abort();
            c.current.failed=failed+fuel-k.fuel;
            c.current.failed_opens=failed_opens+c.delta-delta;
            if (k.spine_expired || cuts!=k.spine_search_cutoffs)
                c.current.limited=limited+fuel-k.fuel;
        }
    };
    void check_types(Id actual,Id expected,unsigned depth) {
        auto& c=costs;
        if (!c.active || c.root) {
            if (c.root) ++c.one.nested;
            return checked_pair(actual,expected,depth);
        }
        unsigned before=fuel;
        uint64_t cuts=spine_search_cutoffs;
        c.root=true;
        c.current={};
        c.delta=c.changed=0;
        auto finish=[&](bool returned) {
            auto& r=c.current;
            r.calls=1;
            r.work=before-fuel;
            r.opened=c.delta;
            r.identical=actual==expected;
            r.cutoffs=spine_search_cutoffs-cuts;
            if (fuel>before || r.failed>r.work || r.failed_opens>r.opened ||
                r.limited>r.failed || r.cheap>r.work) std::abort();
            unsigned cls=!returned ? Costs::Interrupted :
                r.failed_opens ? Costs::RetryDelta :
                r.failed ? Costs::Retry :
                r.opened ? Costs::Delta :
                c.changed ? Costs::Reduced : Costs::NoChange;
            c.one.rows[cls].add(r);
            c.root=false;
            if (c.selected) {
                std::cerr<<"cost_root "<<c.name<<' '<<actual<<' '<<expected<<' '<<cls;
                r.print();
            }
        };
        try { checked_pair(actual,expected,depth); }
        catch (...) { finish(false); throw; }
        finish(true);
    }
