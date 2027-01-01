#ifdef NDEBUG
#error Use an assertions-enabled build
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#define SCOPECHECK_HEAD_ORACLE
#include "literals.hpp"
#include <cassert>
#include <random>

namespace arena {
// Syntactic differential test. No exported declarations are admitted here.
struct BatchCallTests {
    static void run(Kernel& k) {
        std::mt19937 random(0x74831);
        Id domain=k.make(Op::Sort,0);
        auto var=[&](Id i){return k.make(Op::Bound,i);};
        auto lam=[&](Id body){return k.make(Op::Lam,domain,body);};
        auto let=[&](Id value,Id body){return k.make(Op::Let,domain,value,body);};
        unsigned tested=0;
        for (unsigned generation=0; generation<4; ++generation) {
            auto mark=k.begin_declaration({});
            std::array<Id,32> values;
            for (Id i=0;i<32;++i) values[i]=k.make(Op::Nat,1000*generation+i);
            auto check=[&](Id body, unsigned n) {
                k.fuel=8000000;
                auto args=std::span(values).first(n);
                auto actual=k.head_open(body,args,1,false);
                k.shadow=true;
                Id a=k.whnf(actual,2,false);
                Id b=k.whnf(k.open_many(body,args,1),2,false);
                assert(k.same_shape(a,b,3));
                k.shadow=false;
                ++tested;
            };
            for (unsigned n=1;n<=32;++n) {
                for (unsigned trial=0;trial<64;++trial) {
                    // Remaining lambdas keep their own index. Let values see
                    // just the binders outside them, not their own binder.
                    unsigned depth=1+random()%28;
                    Id body=lam(k.apply(var(1+random()%(n+depth)),var(0)));
                    for (unsigned j=depth;j>0;--j) {
                        Id actual=var(random()%(n+j-1));
                        if (random()&1) actual=k.apply(lam(var(0)),actual);
                        body=(random()&1) ? let(actual,body) : k.apply(lam(body),actual);
                    }
                    check(body,n);
                }
                // Fall back for an open replacement and lift it under a lambda.
                auto saved=values[n-1];
                values[n-1]=var(3);
                auto before=k.env_calls;
                auto x=k.head_open(let(var(0),lam(var(2))),std::span(values).first(n),2,false);
                assert(k.env_calls==before);
                assert(k.terms[x].op==Op::Let && k.terms[k.terms[x].b].a==3);
                Id lambda=k.terms[x].c;
                assert(k.terms[lambda].op==Op::Lam);
                auto lifted=k.terms[k.terms[lambda].b];
                assert(lifted.op==Op::Bound && lifted.a==5);
                values[n-1]=saved;
            }
            // A longer spine than the environment machine's fixed stack.
            auto before=k.env_calls;
            Id long_app=lam(var(0));
            for (unsigned j=0;j<33;++j) long_app=k.apply(long_app,var(0));
            check(long_app,1);
            assert(k.env_calls==before);
            k.end_declaration(mark);
        }
        assert(k.env_calls && k.env_beta && k.env_let && !k.oracle_cancel);
        assert(k.env_calls==k.oracle_ids+k.oracle_shapes);
        std::cout<<"checked="<<tested<<" reductions="<<k.env_calls
                 <<" same_id="<<k.oracle_ids<<" same_shape="<<k.oracle_shapes<<"\n";
    }
};
}
int main(){arena::BatchCallTests::run(*std::make_unique<arena::Kernel>());}
