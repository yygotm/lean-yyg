#pragma once

#include "json.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <ctime>
#include <deque>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#ifdef SCOPECHECK_NODE_PROFILE
#include <iostream>
#endif
#ifdef SCOPECHECK_GMP
#include <gmpxx.h>
#endif

namespace arena {

struct CpuTimer {
    std::clock_t& ticks;
    std::clock_t start = std::clock();
    ~CpuTimer() {
        auto finish = std::clock();
        if (start != std::clock_t(-1) && finish != std::clock_t(-1)) ticks += finish - start;
    }
};

constexpr Id missing = std::numeric_limits<Id>::max();

enum class LevelKind : Id { Zero, Succ, Max, IMax, Param };
enum class FieldSort : uint8_t { Proof, Data, Depends };
struct Level {
    LevelKind kind;
    bool polymorphic = false;
    FieldSort sort = FieldSort::Proof;
    Id a = 0, b = 0;
};

#ifdef SCOPECHECK_RUST_UNIVERSES
static_assert(sizeof(Level) == 16 && alignof(Level) == alignof(Id));
static_assert(offsetof(Level, kind) == 0 && offsetof(Level, polymorphic) == 4 && offsetof(Level, sort) == 5 &&
              offsetof(Level, a) == 8 && offsetof(Level, b) == 12);
static_assert(static_cast<Id>(LevelKind::Zero) == 0 && static_cast<Id>(LevelKind::Succ) == 1 &&
              static_cast<Id>(LevelKind::Max) == 2 && static_cast<Id>(LevelKind::IMax) == 3 &&
              static_cast<Id>(LevelKind::Param) == 4 && static_cast<Id>(FieldSort::Data) == 1);
extern "C" int32_t scopecheck_universe_form(const Level*, size_t, Id, Id, uint32_t, uint32_t*);
#endif

enum class Op : Id { Bound, Sort, Const, App, Lam, Pi, Let, Proj, Nat, BigNat, Local, String, Bytes, BinaryNat };
struct Expr {
    Op op : 4 = Op::Sort;
    Id loose : 27 = 0;  // One past the largest loose de Bruijn index.
    Id polymorphic : 1 = 0;
    Id a = 0, b = 0, c = 0;

    Expr() = default;
    Expr(Op operation, Id extent, bool poly, Id first, Id second, Id third)
        : op(operation), loose(extent), polymorphic(poly), a(first), b(second), c(third) {}
};
static_assert(sizeof(Expr) == 16);

#ifdef SCOPECHECK_NODE_PROFILE
// Diagnostic only. Compare the same physical keys as the temporary cache
// within one attempt. No renumbering, merging or reuse across attempts.
struct ProfiledTerms : std::vector<Expr> {
    enum Role { Other, Substitute, Inspect };
    Role role = Other;
    struct Scope {
        ProfiledTerms& table;
        Role saved;
        Scope(ProfiledTerms& t, Role r) : table(t), saved(t.role) { table.role = r; }
        ~Scope() { table.role = saved; }
    };
    struct Hash {
        size_t operator()(const std::array<Id, 4>& key) const {
            size_t hash = 0;
            for (Id v : key) hash = (hash ^ v) * 1099511628211ull;
            return hash;
        }
    };
    struct Totals {
        uint64_t created = 0, distinct = 0, substituted = 0, inspected = 0;
        void print(uint64_t line) const {
            std::cerr << "node_profile line=" << line << " created=" << created
                      << " distinct=" << distinct << " substituted=" << substituted
                      << " inspected=" << inspected << '\n';
        }
    } total;
    uint64_t input_line = 0;
    size_t base = 0;
    mutable std::vector<unsigned char> origin;
    void start() {
        base = size();
        origin.clear();
    }
    void touch(size_t id) const {
        if (role == Inspect && id >= base && id - base < origin.size() && origin[id - base])
            origin[id - base] = 2;
    }
    const Expr& operator[](size_t id) const { touch(id); return std::vector<Expr>::operator[](id); }
    Expr& operator[](size_t id) { touch(id); return std::vector<Expr>::operator[](id); }
    void finish() {
        std::unordered_set<std::array<Id, 4>, Hash> keys;
        Totals attempt;
        for (size_t i = 0; i < origin.size(); ++i) {
            const auto& e = at(base + i);
            if (e.op == Op::Local) continue;
            keys.insert({static_cast<Id>(e.op), e.a, e.b, e.c});
            ++attempt.created;
            attempt.substituted += origin[i] != 0;
            attempt.inspected += origin[i] == 2;
        }
        attempt.distinct = keys.size();
        total.created += attempt.created;
        total.distinct += attempt.distinct;
        total.substituted += attempt.substituted;
        total.inspected += attempt.inspected;
        if (attempt.created >= 100000) attempt.print(input_line);
        origin.clear();
    }
};
#define SCOPE_TERM_ROLE(role) ProfiledTerms::Scope profile_scope(terms, ProfiledTerms::role)
#else
#define SCOPE_TERM_ROLE(role) ((void)0)
#endif

enum class DeclKind { Axiom, Def, Thm, Opaque };
enum class ReducibilityHint : uint8_t { Opaque, Regular, Abbreviation };
enum class QuotKind : Id { Type, Mk, Lift, Ind };
struct Decl {
    DeclKind kind;
    Id name, type, value = missing;
    std::vector<Id> params;
    ReducibilityHint hint = ReducibilityHint::Regular;
    uint8_t nat_iteration_arity = 0;
    Id unfold_height = 0;
};

struct Constructor {
    Decl decl;
    Id fields;
};
struct Rule {
    Id ctor, fields, rhs;
    Id direct_minor = missing;
    std::vector<Id> direct_recursive_fields;
};
struct Inductive {
    Decl type, recursor;
    std::vector<Constructor> constructors;
    std::vector<Rule> rules;
    Id parameters, indices;
    bool impredicative, large_elim, recursive, projections, eta, k;
    Id exported_minors = missing;
    bool legacy = false;
};
struct AuxiliaryRecursor {
    Decl decl;
    std::vector<Rule> rules;
    Id indices, minors, motives;
};

// Fix only flags that stay unchanged throughout declaration retries.
// Validate each write, even if a later option would undo the change.
struct FixedOptionConflict : std::exception {
    const char* what() const noexcept override { return "option unavailable in the fixed Arena build"; }
};
#ifdef SCOPECHECK_ARENA
#ifndef SCOPECHECK_GMP
#error "The Arena configuration requires GMP"
#endif
template<bool Value> struct FixedOption {
    constexpr operator bool() const noexcept { return Value; }
    FixedOption& operator=(bool requested) {
        if (requested != Value) throw FixedOptionConflict{};
        return *this;
    }
    FixedOption& operator|=(bool requested) { return *this = Value || requested; }
    FixedOption& operator&=(bool requested) { return *this = Value && requested; }
};
#define SCOPE_OPTION(name, initial, fixed) FixedOption<fixed> name
#else
#define SCOPE_OPTION(name, initial, fixed) bool name = initial
#endif

class Kernel {
public:
    enum class Work : size_t { Other, Whnf, Beta, Open, Close, Lift, BatchSubstitute, Iota, Infer, Defeq,
                               Universe, UniverseCompare, Count };
    static constexpr std::array work_names{"other", "whnf", "beta", "open", "close", "lift", "batch_substitute",
                                          "iota", "infer", "defeq", "universe", "universe_compare"};
    enum class Cache : size_t { Open, Specialization, Whnf, Defeq, Infer, BatchOpen, Temporary, Close, Count };
    struct Profile {
        struct Lookups { uint64_t hit = 0, cold = 0, collision = 0; };
        std::array<uint64_t, static_cast<size_t>(Work::Count)> work{};
        std::array<Lookups, static_cast<size_t>(Cache::Count)> cache{};
        std::unordered_map<Id, uint64_t> delta;
        std::unordered_map<uint64_t, uint64_t> delta_slots;
        uint64_t delta_count = 0;
        uint64_t beta = 0, iota = 0, zeta = 0, projections = 0;
        uint64_t failed_equality_hits = 0;
        uint64_t eta_proofs_skipped = 0;
        uint64_t early_proofs = 0;
        uint64_t proof_matches = 0;
        uint64_t typed_spine_proofs = 0;
        uint64_t beta_closures = 0;
        unsigned deepest = 0;
        Work deepest_work = Work::Other;
        std::string outcome;
        std::string inferred_shape, expected_shape;
        std::string first_difference_left, first_difference_right;
        std::string reduced_difference_left, reduced_difference_right;
        std::string wide_universe_graph;
        std::string deepest_whnf_term;
        unsigned deepest_whnf_depth = 0;
        std::string deepest_infer_term;
        unsigned deepest_infer_depth = 0;
        struct FailedComparison { std::string_view rule; unsigned depth; std::string left, right; };
        std::array<FailedComparison, 80> recent_failures{};
        size_t failures = 0;
        uint64_t comparisons_failed = 0;
        struct EqTrace {
            struct Cost {
                uint64_t work = 0, delta = 0, open = 0, batch = 0, proof = 0, calls = 0, matched = 0;
            };
            unsigned depth = 0;
            bool proofs = false, delta = false;
            std::string_view outcome;
            Cost total;
            std::array<Cost, 3> arguments;
            std::string graph;
        };
        EqTrace first_eq, busiest_eq;
    };
    std::vector<Level> levels = {{LevelKind::Zero}};
#ifdef SCOPECHECK_NODE_PROFILE
    ProfiledTerms terms;
#else
    std::vector<Expr> terms;
#endif
    std::vector<Id> arguments;
    uint64_t pruned = 0;
    uint64_t reused = 0;
    uint64_t reused_closed_input_types = 0;
    uint64_t saved_closed_input_types = 0;
    uint64_t temporary_closed_input_types = 0;
    struct ClosedInputProfile {
        uint64_t unique = 0, repeat_declaration = 0, payload_bytes = 0, unmeasured_payloads = 0;
        std::array<uint64_t, 3> declaration_gaps{};
        std::clock_t repeat_cpu = 0;
    } closed_input_profile;
    uint64_t reused_open = 0;
    uint64_t reused_close = 0;
    uint64_t reused_universes = 0;
    uint64_t rustic_level_forms = 0;
    uint64_t reused_conversion = 0;
    uint64_t native_nat_steps = 0;
    uint64_t native_big_nat_steps = 0;
    uint64_t native_binary_nat_steps = 0;
    uint64_t native_division_steps = 0;
    uint64_t binary_input_retries = 0;
    std::string div_certificate, mod_certificate;
    uint64_t congruent_before_unfold = 0;
    uint64_t simultaneous_iota = 0;
    uint64_t direct_iota_steps = 0;
    uint64_t simultaneous_beta = 0;
    uint64_t sequential_retries = 0;
    uint64_t reused_batch_open = 0;
    uint64_t reused_batch_calls = 0, charged_batch_work = 0;
    uint64_t measured_batch_calls = 0, largest_batch_work = 0, measured_batch_collisions = 0;
    uint64_t reused_temporary = 0;
    uint64_t measured_temporary_nodes = 0;
    uint64_t numeric_head_retries = 0;
    uint64_t lazy_delta_successes = 0;
    uint64_t wide_cache_retries = 0;
    uint64_t eta_proof_field_retries = 0;
    uint64_t inductive_retries = 0;
    uint64_t eta_cycle_cutoffs = 0;
    uint64_t fused_projections = 0;
    uint64_t suspended_spine_successes = 0;
    uint64_t spine_search_cutoffs = 0;
    bool soft_spine_limit = false;
    SCOPE_OPTION(measure_search, false, false);
    bool stop_expired_whnf = false;
    unsigned spine_grace = 4096;
    uint64_t stopped_whnf = 0;
    uint64_t soft_expirations = 0, hard_unwinds = 0, no_reentry = 0;
    std::array<uint64_t, 5> reentry_work{};
    Profile::Lookups infer_events{}, specialize_events{};
    uint64_t let_open_work = 0, beta_open_work = 0;
    uint64_t proof_aware_k_reductions = 0;
    SCOPE_OPTION(measure_k_major, false, false);
    struct KMajorStats {
        uint64_t calls = 0, whnf_work = 0, resolved = 0, resolved_work = 0;
        unsigned nesting = 0;
    } k_major;
    SCOPE_OPTION(retry_iterative_declaration, false, true);
    uint64_t iterative_declaration_retries = 0;
    uint64_t telescope_fallbacks = 0;
    uint64_t deferred_whnf_tasks = 0;
    std::string scoped_retry_failure;
    unsigned work_budget = 1'000'000;
    SCOPE_OPTION(prune_substitution, true, true);
    SCOPE_OPTION(memoize_inference, true, true);
    SCOPE_OPTION(remember_closed_input_types, false, false);
    SCOPE_OPTION(profile_closed_input_types, false, false);
    SCOPE_OPTION(memoize_open, true, true);
    SCOPE_OPTION(memoize_close, false, true);
    SCOPE_OPTION(specialize_universes, true, true);
    SCOPE_OPTION(memoize_conversion, true, true);
    bool memoize_whnf_path = false;
    SCOPE_OPTION(checked_conversion_inference, false, true);
    SCOPE_OPTION(project_before_beta, false, true);
    SCOPE_OPTION(cache_eta_context_failures, false, true);
    SCOPE_OPTION(stable_eta_contexts, false, true);
    bool track_eta_dependencies = false;
    bool cache_level_checks = false;
    SCOPE_OPTION(guard_level_cases, false, true);
    SCOPE_OPTION(rust_level_forms, false, false);
    bool compare_suspended_spines = false;
    bool bounded_spine_search = false;
    unsigned spine_work = 2048;
    bool typed_spine_proofs = false;
    unsigned temporary_cache_ways = 1;
    unsigned substitution_cache_ways = 1;
    SCOPE_OPTION(keep_recent_temporary, false, false);
    SCOPE_OPTION(measure_conversion_time, false, false);
    SCOPE_OPTION(measure_check_attempts, false, false);
    SCOPE_OPTION(measure_application_prefixes, false, false);
    uint64_t application_prefix_checks = 0, application_prefix_type_checks = 0,
             application_prefix_type_successes = 0;
    SCOPE_OPTION(measure_steps, false, false);
    std::array<uint64_t, static_cast<size_t>(Work::Count)> measured_steps{};
    enum class OpenSite : size_t { Apply, CheckedApply, Binder, Conversion, Reduction, Count };
    static constexpr std::array open_sites{"apply", "checked_apply", "binder", "conversion", "reduction"};
    SCOPE_OPTION(measure_open_sites, false, false);
    SCOPE_OPTION(measure_open_lengths, false, false);
    struct OpenLength { uint64_t calls = 0, visits = 0; };
    std::array<std::array<OpenLength, 17>, 2> open_lengths{};
    uint64_t checked_verified_hits = 0, checked_hits = 0, checked_misses = 0;
    std::array<uint64_t, static_cast<size_t>(OpenSite::Count)> measured_open_sites{};
    SCOPE_OPTION(trace_eq_comparisons, false, false);
    SCOPE_OPTION(compare_spine_levels, true, true);
    std::clock_t conversion_cpu_ticks = 0;
    SCOPE_OPTION(hold_predicate_projections, false, false);
    bool hold_blocked_arithmetic = false;
    bool hold_large_nat_iterations = false;
    SCOPE_OPTION(reverse_type_comparison, false, false);
    SCOPE_OPTION(share_comparison_binders, false, true);
    SCOPE_OPTION(bidirectional_binders, false, true);
    SCOPE_OPTION(retry_unbounded_spines, true, true);
    SCOPE_OPTION(proof_aware_k, false, true);
    bool partial_recursor_eta = false;
    bool eta_function_results = false;
    bool iterative_open = false;
    bool iterative_substitution = false;
    bool scoped_input_typing = false;
    SCOPE_OPTION(retry_scoped_input_typing, false, true);
    SCOPE_OPTION(retry_eta_expansion, false, true);
    SCOPE_OPTION(retry_suspended_spines, false, true);
    SCOPE_OPTION(reject_disjoint_constructors, false, true);
    bool iterative_whnf_spines = false;
    bool resume_deep_comparisons = false;
    SCOPE_OPTION(long_nat_chains, false, false);
    SCOPE_OPTION(lazy_nat_successor, false, false);
    SCOPE_OPTION(defer_closed_whnf, false, false);
    bool defer_scoped_whnf = false;
    SCOPE_OPTION(retry_scoped_whnf, false, true);
    unsigned scoped_retry_budget = 0;
    SCOPE_OPTION(native_naturals, true, true);
    SCOPE_OPTION(native_big_arithmetic, false, true);
    SCOPE_OPTION(native_binary_arithmetic, false, true);
    SCOPE_OPTION(native_nat_division, false, true);
    SCOPE_OPTION(retry_binary_inputs, false, true);
    SCOPE_OPTION(retry_held_arithmetic, false, true);
    SCOPE_OPTION(retry_iterative_typing, false, true);
    unsigned proof_retry_budget = 0;
    bool hold_numeric_head = true;
    SCOPE_OPTION(lazy_delta, false, false);
    bool extended_lazy_delta = false;
    SCOPE_OPTION(retry_extended_lazy_delta, false, true);
    SCOPE_OPTION(ranked_lazy_delta, false, false);
    SCOPE_OPTION(staged_delta, false, false);
    bool iterative_application = false;
    bool iterative_binders = false;
    bool cache_failed_equalities = false;
    bool recursive_proof_types = false;
    bool eta_proof_fields = false;
    SCOPE_OPTION(prefer_proof_conversion, false, true);
    SCOPE_OPTION(prioritize_retries, false, true);
    SCOPE_OPTION(eta_known_sort, true, true);
    bool early_proof_comparison = false;
    SCOPE_OPTION(early_typed_proofs, false, false);
    SCOPE_OPTION(erase_annotations, false, false);
    SCOPE_OPTION(share_universe_instantiations, true, true);
    SCOPE_OPTION(retry_eta_proof_fields, true, true);
    SCOPE_OPTION(retry_recursive_proof_types, true, true);
    SCOPE_OPTION(retry_wide_caches, true, true);
    unsigned wide_cache_bits = 16;
    SCOPE_OPTION(spine_first, true, true);
    SCOPE_OPTION(batch_iota, true, true);
    bool batch_beta = true;
    SCOPE_OPTION(retry_beta, true, true);
    bool beta_closures = false;
    SCOPE_OPTION(beta_iota_branch, false, false);
    SCOPE_OPTION(direct_iota, false, false);
    SCOPE_OPTION(fused_beta_substitution, false, false);
    SCOPE_OPTION(memoize_batch_open, false, true);
    unsigned batch_open_threshold = 0;
    unsigned batch_open_cache_bits = 12;
    static constexpr unsigned batch_call_capacity = 12;
    unsigned batch_call_limit = batch_call_capacity;
    void enable_batch_calls(unsigned bits) {
        if (bits < 12 || bits > 18) throw std::invalid_argument("batch call cache size");
        batch_calls.resize(size_t{1} << bits);
    }
    SCOPE_OPTION(measure_batch_calls, false, false);
    SCOPE_OPTION(memoize_fused_open, false, false);
    SCOPE_OPTION(trim_batch_open, false, false);
    SCOPE_OPTION(batch_infer_application, false, true);
    bool batch_binders = false;
    bool batch_checked_application = false;
    SCOPE_OPTION(intern_temporary, true, true);
#undef SCOPE_OPTION
    Id out_param = missing, semi_out_param = missing, opt_param = missing, auto_param = missing;
    Id nat_name = missing, nat_zero = missing, nat_succ = missing, nat_add = missing, nat_mul = missing, nat_pow = missing;
    Id nat_pred = missing, nat_sub = missing, nat_shift_left = missing, nat_shift_right = missing, nat_brec_on = missing;
    Id nat_div = missing, nat_div_go = missing, nat_mod_core = missing, nat_mod_go = missing;
    Id nat_beq = missing, nat_ble = missing, bool_name = missing, bool_false = missing, bool_true = missing;
    Id eq_name = missing, eq_refl = missing;
    std::array<Id, 4> quot_names = {missing, missing, missing, missing};
    enum LiteralName : size_t {
        ByteArrayName, ByteArrayMk, ArrayName, ArrayMk, UInt8Name, UInt8OfNat, ListName, ListNil, ListCons,
        CharName, Utf8Encode, IsValidUtf8, IsValidUtf8Intro, StringName, StringMk, LiteralNameCount
    };
    std::array<Id, LiteralNameCount> literal_names = [] {
        std::array<Id, LiteralNameCount> names;
        names.fill(missing);
        return names;
    }();

    void print_batch_calls(std::ostream& output) const {
        if (measure_batch_calls)
            output << "batch_calls=" << measured_batch_calls << " largest_batch_work=" << largest_batch_work
                   << " batch_cache_hits=" << reused_batch_open
                   << " batch_cache_collisions=" << measured_batch_collisions << '\n';
    }
    void print_check_attempts(std::ostream& output) const {
        constexpr std::array modes{"sequential_beta", "unfold_numeric_head", "broad_binary_inputs",
                                   "unbounded_spines", "recursive_proof_types", "eta_proof_fields",
                                   "wide_caches", "held_arithmetic", "held_iterations", "iterative_application",
                                   "iterative_binders", "extended_lazy_delta", "cached_levels",
                                   "eta_dependencies", "resume_deep_comparisons", "deferred_scoped_whnf",
                                   "scoped_input_typing", "partial_recursor_eta", "eta_function_results",
                                   "suspended_spines"};
        for (const auto& [key, totals] : check_attempts) {
            auto [mode, budget, ways] = key;
            output << "check_attempt budget=" << budget << " cache_ways=" << ways << " mode=";
            bool first = true;
            for (size_t i = 0; i < modes.size(); ++i) {
                if ((mode & (1u << i)) == 0) continue;
                if (!first) output << ',';
                output << modes[i];
                first = false;
            }
            if (first) output << "base";
            output << " accepted=" << totals.accepted << " held_or_rejected=" << totals.unsuccessful
                   << " accepted_work=" << totals.accepted_work << " unsuccessful_work=" << totals.unsuccessful_work
                   << " accepted_cpu=" << static_cast<double>(totals.accepted_ticks) / CLOCKS_PER_SEC
                   << " unsuccessful_cpu=" << static_cast<double>(totals.unsuccessful_ticks) / CLOCKS_PER_SEC
                   << " mode_bits=" << mode << '\n';
            constexpr std::array reasons{"depth", "work", "conversion", "rejected", "other"};
            for (size_t i = 0; i < reasons.size(); ++i) {
                const auto& failure = totals.failures[i];
                if (failure.attempts)
                    output << "check_attempt_failure mode_bits=" << mode << " budget=" << budget
                           << " cache_ways=" << ways << " reason=" << reasons[i] << " attempts=" << failure.attempts
                           << " cpu=" << static_cast<double>(failure.ticks) / CLOCKS_PER_SEC << '\n';
                if (totals.recovered[i])
                    output << "check_recovery mode_bits=" << mode << " budget=" << budget
                           << " cache_ways=" << ways << " first_failure=" << reasons[i]
                           << " accepted=" << totals.recovered[i] << '\n';
            }
        }
    }

