#pragma once

#include "inductive.hpp"

namespace arena {

inline void Kernel::check_quotient(Decl decl, QuotKind kind, bool legacy) {
    if (!eq_certified) throw Decline("quotient requires the certified Eq inductive");
    auto idx = static_cast<size_t>(kind);
    Json::require(idx == quot_count && decl.name == quot_names[idx], "wrong quotient primitive order or name");
    auto saved = begin_declaration(decl.params);
    ensure_fresh(decl.name);
    Json::require(decl.params.size() == (kind == QuotKind::Lift ? 2u : 1u), "wrong quotient universes");
    Id u = level(LevelKind::Param, decl.params[0]);
    Id prop = make(Op::Sort, 0);
    Id alpha = local(make(Op::Sort, u));
    auto arrow = [&](Id domain, Id result) { return make(Op::Pi, domain, result); };
    Id relation = local(arrow(alpha, arrow(alpha, prop)));
    auto unary_const = [&](Id name, Id univ) {
        auto offset = static_cast<Id>(arguments.size());
        arguments.push_back(univ);
        return make(Op::Const, name, offset, 1);
    };
    Id quotient = apply(apply(unary_const(quot_names[0], u), alpha), relation);
    Id a = local(alpha);
    Id result;
    switch (kind) {
    case QuotKind::Type:
        result = abstract(Op::Pi, {alpha, relation},
                          make(Op::Sort, legacy ? u : level(LevelKind::Max, level(LevelKind::Succ, 0), u)));
        break;
    case QuotKind::Mk:
        result = abstract(Op::Pi, {alpha, relation, a}, quotient);
        break;
    case QuotKind::Lift: {
        Id v = level(LevelKind::Param, decl.params[1]);
        Id beta = local(make(Op::Sort, v));
        Id f = local(arrow(alpha, beta));
        Id b = local(alpha);
        Id equal = apply_all(unary_const(eq_name, v), {beta, apply(f, a), apply(f, b)});
        Id condition = abstract(Op::Pi, {a, b}, arrow(apply_all(relation, {a, b}), equal));
        result = abstract(Op::Pi, {alpha, relation, beta, f}, arrow(condition, arrow(quotient, beta)));
        break;
    }
    case QuotKind::Ind: {
        Id motive = local(arrow(quotient, prop));
        Id representative = apply_all(unary_const(quot_names[1], u), {alpha, relation, a});
        Id minor = abstract(Op::Pi, {a}, apply(motive, representative));
        Id major = local(quotient);
        Id target = abstract(Op::Pi, {major}, apply(motive, major));
        result = abstract(Op::Pi, {alpha, relation, motive}, arrow(minor, target));
        break;
    }
    default: throw Decline("unsupported quotient primitive");
    }
    if (!same_shape(result, decl.type, 0)) throw Decline("quotient type differs from derived telescope");
    end_declaration(saved);
    env.emplace(decl.name, std::move(decl));
    ++quot_count;
}

inline Id Kernel::reduce_quotient(Id fn, Id arg, unsigned depth, bool delta) {
    auto e = terms[fn];
    auto h = terms[e.op == Op::App ? e.c : fn];
    if (h.op != Op::Const || (h.a != quot_names[2] && h.a != quot_names[3])) return missing;
    size_t count = h.a == quot_names[2] ? 5 : 4;
    Id f = missing;
    for (size_t i = count; i != 0; --i) {
        auto app = terms[fn];
        if (app.op != Op::App) return missing;
        if (i == 4) f = app.b;
        fn = app.a;
    }
    if (terms[fn].op == Op::App) return missing;
    auto applied = terms[whnf(arg, depth + 1, delta)];
    if (applied.op != Op::App) return missing;
    auto ctor = terms[applied.c];
    if (ctor.op != Op::Const || ctor.a != quot_names[1]) return missing;
    auto r = terms[applied.a];
    if (r.op != Op::App) return missing;
    auto a = terms[r.a];
    if (a.op != Op::App || a.a != applied.c) return missing;
    return apply(f, applied.b);
}

} // namespace arena
