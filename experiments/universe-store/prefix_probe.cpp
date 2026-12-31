// Isolate WHNF and already-checked inference in the experimental kernel.
#ifdef NDEBUG
#error "Use assertions for this test"
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        k.measure_steps = k.memoize_conversion = k.checked_conversion_inference = true;
        k.memoize_inference = true;
        auto ty = k.make(Op::Sort,0);
        auto a = k.make(Op::Nat,3), b = k.make(Op::Nat,4);
        auto v0 = k.make(Op::Bound,0), v1 = k.make(Op::Bound,1);
        auto lam = [&](Id x){ return k.make(Op::Lam,ty,x); };
        auto hide = [&](Id x){ return k.make(Op::Let,ty,x,v0); };
        auto apps = [&](Id x, std::initializer_list<Id> args) {
            for (auto arg : args) x = k.apply(x,arg);
            return x;
        };
        auto first = hide(lam(lam(v1)));
        auto left = apps(first,{a,b}), right = apps(hide(lam(lam(v0))),{a,b});
        auto identity = lam(v0);
        auto partial = apps(first,{identity,b});
        auto extra = k.apply(partial,a);
        auto large = k.make(Op::Bound,32);
        for (int i=0; i<33; ++i) large = lam(large);
        large = k.apply(hide(large),a);
        for (int i=1; i<33; ++i) large = k.apply(large,b);
        auto cached = [&](Id t, Id mode) {
            auto& slot = k.cache_slot(k.normal_cache,k.wide_normal,t*2654435761u,mode);
            return slot.epoch==k.epoch && slot.term==t && slot.mode==mode ? slot.result : missing;
        };
        auto beta = [&]{ return k.measured_steps[static_cast<size_t>(Kernel::Work::Beta)]; };
        auto s = k.begin_declaration({});
        auto count = k.prefix_groups, before = beta();
        assert(k.whnf(left,0,true)==a && k.prefix_groups==count+1 && beta()==before+2);
        assert(k.whnf(right,0,true)==b);
        assert(k.whnf(extra,0,true)==a && cached(partial,1)==identity);
        assert(k.whnf(large,0,true)==a);
        k.end_declaration(s);
        for (bool deferred : {false,true}) {
            s = k.begin_declaration({});
            count = k.prefix_groups;
            k.in_deferred_body = deferred;
            assert(k.whnf(left,deferred ? 0 : Kernel::max_depth/2,true)==a);
            assert(k.prefix_groups==count);
            k.in_deferred_body = false;
            k.end_declaration(s);
        }
        k.soft_spine_limit = k.stop_expired_whnf = true;
        unsigned cancelled = 0;
        for (unsigned budget=1; budget<=32; ++budget) {
            s = k.begin_declaration({});
            k.spine_fuel_floor = k.fuel-budget;
            Id got = k.whnf(extra,0,true);
            if (k.spine_expired) {
                ++cancelled;
                assert(cached(extra,1)==missing);
                assert(cached(partial,1)==missing || cached(partial,1)==identity);
            } else assert(got==a);
            k.spine_fuel_floor = 0;
            k.cancel_whnf = k.spine_expired = false;
            assert(k.whnf(extra,0,true)==a);
            k.end_declaration(s);
        }
        assert(cancelled>0 && cancelled<32);
        s = k.begin_declaration({});
        k.fuel = 1;
        try { k.whnf(left,0,true); assert(false); } catch (const Decline&) {}
        assert(cached(left,1)==missing);
        k.end_declaration(s);

        // These internal fixtures model an already installed quotient package
        // and arithmetic rule. No certification path in the checker is changed.
        k.quot_names = {60,61,62,63};
        k.quot_count = 4;
        auto repr = apps(k.make(Op::Const,61),{ty,ty,a});
        auto f = lam(lam(lam(k.make(Op::Bound,2))));
        auto q = apps(k.make(Op::Const,63),{ty,ty,ty,f,repr,b,b});
        k.nat_add = 80;
        k.add_certified = k.hold_numeric_head = k.hold_blocked_arithmetic = true;
        k.env.emplace(80,Decl{DeclKind::Axiom,80,ty});
        auto plus = k.make(Op::Const,80);
        auto sum = apps(hide(lam(lam(plus))),{a,b,a,b});
        auto inc = k.apply(plus,a);
        for (bool cache : {false,true}) for (bool batch : {false,true}) {
            k.memoize_conversion = cache;
            k.batch_beta = batch;
            s = k.begin_declaration({});
            count = k.prefix_groups;
            assert(k.whnf(q,0,false)==a);
            auto n = k.terms[k.whnf(sum,0,true)];
            assert(n.op==Op::Nat && n.a==7);
            assert(k.whnf(inc,0,true,true)==inc);
            auto blocked = k.apply(inc,k.local(ty));
            assert(k.whnf(blocked,0,true,true)==blocked);
            if (!cache) assert(k.prefix_groups==count);
            if (cache && batch) assert(k.prefix_groups>count);
            k.end_declaration(s);
        }
        auto u = k.load_level(LevelKind::Param,41);
        auto one = k.load_level(LevelKind::Succ,0);
        k.arguments = {0,one};
        auto pi = [&](Id x, Id y){ return k.make(Op::Pi,x,y); };
        auto sort = k.make(Op::Sort,u);
        k.env.emplace(90,Decl{DeclKind::Axiom,90,pi(sort,pi(v0,v1)),missing,{41}});
        k.env.emplace(91,Decl{DeclKind::Axiom,91,pi(ty,pi(ty,sort)),missing,{41}});
        k.env.emplace(92,Decl{DeclKind::Axiom,92,pi(ty,hide(pi(ty,ty)))});
        auto call = [&](Id name, Id start, Id arity=1) {
            return apps(k.make(Op::Const,name,start,arity),{ty,a});
        };
        auto dep = call(90,0), lo = call(91,0), hi = call(91,1);
        auto fallback = call(92,0,0), bad = call(91,0,0);
        for (bool telescope : {false,true}) {
            k.batch_checked_application = telescope;
            s = k.begin_declaration({});
            assert(k.infer_checked_term(dep,0)==ty);
            for (auto [term,level] : {std::pair{lo,Id(0)},std::pair{hi,one},std::pair{fallback,Id(0)}}) {
                auto t = k.terms[k.infer_checked_term(term,0)];
                assert(t.op==Op::Sort && t.a==level);
            }
            try { k.infer_checked_term(bad,0); assert(false); } catch (const Invalid&) {}
            k.end_declaration(s);
        }
        std::cout << "OK cancelled=" << cancelled << " groups=" << k.prefix_groups << "\n";
    }
};
}

int main() { arena::BatchCallTests::run(*std::make_unique<arena::Kernel>()); }
