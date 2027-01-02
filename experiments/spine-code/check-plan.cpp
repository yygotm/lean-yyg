// Compare the compressed plan with the independent generic tree walker.
// Syntactic expressions need not be well-typed: this tests substitution only.
#include <literals.hpp>
#include <iostream>
#include <stdexcept>

namespace arena {
struct TestPlan {
    static void require(bool ok) { if (!ok) throw std::runtime_error("plan mismatch"); }
    static void run() {
        auto owner=std::make_unique<Kernel>();
        auto& k=*owner;
        unsigned cases=0;
        for (Id epoch=0;epoch<8;++epoch) {
            if(epoch==4) k.epoch=std::numeric_limits<Id>::max();
            const auto saved=k.begin_declaration({});
            k.fuel=8000000;
            auto b=[&](Id i){return k.make(Op::Bound,i);};
            auto a=[&](Id f,Id x){return k.apply(f,x);};
            auto l=[&](Id n){return k.make(Op::Local,n);};
            auto pi=[&](Id x,Id y){return k.make(Op::Pi,x,y);};
            auto lambda=[&](Id x,Id y){return k.make(Op::Lam,x,y);};
            Id f=l(100+epoch),u=l(1),v=l(2),w=l(3),x=b(1),y=b(0);
            auto prefix=a(f,x);
            auto call=a(prefix,y);
            auto shared=a(prefix,prefix);
            auto under=a(a(f,b(2)),b(1));
            const Id roots[]={
                call, a(a(a(call,y),x),x),shared,
                a(prefix,call),a(call,prefix),a(call,call),
                pi(prefix,under),lambda(y,under),lambda(x,a(under,b(0))),
                k.make(Op::Proj,3,1,call),k.make(Op::Let,x,call,under),
                a(a(a(a(a(f,x),y),x),x),y),
                a(a(a(call,x),prefix),a(call,y))
            };
            for(Id root:roots) {
                Kernel::Plan p;
                p.term=root;
                p.generation=k.epoch;
                require(k.compile_plan(p));
                for (Id first:{u,v,u,w,u})
                    for(Id last:{v,w,v,u,v}) {
                        std::array<Id,2> args{first,last};
                        Id compact=k.execute_plan(p,args);
                        k.begin_batch_open();
                        Id raw=k.open_batch_term(root,args,0,0);
                        require(compact==raw);
                        require(k.frontier_of(compact)==k.frontier_of(raw));
                        ++cases;
                    }
            }
            k.end_declaration(saved);
        }
        require(k.folded>0 && k.executed_pairs>0);
        std::cout<<"cases="<<cases<<" packed="<<k.folded<<" ran="<<k.executed_pairs
                 <<" hits="<<k.pair_hits<<"\n";
    }
};
}
int main(){arena::TestPlan::run();}
