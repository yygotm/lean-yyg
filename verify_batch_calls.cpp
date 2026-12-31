// Linux unit checks for the substitution cache. Exercise budgets directly,
// without relying on which proof the conversion heuristic explores first.
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <iostream>

namespace arena {
struct BatchCallTests {
    static void check(bool ok, const char* message) {
        if (!ok) throw std::runtime_error(message);
    }
    static void run(Kernel& k) {
        k.enable_batch_calls(12);
        k.batch_calls.resize(1); // Every pair of different keys collides.
        k.memoize_batch_open = true;
        k.batch_open_threshold = 64;
        Id a = k.make(Op::Nat, 3), b = k.make(Op::Nat, 4);
        Id zero = k.make(Op::Bound, 0), one = k.make(Op::Bound, 1);
        Id pair = k.make(Op::App, one, zero);
        Id swapped = k.make(Op::App, zero, one);
        Id large = k.make(Op::App, k.make(Op::Bound, 12), zero);
        Id under = k.make(Op::Lam, a, k.make(Op::App, k.make(Op::Bound, 2), one));
        auto saved = k.begin_declaration({});
        std::array args{a, b};
        auto before = k.fuel;
        Id first = k.open_many(pair, args, 0);
        auto work = before - k.fuel;
        check(work == 3 && k.terms[first].a == a && k.terms[first].b == b, "argument order");
        check(k.open_many(pair, std::array{b, a, b}, 0) == first && k.reused_batch_calls == 1 &&
              before - k.fuel == 2 * work && k.charged_batch_work == work, "trim and charge");
        Id reversed = k.open_many(pair, std::array{b, a}, 0);
        check(k.terms[reversed].a == b && k.terms[reversed].b == a &&
              k.reused_batch_calls == 1, "collision with different values");
        Id partial = k.open_many(pair, std::array{b}, 0);
        check(k.terms[k.terms[partial].a].op == Op::Bound &&
              k.terms[k.terms[partial].a].a == 0, "short substitution");
        Id lifted = k.open_many(under, std::array{one, zero}, 0);
        auto app = k.terms[k.terms[lifted].b];
        check(k.terms[app.a].a == 2 && k.terms[app.b].a == 1, "capture under lambda");
        check(k.open_many(under, std::array{one, zero}, 2) == lifted, "safe deeper reuse");
        auto prior = k.reused_batch_calls;
        std::array<Id, 13> long_args{};
        long_args.fill(a);
        k.open_many(large, long_args, 0);
        k.open_many(large, long_args, 0);
        check(k.reused_batch_calls == prior, "thirteenth argument must bypass");
        k.open_many(pair, args, 0);
        Id other = k.open_many(swapped, args, 0);
        check(k.terms[other].a == b && k.terms[other].b == a &&
              k.reused_batch_calls == prior, "different root at same slot");
        k.open_many(pair, args, 0);
        auto hits = k.reused_batch_calls;
        auto decline = [&](unsigned depth, const char* reason) {
            try { k.open_many(pair, args, depth); }
            catch (const Decline& failure) {
                check(std::string_view(failure.what()) == reason, "wrong decline reason");
                return;
            }
            throw std::runtime_error("cache bypassed a limit");
        };
        decline(Kernel::max_depth - 1, "kernel recursion depth limit");
        k.fuel = work - 1;
        decline(0, "kernel work limit");
        k.fuel = work;
        k.open_many(pair, args, 0);
        check(!k.fuel && k.reused_batch_calls == hits, "exact fuel boundary");
        k.bounded_spine_search = true;
        k.spine_fuel_floor = 100;
        k.fuel = 100 + work - 1;
        bool threw = false;
        try { k.open_many(pair, args, 0); }
        catch (const Kernel::SpineSearchLimit&) { threw = true; }
        check(threw && k.fuel == 100, "hard spine limit");
        k.soft_spine_limit = k.stop_expired_whnf = true;
        k.fuel = 100 + work - 1;
        k.open_many(pair, args, 0);
        check(k.spine_expired && k.cancel_whnf && k.fuel == 99 &&
              k.reused_batch_calls == hits, "soft spine limit");
        k.cancel_whnf = k.spine_expired = false;
        k.fuel = 100 + work - 1;
        k.open_many(swapped, args, 0);
        check(k.spine_expired && k.batch_calls[0].term == pair, "interrupted miss published");
        k.cancel_whnf = k.spine_expired = false;
        k.fuel = 100 + work;
        k.open_many(pair, args, 0);
        check(!k.spine_expired && k.fuel == 100 && k.reused_batch_calls == hits,
              "exact spine boundary");
        k.spine_fuel_floor = 0;
        k.fuel = 100;
        k.batch_call_limit = 1;
        k.open_many(pair, args, 0);
        check(k.reused_batch_calls == hits, "oversized key");
        k.batch_call_limit = Kernel::batch_call_capacity;
        k.end_declaration(saved);
        saved = k.begin_declaration({});
        Id local = k.local(a);
        k.open_many(pair, std::array{local, b}, 0);
        k.end_declaration(saved);
        saved = k.begin_declaration({});
        check(k.local(b) == local, "fixture must recycle the local ID");
        Id fresh = k.open_many(pair, std::array{local, b}, 0);
        check(k.reused_batch_calls == hits && k.terms.at(fresh).a == local, "stale local ID");
        k.end_declaration(saved);
        k.epoch = std::numeric_limits<Id>::max();
        k.batch_calls[0].epoch = 1;
        saved = k.begin_declaration({});
        check(!k.batch_calls[0].epoch, "generation wrap");
        k.end_declaration(saved);
    }
};
}

int main() {
    auto kernel = std::make_unique<arena::Kernel>();
    arena::BatchCallTests::run(*kernel);
    std::cout << "batch call checks passed\n";
}
