#pragma once

#include "kernel.hpp"

namespace arena {

inline bool Kernel::mentions(Id id, Id name, unsigned depth) {
    step(depth);
    auto e = terms[id];
    switch (e.op) {
    case Op::Const: return e.a == name;
    case Op::App: case Op::Lam: case Op::Pi:
        return mentions(e.a, name, depth + 1) || mentions(e.b, name, depth + 1);
    case Op::Let:
        return mentions(e.a, name, depth + 1) || mentions(e.b, name, depth + 1) ||
               mentions(e.c, name, depth + 1);
    case Op::Proj: return e.a == name || mentions(e.c, name, depth + 1);
    default: return false;
    }
}

inline bool Kernel::same_shape(Id a, Id b, unsigned depth) {
    if (a == b) return true;
    step(depth);
    auto x = terms[a], y = terms[b];
    if (x.op != y.op) return false;
    switch (x.op) {
    case Op::Bound: case Op::Local: return x.a == y.a;
    case Op::Nat: case Op::BigNat: case Op::BinaryNat: return natural_equal(x, y);
    case Op::String: case Op::Bytes: return literal_values[x.a] == literal_values[y.a];
    case Op::Sort:
        validate_level(x.a, depth + 1);
        validate_level(y.a, depth + 1);
        return structural_level(x.a, y.a, depth + 1);
    case Op::Const:
        if (x.a != y.a || x.c != y.c) return false;
        for (Id i = 0; i < x.c; ++i)
            if (!structural_level(arguments[x.b + i], arguments[y.b + i], depth + 1)) return false;
        return true;
    case Op::App: case Op::Lam: case Op::Pi:
        return same_shape(x.a, y.a, depth + 1) && same_shape(x.b, y.b, depth + 1);
    case Op::Let:
        return same_shape(x.a, y.a, depth + 1) && same_shape(x.b, y.b, depth + 1) &&
               same_shape(x.c, y.c, depth + 1);
    case Op::Proj: return x.a == y.a && x.b == y.b && same_shape(x.c, y.c, depth + 1);
    default: return false;
    }
}

inline Id Kernel::parameter_domain(Id domain) {
    auto e = terms[domain];
    while (e.op == Op::App) {
        auto fn = terms[e.a];
        Id inner = missing, outer_argument = missing;
        Expr head = fn;
        if (fn.op == Op::Const && (fn.a == out_param || fn.a == semi_out_param)) inner = e.b;
        if (fn.op == Op::App) {
            head = terms[fn.a];
            if (head.op == Op::Const && (head.a == opt_param || head.a == auto_param)) {
                inner = fn.b;
                outer_argument = e.b;
            }
        }
        if (inner == missing) break;
        const auto& wrapper = constant(head);
        if (wrapper.kind != DeclKind::Def) break;
        Id expansion = apply(instantiate(wrapper.value, wrapper.params, head.b, 0), inner);
        if (outer_argument != missing) expansion = apply(expansion, outer_argument);
        if (!compare(expansion, inner, 0, false, false)) break;
        domain = inner;
        e = terms[domain];
    }
    return domain;
}

inline void Kernel::check_inductive(std::vector<Inductive> groups, std::vector<AuxiliaryRecursor> auxiliaries) {
    bool retry_fields = retry_eta_proof_fields && !eta_proof_fields;
    bool retry_proof_types = retry_recursive_proof_types && !recursive_proof_types;
    if (!retry_fields && !retry_proof_types) {
        check_inductive_once(std::move(groups), std::move(auxiliaries));
        return;
    }
    auto can_retry = [](const Decline& failure) {
        std::string_view reason = failure.what();
        return reason == "conversion outside the implemented rules" || reason == "kernel work limit";
    };
    auto saved = scratch_sizes();
    size_t declarations = env.size();
    bool was_bytes = bytes_certified, was_string = string_certified;
    bool was_eq = eq_certified, was_nat = nat_certified, was_bool = bool_certified;
    try {
        check_inductive_once(groups, auxiliaries);
        return;
    } catch (const Decline& failure) {
        if (!can_retry(failure)) throw;
    }
    // The unchecked families and constructor signatures added for positivity
    // checking belong to this attempt, as do its temporary types and locals.
    // Published recursor and projection rules are installed only on success.
    auto rollback = [&] {
        env.rollback(declarations);
        end_declaration(saved);
        bytes_certified = was_bytes;
        string_certified = was_string;
        eq_certified = was_eq;
        nat_certified = was_nat;
        bool_certified = was_bool;
    };
    rollback();
    struct RestoreInductiveRetry {
        Kernel& kernel;
        bool fields, proofs, wide, failed;
        ~RestoreInductiveRetry() {
            kernel.eta_proof_fields = fields;
            kernel.recursive_proof_types = proofs;
            kernel.wide_cache_active = wide;
            kernel.cache_failed_equalities = failed;
        }
    } restore{*this, eta_proof_fields, recursive_proof_types, wide_cache_active, cache_failed_equalities};
    if (retry_wide_caches) {
        enable_wide_caches();
        cache_failed_equalities = true;
    }
    if (retry_fields) {
        ++inductive_retries;
        eta_proof_fields = true;
        try {
            check_inductive_once(groups, auxiliaries);
            return;
        } catch (const Decline& failure) {
            if (!retry_proof_types || !can_retry(failure)) throw;
        }
        rollback();
    }
    ++inductive_retries;
    recursive_proof_types = true;
    check_inductive_once(std::move(groups), std::move(auxiliaries));
}

inline void Kernel::check_inductive_once(std::vector<Inductive> groups, std::vector<AuxiliaryRecursor> auxiliaries) {
    Json::require(!groups.empty(), "empty inductive block");
    const size_t declared = groups.size();
    groups.reserve(declared + auxiliaries.size());
    const auto& group = groups.front();
    const auto& type = group.type;
    const auto& rec = group.recursor;
    if (groups.size() > 64 || group.parameters > 64) throw Decline("large inductive block");
    auto saved = begin_declaration(type.params);
    struct Family {
        std::vector<Id> indices;
        Id head, term, universe;
        std::vector<Id> constructor_heads;
        Id constructor_parameters = 0;
        Id container = missing;
    };
    std::vector<Family> families;
    std::vector<Id> parameters;
    auto universe_arguments = [&](const std::vector<Id>& params) {
        auto start = static_cast<Id>(arguments.size());
        for (Id param : params) arguments.push_back(level(LevelKind::Param, param));
        return start;
    };
    auto type_args = universe_arguments(type.params);
    auto type_head = [&](Id name) { return make(Op::Const, name, type_args, static_cast<Id>(type.params.size())); };
    for (const auto& member : groups) {
        ensure_fresh(member.type.name);
        Json::require(member.parameters == group.parameters && member.type.params == type.params &&
                      member.impredicative == group.impredicative && member.large_elim == group.large_elim &&
                      member.k == group.k, "inconsistent mutual inductive metadata");
        if (member.indices > 64 || member.constructors.size() > 256) throw Decline("large inductive family");
        sort_of(member.type.type, 0);
        Family family{{}, type_head(member.type.name), missing, missing, {}, member.parameters};
        Id target = member.type.type;
        for (Id i = 0; i < member.parameters + member.indices; ++i) {
            if (terms[target].op != Op::Pi) target = whnf(target, 0, true);
            auto binder = terms[target];
            if (binder.op != Op::Pi) throw Decline("inductive telescope did not expose all parameters and indices");
            Id argument;
            if (i < member.parameters) {
                Id domain = parameter_domain(binder.a);
                if (families.empty()) parameters.push_back(local(domain));
                argument = parameters[i];
                if (!same_shape(domain, locals[terms[argument].a], 0))
                    throw Decline("nonuniform mutual parameter");
            } else {
                argument = local(binder.a);
                family.indices.push_back(argument);
            }
            target = open(binder.b, argument, 0, 0);
        }
        if (terms[target].op != Op::Sort) target = whnf(target, 0, true);
        auto result = terms[target];
        if (result.op != Op::Sort) throw Decline("inductive telescope did not expose a result sort");
        family.universe = result.a;
        if (!families.empty())
            Json::require(level_equal(family.universe, families.front().universe), "different mutual result sorts");
        family.term = apply_all(apply_all(family.head, parameters), family.indices);
        families.push_back(std::move(family));
    }
    Id universe = families.front().universe;
    bool prop = level_equal(universe, 0);
    Id one = level(LevelKind::Succ, 0);
    bool legacy_singleton_elimination = group.legacy && group.large_elim &&
                                        !level_equal(level(LevelKind::Max, one, universe), universe);
    if (group.legacy) {
        // Format 3.1 omits the flags. Infer the conservative projection and
        // eta rules here from the checked family and constructor shape. The
        // checks below still certify the elimination and computation rules.
        for (auto& member : groups) {
            member.impredicative = prop && !member.large_elim;
            member.projections = !member.impredicative && groups.size() == 1 && member.indices == 0 &&
                                 member.constructors.size() == 1 && !member.recursive;
            member.eta = member.projections;
        }
    }
    Json::require(!group.impredicative || prop, "impredicative inductive outside Prop");

    auto mentions_block = [&](Id expression) {
        for (size_t i = 0; i < declared; ++i)
            if (mentions(expression, groups[i].type.name, 0)) return true;
        return false;
    };
    auto check_uniform_occurrences = [&](Id root) {
        std::vector<std::pair<Id, Id>> pending{{root, 0}};
        std::unordered_set<uint64_t> visited;
        while (!pending.empty()) {
            auto [id, depth] = pending.back();
            pending.pop_back();
            if (!visited.insert((static_cast<uint64_t>(id) << 32) | depth).second) continue;
            step(0);
            auto e = terms[id];
            auto head = e.op == Op::App ? terms[e.c] : e;
            bool inductive_head = head.op == Op::Const &&
                std::any_of(groups.begin(), groups.begin() + declared,
                            [&](const Inductive& family) { return family.type.name == head.a; });
            if (inductive_head) {
                std::vector<Id> args;
                for (Id cursor = id; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
                    step(0);
                    args.push_back(terms[cursor].b);
                }
                // Check the raw occurrences before reduction can erase one.
                if (depth < group.parameters || args.size() < group.parameters || head.c != type.params.size())
                    throw Decline("nonuniform inductive occurrence in constructor type");
                for (Id i = 0; i < head.c; ++i) {
                    auto universe_arg = levels[arguments[head.b + i]];
                    if (universe_arg.kind != LevelKind::Param || universe_arg.a != type.params[i])
                        throw Decline("nonuniform inductive universe in constructor type");
                }
                for (Id i = 0; i < group.parameters; ++i) {
                    auto param = terms[args[args.size() - 1 - i]];
                    if (param.op != Op::Bound || param.a != depth - 1 - i)
                        throw Decline("nonuniform inductive parameter in constructor type");
                }
                for (size_t i = 0; i < args.size() - group.parameters; ++i)
                    pending.emplace_back(args[i], depth);
                continue;
            }
            switch (e.op) {
            case Op::App: case Op::Pi: case Op::Lam:
                pending.emplace_back(e.a, depth);
                pending.emplace_back(e.b, depth + (e.op != Op::App));
                break;
            case Op::Let:
                pending.emplace_back(e.a, depth);
                pending.emplace_back(e.b, depth);
                pending.emplace_back(e.c, depth + 1);
                break;
            case Op::Proj: pending.emplace_back(e.c, depth); break;
            default: break;
            }
        }
    };
    auto family_indices = [&](Id expression, size_t member, std::vector<Id>& result_indices) {
        if (member >= declared) return same_shape(expression, families[member].term, 0);
        Id t = expression;
        for (Id i = 0; i < groups[member].indices; ++i) {
            if (terms[t].op != Op::App) return false;
            result_indices.push_back(terms[t].b);
            t = terms[t].a;
        }
        for (auto p = parameters.rbegin(); p != parameters.rend(); ++p) {
            if (terms[t].op != Op::App || !same_shape(terms[t].b, *p, 0)) return false;
            t = terms[t].a;
        }
        if (!same_shape(t, families[member].head, 0)) return false;
        std::reverse(result_indices.begin(), result_indices.end());
        return true;
    };
    auto discover_nested = [&](Id term) {
        size_t slot = groups.size() - declared;
        if (slot == auxiliaries.size()) {
            if (profiling) {
                unsigned budget = 96;
                profiling->inferred_shape = describe(term, budget);
                for (size_t previous = declared; previous < groups.size(); ++previous) {
                    budget = 96;
                    profiling->expected_shape += ' ' + describe(families[previous].term, budget);
                }
            }
            throw Decline("indirect recursive field");
        }
        if (terms[term].loose || frontier_of(term) > (parameters.empty() ? 0 : terms[parameters.back()].a + 1))
            throw Decline("nested family depends on a constructor-local variable");
        Id head = term;
        std::vector<Id> args;
        while (terms[head].op == Op::App) {
            args.push_back(terms[head].b);
            head = terms[head].a;
        }
        auto constant_head = terms[head];
        if (constant_head.op != Op::Const) throw Decline("nested field is not an inductive application");
        auto known = containers.find(constant_head.a);
        if (known == containers.end() || args.size() != known->second.parameters) {
            if (profiling) {
                unsigned budget = 96;
                profiling->inferred_shape = describe(term, budget);
            }
            throw Decline("nested container requires a checked unindexed single-family declaration");
        }
        std::reverse(args.begin(), args.end());
        auto& exported = auxiliaries[slot];
        if (exported.indices != 0) throw Decline("indexed nested container");
        Id nested_universe = sort_of(term, 0);
        if (!level_equal(nested_universe, universe)) throw Decline("nested family has a different result sort");
        Family family{{}, head, term, nested_universe, {}, known->second.parameters, constant_head.a};
        Inductive specialized{Decl{DeclKind::Axiom, missing, missing, missing, {}},
                              std::move(exported.decl), {}, std::move(exported.rules), group.parameters, 0,
                              group.impredicative, group.large_elim, false, false, false, false};
        for (const auto& entry : known->second.constructors) {
            auto ctor = entry;
            Id domain = instantiate(entry.decl.type, entry.decl.params, constant_head.b, 0);
            for (Id argument : args) {
                auto binder = terms[domain];
                if (binder.op != Op::Pi) throw Decline("non-syntactic container constructor parameters");
                domain = open(binder.b, argument, 0, 0);
            }
            ctor.decl.type = domain;
            specialized.constructors.push_back(std::move(ctor));
            family.constructor_heads.push_back(apply_all(make(Op::Const, entry.decl.name,
                                                               constant_head.b, constant_head.c), args));
        }
        auto result = groups.size();
        families.push_back(std::move(family));
        groups.push_back(std::move(specialized));
        return result;
    };

    struct RecursiveField {
        Id local;
        size_t family;
        std::vector<Id> arguments, indices;
    };
    struct CheckedConstructor {
        std::vector<Id> fields;
        std::vector<RecursiveField> recursive_fields;
        std::vector<Id> result_indices;
        std::vector<FieldSort> field_sorts;
        std::vector<Id> legacy_data_fields;
    };
    std::vector<CheckedConstructor> constructors;
    std::vector<size_t> starts;
    bool recursive_occurrence = false;
    for (const auto& member : groups) {
        ensure_fresh(member.type.name);
        env.emplace(member.type.name, member.type);
    }
    for (size_t owner = 0; owner < groups.size(); ++owner) {
      starts.push_back(constructors.size());
      for (const auto& ctor : groups[owner].constructors) {
        if (owner < declared) ensure_fresh(ctor.decl.name);
        if (ctor.fields > 256) throw Decline("large constructor telescope");
        if (owner < declared) {
            Json::require(ctor.decl.params == type.params, "wrong constructor universe parameters");
            check_uniform_occurrences(ctor.decl.type);
        }
        Id t = ctor.decl.type;
        if (owner < declared) for (Id p : parameters) {
            auto binder = terms[t];
            if (binder.op != Op::Pi) throw Decline("nonuniform constructor parameter");
            Id domain = parameter_domain(binder.a);
            Id expected = locals[terms[p].a];
            if (!same_shape(domain, expected, 0)) {
                sort_of(binder.a, 0);
                if (!compare(domain, expected, 0, true, true))
                    throw Decline("nonuniform constructor parameter");
            }
            t = open(binder.b, p, 0, 0);
        }
        CheckedConstructor checked;
        for (Id i = 0; i < ctor.fields; ++i) {
            auto binder = terms[t];
            if (binder.op != Op::Pi) throw Decline("non-syntactic constructor field telescope");
            std::vector<Id> field_arguments, field_indices;
            bool direct_recursion = mentions_block(binder.a);
            // The declaration flag and eta eligibility use the raw
            // occurrence. Induction hypotheses use the reduced field.
            recursive_occurrence |= direct_recursion;
            size_t field_family = 0;
            if (direct_recursion) {
                auto field_head = [&](Id expression) {
                    // Specialized container parameters can expose a beta redex.
                    if (owner >= declared) return whnf(expression, 0, false);
                    auto term = terms[expression];
                    if (term.op == Op::App) term = terms[term.c];
                    const auto* alias = term.op == Op::Const ? env.find(term.a) : nullptr;
                    return alias && alias->kind == DeclKind::Def ? whnf(expression, 0, true) : expression;
                };
                Id target = field_head(binder.a);
                while (terms[target].op == Op::Pi) {
                    auto argument = terms[target];
                    if (mentions_block(argument.a)) throw Decline("recursive occurrence in a field domain");
                    if (field_arguments.size() == 64) throw Decline("large recursive field telescope");
                    field_arguments.push_back(local(argument.a));
                    target = field_head(open(argument.b, field_arguments.back(), 0, 0));
                }
                direct_recursion = mentions_block(target);
                if (direct_recursion) {
                    for (; field_family < groups.size(); ++field_family) {
                        field_indices.clear();
                        if (family_indices(target, field_family, field_indices)) break;
                    }
                    if (field_family == groups.size()) {
                        field_indices.clear();
                        field_family = discover_nested(target);
                    }
                }
            }
            for (Id idx : field_indices)
                if (mentions_block(idx)) throw Decline("recursive occurrence in an index");
            Id field_sort = sort_of(binder.a, 0);
            Json::require(group.impredicative || (group.legacy && prop) ||
                          level_equal(level(LevelKind::Max, field_sort, universe), universe),
                          "constructor universe exceeds result sort");
            if (groups[owner].eta) checked.field_sorts.push_back(levels[field_sort].sort);
            checked.fields.push_back(local(parameter_domain(binder.a)));
            if (legacy_singleton_elimination && !level_equal(field_sort, 0))
                checked.legacy_data_fields.push_back(checked.fields.back());
            if (direct_recursion)
                checked.recursive_fields.push_back({checked.fields.back(), field_family, std::move(field_arguments),
                                                     std::move(field_indices)});
            t = open(binder.b, checked.fields.back(), 0, 0);
        }
        if (!family_indices(t, owner, checked.result_indices)) throw Decline("nonuniform constructor result");
        for (Id idx : checked.result_indices)
            if (mentions_block(idx)) throw Decline("recursive occurrence in a constructor result index");
        sort_of(t, 0);
        // Constructors of the same block are unavailable in every field type.
        constructors.push_back(std::move(checked));
      }
    }
    Json::require(groups.size() == declared + auxiliaries.size(), "unused nested recursor");
    for (size_t index = 0; index < groups.size(); ++index) {
        const auto& member = groups[index];
        if (index < declared) for (const auto& ctor : member.constructors) {
            ensure_fresh(ctor.decl.name);
            env.emplace(ctor.decl.name, ctor.decl);
        }
        if (index < declared)
            Json::require(recursive_occurrence == member.recursive && member.exported_minors == constructors.size(),
                          "wrong inductive recursion flag or minor count");
        else Json::require(auxiliaries[index - declared].minors == constructors.size() &&
                           auxiliaries[index - declared].motives == groups.size(), "wrong nested recursor arity");
        Json::require(!member.projections || (!member.impredicative && member.indices == 0 &&
                      member.constructors.size() == 1), "invalid projection flag");
        Json::require(!member.eta || (groups.size() == 1 && member.projections && !recursive_occurrence),
                      "invalid structure eta flag");
        ensure_fresh(member.recursor.name);
        Json::require(member.recursor.params == rec.params, "inconsistent mutual recursor universes");
    }
    Json::require(!group.k || (groups.size() == 1 && prop && !group.impredicative && constructors.size() == 1 &&
                              constructors.front().fields.empty()), "invalid K-like flag");
    bool always_data = level_equal(level(LevelKind::Max, one, universe), universe);
    if (group.legacy) {
        // The old kernel permits singleton elimination when every data field
        // already occurs as an explicit index of the returned family.
        if (legacy_singleton_elimination) {
            bool singleton = groups.size() == 1 && constructors.size() <= 1;
            if (singleton && !constructors.empty()) {
                const auto& ctor = constructors.front();
                singleton = std::all_of(ctor.legacy_data_fields.begin(), ctor.legacy_data_fields.end(), [&](Id field) {
                    return std::find(ctor.result_indices.begin(), ctor.result_indices.end(), field) != ctor.result_indices.end();
                });
            }
            Json::require(singleton, "invalid legacy large elimination");
        }
    } else {
        Json::require(!group.large_elim || (!group.impredicative &&
                      (always_data || (groups.size() == 1 && (constructors.empty() || group.eta || group.k)))),
                      "invalid large elimination flag");
    }
    auto offset = static_cast<size_t>(group.large_elim);
    Json::require(rec.params.size() == type.params.size() + offset &&
                  std::equal(type.params.begin(), type.params.end(), rec.params.begin() + offset),
                  "wrong recursor universe parameters");
    set_params(rec.params);

    Id result_level = group.large_elim ? level(LevelKind::Param, rec.params.front()) : 0;
    auto prefix = parameters;
    for (const auto& family : families)
        prefix.push_back(local(abstract(Op::Pi, family.indices, make(Op::Pi, family.term, make(Op::Sort, result_level)))));
    auto motive_at = [&](size_t f, const std::vector<Id>& args, Id term) {
        return apply(apply_all(prefix[parameters.size() + f], args), term);
    };
    for (size_t owner = 0; owner < groups.size(); ++owner) {
        const auto& member = groups[owner];
        for (size_t i = 0; i < member.constructors.size(); ++i) {
            const auto& checked = constructors[starts[owner] + i];
            auto binders = checked.fields;
            for (const auto& field : checked.recursive_fields) {
                Id ih = motive_at(field.family, field.indices, apply_all(field.local, field.arguments));
                binders.push_back(local(abstract(Op::Pi, field.arguments, ih)));
            }
            Id head = owner < declared ? apply_all(type_head(member.constructors[i].decl.name), parameters)
                                       : families[owner].constructor_heads[i];
            Id ctor = apply_all(head, checked.fields);
            prefix.push_back(local(abstract(Op::Pi, binders, motive_at(owner, checked.result_indices, ctor))));
        }
    }
    auto rec_args = universe_arguments(rec.params);
    std::vector<Id> rec_fns;
    for (const auto& member : groups)
        rec_fns.push_back(apply_all(make(Op::Const, member.recursor.name, rec_args, static_cast<Id>(rec.params.size())), prefix));
    for (size_t owner = 0; owner < groups.size(); ++owner) {
        auto& member = groups[owner];
        const auto& family = families[owner];
        Id major = local(family.term);
        auto binders = prefix;
        binders.insert(binders.end(), family.indices.begin(), family.indices.end());
        binders.push_back(major);
        if (!same_shape(member.recursor.type, abstract(Op::Pi, binders, motive_at(owner, family.indices, major)), 0))
            throw Decline("recursor type differs from derived telescope");
        bool exports_rules = group.legacy || member.large_elim;
        Json::require(member.rules.size() == (exports_rules ? member.constructors.size() : 0),
                      "wrong recursor rule count");
        for (size_t i = 0; i < member.rules.size(); ++i) {
            size_t slot = starts[owner] + i;
            auto& rule = member.rules[i];
            const auto& checked = constructors[slot];
            Json::require(rule.ctor == member.constructors[i].decl.name && rule.fields == checked.fields.size(),
                          "recursor rule does not match constructor");
            Id rhs = apply_all(prefix[parameters.size() + groups.size() + slot], checked.fields);
            for (const auto& field : checked.recursive_fields) {
                Id invoke = apply(apply_all(rec_fns[field.family], field.indices), apply_all(field.local, field.arguments));
                rhs = apply(rhs, abstract(Op::Lam, field.arguments, invoke));
            }
            auto rhs_binders = prefix;
            rhs_binders.insert(rhs_binders.end(), checked.fields.begin(), checked.fields.end());
            if (!same_shape(rule.rhs, abstract(Op::Lam, rhs_binders, rhs), 0))
                throw Decline("recursor rule differs from derived computation");
            if (direct_iota && owner < declared && member.indices == 0 &&
                std::all_of(checked.recursive_fields.begin(), checked.recursive_fields.end(), [&](const RecursiveField& field) {
                    return field.family == owner && field.arguments.empty() && field.indices.empty();
                })) {
                // The reconstructed RHS uses this minor and same-recursor
                // calls with the unchanged prefix. Record only field positions.
                rule.direct_minor = static_cast<Id>(parameters.size() + groups.size() + slot);
                for (const auto& field : checked.recursive_fields) {
                    auto found = std::find(checked.fields.begin(), checked.fields.end(), field.local);
                    Json::require(found != checked.fields.end(), "checked recursion lost its field");
                    rule.direct_recursive_fields.push_back(static_cast<Id>(found - checked.fields.begin()));
                }
            }
        }
    }
    const auto& indices = families.front().indices;
    if (groups.size() == 1 && type.name == bool_name && type.params.empty() && parameters.empty() && indices.empty() &&
        level_equal(universe, one) && group.large_elim && constructors.size() == 2 &&
        group.constructors[0].decl.name == bool_false && group.constructors[1].decl.name == bool_true &&
        constructors[0].fields.empty() && constructors[1].fields.empty())
        bool_certified = true;
    if (groups.size() == 1 && type.name == nat_name && type.params.empty() && parameters.empty() && indices.empty() &&
        level_equal(universe, one) && group.large_elim && constructors.size() == 2 &&
        group.constructors[0].decl.name == nat_zero && group.constructors[1].decl.name == nat_succ &&
        constructors[0].fields.empty() && constructors[1].fields.size() == 1 &&
        constructors[1].recursive_fields.size() == 1 && constructors[1].recursive_fields.front().arguments.empty())
        nat_certified = true;
    if (groups.size() == 1 && type.name == eq_name && type.params.size() == 1 && parameters.size() == 2 && indices.size() == 1 &&
        prop && constructors.size() == 1 && group.constructors.front().decl.name == eq_refl &&
        constructors.front().fields.empty() && same_shape(constructors.front().result_indices[0], parameters[1], 0) &&
        same_shape(locals[terms[parameters[0]].a], make(Op::Sort, arguments[type_args]), 0) &&
        same_shape(locals[terms[parameters[1]].a], parameters[0], 0) &&
        same_shape(locals[terms[indices[0]].a], parameters[0], 0))
        eq_certified = true;
    end_declaration(saved);
    for (size_t index = 0; index < groups.size(); ++index) {
        auto& member = groups[index];
        ensure_fresh(member.recursor.name);
        env.emplace(member.recursor.name, member.recursor);
        bool legacy_projection = index < declared && member.legacy && member.constructors.size() == 1;
        if (member.projections || legacy_projection) {
            const auto& ctor = member.constructors.front();
            auto& sorts = constructors[starts[index]].field_sorts;
            structures.emplace(member.type.name, Structure{ctor.decl.name, member.parameters, ctor.fields, member.eta,
                                                          std::move(sorts),
                                                          legacy_projection ? member.indices : missing, always_data});
        }
        Id eta_family = member.eta ? member.type.name : missing;
        if (index >= declared && member.rules.size() == 1) {
            Id container = families[index].container;
            auto structure = structures.find(container);
            // The auxiliary rule was reconstructed from this constructor.
            // Its major premise can use the original structure's eta law.
            if (structure != structures.end() && structure->second.eta &&
                structure->second.ctor == member.rules.front().ctor &&
                structure->second.fields == member.rules.front().fields)
                eta_family = container;
        }
        recursors.emplace(member.recursor.name, Reduction{prefix.size(), parameters.size(),
                                                          families[index].constructor_parameters, member.indices,
                                                          eta_family, member.k, index >= declared,
                                                          std::move(member.rules)});
    }
    // Record only decisive shape conflicts after checking the entire block.
    // A missing certificate alone does not establish an invalid literal.
    if (declared == 1 && type.name == nat_name && !nat_certified) {
        const auto& ctors = group.constructors;
        incompatible_nat_literal = !type.params.empty() || group.parameters || group.indices || prop ||
            ctors.size() != 2 || ctors[0].decl.name != nat_zero || ctors[1].decl.name != nat_succ ||
            ctors[0].fields != 0 || ctors[1].fields != 1;
    }
    if (declared == 1 && type.name == literal_names[StringName]) {
        const auto& ctors = group.constructors;
        incompatible_string_literal = ctors.empty() || (ctors.size() == 1 && ctors[0].fields == 0);
    }
    if (declared == 1 && group.indices == 0 && !group.impredicative)
        containers.emplace(type.name, Container{group.parameters, std::move(groups.front().constructors), always_data});
}

inline bool Kernel::eta_structure(Id a, Id b, Id type, unsigned depth) {
    if (eta_blocks(a, b)) return comparison_failed("eta cycle", a, b, depth);
    Id reduced = whnf(type, depth + 1, true);
    auto t = terms[reduced];
    auto head = terms[t.op == Op::App ? t.c : reduced];
    if (head.op != Op::Const) return comparison_failed("eta nonconstant type", a, b, depth);
    auto found = structures.find(head.a);
    if (found == structures.end() || !found->second.eta)
        return comparison_failed("eta unavailable", a, b, depth);
    Id b_type = conversion_term_type(b, depth + 1);
    if (!compare(type, b_type, depth + 1, recursive_proof_types, true))
        return comparison_failed("eta types", type, b_type, depth);
    push_eta(a, b);
    struct EtaScope {
        std::vector<EtaAttempt>& active;
        ~EtaScope() { active.pop_back(); }
    } scope{active_eta};
    const auto& sorts = found->second.field_sorts;
    bool dependent_sort = eta_proof_fields && std::find(sorts.begin(), sorts.end(), FieldSort::Depends) != sorts.end();
    Id telescope = dependent_sort ? structure_telescope(reduced, head.a, found->second, depth + 1) : missing;
    for (Id i = 0; i < found->second.fields; ++i) {
        Id left = make(Op::Proj, head.a, i, a);
        Expr field;
        bool proof = eta_proof_fields && sorts[i] == FieldSort::Proof;
        if (dependent_sort) {
            field = terms[telescope];
            Json::require(field.op == Op::Pi, "structure field telescope ended early");
            // The structure types and all earlier field pairs are convertible,
            // so the two dependent field types agree by substitution.
            if (sorts[i] == FieldSort::Depends) {
                Id sort = eta_known_sort ? known_type_sort(field.a, depth + 1) : sort_of(field.a, depth + 1);
                proof = level_equal(sort, 0);
            }
        }
        if (proof) {
            if (profiling) ++profiling->eta_proofs_skipped;
        } else {
            Id right = make(Op::Proj, head.a, i, b);
            if (!compare(left, right, depth + 1, true, true))
                return comparison_failed("eta field", left, right, depth);
        }
        if (dependent_sort && i + 1 < found->second.fields)
            telescope = open(field.b, left, 0, depth + 1);
    }
    return true;
}

inline Id Kernel::project(Expr projection, unsigned depth, bool delta) {
    auto given = structures.find(projection.a);
    if (given == structures.end()) return missing;
    const auto& s = given->second;
    if (projection.b >= s.fields) return missing;
    if (project_before_beta && delta) {
        Id field = project_definition_field(projection.c, s, projection.b, depth + 1);
        if (field != missing) return field;
    }
    Id head = whnf(projection.c, depth + 1, delta);
    if (projection.b == 0 && (terms[head].op == Op::String || terms[head].op == Op::Bytes))
        return literal_data_field(projection.a, head, depth + 1);
    Id selected = missing, count = 0;
    while (terms[head].op == Op::App) {
        step(depth);
        if (count == s.fields - 1 - projection.b) selected = terms[head].b;
        head = terms[head].a;
        ++count;
    }
    if (terms[head].op != Op::Const || terms[head].a != s.ctor || count != s.parameters + s.fields)
        return missing;
    return selected;
}

inline Id Kernel::project_definition_field(Id major, const Structure& structure, Id field, unsigned depth) {
    auto expression = terms[major];
    auto head = expression.op == Op::App ? terms[expression.c] : expression;
    if (head.op != Op::Const) return missing;
    const auto* definition = env.find(head.a);
    if (!definition || definition->kind != DeclKind::Def || definition->params.size() != head.c) return missing;
    Id body = definition->value;
    // Only substitute inside the selected field when the definition is
    // syntactically a lambda returning a fully applied constructor.
    std::array<Id, 32> args;
    size_t count = 0;
    for (Id cursor = major; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
        if (count == args.size()) return missing;
        args[count++] = terms[cursor].b;
    }
    for (size_t i = 0; i < count; ++i) {
        auto binder = terms[body];
        if (binder.op != Op::Lam) return missing;
        body = binder.b;
    }
    auto constructor = terms[body];
    bool applied = constructor.op == Op::App;
    constructor = applied ? terms[constructor.c] : constructor;
    if (constructor.op != Op::Const || constructor.a != structure.ctor) return missing;
    Id arity = 0, result = missing;
    while (terms[body].op == Op::App) {
        step(depth);
        if (arity == structure.fields - 1 - field) result = terms[body].b;
        body = terms[body].a;
        ++arity;
    }
    if (arity != structure.parameters + structure.fields || result == missing) return missing;
    std::reverse(args.begin(), args.begin() + count);
    result = instantiate(result, definition->params, head.b, depth + 1);
    ++fused_projections;
    delta_event(head);
    return count ? open_many(result, std::span(args).first(count), depth + 1) : result;
}

inline Id Kernel::project_type(Expr projection, unsigned depth, bool checked) {
    auto given = structures.find(projection.a);
    Json::require(given != structures.end(), "projection from a type without projections");
    const auto& s = given->second;
    Json::require(projection.b < s.fields, "projection field out of range");
    Id structure_type = checked ? infer_checked_term(projection.c, depth + 1) : infer(projection.c, depth + 1);
    Id reduced_type = whnf(structure_type, depth + 1, true);
    Id type = structure_telescope(reduced_type, projection.a, s, depth);
    if (s.legacy_indices != missing) {
        bool proof = !s.legacy_always_data && level_equal(known_type_sort(reduced_type, depth + 1), 0);
        auto field = [&](Id telescope) {
            auto binder = terms[whnf(telescope, depth + 1, true)];
            if (cancel_whnf) throw SpineSearchLimit{};
            Json::require(binder.op == Op::Pi, "projection field telescope ended early");
            return binder;
        };
        auto require_proof = [&](Id domain) {
            if (proof) Json::require(level_equal(known_type_sort(domain, depth + 1), 0),
                                     "projection extracts data from a proof");
        };
        for (Id i = 0; i < projection.b; ++i) {
            auto binder = field(type);
            type = binder.b;
            if (terms[type].loose != 0) {
                require_proof(binder.a);
                type = open(type, make(Op::Proj, projection.a, i, projection.c), 0, depth + 1);
            }
        }
        Id domain = field(type).a;
        require_proof(domain);
        return domain;
    }
    for (Id i = 0; i < projection.b; ++i) {
        auto binder = terms[type];
        type = open(binder.b, make(Op::Proj, projection.a, i, projection.c), 0, depth + 1);
    }
    return terms[type].a;
}

inline Id Kernel::structure_telescope(Id head, Id structure, const Structure& s, unsigned depth) {
    std::vector<Id> params;
    while (terms[head].op == Op::App) {
        step(depth);
        params.push_back(terms[head].b);
        head = terms[head].a;
    }
    auto family = terms[head];
    size_t indices = s.legacy_indices == missing ? 0 : s.legacy_indices;
    if (cancel_whnf) throw SpineSearchLimit{};
    Json::require(family.op == Op::Const && family.a == structure && params.size() == s.parameters + indices,
                  "projection structure type mismatch");
    constant(family);
    const auto& ctor = env.at(s.ctor);
    Id type = instantiate(ctor.type, ctor.params, family.b, depth + 1);
    for (size_t i = 0; i < s.parameters; ++i) {
        auto binder = terms[s.legacy_indices == missing ? type : whnf(type, depth + 1, true)];
        if (cancel_whnf) throw SpineSearchLimit{};
        Json::require(binder.op == Op::Pi, "projection parameter telescope ended early");
        type = open(binder.b, params[params.size() - i - 1], 0, depth + 1);
    }
    return type;
}

inline Id Kernel::reduce_iota(Id fn, Id arg, unsigned depth, bool delta) {
    Id head = terms[fn].op == Op::App ? terms[fn].c : fn;
    auto rec = terms[head];
    if (rec.op != Op::Const) return missing;
    auto it = recursors.find(rec.a);
    if (it == recursors.end() || it->second.rules.empty()) return missing;
    size_t count = 0;
    for (Id cursor = fn; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
        step(depth, Work::Iota);
        ++count;
    }
    const auto& reduction = it->second;
    if (count != reduction.prefix + reduction.indices) return missing;

    Id major;
    unsigned major_work = 0;
    const bool measure_major = measure_k_major && delta && reduction.k && reduction.eta_family == missing;
    if (measure_major) {
        // Charge nested major normalization only to the outer call. Also
        // account for work on the way out of a failed attempt.
        ++k_major.calls;
        ++k_major.nesting;
        struct Charge {
            Kernel& kernel;
            unsigned before;
            unsigned& cost;
            ~Charge() {
                if (--kernel.k_major.nesting == 0) {
                    cost = before - kernel.fuel;
                    kernel.k_major.whnf_work += cost;
                }
            }
        } charge{*this, fuel, major_work};
        major = whnf(arg, depth + 1, delta);
    } else {
        major = whnf(arg, depth + 1, delta);
    }
    major = nat_constructor(major);
    std::vector<Id> fields;
    while (terms[major].op == Op::App) {
        step(depth, Work::Iota);
        fields.push_back(terms[major].b);
        major = terms[major].a;
    }
    auto ctor = terms[major];
    const auto& rules = reduction.rules;
    size_t num_params = reduction.parameters;
    auto rule = rules.end();
    if (ctor.op == Op::Const)
        rule = std::find_if(rules.begin(), rules.end(), [&](const Rule& r) { return r.ctor == ctor.a; });
    bool concrete = rule != rules.end() && fields.size() == reduction.constructor_parameters + rule->fields;
    if (direct_iota && concrete && rule->direct_minor != missing) {
        static_cast<void>(constant(rec));
        Id cursor = fn;
        for (size_t at = count - 1; at > rule->direct_minor; --at) {
            step(depth, Work::Iota);
            cursor = terms[cursor].a;
        }
        Id result = terms[cursor].b;
        for (size_t i = rule->fields; i > 0; --i) {
            step(depth, Work::Iota);
            result = apply(result, fields[i - 1]);
        }
        for (Id field : rule->direct_recursive_fields) {
            step(depth, Work::Iota);
            result = apply(result, apply(fn, fields[rule->fields - 1 - field]));
        }
        ++direct_iota_steps;
        return result;
    }
    Id original_fn = fn;
    std::vector<Id> prefix(reduction.prefix);
    for (size_t i = count; i > 0; --i) {
        if (i <= reduction.prefix) prefix[i - 1] = terms[fn].b;
        fn = terms[fn].a;
    }
    if (!concrete) {
        if (reduction.eta_family != missing) {
            if (reduction.check_eta_major) {
                if (!delta) return missing;
                auto expected = terms[whnf(infer(original_fn, depth + 1), depth + 1, true)];
                if (expected.op != Op::Pi ||
                    !compare(infer_checked_term(arg, depth + 1), expected.a, depth + 1, true, true)) return missing;
            }
            rule = rules.begin();
            fields.clear();
            for (Id i = rule->fields; i > 0; --i)
                fields.push_back(make(Op::Proj, reduction.eta_family, i - 1, arg));
        } else {
            if (!delta || !reduction.k) return missing;
            rule = rules.begin();
            const auto& ctor_decl = env.at(rule->ctor);
            Id constructor = make(Op::Const, rule->ctor, rec.b + 1, static_cast<Id>(ctor_decl.params.size()));
            for (size_t i = 0; i < num_params; ++i) constructor = apply(constructor, prefix[i]);
            Id expected = infer(constructor, depth + 1);
            Id actual = infer(arg, depth + 1);
            if (!compare(actual, expected, depth + 1, false, true)) {
                if (!proof_aware_k || !compare(actual, expected, depth + 1, true, true)) return missing;
                ++proof_aware_k_reductions;
            }
            if (measure_major) {
                ++k_major.resolved;
                k_major.resolved_work += major_work;
            }
        }
    }
    if (batch_iota) {
        for (size_t i = rule->fields; i > 0; --i) prefix.push_back(fields[i - 1]);
        Id body = rule->rhs;
        for (size_t i = 0; i < prefix.size(); ++i) {
            step(depth, Work::Iota);
            auto binder = terms[body];
            Json::require(binder.op == Op::Lam, "checked recursor rule lost its lambda prefix");
            body = binder.b;
        }
        ++simultaneous_iota;
        return open_many(instantiate(body, constant(rec).params, rec.b, depth + 1), prefix, depth + 1);
    }
    Id rhs = instantiate(rule->rhs, constant(rec).params, rec.b, depth + 1);
    rhs = apply_all(rhs, prefix);
    for (size_t i = rule->fields; i > 0; --i) rhs = apply(rhs, fields[i - 1]);
    return rhs;
}

inline Id Kernel::eta_reduce_partial_recursor(Id term, unsigned depth) {
    auto expression = terms[term];
    auto head = expression.op == Op::App ? terms[expression.c] : expression;
    if (head.op != Op::Const) return missing;
    auto recursor = recursors.find(head.a);
    if (recursor == recursors.end()) return missing;
    const auto& rule = recursor->second;
    if (rule.rules.empty() || (!rule.k && rule.eta_family == missing)) return missing;
    size_t arity = rule.prefix + rule.indices + 1;

    size_t applied = 0;
    for (Id cursor = term; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
        step(depth, Work::Iota);
        if (++applied == arity) return missing;
    }
    size_t remaining = arity - applied;
    if (depth >= max_depth || remaining > max_depth - depth) return missing;

    try {
        Id type = infer_checked_term(term, depth + 1);
        std::vector<Id> binders;
        binders.reserve(remaining);
        for (size_t i = 0; i < remaining; ++i) {
            auto binder = terms[whnf(type, depth + 1, true)];
            if (binder.op != Op::Pi) return missing;
            Id argument = local(binder.a);
            binders.push_back(argument);
            if (i + 1 == remaining) {
                Id body = reduce_iota(term, argument, depth + 1, true);
                return body == missing ? missing : abstract(Op::Lam, binders, body);
            }
            term = apply(term, argument);
            type = open(binder.b, argument, 0, depth + 1);
        }
    } catch (const Decline&) {
        // This eta witness is optional, so the caller can try ordinary conversion.
    } catch (const Invalid&) {
        // An ill-typed candidate cannot supply an eta witness.
    }
    return missing;
}

inline Id Kernel::reduce_beta_group(Id expression, unsigned depth, bool delta) {
    Id head = terms[expression].c;
    auto term = terms[head];
    const Decl* definition = nullptr;
    Id body = head;
    if (term.op == Op::Const && delta) {
        // Native arithmetic must see the saturated primitive before delta.
        if (term.a == nat_add || term.a == nat_mul || term.a == nat_pow ||
            term.a == nat_beq || term.a == nat_ble ||
            certified_numeric_head(term)) return missing;
        definition = &constant(term);
        if (definition->kind != DeclKind::Def) return missing;
        if (hold_predicate_projections && held_predicate_projection(*definition)) return missing;
        body = definition->value;
    }
    if (terms[body].op != Op::Lam || terms[terms[body].b].op != Op::Lam) return missing;

    std::array<Id, 32> arguments_reversed;
    size_t count = 0;
    for (Id cursor = expression; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
        if (count == arguments_reversed.size()) return missing;
        arguments_reversed[count++] = terms[cursor].b;
    }
    std::reverse(arguments_reversed.begin(), arguments_reversed.begin() + count);
    size_t consumed = 0;
    while (consumed < count && terms[body].op == Op::Lam) {
        step(depth, Work::Beta);
        body = terms[body].b;
        ++consumed;
    }
    if (profiling) profiling->beta += consumed;
    auto spine_arguments = std::span(arguments_reversed).first(count);
    if (beta_iota_branch && batch_iota) {
        Id branch = reduce_beta_iota_branch(body, definition, term.b, spine_arguments.first(consumed), depth, delta);
        if (branch != missing) {
            if (definition) delta_event(term);
            for (Id argument : spine_arguments.subspan(consumed)) branch = apply(branch, argument);
            ++simultaneous_beta;
            return branch;
        }
    }
    if (definition) {
        delta_event(term);
        if (fused_beta_substitution && terms[body].polymorphic && terms[body].loose != 0) {
            BatchVisitCounter measure(*this);
            begin_batch_open();
            Id result = specialize_and_open(body, definition->params, term.b, spine_arguments.first(consumed),
                                            0, depth + 1);
            for (Id argument : spine_arguments.subspan(consumed)) result = apply(result, argument);
            ++simultaneous_beta;
            return result;
        }
        body = instantiate(body, definition->params, term.b, depth + 1);
    }
    Id result = missing;
    if (beta_closures) {
        result = reduce_beta_closure(body, spine_arguments.first(consumed), spine_arguments.subspan(consumed), depth);
        if (profiling && result != missing) ++profiling->beta_closures;
    }
    if (result == missing) {
        result = open_many(body, spine_arguments.first(consumed), depth + 1);
        for (Id argument : spine_arguments.subspan(consumed)) result = apply(result, argument);
    }
    ++simultaneous_beta;
    return result;
}

inline Id Kernel::reduce_beta_iota_branch(Id body, const Decl* definition, Id universe_start,
                                          std::span<const Id> values, unsigned depth, bool delta) {
    if (terms[body].op != Op::App) return missing;
    auto rec = terms[terms[body].c];
    if (rec.op != Op::Const) return missing;
    auto found = recursors.find(rec.a);
    if (found == recursors.end()) return missing;
    const auto& reduction = found->second;
    if (reduction.indices != 0 || reduction.constructor_parameters != 0 || reduction.rules.empty()) return missing;
    if (std::any_of(reduction.rules.begin(), reduction.rules.end(), [](const Rule& rule) { return rule.fields != 0; }))
        return missing;
    const auto* recursor = env.find(rec.a);
    if (!recursor || rec.c != recursor->params.size()) return missing;
    std::array<Id, 24> args;
    size_t count = 0;
    for (Id cursor = body; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
        if (count == args.size()) return missing;
        args[count++] = terms[cursor].b;
    }
    if (count != reduction.prefix + 1) return missing;
    auto materialize = [&](Id id) {
        if (definition) id = instantiate(id, definition->params, universe_start, depth + 1);
        return open_many(id, values, depth + 1);
    };
    auto major = terms[whnf(materialize(args[0]), depth + 1, delta)];
    if (major.op != Op::Const) return missing;
    auto rule = std::find_if(reduction.rules.begin(), reduction.rules.end(), [&](const Rule& item) {
        return item.ctor == major.a;
    });
    if (rule == reduction.rules.end()) return missing;
    auto result = terms[rule->rhs];
    for (size_t i = 0; i < reduction.prefix; ++i) {
        if (result.op != Op::Lam) return missing;
        result = terms[result.b];
    }
    // A validated nullary-constructor rule whose body is a binder simply
    // returns that recursor argument. Its other arguments stay unopened.
    if (result.op != Op::Bound || result.a >= reduction.prefix) return missing;
    step(depth, Work::Iota);
    if (profiling) ++profiling->iota;
    ++simultaneous_iota;
    return materialize(args[result.a + 1]);
}

inline Id Kernel::reduce_beta_closure(Id body, std::span<const Id> applied, std::span<const Id> trailing,
                                      unsigned depth) {
    struct Closure { Id term, environment; };
    struct Binding { Closure value; Id parent; };
    constexpr size_t capacity = 64;
    std::array<Binding, capacity> bindings;
    std::array<Closure, capacity> pending;
    Id binding_count = 0, pending_count = 0;
    auto bind = [&](Id env, Closure value) {
        bindings[binding_count] = {value, env};
        return ++binding_count;
    };
    Closure current{body, 0};
    for (Id argument : applied) current.environment = bind(current.environment, {argument, 0});
    for (auto it = trailing.rbegin(); it != trailing.rend(); ++it) pending[pending_count++] = {*it, 0};

    auto materialize = [&](auto&& self, Closure closure, unsigned reify_depth) -> Id {
        const Id extent = terms[closure.term].loose;
        if (extent == 0 || closure.environment == 0) return closure.term;
        step(reify_depth, Work::BatchSubstitute);
        std::array<Id, capacity> values;
        Id count = 0;
        for (Id env = closure.environment; env && count < extent; env = bindings[env - 1].parent)
            values[count++] = self(self, bindings[env - 1].value, reify_depth + 1);
        std::reverse(values.begin(), values.begin() + count);
        return open_many(closure.term, std::span(values).first(count), reify_depth + 1);
    };

    // Follow the head without opening any body or argument. Ordinary
    // reduction takes over once the head needs a rule besides beta or zeta.
    while (true) {
        auto item = terms[current.term];
        step(depth, Work::Whnf);
        if (item.op == Op::App) {
            if (pending_count == capacity) return missing;
            pending[pending_count++] = {item.b, current.environment};
            current.term = item.a;
        } else if (item.op == Op::Lam && pending_count != 0) {
            if (binding_count == capacity) return missing;
            current = {item.b, bind(current.environment, pending[--pending_count])};
            if (profiling) ++profiling->beta;
        } else if (item.op == Op::Let) {
            if (binding_count == capacity) return missing;
            current = {item.c, bind(current.environment, {item.b, current.environment})};
            if (profiling) ++profiling->zeta;
        } else if (item.op == Op::Bound && current.environment != 0) {
            Id env = current.environment, index = item.a;
            while (env && index != 0) {
                env = bindings[env - 1].parent;
                --index;
            }
            current = env ? bindings[env - 1].value : Closure{make(Op::Bound, index), 0};
        } else {
            Id result = materialize(materialize, current, depth + 1);
            while (pending_count != 0)
                result = apply(result, materialize(materialize, pending[--pending_count], depth + 1));
            return result;
        }
    }
}

inline void Kernel::begin_batch_open() {
    if (!memoize_batch_open && !memoize_fused_open) return;
    if (batch_open_cache_bits != 12 && wide_batch_open_cache.empty())
        wide_batch_open_cache.resize(size_t{1} << batch_open_cache_bits);
    batch_open_until_cache = batch_open_threshold;
    if (++batch_open_stamp == 0) {
        batch_open_cache.fill({});
        std::fill(wide_batch_open_cache.begin(), wide_batch_open_cache.end(), BatchOpen{});
        batch_open_stamp = 1;
    }
}

inline Id Kernel::specialize_and_open(Id id, const std::vector<Id>& params, Id universe_start,
                                     std::span<const Id> values, Id cutoff, unsigned depth) {
    SCOPE_TERM_ROLE(Substitute);
    auto item = terms[id];
    if (!item.polymorphic) return open_batch_term(id, values, cutoff, depth);
    if (item.loose <= cutoff) return instantiate(id, params, universe_start, depth);
    if (memoize_fused_open) return cached_batch_open(id, cutoff, true, [&] {
        return specialize_and_open_uncached(id, params, universe_start, values, cutoff, depth);
    });
    return specialize_and_open_uncached(id, params, universe_start, values, cutoff, depth);
}

inline Id Kernel::specialize_and_open_uncached(Id id, const std::vector<Id>& params, Id universe_start,
                                               std::span<const Id> values, Id cutoff, unsigned depth) {
    auto item = terms[id];
    step(depth, Work::BatchSubstitute);
    auto visit = [&](Id term, Id next_cutoff) {
        return specialize_and_open(term, params, universe_start, values, next_cutoff, depth + 1);
    };
    // Only components of the definition receive its universe arguments.
    // The caller's substituted terms are opened and lifted in their own scope.
    switch (item.op) {
    case Op::App: return rebuild(id, visit(item.a, cutoff), visit(item.b, cutoff));
    case Op::Pi: case Op::Lam: return rebuild(id, visit(item.a, cutoff), visit(item.b, cutoff + 1));
    case Op::Let:
        return rebuild(id, visit(item.a, cutoff), visit(item.b, cutoff), visit(item.c, cutoff + 1));
    case Op::Proj: return rebuild(id, item.a, item.b, visit(item.c, cutoff));
    default: throw Decline("unexpected polymorphic term in fused beta substitution");
    }
}

inline Id Kernel::open_many(Id id, std::span<const Id> values, unsigned depth) {
    SCOPE_TERM_ROLE(Substitute);
    BatchVisitCounter measure(*this);
    if (trim_batch_open) {
        // The largest free index of the whole term bounds the substitution
        // under every binder. Values outside that range cannot be selected.
        const Id extent = terms[id].loose;
        if (values.empty() || extent == 0) return id;
        values = values.last(std::min<size_t>(extent, values.size()));
        if (values.size() == 1) return open(id, values.front(), 0, depth);
    }
    auto compute = [&] {
        begin_batch_open();
        return open_batch_term(id, values, 0, depth);
    };
    if (batch_calls.empty() || !in_declaration || iterative_substitution || spine_expired ||
        depth >= max_depth || terms[id].op == Op::Bound) return compute();

    // A free index selects from the end. Extra outer arguments cannot
    // affect the result once every free index is covered.
    const size_t count = std::min<size_t>(values.size(), terms[id].loose);
    if (!count || count > batch_call_limit || count > batch_call_capacity) return compute();
    const auto key = values.last(count);
    Id hash = id * 2654435761u;
    for (Id arg : key) hash = (hash ^ arg) * 2246822519u;
    auto& slot = batch_calls[(hash ^ (hash >> 15)) & (batch_calls.size() - 1)];
    if (slot.epoch == epoch && slot.term == id && slot.count == count &&
        std::equal(key.begin(), key.end(), slot.values.begin())) {
        // A shallower replay fits. Otherwise the number of charged steps
        // bounds the depth of this recursive substitution (including lift).
        // Let step() handle all budget boundaries, including soft cutoffs.
        if ((depth <= slot.depth || slot.work <= max_depth - depth) &&
            fuel > slot.work && fuel - slot.work > spine_fuel_floor) {
            fuel -= slot.work;
            ++reused_batch_calls;
            charged_batch_work += slot.work;
            return slot.result;
        }
        return compute();
    }
    const unsigned before = fuel;
    Id result = compute();
    if (!spine_expired) {
        slot.epoch = epoch;
        slot.term = id;
        slot.result = result;
        slot.work = before - fuel;
        slot.depth = static_cast<uint16_t>(depth);
        slot.count = static_cast<uint16_t>(count);
        std::copy(key.begin(), key.end(), slot.values.begin());
    }
    return result;
}

inline Id Kernel::open_batch_term(Id id, std::span<const Id> values, Id cutoff, unsigned depth) {
    SCOPE_TERM_ROLE(Substitute);
    auto e = terms[id];
    if (skips(e, cutoff)) return id;
#ifdef SCOPECHECK_ARENA
    // Pruning has proved that this index is outside the enclosing binders.
    // Keep the deep iterative path and charge the same work as the generic walk.
    if (e.op == Op::Bound && !(iterative_substitution && depth >= max_depth / 2)) {
        step(depth, Work::BatchSubstitute);
        const Id index = e.a - cutoff;
        if (index >= values.size()) return make(Op::Bound, e.a - static_cast<Id>(values.size()));
        Id replacement = values[values.size() - 1 - index];
        if (cutoff == 0 || skips(terms[replacement], 0)) return replacement;
        return lift(replacement, 0, cutoff, depth + 1);
    }
#endif
    if (!memoize_batch_open || e.loose <= cutoff || e.op == Op::Bound)
        return open_batch_uncached(id, values, cutoff, depth);
    return cached_batch_open(id, cutoff, false, [&] { return open_batch_uncached(id, values, cutoff, depth); });
}

inline Id Kernel::open_batch_uncached(Id id, std::span<const Id> values, Id cutoff, unsigned depth) {
    auto e = terms[id];
    if (iterative_substitution && depth >= max_depth / 2)
        return rewrite_deep<Work::BatchSubstitute>(id, 0, cutoff, depth, values);
    step(depth, Work::BatchSubstitute);
    switch (e.op) {
    case Op::Bound:
        if (e.a < cutoff) return id;
        if (e.a - cutoff < values.size()) return lift(values[values.size() - 1 - (e.a - cutoff)], 0, cutoff, depth + 1);
        return make(Op::Bound, e.a - static_cast<Id>(values.size()));
    case Op::App:
        return rebuild(id, open_batch_term(e.a, values, cutoff, depth + 1), open_batch_term(e.b, values, cutoff, depth + 1));
    case Op::Pi: case Op::Lam:
        return rebuild(id, open_batch_term(e.a, values, cutoff, depth + 1), open_batch_term(e.b, values, cutoff + 1, depth + 1));
    case Op::Let:
        return rebuild(id, open_batch_term(e.a, values, cutoff, depth + 1), open_batch_term(e.b, values, cutoff, depth + 1),
                       open_batch_term(e.c, values, cutoff + 1, depth + 1));
    case Op::Proj: return rebuild(id, e.a, e.b, open_batch_term(e.c, values, cutoff, depth + 1));
    default: return id;
    }
}

} // namespace arena
