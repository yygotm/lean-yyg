// Observational only. Each Frame lives for the corresponding check_type.
struct Target {
    Id term;
    Form expected;
    unsigned depth;
    uint64_t nodes,work;
};
const Target* target=nullptr;
struct RestoreTarget {
    Kernel& k;
    const Target* saved;
    ~RestoreTarget(){ k.target=saved; }
};
struct ValueCost {
    uint64_t count=0,nodes=0,work=0,domains=0,domain_work=0,ticks=0;
    void add(uint64_t n,uint64_t w,const Target* t,unsigned ticks_used=0) {
        ++count; nodes+=n; work+=w;
        if(t){ domains+=t->nodes; domain_work+=t->work; }
        ticks+=ticks_used;
    }
    void print(const char* label) const {
        std::cerr<<"cost "<<label<<" "<<count<<" "<<nodes<<" "<<work<<" "
                 <<domains<<" "<<domain_work<<" "<<ticks<<"\n";
    }
};
struct Watch { Id epoch=0,id=missing,type=missing,nodes=0,work=0; };
std::vector<Watch> watches;
ValueCost all_returns,parents,exact,used,cut,by_identity;
void demand(Id term,Id type) {
    if(watches.empty()) return;
    auto& w=watches[(term*2654435761u)>>inference_shift];
    if(w.epoch==epoch && w.id==term && w.type==type){
        used.add(w.nodes,w.work,nullptr);
        w.id=missing;
    }
}
void watch_result(Id term,Id type,Form source,unsigned depth,Id n,Id work) {
    all_returns.add(n,work,nullptr);
    if(!target || target->term!=term || target->depth!=depth ||
       in_deferred_body || scoped_input_typing || spine_expired) return;
    parents.add(n,work,target);
    Fuel budget{128};
    if(!match_form(source,target->expected,0,0,budget)){
        if(budget.exhausted) cut.add(n,work,target);
        return;
    }
    exact.add(n,work,target,128-budget.left);
    if(source.body==target->expected.body) by_identity.add(n,work,target);
    if(watches.empty()) watches.resize(size_t(1)<<(32-inference_shift));
    watches[(term*2654435761u)>>inference_shift]={epoch,term,type,n,work};
}
void show_demand() const {
    all_returns.print("all");
    parents.print("parent");
    exact.print("match");
    cut.print("budget");
    used.print("reused");
    by_identity.print("same_body");
}
