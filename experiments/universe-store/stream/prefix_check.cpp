#ifdef NDEBUG
#error enable assertions when testing the prefix interpreter
#endif
#define SCOPECHECK_TEST_PREFIX
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>
#include <iostream>
#include <tuple>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        k.memoize_batch_open = true;
        k.prune_substitution = true;
        Id b0=k.make(Op::Bound,0), b1=k.make(Op::Bound,1);
        Id base=k.make(Op::Nat,2), live=k.make(Op::Nat,3);
        Id high=k.make(Op::Bound,31);
        Id f=k.apply(b0,b1);
        Id nested=k.make(Op::Lam,b0,k.make(Op::Pi,b1,k.make(Op::Bound,2)));
        Id wide=k.apply(high,k.make(Op::Proj,1,0,f));
        Id let=b0, left=b0;
        // Three live edges per Let. The nested body refers above the new binder.
        for (unsigned i=0;i<100;i++) {
            let=k.make(Op::Let,let,b0,b1);
            left=k.apply(left,b0);
        }
        std::array<Id,32> args{};
        args.fill(base);
        args.front()=live;
        size_t tests=0;
        for (Id root : {f,wide,nested,let,left,k.apply(let,let)})
        for (Id tail : {live,b0})
        for (unsigned n : {1u,2u,32u})
        for (unsigned threshold : {0u,1u,2u,63u,64u,65u})
        for (unsigned depth : {4u,447u,448u,511u})
        for (unsigned limit : {1u,193u,194u,10000u})
        for (unsigned floor : {0u,100u}) {
            args.back()=tail;
            auto span=std::span(args).first(n);
            auto check=[&](bool test) {
                auto saved=k.begin_declaration({});
                k.spine_fuel_floor=floor;
                k.fuel=limit+floor;
                k.batch_open_threshold=threshold;
                k.plans[(root*2654435761u)>>16]={};
                unsigned status=0;
                Id result=missing;
                try {
                    if (test) result=k.planned_open(root,span,depth);
                    else { k.begin_batch_open(); result=k.open_batch_term(root,span,0,depth); }
                } catch(const Kernel::SpineSearchLimit&) { status=1; }
                  catch(const Decline&) { status=2; }
                std::vector<std::array<Id,6>> trace;
                for(Id i=saved.terms; i<k.terms.size(); ++i) {
                    Expr e=k.terms[i];
                    trace.push_back({Id(e.op),e.loose,e.polymorphic,e.a,e.b,e.c});
                }
                auto out=std::make_tuple(result,status,k.fuel,k.batch_open_until_cache,std::move(trace));
                k.end_declaration(saved);
                return out;
            };
            auto old=check(false);
            auto fresh=check(true);
            assert(old==fresh);
            ++tests;
        }
        std::cout<<"prefix cases "<<tests<<" OK\n";
    }
};
}
int main(){arena::BatchCallTests::run(*std::make_unique<arena::Kernel>());}
