// Unit tests for the first-use specialization experiment.
#ifdef NDEBUG
#error "Use assertions for this test"
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        k.batch_checked_application = k.batch_infer_application = true;
        k.memoize_batch_open = k.memoize_fused_open = true;
        k.memoize_inference = true;
        const Id u = k.load_level(LevelKind::Param,11);
        const Id v = k.load_level(LevelKind::Param,12);
        const Id su = k.load_level(LevelKind::Succ,u);
        const Id sv = k.load_level(LevelKind::Succ,v);
        k.arguments = {su,sv, u,v, sv,su};
        auto sort = [&](Id level){return k.make(Op::Sort,level);};
        auto var = [&](Id index){return k.make(Op::Bound,index);};
        auto pi = [&](Id a,Id b){return k.make(Op::Pi,a,b);};
        Id A = sort(u), B = sort(v);
        // (T : Sort u) -> T -> T -> T. Instantiate u with succ u in
        // a caller whose own u must not be substituted a second time.
        Id dependent = pi(A,pi(var(0),pi(var(1),var(2))));
        Id delayed = pi(A,k.make(Op::Let,A,var(0),pi(var(0),pi(var(1),var(2)))));
        k.env.emplace(71,Decl{DeclKind::Axiom,71,dependent,missing,{11}});
        k.env.emplace(72,Decl{DeclKind::Axiom,72,delayed,missing,{11}});
        Id fn = k.make(Op::Const,71,0,1);
        Id alias = k.make(Op::Const,72,0,1);
        Id badCount = k.make(Op::Const,71,0,2);
        Id badLevel = k.make(Op::Const,71,1,1);
        Id pair = k.make(Op::Const,81,2,2);
        Id shared = k.apply(k.apply(pair,var(1)),var(0));
        Id body = k.make(Op::Lam,A,k.apply(shared,shared));
        Decl def{DeclKind::Def,82,A,body,{11,12}};
        auto begin = [&] {
            auto s = k.begin_declaration({11});
            k.input_levels = s.levels;
            k.testing_body = true;
            return s;
        };
        auto infer3 = [&](Id head, bool wrong=false) {
            auto x = k.local(A);
            auto y = wrong ? k.local(B) : k.local(A);
            return k.infer_application_telescope(k.apply(k.apply(k.apply(head,A),x),y),0);
        };
        for (Id head : {badLevel,badCount}) {
            auto s = begin();
            bool rejected = false;
            try { infer3(head); } catch (const Invalid&) { rejected=true; }
            assert(rejected);
            k.end_declaration(s);
        }
        for (Id head : {fn,alias}) {
            auto s = begin();
            auto calls = k.root_calls;
            const auto result = k.terms[infer3(head)];
            assert(result.op==Op::Sort && result.a==u);
            assert(k.root_calls>calls);
            bool stopped=false;
            try { infer3(head,true); } catch (const Invalid&) { stopped=true; }
            catch (const Decline&) { stopped=true; }
            assert(stopped);
            k.end_declaration(s);
        }
        // A cold miss is not an expression and must never appear in the
        // local cache. A second request must be able to build a real node.
        auto s = begin();
        Id first = k.instantiate<true,true>(body,def.params,0,0);
        assert(first==missing && k.pending.empty());
        Id whole = k.instantiate(body,def.params,0,0);
        assert(whole!=missing && k.terms[whole].op==Op::Lam);
        k.end_declaration(s);
        for (Id offset : {0u,4u,0u}) {
            s = begin();
            // The loose argument is lifted under the lambda. Its universe
            // and the caller's index must both survive the substitution.
            std::array<Id,1> args{k.apply(A,var(0))};
            Id result = k.open_specialized(body,def,offset,args,0);
            auto lam = k.terms[result];
            assert(lam.op==Op::Lam && k.terms[lam.a].a==k.arguments[offset]);
            auto app = k.terms[lam.b];
            assert(app.op==Op::App && app.a==app.b);
            auto inner = k.terms[app.a];
            assert(inner.op==Op::App && k.terms[inner.b].op==Op::Bound && k.terms[inner.b].a==0);
            auto left = k.terms[inner.a];
            auto c = k.terms[left.a], arg = k.terms[left.b];
            assert(c.op==Op::Const && k.arguments[c.b]==k.arguments[offset]);
            assert(k.arguments[c.b+1]==k.arguments[offset+1]);
            assert(arg.op==Op::App && arg.a==A && k.terms[arg.b].op==Op::Bound && k.terms[arg.b].a==1);
            auto reference = k.open_many(k.instantiate(body,def.params,offset,0),args,0);
            assert(k.compare(result,reference,0,false,false));
            k.end_declaration(s);
        }
        s = begin();
        k.fuel = 1;
        bool limited = false;
        try { k.open_specialized(body,def,0,std::array<Id,1>{A},0); }
        catch (const Decline&) { limited=true; }
        assert(limited && k.pending.empty());
        k.end_declaration(s);
        std::cout<<"OK cold specialization, dependent types, lifting and rollback\n";
    }
};
}

int main() { arena::BatchCallTests::run(*std::make_unique<arena::Kernel>()); }
