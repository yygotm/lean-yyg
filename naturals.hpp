#pragma once

#include "quotient.hpp"

namespace arena {

inline void Kernel::certify_nat_operation(Id name) {
    const auto& decl = env.at(name);
    if (!decl.params.empty() || (name == nat_mul && !add_certified) || (name == nat_pow && !mul_certified) ||
        (name == nat_shift_left && !mul_certified) || (name == nat_shift_right && !div_certified) ||
        (name == nat_sub && !env.find(nat_pred)) ||
        ((name == nat_beq || name == nat_ble) && !bool_certified)) return;
    auto saved = begin_declaration({});
    try {
        Id nat = make(Op::Const, nat_name);
        Id result = (name == nat_beq || name == nat_ble) ? make(Op::Const, bool_name) : nat;
        Id expected = make(Op::Pi, nat, make(Op::Pi, nat, result));
        if (same_shape(decl.type, expected, 0)) {
            Id x = local(nat), y = local(nat);
            Id zero = make(Op::Const, nat_zero), succ = make(Op::Const, nat_succ);
            Id fn = make(Op::Const, name);
            Id step_at = apply_all(fn, {x, apply(succ, y)});
            Id previous = apply_all(fn, {x, y});
            if (name == nat_add) {
                add_certified = compare(apply_all(fn, {x, zero}), x, 0, false, true) &&
                                compare(step_at, apply(succ, previous), 0, false, true);
            } else if (name == nat_mul) {
                Id add = make(Op::Const, nat_add);
                if (compare(apply_all(fn, {x, zero}), zero, 0, false, true)) {
                    mul_step_adds_term_last = compare(step_at, apply_all(add, {previous, x}), 0, false, true);
                    mul_certified = mul_step_adds_term_last ||
                                    compare(step_at, apply_all(add, {x, previous}), 0, false, true);
                }
            } else if (name == nat_pow) {
                Id mul = make(Op::Const, nat_mul);
                Id one = make(Op::Nat, 1);
                pow_certified = compare(apply_all(fn, {x, zero}), one, 0, false, true) &&
                                compare(step_at, apply_all(mul, {previous, x}), 0, false, true);
            } else if (name == nat_sub) {
                Id pred = make(Op::Const, nat_pred);
                const auto& predecessor = env.at(nat_pred);
                sub_certified = predecessor.params.empty() &&
                    same_shape(predecessor.type, make(Op::Pi, nat, nat), 0) &&
                    compare(apply(pred, zero), zero, 0, false, true) &&
                    compare(apply(pred, apply(succ, x)), x, 0, false, true) &&
                    compare(apply_all(fn, {x, zero}), x, 0, false, true) &&
                    compare(step_at, apply(pred, previous), 0, false, true);
            } else if (name == nat_shift_left) {
                Id doubled = apply_all(make(Op::Const, nat_mul), {make(Op::Nat, 2), x});
                shift_left_certified = compare(apply_all(fn, {x, zero}), x, 0, false, true) &&
                                       compare(step_at, apply_all(fn, {doubled, y}), 0, false, true);
            } else if (name == nat_shift_right) {
                Id half_previous = apply_all(make(Op::Const, nat_div), {previous, make(Op::Nat, 2)});
                shift_right_certified = compare(apply_all(fn, {x, zero}), x, 0, false, true) &&
                                        compare(step_at, half_previous, 0, false, true);
            } else if (name == nat_beq) {
                Id yes = make(Op::Const, bool_true), no = make(Op::Const, bool_false);
                Id sx = apply(succ, x), sy = apply(succ, y);
                beq_certified = compare(apply_all(fn, {zero, zero}), yes, 0, false, true) &&
                                compare(apply_all(fn, {sx, zero}), no, 0, false, true) &&
                                compare(apply_all(fn, {zero, sy}), no, 0, false, true) &&
                                compare(apply_all(fn, {sx, sy}), previous, 0, false, true);
            } else {
                Id yes = make(Op::Const, bool_true), no = make(Op::Const, bool_false);
                Id sx = apply(succ, x), sy = apply(succ, y);
                ble_certified = compare(apply_all(fn, {zero, y}), yes, 0, false, true) &&
                                compare(apply_all(fn, {sx, zero}), no, 0, false, true) &&
                                compare(apply_all(fn, {sx, sy}), previous, 0, false, true);
            }
        }
    } catch (const Decline&) {
        // The ordinary reduction rules remain available.
    } catch (const Invalid&) {
        // Certification is optional and has a separate scratch scope.
    }
    end_declaration(saved);
}

inline std::array<Id, 2> Kernel::checked_boolean_branches(Id term, Id guard) {
    Id head = whnf(term, 0, true);
    std::array<Id, 5> args;
    for (size_t i = args.size(); i > 0; --i) {
        auto e = terms[head];
        Json::require(e.op == Op::App, "division choice is not a Boolean case with a reflection proof");
        args[i - 1] = e.b;
        head = e.a;
    }
    auto e = terms[head];
    const auto found = e.op == Op::Const ? recursors.find(e.a) : recursors.end();
    Json::require(found != recursors.end(), "division choice has no checked Boolean recursor");
    const auto& rule = found->second;
    Json::require(rule.prefix == 3 && rule.parameters == 0 && rule.indices == 0 &&
                  rule.rules.size() == 2 && rule.rules[0].ctor == bool_false &&
                  rule.rules[1].ctor == bool_true, "division choice has the wrong recursor shape");
    // The native implementation selects the same branch by computing this
    // guard. The dependent argument after the case is a proof in either branch.
    Json::require(compare(args[3], guard, 0, true, true), "division choice has the wrong Boolean guard");
    Json::require(level_equal(sort_of(infer(args[4], 0), 0), 0), "division choice carries data after its case");
    return {
        apply_all(head, {args[0], args[1], args[2], make(Op::Const, bool_false)}),
        apply_all(head, {args[0], args[1], args[2], make(Op::Const, bool_true)})
    };
}

inline void Kernel::certify_nat_division(Id name) {
    bool quotient = name == nat_div;
    std::string& report = quotient ? div_certificate : mod_certificate;
    Id go_name = quotient ? nat_div_go : nat_mod_go;
    if (!nat_certified || !bool_certified || !ble_certified || !sub_certified || !env.find(go_name)) {
        report = "missing verified arithmetic or loop";
        return;
    }
    auto saved = begin_declaration({});
    try {
        Id nat = make(Op::Const, nat_name), zero = make(Op::Nat, 0), one = make(Op::Nat, 1);
        Id x = local(nat), y = local(nat), fuel = local(nat);
        Id succ = make(Op::Const, nat_succ), ble = make(Op::Const, nat_ble);
        Id outer = make(Op::Const, name), go = make(Op::Const, go_name);
        Json::require(same_shape(env.at(name).type, make(Op::Pi, nat, make(Op::Pi, nat, nat)), 0),
                      "division has the wrong type");
        auto apply_proof = [&](Id function) {
            auto domain = application_telescope(infer(function, 0), 0).a;
            Json::require(level_equal(sort_of(domain, 0), 0), "division loop witness must be a proposition");
            Id witness = local(domain);
            return std::pair<Id, Id>{apply(function, witness), witness};
        };
        auto require_nat_equation = [&](Id actual, Id expected, const char* failure) {
            check_type(actual, nat, 0);
            check_type(expected, nat, 0);
            Json::require(compare(actual, expected, 0, true, true), failure);
        };

        report = "outer branches";
        auto outer_choice = checked_boolean_branches(apply_all(outer, {x, y}), apply_all(ble, {one, y}));
        require_nat_equation(apply_proof(outer_choice[0]).first, quotient ? zero : x,
                             "division has the wrong zero-divisor result");
        auto [outer_result, positive] = apply_proof(outer_choice[1]);
        Id initial = apply_all(go, {y, positive, apply(succ, x), x});
        require_nat_equation(outer_result, apply_proof(initial).first, "division starts its loop with different arguments");

        report = "loop branches";
        Id loop_step = apply_all(go, {y, positive, apply(succ, fuel), x});
        auto step_choice = checked_boolean_branches(apply_proof(loop_step).first, apply_all(ble, {y, x}));
        require_nat_equation(apply_proof(step_choice[0]).first, quotient ? zero : x,
                             "division has the wrong final result");
        Id difference = apply_all(make(Op::Const, nat_sub), {x, y});
        Id recursive = apply_proof(apply_all(go, {y, positive, fuel, difference})).first;
        Id expected = quotient ? apply(succ, recursive) : recursive;
        require_nat_equation(apply_proof(step_choice[1]).first, expected,
                             "division has the wrong recursive step");

        // For positive y, while y <= x, both x and the fuel decrease.
        // Starting with x + 1 ensures zero fuel is never observed.
        if (quotient) div_certified = true;
        else mod_certified = true;
        report = "verified";
    } catch (const Decline& failure) {
        report += ": ";
        report += failure.what();
    } catch (const Invalid& failure) {
        report += ": ";
        report += failure.what();
    }
    end_declaration(saved);
}

inline Id Kernel::reduce_nat(Id fn, Id arg, unsigned depth) {
    auto partial = terms[fn];
    if (partial.op != Op::App) return missing;
    auto head = terms[partial.a];
    if (head.op != Op::Const) return missing;
    bool add = head.a == nat_add && add_certified;
    bool mul = head.a == nat_mul && mul_certified;
    bool pow = head.a == nat_pow && pow_certified;
    bool beq = head.a == nat_beq && beq_certified;
    bool ble = head.a == nat_ble && ble_certified;
    bool sub = head.a == nat_sub && sub_certified;
    bool shift = head.a == nat_shift_left && shift_left_certified;
    bool shift_right = head.a == nat_shift_right && shift_right_certified;
    bool div = head.a == nat_div && head.c == 0 && div_certified;
    bool mod = head.a == nat_mod_core && head.c == 0 && mod_certified;
    if (!add && !mul && !pow && !beq && !ble && !sub && !shift && !shift_right && !div && !mod) return missing;
    auto read_small = [&](Id term, uint64_t& out) {
        out = 0;
        while (long_nat_chains || out < 64) {
            auto e = terms[whnf(term, depth + 1, true)];
            if (e.op == Op::Nat) {
                if (out > std::numeric_limits<uint64_t>::max() - e.a) return false;
                out += e.a;
                return true;
            }
            if (e.op == Op::Const && e.a == nat_zero) return true;
            if (e.op != Op::App || terms[e.a].op != Op::Const || terms[e.a].a != nat_succ) return false;
            if (long_nat_chains) step(depth);
            if (out == std::numeric_limits<uint64_t>::max()) return false;
            ++out;
            term = e.b;
        }
        return false;
    };
    if (beq || ble) {
        Id a = whnf(partial.b, depth + 1, true), b = whnf(arg, depth + 1, true);
        auto lhs = terms[a], rhs = terms[b];
#ifdef SCOPECHECK_GMP
        auto compare_binary = [&](const mpz_class& x, const mpz_class& y) {
            ++native_nat_steps;
            ++native_binary_nat_steps;
            return make(Op::Const, (beq ? x == y : x <= y) ? bool_true : bool_false);
        };
        auto binary_fallback = [&]() {
            if (!native_binary_arithmetic || (!broad_binary_inputs && (!native_nat_division || !ble))) return missing;
            auto x = read_binary_natural(a, depth + 1);
            if (!x) return missing;
            auto y = read_binary_natural(b, depth + 1);
            return y ? compare_binary(*x, *y) : missing;
        };
        if (broad_binary_inputs && (lhs.op != Op::Nat || rhs.op != Op::Nat) &&
            (lhs.op != Op::Const || lhs.a == nat_zero) &&
            (rhs.op != Op::Const || rhs.a == nat_zero)) return binary_fallback();
        if (lhs.op == Op::BinaryNat || rhs.op == Op::BinaryNat) {
            auto operand = [&](Id id, Expr term, mpz_class& value) {
                if (is_natural(term.op)) {
                    value = binary_natural(term);
                    return true;
                }
                uint64_t small;
                if (!read_small(id, small)) return false;
                value = static_cast<unsigned long>(small);
                return true;
            };
            mpz_class x, y;
            if (operand(a, lhs, x) && operand(b, rhs, y)) return compare_binary(x, y);
            return binary_fallback();
        }
#endif
        if (lhs.op == Op::BigNat || rhs.op == Op::BigNat) {
            auto digits = [&](Id id, Expr e, std::string& buffer) -> std::string_view {
                if (e.op == Op::BigNat) return big_naturals[e.a];
                uint64_t x;
                if (!read_small(id, x)) return {};
                buffer = std::to_string(x);
                return buffer;
            };
            std::string left, right;
            auto x = digits(a, lhs, left), y = digits(b, rhs, right);
            if (x.empty() || y.empty()) {
#ifdef SCOPECHECK_GMP
                return binary_fallback();
#else
                return missing;
#endif
            }
            bool result = beq ? x == y : x.size() == y.size() ? x <= y : x.size() < y.size();
            ++native_nat_steps;
            return make(Op::Const, result ? bool_true : bool_false);
        }
        uint64_t x, y;
        if (!read_small(a, x) || !read_small(b, y)) {
#ifdef SCOPECHECK_GMP
            return binary_fallback();
#else
            return missing;
#endif
        }
        ++native_nat_steps;
        return make(Op::Const, (beq ? x == y : x <= y) ? bool_true : bool_false);
    }
    auto large_arithmetic = [&]() {
        if (!native_big_arithmetic) return missing;
        Id left = whnf(partial.b, depth + 1, true);
        Id right = whnf(arg, depth + 1, true);
        NatOp operation = add ? NatOp::Add : mul ? NatOp::Multiply :
                          sub ? NatOp::Subtract : pow ? NatOp::Power : shift ? NatOp::Shift :
                          shift_right ? NatOp::ShiftRight : div ? NatOp::Divide : NatOp::Remainder;
        bool literals = is_natural(terms[left].op) && is_natural(terms[right].op);
        if (!literals && !div && !mod && !broad_binary_inputs) return missing;
#ifdef SCOPECHECK_GMP
        if (native_binary_arithmetic) return reduce_binary_arithmetic(left, right, operation, depth + 1);
#endif
        if (div || mod || shift_right) return missing;
        return reduce_big_arithmetic(left, right, operation, depth + 1);
    };
    uint64_t x, y;
    if (!read_small(arg, y)) return large_arithmetic();
    if (y == 0) {
        ++native_nat_steps;
        if (div || mod) ++native_division_steps;
        if (add || sub || shift || shift_right || mod) return partial.b;
        return make(Op::Nat, pow ? 1 : 0);
    }
    // The certified rule add x (succ 0) = succ (add x 0) exposes
    // a constructor even when x is a long or symbolic computation.
    if (lazy_nat_successor && add && y == 1 && !is_natural(terms[partial.b].op)) {
        ++native_nat_steps;
        return apply(make(Op::Const, nat_succ), partial.b);
    }
    if (!read_small(partial.b, x)) return large_arithmetic();
    if (shift) return large_arithmetic();
    if (pow && native_big_arithmetic) {
        Id result = large_arithmetic();
        if (result != missing) return result;
    }
    if (pow) {
        if (y > 2048) return missing;
        constexpr uint64_t base = 1'000'000'000;
        std::vector<uint64_t> digits{1};
        for (uint64_t i = 0; i < y; ++i) {
            step(depth);
            uint64_t carry = 0;
            for (auto& digit : digits) {
                uint64_t next = digit * x + carry;
                digit = next % base;
                carry = next / base;
            }
            if (carry) {
                digits.push_back(carry % base);
                if (carry >= base) digits.push_back(carry / base);
                if (digits.size() > 455) return missing;
            }
        }
        std::string expanded = std::to_string(digits.back());
        for (auto it = digits.rbegin() + 1; it != digits.rend(); ++it) {
            auto chunk = std::to_string(*it);
            expanded.append(9 - chunk.size(), '0');
            expanded += chunk;
        }
        ++native_nat_steps;
        return natural(expanded);
    }
    if (mul && y && x > std::numeric_limits<uint64_t>::max() / y) return large_arithmetic();
    uint64_t result = add ? x + y : sub ? (x >= y ? x - y : 0) :
                      shift_right ? (y < 64 ? x >> y : 0) :
                      div ? x / y : mod ? x % y : x * y;
    ++native_nat_steps;
    if (div || mod) ++native_division_steps;
    if (result <= missing) return make(Op::Nat, static_cast<Id>(result));
    return natural(std::to_string(result));
}

inline Id Kernel::reduce_big_arithmetic(Id left, Id right, NatOp operation, unsigned depth) {
    constexpr uint64_t base = 1'000'000'000;
    constexpr size_t decimal_limit = 4096;
    auto limbs = [&](Id id) {
        auto e = terms[id];
        if (e.op == Op::Nat) {
            std::vector<uint64_t> result{e.a % base};
            if (e.a >= base) result.push_back(e.a / base);
            return result;
        }
        const auto& digits = big_naturals[e.a];
        std::vector<uint64_t> result;
        for (size_t end = digits.size(); end > 0;) {
            step(depth);
            size_t begin = end > 9 ? end - 9 : 0;
            uint64_t limb = 0;
            std::from_chars(digits.data() + begin, digits.data() + end, limb);
            result.push_back(limb);
            end = begin;
        }
        return result;
    };
    auto trim = [](std::vector<uint64_t>& digits) {
        while (digits.size() > 1 && digits.back() == 0) digits.pop_back();
    };
    auto multiply = [&](const std::vector<uint64_t>& lhs, const std::vector<uint64_t>& rhs) {
        std::vector<uint64_t> result;
        if (lhs.size() + rhs.size() > (decimal_limit + 8) / 9 + 1) return result;
        result.resize(lhs.size() + rhs.size());
        for (size_t i = 0; i < lhs.size(); ++i) {
            uint64_t carry = 0;
            for (size_t j = 0; j < rhs.size(); ++j) {
                step(depth);
                uint64_t value = result[i + j] + lhs[i] * rhs[j] + carry;
                result[i + j] = value % base;
                carry = value / base;
            }
            result[i + rhs.size()] = carry;
        }
        trim(result);
        return result;
    };
    auto lhs = limbs(left), rhs = limbs(right);
    std::vector<uint64_t> result;
    if (operation == NatOp::Multiply) {
        result = multiply(lhs, rhs);
        if (result.empty()) return missing;
    } else if (operation == NatOp::Subtract) {
        if (lhs.size() < rhs.size() || (lhs.size() == rhs.size() &&
            std::lexicographical_compare(lhs.rbegin(), lhs.rend(), rhs.rbegin(), rhs.rend()))) return make(Op::Nat, 0);
        rhs.resize(lhs.size());
        uint64_t borrow = 0;
        for (size_t i = 0; i < lhs.size(); ++i) {
            step(depth);
            uint64_t subtrahend = rhs[i] + borrow;
            borrow = lhs[i] < subtrahend;
            result.push_back(lhs[i] + borrow * base - subtrahend);
        }
        trim(result);
    } else if (operation == NatOp::Power || operation == NatOp::Shift) {
        constexpr uint64_t max_exponent = 13'607;
        if (rhs.size() != 1 || rhs[0] > max_exponent) return missing;
        uint64_t exponent = rhs[0];
        if (operation == NatOp::Power) {
            result = {1};
        } else {
            result = std::move(lhs);
            lhs = {2};
        }
        while (exponent) {
            if (exponent & 1) {
                result = multiply(result, lhs);
                if (result.empty()) return missing;
            }
            exponent >>= 1;
            if (exponent) {
                lhs = multiply(lhs, lhs);
                if (lhs.empty()) return missing;
            }
        }
    } else {
        size_t size = std::max(lhs.size(), rhs.size());
        lhs.resize(size);
        rhs.resize(size);
        uint64_t carry = 0;
        for (size_t i = 0; i < size; ++i) {
            step(depth);
            uint64_t value = lhs[i] + rhs[i] + carry;
            result.push_back(value % base);
            carry = value / base;
        }
        if (carry) result.push_back(carry);
    }
    std::string decimal = std::to_string(result.back());
    for (auto it = result.rbegin() + 1; it != result.rend(); ++it) {
        auto chunk = std::to_string(*it);
        decimal.append(9 - chunk.size(), '0');
        decimal += chunk;
    }
    if (decimal.size() > decimal_limit) return missing;
    ++native_nat_steps;
    ++native_big_nat_steps;
    return natural(decimal);
}

#ifdef SCOPECHECK_GMP
inline mpz_class Kernel::binary_natural(Expr value) const {
    if (value.op == Op::Nat) return mpz_class(value.a);
    if (value.op == Op::BigNat) return mpz_class(big_naturals[value.a], 10);
    return binary_naturals[value.a];
}

inline std::optional<mpz_class> Kernel::read_binary_natural(Id term, unsigned depth) {
    unsigned long successors = 0;
    while (true) {
        auto value = terms[whnf(term, depth + 1, true)];
        if (is_natural(value.op)) return mpz_class(binary_natural(value) + successors);
        if (value.op == Op::Const && value.a == nat_zero && value.c == 0) return mpz_class(successors);
        if (value.op != Op::App) return std::nullopt;
        auto fn = terms[value.a];
        if (fn.op != Op::Const || fn.a != nat_succ || fn.c != 0) return std::nullopt;
        step(depth);
        ++successors;
        term = value.b;
    }
}

inline Id Kernel::store_binary_natural(mpz_class value) {
    constexpr size_t max_words = (128u << 20) / sizeof(mp_limb_t);
    if (mpz_fits_uint_p(value.get_mpz_t())) return make(Op::Nat, static_cast<Id>(value.get_ui()));
    size_t words = mpz_size(value.get_mpz_t());
    Id key = static_cast<Id>(value.get_ui()) * 2654435761u ^
             static_cast<Id>(mpz_getlimbn(value.get_mpz_t(), words - 1)) * 2246822519u ^
             static_cast<Id>(words) * 3266489917u;
    auto& slot = binary_natural_cache[key >> 24];
    if (slot.epoch == epoch && binary_naturals[terms[slot.term].a] == value) return slot.term;
    if (words > max_words - binary_natural_words) return missing;
    Id index = static_cast<Id>(binary_naturals.size());
    binary_naturals.push_back(std::move(value));
    binary_natural_words += words;
    Id term = make(Op::BinaryNat, index);
    slot = {epoch, term};
    return term;
}

inline Id Kernel::reduce_binary_arithmetic(Id left, Id right, NatOp operation, unsigned depth) {
    const size_t max_bits = (operation == NatOp::Power ? 16u : 4u) << 20;
    auto lhs = read_binary_natural(left, depth + 1);
    auto rhs = read_binary_natural(right, depth + 1);
    if (!lhs || !rhs) return missing;
    const auto& x = *lhs;
    const auto& y = *rhs;
    mpz_class result;
    size_t x_bits = mpz_sizeinbase(x.get_mpz_t(), 2);
    size_t y_bits = mpz_sizeinbase(y.get_mpz_t(), 2);
    switch (operation) {
    case NatOp::Add: result = x + y; break;
    case NatOp::Subtract: result = x >= y ? mpz_class(x - y) : mpz_class(0); break;
    case NatOp::Divide:
        if (y != 0) mpz_tdiv_q(result.get_mpz_t(), x.get_mpz_t(), y.get_mpz_t());
        break;
    case NatOp::Remainder:
        if (y == 0) result = x;
        else mpz_tdiv_r(result.get_mpz_t(), x.get_mpz_t(), y.get_mpz_t());
        break;
    case NatOp::Multiply:
        if (x != 0 && y != 0 && x_bits + y_bits > max_bits + 1) return missing;
        result = x * y;
        break;
    case NatOp::Shift:
        if (x == 0) break;
        if (x_bits > max_bits || !mpz_fits_ulong_p(y.get_mpz_t()) || y.get_ui() > max_bits - x_bits) return missing;
        mpz_mul_2exp(result.get_mpz_t(), x.get_mpz_t(), y.get_ui());
        break;
    case NatOp::ShiftRight:
        // A shift beyond the bit length has no surviving bits, regardless of
        // whether the count fits in a machine integer.
        if (mpz_fits_ulong_p(y.get_mpz_t()) && y.get_ui() < x_bits)
            mpz_fdiv_q_2exp(result.get_mpz_t(), x.get_mpz_t(), y.get_ui());
        break;
    case NatOp::Power:
        if (x <= 1) {
            result = (x == 1 || y == 0) ? 1 : 0;
            break;
        }
        if (!mpz_fits_ulong_p(y.get_mpz_t()) || y.get_ui() > (max_bits - 1) / (x_bits - 1)) return missing;
        mpz_pow_ui(result.get_mpz_t(), x.get_mpz_t(), y.get_ui());
        break;
    }
    size_t bits = mpz_sizeinbase(result.get_mpz_t(), 2);
    if (bits > max_bits) return missing;
    for (size_t work = 0; work < std::max(bits, std::max(x_bits, y_bits)); work += 4096) step(depth);
    Id term = store_binary_natural(std::move(result));
    if (term != missing) {
        ++native_nat_steps;
        ++native_binary_nat_steps;
        if (operation == NatOp::Divide || operation == NatOp::Remainder) ++native_division_steps;
    }
    return term;
}

inline bool Kernel::compare_successor_offsets(Id left, Id right, unsigned depth, bool proofs) {
    auto offset_head = [&](Id term) {
        auto e = terms[term];
        if (e.op != Op::App) return false;
        auto head = terms[e.c];
        return head.op == Op::Const && head.c == 0 && (head.a == nat_succ || head.a == nat_add);
    };
    if (!offset_head(left) || !offset_head(right)) return false;
    auto peel = [&](Id& term, mpz_class& count) {
        while (offset_head(term)) {
            auto e = terms[term], fn = terms[e.a];
            if (fn.op == Op::Const && fn.a == nat_succ) {
                ++count;
                term = e.b;
            } else if (fn.op == Op::App && terms[fn.a].op == Op::Const && terms[fn.a].a == nat_add) {
                auto number = terms[whnf(e.b, depth + 1, true)];
                if (!is_natural(number.op)) break;
                count += binary_natural(number);
                term = fn.b;
            } else break;
            step(depth, Work::Defeq);
            term = whnf(term, depth + 1, true);
        }
    };
    mpz_class left_offset, right_offset;
    peel(left, left_offset);
    peel(right, right_offset);
    // Certified add-by-a-literal applies this many successors to its base.
    // The fast path proves equality only when the offsets and bases agree.
    return left_offset != 0 && left_offset == right_offset && compare(left, right, depth + 1, proofs, true);
}

inline bool Kernel::compare_open_nat_step(Id left, Id right, unsigned depth) {
    auto application = terms[left];
    if (application.op != Op::App) return false;
    auto argument = terms[application.a];
    if (argument.op != Op::App) return false;
    auto operation = terms[argument.a];
    if (operation.op != Op::Const || operation.c != 0) return false;

    auto expansion = terms[right];
    if (expansion.op != Op::App) return false;
    Id previous = missing;
    auto expansion_function = terms[expansion.a];
    if (mul_certified && operation.a == nat_mul && expansion_function.op == Op::App) {
        auto add = terms[expansion_function.a];
        if (add.op != Op::Const || add.a != nat_add || add.c != 0) return false;
        Id repeated = mul_step_adds_term_last ? expansion.b : expansion_function.b;
        if (!same_shape(argument.b, repeated, depth + 1)) return false;
        previous = mul_step_adds_term_last ? expansion_function.b : expansion.b;
    } else if (sub_certified && operation.a == nat_sub && expansion_function.op == Op::Const &&
               expansion_function.a == nat_pred && expansion_function.c == 0) {
        previous = expansion.b;
    }
    if (previous == missing) return false;

    auto recursive_call = terms[previous];
    if (recursive_call.op != Op::App || !same_shape(application.a, recursive_call.a, depth + 1)) return false;
    auto successor = terms[whnf(application.b, depth + 1, true)];
    auto predecessor = terms[whnf(recursive_call.b, depth + 1, true)];
    if (!is_natural(successor.op) || !is_natural(predecessor.op)) return false;
    // This is a single checked recursion step, including the recorded
    // orientation of multiplication's addition on the open argument.
    return binary_natural(successor) == binary_natural(predecessor) + 1;
}
#endif

} // namespace arena
