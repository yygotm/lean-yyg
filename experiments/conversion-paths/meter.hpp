// Diagnostic only. No hits in this table participate in the checker.
struct State {
    Id a,b,mode;
    uint64_t eta;
    bool operator==(const State&) const=default;
};
struct HashState {
    size_t operator()(const State& s) const {
        return (s.a*2654435761ull)^(s.b*2246822519ull)^(s.mode*3266489917ull)^s.eta;
    }
};
struct Seen {
    uint64_t index=0,parent=0;
    bool proved=false;
};
struct Bill {
    uint64_t total=0, intersection=0, unfold=0, whnf_steps=0;
    Bill operator-(const Bill& b)const{
        return {total-b.total,intersection-b.intersection,unfold-b.unfold,whnf_steps-b.whnf_steps};
    }
    void add(Bill b){
        total+=b.total; intersection+=b.intersection;
        unfold+=b.unfold; whnf_steps+=b.whnf_steps;
    }
    void print(const char* label) const{
        std::cerr<<"bill "<<label<<" "<<total<<" "<<intersection<<" "<<unfold<<" "<<whnf_steps<<"\n";
    }
};
struct Meter {
    std::unordered_map<State,Seen,HashState> seen;
    uint64_t index=0,current=0,whnf=0,tries=0,distinct=0,cross=0,hits=0,prove_again=0;
    Bill all,failed,failed_probes,success,duplicate,other_parent,attempt,attempt_failed,retry;
    void charge(uint64_t n,Work kind){
        all.total+=n;
        if(current && whnf){
            all.intersection+=n;
            all.whnf_steps+=kind==Work::Whnf;
        }
    }
    void finish()const{
        std::cerr<<"states "<<tries<<" "<<distinct<<" "<<cross<<" "<<hits<<" "<<prove_again<<"\n";
        all.print("all");
        success.print("resolved");
        failed.print("abandoned");
        failed_probes.print("failed_spines");
        duplicate.print("repeat_proved");
        other_parent.print("repeat_other_parent");
        retry.print("failed_attempt");
        attempt_failed.print("abandoned_in_failed_attempt");
    }
} meter;
struct NormalScope {
    Meter& m;
    explicit NormalScope(Meter& m):m(m){++m.whnf;}
    ~NormalScope(){--m.whnf;}
};
// A failed enclosing comparison subsumes all its nested failed paths.
struct PathScope {
    Meter& m;
    Bill before,failed;
    bool ok=false;
    explicit PathScope(Meter& m):m(m),before(m.all),failed(m.failed){}
    ~PathScope(){
        if(!ok){m.failed=failed; m.failed.add(m.all-before);}
    }
};
struct CompareScope : PathScope {
    uint64_t parent;
    Bill previous,positive,other;
    explicit CompareScope(Meter& m):PathScope(m),parent(m.current),
        previous(m.success),positive(m.duplicate),other(m.other_parent){}
    ~CompareScope(){
        m.current=parent;
        if(!parent && ok){
            m.success=previous;
            m.success.add((m.all-before)-(m.failed-failed));
        }
    }
};
bool traced_compare(Id a,Id b,unsigned depth,bool proofs,bool delta){
    CompareScope scope(meter);
    // Within an epoch each ID denotes the entire applied term including
    // universe arguments and the ordered spine. Locals are append-only.
    Id mode=proofs+2u*delta+4u*probing_proof_types+8u*bool(spine_fuel_floor)
            +16u*in_deferred_body+32u*in_deferred_task;
    State key{a,b,mode,active_eta.empty()?0:active_eta.back().context};
    auto& row=meter.seen[key];
    ++meter.tries;
    bool repeated=row.proved;
    if(!row.index){
        row.index=++meter.index;
        row.parent=scope.parent;
        ++meter.distinct;
    }else if(scope.parent!=row.parent) ++meter.cross;
    meter.current=row.index;
    auto eta=eta_cycle_cutoffs,spine=spine_search_cutoffs;
    bool ok=compare_uncached(a,b,depth,proofs,delta);
    scope.ok=ok && !spine_expired;
    if(scope.ok && eta==eta_cycle_cutoffs && spine==spine_search_cutoffs) {
        if(repeated){
            ++meter.prove_again;
            meter.duplicate=scope.positive;
            meter.duplicate.add(meter.all-scope.before);
            if(row.parent!=scope.parent){
                meter.other_parent=scope.other;
                meter.other_parent.add(meter.all-scope.before);
            }
        } else {
            row.proved=true;
            row.parent=scope.parent;
        }
    }
    return ok;
}
