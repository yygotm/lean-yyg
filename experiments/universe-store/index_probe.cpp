// Run only on the shared-ID experiment, with assertions enabled.
#ifdef NDEBUG
#error "Use assertions for this test"
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>

namespace arena {
struct BatchCallTests {
    static void collisions(Kernel& k) {
        // Fill a complete window, then force every key to start at slot 0.
        Kernel::StructuralIndex table(4, 0);
        for (Id i = 0; i < 16; ++i)
            assert(table.lookup(0, [=](Id v){ return v == i; }, i) == missing);
        assert(table.lookup(0, [](Id){ return false; }, 42) == missing);
        assert(table.lookup(0, [](Id v){ return v == 15; }) == 15);

        Id a = k.load_level(LevelKind::Param, 31);
        Id b = k.load_level(LevelKind::Param, 32);
        Id ab = k.load_level(LevelKind::Max, a, b);
        k.arguments = {a,b, b,a, a,b};
        Id x = k.make(Op::Const, 45, 0, 2);
        Id y = k.make(Op::Const, 45, 2, 2);
        Id app = k.make(Op::App, x, y);
        Id let = k.make(Op::Let, x, y, x);
        Id proj = k.make(Op::Proj, 45, 1, x);
        auto s = k.begin_declaration({31,32});
        assert(k.make(Op::Const,45,4,2) == x);
        assert(k.make(Op::Const,45,2,2) == y && x != y);
        assert(k.make(Op::Const,45,0,1) != x);
        assert(k.make(Op::Const,46,0,2) != x);
        assert(k.make(Op::App,x,y) == app);
        assert(k.make(Op::App,y,x) != app);
        assert(k.make(Op::Pi,x,y) != app);
        assert(k.make(Op::Let,x,y,y) != let);
        assert(k.make(Op::Proj,45,1,y) != proj);
        assert(k.make(Op::Proj,45,2,x) != proj);
        assert(k.level(LevelKind::Max,a,b) == ab);
        assert(k.level(LevelKind::Max,b,a) != ab);
        assert(k.level(LevelKind::IMax,a,b) != ab);
        assert(k.make(Op::Local,0) >= s.terms);
        k.end_declaration(s);

        // Force both indices to rebuild. Scratch nodes from the previous
        // attempt must not survive rehashing.
        auto old_nodes = k.indexed_terms.slots.size();
        auto old_levels = k.indexed_levels.slots.size();
        for (Id i = 0; i < old_nodes/2; ++i) k.make(Op::Nat,i);
        for (Id i = 0; i < old_levels/2; ++i) k.load_level(LevelKind::Param,100+i);
        s = k.begin_declaration({31,32});
        assert(k.indexed_terms.slots.size() > old_nodes);
        assert(k.indexed_levels.slots.size() > old_levels);
        assert(k.make(Op::Const,45,4,2) == x);
        assert(k.make(Op::App,x,y) == app);
        assert(k.level(LevelKind::Max,a,b) == ab);
        assert(k.match_node(Op::Let,x,y,y) == missing);
        assert(k.match_level(LevelKind::Max,b,a) == missing);
        k.end_declaration(s);
    }

    static void failed_body(Kernel& k) {
        Id u = k.load_level(LevelKind::Param, 91);
        Id poly = k.make(Op::Sort,u), prop = k.make(Op::Sort,0);
        Id type = poly;
        for (int i=0; i<8; ++i) type = k.make(Op::Pi,poly,type);
        k.check(Decl{DeclKind::Axiom,51,type,missing,{91}});
        Id start = k.arguments.size();
        k.arguments.push_back(0);
        Id value = k.make(Op::Const,51,start,1);
        auto before = k.terms.bottom;
        for (int i=0; i<2; ++i) {
            bool failed = false;
            try { k.check_body(Decl{DeclKind::Def,52,prop,value,{}}); }
            catch (const Decline&) { failed = true; }
            catch (const Invalid&) { failed = true; }
            assert(failed && k.pending.empty() && !k.in_declaration);
            assert(k.terms.bottom == before && !k.promotions && !k.root_hits);
        }
        Id correct = prop;
        for (int i=0; i<8; ++i) correct = k.make(Op::Pi,prop,correct);
        k.check(Decl{DeclKind::Def,53,correct,value,{}});
        assert(k.promotions == 1);
        k.check(Decl{DeclKind::Def,54,correct,value,{}});
        assert(k.root_hits == 1);
    }

    static void rollback(Kernel& k) {
        auto s = k.begin_declaration({});
        k.input_levels = s.levels;
        auto low = k.terms.bottom, high = k.levels.bottom;
        Id l = k.load_level(LevelKind::Succ,0);
        k.arguments.push_back(l);
        Id child = k.make(Op::Const,71,0,1);
        Id bad = k.make(Op::Pi,child,k.local(child));
        auto stage = [&](Id slot, Id result) {
            Kernel::RootKey key{slot,0};
            k.published[slot] = {key,k.epoch};
            k.pending.push_back({key,slot,result,10});
        };
        // Pin the first child and its level, then fail on the local.
        stage(0,bad);
        k.publish_roots(s);
        assert(k.terms.bottom == low && k.levels.bottom == high);
        assert(k.arguments.empty() && k.saved_args.empty() && !k.persistent_args);
        assert(k.published[0].result == missing);
        assert(k.match_level(LevelKind::Succ,0,0) == missing);
        assert(k.match_const(71,std::array<Id,1>{high-1}) == missing);
        k.end_declaration(s);

        // Numeric scratch IDs are identical but the new objects differ.
        s = k.begin_declaration({});
        k.input_levels = s.levels;
        Id next = k.load_level(LevelKind::Param,75);
        Id replace = k.make(Op::Sort,next);
        assert(l == next && child == replace);
        Id bad2 = k.make(Op::Pi,replace,k.local(replace));
        stage(0,bad2);
        stage(1,replace);
        k.publish_roots(s);
        assert(k.published[0].result == missing);
        assert(k.terms.bottom == low-1 && k.levels.bottom == high-1);
        assert(k.published[1].result == low-1);
        k.end_declaration(s);
        s = k.begin_declaration({});
        assert(k.match_level(LevelKind::Succ,0,0) == missing);
        assert(k.match_level(LevelKind::Param,75,0) == high-1);
        assert(k.make(Op::Sort,high-1) == low-1);
        assert(k.match_const(71,std::array<Id,1>{high-1}) == missing);
        assert(k.frontier_of(low-1) == 0);
        k.end_declaration(s);
    }
};
}

int main() {
    using namespace arena;
    for (auto test : {BatchCallTests::collisions, BatchCallTests::failed_body, BatchCallTests::rollback})
        test(*std::make_unique<Kernel>());
    std::cout << "OK collisions, failed declaration, rollback and ID reuse\n";
}
