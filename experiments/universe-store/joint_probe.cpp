#ifdef NDEBUG
#error Build with assertions
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        using V=Kernel::TypeView;
        Id domain=k.make(Op::Sort,0);
        auto var=[&](Id i){return k.make(Op::Bound,i);};
        unsigned checks=0;
        for (Id generation=0; generation<4; ++generation) {
            auto mark=k.begin_declaration({});
            auto a=k.local(domain), b=k.local(domain);
            std::array<Id,24> args;
            for (auto& v:args) v=k.local(domain);
            auto test=[&](V x, V y, bool expected) {
                k.fuel=8000000;
                unsigned budget=32;
                bool exact=k.view_equal(x,y,0,budget);
                assert(exact==expected);
                auto left=k.realize_view(x,1), right=k.realize_view(y,1);
                assert(k.same_shape(left,right,1)==expected);
                ++checks;
            };
            for (Id n=1;n<=24;++n) {
                auto values=std::span(args).first(n);
                for (Id j=0;j<n;++j) {
                    auto changed=args;
                    changed[n-1-j]=b;
                    V other{var(j),std::span(changed).first(n)};
                    test({var(j),values},other,false);
                    test({var(j),values},{args[n-1-j],{}},true);
                    for (Op op:{Op::Pi,Op::Lam}) {
                        // #0 is now local to the innermost binder.
                        Id body=k.make(op,var(j),k.apply(var(j+1),var(0)));
                        Id reference=k.make(op,args[n-1-j],k.apply(args[n-1-j],var(0)));
                        test({body,values},{reference,{}},true);
                        test({body,values},{body,other.env},false);
                        Id bad=k.make(op,args[n-1-j],k.apply(var(0),var(0)));
                        test({body,values},{bad,{}},false);
                    }
                }
            }
            test({a,{}},{b,{}},false);
            test({domain,{}},{k.make(Op::Sort,k.level(LevelKind::Succ,0)),{}},false);
            unsigned budget=32;
            std::array<Id,1> open{var(0)};
            assert(!k.view_equal({var(0),open},{var(0),open},0,budget));
            assert(!k.view_equal({var(1),{}},{var(1),{}},0,budget));
            budget=1;
            Id app=k.apply(a,var(0));
            assert(!k.view_equal({app,args},{app,args},0,budget));
            auto& slot=k.verified_views[0];
            slot={k.epoch,a,b,1};
            k.end_declaration(mark);
            // Entries with recycled local IDs cannot survive an attempt.
            auto fresh=k.begin_declaration({});
            assert(slot.epoch!=k.epoch);
            k.end_declaration(fresh);
        }
        k.epoch=~Id{0};
        k.verified_views[0].epoch=1;
        k.set_params({});
        assert(k.epoch==1 && k.verified_views[0].epoch==0);
        std::cout<<"view checks="<<checks<<" OK\n";
    }
};
}
int main(){arena::BatchCallTests::run(*std::make_unique<arena::Kernel>());}
