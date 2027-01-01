// Diagnostic only. Epochs count completed calls, not reads. The ID of a
// temporary can be recycled only after the previous attempt has ended.
struct Demand {
    enum Role { Other, Inspect, Substitute } role = Other;
    struct Scope {
        Demand &owner;
        Role saved;
        Scope(Demand &a, Role r):owner(a),saved(a.role){ a.role=r; }
        ~Scope(){ owner.role=saved; }
    };
    enum Origin { OtherSite, WeakHead, Compare, Check, Checked, Infer } origin=OtherSite;
    struct Caller {
        Demand &owner;
        Origin saved;
        Caller(Demand& a, Origin o):owner(a),saved(a.origin){a.origin=o;}
        ~Caller(){owner.origin=saved;}
    };
    struct Call { Id result, first, end, serial, cost; unsigned site; };
    struct Range { Id epoch, lo, hi; };
    struct Counts { uint64_t calls=0, work=0, created=0, seen=0; } bins[7], sites[12];
    static constexpr unsigned capacity=1u<<28;
    std::unique_ptr<Id[]> last{new Id[capacity]()};
    std::unique_ptr<Range[]> range{new Range[capacity]()};
    std::vector<Call> calls;
    std::vector<Id> todo;
    Id serial=0, epoch=0;
    uint64_t abandoned=0, interrupted=0;
    bool active=false;
    void begin(){
        abandoned+=calls.size();
        calls.clear();
        if (!++epoch) std::abort();
        active=true;
    }
    void read(size_t i){
        if (role==Inspect && active) last[i]=serial;
    }
    void record(Id result,Id first,Id end,Id cost,bool compiled){
        if (!active) return;
        if (!++serial || end<first) std::abort();
        calls.push_back({result,first,end,serial,cost,2u*origin+compiled});
    }
    static int children(Expr e,Id* ids){
        switch(e.op){
        case Op::Let: ids[2]=e.c; [[fallthrough]];
        case Op::App: case Op::Pi: case Op::Lam:
            ids[0]=e.a; ids[1]=e.b; return e.op==Op::Let?3:2;
        case Op::Proj: ids[0]=e.c; return 1;
        default: return 0; // Local is a variable, not an edge to its type.
        }
    }
    // Postorder, memoized for one attempt. Even for a shared DAG, the
    // minimum and maximum last-use stamps answer all/any exactly.
    void aggregate(const Expr* nodes,Id root){
        todo.push_back(root);
        while(!todo.empty()){
            Id id=todo.back();
            if(range[id].epoch==epoch){todo.pop_back();continue;}
            Id child[3];
            int n=children(nodes[id],child);
            bool ready=true;
            Id lo=last[id],hi=lo;
            for(int i=0;i<n;++i){
                auto r=range[child[i]];
                if(r.epoch!=epoch){todo.push_back(child[i]);ready=false;break;}
                lo=std::min(lo,r.lo);
                hi=std::max(hi,r.hi);
            }
            if(ready){range[id]={epoch,lo,hi}; todo.pop_back();}
        }
    }
    void finish(const Expr* nodes){
        active=false;
        for(auto c:calls){
            aggregate(nodes,c.result);
            auto r=range[c.result];
            Id child[3];
            int n=children(nodes[c.result],child);
            bool sub=false;
            for(int i=0;i<n;++i) sub|=range[child[i]].hi>=c.serial;
            bool root=last[c.result]>=c.serial;
            unsigned k=!n ? (root?1:0) : r.hi<c.serial ? 2 : !sub ? 3 :
                       !root ? 4 : r.lo<c.serial ? 5 : 6;
            auto& site=sites[c.site];
            ++site.calls;
            site.work+=c.cost;
            site.created+=c.end-c.first;
            auto& b=bins[k];
            ++b.calls;
            b.work+=c.cost;
            b.created+=c.end-c.first;
            for(Id j=c.first;j<c.end;++j) if(last[j]>=c.serial){++b.seen; ++site.seen;}
        }
        calls.clear();
    }
    ~Demand(){
        const char* label[]={"leaf_unread","leaf_read","none","root_only",
                             "descendants_only","partial","all"};
        for(unsigned i=0;i<7;++i){
            auto b=bins[i];
            std::cerr<<"demand "<<label[i]<<" "<<b.calls<<" "<<b.work<<" "
                     <<b.created<<" "<<b.seen<<"\n";
        }
        const char* from[]={"other","whnf","compare","check_type","checked","infer"};
        for(unsigned i=0;i<12;++i){
            auto b=sites[i];
            std::cerr<<"site "<<from[i/2]<<(i%2?"_plan ":"_walk ")<<b.calls<<" "
                     <<b.work<<" "<<b.created<<" "<<b.seen<<"\n";
        }
        std::cerr<<"demand completed "<<serial<<" abandoned "<<abandoned+calls.size()
                 <<" interrupted "<<interrupted<<"\n";
    }
};
inline Demand demand;
