#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>
namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        Id a=k.load_level(LevelKind::Param,11), b=k.load_level(LevelKind::Param,12);
        Id s=k.load_level(LevelKind::Succ,0), t=k.load_level(LevelKind::Succ,s);
        auto key=std::vector<Id>{11,12}, reversed=std::vector<Id>{12,11};
        k.arguments={a,b};
        Id head=k.make(Op::Const,99,0,2);
        Id expr=k.make(Op::App,head,k.make(Op::Sort,k.load_level(LevelKind::Max,a,b)));
        for(int i=0;i<6;++i) expr=k.make(Op::Pi,head,expr);
        auto attempt=[&](bool commit,bool swap,bool ephemeral,bool hit,int budget=0) {
            auto saved=k.begin_declaration({11,12});
            k.testing_body=true;
            k.input_levels=saved.levels;
            Id u=ephemeral?k.load_level(LevelKind::Succ,s):s;
            Id off=k.arguments.size();
            k.arguments.insert(k.arguments.end(),{u,t});
            auto prior=k.root_hits, pubs=k.promotions;
            if(budget) k.spine_fuel_floor=k.fuel-budget;
            bool limited=false;
            try {
                Id result=k.instantiate(expr,swap?reversed:key,off,0);
                auto v=k.terms[result];
                for(int j=0;j<6;++j){
                    assert(v.op==Op::Pi);
                    auto c=k.terms[v.a];
                    assert(c.op==Op::Const && c.c==2);
                    assert(k.arguments.at(c.b)==(swap?t:u));
                    assert(k.arguments.at(c.b+1)==(swap?u:t));
                    v=k.terms[v.b];
                }
                assert(v.op==Op::App && k.terms[v.b].op==Op::Sort);
                Id l=k.terms[v.b].a;
                assert(k.levels[l].kind==LevelKind::Max && k.levels[l].a==(swap?t:u) && k.levels[l].b==(swap?u:t));
                if(commit) k.publish_roots(saved);
            } catch (const Kernel::SpineSearchLimit&) {limited=true;}
            k.spine_fuel_floor=0;
            assert(limited==bool(budget));
            assert(k.root_hits==prior+hit);
            if(!commit) assert(pubs==k.promotions);
            k.end_declaration(saved);
            assert(k.pending.empty());
        };
        attempt(true,false,false,false);
        attempt(false,false,false,false);
        assert(k.promotions==0);
        attempt(true,false,false,false);
        assert(k.promotions==1);
        attempt(true,false,false,true);
        attempt(false,false,false,false,1);
        attempt(true,false,true,false);
        attempt(true,false,false,true);
        attempt(true,true,false,false);
        attempt(true,true,false,false);
        attempt(true,true,false,true);
        attempt(true,false,false,false);
        std::cout<<"OK hits="<<k.root_hits<<" promoted="<<k.promotions<<std::endl;
    }
};
}
int main(){auto kernel=std::make_unique<arena::Kernel>();arena::BatchCallTests::run(*kernel);}
