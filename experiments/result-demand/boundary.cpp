// Internal term tests. Unknown comparisons must return to normal conversion.
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <memory>
#include <cstdio>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        using Form=Kernel::Form;
        auto one=k.load_level(LevelKind::Succ,0);
        Id param=k.load_level(LevelKind::Param,21);
        Id imax=k.load_level(LevelKind::IMax,one,param);
        Id s=k.make(Op::Sort,0), t=k.make(Op::Sort,one);
        Id poly=k.make(Op::Sort,imax),var=k.make(Op::Sort,param);
        Id x=k.make(Op::Bound,0), outer=k.make(Op::Bound,1);
        auto pi=[&](Id a,Id b){return k.make(Op::Pi,a,b);};
        Decl d{}; d.params={21};
        Id start=k.arguments.size();
        k.arguments.push_back(0);
        k.arguments.push_back(one);
        Id max_param=k.load_level(LevelKind::Max,0,param);
        Id max_sort=k.make(Op::Sort,max_param);
        Id at_param=k.arguments.size();
        k.arguments.push_back(param);
        auto saved=k.begin_declaration(d.params);
        k.fuel=8000000;
        Id values[]={s};
        auto plain=[](Id id)->Form{return {id,{},nullptr,0};};
        auto env=[&](Id id)->Form{return {id,values,nullptr,0};};
        auto force=[&](Form f){
            Id id=f.owner?k.instantiate(f.body,f.owner->params,f.first,0):f.body;
            return k.open_sequence(id,f.values,Kernel::OpenSite::Binder,0);
        };
        auto test=[&](const char* name,Form a,Form b,bool hit,bool equal,bool cut=false){
            Kernel::Fuel fuel{128};
            bool fast=k.match_form(a,b,0,0,fuel);
            Id l=force(a), r=force(b);
            bool normal=k.compare(l,r,0,false,false);
            std::printf("%s fast=%d normal=%d exhausted=%d ticks=%u\n",
                        name,fast,normal,fuel.exhausted,128-fuel.left);
            if(fast!=hit || normal!=equal || (fast&&!normal) || fuel.exhausted!=cut)
                std::abort();
        };
        test("imax-zero",{poly,{},&d,start},plain(s),false,true);
        test("imax-other",{poly,{},&d,start},plain(t),false,false);
        test("param-same",{var,{},&d,start},plain(s),true,true);
        test("param-different",{var,{},&d,start},{var,{},&d,start+1},false,false);
        test("max-zero-u",{max_sort,{},&d,at_param},plain(max_sort),true,true);
        test("max-zero-other",{max_sort,{},&d,at_param},plain(t),false,false);
        test("under-binder",env(pi(s,outer)),plain(pi(s,s)),true,true);
        test("capture",env(pi(s,outer)),plain(pi(s,x)),false,false);
        test("repeat",env(pi(x,outer)),plain(pi(s,s)),true,true);
        test("repeat-changed",env(pi(x,outer)),plain(pi(s,t)),false,false);
        Id b=s,c=pi(s,t);
        for(unsigned i=1;i<=129;++i) {
            b=pi(s,b); c=pi(s,c);
            // The free variable must refer past every new binder.
            if(i<127) continue;
            Id a=k.make(Op::Bound,i);
            for(unsigned j=0;j<i;++j) a=pi(s,a);
            test("budget-equal",env(a),plain(b),i<=128,true,i>128);
            test("budget-different",env(a),plain(c),false,false,i>=128);
        }
        k.end_declaration(saved);
    }
};
}

int main() {
    std::setbuf(stdout,nullptr);
    arena::BatchCallTests::run(*std::make_unique<arena::Kernel>());
}