    void check(Decl declaration) {
        ensure_fresh(declaration.name);
        Json::require(terms[declaration.type].loose == 0 &&
                      (declaration.value == missing || terms[declaration.value].loose == 0),
                      "unbound de Bruijn index in a declaration");
        verify_declaration_body(declaration);
        Id name = declaration.name;
        if (retry_held_arithmetic && declaration.kind == DeclKind::Def)
            declaration.nat_iteration_arity = nat_iterator_arity(declaration);
        env.emplace(name, std::move(declaration));
        // An ordinary declaration cannot also introduce the inductive
        // required by natVal. Merely declaring the name is still allowed.
        if (name == nat_name) incompatible_nat_literal = true;
        if (name == out_param || name == semi_out_param || name == opt_param || name == auto_param)
            certify_annotation(env.at(name));
        if (native_naturals && nat_certified &&
            (name == nat_add || name == nat_mul || name == nat_pow || name == nat_beq || name == nat_ble ||
             ((native_big_arithmetic || native_nat_division) && name == nat_sub) ||
             (native_big_arithmetic && (name == nat_shift_left || name == nat_shift_right))) &&
            env.at(name).kind == DeclKind::Def)
            certify_nat_operation(name);
        if (native_naturals && native_nat_division && (name == nat_div || name == nat_mod_core) &&
            env.at(name).kind == DeclKind::Def)
            certify_nat_division(name);
    }

private:
    void verify_declaration_body(const Decl& declaration) {
        first_failure = AttemptFailure::Count;
        const bool preferred = prefer_proof_conversion && !(recursive_proof_types && eta_proof_fields);
        auto probe = [&] {
            return check_preferred_proofs(declaration) ||
                   (prioritize_retries && check_priority_retries(declaration));
        };
        auto verify = [&] {
            if (preferred && probe()) return;
            check_default_body(declaration);
        };
        if (batch_binders || batch_checked_application || soft_spine_limit) {
            try {
                if (preferred) {
                    if (probe()) return;
                } else {
                    check_body(declaration);
                    return;
                }
            } catch (const Decline&) {
                // Only the original search can decide to decline.
            } catch (const Invalid&) {
                // Confirm a rejection through the original search too.
            }
            ++telescope_fallbacks;
            first_failure = AttemptFailure::Count;
        }
        // check_body has discarded the probe's scratch state. Use the old
        // substitution order throughout the full search, including retries.
        struct RestoreBatch {
            Kernel& k;
            bool binders, application, soft_limit;
            ~RestoreBatch() {
                k.batch_binders = binders;
                k.batch_checked_application = application;
                k.soft_spine_limit = soft_limit;
            }
        } restore_batch{*this, batch_binders, batch_checked_application, soft_spine_limit};
        batch_binders = batch_checked_application = false;
        soft_spine_limit = false;
        try {
            verify();
        } catch (const Decline&) {
            if (!retry_iterative_declaration || (iterative_application && iterative_open)) throw;
            // check_body discarded the failed attempt's scratch arena. Keep the
            // verified environment immutable until the declaration succeeds.
            struct Restore {
                Kernel& kernel;
                bool application, open;
                ~Restore() {
                    kernel.iterative_application = application;
                    kernel.iterative_open = open;
                }
            } restore{*this, iterative_application, iterative_open};
            ++iterative_declaration_retries;
            iterative_application = iterative_open = true;
            verify();
        }
    }
    enum class ConversionRetry { EtaExpansion, SuspendedSpines };
    unsigned application_prefix_depth = missing;
    bool check_preferred_proofs(const Decl& declaration) {
        struct RestoreProofMode {
            Kernel& kernel;
            bool types, fields;
            ~RestoreProofMode() {
                kernel.recursive_proof_types = types;
                kernel.eta_proof_fields = fields;
            }
        } restore{*this, recursive_proof_types, eta_proof_fields};
        recursive_proof_types = true;
        eta_proof_fields = true;
        try {
            check_body(declaration);
            return true;
        } catch (const Decline&) {
            return false;
        } catch (const Invalid&) {
            return false;
        }
    }
    // An unsuccessful probe never decides a declaration. Each check_body
    // starts a new epoch, and the full original fallback remains available.
    bool check_priority_retries(const Decl& declaration) {
        const bool depth = first_failure == AttemptFailure::Depth;
        if (!depth && first_failure != AttemptFailure::Work) return false;
        if (depth && retry_scoped_input_typing && !scoped_input_typing &&
            check_with_scoped_input_retry(declaration)) return true;
        if (retry_suspended_spines && !compare_suspended_spines &&
            check_with_conversion_retry(declaration, ConversionRetry::SuspendedSpines)) return true;
        if (depth) {
            if (retry_binary_inputs && native_binary_arithmetic &&
                check_with_restricted_reduction(declaration, false, false, false)) return true;
            if (retry_held_arithmetic && hold_numeric_head && native_flags()) {
                if (check_with_restricted_reduction(declaration, true, false, false)) return true;
                if (retry_iterative_typing && (!iterative_application || !iterative_binders) &&
                    check_with_restricted_reduction(declaration, true, true, true)) return true;
            }
            return false;
        }
        // An open arithmetic expression may need only a congruence check.
        // Try that before paying for the larger proof and WHNF budgets.
        if (retry_held_arithmetic && hold_numeric_head && native_flags()) {
            struct RestoreBudget {
                unsigned& current;
                unsigned saved;
                ~RestoreBudget() { current = saved; }
            } restore{work_budget, work_budget};
            work_budget = std::min(work_budget, 250'000u);
            if (check_with_restricted_reduction(declaration, true, false, false)) return true;
        }
        if (!batch_beta || !retry_beta || !retry_recursive_proof_types) return false;
        {
            struct Restore {
                Kernel& kernel;
                bool types;
                ~Restore() {
                    kernel.batch_beta = true;
                    kernel.recursive_proof_types = types;
                }
            } restore{*this, recursive_proof_types};
            ++sequential_retries;
            batch_beta = false;
            recursive_proof_types = true;
            try {
                check_body(declaration);
                return true;
            } catch (const Decline& failure) {
                if (std::string_view(failure.what()) != "kernel work limit") return false;
            } catch (const Invalid&) {
                return false;
            }
        }
        if (proof_retry_budget && check_with_proof_budget(declaration)) return true;
        return retry_scoped_whnf && scoped_retry_budget && !defer_scoped_whnf &&
               check_with_scoped_whnf_retry(declaration);
    }
    void check_default_body(const Decl& declaration) {
        scoped_retry_failure.clear();
        try {
            check_with_binary_retry(declaration);
        } catch (const Decline& failure) {
            std::string_view reason = failure.what();
            bool depth_limit = reason == "kernel recursion depth limit";
            bool retry_arithmetic = retry_held_arithmetic && hold_numeric_head && native_flags() &&
                                    (depth_limit || reason == "kernel work limit");
            bool retry_typing = retry_iterative_typing && depth_limit && (!iterative_application || !iterative_binders);
            if (retry_scoped_input_typing && depth_limit && !scoped_input_typing &&
                check_with_scoped_input_retry(declaration)) return;
            if (retry_suspended_spines && !compare_suspended_spines &&
                (depth_limit || reason == "kernel work limit" || reason == "conversion outside the implemented rules") &&
                check_with_conversion_retry(declaration, ConversionRetry::SuspendedSpines)) return;
            bool accepted = retry_arithmetic && (check_with_restricted_reduction(declaration, true, false, false) ||
                                                 check_with_restricted_reduction(declaration, true, true, false));
            if (!accepted && retry_typing)
                accepted = check_with_restricted_reduction(declaration, retry_arithmetic, retry_arithmetic, true);
            if (!accepted && retry_extended_lazy_delta && !extended_lazy_delta && !ranked_lazy_delta &&
                (depth_limit || reason == "kernel work limit" || reason == "conversion outside the implemented rules"))
                accepted = check_with_lazy_delta_retry(declaration);
            if (!accepted && proof_retry_budget && (depth_limit || reason == "kernel work limit" ||
                                                    reason == "conversion outside the implemented rules"))
                accepted = check_with_proof_budget(declaration);
            if (!accepted && retry_typing)
                accepted = check_with_restricted_reduction(declaration, false, false, true, true);
            if (!accepted && retry_scoped_whnf && !defer_scoped_whnf &&
                (depth_limit || (scoped_retry_budget && reason == "kernel work limit")))
                accepted = check_with_scoped_whnf_retry(declaration);
            if (!accepted && retry_eta_expansion && reason == "conversion outside the implemented rules" &&
                (!partial_recursor_eta || !eta_function_results))
                accepted = check_with_conversion_retry(declaration, ConversionRetry::EtaExpansion);
            if (!accepted) throw;
        }
    }
    bool check_with_conversion_retry(const Decl& declaration, ConversionRetry strategy) {
        struct RestoreConversion {
            Kernel& kernel;
            bool recursors, results, spines;
            unsigned budget;
            ~RestoreConversion() {
                kernel.partial_recursor_eta = recursors;
                kernel.eta_function_results = results;
                kernel.compare_suspended_spines = spines;
                kernel.work_budget = budget;
            }
        } restore{*this, partial_recursor_eta, eta_function_results, compare_suspended_spines, work_budget};
        if (strategy == ConversionRetry::SuspendedSpines) compare_suspended_spines = true;
        else {
            partial_recursor_eta = true;
            eta_function_results = true;
        }
        work_budget = std::min(work_budget, 250'000u);
        return try_check_with_active_modes(declaration);
    }
    bool try_check_with_active_modes(const Decl& declaration) {
        if (prefer_proof_conversion && check_preferred_proofs(declaration)) return true;
        try {
            check_with_beta_retry(declaration);
            return true;
        } catch (const Decline&) {
            return false;
        } catch (const Invalid&) {
            return false;
        }
    }
    bool check_with_scoped_input_retry(const Decl& declaration) {
        struct RestoreTyping {
            Kernel& kernel;
            bool substitution;
            unsigned budget;
            ~RestoreTyping() {
                kernel.scoped_input_typing = false;
                kernel.iterative_substitution = substitution;
                kernel.work_budget = budget;
            }
        } restore{*this, iterative_substitution, work_budget};
        scoped_input_typing = true;
        iterative_substitution = true;
        work_budget = std::min(work_budget, 250'000u);
        return try_check_with_active_modes(declaration);
    }
    bool check_with_scoped_whnf_retry(const Decl& declaration) {
        struct RestoreScopedRetry {
            Kernel& kernel;
            bool batch, binary, whnf_path;
            unsigned budget;
            ~RestoreScopedRetry() {
                kernel.defer_scoped_whnf = false;
                kernel.batch_beta = batch;
                kernel.broad_binary_inputs = binary;
                kernel.memoize_whnf_path = whnf_path;
                kernel.work_budget = budget;
            }
        } restore{*this, batch_beta, broad_binary_inputs, memoize_whnf_path, work_budget};
        defer_scoped_whnf = true;
        broad_binary_inputs = native_binary_arithmetic;
        if (scoped_retry_budget) {
            work_budget = scoped_retry_budget;
            memoize_whnf_path = true;
        }
        auto attempt = [&](bool grouped) {
            batch_beta = grouped;
            try {
                check_body(declaration);
                return true;
            } catch (const Decline& failure) {
                scoped_retry_failure += grouped ? " grouped: " : "sequential: ";
                scoped_retry_failure += failure.what();
            } catch (const Invalid& failure) {
                scoped_retry_failure += grouped ? " grouped: " : "sequential: ";
                scoped_retry_failure += failure.what();
            }
            return false;
        };
        return attempt(false) || (scoped_retry_budget && restore.batch && attempt(true));
    }
    enum class AttemptFailure : size_t { Depth, Work, Conversion, Rejected, Other, Count };
    AttemptFailure first_failure = AttemptFailure::Count;
    struct CheckAttemptTotals {
        struct Failure { uint64_t attempts = 0; std::clock_t ticks = 0; };
        uint64_t accepted = 0, unsuccessful = 0;
        uint64_t accepted_work = 0, unsuccessful_work = 0;
        std::clock_t accepted_ticks = 0, unsuccessful_ticks = 0;
        std::array<Failure, static_cast<size_t>(AttemptFailure::Count)> failures;
        std::array<uint64_t, static_cast<size_t>(AttemptFailure::Count)> recovered{};
    };
    std::map<std::array<unsigned, 3>, CheckAttemptTotals> check_attempts;
    CheckAttemptTotals& current_check_attempt() {
        const std::array modes{
            !batch_beta, !hold_numeric_head, broad_binary_inputs, !bounded_spine_search,
            recursive_proof_types, eta_proof_fields, wide_cache_active, hold_blocked_arithmetic,
            hold_large_nat_iterations, iterative_application, iterative_binders, extended_lazy_delta,
            cache_level_checks, track_eta_dependencies, resume_deep_comparisons, defer_scoped_whnf,
            scoped_input_typing, partial_recursor_eta, eta_function_results, compare_suspended_spines,
        };
        unsigned mode = 0;
        for (size_t i = 0; i < modes.size(); ++i) mode |= static_cast<unsigned>(modes[i]) << i;
        return check_attempts[{mode, work_budget, temporary_cache_ways}];
    }
    struct CheckAttemptTimer {
        CheckAttemptTotals* totals;
        const unsigned& fuel;
        unsigned budget;
        std::clock_t start;
        bool accepted = false;
        AttemptFailure reason = AttemptFailure::Other;
        void record_failure() {
            try {
                throw;
            } catch (const Decline& failure) {
                std::string_view text = failure.what();
                if (text == "kernel recursion depth limit") reason = AttemptFailure::Depth;
                else if (text == "kernel work limit") reason = AttemptFailure::Work;
                else if (text == "conversion outside the implemented rules") reason = AttemptFailure::Conversion;
            } catch (const Invalid&) {
                reason = AttemptFailure::Rejected;
            } catch (...) {
                // Other interruptions retain their own aggregate.
            }
        }
        ~CheckAttemptTimer() {
            if (!totals) return;
            const auto end = std::clock();
            auto elapsed = start != std::clock_t(-1) && end != std::clock_t(-1) ? end - start : 0;
            if (accepted) {
                ++totals->accepted;
                totals->accepted_work += budget - fuel;
                totals->accepted_ticks += elapsed;
            } else {
                ++totals->unsuccessful;
                totals->unsuccessful_work += budget - fuel;
                totals->unsuccessful_ticks += elapsed;
                auto& failure = totals->failures[static_cast<size_t>(reason)];
                ++failure.attempts;
                failure.ticks += elapsed;
            }
        }
    };
    bool broad_binary_inputs = false;
    bool check_with_lazy_delta_retry(const Decl& declaration) {
        struct RestoreLazyDelta {
            bool& enabled;
            ~RestoreLazyDelta() { enabled = false; }
        } restore{extended_lazy_delta};
        extended_lazy_delta = true;
        try {
            check_body(declaration);
            return true;
        } catch (const Decline&) {
            return false;
        } catch (const Invalid&) {
            return false;
        }
    }
    void check_with_binary_retry(const Decl& declaration) {
        try {
            check_with_spine_retry(declaration);
        } catch (const Decline&) {
            if (!native_binary_arithmetic || !retry_binary_inputs) throw;
            ++binary_input_retries;
            broad_binary_inputs = true;
            struct RestoreBinaryInputs {
                bool& broad;
                ~RestoreBinaryInputs() { broad = false; }
            } restore{broad_binary_inputs};
            check_with_spine_retry(declaration);
        }
    }
    bool check_with_restricted_reduction(const Decl& declaration, bool hold_arithmetic, bool hold_iterations,
                                         bool iterative_typing, bool resume_comparison = false) {
        // The original check already tried unfolding these operations. A
        // separate declaration epoch lets conversion try congruence on their
        // certified heads before traversing open unary recursion.
        struct RestoreRetryModes {
            Kernel& kernel;
            bool applications, binders, open, whnf_spines, resume;
            ~RestoreRetryModes() {
                kernel.hold_blocked_arithmetic = false;
                kernel.hold_large_nat_iterations = false;
                kernel.broad_binary_inputs = false;
                kernel.iterative_application = applications;
                kernel.iterative_binders = binders;
                kernel.iterative_open = open;
                kernel.iterative_whnf_spines = whnf_spines;
                kernel.resume_deep_comparisons = resume;
            }
        } restore{*this, iterative_application, iterative_binders, iterative_open, iterative_whnf_spines,
                  resume_deep_comparisons};
        hold_blocked_arithmetic = hold_arithmetic;
        hold_large_nat_iterations = hold_iterations;
        broad_binary_inputs = native_binary_arithmetic && retry_binary_inputs;
        iterative_application |= iterative_typing;
        iterative_binders |= iterative_typing;
        iterative_open |= iterative_typing;
        iterative_whnf_spines |= iterative_typing;
        resume_deep_comparisons |= resume_comparison;
        try {
            check_with_beta_retry(declaration);
            return true;
        } catch (const Decline&) {
            return false;
        } catch (const Invalid&) {
            // Restricted reduction may leave a required type shape hidden.
            return false;
        }
    }
    bool check_with_proof_budget(const Decl& declaration) {
        struct RestoreProofRetry {
            Kernel& kernel;
            bool beta, proof_types, proof_fields, applications, binders, bounded, level_cache, eta_dependencies;
            unsigned ways, budget;
            ~RestoreProofRetry() {
                kernel.batch_beta = beta;
                kernel.recursive_proof_types = proof_types;
                kernel.eta_proof_fields = proof_fields;
                kernel.iterative_application = applications;
                kernel.iterative_binders = binders;
                kernel.bounded_spine_search = bounded;
                kernel.cache_level_checks = level_cache;
                kernel.track_eta_dependencies = eta_dependencies;
                kernel.temporary_cache_ways = ways;
                kernel.work_budget = budget;
            }
        } restore{*this, batch_beta, recursive_proof_types, eta_proof_fields, iterative_application,
                  iterative_binders, bounded_spine_search, cache_level_checks, track_eta_dependencies,
                  temporary_cache_ways, work_budget};
        batch_beta = false;
        recursive_proof_types = true;
        eta_proof_fields = true;
        iterative_application = true;
        iterative_binders = true;
        temporary_cache_ways = 8;
        work_budget = proof_retry_budget;
        auto attempt = [&] {
            try {
                check_body(declaration);
                return true;
            } catch (const Decline&) {
                return false;
            } catch (const Invalid&) {
                return false;
            }
        };
        if (attempt()) return true;
        if (!bounded_spine_search || !retry_unbounded_spines) return false;
        // The per-comparison cutoff can abandon congruence repeatedly,
        // although the declaration's overall budget is sufficient. The
        // alternative keeps that overall budget and shares universe checks.
        bounded_spine_search = false;
        cache_level_checks = true;
        track_eta_dependencies = true;
        temporary_cache_ways = restore.ways;
        return attempt();
    }
    void check_with_spine_retry(const Decl& declaration) {
        try {
            check_with_proof_retry(declaration);
        } catch (const Decline&) {
            if (!bounded_spine_search || !retry_unbounded_spines) throw;
            bounded_spine_search = false;
            struct RestoreSpineSearch {
                bool& bounded;
                ~RestoreSpineSearch() { bounded = true; }
            } restore{bounded_spine_search};
            check_with_proof_retry(declaration);
        }
    }
    void check_with_field_retry(const Decl& declaration) {
        try {
            check_with_cache_retry(declaration);
        } catch (const Decline& failure) {
            if (eta_proof_fields || !retry_eta_proof_fields ||
                std::string_view(failure.what()) != "conversion outside the implemented rules") throw;
            ++eta_proof_field_retries;
            eta_proof_fields = true;
            try {
                check_with_cache_retry(declaration);
            } catch (...) {
                eta_proof_fields = false;
                throw;
            }
            eta_proof_fields = false;
        }
    }

    void check_with_proof_retry(const Decl& declaration) {
        try {
            check_with_field_retry(declaration);
        } catch (const Decline&) {
            if (recursive_proof_types || !retry_recursive_proof_types) throw;
            // Retry in a new declaration epoch, with the same checks on the
            // types of proofs but allowing proof irrelevance within those types.
            recursive_proof_types = true;
            try {
                check_with_field_retry(declaration);
            } catch (...) {
                recursive_proof_types = false;
                throw;
            }
            recursive_proof_types = false;
        }
    }

public:
    void check_inductive(std::vector<Inductive> groups, std::vector<AuxiliaryRecursor> auxiliaries);
    void check_quotient(Decl declaration, QuotKind kind, bool legacy);
    void configure_typing_cache(bool universe, unsigned bits) {
        if (bits < 12 || bits > 16) throw Invalid("invalid cache size");
        if (universe) {
            universe_shift = 32 - bits;
            universe_cache.resize(size_t{1} << bits);
        } else {
            inference_shift = 32 - bits;
            inference_cache.resize(size_t{1} << bits);
        }
    }
    void enable_wide_caches() {
        size_t capacity = size_t{1} << wide_cache_bits;
        wide_open.resize(capacity);
        wide_normal.resize(capacity);
        wide_equality.resize(capacity);
        wide_temporary.resize(capacity);
        if (checked_conversion_inference) wide_checked_inference.resize(capacity);
        wide_cache_active = true;
    }
    Profile replay(const Decl& declaration, bool grouped, bool proof_types, bool proof_fields, bool early_proofs,
                   bool binary_inputs, unsigned diagnostic_budget) {
        ensure_fresh(declaration.name);
        first_failure = AttemptFailure::Count;
        Profile profile;
        bool saved_batch = batch_beta, saved_bytes = bytes_certified, saved_string = string_certified;
        bool saved_proofs = recursive_proof_types;
        bool saved_fields = eta_proof_fields;
        bool saved_early = early_proof_comparison;
        bool saved_binary_inputs = broad_binary_inputs;
        unsigned saved_budget = work_budget;
        batch_beta = grouped;
        recursive_proof_types = proof_types || saved_proofs;
        eta_proof_fields = proof_fields || saved_fields;
        early_proof_comparison = early_proofs || saved_early;
        broad_binary_inputs = binary_inputs || saved_binary_inputs;
        if (diagnostic_budget) work_budget = diagnostic_budget;
        set_profile(&profile);
        try {
            check_body(declaration);
            profile.outcome = "accept";
        } catch (const Decline& failure) {
            profile.outcome = failure.what();
        } catch (const Invalid& failure) {
            profile.outcome = std::string("reject: ") + failure.what();
        } catch (...) {
            set_profile(nullptr);
            batch_beta = saved_batch;
            recursive_proof_types = saved_proofs;
            eta_proof_fields = saved_fields;
            early_proof_comparison = saved_early;
            broad_binary_inputs = saved_binary_inputs;
            work_budget = saved_budget;
            bytes_certified = saved_bytes;
            string_certified = saved_string;
            throw;
        }
        set_profile(nullptr);
        batch_beta = saved_batch;
        recursive_proof_types = saved_proofs;
        eta_proof_fields = saved_fields;
        early_proof_comparison = saved_early;
        broad_binary_inputs = saved_binary_inputs;
        work_budget = saved_budget;
        bytes_certified = saved_bytes;
        string_certified = saved_string;
        return profile;
    }
    Profile replay_inductive(const std::vector<Inductive>& groups,
                             const std::vector<AuxiliaryRecursor>& auxiliaries, bool grouped,
                             bool proof_types, bool proof_fields, bool early_proofs, unsigned diagnostic_budget) const {
        auto snapshot = std::make_unique<Kernel>(*this);
        Profile profile;
        snapshot->set_profile(&profile);
        snapshot->batch_beta = grouped;
        snapshot->recursive_proof_types |= proof_types;
        snapshot->eta_proof_fields |= proof_fields;
        snapshot->early_proof_comparison |= early_proofs;
        if (diagnostic_budget) snapshot->work_budget = diagnostic_budget;
        try {
            snapshot->check_inductive_once(groups, auxiliaries);
            profile.outcome = "accept";
        } catch (const Decline& failure) {
            profile.outcome = failure.what();
        } catch (const Invalid& failure) {
            profile.outcome = std::string("reject: ") + failure.what();
        }
        return profile;
    }
    Id natural(std::string_view digits) {
        Id value = 0;
        if (std::from_chars(digits.data(), digits.data() + digits.size(), value).ec == std::errc{})
            return make(Op::Nat, value);
        if (digits.size() > 4096) throw Decline("natural literal exceeds the digit limit");
        auto offset = static_cast<Id>(big_naturals.size());
        big_naturals.emplace_back(digits);
        return make(Op::BigNat, offset);
    }
    void literal(Op op, std::string value) {
        if (literal_values.size() >= missing) throw Decline("literal table limit");
        auto id = static_cast<Id>(literal_values.size());
        literal_values.push_back(std::move(value));
        make(op, id);
    }
    Id load_level(LevelKind kind, Id a, Id b = 0) {
        if (levels.size() >= missing) throw Decline("level table limit");
        bool polymorphic = kind == LevelKind::Param ||
            (kind != LevelKind::Zero && (levels[a].polymorphic || levels[b].polymorphic));
        FieldSort sort = FieldSort::Proof;
        switch (kind) {
        case LevelKind::Zero: break;
        case LevelKind::Param: sort = FieldSort::Depends; break;
        case LevelKind::Succ: sort = FieldSort::Data; break;
        case LevelKind::IMax: sort = levels[b].sort; break;
        case LevelKind::Max: {
            auto left = levels[a].sort, right = levels[b].sort;
            if (left == FieldSort::Data || right == FieldSort::Data) sort = FieldSort::Data;
            else if (left != FieldSort::Proof || right != FieldSort::Proof) sort = FieldSort::Depends;
            break;
        }
        }
        auto id = static_cast<Id>(levels.size());
        levels.push_back({kind, polymorphic, sort, a, b});
        return id;
    }
    void finish() const {
        if (quot_count != 0 && quot_count != quot_names.size()) throw Decline("incomplete quotient package");
    }
    unsigned native_flags() const {
        return add_certified | (mul_certified << 1) | (pow_certified << 2) |
               (beq_certified << 3) | (ble_certified << 4) | (sub_certified << 5) | (shift_left_certified << 6) |
               (div_certified << 7) | (mod_certified << 8) | (shift_right_certified << 9);
    }

private:
    struct Scratch {
        size_t terms, levels, arguments, naturals;
#ifdef SCOPECHECK_GMP
        size_t binary_naturals, binary_words;
#endif
    };
    Scratch scratch_sizes() const {
        return {terms.size(), levels.size(), arguments.size(), big_naturals.size()
#ifdef SCOPECHECK_GMP
                , binary_naturals.size(), binary_natural_words
#endif
        };
    }
    void ensure_fresh(Id name) const {
        Json::require(!env.find(name), "duplicate declaration");
    }
    void set_params(const std::vector<Id>& params) {
        if (++epoch == 0) {
            std::fill(batch_calls.begin(), batch_calls.end(), BatchCall{});
            std::fill(inference_cache.begin(), inference_cache.end(), Inferred{});
            open_cache.fill({});
            std::fill(close_cache.begin(), close_cache.end(), Opened{});
            std::fill(universe_cache.begin(), universe_cache.end(), Specialized{});
            normal_cache.fill({});
            equality_cache.fill({});
            temporary_cache.fill({});
            checked_inference_cache.fill({});
            generated_levels.fill({});
            argument_lists.fill({});
            checked_levels.fill({});
            compared_levels.fill({});
            comparison_binders.fill({});
            eta_contexts.fill({});
            eta_failures.fill({});
#ifdef SCOPECHECK_GMP
            binary_natural_cache.fill({});
#endif
            std::fill(wide_open.begin(), wide_open.end(), Opened{});
            std::fill(wide_normal.begin(), wide_normal.end(), Normal{});
            std::fill(wide_equality.begin(), wide_equality.end(), Equality{});
            std::fill(wide_temporary.begin(), wide_temporary.end(), Temporary{});
            std::fill(wide_checked_inference.begin(), wide_checked_inference.end(), Inferred{});
            epoch = 1;
        }
        current_params = params;
        std::sort(current_params.begin(), current_params.end());
        Json::require(std::adjacent_find(current_params.begin(), current_params.end()) == current_params.end(),
                      "duplicate universe parameter");
        Json::require(current_params.empty() || current_params.front() != 0, "anonymous universe parameter");
    }
    Scratch begin_declaration(const std::vector<Id>& params) {
        set_params(params);
#ifdef SCOPECHECK_NODE_PROFILE
        terms.start();
#endif
        source_terms = terms.size();
        in_declaration = true;
        fuel = work_budget;
        return scratch_sizes();
    }
    void end_declaration(Scratch saved) {
#ifdef SCOPECHECK_NODE_PROFILE
        terms.finish();
#endif
        deferred_whnf_results.clear();
        deferred_binders.clear();
        current_params.clear();
        in_declaration = false;
        terms.resize(saved.terms);
        local_frontiers.clear();
        levels.resize(saved.levels);
        arguments.resize(saved.arguments);
        big_naturals.resize(saved.naturals);
#ifdef SCOPECHECK_GMP
        binary_naturals.resize(saved.binary_naturals);
        binary_natural_words = saved.binary_words;
#endif
        locals.clear();
    }
    std::optional<size_t> closed_type_payload(Id root, Scratch saved) const {
        std::unordered_set<Id> nodes, universe_nodes, universe_arguments;
        std::vector<Id> pending{root}, pending_levels;
        while (!pending.empty()) {
            Id id = pending.back();
            pending.pop_back();
            if (id < saved.terms || !nodes.insert(id).second) continue;
            if (nodes.size() > 2048) return std::nullopt;
            auto term = terms[id];
            switch (term.op) {
            case Op::App: case Op::Lam: case Op::Pi:
                pending.insert(pending.end(), {term.a, term.b});
                break;
            case Op::Let:
                pending.insert(pending.end(), {term.a, term.b, term.c});
                break;
            case Op::Proj: pending.push_back(term.c); break;
            case Op::Sort: pending_levels.push_back(term.a); break;
            case Op::Const:
                for (Id i = 0; i < term.c; ++i) {
                    Id index = term.b + i;
                    if (index >= saved.arguments && universe_arguments.insert(index).second)
                        pending_levels.push_back(arguments[index]);
                }
                break;
            case Op::BigNat:
                if (term.a >= saved.naturals) return std::nullopt;
                break;
            case Op::BinaryNat:
#ifdef SCOPECHECK_GMP
                if (term.a >= saved.binary_naturals) return std::nullopt;
#endif
                break;
            default: break;
            }
        }
        while (!pending_levels.empty()) {
            Id id = pending_levels.back();
            pending_levels.pop_back();
            if (id < saved.levels || !universe_nodes.insert(id).second) continue;
            if (universe_nodes.size() > 2048) return std::nullopt;
            auto level = levels[id];
            if (level.kind == LevelKind::Succ || level.kind == LevelKind::Max || level.kind == LevelKind::IMax)
                pending_levels.push_back(level.a);
            if (level.kind == LevelKind::Max || level.kind == LevelKind::IMax) pending_levels.push_back(level.b);
        }
        return nodes.size() * sizeof(Expr) + universe_nodes.size() * sizeof(Level) + universe_arguments.size() * sizeof(Id);
    }

    void record_closed_input_profile(Scratch saved) {
        size_t declaration = env.size() + 1;
        for (auto [term, type, cpu] : pending_closed_input_profile) {
            if (term >= last_closed_input_declaration.size())
                last_closed_input_declaration.resize(static_cast<size_t>(term) + 1);
            auto& previous = last_closed_input_declaration[term];
            if (previous == declaration) continue;
            if (previous == 0) {
                ++closed_input_profile.unique;
                auto bytes = closed_type_payload(type, saved);
                if (bytes) closed_input_profile.payload_bytes += *bytes;
                else ++closed_input_profile.unmeasured_payloads;
            } else {
                ++closed_input_profile.repeat_declaration;
                size_t gap = declaration - previous;
                ++closed_input_profile.declaration_gaps[gap <= 32 ? 0 : gap <= 1024 ? 1 : 2];
                closed_input_profile.repeat_cpu += cpu;
            }
            previous = declaration;
        }
    }

    void check_body(const Decl& declaration) {
        auto saved = begin_declaration(declaration.params);
        CheckAttemptTimer attempt{measure_check_attempts ? &current_check_attempt() : nullptr, fuel,
                                  work_budget, measure_check_attempts ? std::clock() : 0};
        collect_closed_input_types = remember_closed_input_types;
        try {
            if (defer_closed_whnf || defer_scoped_whnf) check_deferred_body(declaration);
            else check_body_once(declaration);
            for (auto [term, type] : pending_closed_input_types) {
                if (term >= closed_input_types.size()) closed_input_types.resize(static_cast<size_t>(term) + 1);
                if (closed_input_types[term] == 0) ++saved_closed_input_types;
                closed_input_types[term] = type + 1;
            }
            temporary_closed_input_types += pending_temporary_closed_input_types;
            if (profile_closed_input_types) record_closed_input_profile(saved);
        } catch (...) {
            if (measure_check_attempts || (prioritize_retries && first_failure == AttemptFailure::Count)) {
                attempt.record_failure();
                if (first_failure == AttemptFailure::Count) first_failure = attempt.reason;
            }
            collect_closed_input_types = false;
            pending_closed_input_types.clear();
            pending_temporary_closed_input_types = 0;
            pending_closed_input_profile.clear();
            end_declaration(saved);
            throw;
        }
        collect_closed_input_types = false;
        pending_closed_input_types.clear();
        pending_temporary_closed_input_types = 0;
        pending_closed_input_profile.clear();
        end_declaration(saved);
        attempt.accepted = true;
        if (attempt.totals && first_failure != AttemptFailure::Count)
            ++attempt.totals->recovered[static_cast<size_t>(first_failure)];
    }
    void check_body_once(const Decl& declaration) {
        Id universe = sort_of(declaration.type, 0);
        if (declaration.kind == DeclKind::Thm)
            Json::require(level_equal(universe, 0), "theorem type is not a proposition");
        if (declaration.value != missing) check_type(declaration.value, declaration.type, 0);
    }
    void check_deferred_body(const Decl& declaration) {
        std::vector<DeferredWhnf> pending;
        struct RestoreDeferredMode {
            bool& active;
            ~RestoreDeferredMode() { active = false; }
        } restore{in_deferred_body};
        in_deferred_body = true;
        while (true) {
            try {
                if (pending.empty()) {
                    check_body_once(declaration);
                    return;
                }
                auto task = pending.back();
                struct RestoreWhnfTask {
                    bool& active;
                    ~RestoreWhnfTask() { active = false; }
                } task_scope{in_deferred_task};
                in_deferred_task = true;
                Id result = whnf(task.term, 0, task.delta, task.hold);
                if (terms[result].loose || frontier_of(result) > frontier_of(task.term))
                    throw Decline("deferred reduction escaped its local scope");
                deferred_whnf_results.emplace(task.key(), result);
                pending.pop_back();
            } catch (const DeferredWhnf& task) {
                if (std::any_of(pending.begin(), pending.end(), [&](const DeferredWhnf& ancestor) {
                        return ancestor.key() == task.key();
                    }))
                    throw Decline("cycle in deferred normalization");
                pending.push_back(task);
                ++deferred_whnf_tasks;
            }
        }
    }
    void check_with_beta_retry(const Decl& declaration) {
        try {
            check_body(declaration);
        } catch (const Decline&) {
            if (!batch_beta || !retry_beta) throw;
            ++sequential_retries;
            batch_beta = false;
            try {
                check_body(declaration);
            } catch (...) {
                batch_beta = true;
                throw;
            }
            batch_beta = true;
        }
    }
    void check_with_numeric_retry(const Decl& declaration) {
        try {
            check_with_beta_retry(declaration);
        } catch (const Decline&) {
            if (!hold_numeric_head || !native_flags()) throw;
            ++numeric_head_retries;
            hold_numeric_head = false;
            try {
                check_with_beta_retry(declaration);
            } catch (...) {
                hold_numeric_head = true;
                throw;
            }
            hold_numeric_head = true;
        }
    }
    void check_with_cache_retry(const Decl& declaration) {
        try {
            check_with_numeric_retry(declaration);
        } catch (const Decline& failure) {
            std::string_view reason = failure.what();
            if (wide_cache_active || !retry_wide_caches ||
                (reason != "kernel work limit" && reason != "kernel recursion depth limit")) throw;
            enable_wide_caches();
            ++wide_cache_retries;
            bool old_failed_equalities = cache_failed_equalities;
            cache_failed_equalities = true;
            try {
                check_with_numeric_retry(declaration);
            } catch (...) {
                wide_cache_active = false;
                cache_failed_equalities = old_failed_equalities;
                throw;
            }
            wide_cache_active = false;
            cache_failed_equalities = old_failed_equalities;
        }
    }

public:
    Id make(Op op, Id a = 0, Id b = 0, Id c = 0) {
        SCOPE_TERM_ROLE(Other);
        if (op == Op::App) c = terms[a].op == Op::App ? terms[a].c : a;
        Temporary* slot = nullptr;
        if (in_declaration && intern_temporary && op != Op::Local) {
            Id key = (a * 2654435761u) ^ (b * 2246822519u) ^ (c * 3266489917u) ^ (static_cast<Id>(op) * 668265263u);
            slot = &cache_slot(temporary_cache, wide_temporary, key);
            if (temporary_cache_ways > 1 && wide_cache_active) {
                size_t ways = temporary_cache_ways;
                size_t first = (key >> (32 - wide_cache_bits)) & ~(ways - 1);
                if (keep_recent_temporary) slot = &wide_temporary[first + ways - 1];
                for (size_t i = first; i < first + ways; ++i) {
                    auto& candidate = wide_temporary[i];
                    if (candidate.epoch != epoch) {
                        slot = &candidate;
                        break;
                    }
                    auto e = terms[candidate.term];
                    if (e.op == op && e.a == a && e.b == b && e.c == c) {
                        slot = &candidate;
                        break;
                    }
                }
                if (keep_recent_temporary) {
                    auto* front = &wide_temporary[first];
                    std::rotate(front, slot, slot + 1);
                    slot = front;
                }
            }
            if (slot->epoch == epoch) {
                auto e = terms[slot->term];
                if (e.op == op && e.a == a && e.b == b && e.c == c) {
                    cache_event(Cache::Temporary, true, true);
                    ++reused_temporary;
                    return slot->term;
                }
            }
            cache_event(Cache::Temporary, false, slot->epoch == epoch);
        }
        Id loose = 0;
        bool poly = false;
        switch (op) {
        case Op::Bound:
            if (a >= 0x07ffffffu) throw Decline("bound variable exceeds the representation");
            loose = a + 1;
            break;
        case Op::Sort: poly = levels[a].polymorphic; break;
        case Op::Const:
            for (Id i = 0; i < c && !poly; ++i) poly = levels[arguments[b + i]].polymorphic;
            break;
        case Op::App:
            loose = std::max<Id>(terms[a].loose, terms[b].loose);
            poly = terms[a].polymorphic || terms[b].polymorphic;
            break;
        case Op::Lam: case Op::Pi:
            loose = std::max<Id>(terms[a].loose, under_binder(terms[b].loose));
            poly = terms[a].polymorphic || terms[b].polymorphic;
            break;
        case Op::Let:
            loose = std::max<Id>({terms[a].loose, terms[b].loose, under_binder(terms[c].loose)});
            poly = terms[a].polymorphic || terms[b].polymorphic || terms[c].polymorphic;
            break;
        case Op::Proj:
            loose = terms[c].loose;
            poly = terms[c].polymorphic;
            break;
        default: break;
        }
        if (terms.size() >= missing) throw Decline("expression table limit");
        auto id = static_cast<Id>(terms.size());
        terms.emplace_back(op, loose, poly, a, b, c);
#ifdef SCOPECHECK_NODE_PROFILE
        if (in_declaration) terms.origin.push_back(profile_scope.saved == ProfiledTerms::Substitute);
#endif
        if (slot) *slot = {epoch, id};
        if (in_declaration) {
            if (measure_steps) ++measured_temporary_nodes;
            Id frontier = 0;
            switch (op) {
            case Op::Local: frontier = a + 1; break;
            case Op::App: case Op::Lam: case Op::Pi: frontier = std::max(frontier_of(a), frontier_of(b)); break;
            case Op::Let: frontier = std::max({frontier_of(a), frontier_of(b), frontier_of(c)}); break;
            case Op::Proj: frontier = frontier_of(c); break;
            default: break;
            }
            local_frontiers.push_back(frontier);
        }
        return id;
    }

private:
    static constexpr unsigned max_depth = 512;
    class Environment {
    public:
        const Decl* find(Id name) const {
            if (name >= index.size() || index[name] == missing) return nullptr;
            return &declarations[index[name]];
        }
        Id order(Id name) const { return name < index.size() ? index[name] : missing; }
        size_t size() const { return declarations.size(); }
        void rollback(size_t size) {
            while (declarations.size() > size) {
                index[declarations.back().name] = missing;
                declarations.pop_back();
            }
        }
        const Decl& at(Id name) const {
            const auto* declaration = find(name);
            Json::require(declaration != nullptr, "unknown declaration");
            return *declaration;
        }
        void emplace(Id name, Decl declaration) {
            if (name >= index.size()) index.resize(static_cast<size_t>(name) + 1, missing);
            index[name] = static_cast<Id>(declarations.size());
            declarations.push_back(std::move(declaration));
        }
    private:
        std::vector<Id> index;
        std::deque<Decl> declarations;
    };
    Environment env;
    std::vector<Id> locals;
    struct EtaAttempt {
        Id left, right;
        uint64_t context;
    };
    std::vector<EtaAttempt> active_eta;
    uint64_t last_eta_context = 0;
    void push_eta(Id a, Id b) {
        Id left = std::min(a, b), right = std::max(a, b);
        uint64_t context;
        if (stable_eta_contexts) {
            uint64_t parent = active_eta.empty() ? 0 : active_eta.back().context;
            Id hash = (left * 2654435761u) ^ (right * 2246822519u) ^
                      (static_cast<Id>(parent) * 3266489917u);
            auto& entry = eta_contexts[hash >> 20];
            if (entry.epoch != epoch || entry.parent != parent || entry.first != left || entry.second != right)
                entry = {parent, ++last_eta_context, epoch, left, right};
            context = entry.context;
        } else {
            context = ++last_eta_context;
        }
        active_eta.push_back({left, right, context});
    }
    static constexpr size_t no_eta_blocker = std::numeric_limits<size_t>::max();
    size_t* current_eta_blocker = nullptr;
    void note_eta_blocker(size_t depth) {
        ++eta_cycle_cutoffs;
        if (current_eta_blocker) *current_eta_blocker = std::min(*current_eta_blocker, depth);
    }
    bool eta_blocks(Id a, Id b) {
        Id left = std::min(a, b), right = std::max(a, b);
        for (size_t depth = 0; depth < active_eta.size(); ++depth) {
            const auto& attempt = active_eta[depth];
            if (attempt.left == left && attempt.right == right) {
                note_eta_blocker(depth);
                return true;
            }
        }
        return false;
    }
    std::vector<Id> local_frontiers;
    std::vector<Id> current_params;
    size_t source_terms = 0;
    bool in_declaration = false;
    bool collect_closed_input_types = false;
    std::vector<std::pair<Id, Id>> pending_closed_input_types;
    uint64_t pending_temporary_closed_input_types = 0;
    struct ClosedInputSample { Id term, type; std::clock_t cpu; };
    std::vector<ClosedInputSample> pending_closed_input_profile;
    std::vector<size_t> last_closed_input_declaration;
    std::vector<Id> closed_input_types;
    struct DeferredWhnf {
        Id term;
        bool delta, hold;
        uint64_t key() const { return (uint64_t{term} << 2) | (2u * hold + delta); }
    };
    bool in_deferred_body = false;
    bool in_deferred_task = false;
    std::unordered_map<uint64_t, Id> deferred_whnf_results;
    struct DeferredBinderHash {
        size_t operator()(const std::array<Id, 4>& key) const {
            return (key[0] * 2654435761u) ^ (key[1] * 2246822519u) ^
                   (key[2] * 3266489917u) ^ (key[3] * 668265263u);
        }
    };
    std::unordered_map<std::array<Id, 4>, Id, DeferredBinderHash> deferred_binders;
    unsigned fuel = 0;
    unsigned spine_fuel_floor = 0;
    bool spine_expired = false, measured_reentry = false;
    bool cancel_whnf = false;
    struct SpineSearchLimit {};
    struct Inferred { Id epoch, term, type; };
    unsigned inference_shift = 20, universe_shift = 20;
    std::vector<Inferred> inference_cache{4096};
    std::array<Inferred, 4096> checked_inference_cache{};
    struct Opened { Id epoch, term, replacement, cutoff, result; };
    std::array<Opened, 4096> open_cache{};
    std::vector<Opened> close_cache;
    struct Specialized { const Id* params; Id epoch, term, start, result; };
    std::vector<Specialized> universe_cache{4096};
    struct Normal { Id epoch, term, result, mode; };
    std::array<Normal, 4096> normal_cache{};
    struct NormalPath {
        std::array<Id, 8> terms;
        unsigned size = 0;
        Id mode;
    };
    struct Equality { Id epoch, left, right, mode; bool result, reversed; };
    std::array<Equality, 4096> equality_cache{};
    struct ContextFailure { uint64_t context; Id first, second, mode; size_t blocker; };
    std::array<ContextFailure, 4096> eta_failures{};
    struct EtaContext { uint64_t parent, context; Id epoch, first, second; };
    // A hit requires the entire ordered eta ancestry through the parent ID.
    // Eviction gives the same ancestry a fresh ID, and only loses cache hits.
    std::array<EtaContext, 4096> eta_contexts{};
    struct Temporary { Id epoch, term; };
    std::array<Temporary, 8192> temporary_cache{};
    struct GeneratedLevel { Id epoch, level; };
    struct ComparedLevel { Id epoch, left, right; bool equal; };
    struct ArgList { Id epoch, start, count; };
    std::array<GeneratedLevel, 4096> generated_levels{};
    std::array<ArgList, 4096> argument_lists{};
    std::array<GeneratedLevel, 4096> checked_levels{};
    std::array<ComparedLevel, 4096> compared_levels{};
    struct ComparisonBinder { Id epoch, left, right, type, variable; };
    std::array<ComparisonBinder, 4096> comparison_binders{};
    std::vector<Opened> wide_open;
    std::vector<Normal> wide_normal;
    std::vector<Equality> wide_equality;
    std::vector<Temporary> wide_temporary;
    std::vector<Inferred> wide_checked_inference;
    bool wide_cache_active = false;
    template<class Entry, size_t Size>
    Entry& cache_slot(std::array<Entry, Size>& narrow, std::vector<Entry>& wide, Id hash, Id mode = 0) {
        if (wide_cache_active) return wide[(hash >> (32 - wide_cache_bits)) ^ mode];
        return narrow[(hash >> (32 - std::countr_zero(Size))) ^ mode];
    }
    struct BatchOpen { Id stamp, term, binder, result; };
    std::array<BatchOpen, 4096> batch_open_cache{};
    std::vector<BatchOpen> wide_batch_open_cache;
    Id batch_open_stamp = 0;
    unsigned batch_open_until_cache = 0;
    // Entries own their argument IDs. Declaration rollback invalidates them
    // before an ID can be reused for a different local or universe instance.
    struct BatchCall {
        Id epoch, term, result;
        unsigned work;
        uint16_t count, depth;
        std::array<Id, batch_call_capacity> values;
    };
    std::vector<BatchCall> batch_calls;
#ifdef SCOPECHECK_TEST_BATCH_CALLS
    friend struct BatchCallTests;
#endif
    struct BatchVisitCounter {
        Kernel& kernel;
        bool active;
        uint64_t before;
        explicit BatchVisitCounter(Kernel& owner)
            : kernel(owner), active(owner.measure_batch_calls),
              before(active ? owner.measured_steps[static_cast<size_t>(Work::BatchSubstitute)] : 0) {}
        ~BatchVisitCounter() {
            if (!active) return;
            ++kernel.measured_batch_calls;
            auto visits = kernel.measured_steps[static_cast<size_t>(Work::BatchSubstitute)] - before;
            kernel.largest_batch_work = std::max(kernel.largest_batch_work, visits);
        }
    };
    Id epoch = 0;
    struct Reduction {
        size_t prefix, parameters, constructor_parameters;
        Id indices, eta_family;
        bool k, check_eta_major;
        std::vector<Rule> rules;
    };
    std::unordered_map<Id, Reduction> recursors;
    struct Structure {
        Id ctor, parameters, fields;
        bool eta;
        std::vector<FieldSort> field_sorts;
        Id legacy_indices = missing;
        bool legacy_always_data = false;
    };
    std::unordered_map<Id, Structure> structures;
    struct Container {
        Id parameters;
        std::vector<Constructor> constructors;
        bool always_data;
    };
    std::unordered_map<Id, Container> containers;
    bool nat_certified = false;
    bool incompatible_nat_literal = false, incompatible_string_literal = false;
    bool add_certified = false, mul_certified = false, pow_certified = false, beq_certified = false;
    bool mul_step_adds_term_last = false;
    bool sub_certified = false, shift_left_certified = false, shift_right_certified = false;
    bool div_certified = false, mod_certified = false;
    bool ble_certified = false;
    bool bool_certified = false;
    std::vector<std::string> literal_values;
    bool bytes_certified = false, string_certified = false;
    std::vector<std::string> big_naturals;
#ifdef SCOPECHECK_GMP
    std::vector<mpz_class> binary_naturals;
    size_t binary_natural_words = 0;
    struct BinaryNatural { Id epoch, term; };
    std::array<BinaryNatural, 256> binary_natural_cache{};
#endif
    bool eq_certified = false;
    size_t quot_count = 0;

    Id apply(Id fn, Id arg) { return make(Op::App, fn, arg); }
    Id abstract(Op op, const std::vector<Id>& vars, Id body) {
        for (auto it = vars.rbegin(); it != vars.rend(); ++it)
            body = make(op, locals[terms[*it].a], close(body, *it, 0, 0));
        return body;
    }
    Id apply_all(Id fn, const std::vector<Id>& args) {
        for (Id arg : args) fn = apply(fn, arg);
        return fn;
    }
    bool mentions(Id expression, Id constant_name, unsigned depth);
    bool same_shape(Id a, Id b, unsigned depth);
    Id reduce_iota(Id fn, Id arg, unsigned depth, bool delta);
    Id eta_reduce_partial_recursor(Id term, unsigned depth);
    Id project(Expr projection, unsigned depth, bool delta);
    Id project_definition_field(Id major, const Structure& structure, Id field, unsigned depth);
    Id project_type(Expr projection, unsigned depth, bool checked = false);
    Id structure_telescope(Id type, Id structure, const Structure& info, unsigned depth);
    Id parameter_domain(Id domain);
    Id open_many(Id id, std::span<const Id> values, unsigned depth);
    Id open_batch_term(Id id, std::span<const Id> values, Id cutoff, unsigned depth);
    Id open_batch_uncached(Id id, std::span<const Id> values, Id cutoff, unsigned depth);
    Id reduce_beta_group(Id expression, unsigned depth, bool delta);
    Id reduce_beta_iota_branch(Id body, const Decl* definition, Id universe_start, std::span<const Id> values,
                               unsigned depth, bool delta);
    Id reduce_beta_closure(Id body, std::span<const Id> applied, std::span<const Id> trailing, unsigned depth);
    void begin_batch_open();
    Id specialize_and_open(Id id, const std::vector<Id>& params, Id universe_start, std::span<const Id> values,
                           Id cutoff, unsigned depth);
    Id specialize_and_open_uncached(Id id, const std::vector<Id>& params, Id universe_start,
                                    std::span<const Id> values, Id cutoff, unsigned depth);
    template<class Reduce>
    Id cached_batch_open(Id id, Id cutoff, bool fused, Reduce reduce) {
        if (batch_open_until_cache) {
            --batch_open_until_cache;
            return reduce();
        }
        Id binder = (cutoff << 1) | static_cast<Id>(fused);
        Id key = (id * 2654435761u) ^ (binder * 2246822519u);
        auto* table = batch_open_cache_bits == 12 ? batch_open_cache.data() : wide_batch_open_cache.data();
        auto& slot = table[key >> (32 - batch_open_cache_bits)];
        if (slot.stamp == batch_open_stamp && slot.term == id && slot.binder == binder) {
            cache_event(Cache::BatchOpen, true, true);
            ++reused_batch_open;
            return slot.result;
        }
        if (measure_batch_calls && slot.stamp == batch_open_stamp) ++measured_batch_collisions;
        cache_event(Cache::BatchOpen, false, slot.stamp == batch_open_stamp);
        Id result = reduce();
        slot = {batch_open_stamp, id, binder, result};
        return result;
    }
    bool eta_structure(Id a, Id b, Id type, unsigned depth);
    void check_inductive_once(std::vector<Inductive> groups, std::vector<AuxiliaryRecursor> auxiliaries);
    Id reduce_quotient(Id fn, Id arg, unsigned depth, bool delta);
    void certify_nat_operation(Id name);
    void certify_nat_division(Id name);
    std::array<Id, 2> checked_boolean_branches(Id term, Id guard);
    Id reduce_nat(Id fn, Id arg, unsigned depth);
    enum class NatOp { Add, Multiply, Subtract, Power, Shift, ShiftRight, Divide, Remainder };
    Id reduce_big_arithmetic(Id left, Id right, NatOp operation, unsigned depth);
#ifdef SCOPECHECK_GMP
    mpz_class binary_natural(Expr value) const;
    std::optional<mpz_class> read_binary_natural(Id term, unsigned depth);
    Id store_binary_natural(mpz_class value);
    Id reduce_binary_arithmetic(Id left, Id right, NatOp operation, unsigned depth);
    bool compare_successor_offsets(Id left, Id right, unsigned depth, bool proofs);
    bool compare_open_nat_step(Id left, Id right, unsigned depth);
#endif
    Id literal_type(Op op, unsigned depth);
    Id literal_data_field(Id structure, Id term, unsigned depth);

    static bool is_natural(Op op) { return op == Op::Nat || op == Op::BigNat || op == Op::BinaryNat; }
    bool natural_equal(Expr a, Expr b) const {
#ifdef SCOPECHECK_GMP
        if (a.op == Op::BinaryNat || b.op == Op::BinaryNat) {
            if (a.op == b.op && a.a == b.a) return true;
            return binary_natural(a) == binary_natural(b);
        }
#endif
        if (a.op != b.op) return false;
        return a.a == b.a || (a.op == Op::BigNat && big_naturals[a.a] == big_naturals[b.a]);
    }
    Id nat_constructor(Id id) {
        auto e = terms[id];
        if (!is_natural(e.op) || !nat_certified) return id;
        if (e.op == Op::Nat) {
            if (e.a == 0) return make(Op::Const, nat_zero);
            return apply(make(Op::Const, nat_succ), make(Op::Nat, e.a - 1));
        }
#ifdef SCOPECHECK_GMP
        if (e.op == Op::BinaryNat) {
            mpz_class predecessor = binary_naturals[e.a] - 1;
            Id reduced = store_binary_natural(std::move(predecessor));
            if (reduced == missing) return id;
            return apply(make(Op::Const, nat_succ), reduced);
        }
#endif
        auto digits = big_naturals[e.a];
        auto i = digits.find_last_not_of('0');
        --digits[i];
        std::fill(digits.begin() + i + 1, digits.end(), '9');
        std::string_view predecessor(digits);
        if (digits.front() == '0') predecessor.remove_prefix(1);
        return apply(make(Op::Const, nat_succ), natural(predecessor));
    }

    static Id under_binder(Id loose) { return loose ? loose - 1 : 0; }
    Id frontier_of(Id id) const { return id < source_terms ? 0 : local_frontiers[id - source_terms]; }
    bool skips(Expr e, Id cutoff) {
        if (!prune_substitution || e.loose > cutoff) return false;
        ++pruned;
        return true;
    }
#ifdef SCOPECHECK_ARENA
    static constexpr Profile* profiling = nullptr;
    static void set_profile(Profile* profile) {
        if (profile) throw FixedOptionConflict{};
    }
#else
    Profile* profiling = nullptr;
    void set_profile(Profile* profile) { profiling = profile; }
#endif
    std::array<bool, 4> certified_annotations{};
    void certify_annotation(const Decl& decl) {
        if (decl.kind != DeclKind::Def) return;
        auto e = terms[decl.value];
        if (e.op != Op::Lam) return;
        auto body = terms[e.b];
        if (decl.name == out_param || decl.name == semi_out_param) {
            certified_annotations[decl.name == out_param ? 0 : 1] = body.op == Op::Bound && body.a == 0;
        } else if (body.op == Op::Lam) {
            auto value = terms[body.b];
            certified_annotations[decl.name == opt_param ? 2 : 3] = value.op == Op::Bound && value.a == 1;
        }
    }
    Id annotation_argument(Expr term) const {
        auto function = terms[term.a];
        if (function.op == Op::Const &&
            ((function.a == out_param && certified_annotations[0]) ||
             (function.a == semi_out_param && certified_annotations[1]))) return term.b;
        if (function.op == Op::App) {
            auto head = terms[function.a];
            if (head.op == Op::Const &&
                ((head.a == opt_param && certified_annotations[2]) ||
                 (head.a == auto_param && certified_annotations[3]))) return function.b;
        }
        return missing;
    }
    void cache_event(Cache cache, bool hit, bool occupied) {
        if (measure_search && (cache == Cache::Infer || cache == Cache::Specialization)) {
            auto& counts = cache == Cache::Infer ? infer_events : specialize_events;
            if (hit) ++counts.hit;
            else if (occupied) ++counts.collision;
            else ++counts.cold;
        }
        if (!profiling) return;
        auto& data = profiling->cache[static_cast<size_t>(cache)];
        if (hit) ++data.hit;
        else if (occupied) ++data.collision;
        else ++data.cold;
    }
    void delta_event(Expr constant) {
        if (!profiling) return;
        ++profiling->delta_count;
        ++profiling->delta[constant.a];
        auto key = (uint64_t(constant.a) << 32) | (constant.c ? constant.b : 0);
        ++profiling->delta_slots[key];
    }
    bool comparison_failed(std::string_view rule, Id a, Id b, unsigned depth) {
        if (profiling) {
            uint64_t count = ++profiling->comparisons_failed;
            // Keep small traces in full. Long traces retain samples, shallow
            // failures, and the events immediately preceding fuel exhaustion.
            if (count > 128 && depth >= 16 && fuel > 2048 && count % 1024 != 0) return false;
            unsigned left_budget = 25, right_budget = 25;
            auto& entry = profiling->recent_failures[profiling->failures++ % profiling->recent_failures.size()];
            entry = {rule, depth, describe(a, left_budget), describe(b, right_budget)};
        }
        return false;
    }
    void step(unsigned depth, Work work = Work::Other) {
        if (profiling && depth > profiling->deepest) {
            profiling->deepest = depth;
            profiling->deepest_work = work;
        }
        if (depth >= max_depth) throw Decline("kernel recursion depth limit");
        // Only a bounded search installs a nonzero floor.
        if (fuel <= spine_fuel_floor) {
            if (!fuel) throw Decline("kernel work limit");
            if (!soft_spine_limit) throw SpineSearchLimit{};
            if (!spine_expired) {
                spine_expired = true;
                cancel_whnf = stop_expired_whnf;
                ++spine_search_cutoffs;
                ++soft_expirations;
            }
            if (fuel <= 1 || spine_fuel_floor - fuel >= spine_grace) throw SpineSearchLimit{};
        }
        if (profiling) ++profiling->work[static_cast<size_t>(work)];
        if (measure_steps) ++measured_steps[static_cast<size_t>(work)];
        --fuel;
    }
    Id level(LevelKind kind, Id a, Id b = 0) {
        if (kind == LevelKind::IMax && b == 0) return 0;
        if (kind == LevelKind::IMax && levels[b].kind == LevelKind::Succ) kind = LevelKind::Max;
        if (kind == LevelKind::Max || kind == LevelKind::IMax) {
            if (a == 0 || a == b) return b;
            if (kind == LevelKind::Max && b == 0) return a;
        }
        if (!share_universe_instantiations || !in_declaration) return load_level(kind, a, b);
        Id key = (a * 2654435761u) ^ (b * 2246822519u) ^ (static_cast<Id>(kind) * 3266489917u);
        auto& slot = generated_levels[key >> 20];
        if (slot.epoch == epoch) {
            auto stored = levels[slot.level];
            if (stored.kind == kind && stored.a == a && stored.b == b) return slot.level;
        }
        Id result = load_level(kind, a, b);
        slot = {epoch, result};
        return result;
    }
    void validate_level(Id id, unsigned depth) {
        if (id == 0) return;
        if (!cache_level_checks) return validate_uncached_level(id, depth);
        if (!levels[id].polymorphic) return;
        auto& slot = checked_levels[(id * 2654435761u) >> 20];
        if (slot.epoch == epoch && slot.level == id) return;
        validate_uncached_level(id, depth);
        slot = {epoch, id};
    }
    void validate_uncached_level(Id id, unsigned depth) {
        step(depth, Work::Universe);
        auto l = levels[id];
        if (l.kind == LevelKind::Param) {
            Json::require(std::binary_search(current_params.begin(), current_params.end(), l.a),
                          "undeclared universe parameter");
            return;
        }
        validate_level(l.a, depth + 1);
        if (l.kind == LevelKind::Max || l.kind == LevelKind::IMax) validate_level(l.b, depth + 1);
    }
    Id local(Id type) {
        auto id = static_cast<Id>(locals.size());
        locals.push_back(type);
        return make(Op::Local, id);
    }
    Id comparison_local(Id a, Id b, Id type) {
        if (in_deferred_body) return deferred_local(a, b, type, 1);
        if (!share_comparison_binders) return local(type);
        Id key = (a * 2654435761u) ^ (b * 2246822519u) ^ (type * 3266489917u);
        auto& slot = comparison_binders[key >> 20];
        // The compared terms and domain are immutable and carry their own
        // free local IDs. This variable was created after all three terms.
        if (slot.epoch == epoch && slot.left == a && slot.right == b && slot.type == type) return slot.variable;
        Id variable = local(type);
        slot = {epoch, a, b, type, variable};
        return variable;
    }
    Id checking_local(Id term, Id expected, Id type) {
        if (!in_deferred_body) return local(type);
        return deferred_local(term, expected, type, 0);
    }
    Id deferred_local(Id term, Id context, Id type, Id role) {
        // A replay starts from the same checked scope. Reuse the token for
        // an identical opened binder so validated parts retain their IDs.
        auto [it, inserted] = deferred_binders.try_emplace({term, context, type, role}, missing);
        if (inserted) it->second = local(type);
        return it->second;
    }
    Id rebuild(Id id, Id a, Id b = 0, Id c = 0) {
        auto e = terms[id];
        return a == e.a && b == e.b && (e.op == Op::App || c == e.c) ? id : make(e.op, a, b, c);
    }

    // Used only when inserting a term that may mention syntactic binders.
    Id lift(Id id, Id cutoff, Id amount, unsigned depth) {
        SCOPE_TERM_ROLE(Substitute);
        auto e = terms[id];
        if (amount == 0 || skips(e, cutoff)) return id;
        if (iterative_substitution && depth >= max_depth / 2)
            return rewrite_deep<Work::Lift>(id, amount, cutoff, depth);
        step(depth, Work::Lift);
        switch (e.op) {
        case Op::Bound:
            if (e.a < cutoff) return id;
            if (e.a >= missing - amount) throw Decline("shifted bound index exceeds the representation");
            return make(Op::Bound, e.a + amount);
        case Op::App: return rebuild(id, lift(e.a, cutoff, amount, depth + 1), lift(e.b, cutoff, amount, depth + 1));
        case Op::Lam: case Op::Pi:
            return rebuild(id, lift(e.a, cutoff, amount, depth + 1), lift(e.b, cutoff + 1, amount, depth + 1));
        case Op::Let:
            return rebuild(id, lift(e.a, cutoff, amount, depth + 1), lift(e.b, cutoff, amount, depth + 1),
                           lift(e.c, cutoff + 1, amount, depth + 1));
        case Op::Proj: return rebuild(id, e.a, e.b, lift(e.c, cutoff, amount, depth + 1));
        default: return id;
        }
    }

    // Opening eliminates one binder. Closing inserts one and captures only the
    // fresh local made at that binder's entry.
    Id open_at(OpenSite site, Id id, Id replacement, unsigned depth, Id application = missing) {
        if (!measure_open_sites) return open(id, replacement, 0, depth);
        constexpr auto work = static_cast<size_t>(Work::Open);
        uint64_t before = measured_steps[work];
        Id result = open(id, replacement, 0, depth);
        auto visits = measured_steps[work] - before;
        measured_open_sites[static_cast<size_t>(site)] += visits;
        if (measure_open_lengths && (site == OpenSite::Binder || site == OpenSite::CheckedApply)) {
            // Count the remaining syntactic telescope at this call, including
            // the binder just removed. The last bucket covers lengths >= 16.
            unsigned length = 1;
            bool app = site == OpenSite::CheckedApply;
            Id cursor = application != missing ? terms[application].a : id;
            while (length < 16 && (!app || application != missing)) {
                auto e = terms[cursor];
                if (app && e.op == Op::App) cursor = e.a;
                else if (!app && (e.op == Op::Lam || e.op == Op::Pi)) cursor = e.b;
                else if (!app && e.op == Op::Let) cursor = e.c;
                else break;
                ++length;
            }
            auto& bin = open_lengths[app][length];
            ++bin.calls;
            bin.visits += visits;
        }
        return result;
    }

    Id open(Id id, Id replacement, Id cutoff, unsigned depth) {
        SCOPE_TERM_ROLE(Substitute);
        auto e = terms[id];
        if (skips(e, cutoff)) return id;
        if (!memoize_open || e.loose <= cutoff ||
            (e.op != Op::App && e.op != Op::Lam && e.op != Op::Pi && e.op != Op::Let && e.op != Op::Proj))
            return open_uncached(id, replacement, cutoff, depth);
        auto key = (id * 2654435761u) ^ (replacement * 2246822519u) ^ (cutoff * 3266489917u);
        auto* slot = &cache_slot(open_cache, wide_open, key);
        auto matches = [&](const Opened& entry) {
            return entry.epoch == epoch && entry.term == id && entry.replacement == replacement && entry.cutoff == cutoff;
        };
        if (substitution_cache_ways > 1 && wide_cache_active) {
            size_t ways = substitution_cache_ways;
            size_t first = (key >> (32 - wide_cache_bits)) & ~(ways - 1);
            for (size_t i = first; i < first + ways; ++i) {
                auto& candidate = wide_open[i];
                if (candidate.epoch != epoch || matches(candidate)) {
                    slot = &candidate;
                    break;
                }
            }
        }
        if (matches(*slot)) {
            cache_event(Cache::Open, true, true);
            ++reused_open;
            return slot->result;
        }
        cache_event(Cache::Open, false, slot->epoch == epoch);
        Id result = open_uncached(id, replacement, cutoff, depth);
        *slot = {epoch, id, replacement, cutoff, result};
        return result;
    }
    Id open_uncached(Id id, Id replacement, Id cutoff, unsigned depth) {
        if ((iterative_open || iterative_substitution) && depth >= max_depth / 2)
            return rewrite_deep<Work::Open>(id, replacement, cutoff, depth);
        auto e = terms[id];
        step(depth, Work::Open);
        switch (e.op) {
        case Op::Bound:
            if (e.a < cutoff) return id;
            return e.a == cutoff ? lift(replacement, 0, cutoff, depth + 1) : make(e.op, e.a - 1);
        case Op::App: return rebuild(id, open(e.a, replacement, cutoff, depth + 1), open(e.b, replacement, cutoff, depth + 1));
        case Op::Lam: case Op::Pi:
            return rebuild(id, open(e.a, replacement, cutoff, depth + 1), open(e.b, replacement, cutoff + 1, depth + 1));
        case Op::Let:
            return rebuild(id, open(e.a, replacement, cutoff, depth + 1), open(e.b, replacement, cutoff, depth + 1),
                           open(e.c, replacement, cutoff + 1, depth + 1));
        case Op::Proj: return rebuild(id, e.a, e.b, open(e.c, replacement, cutoff, depth + 1));
        default: return id;
        }
    }
    // Keep the syntactic binder depth in the worklist. Only recursive kernel
    // calls consume call depth; each explicit visit still consumes fuel.
    template<Work operation>
    Id rewrite_deep(Id id, Id operand, Id cutoff, unsigned depth, std::span<const Id> values = {}) {
        struct Visit {
            Id term, cutoff;
            bool rebuild = false;
        };
        std::vector<Visit> pending{{id, cutoff}};
        std::unordered_map<uint64_t, Id> results;
        auto key = [](Id term, Id inner_cutoff) {
            return (static_cast<uint64_t>(term) << 32) | inner_cutoff;
        };
        auto can_skip = [&](Id term, Id inner_cutoff) {
            if constexpr (operation == Work::Close)
                if (frontier_of(term) > terms[operand].a) return false;
            return skips(terms[term], inner_cutoff);
        };
        auto resolved = [&](Id term, Id inner_cutoff) {
            if (can_skip(term, inner_cutoff)) return term;
            auto found = results.find(key(term, inner_cutoff));
            return found == results.end() ? missing : found->second;
        };
        while (!pending.empty()) {
            auto visit = pending.back();
            pending.pop_back();
            if (resolved(visit.term, visit.cutoff) != missing) continue;
            auto e = terms[visit.term];
            Id c = visit.cutoff;
            uint64_t slot = key(visit.term, c);
            if (!visit.rebuild) {
                step(depth, operation);
                if constexpr (operation == Work::Close) {
                    if (visit.term == operand) {
                        results.emplace(slot, make(Op::Bound, c));
                        continue;
                    }
                }
                if (e.op == Op::Bound) {
                    Id value = visit.term;
                    if (e.a >= c) {
                        if constexpr (operation == Work::Open) {
                            value = e.a == c ? lift(operand, 0, c, depth + 1) : make(Op::Bound, e.a - 1);
                        } else if constexpr (operation == Work::BatchSubstitute) {
                            Id offset = e.a - c;
                            value = offset < values.size() ?
                                lift(values[values.size() - 1 - offset], 0, c, depth + 1) :
                                make(Op::Bound, e.a - static_cast<Id>(values.size()));
                        } else if constexpr (operation == Work::Close) {
                            value = make(Op::Bound, e.a + 1);
                        } else if constexpr (operation == Work::Lift) {
                            if (e.a >= missing - operand) throw Decline("shifted bound index exceeds the representation");
                            value = make(Op::Bound, e.a + operand);
                        }
                    }
                    results.emplace(slot, value);
                    continue;
                }
                pending.push_back({visit.term, c, true});
                switch (e.op) {
                case Op::App: case Op::Lam: case Op::Pi:
                    pending.push_back({e.b, c + (e.op != Op::App)});
                    pending.push_back({e.a, c});
                    break;
                case Op::Let:
                    pending.push_back({e.c, c + 1});
                    pending.push_back({e.b, c});
                    pending.push_back({e.a, c});
                    break;
                case Op::Proj:
                    pending.push_back({e.c, c});
                    break;
                default: break;
                }
                continue;
            }
            Id result = visit.term;
            switch (e.op) {
            case Op::App: case Op::Lam: case Op::Pi:
                result = rebuild(visit.term, resolved(e.a, c), resolved(e.b, c + (e.op != Op::App)));
                break;
            case Op::Let:
                result = rebuild(visit.term, resolved(e.a, c), resolved(e.b, c), resolved(e.c, c + 1));
                break;
            case Op::Proj:
                result = rebuild(visit.term, e.a, e.b, resolved(e.c, c));
                break;
            default: break;
            }
            results.emplace(slot, result);
        }
        return resolved(id, cutoff);
    }
    Id close(Id id, Id variable, Id cutoff, unsigned depth) {
        SCOPE_TERM_ROLE(Other);
        if (id == variable) return make(Op::Bound, cutoff);
        auto e = terms[id];
        if (frontier_of(id) <= terms[variable].a && skips(e, cutoff)) return id;
        if (!memoize_close || !in_declaration ||
            (e.op != Op::App && e.op != Op::Lam && e.op != Op::Pi && e.op != Op::Let && e.op != Op::Proj))
            return close_uncached(id, variable, cutoff, depth);
        if (close_cache.empty()) close_cache.resize(1u << 16);
        Id key = (id * 2654435761u) ^ (variable * 2246822519u) ^ (cutoff * 3266489917u);
        auto& slot = close_cache[key >> 16];
        if (slot.epoch == epoch && slot.term == id && slot.replacement == variable && slot.cutoff == cutoff) {
            ++reused_close;
            cache_event(Cache::Close, true, true);
            return slot.result;
        }
        cache_event(Cache::Close, false, slot.epoch == epoch);
        Id result = close_uncached(id, variable, cutoff, depth);
        slot = {epoch, id, variable, cutoff, result};
        return result;
    }
    Id close_uncached(Id id, Id variable, Id cutoff, unsigned depth) {
        auto e = terms[id];
        if (iterative_substitution && depth >= max_depth / 2)
            return rewrite_deep<Work::Close>(id, variable, cutoff, depth);
        step(depth, Work::Close);
        switch (e.op) {
        case Op::Bound: return e.a < cutoff ? id : make(Op::Bound, e.a + 1);
        case Op::App: {
            Id a = close(e.a, variable, cutoff, depth + 1);
            Id b = close(e.b, variable, cutoff, depth + 1);
            return a == e.a && b == e.b ? id : make(e.op, a, b);
        }
        case Op::Lam: case Op::Pi: {
            Id a = close(e.a, variable, cutoff, depth + 1);
            Id b = close(e.b, variable, cutoff + 1, depth + 1);
            return a == e.a && b == e.b ? id : make(e.op, a, b);
        }
        case Op::Let: {
            Id a = close(e.a, variable, cutoff, depth + 1);
            Id b = close(e.b, variable, cutoff, depth + 1);
            Id c = close(e.c, variable, cutoff + 1, depth + 1);
            return a == e.a && b == e.b && c == e.c ? id : make(e.op, a, b, c);
        }
        case Op::Proj: return rebuild(id, e.a, e.b, close(e.c, variable, cutoff, depth + 1));
        default: return id;
        }
    }
    Id subst_level(Id id, const std::vector<Id>& params, Id start, unsigned depth) {
        if (id == 0) return 0;
        step(depth, Work::Universe);
        auto l = levels[id];
        if (l.kind == LevelKind::Param) {
            auto it = std::find(params.begin(), params.end(), l.a);
            Json::require(it != params.end(), "undeclared universe parameter in a constant");
            return arguments[start + (it - params.begin())];
        }
        Id a = subst_level(l.a, params, start, depth + 1);
        Id b = l.kind == LevelKind::Succ ? 0 : subst_level(l.b, params, start, depth + 1);
        return a == l.a && b == l.b ? id : level(l.kind, a, b);
    }
    Id instantiate(Id id, const std::vector<Id>& params, Id start, unsigned depth) {
        SCOPE_TERM_ROLE(Substitute);
        if (params.empty()) return id;
        if (!specialize_universes) return instantiate_uncached(id, params, start, depth);
        if (!terms[id].polymorphic) return id;
        auto key = (id * 2654435761u) ^ (start * 2246822519u);
        auto& slot = universe_cache[key >> universe_shift];
        if (slot.epoch == epoch && slot.term == id && slot.start == start && slot.params == params.data()) {
            cache_event(Cache::Specialization, true, true);
            ++reused_universes;
            return slot.result;
        }
        cache_event(Cache::Specialization, false, slot.epoch == epoch);
        Id result = instantiate_uncached(id, params, start, depth);
        slot = {params.data(), epoch, id, start, result};
        return result;
    }
    Id instantiate_uncached(Id id, const std::vector<Id>& params, Id start, unsigned depth) {
        step(depth, Work::Universe);
        auto e = terms[id];
        switch (e.op) {
        case Op::Sort: return rebuild(id, subst_level(e.a, params, start, depth + 1));
        case Op::Const: {
            auto offset = static_cast<Id>(arguments.size());
            for (Id i = 0; i < e.c; ++i)
                arguments.push_back(subst_level(arguments[e.b + i], params, start, depth + 1));
            if (share_universe_instantiations) {
                auto same = [&](Id candidate) {
                    return std::equal(arguments.begin() + offset, arguments.end(), arguments.begin() + candidate);
                };
                if (same(e.b)) {
                    arguments.resize(offset);
                    return id;
                }
                Id hash = e.c;
                for (Id i = offset; i < arguments.size(); ++i) hash = (hash * 16777619u) ^ arguments[i];
                auto& slot = argument_lists[(hash * 2654435761u) >> 20];
                if (slot.epoch == epoch && slot.count == e.c && same(slot.start)) {
                    arguments.resize(offset);
                    offset = slot.start;
                } else {
                    slot = {epoch, offset, e.c};
                }
            }
            return make(e.op, e.a, offset, e.c);
        }
        case Op::App: case Op::Lam: case Op::Pi:
            return rebuild(id, instantiate(e.a, params, start, depth + 1), instantiate(e.b, params, start, depth + 1));
        case Op::Let:
            return rebuild(id, instantiate(e.a, params, start, depth + 1), instantiate(e.b, params, start, depth + 1),
                           instantiate(e.c, params, start, depth + 1));
        case Op::Proj: return rebuild(id, e.a, e.b, instantiate(e.c, params, start, depth + 1));
        default: return id;
        }
    }

    bool structural_level(Id a, Id b, unsigned depth) {
        if (a == b) return true;
        step(depth, Work::UniverseCompare);
        auto x = levels[a], y = levels[b];
        if (x.kind != y.kind) return false;
        switch (x.kind) {
        case LevelKind::Zero: return true;
        case LevelKind::Param: return x.a == y.a;
        case LevelKind::Succ: return structural_level(x.a, y.a, depth + 1);
        default: return structural_level(x.a, y.a, depth + 1) && structural_level(x.b, y.b, depth + 1);
        }
    }
    bool level_variables(Id id, std::vector<Id>& vars, unsigned depth) {
        if (id == 0) return true;
        step(depth, Work::UniverseCompare);
        auto l = levels[id];
        if (l.kind == LevelKind::Param) {
            if (std::find(vars.begin(), vars.end(), l.a) == vars.end()) {
                if (vars.size() == 8) return false;
                vars.push_back(l.a);
            }
            return true;
        }
        return level_variables(l.a, vars, depth + 1) &&
               (l.kind == LevelKind::Succ || level_variables(l.b, vars, depth + 1));
    }
    bool same_level_max_shape(Id a, Id b) {
        std::map<std::vector<Id>, Id> forms;
        std::unordered_map<Id, Id> memo;
        auto normalize = [&](auto&& self, Id id, unsigned depth) -> Id {
            if (auto it = memo.find(id); it != memo.end()) return it->second;
            step(depth, Work::UniverseCompare);
            auto item = levels[id];
            std::vector<Id> key{static_cast<Id>(item.kind)};
            if (item.kind == LevelKind::Max) {
                std::vector<Id> pending{item.a, item.b};
                std::unordered_set<Id> visited;
                for (size_t i = 0; i < pending.size(); ++i) {
                    step(depth, Work::UniverseCompare);
                    Id child = pending[i];
                    if (!visited.insert(child).second) continue;
                    auto node = levels[child];
                    if (node.kind == LevelKind::Max) {
                        pending.push_back(node.a);
                        pending.push_back(node.b);
                    } else if (node.kind != LevelKind::Zero) {
                        key.push_back(self(self, child, depth + 1));
                    }
                }
                std::sort(key.begin() + 1, key.end());
                key.erase(std::unique(key.begin() + 1, key.end()), key.end());
                if (key.size() < 3) {
                    Id result = key.size() == 1 ? self(self, 0, depth + 1) : key.back();
                    memo.emplace(id, result);
                    return result;
                }
            } else if (item.kind == LevelKind::Param) {
                key.push_back(item.a);
            } else if (item.kind != LevelKind::Zero) {
                key.push_back(self(self, item.a, depth + 1));
                if (item.kind == LevelKind::IMax) key.push_back(self(self, item.b, depth + 1));
            }
            auto form = forms.try_emplace(std::move(key), static_cast<Id>(forms.size())).first->second;
            memo.emplace(id, form);
            return form;
        };
        return normalize(normalize, a, 0) == normalize(normalize, b, 0);
    }
    // Within a zero/positive case, every imax guard is fixed. A level is
    // then a maximum of a constant and positive parameters plus offsets.
    using MaxForm = std::array<int, 9>;
    MaxForm max_form(Id id, const std::vector<Id>& vars, unsigned positive, unsigned depth) {
        step(depth, Work::UniverseCompare);
        MaxForm out;
        out.fill(-1);
        auto l = levels[id];
        if (l.kind == LevelKind::Zero) { out[0] = 0; return out; }
        if (l.kind == LevelKind::Param) {
            auto i = static_cast<unsigned>(std::find(vars.begin(), vars.end(), l.a) - vars.begin());
            out[(positive & (1u << i)) ? i + 1 : 0] = 0;
            return out;
        }
        out = max_form(l.a, vars, positive, depth + 1);
        if (l.kind == LevelKind::Succ) {
            for (int& offset : out) if (offset >= 0) ++offset;
            return out;
        }
        auto rhs = max_form(l.b, vars, positive, depth + 1);
        if (l.kind == LevelKind::IMax && rhs[0] == 0 &&
            std::all_of(rhs.begin() + 1, rhs.end(), [](int x) { return x < 0; })) return rhs;
        for (size_t i = 0; i < out.size(); ++i) out[i] = std::max(out[i], rhs[i]);
        return out;
    }
    static MaxForm canonical(MaxForm form) {
        for (size_t i = 1; i < form.size(); ++i)
            if (form[i] >= 0 && form[0] <= form[i] + 1) form[0] = -1;
        return form;
    }
    bool compare_wide_levels(Id a, Id b) {
        constexpr unsigned max_guards = 8;
        constexpr unsigned definitely_positive = 1u << max_guards;
        std::vector<Id> guard_params;
        std::unordered_map<Id, unsigned> guard_cache;
        auto guard_mask = [&](auto&& self, Id id, unsigned depth) -> unsigned {
            auto node = levels[id];
            if (node.sort == FieldSort::Proof) return 0;
            if (node.sort == FieldSort::Data) return definitely_positive;
            if (auto found = guard_cache.find(id); found != guard_cache.end()) return found->second;
            step(depth, Work::UniverseCompare);
            unsigned mask;
            if (node.kind == LevelKind::Param) {
                auto position = std::find(guard_params.begin(), guard_params.end(), node.a);
                auto index = position - guard_params.begin();
                if (position == guard_params.end()) {
                    if (guard_params.size() == max_guards)
                        throw Decline("universe comparison has more than eight dependent guard parameters");
                    guard_params.push_back(node.a);
                }
                mask = 1u << index;
            } else if (node.kind == LevelKind::IMax) {
                mask = self(self, node.b, depth + 1);
            } else {
                unsigned left = self(self, node.a, depth + 1);
                mask = left | self(self, node.b, depth + 1);
            }
            guard_cache.emplace(id, mask);
            return mask;
        };
        std::vector<Id> pending{a, b};
        std::unordered_set<Id> visited;
        while (!pending.empty()) {
            Id id = pending.back();
            pending.pop_back();
            if (!visited.insert(id).second) continue;
            step(0, Work::UniverseCompare);
            auto node = levels[id];
            if (node.kind == LevelKind::IMax && !guard_mask(guard_mask, node.b, 0)) continue;
            if (node.kind == LevelKind::Succ || node.kind == LevelKind::Max || node.kind == LevelKind::IMax)
                pending.push_back(node.a);
            if (node.kind == LevelKind::Max || node.kind == LevelKind::IMax) pending.push_back(node.b);
        }
        struct CaseForm {
            uint64_t constant = 0;
            std::map<Id, uint64_t> offsets;
            bool operator==(const CaseForm&) const = default;
        };
        // The offset for each free parameter is determined by taking that
        // parameter arbitrarily large. At their minimum values only a
        // constant above every parameter term affects equality.
        auto form = [&](Id root, unsigned positive) {
            CaseForm out;
            uint64_t variable_floor = 0;
            std::vector<std::pair<Id, uint64_t>> work{{root, 0}};
            std::unordered_map<Id, uint64_t> expanded;
            while (!work.empty()) {
                auto [id, offset] = work.back();
                work.pop_back();
                step(0, Work::UniverseCompare);
                auto [previous, inserted] = expanded.try_emplace(id, offset);
                if (!inserted && previous->second >= offset) continue;
                previous->second = offset;
                auto node = levels[id];
                if (node.kind == LevelKind::Zero || (node.kind == LevelKind::IMax &&
                    !(guard_mask(guard_mask, node.b, 0) & (positive | definitely_positive)))) {
                    out.constant = std::max(out.constant, offset);
                } else if (node.kind == LevelKind::Param) {
                    auto position = std::find(guard_params.begin(), guard_params.end(), node.a);
                    bool is_guard = position != guard_params.end();
                    if (is_guard && !(positive & (1u << (position - guard_params.begin())))) {
                        out.constant = std::max(out.constant, offset);
                    } else {
                        auto& maximum = out.offsets[node.a];
                        maximum = std::max(maximum, offset);
                        variable_floor = std::max(variable_floor, offset + is_guard);
                    }
                } else {
                    work.emplace_back(node.a, offset + (node.kind == LevelKind::Succ));
                    if (node.kind != LevelKind::Succ) work.emplace_back(node.b, offset);
                }
            }
            if (out.constant <= variable_floor) out.constant = 0;
            return out;
        };
        // Only variables that control imax need zero/positive cases. The
        // remaining variables stay independent nonnegative parameters.
        for (unsigned positive = 0; positive < (1u << guard_params.size()); ++positive)
            if (form(a, positive) != form(b, positive)) return false;
        return true;
    }
    bool level_equal(Id a, Id b) {
        if (a == b) return true;
        if (!cache_level_checks) return compare_levels(a, b);
        Id left = std::min(a, b), right = std::max(a, b);
        Id hash = (left * 2654435761u) ^ (right * 2246822519u);
        auto& slot = compared_levels[hash >> 20];
        if (slot.epoch == epoch && slot.left == left && slot.right == right) return slot.equal;
        bool result = compare_levels(a, b);
        slot = {epoch, left, right, result};
        return result;
    }
    bool compare_levels(Id a, Id b) {
        if (structural_level(a, b, 0)) return true;
#ifdef SCOPECHECK_RUST_UNIVERSES
        if (rust_level_forms) {
            unsigned allowance = fuel;
            if (bounded_spine_search && spine_fuel_floor)
                allowance = fuel > spine_fuel_floor ? fuel - spine_fuel_floor : 0;
            uint32_t visits = 0;
            auto result = scopecheck_universe_form(levels.data(), levels.size(), a, b, std::min(allowance, 512u), &visits);
            if (result >= 0) {
                constexpr auto work = static_cast<size_t>(Work::UniverseCompare);
                if (measure_steps) measured_steps[work] += visits;
                if (profiling) profiling->work[work] += visits;
                fuel -= visits;
                ++rustic_level_forms;
                return result == 1;
            }
        }
#endif
        std::vector<Id> vars;
        if (!level_variables(a, vars, 0) || !level_variables(b, vars, 0)) {
            // Reassociation, commutation and idempotence of max are exact
            // under every imax guard. A mismatch here leaves equality open.
            if (same_level_max_shape(a, b)) return true;
            if (profiling && trace_eq_comparisons && profiling->wide_universe_graph.empty()) {
                Id left = make(Op::Sort, a), right = make(Op::Sort, b);
                profiling->wide_universe_graph = eq_trace_graph(left, right);
            }
            return compare_wide_levels(a, b);
        }
        if (guard_level_cases && vars.size() >= 4) return compare_wide_levels(a, b);
        for (unsigned m = 0; m < (1u << vars.size()); ++m)
            if (canonical(max_form(a, vars, m, 0)) != canonical(max_form(b, vars, m, 0))) return false;
        return true;
    }

    const Decl& constant(Expr e) const {
        const auto& decl = env.at(e.a);
        Json::require(e.c == decl.params.size(), "wrong number of universe arguments");
        return decl;
    }
    bool certified_numeric_head(Expr e) const {
        return e.op == Op::Const && ((e.a == nat_add && add_certified) || (e.a == nat_mul && mul_certified) ||
               (e.a == nat_pow && pow_certified) || (e.a == nat_beq && beq_certified) ||
               (e.a == nat_ble && ble_certified) || (e.a == nat_sub && sub_certified) ||
               (e.a == nat_shift_left && shift_left_certified) || (e.a == nat_shift_right && shift_right_certified) || (e.c == 0 &&
               ((e.a == nat_div && div_certified) || (e.a == nat_mod_core && mod_certified))));
    }
    bool held_numeric_application(Id id) const {
        auto e = terms[id];
        return e.op == Op::App && certified_numeric_head(terms[e.a]);
    }
    bool held_predicate_projection(const Decl& declaration) const {
        Id value = declaration.value;
        while (terms[value].op == Op::Lam) value = terms[value].b;
        auto head = terms[value];
        if (head.op == Op::App) head = terms[head.c];
        if (head.op != Op::Proj) return false;
        Id type = declaration.type;
        while (terms[type].op == Op::Pi) type = terms[type].b;
        return terms[type].op == Op::Sort && terms[type].a == 0;
    }
    uint8_t nat_iterator_arity(const Decl& declaration) const {
        // Recognize a polymorphic Nat -> A -> A implemented with course-of-values recursion.
        // The tag only controls whether delta unfolding is attempted.
        auto binder = terms[declaration.type];
        auto body = terms[declaration.value];
        uint8_t arity = 0;
        while (binder.op == Op::Pi && body.op == Op::Lam && arity < 24) {
            ++arity;
            auto next = terms[binder.b];
            auto parameter = terms[binder.a];
            body = terms[body.b];
            if (parameter.op == Op::Const && parameter.a == nat_name && next.op == Op::Pi) {
                auto input = terms[next.a], output = terms[next.b];
                if (input.op != Op::Bound || output.op != Op::Bound || output.a != input.a + 1 ||
                    body.op != Op::Lam) return 0;
                auto result = terms[body.b];
                if (result.op == Op::App && terms[result.c].op == Op::Const && terms[result.c].a == nat_brec_on)
                    return arity + 1;
            }
            binder = next;
        }
        return 0;
    }
    bool hold_large_nat_iteration(Id expression, unsigned depth) {
        auto head = terms[terms[expression].c];
        if (head.op != Op::Const) return false;
        const auto* declaration = env.find(head.a);
        if (!declaration || !declaration->nat_iteration_arity) return false;
        std::array<Id, 24> reverse_arguments;
        size_t count = 0;
        for (auto app = terms[expression]; app.op == Op::App; app = terms[app.a]) {
            step(depth, Work::Whnf);
            if (count == reverse_arguments.size()) return false;
            reverse_arguments[count++] = app.b;
        }
        if (count < declaration->nat_iteration_arity) return false;
        auto index = count - declaration->nat_iteration_arity + 1;
        auto amount = terms[whnf(reverse_arguments[index], depth + 1, true)];
        // Leave short iterations available to conversion in the same pass.
        constexpr unsigned minimum_iterations = 128;
        if (amount.op == Op::Nat) return amount.a >= minimum_iterations;
        if (amount.op == Op::BigNat) return true;
#ifdef SCOPECHECK_GMP
        if (amount.op == Op::BinaryNat) return binary_naturals[amount.a] >= minimum_iterations;
#endif
        return false;
    }
    // Only a cancelled speculative comparison can receive a partial reduct.
    // Its root discards the result, and no intervening WHNF is published.
    Id interrupted_whnf(Id id) {
        if (measure_search) ++stopped_whnf;
        return id;
    }
    Id whnf(Id id, unsigned depth, bool delta, bool hold = false) {
        SCOPE_TERM_ROLE(Inspect);
        if (cancel_whnf) return interrupted_whnf(id);
        auto op = terms[id].op;
        if (op != Op::App && op != Op::Let && op != Op::Proj && !(delta && op == Op::Const)) return id;
        if (in_deferred_body && can_defer_term(id)) {
            DeferredWhnf task{id, delta, hold};
            auto stored = deferred_whnf_results.find(task.key());
            if (stored != deferred_whnf_results.end()) return stored->second;
            // Unwind before evaluating this closed subterm on its own work
            // frame. Fuel and the checked environment remain in the same scope.
            if (depth >= 3 * max_depth / 4) throw task;
        }
        if (!memoize_conversion) return whnf_uncached(id, depth, delta, hold);
        Id mode = static_cast<Id>(delta) + 2u * hold;
        auto& slot = cache_slot(normal_cache, wide_normal, id * 2654435761u, mode);
        if (slot.epoch == epoch && slot.term == id && slot.mode == mode) {
            cache_event(Cache::Whnf, true, true);
            ++reused_conversion;
            return slot.result;
        }
        cache_event(Cache::Whnf, false, slot.epoch == epoch);
        uint64_t before = eta_cycle_cutoffs;
        uint64_t before_spine = spine_search_cutoffs;
        if (!memoize_whnf_path) {
            Id result = whnf_uncached(id, depth, delta, hold);
            if (before == eta_cycle_cutoffs && before_spine == spine_search_cutoffs && !spine_expired)
                slot = {epoch, id, result, mode};
            return result;
        }
        NormalPath path{{}, 0, mode};
        Id result = whnf_uncached(id, depth, delta, hold, &path);
        if (before == eta_cycle_cutoffs && before_spine == spine_search_cutoffs && !spine_expired) {
            for (unsigned i = 0; i < path.size; ++i) {
                Id term = path.terms[i];
                auto& intermediate = cache_slot(normal_cache, wide_normal, term * 2654435761u, mode);
                intermediate = {epoch, term, result, mode};
            }
            slot = {epoch, id, result, mode};
        }
        return result;
    }
    bool can_defer_term(Id term) const {
        Id frontier = frontier_of(term);
        // With scoped replay, any referenced local keeps its ID and type
        // until this declaration ends. Loose de Bruijn variables carry no
        // such environment and cannot be put on the work list.
        return !terms[term].loose && (!frontier || (defer_scoped_whnf && frontier <= locals.size()));
    }
    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {
        bool first = true;
        do {
            if (path && !first) {
                Id mode = path->mode;
                auto& slot = cache_slot(normal_cache, wide_normal, id * 2654435761u, mode);
                if (slot.epoch == epoch && slot.term == id && slot.mode == mode) {
                    cache_event(Cache::Whnf, true, true);
                    ++reused_conversion;
                    return slot.result;
                }
                if (path->size < path->terms.size()) path->terms[path->size++] = id;
            }
            first = false;
            if (profiling && depth >= max_depth - 32 && depth > profiling->deepest_whnf_depth) {
                unsigned budget = 80;
                profiling->deepest_whnf_term = describe(id, budget);
                profiling->deepest_whnf_depth = depth;
            }
            step(depth, Work::Whnf);
            if (cancel_whnf) return interrupted_whnf(id);
            auto e = terms[id];
            if (e.op == Op::Let) {
                if (profiling) ++profiling->zeta;
                id = reduction_open(e.c, e.b, depth + 1, true);
                continue;
            }
            if (e.op == Op::Proj) {
                Id reduction = project(e, depth + 1, delta);
                if (reduction == missing) return id;
                if (profiling) ++profiling->projections;
                id = reduction;
                continue;
            }
            if (delta && e.op == Op::Const) {
                if (hold && certified_numeric_head(e)) return id;
                const auto& d = constant(e);
                if (d.kind == DeclKind::Def && (!hold_predicate_projections || !held_predicate_projection(d))) {
                    delta_event(e);
                    id = instantiate(d.value, d.params, e.b, depth + 1);
                    continue;
                }
            }
            if (e.op != Op::App) return id;
            if (delta && hold_large_nat_iterations && hold_large_nat_iteration(id, depth + 1)) return id;
            if (erase_annotations) {
                Id inner = annotation_argument(e);
                if (inner != missing) { id = inner; continue; }
            }
            if (delta && native_flags()) {
                Id native = reduce_nat(e.a, e.b, depth + 1);
                if (native != missing) { id = native; continue; }
            }
            if (batch_beta && terms[e.a].op == Op::App) {
                Id grouped = reduce_beta_group(id, depth + 1, delta);
                if (grouped != missing) { id = grouped; continue; }
            }
            bool hold_child = delta && hold_numeric_head && native_flags();
            if (iterative_whnf_spines && terms[e.a].op == Op::App)
                return whnf_application_spine(id, depth, delta, hold, hold_child);
            Id head = whnf(e.a, depth + 1, delta, hold_child);
            if (cancel_whnf) return interrupted_whnf(id);
            auto [result, reduced] = apply_normal_head(id, head, depth, delta, hold, hold_child, false);
            if (!reduced) return result;
            id = result;
        } while (true);
    }
    Id reduction_open(Id body, Id value, unsigned depth, bool let) {
        if (!measure_search) return open_at(OpenSite::Reduction, body, value, depth);
        auto& visits = measured_steps[static_cast<size_t>(Work::Open)];
        auto before = visits;
        Id result = open_at(OpenSite::Reduction, body, value, depth);
        (let ? let_open_work : beta_open_work) += visits - before;
        return result;
    }
    std::pair<Id, bool> apply_normal_head(Id id, Id head, unsigned depth, bool delta, bool hold,
                                         bool hold_child, bool try_native) {
        auto e = terms[id];
        if (hold_child) {
            if (certified_numeric_head(terms[head])) {
                if (hold) return {head == e.a ? id : make(Op::App, head, e.b), false};
                head = whnf(head, depth + 1, true);
            } else if (held_numeric_application(head)) {
                if (try_native || head != e.a) {
                    Id native = reduce_nat(head, e.b, depth + 1);
                    if (native != missing) return {native, true};
                }
                if (hold_blocked_arithmetic) return {head == e.a ? id : apply(head, e.b), false};
                head = whnf(head, depth + 1, true);
            }
        }
        auto h = terms[head];
        if (h.op == Op::Lam) {
            if (profiling) ++profiling->beta;
            return {reduction_open(h.b, e.b, depth + 1, false), true};
        }
        Id reduction = quot_count < 3 ? missing : reduce_quotient(head, e.b, depth + 1, delta);
        if (reduction == missing && !recursors.empty()) reduction = reduce_iota(head, e.b, depth + 1, delta);
        if (reduction == missing) return {head == e.a ? id : make(Op::App, head, e.b), false};
        if (profiling) ++profiling->iota;
        return {reduction, true};
    }
    Id whnf_application_spine(Id id, unsigned depth, bool delta, bool hold, bool hold_child) {
        std::vector<Id> pending;
        Id head = id;
        while (terms[head].op == Op::App) {
            step(depth, Work::Whnf);
            if (cancel_whnf) return interrupted_whnf(id);
            pending.push_back(head);
            head = terms[head].a;
        }
        head = whnf(head, depth + 1, delta, hold_child);
        for (size_t i = pending.size(); i > 0; --i) {
            // head alone is missing unapplied arguments. Return the original
            // application, which has the correct type even on early exit.
            if (cancel_whnf) return interrupted_whnf(id);
            bool hold_result = i == 1 ? hold : hold_child;
            auto [result, reduced] = apply_normal_head(pending[i - 1], head, depth + 1, delta, hold_result,
                                                       hold_child, true);
            head = reduced ? whnf(result, depth + 1, delta, hold_result) : result;
        }
        return head;
    }

    bool inside_timed_conversion = false;
    bool compare(Id a, Id b, unsigned depth, bool proofs, bool delta) {
        SCOPE_TERM_ROLE(Inspect);
        if (spine_expired) {
            if (measure_search && !measured_reentry) {
                unsigned n = spine_fuel_floor - fuel;
                ++reentry_work[n <= 8 ? 0 : n <= 64 ? 1 : n <= 512 ? 2 : n <= 2048 ? 3 : 4];
                measured_reentry = true;
            }
            return false;
        }
        if (a == b) return true;
        if (trace_eq_comparisons && profiling) return compare_with_eq_trace(a, b, depth, proofs, delta);
        if (measure_conversion_time && !inside_timed_conversion) {
            inside_timed_conversion = true;
            struct RestoreConversionTiming {
                bool& active;
                ~RestoreConversionTiming() { active = false; }
            } restore{inside_timed_conversion};
            CpuTimer timer{conversion_cpu_ticks};
            return compare_cached(a, b, depth, proofs, delta);
        }
        return compare_cached(a, b, depth, proofs, delta);
    }
    using EqCost = Profile::EqTrace::Cost;
    struct ActiveEqTrace {
        std::array<std::pair<Id, Id>, 3> pairs;
        std::array<EqCost, 3> arguments{};
        bool in_argument = false;
    };
    ActiveEqTrace* active_eq_trace = nullptr;
    EqCost eq_trace_cost() const {
        uint64_t total = 0;
        for (auto value : profiling->work) total += value;
        return {total, profiling->delta_count, profiling->work[static_cast<size_t>(Work::Open)],
                profiling->work[static_cast<size_t>(Work::BatchSubstitute)],
                profiling->early_proofs + profiling->proof_matches};
    }
    static void add_eq_cost(EqCost& destination, const EqCost& before, const EqCost& after, bool same) {
        destination.work += after.work - before.work;
        destination.delta += after.delta - before.delta;
        destination.open += after.open - before.open;
        destination.batch += after.batch - before.batch;
        destination.proof += after.proof - before.proof;
        ++destination.calls;
        destination.matched += same;
    }
    bool equality_spine(Id root, std::array<Id, 3>& args) const {
        const auto expression = terms[root];
        if (!eq_certified || expression.op != Op::App) return false;
        auto head = terms[expression.c];
        if (head.op != Op::Const || head.a != eq_name) return false;
        for (size_t i = args.size(); i > 0; --i) {
            auto app = terms[root];
            if (app.op != Op::App) return false;
            args[i - 1] = app.b;
            root = app.a;
        }
        return root == expression.c;
    }
    std::string eq_trace_graph(Id first, Id second) const {
        std::ostringstream output;
        output << "roots " << first << ' ' << second << '\n';
        std::vector<Id> pending{first, second}, level_pending;
        std::unordered_set<Id> seen, levels_seen;
        for (size_t index = 0; index < pending.size() && seen.size() < 16000; ++index) {
            Id id = pending[index];
            if (!seen.insert(id).second) continue;
            auto e = terms[id];
            output << "term " << id << ' ' << static_cast<Id>(e.op) << ' ' << e.a << ' ' << e.b << ' ' << e.c;
            switch (e.op) {
            case Op::App: case Op::Pi: case Op::Lam:
                pending.push_back(e.a); pending.push_back(e.b); break;
            case Op::Let:
                pending.push_back(e.a); pending.push_back(e.b); pending.push_back(e.c); break;
            case Op::Proj: output << " @" << e.a; pending.push_back(e.c); break;
            case Op::Local:
                output << " type=" << locals[e.a]; pending.push_back(locals[e.a]); break;
            case Op::Sort: level_pending.push_back(e.a); break;
            case Op::Const:
                output << " @" << e.a;
                for (Id j = 0; j < e.c; ++j) {
                    auto level_id = arguments[e.b + j];
                    output << ' ' << level_id;
                    level_pending.push_back(level_id);
                }
                break;
            case Op::BigNat: output << ' ' << big_naturals[e.a]; break;
#ifdef SCOPECHECK_GMP
            case Op::BinaryNat: output << ' ' << binary_naturals[e.a]; break;
#endif
            default: break;
            }
            output << '\n';
        }
        if (seen.size() == 16000) output << "term graph limit\n";
        for (size_t index = 0; index < level_pending.size(); ++index) {
            Id id = level_pending[index];
            if (!levels_seen.insert(id).second) continue;
            auto l = levels[id];
            output << "level " << id << ' ' << static_cast<Id>(l.kind) << ' ' << l.a << ' ' << l.b;
            if (l.kind == LevelKind::Param) output << " @" << l.a;
            if (l.kind == LevelKind::Succ || l.kind == LevelKind::Max || l.kind == LevelKind::IMax)
                level_pending.push_back(l.a);
            if (l.kind == LevelKind::Max || l.kind == LevelKind::IMax) level_pending.push_back(l.b);
            output << '\n';
        }
        return output.str();
    }
    bool compare_with_eq_trace(Id a, Id b, unsigned depth, bool proofs, bool delta) {
        if (auto* active = active_eq_trace) {
            if (!active->in_argument) for (size_t i = 0; i < active->pairs.size(); ++i) {
                auto [x, y] = active->pairs[i];
                if (!((x == a && y == b) || (x == b && y == a))) continue;
                auto before = eq_trace_cost();
                active->in_argument = true;
                try {
                    bool result = compare_cached(a, b, depth, proofs, delta);
                    active->in_argument = false;
                    add_eq_cost(active->arguments[i], before, eq_trace_cost(), result);
                    return result;
                } catch (...) {
                    active->in_argument = false;
                    add_eq_cost(active->arguments[i], before, eq_trace_cost(), false);
                    throw;
                }
            }
            return compare_cached(a, b, depth, proofs, delta);
        }
        std::array<Id, 3> left, right;
        if (!equality_spine(a, left) || !equality_spine(b, right)) return compare_cached(a, b, depth, proofs, delta);
        ActiveEqTrace active;
        for (size_t i = 0; i < left.size(); ++i) active.pairs[i] = {left[i], right[i]};
        auto before = eq_trace_cost();
        active_eq_trace = &active;
        auto finish = [&](std::string_view outcome) {
            active_eq_trace = nullptr;
            Profile::EqTrace trace;
            add_eq_cost(trace.total, before, eq_trace_cost(), outcome == "equal");
            bool first = profiling->first_eq.outcome.empty();
            bool busiest = profiling->busiest_eq.outcome.empty() || trace.total.work > profiling->busiest_eq.total.work;
            if (!first && !busiest) return;
            trace.depth = depth;
            trace.proofs = proofs;
            trace.delta = delta;
            trace.outcome = outcome;
            trace.arguments = active.arguments;
            trace.graph = eq_trace_graph(a, b);
            if (first) profiling->first_eq = trace;
            if (busiest) profiling->busiest_eq = std::move(trace);
        };
        bool result;
        try {
            result = compare_cached(a, b, depth, proofs, delta);
        } catch (...) {
            finish("interrupted");
            throw;
        }
        finish(result ? "equal" : "unresolved");
        return result;
    }
    bool compare_cached(Id a, Id b, unsigned depth, bool proofs, bool delta) {
        if (!memoize_conversion) return compare_uncached(a, b, depth, proofs, delta);
        Id left = std::min(a, b), right = std::max(a, b);
        Id mode = 2u * proofs + delta + 4u * probing_proof_types;
        auto key = (left * 2654435761u) ^ (right * 2246822519u);
        auto& slot = cache_slot(equality_cache, wide_equality, key, mode);
        if (slot.epoch == epoch && slot.left == left && slot.right == right && slot.mode == mode &&
            (slot.result || slot.reversed == (a > b))) {
            cache_event(Cache::Defeq, true, true);
            ++reused_conversion;
            if (!slot.result && profiling) ++profiling->failed_equality_hits;
            return slot.result;
        }
        uint64_t context = cache_eta_context_failures && !active_eta.empty() ? active_eta.back().context : 0;
        auto& eta_slot = eta_failures[(key >> 20) ^ mode];
        if (context && eta_slot.context == context && eta_slot.first == a && eta_slot.second == b &&
            eta_slot.mode == mode) {
            if (profiling) ++profiling->failed_equality_hits;
            // Replaying a blocked result must keep its caller from caching
            // that result as a failure independent of the eta ancestry.
            note_eta_blocker(eta_slot.blocker);
            return false;
        }
        cache_event(Cache::Defeq, false, slot.epoch == epoch);
        uint64_t before = eta_cycle_cutoffs;
        uint64_t before_spine = spine_search_cutoffs;
        const size_t eta_depth = active_eta.size();
        size_t blocker = no_eta_blocker;
        struct RestoreEtaBlocker {
            size_t*& current;
            size_t* parent;
            ~RestoreEtaBlocker() { current = parent; }
        } restore_blocker{current_eta_blocker, current_eta_blocker};
        if (track_eta_dependencies) current_eta_blocker = &blocker;
        bool result = compare_uncached(a, b, depth, proofs, delta);
        if (spine_expired) return false;
        // A blocker introduced by this comparison can arise again even with
        // an empty caller ancestry. Only caller frames make this result
        // contingent on the caller's eta context.
        bool depends_on_caller = track_eta_dependencies ? blocker < eta_depth : before != eta_cycle_cutoffs;
        if (!result && depends_on_caller && restore_blocker.parent)
            *restore_blocker.parent = std::min(*restore_blocker.parent, blocker);
        if (result || (cache_failed_equalities && !depends_on_caller && before_spine == spine_search_cutoffs))
            slot = {epoch, left, right, mode, result, a > b};
        else if (context && depends_on_caller && before_spine == spine_search_cutoffs)
            eta_slot = {context, a, b, mode, blocker};
        return result;
    }
    bool compare_uncached(Id a, Id b, unsigned depth, bool proofs, bool delta) {
        step(depth, Work::Defeq);
        if (spine_expired) return false;
        if (delta && in_deferred_body && !in_deferred_task && bool_certified) {
            auto literal_boolean = [&](Id term) {
                auto e = terms[term];
                return e.op == Op::Const && (e.a == bool_true || e.a == bool_false);
            };
            if (literal_boolean(a) != literal_boolean(b)) {
                Id candidate = literal_boolean(a) ? b : a;
                auto e = terms[candidate];
                DeferredWhnf task{candidate, true, false};
                if ((e.op == Op::App || e.op == Op::Let || e.op == Op::Proj) &&
                    can_defer_term(candidate) && !deferred_whnf_results.contains(task.key()))
                    throw task;
            }
        }
        if (delta && proofs && (early_proof_comparison || early_typed_proofs) && compare_proof_heads(a, b, depth + 1)) {
            if (profiling) ++profiling->early_proofs;
            return true;
        }
        if (spine_expired) return false;
        if (delta && spine_first && compare_spines(a, b, depth + 1, proofs)) {
            ++congruent_before_unfold;
            return true;
        }
        if (spine_expired) return false;
        if (delta && compare_suspended_spines && compare_spine_closures(a, b, depth + 1, proofs)) {
            ++suspended_spine_successes;
            return true;
        }
        if (delta && staged_delta) {
            Id left = whnf(a, depth + 1, false);
            Id right = whnf(b, depth + 1, false);
            if (left == right || ((left != a || right != b) && spine_first &&
                                  compare_spines(left, right, depth + 1, proofs))) return true;
            if (compare_by_demands(left, right, depth + 1, proofs)) {
                ++lazy_delta_successes;
                return true;
            }
            // Every exposed head is definitionally equal to its original.
            // Continue normalizing from those heads when congruence stalls.
            a = left;
            b = right;
        } else if (delta && (lazy_delta || extended_lazy_delta || ranked_lazy_delta)) {
            Id left = a, right = b;
            bool equal = (extended_lazy_delta || ranked_lazy_delta)
                ? compare_by_demands(left, right, depth + 1, proofs)
                : compare_by_unfolding(left, right, depth + 1, proofs);
            if (equal) {
                ++lazy_delta_successes;
                return true;
            }
        }
#ifdef SCOPECHECK_GMP
        if (delta && hold_blocked_arithmetic && native_binary_arithmetic &&
            (compare_open_nat_step(a, b, depth + 1) || compare_open_nat_step(b, a, depth + 1))) return true;
#endif
        if (spine_expired) return false;
        a = whnf(a, depth + 1, delta);
        if (spine_expired) return false;
        b = whnf(b, depth + 1, delta);
        if (spine_expired) return false;
        if (a == b) return true;
#ifdef SCOPECHECK_GMP
        if (delta && hold_blocked_arithmetic && native_binary_arithmetic && add_certified &&
            compare_successor_offsets(a, b, depth + 1, proofs)) return true;
#endif
        auto x = terms[a], y = terms[b];
        if (is_natural(x.op) && is_natural(y.op)) return natural_equal(x, y);
        if (x.op == y.op && (x.op == Op::String || x.op == Op::Bytes))
            return literal_values[x.a] == literal_values[y.a];
        if (is_natural(x.op) && (y.op == Op::App || y.op == Op::Const)) {
            a = nat_constructor(a);
            x = terms[a];
        }
        if (is_natural(y.op) && (x.op == Op::App || x.op == Op::Const)) {
            b = nat_constructor(b);
            y = terms[b];
        }
        if (x.op == y.op) {
            switch (x.op) {
            case Op::Bound: case Op::Local: if (x.a == y.a) return true; break;
            case Op::Sort: return level_equal(x.a, y.a);
            case Op::Const:
                if (x.a == y.a && x.c == y.c) {
                    Id i = 0;
                    while (i < x.c && level_equal(arguments[x.b + i], arguments[y.b + i])) ++i;
                    if (i == x.c) return true;
                }
                break;
            case Op::App: {
                if (compare_application_prefix(x.a, y.a, depth + 1, proofs, delta) &&
                    compare(x.b, y.b, depth + 1, proofs, delta)) return true;
                break;
            }
            case Op::Proj:
                if (x.a == y.a && x.b == y.b) {
                    // An eta attempt must not establish a field by assuming
                    // equality of the very structures it is comparing.
                    if (!eta_blocks(x.c, y.c) && compare(x.c, y.c, depth + 1, proofs, delta)) return true;
                }
                break;
            case Op::Lam: case Op::Pi:
                if (compare(x.a, y.a, depth + 1, proofs, delta)) {
                    if (x.b == y.b) return true;
                    Id v = comparison_local(a, b, x.a);
                    if (compare(open_at(OpenSite::Conversion, x.b, v, depth + 1),
                                open_at(OpenSite::Conversion, y.b, v, depth + 1),
                                depth + 1, proofs, delta)) return true;
                }
                break;
            default: break;
            }
        }
        if (spine_expired) return false;
        if (!proofs) return comparison_failed("structural", a, b, depth);
        bool prefix_type_check = measure_application_prefixes && application_prefix_depth == depth;
        if (prefix_type_check) ++application_prefix_type_checks;
        auto typed_result = [&](bool equal) {
            if (equal && prefix_type_check) ++application_prefix_type_successes;
            return equal;
        };
        if ((x.op == Op::Lam) != (y.op == Op::Lam)) {
            if (y.op == Op::Lam) { std::swap(a, b); std::swap(x, y); }
            auto type = terms[whnf(conversion_term_type(b, depth + 1), depth + 1, true)];
            if (type.op == Op::Pi && compare(x.a, type.a, depth + 1, recursive_proof_types, true)) {
                Id v = comparison_local(a, b, x.a);
                if (compare(open_at(OpenSite::Conversion, x.b, v, depth + 1), apply(b, v),
                            depth + 1, true, true)) return typed_result(true);
            }
        }
        if (spine_expired) return false;
        Id a_type = conversion_term_type(a, depth + 1);
        Id a_sort = whnf(conversion_term_type(a_type, depth + 1), depth + 1, true);
        if (terms[a_sort].op == Op::Sort && level_equal(terms[a_sort].a, 0)) {
            Id b_type = conversion_term_type(b, depth + 1);
            if (compare(a_type, b_type, depth + 1, recursive_proof_types, true)) {
                if (profiling) ++profiling->proof_matches;
                return typed_result(true);
            }
            return comparison_failed("proof types", a_type, b_type, depth);
        }
        if (delta && partial_recursor_eta && x.op != Op::Lam && y.op != Op::Lam) {
            Id expanded = eta_reduce_partial_recursor(a, depth + 1);
            if (expanded != missing && compare(expanded, b, depth + 1, true, true)) return typed_result(true);
            expanded = eta_reduce_partial_recursor(b, depth + 1);
            if (expanded != missing && compare(a, expanded, depth + 1, true, true)) return typed_result(true);
        }
        if (delta && eta_function_results && x.op != Op::Lam && y.op != Op::Lam &&
            compare_eta_function_results(a, b, a_type, depth + 1)) return typed_result(true);
        return typed_result(eta_structure(a, b, a_type, depth + 1));
    }
    bool compare_application_prefix(Id a, Id b, unsigned depth, bool proofs, bool delta) {
        if (!measure_application_prefixes) return compare(a, b, depth, proofs, delta);
        struct RestoreDepth {
            unsigned& active;
            unsigned previous;
            ~RestoreDepth() { active = previous; }
        } restore{application_prefix_depth, application_prefix_depth};
        application_prefix_depth = depth;
        ++application_prefix_checks;
        return compare(a, b, depth, proofs, delta);
    }
    bool compare_eta_function_results(Id left, Id right, Id type, unsigned depth) {
        if (eta_blocks(left, right)) return false;
        Id result = whnf(type, depth + 1, true);
        if (terms[result].op != Op::Pi) return false;
        std::vector<Id> parameters;
        while (terms[result].op == Op::Pi) {
            step(depth, Work::Defeq);
            auto binder = terms[result];
            parameters.push_back(local(binder.a));
            result = whnf(open_at(OpenSite::Conversion, binder.b, parameters.back(), depth + 1), depth + 1, true);
        }
        auto term = terms[result];
        auto head = term.op == Op::App ? terms[term.c] : term;
        if (head.op != Op::Const) return false;
        auto structure = structures.find(head.a);
        if (structure == structures.end() || !structure->second.eta) return false;
        Id left_type = infer_checked_term(left, depth + 1);
        Id right_type = infer_checked_term(right, depth + 1);
        if (!compare(type, left_type, depth + 1, recursive_proof_types, true) ||
            !compare(type, right_type, depth + 1, recursive_proof_types, true)) return false;
        // Use the same well-typed locals on both sides. The ordinary
        // comparison still checks all fields of the resulting values.
        push_eta(left, right);
        struct EtaScope {
            std::vector<EtaAttempt>& active;
            ~EtaScope() { active.pop_back(); }
        } scope{active_eta};
        return compare(apply_all(left, parameters), apply_all(right, parameters), depth + 1, true, true);
    }
    bool probing_proof_types = false;
    bool compare_proof_heads(Id a, Id b, unsigned depth) {
        if (probing_proof_types) return false;
        auto theorem_head = [&](Id id) {
            auto e = terms[id];
            if (e.op == Op::App) e = terms[e.c];
            if (e.op != Op::Const) return false;
            const auto* d = env.find(e.a);
            return d && d->kind == DeclKind::Thm;
        };
        bool known_proof = theorem_head(a) || theorem_head(b);
        auto may_be_proof = [&](Id term) {
            auto op = terms[term].op;
            return op != Op::Sort && op != Op::Pi && !is_natural(op);
        };
        if (!known_proof && (!early_typed_proofs || !may_be_proof(a) || !may_be_proof(b))) return false;
        Id left, right;
        probing_proof_types = true;
        try {
            left = conversion_term_type(a, depth + 1);
            if (!known_proof) {
                auto sort = terms[whnf(conversion_term_type(left, depth + 1), depth + 1, true)];
                if (sort.op != Op::Sort || !level_equal(sort.a, 0)) {
                    probing_proof_types = false;
                    return false;
                }
            }
            right = conversion_term_type(b, depth + 1);
        } catch (...) {
            probing_proof_types = false;
            throw;
        }
        probing_proof_types = false;
        return compare(left, right, depth + 1, recursive_proof_types, true);
    }
    bool compare_spines(Id a, Id b, unsigned depth, bool proofs) {
        if (spine_expired) return false;
        if (!bounded_spine_search || spine_fuel_floor || fuel <= spine_work)
            return compare_spines_unbounded(a, b, depth, proofs);
        spine_fuel_floor = fuel - spine_work;
        struct RestoreFuelFloor {
            Kernel& k;
            ~RestoreFuelFloor() {
                k.spine_fuel_floor = 0;
                if (k.spine_expired) {
                    if (k.measure_search && !k.measured_reentry) ++k.no_reentry;
                    k.spine_expired = k.measured_reentry = k.cancel_whnf = false;
                }
            }
        } restore{*this};
        try {
            bool equal = compare_spines_unbounded(a, b, depth, proofs);
            return equal && !spine_expired;
        } catch (const SpineSearchLimit&) {
            ++hard_unwinds;
            if (!spine_expired) ++spine_search_cutoffs;
            return false;
        } catch (const Decline& failure) {
            if (spine_expired) return false;
            if (!resume_deep_comparisons || std::string_view(failure.what()) != "kernel recursion depth limit") throw;
            // A deep speculative comparison can still have a shallow
            // normal form. Leave the reduction path available.
            ++spine_search_cutoffs;
            return false;
        }
    }
    bool compare_spines_unbounded(Id a, Id b, unsigned depth, bool proofs) {
        if (proofs && typed_spine_proofs && checked_conversion_inference)
            return compare_aligned_spines<true>(a, b, depth, proofs);
        return compare_aligned_spines<false>(a, b, depth, proofs);
    }
    template<bool UseProofDomains>
    bool compare_aligned_spines(Id a, Id b, unsigned depth, bool proofs) {
        auto x = terms[a], y = terms[b];
        if (x.op != Op::App || y.op != Op::App) return false;
        auto hx = terms[x.c], hy = terms[y.c];
        if ((hx.op != Op::Const && hx.op != Op::Local) || hx.op != hy.op || hx.a != hy.a) return false;
        if (!same_shape(x.c, y.c, depth + 1)) {
            if (!compare_spine_levels || hx.op != Op::Const || hx.c != hy.c) return false;
            try {
                for (Id i = 0; i < hx.c; ++i)
                    if (!level_equal(arguments[hx.b + i], arguments[hy.b + i])) return false;
            } catch (const Decline& failure) {
                if (std::string_view(failure.what()) != "universe comparison has more than eight dependent guard parameters")
                    throw;
                // An inconclusive head comparison leaves the delta fallback available.
                ++spine_search_cutoffs;
                return false;
            }
        }
        struct TypedPair { Id left, right, partial_application; };
        using Pair = std::conditional_t<UseProofDomains, TypedPair, std::pair<Id, Id>>;
        std::vector<Pair> pending;
        while (a != b && x.op == Op::App && y.op == Op::App) {
            step(depth, Work::Defeq);
            if (spine_expired) return false;
            if (x.b != y.b) {
                if constexpr (UseProofDomains) pending.push_back({x.b, y.b, x.a});
                else pending.emplace_back(x.b, y.b);
            }
            a = x.a;
            b = y.a;
            x = terms[a];
            y = terms[b];
        }
        if (a != b && (x.op == Op::App || y.op == Op::App)) return false;
        for (auto it = pending.rbegin(); it != pending.rend(); ++it) {
            if (spine_expired) return false;
            if constexpr (UseProofDomains) {
                // Both applications were checked. Equal heads and preceding
                // arguments give the two current arguments a common domain.
                auto domain = application_telescope(infer_checked_term(it->partial_application, depth + 1),
                                                    depth + 1);
                if (level_equal(known_type_sort(domain.a, depth + 1), 0)) {
                    if (profiling) ++profiling->typed_spine_proofs;
                    continue;
                }
                if (!compare(it->left, it->right, depth + 1, proofs, true)) return false;
            } else if (!compare(it->first, it->second, depth + 1, proofs, true)) {
                return false;
            }
        }
        return true;
    }
    bool compare_by_unfolding(Id a, Id b, unsigned depth, bool proofs) {
        auto head = [&](Id id) {
            auto e = terms[id];
            return e.op == Op::App ? terms[e.c] : e;
        };
        auto candidate = [&](Expr e) -> const Decl* {
            if (e.op != Op::Const || certified_numeric_head(e)) return nullptr;
            auto* decl = env.find(e.a);
            return decl && decl->kind == DeclKind::Def && e.c == decl->params.size() ? decl : nullptr;
        };
        for (unsigned turn = 0; turn < 6; ++turn) {
            auto l = head(a), r = head(b);
            const auto* ld = candidate(l);
            const auto* rd = candidate(r);
            if ((!ld && !rd) || (l.op == Op::Const && r.op == Op::Const && l.a == r.a)) return false;
            bool left = ld && (!rd || env.order(l.a) > env.order(r.a));
            Id& side = left ? a : b;
            auto root = left ? l : r;
            const auto& definition = *(left ? ld : rd);
            std::array<Id, 16> args;
            size_t count = 0;
            for (Id cursor = side; terms[cursor].op == Op::App; cursor = terms[cursor].a) {
                if (count == args.size()) return false;
                args[count++] = terms[cursor].b;
            }
            step(depth, Work::Defeq);
            delta_event(root);
            Id expanded = instantiate(definition.value, definition.params, root.b, depth + 1);
            for (size_t i = count; i > 0; --i) expanded = apply(expanded, args[i - 1]);
            side = whnf(expanded, depth + 1, false);
            if (a == b || (spine_first && compare_spines(a, b, depth + 1, proofs))) return true;
        }
        return false;
    }
    bool compare_by_demands(Id& a, Id& b, unsigned depth, bool proofs) {
        struct Demand {
            Expr root;
            const Decl* definition = nullptr;
            std::array<Expr, 24> frames;
            size_t size = 0;
        };
        auto find_definition = [&](Id term) {
            Demand demand;
            auto e = terms[term];
            while (e.op == Op::App || e.op == Op::Proj) {
                if (demand.size == demand.frames.size()) return demand;
                demand.frames[demand.size++] = e;
                e = terms[e.op == Op::App ? e.a : e.c];
            }
            if (e.op != Op::Const || certified_numeric_head(e)) return demand;
            const auto* declaration = env.find(e.a);
            if (declaration && declaration->kind == DeclKind::Def && declaration->params.size() == e.c) {
                demand.root = e;
                demand.definition = declaration;
            }
            return demand;
        };
        auto expand = [&](const Demand& demand) {
            step(depth, Work::Defeq);
            delta_event(demand.root);
            Id expression = instantiate(demand.definition->value, demand.definition->params, demand.root.b, depth + 1);
            for (size_t i = demand.size; i > 0; --i) {
                auto frame = demand.frames[i - 1];
                expression = frame.op == Op::App ? apply(expression, frame.b) :
                             make(Op::Proj, frame.a, frame.b, expression);
            }
            return whnf(expression, depth + 1, false);
        };
        auto priority = [&](const Demand& demand) {
            const auto& declaration = *demand.definition;
            auto hint = (staged_delta || ranked_lazy_delta) ? declaration.hint : ReducibilityHint::Regular;
            Id height = (staged_delta || ranked_lazy_delta) ? declaration.unfold_height : 0;
            return std::tuple(hint, height, env.order(demand.root.a));
        };
        unsigned max_unfoldings = (staged_delta || ranked_lazy_delta) ? 64 : 24;
        for (unsigned i = 0; i < max_unfoldings; ++i) {
            auto left = find_definition(a), right = find_definition(b);
            if (!left.definition && !right.definition) return false;
            if (left.definition && (!right.definition || priority(left) > priority(right)))
                a = expand(left);
            else
                b = expand(right);
            if (a == b || (spine_first && compare_spines(a, b, depth + 1, proofs))) return true;
        }
        return false;
    }
    bool compare_spine_closures(Id a, Id b, unsigned depth, bool proofs) {
        struct Spine {
            Id head = missing;
            const Decl* definition = nullptr;
            Id universe_start = 0;
            size_t arity = 0, substitutions = 0;
            std::array<Id, 24> args, values;
        };
        auto spine = [&](Id id, Spine& view) {
            for (; terms[id].op == Op::App; id = terms[id].a) {
                if (view.arity == view.args.size()) return false;
                view.args[view.arity++] = terms[id].b;
            }
            view.head = id;
            return true;
        };
        auto suspend = [&](const Spine& raw, Spine& view) {
            auto head = terms[raw.head];
            if (head.op != Op::Const || certified_numeric_head(head)) return false;
            const auto* definition = env.find(head.a);
            if (!definition || definition->kind != DeclKind::Def || definition->params.size() != head.c) return false;
            Id body = definition->value;
            size_t consumed = 0;
            while (consumed < raw.arity && terms[body].op == Op::Lam) {
                body = terms[body].b;
                ++consumed;
            }
            if (consumed != raw.arity || terms[body].op != Op::App || !spine(body, view) ||
                terms[view.head].op != Op::Const) return false;
            view.definition = definition;
            view.universe_start = head.b;
            view.substitutions = consumed;
            std::reverse_copy(raw.args.begin(), raw.args.begin() + consumed, view.values.begin());
            return true;
        };
        auto materialize = [&](const Spine& view, Id term, bool argument) {
            if (!view.definition) return term;
            term = instantiate(term, view.definition->params, view.universe_start, depth + 1);
            // Only the argument currently compared receives the substitutions.
            // open_many shifts them at binders inside the argument.
            if (argument && view.substitutions)
                term = open_many(term, std::span(view.values).first(view.substitutions), depth + 1);
            return term;
        };
        auto compare_views = [&](const Spine& left, const Spine& right) {
            auto lh = terms[left.head], rh = terms[right.head];
            if (lh.op != Op::Const || rh.op != Op::Const || lh.a != rh.a || left.arity != right.arity) return false;
            if (!same_shape(materialize(left, left.head, false), materialize(right, right.head, false), depth + 1))
                return false;
            for (size_t i = left.arity; i > 0; --i) {
                Id l = materialize(left, left.args[i - 1], true);
                Id r = materialize(right, right.args[i - 1], true);
                if (!compare(l, r, depth + 1, proofs, true)) return false;
            }
            return true;
        };
        Spine left, right, unfolded_left, unfolded_right;
        if (!spine(a, left) || !spine(b, right)) return false;
        bool have_left = suspend(left, unfolded_left);
        bool have_right = suspend(right, unfolded_right);
        return (have_left && compare_views(unfolded_left, right)) ||
               (have_right && compare_views(left, unfolded_right)) ||
               (have_left && have_right && compare_views(unfolded_left, unfolded_right));
    }
    Id open_telescope(Id expression, std::span<const Id> arguments, unsigned depth) {
        const auto used = std::min<size_t>(terms[expression].loose, arguments.size());
        if (used == 0) return expression;
        return rewrite_deep<Work::BatchSubstitute>(expression, 0, 0, depth, arguments.last(used));
    }
    void check_scoped_input(Id term, Id expected, unsigned depth) {
        enum class Stage : uint8_t { Start, Function, Argument, Lambda };
        struct Scope { Id parent, local; };
        struct Frame {
            Id term, expected, scope;
            Id binder = missing, body = missing;
            Stage stage = Stage::Start;
        };
        struct Checked { Id term = missing, scope = 0, expected = 0, type = missing; };
        std::vector<Scope> scopes{{0, missing}};
        std::vector<Frame> pending{{term, expected, 0}};
        std::vector<Checked> cache(1u << 14);
        std::vector<Id> substitutions;
        auto materialize = [&](Id expression, Id scope) {
            if (scope == 0 || terms[expression].loose == 0) return expression;
            substitutions.clear();
            for (Id remaining = terms[expression].loose; scope && remaining; --remaining) {
                substitutions.push_back(scopes[scope].local);
                scope = scopes[scope].parent;
            }
            std::reverse(substitutions.begin(), substitutions.end());
            return open_telescope(expression, substitutions, depth);
        };
        Id inferred = missing;
        auto cache_slot = [&](const Frame& frame) -> Checked& {
            Id hash = frame.term * 2654435761u ^ frame.scope * 2246822519u ^ frame.expected * 3266489917u;
            return cache[hash >> 18];
        };
        auto finish = [&](Id type, bool checked = false) {
            const auto frame = pending.back();
            if (!checked && frame.expected != missing) check_types(type, frame.expected, depth + 1);
            // The exact input, immutable lexical scope and expected type
            // remain valid until this one declaration attempt ends.
            if (!spine_expired) cache_slot(frame) = {frame.term, frame.scope, frame.expected, type};
            inferred = type;
            pending.pop_back();
        };
        while (!pending.empty()) {
            auto& frame = pending.back();
            auto expression = terms[frame.term];
            if (frame.stage == Stage::Function) {
                auto pi = application_telescope(inferred, depth + 1);
                frame.body = pi.b;
                frame.stage = Stage::Argument;
                pending.push_back({expression.b, pi.a, frame.scope});
                continue;
            }
            if (frame.stage == Stage::Argument) {
                Id type = frame.body;
                if (terms[type].loose)
                    type = open_at(OpenSite::Apply, type, materialize(expression.b, frame.scope), depth + 1);
                finish(type);
                continue;
            }
            if (frame.stage == Stage::Lambda) {
                if (frame.expected == missing) {
                    Id domain = locals[terms[frame.binder].a];
                    Id body = close(inferred, frame.binder, 0, depth + 1);
                    finish(make(Op::Pi, domain, body));
                } else {
                    finish(frame.expected, true);
                }
                continue;
            }
            if (expression.loose == 0) frame.scope = 0;
            const auto& saved = cache_slot(frame);
            if (saved.term == frame.term && saved.scope == frame.scope && saved.expected == frame.expected) {
                inferred = saved.type;
                pending.pop_back();
                continue;
            }
            step(depth, Work::Infer);
            if (expression.op == Op::App) {
                frame.stage = Stage::Function;
                pending.push_back({expression.a, missing, frame.scope});
                continue;
            }
            if (expression.op == Op::Lam) {
                Id domain = materialize(expression.a, frame.scope);
                sort_of(domain, depth + 1);
                Id body = missing;
                if (frame.expected != missing) {
                    auto pi = terms[whnf(frame.expected, depth + 1, true)];
                    if (pi.op != Op::Pi) {
                        finish(infer(materialize(frame.term, frame.scope), depth + 1));
                        continue;
                    }
                    check_types(domain, pi.a, depth + 1);
                    domain = pi.a;
                    body = pi.b;
                }
                Id variable = local(domain);
                Id scope = static_cast<Id>(scopes.size());
                scopes.push_back({frame.scope, variable});
                frame.binder = variable;
                frame.stage = Stage::Lambda;
                Id body_type = body == missing ? missing : open_at(OpenSite::Binder, body, variable, depth + 1);
                pending.push_back({expression.b, body_type, scope});
                continue;
            }
            finish(infer(materialize(frame.term, frame.scope), depth + 1));
        }
    }
    void check_type(Id term, Id expected, unsigned depth) {
        SCOPE_TERM_ROLE(Inspect);
        if (scoped_input_typing && !in_deferred_body &&
            (terms[term].op == Op::Lam || terms[term].op == Op::App)) {
            scoped_input_typing = false;
            struct RestoreScopedTyping {
                bool& enabled;
                ~RestoreScopedTyping() { enabled = true; }
            } restore{scoped_input_typing};
            check_scoped_input(term, expected, depth);
            return;
        }
        if (bidirectional_binders && batch_binders && !in_deferred_body &&
            terms[term].op == Op::Lam && terms[terms[term].b].op == Op::Lam &&
            !terms[term].loose && !terms[expected].loose) {
            check_lambda_sequence(term, expected, depth);
        }
        while (bidirectional_binders && terms[term].op == Op::Lam) {
            auto lambda = terms[term];
            auto function = terms[whnf(expected, depth + 1, true)];
            if (function.op != Op::Pi) break;
            step(depth, Work::Infer);
            sort_of(lambda.a, depth + 1);
            check_types(lambda.a, function.a, depth + 1);
            Id argument = checking_local(term, expected, function.a);
            term = open_at(OpenSite::Binder, lambda.b, argument, depth + 1);
            expected = open_at(OpenSite::Binder, function.b, argument, depth + 1);
        }
        check_types(infer(term, depth + 1), expected, depth);
    }
    void check_types(Id actual, Id expected, unsigned depth) {
        auto record_types = [&](Id left, Id right) {
            if (!profiling || !profiling->inferred_shape.empty()) return;
            unsigned budget = 90;
            profiling->inferred_shape = describe(left, budget);
            budget = 90;
            profiling->expected_shape = describe(right, budget);
            record_first_difference(left, right);
        };
        Id first = reverse_type_comparison ? expected : actual;
        Id second = reverse_type_comparison ? actual : expected;
        try {
            try {
                if (compare(first, second, depth + 1, false, false)) return;
            } catch (const Decline& failure) {
                if (!resume_deep_comparisons || std::string_view(failure.what()) != "kernel recursion depth limit") throw;
                ++spine_search_cutoffs;
            }
            if (compare(first, second, depth + 1, true, true)) return;
        } catch (const Decline&) {
            record_types(actual, expected);
            throw;
        }
        // A nested type check cannot turn a cancelled comparison into a
        // rejection. Unwind to the enclosing speculative search instead.
        if (spine_expired) throw SpineSearchLimit{};
        Id normalized_actual = whnf(actual, depth + 1, true);
        Id normalized_expected = whnf(expected, depth + 1, true);
        if (spine_expired) throw SpineSearchLimit{};
        const auto a = terms[normalized_actual], b = terms[normalized_expected];
        record_types(normalized_actual, normalized_expected);
        if (a.op == Op::Sort && b.op == Op::Sort) {
            Json::require(level_equal(a.a, b.a), "different universe levels");
            return;
        }
        if (eq_certified && (nat_certified || bool_certified) && a.op == Op::App && b.op == Op::App)
            Json::require(!different_primitive_equalities(a, b, depth + 1), "different primitive values in equality types");
        if (eq_certified && reject_disjoint_constructors && a.op == Op::App && b.op == Op::App)
            Json::require(!different_constructor_equalities(normalized_actual, normalized_expected, depth + 1),
                          "disjoint constructors in equality types");
        throw Decline("conversion outside the implemented rules");
    }
    void record_first_difference(Id left, Id right) {
        std::vector<std::pair<Id, Id>> pending{{left, right}};
        for (size_t index = 0; index < pending.size() && index < 2048; ++index) {
            auto [a, b] = pending[index];
            if (a == b) continue;
            auto x = terms[a], y = terms[b];
            if (x.op == y.op) {
                if (x.op == Op::App || x.op == Op::Pi || x.op == Op::Lam || x.op == Op::Let) {
                    pending.emplace_back(x.a, y.a);
                    pending.emplace_back(x.b, y.b);
                    if (x.op == Op::Let) pending.emplace_back(x.c, y.c);
                    continue;
                }
                if (x.op == Op::Proj && x.a == y.a && x.b == y.b) {
                    pending.emplace_back(x.c, y.c);
                    continue;
                }
                if (x.op == Op::Const && x.a == y.a && x.c == y.c &&
                    (x.c == 0 || std::equal(arguments.begin() + x.b, arguments.begin() + x.b + x.c, arguments.begin() + y.b)))
                    continue;
            }
            unsigned budget = 64;
            profiling->first_difference_left = describe(a, budget);
            budget = 64;
            profiling->first_difference_right = describe(b, budget);
            if (!x.loose && !y.loose && !spine_fuel_floor && !in_deferred_body) describe_reduced_difference(a, b);
            return;
        }
    }
    void describe_reduced_difference(Id a, Id b) {
        auto* report = profiling;
        unsigned saved_fuel = fuel;
        set_profile(nullptr);
        auto describe_whnf = [&](Id term) {
            fuel = 100'000;
            try {
                Id result = whnf(term, 0, true);
                unsigned budget = 72;
                return describe(result, budget);
            } catch (const Decline& failure) {
                return std::string(failure.what());
            } catch (const Invalid& failure) {
                return std::string(failure.what());
            }
        };
        try {
            report->reduced_difference_left = describe_whnf(a);
            report->reduced_difference_right = describe_whnf(b);
        } catch (...) {
            fuel = saved_fuel;
            set_profile(report);
            throw;
        }
        fuel = saved_fuel;
        set_profile(report);
    }
    bool different_primitive_equalities(Expr a, Expr b, unsigned depth) {
        auto equality_domain = [&](Expr expression) {
            auto left = terms[expression.a];
            if (left.op != Op::App) return missing;
            auto parameter = terms[left.a];
            if (parameter.op != Op::App) return missing;
            auto head = terms[parameter.a];
            if (head.op != Op::Const || head.a != eq_name) return missing;
            auto type = terms[whnf(parameter.b, depth + 1, true)];
            return type.op == Op::Const ? type.a : missing;
        };
        Id domain = equality_domain(a);
        bool natural_domain = nat_certified && domain == nat_name;
        bool boolean_domain = bool_certified && domain == bool_name;
        if ((!natural_domain && !boolean_domain) || domain != equality_domain(b)) return false;
        auto as_natural = [&](Expr value) {
            if (value.op == Op::Const && value.a == nat_zero) return Expr(Op::Nat, 0, false, 0, 0, 0);
            return value;
        };
        auto different = [&](Id left, Id right) {
            if (left == right) return false;
            auto x = terms[whnf(left, depth + 1, true)], y = terms[whnf(right, depth + 1, true)];
            if (boolean_domain) {
                auto literal = [&](Expr e) { return e.op == Op::Const && (e.a == bool_true || e.a == bool_false); };
                return literal(x) && literal(y) && x.a != y.a;
            }
            x = as_natural(x);
            y = as_natural(y);
            return is_natural(x.op) && is_natural(y.op) && !natural_equal(x, y);
        };
        return different(terms[a.a].b, terms[b.a].b) || different(a.b, b.b);
    }
    bool different_constructor_equalities(Id a, Id b, unsigned depth) {
        std::array<Id, 3> left, right;
        if (!equality_spine(a, left) || !equality_spine(b, right)) return false;
        auto domain_family = [&](Id domain) {
            Id type = whnf(domain, depth + 1, true);
            auto head = terms[terms[type].op == Op::App ? terms[type].c : type];
            return head.op == Op::Const ? head.a : missing;
        };
        Id family = domain_family(left[0]);
        auto container = containers.find(family);
        if (container == containers.end() || !container->second.always_data ||
            container->second.constructors.size() < 2 || family != domain_family(right[0])) return false;
        auto constructor = [&](Id expression) {
            expression = whnf(expression, depth + 1, true);
            Id arity = 0;
            while (terms[expression].op == Op::App) {
                step(depth, Work::Defeq);
                expression = terms[expression].a;
                ++arity;
            }
            auto head = terms[expression];
            if (head.op != Op::Const) return missing;
            for (const auto& ctor : container->second.constructors)
                if (head.a == ctor.decl.name && arity == container->second.parameters + ctor.fields)
                    return head.a;
            return missing;
        };
        auto different = [&](Id left, Id right) {
            if (left == right) return false;
            Id x = constructor(left);
            if (x == missing) return false;
            Id y = constructor(right);
            return y != missing && x != y;
        };
        // Distinct fully applied constructors of a checked data family cannot
        // become definitionally equal. Never use this test for proofs.
        return different(left[1], right[1]) || different(left[2], right[2]);
    }
    std::string describe(Id id, unsigned& budget) const {
        if (!budget) return "...";
        --budget;
        auto e = terms[id];
        auto pair = [&](const char* tag) {
            auto left = describe(e.a, budget);
            auto right = describe(e.b, budget);
            return std::string(tag) + '(' + left + ',' + right + ')';
        };
        switch (e.op) {
        case Op::Const: return "@" + std::to_string(e.a);
        case Op::Local: return "$" + std::to_string(e.a);
        case Op::Bound: return "#" + std::to_string(e.a);
        case Op::Sort: return "Sort:" + std::to_string(e.a);
        case Op::Nat: return std::to_string(e.a);
        case Op::App: return pair("app");
        case Op::Lam: return pair("lambda");
        case Op::Pi: return pair("pi");
        case Op::Proj: return "proj:" + std::to_string(e.b) + '(' + describe(e.c, budget) + ')';
        default: return "expr:" + std::to_string(static_cast<unsigned>(e.op));
        }
    }
    Id sort_of(Id id, unsigned depth) {
        auto type = terms[whnf(infer(id, depth + 1), depth + 1, true)];
        if (cancel_whnf) throw SpineSearchLimit{};
        Json::require(type.op == Op::Sort, "expected a type");
        return type.a;
    }
    // The expression comes from a checked constructor telescope after
    // replacing parameters and fields with well-typed arguments.
    Id known_type_sort(Id id, unsigned depth) {
        auto type = terms[whnf(infer_checked_term(id, depth + 1), depth + 1, true)];
        if (cancel_whnf) throw SpineSearchLimit{};
        Json::require(type.op == Op::Sort, "expected a checked field type");
        return type.a;
    }
    // Proof-aware conversion is entered from check_types with two well-typed
    // expressions. Its recursive calls compare typed subterms and reductions.
    Id conversion_term_type(Id id, unsigned depth) {
        return checked_conversion_inference ? infer_checked_term(id, depth) : infer(id, depth);
    }
    // Only the type recovery path for already checked terms may use both
    // tables. Raw input must still pass through infer and check_type.
    Id checked_cached_type(Id id) {
        Id key = id * 2654435761u;
        const auto& verified = inference_cache[key >> inference_shift];
        if (verified.epoch == epoch && verified.term == id) {
            if (measure_open_lengths) ++checked_verified_hits;
            return verified.type;
        }
        auto& slot = cache_slot(checked_inference_cache, wide_checked_inference, key);
        if (slot.epoch == epoch && slot.term == id) {
            if (measure_open_lengths) ++checked_hits;
            return slot.type;
        }
        if (measure_open_lengths) ++checked_misses;
        return missing;
    }
    Id infer_checked_term(Id id, unsigned depth) {
        SCOPE_TERM_ROLE(Inspect);
        auto e = terms[id];
        if (!checked_conversion_inference || !memoize_inference || e.loose ||
            (e.op != Op::App && e.op != Op::Proj && e.op != Op::Pi && e.op != Op::Lam && e.op != Op::Let))
            return infer_checked_uncached(id, depth);
        Id cached = checked_cached_type(id);
        if (cached != missing) return cached;
        Id type = infer_checked_uncached(id, depth);
        // Checking a raw input never reads this cache.
        if (!spine_expired)
            cache_slot(checked_inference_cache, wide_checked_inference, id * 2654435761u) = {epoch, id, type};
        return type;
    }
    Id infer_checked_uncached(Id id, unsigned depth) {
        record_deep_inference(id, depth);
        step(depth, Work::Infer);
        auto e = terms[id];
        if (batch_binders && checked_conversion_inference && !in_deferred_body &&
            !e.loose && binder_pair(e)) return infer_binder_sequence<true>(id, depth);
        switch (e.op) {
        case Op::Local: return locals[e.a];
        case Op::Sort: return make(Op::Sort, level(LevelKind::Succ, e.a));
        case Op::Const: {
            const auto& d = constant(e);
            return instantiate(d.type, d.params, e.b, depth + 1);
        }
        case Op::App: {
            if (batch_checked_application && checked_conversion_inference && !in_deferred_body &&
                !e.loose && terms[e.a].op == Op::App)
                return infer_checked_spine(id, depth);
            auto domain = application_telescope(infer_checked_term(e.a, depth + 1), depth + 1);
            return open_at(OpenSite::CheckedApply, domain.b, e.b, depth + 1, id);
        }
        case Op::Pi: {
            auto domain = known_type_sort(e.a, depth + 1);
            Id argument = checking_local(id, missing, e.a);
            auto codomain = known_type_sort(open_at(OpenSite::Binder, e.b, argument, depth + 1), depth + 1);
            return make(Op::Sort, level(LevelKind::IMax, domain, codomain));
        }
        case Op::Let:
            return infer_checked_term(open_at(OpenSite::Binder, e.c, e.b, depth + 1), depth + 1);
        case Op::Lam: {
            if (!checked_conversion_inference) return infer(id, depth + 1);
            Id argument = checking_local(id, missing, e.a);
            Id body = open_at(OpenSite::Binder, e.b, argument, depth + 1);
            Id body_type = infer_checked_term(body, depth + 1);
            return make(Op::Pi, e.a, close(body_type, argument, 0, depth + 1));
        }
        case Op::Proj:
            if (checked_conversion_inference) return project_type(e, depth + 1, true);
            return infer(id, depth + 1);
        default:
            return infer(id, depth + 1);
        }
    }
    Id infer(Id id, unsigned depth) {
        SCOPE_TERM_ROLE(Inspect);
        auto term = terms[id];
        if (!memoize_inference || term.loose != 0 ||
            (term.op != Op::App && term.op != Op::Proj && term.op != Op::Pi && term.op != Op::Lam))
            return infer_uncached(id, depth);
        // Each published result was checked in a successful earlier body.
        // Both IDs survive declaration rollback and carry no local or
        // universe parameters; the checked constant environment only grows.
        const bool persistent = collect_closed_input_types && id < source_terms && !term.polymorphic;
        if (persistent && id < closed_input_types.size() && closed_input_types[id] != 0) {
            ++reused_closed_input_types;
            return closed_input_types[id] - 1;
        }
        auto& slot = inference_cache[(id * 2654435761u) >> inference_shift];
        if (slot.epoch == epoch && slot.term == id) {
            cache_event(Cache::Infer, true, true);
            ++reused;
            return slot.type;
        }
        cache_event(Cache::Infer, false, slot.epoch == epoch);
        auto started = profile_closed_input_types && persistent ? std::clock() : std::clock_t(-1);
        Id type = infer_uncached(id, depth);
        if (spine_expired) return type;
        slot = {epoch, id, type};
        if (persistent && !terms[type].loose && !terms[type].polymorphic) {
            if (type < source_terms) pending_closed_input_types.emplace_back(id, type);
            else if (frontier_of(type) == 0) {
                ++pending_temporary_closed_input_types;
                if (started != std::clock_t(-1)) {
                    auto finished = std::clock();
                    pending_closed_input_profile.push_back({id, type, finished >= started ? finished - started : 0});
                }
            }
        }
        return type;
    }
    Id infer_uncached(Id id, unsigned depth) {
        record_deep_inference(id, depth);
        step(depth, Work::Infer);
        auto e = terms[id];
        if (batch_binders && !in_deferred_body && !e.loose && binder_pair(e))
            return infer_binder_sequence<false>(id, depth);
        switch (e.op) {
        case Op::Bound: throw Invalid("unbound de Bruijn index");
        case Op::Local: return locals[e.a];
        case Op::Sort: validate_level(e.a, depth + 1); return make(Op::Sort, level(LevelKind::Succ, e.a));
        case Op::Const: {
            auto& d = constant(e);
            for (Id i = 0; i < e.c; ++i) validate_level(arguments[e.b + i], depth + 1);
            return instantiate(d.type, d.params, e.b, depth + 1);
        }
        case Op::App: {
            if (iterative_application && (terms[e.a].op == Op::App || terms[e.b].op == Op::App))
                return infer_application_tree(id, depth);
            if (batch_infer_application && terms[e.a].op == Op::App && terms[terms[e.a].a].op == Op::App) {
                Id type = infer_application_telescope(id, depth);
                if (type != missing) return type;
            }
            return infer_argument(infer(e.a, depth + 1), e.b, depth + 1);
        }
        case Op::Lam: case Op::Pi: {
            if (iterative_binders) return infer_binders(id, depth);
            Id domain = sort_of(e.a, depth + 1);
            Id v = checking_local(id, missing, e.a);
            Id body = open_at(OpenSite::Binder, e.b, v, depth + 1);
            if (e.op == Op::Pi) return make(Op::Sort, level(LevelKind::IMax, domain, sort_of(body, depth + 1)));
            return make(Op::Pi, e.a, close(infer(body, depth + 1), v, 0, depth + 1));
        }
        case Op::Let:
            if (iterative_binders) return infer_binders(id, depth);
            sort_of(e.a, depth + 1);
            check_type(e.b, e.a, depth + 1);
            return infer(open_at(OpenSite::Binder, e.c, e.b, depth + 1), depth + 1);
        case Op::Proj: return project_type(e, depth + 1);
        case Op::Nat: case Op::BigNat: case Op::BinaryNat:
            if (!nat_certified) {
                Json::require(!incompatible_nat_literal, "natural literal conflicts with the declared Nat type");
                throw Decline("natural literal requires the certified Nat inductive");
            }
            return make(Op::Const, nat_name);
        case Op::String: case Op::Bytes: return literal_type(e.op, depth + 1);
        }
        throw Decline("unknown internal expression");
    }
    void record_deep_inference(Id term, unsigned depth) {
        if (!profiling || depth < max_depth - 32 || depth <= profiling->deepest_infer_depth) return;
        unsigned budget = 80;
        profiling->deepest_infer_term = describe(term, budget);
        profiling->deepest_infer_depth = depth;
    }
    Id infer_argument(Id fn, Id arg, unsigned depth) {
        auto fn_type = application_telescope(fn, depth);
        check_type(arg, fn_type.a, depth);
        return open_at(OpenSite::Apply, fn_type.b, arg, depth);
    }
    Id infer_application_telescope(Id id, unsigned depth) {
        std::array<Id, 24> spine;
        size_t count = 0;
        Id head = id;
        Id cursor_type = missing;
        while (terms[head].op == Op::App) {
            const auto& cached = inference_cache[(head * 2654435761u) >> inference_shift];
            if (head != id && memoize_inference && cached.epoch == epoch && cached.term == head) {
                cursor_type = cached.type;
                break;
            }
            auto app = terms[head];
            if (count == spine.size() || terms[app.b].loose != 0) return missing;
            spine[count++] = app.b;
            head = app.a;
        }
        if (count < 3) return missing;
        for (size_t i = 1; i < count; ++i) step(depth, Work::Infer);
        if (cursor_type == missing) cursor_type = infer(head, depth + 1);

        std::array<Id, 24> arguments;
        size_t applied = 0;
        // Pi bodies retain their original binder indices until a domain or
        // the result is required. Extra outer arguments do not occur there.
        auto materialize = [&](Id expression) {
            size_t keep = std::min<size_t>(applied, terms[expression].loose);
            if (keep == 0) return expression;
            auto values = std::span(arguments).subspan(applied - keep, keep);
            if (keep == 1) return open_at(OpenSite::Apply, expression, values.front(), depth + 1);
            return open_many(expression, values, depth + 1);
        };
        for (size_t i = count; i > 0; --i) {
            auto binder = terms[cursor_type];
            if (binder.op != Op::Pi) {
                binder = application_telescope(materialize(cursor_type), depth + 1);
                applied = 0;
            }
            Id argument = spine[i - 1];
            check_type(argument, materialize(binder.a), depth + 1);
            arguments[applied++] = argument;
            cursor_type = binder.b;
        }
        return materialize(cursor_type);
    }
    Expr application_telescope(Id fn, unsigned depth) {
        auto fn_type = terms[whnf(fn, depth, true)];
        if (cancel_whnf) throw SpineSearchLimit{};
        if (fn_type.op != Op::Pi) {
            Json::require(fn_type.op != Op::Sort, "application of a sort");
            throw Decline("function type did not reduce to a telescope");
        }
        return fn_type;
    }
    Id infer_application_tree(Id id, unsigned depth) {
        struct Application { Id term, domain = missing, body = missing; };
        std::vector<Application> pending{{id}};
        Id cursor = terms[id].a;
        for (;;) {
            Id type = missing;
            while (terms[cursor].op == Op::App) {
                if (memoize_inference && terms[cursor].loose == 0) {
                    const auto& slot = inference_cache[(cursor * 2654435761u) >> inference_shift];
                    bool hit = slot.epoch == epoch && slot.term == cursor;
                    cache_event(Cache::Infer, hit, slot.epoch == epoch);
                    if (hit) {
                        ++reused;
                        type = slot.type;
                        break;
                    }
                }
                step(depth, Work::Infer);
                pending.push_back({cursor});
                cursor = terms[cursor].a;
            }
            if (type == missing) type = infer(cursor, depth + 1);
            while (!pending.empty()) {
                auto& frame = pending.back();
                Id app = frame.term, arg = terms[app].b;
                if (frame.domain == missing) {
                    auto pi = application_telescope(type, depth + 1);
                    frame.domain = pi.a;
                    frame.body = pi.b;
                    cursor = arg;
                    break;
                }
                check_types(type, frame.domain, depth + 1);
                type = open_at(OpenSite::Apply, frame.body, arg, depth + 1);
                if (app != id && memoize_inference && terms[app].loose == 0 && !spine_expired)
                    inference_cache[(app * 2654435761u) >> inference_shift] = {epoch, app, type};
                pending.pop_back();
            }
            if (pending.empty()) return type;
        }
    }
    static constexpr size_t telescope_chunk = 24;
    static bool binder_op(Op op) { return op == Op::Lam || op == Op::Pi || op == Op::Let; }
    bool binder_pair(Expr e) const {
        return binder_op(e.op) && binder_op(terms[e.op == Op::Let ? e.c : e.b].op);
    }
    Id open_sequence(Id id, std::span<const Id> values, OpenSite site, unsigned depth) {
        // The innermost binder is the last entry. Ignore outer bindings
        // beyond the highest index occurring free in this particular term.
        size_t keep = std::min<size_t>(values.size(), terms[id].loose);
        if (!keep) return id;
        if (keep == 1) return open_at(site, id, values.back(), depth);
        return open_many(id, values.last(keep), depth);
    }
    void check_lambda_sequence(Id& term, Id& expected, unsigned depth) {
        std::array<Id, telescope_chunk> locals;
        size_t count = 0, type_start = 0;
        while (terms[term].op == Op::Lam && count < locals.size()) {
            auto lambda = terms[term];
            auto scope = std::span(locals).first(count);
            if (terms[expected].op != Op::Pi) {
                expected = open_sequence(expected, scope.subspan(type_start), OpenSite::Binder, depth + 1);
                type_start = count;
                Id reduced = whnf(expected, depth + 1, true);
                if (terms[reduced].op != Op::Pi) break;
                expected = reduced;
            }
            auto function = terms[expected];
            step(depth, Work::Infer);
            Id domain = open_sequence(lambda.a, scope, OpenSite::Binder, depth + 1);
            Id wanted = open_sequence(function.a, scope.subspan(type_start), OpenSite::Binder, depth + 1);
            sort_of(domain, depth + 1);
            check_types(domain, wanted, depth + 1);
            locals[count++] = local(wanted);
            term = lambda.b;
            expected = function.b;
        }
        auto scope = std::span(locals).first(count);
        term = open_sequence(term, scope, OpenSite::Binder, depth + 1);
        expected = open_sequence(expected, scope.subspan(type_start), OpenSite::Binder, depth + 1);
    }
    template<bool Checked>
    Id infer_binder_sequence(Id id, unsigned depth) {
        struct Frame { Op op; Id domain, sort; };
        std::array<Frame, telescope_chunk> frames;
        std::array<Id, telescope_chunk> values;
        size_t count = 0;
        while (count < values.size() && binder_op(terms[id].op)) {
            if (count) step(depth, Work::Infer);
            auto e = terms[id];
            auto scope = std::span(values).first(count);
            Id domain = e.a, sort = missing;
            if (!Checked || e.op != Op::Let) {
                domain = open_sequence(domain, scope, OpenSite::Binder, depth + 1);
                if constexpr (!Checked) sort = sort_of(domain, depth + 1);
                else if (e.op == Op::Pi) sort = known_type_sort(domain, depth + 1);
            }
            if (e.op == Op::Let) {
                Id value = open_sequence(e.b, scope, OpenSite::Binder, depth + 1);
                if constexpr (!Checked) check_type(value, domain, depth + 1);
                values[count] = value;
                id = e.c;
            } else {
                values[count] = local(domain);
                id = e.b;
            }
            frames[count++] = {e.op, domain, sort};
        }
        id = open_sequence(id, std::span(values).first(count), OpenSite::Binder, depth + 1);
        Id type = Checked ? infer_checked_term(id, depth + 1) : infer(id, depth + 1);
        while (count) {
            auto frame = frames[--count];
            if (frame.op == Op::Pi) {
                auto range = terms[whnf(type, depth + 1, true)];
                if (cancel_whnf) throw SpineSearchLimit{};
                Json::require(range.op == Op::Sort, "expected a type");
                type = make(Op::Sort, level(LevelKind::IMax, frame.sort, range.a));
            } else if (frame.op == Op::Lam) {
                type = make(Op::Pi, frame.domain, close(type, values[count], 0, depth + 1));
            }
        }
        return type;
    }
    Id infer_checked_spine(Id id, unsigned depth) {
        std::array<Id, telescope_chunk> args;
        size_t start = args.size();
        Id type = missing;
        while (start && terms[id].op == Op::App) {
            if (start < args.size()) {
                if (memoize_inference && (type = checked_cached_type(id)) != missing) break;
                step(depth, Work::Infer);
            }
            auto app = terms[id];
            args[--start] = app.b;
            id = app.a;
        }
        if (type == missing) type = infer_checked_term(id, depth + 1);
        auto spine = std::span(args).subspan(start);
        size_t applied = 0;
        for (size_t i = 0; i < spine.size(); ++i) {
            auto binder = terms[type];
            if (binder.op != Op::Pi) {
                type = open_sequence(type, spine.subspan(applied, i - applied), OpenSite::CheckedApply, depth + 1);
                binder = application_telescope(type, depth + 1);
                applied = i;
            }
            type = binder.b;
        }
        return open_sequence(type, spine.subspan(applied), OpenSite::CheckedApply, depth + 1);
    }
    Id infer_binders(Id id, unsigned depth) {
        struct Binder { Op op; Id domain, domain_sort, variable; };
        std::vector<Binder> pending;
        Id cursor = id;
        for (;;) {
            auto e = terms[cursor];
            if (e.op != Op::Let && e.op != Op::Lam && e.op != Op::Pi) break;
            if (cursor != id) step(depth, Work::Infer);
            Id domain_sort = sort_of(e.a, depth + 1);
            if (e.op == Op::Let) {
                check_type(e.b, e.a, depth + 1);
                cursor = open_at(OpenSite::Binder, e.c, e.b, depth + 1);
            } else {
                Id variable = local(e.a);
                pending.push_back({e.op, e.a, domain_sort, variable});
                cursor = open_at(OpenSite::Binder, e.b, variable, depth + 1);
            }
        }
        Id type = infer(cursor, depth + 1);
        for (auto it = pending.rbegin(); it != pending.rend(); ++it) {
            if (it->op == Op::Pi) {
                auto sort = terms[whnf(type, depth + 1, true)];
                if (cancel_whnf) throw SpineSearchLimit{};
                Json::require(sort.op == Op::Sort, "expected a type");
                type = make(Op::Sort, level(LevelKind::IMax, it->domain_sort, sort.a));
            } else {
                type = make(Op::Pi, it->domain, close(type, it->variable, 0, depth + 1));
            }
        }
        return type;
    }
};

} // namespace arena
