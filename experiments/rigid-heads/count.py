"""Observe entries and returns. Subtract work inside nested uncached WHNF."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
at='    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {'
assert s.count(at)==1
s=s.replace(at,r'''#include "head.hpp"
    struct Counts {
        uint64_t calls=0,unchanged=0,changed=0,interrupted=0,uncertain=0,own=0,stable=0;
    };
    Counts entry[4][static_cast<unsigned>(HeadKey::Count)]{};
    struct NormalMeasurement {
        Kernel& k;
        NormalMeasurement* parent;
        unsigned start;
        Counts* cell;
        uint64_t children=0;
        bool completed=false,stable=false;
        ~NormalMeasurement(){
            auto cost=start-k.fuel;
            if(parent) parent->children+=cost;
            if(cell){
                if(children>cost) std::abort();
                cell->own+=cost-children;
                if(!completed) ++cell->interrupted;
                if(stable) cell->stable+=cost-children;
            }
            k.measuring=parent;
        }
    };
    NormalMeasurement* measuring=nullptr;
    void show_entries() const {
        for(unsigned m=0;m<4;++m)
            for(unsigned i=0;i<head_labels.size();++i){
                auto x=entry[m][i];
                if(x.calls) std::cerr<<"head "<<(m&1)<<" "<<(m>>1)<<" "<<head_labels[i]<<" "<<x.calls<<" "
                  <<x.unchanged<<" "<<x.changed<<" "<<x.interrupted<<" "<<x.uncertain<<" "<<x.own<<" "<<x.stable<<"\n";
            }
    }
    Id whnf_uncached(Id id,unsigned depth,bool delta,bool hold,NormalPath* path=nullptr){
        auto e=terms[id];
        Counts* c=nullptr;
        if(e.op==Op::App){
            c=&entry[delta+2*hold][unsigned(classify(terms[e.c]))];
            ++c->calls;
        }
        auto before=spine_search_cutoffs;
        NormalMeasurement f{*this,measuring,fuel,c};
        measuring=&f;
        Id result=whnf_body(id,depth,delta,hold,path);
        f.completed=true;
        if(c){
            if(spine_expired || before!=spine_search_cutoffs) ++c->uncertain;
            else if(result==id){++c->unchanged; f.stable=true;}
            else ++c->changed;
        }
        return result;
    }
    Id whnf_body(Id id,unsigned depth,bool delta,bool hold,NormalPath* path) {''')
a='    void finish() const {'
s=s.replace(a,a+'\n        show_entries();')
p.write_text(s)
