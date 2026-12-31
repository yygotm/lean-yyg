#include "literals.hpp"
#include "app_fields.hpp"

#include <chrono>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#ifdef __linux__
#include <sys/resource.h>
#endif

namespace arena {

struct DiagnosticComplete {};

constexpr size_t max_line = 16 * 1024 * 1024;

template<class Consume>
void read_records(std::istream& input, Consume consume, bool line_reader) {
    std::string partial;
    if (line_reader) {
        while (std::getline(input, partial)) consume(std::string_view(partial));
        return;
    }
    std::array<char, 256 * 1024> buffer;
    while (input) {
        input.read(buffer.data(), buffer.size());
        const char* cursor = buffer.data();
        const char* end = cursor + input.gcount();
        while (cursor != end) {
            auto newline = static_cast<const char*>(std::memchr(cursor, '\n', end - cursor));
            if (newline && partial.empty()) {
                consume(std::string_view(cursor, newline));
            } else {
                const char* boundary = newline ? newline : end;
                if (partial.size() + (boundary - cursor) > max_line)
                    throw Decline("line length limit");
                partial.append(cursor, boundary);
                if (newline) {
                    consume(std::string_view(partial));
                    partial.clear();
                }
            }
            cursor = newline ? newline + 1 : end;
        }
    }
    if (!partial.empty()) consume(std::string_view(partial));
}

class Export {
public:
    void line(std::string_view bytes, bool load_only) {
        ++lines;
#ifdef SCOPECHECK_NODE_PROFILE
        kernel.terms.input_line = lines;
#endif
        if (header_seen && fast_json && fast_expr(bytes)) return;
        j.parse(bytes);
        if (!header_seen) {
            header();
            header_seen = true;
            return;
        }
        if (auto expr = j.find(0, "ie")) return expression(expr);
        if (auto lvl = j.find(0, "il")) return universe(lvl);
        if (auto name = j.find(0, "in")) return name_record(name);
        for (const auto& [tag, kind] : declaration_tags) {
            if (Id data = j.find(0, tag)) {
                j.fields(0, {tag});
                declaration(kind, data, load_only);
                return;
            }
        }
        if (Id data = j.find(0, "inductive")) {
            j.fields(0, {"inductive"});
            ++declarations;
            if (!load_only) inductive(data);
            return;
        }
        if (Id data = j.find(0, "quot")) {
            j.fields(0, {"quot"});
            ++declarations;
            if (!load_only) quotient(data);
            return;
        }
        throw Decline("unknown export record");
    }

    void finish() {
        Json::require(header_seen, "missing export header");
        check_kernel([&] { kernel.finish(); }, false);
    }

    void print_declaration_times(std::clock_t total_ticks) {
        if (declaration_times.empty()) return;
        auto seconds = [](std::clock_t ticks) { return static_cast<double>(ticks) / CLOCKS_PER_SEC; };
        auto busiest_first = [](const DeclarationTime& a, const DeclarationTime& b) {
            return a.ticks == b.ticks ? a.line < b.line : a.ticks > b.ticks;
        };
        constexpr uint64_t window = 10'000'000;
        for (auto first = declaration_times.begin(); first != declaration_times.end();) {
            uint64_t from = (first->line - 1) / window * window + 1;
            uint64_t through = from + window - 1;
            auto last = first;
            std::clock_t ticks = 0;
            while (last != declaration_times.end() && last->line <= through) {
                ticks += last->ticks;
                ++last;
            }
            auto count = last - first;
            auto top = first + std::min<decltype(count)>(10, count);
            std::partial_sort(first, top, last, busiest_first);
            std::cerr << "declaration_window from_line=" << from << " through_line=" << std::min(through, lines)
                      << " count=" << count << " check_cpu=" << seconds(ticks) << '\n';
            for (auto it = first; it != top; ++it)
                std::cerr << "window_declaration from_line=" << from << " line=" << it->line
                          << " cpu=" << seconds(it->ticks) << '\n';
            first = last;
        }
        size_t counted = declaration_times.size();
        size_t limit = std::min<size_t>(1000, counted);
        std::partial_sort(declaration_times.begin(), declaration_times.begin() + limit, declaration_times.end(), busiest_first);
        std::cerr << "declaration_profile count=" << counted << " check_cpu=" << seconds(declaration_cpu_ticks)
                  << " process_cpu=" << seconds(total_ticks) << '\n';
        std::clock_t sum = 0;
        for (size_t i = 0; i < limit; ++i) {
            const auto& time = declaration_times[i];
            sum += time.ticks;
            size_t rank = i + 1;
            if (rank <= 10)
                std::cerr << "declaration_time rank=" << rank << " line=" << time.line
                          << " cpu=" << seconds(time.ticks) << '\n';
            if (rank == 1 || rank == 10 || rank == 100 || rank == limit)
                std::cerr << "declaration_top count=" << rank << " cpu=" << seconds(sum)
                          << " share_checks=" << (declaration_cpu_ticks ? double(sum) / declaration_cpu_ticks : 0)
                          << " share_process=" << (total_ticks > 0 ? double(sum) / total_ticks : 0) << '\n';
        }
    }
    uint64_t lines = 0, declarations = 0, fast_records = 0, diagnose_line = 0;
    bool fast_json = true;
    bool check_legacy_inductives = false;
    bool measure_phases = false;
    bool measure_declarations = false;
    std::clock_t kernel_cpu_ticks = 0;
    bool diagnose_proof_types = false;
    bool diagnose_proof_fields = false;
    bool diagnose_early_proofs = false;
    bool diagnose_early_typed_proofs = false;
    bool diagnose_spine_closures = false;
    bool diagnose_bounded_spines = false;
    bool diagnose_typed_spine_proofs = false;
    bool diagnose_stable_eta_contexts = false;
    bool diagnose_conversion_matrix = false;
    bool diagnose_on_decline = false;
    bool diagnose_eq_trace = false;
    bool diagnose_spine_levels = false;
    bool diagnose_structural_spine_levels = false;
    bool diagnose_associative_terms = false;
    unsigned diagnose_term_cache_ways = 0;
    unsigned diagnose_substitution_cache_ways = 0;
    bool diagnose_recent_terms = false;
    bool diagnose_hold_predicates = false;
    bool diagnose_binary_inputs = false;
    bool diagnose_held_arithmetic = false;
    bool diagnose_held_iterations = false;
    bool diagnose_reverse_types = false;
    bool diagnose_shared_binders = false;
    bool diagnose_bidirectional_binders = false;
    bool diagnose_unbounded_spines = false;
    bool diagnose_proof_aware_k = false;
    bool diagnose_iterative_whnf_spines = false;
    bool diagnose_iterative_application = false;
    bool diagnose_iterative_binders = false;
    bool diagnose_iterative_open = false;
    bool diagnose_resume_deep_comparisons = false;
    bool diagnose_close_cache = false;
    bool diagnose_long_nat_chains = false;
    bool diagnose_lazy_nat_successor = false;
    bool diagnose_deferred_whnf = false;
    bool diagnose_scoped_whnf = false;
    bool diagnose_extended_lazy_delta = false;
    bool diagnose_ranked_lazy_delta = false;
    unsigned diagnose_work = 0;
    Kernel kernel;

private:
    struct DeclarationTime { uint64_t line; std::clock_t ticks; };
    std::vector<DeclarationTime> declaration_times;
    std::clock_t declaration_cpu_ticks = 0;

    template<class Action> void check_kernel(Action action, bool is_declaration = true) {
        if (measure_declarations && is_declaration) {
            auto start = std::clock();
            action();
            auto finish = std::clock();
            if (start != std::clock_t(-1) && finish >= start) {
                auto ticks = finish - start;
                declaration_times.push_back({lines, ticks});
                declaration_cpu_ticks += ticks;
                kernel_cpu_ticks += ticks;
            }
            return;
        }
        if (!measure_phases) {
            action();
            return;
        }
        CpuTimer timer{kernel_cpu_ticks};
        action();
    }
    static constexpr std::pair<std::string_view, DeclKind> declaration_tags[] = {
        {"axiom", DeclKind::Axiom}, {"def", DeclKind::Def}, {"thm", DeclKind::Thm}, {"opaque", DeclKind::Opaque}
    };

    Json j;
    bool header_seen = false;
    bool renovated = false;
    std::vector<Id> names = {0};
    std::unordered_map<std::string, Id> intern_names;

    static Id index(Id id, size_t size, const char* message) {
        Json::require(id < size, message);
        return id;
    }
    Id expr_id(Id node) const { return index(j.number(node), kernel.terms.size(), "unknown expression index"); }
    Id level_id(Id node) const { return index(j.number(node), kernel.levels.size(), "unknown level index"); }
    Id name_id(Id node) const { return names[index(j.number(node), names.size(), "unknown name index")]; }
    static void next(Id id, size_t size) {
        if (id < size) throw Invalid("duplicate index");
        if (id != size) throw Decline("nonconsecutive indices");
    }
    void header() {
        j.fields(0, {"meta"});
        Id m = j.field(0, "meta");
        j.fields(m, {"exporter", "format", "lean"});
        Id exporter = j.field(m, "exporter");
        Id lean = j.field(m, "lean");
        Id format = j.field(m, "format");
        j.fields(exporter, {"name", "version"});
        j.fields(lean, {"version", "githash"});
        j.fields(format, {"version"});
        j.string(j.field(exporter, "name"));
        j.string(j.field(exporter, "version"));
        j.string(j.field(lean, "version"));
        j.string(j.field(lean, "githash"));
        auto version = j.string(j.field(format, "version"));
        if (version != "3.1.0" && version != "3.2.0") throw Decline("unsupported export version");
        renovated = version == "3.2.0";
    }
    void name_record(Id id) {
        next(j.number(id), names.size());
        Id record = j.find(0, "str");
        bool str = record != 0;
        j.fields(0, {"in", str ? "str" : "num"});
        if (!str) record = j.field(0, "num");
        j.fields(record, {"pre", str ? "str" : "i"});
        Id parent = name_id(j.field(record, "pre"));
        add_name(parent, str, str ? j.string(j.field(record, "str")) : j.digits(j.field(record, "i")));
    }
    void add_name(Id parent, bool str, std::string_view label) {
        std::string key = std::to_string(parent);
        key += str ? 's' : 'n';
        key += label;
        auto [it, unused] = intern_names.try_emplace(std::move(key), static_cast<Id>(names.size()));
        names.push_back(it->second);
        if (parent == 0 && str) {
            if (label == "outParam") kernel.out_param = it->second;
            if (label == "semiOutParam") kernel.semi_out_param = it->second;
            if (label == "optParam") kernel.opt_param = it->second;
            if (label == "autoParam") kernel.auto_param = it->second;
            if (label == "Nat") kernel.nat_name = it->second;
            if (label == "Bool") kernel.bool_name = it->second;
            if (label == "Eq") kernel.eq_name = it->second;
            if (label == "Quot") kernel.quot_names[0] = it->second;
        }
        if (parent == kernel.nat_name && str) {
            if (label == "zero") kernel.nat_zero = it->second;
            if (label == "succ") kernel.nat_succ = it->second;
            if (label == "add") kernel.nat_add = it->second;
            if (label == "mul") kernel.nat_mul = it->second;
            if (label == "pow") kernel.nat_pow = it->second;
            if (label == "pred") kernel.nat_pred = it->second;
            if (label == "brecOn") kernel.nat_brec_on = it->second;
            if (label == "sub") kernel.nat_sub = it->second;
            if (label == "shiftLeft") kernel.nat_shift_left = it->second;
            if (label == "shiftRight") kernel.nat_shift_right = it->second;
            if (label == "div") kernel.nat_div = it->second;
            if (label == "modCore") kernel.nat_mod_core = it->second;
            if (label == "beq") kernel.nat_beq = it->second;
            if (label == "ble") kernel.nat_ble = it->second;
        }
        if (str && label == "go") {
            if (parent == kernel.nat_div) kernel.nat_div_go = it->second;
            if (parent == kernel.nat_mod_core) kernel.nat_mod_go = it->second;
        }
        if (parent == kernel.bool_name && str) {
            if (label == "false") kernel.bool_false = it->second;
            if (label == "true") kernel.bool_true = it->second;
        }
        if (parent == kernel.eq_name && str && label == "refl")
            kernel.eq_refl = it->second;
        if (parent == kernel.quot_names[0] && str) {
            if (label == "mk") kernel.quot_names[1] = it->second;
            if (label == "lift") kernel.quot_names[2] = it->second;
            if (label == "ind") kernel.quot_names[3] = it->second;
        }
        if (str) literal_name(parent, label, it->second);
    }
    void literal_name(Id parent, std::string_view label, Id id) {
        using enum Kernel::LiteralName;
        auto& names = kernel.literal_names;
        if (parent == 0) {
            if (label == "Array") names[ArrayName] = id;
            if (label == "ByteArray") names[ByteArrayName] = id;
            if (label == "Char") names[CharName] = id;
            if (label == "List") names[ListName] = id;
            if (label == "String") names[StringName] = id;
            if (label == "UInt8") names[UInt8Name] = id;
        } else if (parent == names[ByteArrayName]) {
            if (label == "mk") names[ByteArrayMk] = id;
            if (label == "IsValidUTF8") names[IsValidUtf8] = id;
        } else if (parent == names[ArrayName] && label == "mk") {
            names[ArrayMk] = id;
        } else if (parent == names[UInt8Name] && label == "ofNat") {
            names[UInt8OfNat] = id;
        } else if (parent == names[IsValidUtf8] && label == "intro") {
            names[IsValidUtf8Intro] = id;
        } else if (parent == names[ListName]) {
            if (label == "nil") names[ListNil] = id;
            if (label == "cons") names[ListCons] = id;
            if (label == "utf8Encode") names[Utf8Encode] = id;
        } else if (parent == names[StringName] && label == "ofByteArray") {
            names[StringMk] = id;
        }
    }
    void universe(Id id) {
        next(j.number(id), kernel.levels.size());
        if (Id node = j.find(0, "succ")) {
            j.fields(0, {"il", "succ"});
            kernel.load_level(LevelKind::Succ, level_id(node));
            return;
        }
        if (Id node = j.find(0, "param")) {
            j.fields(0, {"il", "param"});
            kernel.load_level(LevelKind::Param, name_id(node));
            return;
        }
        bool max = j.find(0, "max") != 0;
        std::string_view tag = max ? "max" : "imax";
        j.fields(0, {"il", tag});
        Id array = j.field(0, tag);
        Json::require(j.kind(array) == Json::Kind::Array && j.length(array) == 2, "invalid level operands");
        Id lhs = level_id(array + 1);
        Id rhs = level_id(j.end(array + 1));
        kernel.load_level(max ? LevelKind::Max : LevelKind::IMax, lhs, rhs);
    }
    Id universe_args(Id array) {
        auto start = static_cast<Id>(kernel.arguments.size());
        j.array(array, [&](Id node) { kernel.arguments.push_back(level_id(node)); });
        return start;
    }
    void binder(Id data, Op op) {
        j.fields(data, {"name", "type", "body", "binderInfo"});
        name_id(j.field(data, "name"));
        auto info = j.string(j.field(data, "binderInfo"));
        Json::require(info == "default" || info == "implicit" || info == "strictImplicit" || info == "instImplicit",
                      "unknown binder info");
        kernel.make(op, expr_id(j.field(data, "type")), expr_id(j.field(data, "body")));
    }
    void expression(Id id) {
        next(j.number(id), kernel.terms.size());
        Json::require(j.length(0) == 2, "unexpected expression fields");
        if (Id e = j.find(0, "bvar")) { kernel.make(Op::Bound, j.number(e)); return; }
        if (Id e = j.find(0, "sort")) { kernel.make(Op::Sort, level_id(e)); return; }
        if (Id e = j.find(0, "app")) {
            j.fields(e, {"fn", "arg"});
            kernel.make(Op::App, expr_id(j.field(e, "fn")), expr_id(j.field(e, "arg")));
            return;
        }
        if (Id e = j.find(0, "const")) {
            j.fields(e, {"name", "us"});
            Id us = j.field(e, "us");
            kernel.make(Op::Const, name_id(j.field(e, "name")), universe_args(us), j.length(us));
            return;
        }
        if (Id e = j.find(0, "lam")) return binder(e, Op::Lam);
        if (Id e = j.find(0, "forallE")) return binder(e, Op::Pi);
        if (Id e = j.find(0, "letE")) {
            j.fields(e, {"name", "type", "value", "body", "nondep"});
            name_id(j.field(e, "name"));
            j.boolean(j.field(e, "nondep"));
            kernel.make(Op::Let, expr_id(j.field(e, "type")), expr_id(j.field(e, "value")), expr_id(j.field(e, "body")));
            return;
        }
        if (Id e = j.find(0, "proj")) {
            j.fields(e, {"typeName", "idx", "struct"});
            kernel.make(Op::Proj, name_id(j.field(e, "typeName")), j.number(j.field(e, "idx")),
                        expr_id(j.field(e, "struct")));
            return;
        }
        if (Id e = j.find(0, "natVal")) {
            auto digits = j.string(e);
            Json::require(!digits.empty() && (digits.size() == 1 || digits.front() != '0') &&
                          digits.find_first_not_of("0123456789") == digits.npos, "invalid natural literal");
            kernel.natural(digits);
            return;
        }
        if (Id e = j.find(0, "mdata")) {
            j.fields(e, {"expr", "data"});
            Id data = j.field(e, "data");
            Json::require(j.kind(data) == Json::Kind::Object, "expected a metadata object");
            for (Id k = data + 1; k < j.end(data); k = j.end(k + 1)) j.string(k + 1);
            auto term = kernel.terms[expr_id(j.field(e, "expr"))];
            kernel.make(term.op, term.a, term.b, term.c);
            return;
        }
        if (Id e = j.find(0, "strVal")) {
            kernel.literal(Op::String, std::string(j.string(e)));
            return;
        }
        if (Id e = j.find(0, "byteArrayVal")) {
            auto hex = j.string(e);
            Json::require(hex.size() % 2 == 0 && hex.find_first_not_of("0123456789abcdef") == hex.npos,
                          "invalid byte array hexadecimal literal");
            auto digit = [](char value) { return value >= 'a' ? value - 'a' + 10 : value - '0'; };
            std::string bytes;
            bytes.reserve(hex.size() / 2);
            for (size_t i = 0; i < hex.size(); i += 2)
                bytes.push_back(static_cast<char>((digit(hex[i]) << 4) | digit(hex[i + 1])));
            kernel.literal(Op::Bytes, std::move(bytes));
            return;
        }
        throw Decline("unknown expression record");
    }
    Decl signature(DeclKind kind, Id data) {
        Decl d{kind, name_id(j.field(data, "name")), expr_id(j.field(data, "type")), missing, {}};
        j.array(j.field(data, "levelParams"), [&](Id item) { d.params.push_back(name_id(item)); });
        return d;
    }
    void declaration(DeclKind kind, Id data, bool load_only) {
        switch (kind) {
        case DeclKind::Axiom: j.fields(data, {"name", "levelParams", "type", "isUnsafe"}); break;
        case DeclKind::Def: j.fields(data, {"name", "levelParams", "type", "value", "all", "safety", "hints"}); break;
        case DeclKind::Thm: j.fields(data, {"name", "levelParams", "type", "value", "all"}); break;
        case DeclKind::Opaque: j.fields(data, {"name", "levelParams", "type", "value", "all", "isUnsafe"}); break;
        }
        Decl d = signature(kind, data);
        if (kind != DeclKind::Axiom) {
            d.value = expr_id(j.field(data, "value"));
            // Hygienic copies can retain the original compiler group. Validate
            // name references without using this list to admit declarations.
            j.array(j.field(data, "all"), [&](Id member) { static_cast<void>(name_id(member)); });
        }
        if (kind == DeclKind::Def) {
            if (j.string(j.field(data, "safety")) != "safe") throw Decline("unsafe or partial definition");
            Id hints = j.field(data, "hints");
            if (j.kind(hints) == Json::Kind::Object) {
                j.fields(hints, {"regular"});
                auto digits = j.digits(j.field(hints, "regular"));
                auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), d.unfold_height);
                if (parsed.ec == std::errc::result_out_of_range) d.unfold_height = missing;
            } else {
                auto hint = j.string(hints);
                Json::require(hint == "abbrev" || hint == "opaque", "unknown reducibility hint");
                d.hint = hint == "abbrev" ? ReducibilityHint::Abbreviation : ReducibilityHint::Opaque;
            }
        }
        if (kind == DeclKind::Axiom || kind == DeclKind::Opaque)
            if (j.boolean(j.field(data, "isUnsafe"))) throw Decline("unsafe declaration");
        ++declarations;
        if (lines == diagnose_line) {
            diagnose(d.name, [&](bool grouped) {
                return kernel.replay(d, grouped, diagnose_proof_types, diagnose_proof_fields, diagnose_early_proofs,
                                     diagnose_binary_inputs, diagnose_work);
            });
            throw DiagnosticComplete{};
        }
        if (load_only) return;
        if (!diagnose_on_decline) {
            check_kernel([&] { kernel.check(std::move(d)); });
            return;
        }
        try {
            check_kernel([&] { kernel.check(d); });
        } catch (const Decline&) {
            if (!kernel.scoped_retry_failure.empty())
                std::cerr << "scoped_retry " << kernel.scoped_retry_failure << '\n';
            diagnose(d.name, [&](bool grouped) {
                return kernel.replay(d, grouped, diagnose_proof_types, diagnose_proof_fields, diagnose_early_proofs,
                                     diagnose_binary_inputs, diagnose_work);
            });
            throw;
        }
    }
    template<class Run> void diagnose(Id name, Run run) {
        kernel.early_typed_proofs |= diagnose_early_typed_proofs;
        kernel.compare_suspended_spines |= diagnose_spine_closures;
        kernel.bounded_spine_search |= diagnose_bounded_spines;
        kernel.typed_spine_proofs |= diagnose_typed_spine_proofs;
        kernel.stable_eta_contexts |= diagnose_stable_eta_contexts;
        kernel.trace_eq_comparisons |= diagnose_eq_trace;
        kernel.compare_spine_levels |= diagnose_spine_levels;
        kernel.compare_spine_levels &= !diagnose_structural_spine_levels;
        if (diagnose_associative_terms || diagnose_recent_terms) kernel.temporary_cache_ways = 8;
        if (diagnose_term_cache_ways) kernel.temporary_cache_ways = diagnose_term_cache_ways;
        if (diagnose_substitution_cache_ways) kernel.substitution_cache_ways = diagnose_substitution_cache_ways;
        kernel.keep_recent_temporary |= diagnose_recent_terms;
        kernel.hold_predicate_projections |= diagnose_hold_predicates;
        kernel.hold_blocked_arithmetic |= diagnose_held_arithmetic;
        kernel.hold_large_nat_iterations |= diagnose_held_iterations;
        kernel.bounded_spine_search &= !diagnose_unbounded_spines;
        kernel.reverse_type_comparison |= diagnose_reverse_types;
        kernel.share_comparison_binders |= diagnose_shared_binders;
        kernel.bidirectional_binders |= diagnose_bidirectional_binders;
        kernel.proof_aware_k |= diagnose_proof_aware_k;
        kernel.iterative_whnf_spines |= diagnose_iterative_whnf_spines;
        kernel.iterative_application |= diagnose_iterative_application;
        kernel.iterative_binders |= diagnose_iterative_binders;
        kernel.iterative_open |= diagnose_iterative_open;
        kernel.resume_deep_comparisons |= diagnose_resume_deep_comparisons;
        kernel.memoize_close |= diagnose_close_cache;
        kernel.long_nat_chains |= diagnose_long_nat_chains;
        kernel.lazy_nat_successor |= diagnose_lazy_nat_successor;
        kernel.defer_closed_whnf |= diagnose_deferred_whnf;
        kernel.defer_scoped_whnf |= diagnose_scoped_whnf;
        kernel.extended_lazy_delta |= diagnose_extended_lazy_delta;
        kernel.ranked_lazy_delta |= diagnose_ranked_lazy_delta;
        std::vector<std::string_view> keys(names.size());
        for (const auto& [key, id] : intern_names) keys[id] = key;
        auto display = [&](Id id) {
            std::vector<std::string_view> parts;
            while (id != 0) {
                auto key = keys[id];
                auto split = key.find_first_of("sn");
                parts.push_back(key.substr(split + 1));
                std::from_chars(key.data(), key.data() + split, id);
            }
            std::string result;
            for (auto it = parts.rbegin(); it != parts.rend(); ++it) {
                if (!result.empty()) result += '.';
                result += *it;
            }
            return result;
        };
        constexpr auto& work = Kernel::work_names;
        constexpr std::array cache{"open", "specialization", "whnf", "defeq", "infer", "batch_open", "temporary", "close"};
        std::cout << "diagnostic_only line=" << lines << " declaration=" << std::quoted(display(name)) << '\n';
        if (diagnose_conversion_matrix) {
            struct Trial {
                std::string_view name;
                bool bounded, levels, eta_cache, iterative, typed_proofs, lazy_delta;
            };
            constexpr Trial trials[] = {
                {"bounded", true, true, true, false, false, false},
                {"unbounded", false, true, true, false, false, false},
                {"unbounded-no-eta-cache", false, true, false, false, false, false},
                {"unbounded-iterative", false, true, true, true, false, false},
                {"unbounded-proof-domains", false, true, true, false, true, false},
                {"unbounded-lazy-delta", false, true, true, false, false, true},
            };
            for (const auto& trial : trials) {
                kernel.bounded_spine_search = trial.bounded;
                kernel.cache_level_checks = trial.levels;
                kernel.cache_eta_context_failures = trial.eta_cache;
                kernel.iterative_application = trial.iterative;
                kernel.iterative_binders = trial.iterative;
                kernel.typed_spine_proofs = trial.typed_proofs;
                kernel.extended_lazy_delta = trial.lazy_delta;
                for (bool grouped : {true, false}) {
                    std::clock_t elapsed = 0;
                    auto report = [&] {
                        CpuTimer timer{elapsed};
                        return run(grouped);
                    }();
                    std::cout << "trial=" << trial.name << " beta=" << (grouped ? "grouped" : "sequential")
                              << " result=" << std::quoted(report.outcome)
                              << " cpu_seconds=" << static_cast<double>(elapsed) / CLOCKS_PER_SEC;
                    for (size_t i = 0; i < work.size(); ++i)
                        std::cout << ' ' << work[i] << '=' << report.work[i];
                    std::cout << '\n';
                }
            }
            return;
        }
        for (bool grouped : {true, false}) {
            std::clock_t replay_cpu_ticks = 0;
            auto report = [&] {
                CpuTimer timer{replay_cpu_ticks};
                return run(grouped);
            }();
            std::cout << "strategy=" << (grouped ? "grouped_beta" : "sequential_beta")
                      << " outcome=" << std::quoted(report.outcome) << " deepest=" << report.deepest
                      << " deepest_work=" << work[static_cast<size_t>(report.deepest_work)]
                      << " cpu_seconds=" << static_cast<double>(replay_cpu_ticks) / CLOCKS_PER_SEC << '\n';
            for (size_t i = 0; i < work.size(); ++i)
                std::cout << "work " << work[i] << '=' << report.work[i] << '\n';
            for (size_t i = 0; i < cache.size(); ++i)
                std::cout << "cache " << cache[i] << " hit=" << report.cache[i].hit
                          << " cold=" << report.cache[i].cold << " collision=" << report.cache[i].collision << '\n';
            std::vector<std::pair<uint64_t, Id>> top;
            uint64_t unfolds = 0;
            for (const auto& [name, count] : report.delta) {
                top.emplace_back(count, name);
                unfolds += count;
            }
            std::sort(top.begin(), top.end(), std::greater{});
            std::cout << "reductions delta=" << unfolds << " distinct_delta_slots=" << report.delta_slots.size()
                      << " beta=" << report.beta << " iota_or_quot=" << report.iota
                      << " zeta=" << report.zeta << " projections=" << report.projections
                      << " failed_equality_hits=" << report.failed_equality_hits
                      << " failed_comparisons=" << report.comparisons_failed
                      << " eta_proofs_skipped=" << report.eta_proofs_skipped
                      << " early_proofs=" << report.early_proofs
                      << " typed_spine_proofs=" << report.typed_spine_proofs
                      << " beta_closures=" << report.beta_closures << '\n';
            for (size_t i = 0; i < std::min(size_t{8}, top.size()); ++i)
                std::cout << "delta count=" << top[i].first << " definition=" << std::quoted(display(top[i].second)) << '\n';
            auto show_shape = [&](std::string_view label, std::string_view shape) {
                if (shape.empty()) return;
                std::cout << label << '=';
                while (!shape.empty()) {
                    auto at = shape.find('@');
                    std::cout << shape.substr(0, at);
                    if (at == shape.npos) break;
                    shape.remove_prefix(at + 1);
                    Id id = 0;
                    auto parsed = std::from_chars(shape.data(), shape.data() + shape.size(), id);
                    std::cout << '@' << display(id);
                    shape.remove_prefix(parsed.ptr - shape.data());
                }
                std::cout << '\n';
            };
            show_shape("inferred", report.inferred_shape);
            show_shape("expected", report.expected_shape);
            show_shape("first_difference_inferred", report.first_difference_left);
            show_shape("first_difference_expected", report.first_difference_right);
            show_shape("reduced_difference_inferred", report.reduced_difference_left);
            show_shape("reduced_difference_expected", report.reduced_difference_right);
            show_shape("wide_universe_graph", report.wide_universe_graph);
            show_shape("deepest_whnf", report.deepest_whnf_term);
            show_shape("deepest_infer", report.deepest_infer_term);
            auto show_eq_trace = [&](std::string_view label, const Kernel::Profile::EqTrace& trace) {
                if (trace.outcome.empty()) return;
                std::cout << "eq_trace=" << label << " depth=" << trace.depth << " delta=" << trace.delta
                          << " proofs=" << trace.proofs << " outcome=" << trace.outcome << '\n';
                auto show_cost = [&](std::string_view part, const Kernel::Profile::EqTrace::Cost& cost) {
                    std::cout << "eq_work " << part << " work=" << cost.work << " delta=" << cost.delta
                              << " open=" << cost.open << " batch=" << cost.batch << " proof=" << cost.proof
                              << " calls=" << cost.calls << " matched=" << cost.matched << '\n';
                };
                show_cost("total", trace.total);
                constexpr std::array parts{"type", "left", "right"};
                for (size_t i = 0; i < parts.size(); ++i) show_cost(parts[i], trace.arguments[i]);
                show_shape("eq_graph", trace.graph);
            };
            show_eq_trace("first", report.first_eq);
            show_eq_trace("busiest", report.busiest_eq);
            if (report.outcome != "accept") {
                size_t limit = report.inferred_shape.empty() ? 12 : report.recent_failures.size();
                size_t kept = std::min(report.failures, limit);
                for (size_t i = report.failures - kept; i < report.failures; ++i) {
                    const auto& row = report.recent_failures[i % report.recent_failures.size()];
                    std::cout << "comparison " << std::quoted(row.rule) << " depth=" << row.depth << '\n';
                    show_shape("left", row.left);
                    show_shape("right", row.right);
                }
            }
        }
    }
    bool flag(Id record, std::string_view key) const { return j.boolean(j.field(record, key)); }
    Id count(Id record, std::string_view key) const { return j.number(j.field(record, key)); }
    std::vector<Id> name_list(Id record, std::string_view key) {
        std::vector<Id> out;
        j.array(j.field(record, key), [&](Id i) { out.push_back(name_id(i)); });
        return out;
    }
    void inductive(Id data) {
        if (!renovated && !check_legacy_inductives) throw Decline("legacy inductive encoding");
        j.fields(data, {"types", "ctors", "recs"});
        std::vector<Inductive> groups;
        std::vector<Id> owners, owner_records;
        std::vector<std::vector<Id>> constructor_names;
        std::unordered_map<Id, size_t> by_owner, by_rec;
        Id nested_count = 0;
        size_t minors = 0;
        j.array(j.field(data, "types"), [&](Id type) {
            if (renovated)
                j.fields(type, {"name", "levelParams", "type", "numParams", "numIndices", "all", "ctors",
                                "numNested", "isRec", "isUnsafe", "isImpredicative", "isK", "hasProjections",
                                "hasEta", "hasLargeElim"});
            else {
                j.fields(type, {"name", "levelParams", "type", "numParams", "numIndices", "all", "ctors",
                                "numNested", "isRec", "isUnsafe", "isReflexive"});
                static_cast<void>(flag(type, "isReflexive"));
            }
            if (flag(type, "isUnsafe")) throw Decline("unsafe inductive block");
            Id nested = count(type, "numNested");
            if (groups.empty()) nested_count = nested;
            Json::require(nested == nested_count, "inconsistent nested family count");
            if (nested > 64) throw Decline("large nested inductive block");
            auto d = signature(DeclKind::Axiom, type);
            auto rec_name = intern_names.find(std::to_string(d.name) + "srec");
            Json::require(rec_name != intern_names.end(), "missing recursor name");
            Json::require(by_owner.emplace(d.name, groups.size()).second &&
                          by_rec.emplace(rec_name->second, groups.size()).second, "duplicate inductive name");
            owners.push_back(d.name);
            owner_records.push_back(type);
            constructor_names.push_back(name_list(type, "ctors"));
            minors += constructor_names.back().size();
            groups.push_back({std::move(d), Decl{DeclKind::Axiom, missing, missing, missing, {}}, {}, {},
                              count(type, "numParams"), count(type, "numIndices"), renovated && flag(type, "isImpredicative"),
                              renovated && flag(type, "hasLargeElim"), flag(type, "isRec"), renovated && flag(type, "hasProjections"),
                              renovated && flag(type, "hasEta"), renovated && flag(type, "isK"), missing, !renovated});
        });
        for (Id record : owner_records)
            Json::require(name_list(record, "all") == owners, "wrong inductive owner list");
        std::unordered_map<Id, size_t> auxiliary_by_name;
        std::vector<AuxiliaryRecursor> auxiliaries(nested_count,
            {Decl{DeclKind::Axiom, missing, missing, missing, {}}, {}, 0, 0, 0});
        for (Id i = 0; i < nested_count; ++i) {
            auto candidate = intern_names.find(std::to_string(owners.front()) + "srec_" + std::to_string(i + 1));
            Json::require(candidate != intern_names.end(), "missing auxiliary recursor name");
            auxiliary_by_name.emplace(candidate->second, i);
        }
        j.array(j.field(data, "ctors"), [&](Id node) {
            j.fields(node, {"name", "levelParams", "type", "induct", "cidx", "numParams", "numFields", "isUnsafe"});
            if (flag(node, "isUnsafe")) throw Decline("unsafe constructor");
            auto owner = by_owner.find(name_id(j.field(node, "induct")));
            Json::require(owner != by_owner.end(), "unknown constructor owner");
            auto& group = groups[owner->second];
            const auto& constructors = constructor_names[owner->second];
            auto d = signature(DeclKind::Axiom, node);
            size_t i = group.constructors.size();
            Json::require(i < constructors.size() && count(node, "cidx") == i && d.name == constructors[i] &&
                          count(node, "numParams") == group.parameters, "wrong constructor signature metadata");
            group.constructors.push_back({std::move(d), count(node, "numFields")});
        });
        j.array(j.field(data, "recs"), [&](Id rec) {
            j.fields(rec, {"name", "levelParams", "type", "all", "numParams", "numIndices", "numMotives",
                           "numMinors", "rules", "k", "isUnsafe"});
            if (flag(rec, "isUnsafe")) throw Decline("unsafe recursor");
            auto d = signature(DeclKind::Axiom, rec);
            auto owner = by_rec.find(d.name);
            Json::require(name_list(rec, "all") == owners && count(rec, "numMotives") == owners.size() + nested_count,
                          "wrong recursor owner list or motive count");
            std::vector<Rule> rules;
            j.array(j.field(rec, "rules"), [&](Id node) {
                j.fields(node, {"ctor", "nfields", "rhs"});
                rules.push_back({name_id(j.field(node, "ctor")), count(node, "nfields"), expr_id(j.field(node, "rhs")), missing, {}});
            });
            if (owner != by_rec.end()) {
                auto& group = groups[owner->second];
                if (!renovated) {
                    group.k = flag(rec, "k");
                    group.large_elim = d.params.size() == group.type.params.size() + 1;
                }
                Json::require(group.recursor.name == missing && count(rec, "numParams") == group.parameters &&
                              count(rec, "numIndices") == group.indices && flag(rec, "k") == group.k &&
                              (nested_count ? count(rec, "numMinors") >= minors : count(rec, "numMinors") == minors),
                              "duplicate recursor or wrong arity");
                group.recursor = std::move(d);
                group.rules = std::move(rules);
                group.exported_minors = count(rec, "numMinors");
            } else {
                auto found = auxiliary_by_name.find(d.name);
                Json::require(found != auxiliary_by_name.end(), "unrecognized recursor");
                auto& member = auxiliaries[found->second];
                Json::require(member.decl.name == missing && count(rec, "numParams") == groups.front().parameters &&
                              !flag(rec, "k"), "duplicate or malformed auxiliary recursor");
                member = {std::move(d), std::move(rules), count(rec, "numIndices"), count(rec, "numMinors"),
                          count(rec, "numMotives")};
            }
        });
        for (size_t i = 0; i < groups.size(); ++i)
            Json::require(groups[i].constructors.size() == constructor_names[i].size() &&
                          groups[i].recursor.name != missing, "incomplete inductive block");
        for (const auto& member : auxiliaries)
            Json::require(member.decl.name != missing, "missing auxiliary recursor");
        if (lines == diagnose_line && !groups.empty()) {
            diagnose(groups.front().type.name, [&](bool grouped) {
                return kernel.replay_inductive(groups, auxiliaries, grouped, diagnose_proof_types, diagnose_proof_fields,
                                               diagnose_early_proofs, diagnose_work);
            });
            throw DiagnosticComplete{};
        }
        check_kernel([&] { kernel.check_inductive(std::move(groups), std::move(auxiliaries)); });
    }
    void quotient(Id data) {
        if (!renovated && !check_legacy_inductives) throw Decline("legacy quotient encoding");
        j.fields(data, {"name", "levelParams", "type", "kind"});
        auto kind = j.string(j.field(data, "kind"));
        QuotKind tag;
        if (kind == "type") tag = QuotKind::Type;
        else if (kind == "ctor") tag = QuotKind::Mk;
        else if (kind == "lift") tag = QuotKind::Lift;
        else if (kind == "ind") tag = QuotKind::Ind;
        else throw Invalid("unknown quotient primitive");
        auto d = signature(DeclKind::Axiom, data);
        check_kernel([&] { kernel.check_quotient(std::move(d), tag, !renovated); });
    }

    static bool take(std::string_view& tail, std::string_view prefix) {
        if (!tail.starts_with(prefix)) return false;
        tail.remove_prefix(prefix.size());
        return true;
    }
    static inline bool natural(std::string_view& tail, Id& out) {
        // The generic reader handles longer numbers, including overflow and
        // arbitrary precision numeric name components. Never read past a line.
        if constexpr (std::endian::native == std::endian::little) {
            if (tail.size() >= 8) {
                uint64_t bytes;
                std::memcpy(&bytes, tail.data(), sizeof(bytes));
                // The first non-digit has its high bit set in at least one
                // operand. Lower digit lanes cause neither carries nor borrows.
                auto bad = (bytes | (bytes - 0x3030303030303030ull) |
                            (bytes + 0x4646464646464646ull)) & 0x8080808080808080ull;
                unsigned count = std::countr_zero(bad) / 8;
                if (!count || (count > 1 && tail.front() == '0')) return false;
                auto parts = (bytes & 0x0f0f0f0f0f0f0f0full) << (8 * (8 - count));
                parts = (parts * 10 + (parts >> 8)) & 0x00ff00ff00ff00ffull;
                parts = (parts * 100 + (parts >> 16)) & 0x0000ffff0000ffffull;
                out = static_cast<Id>(parts * 10000 + (parts >> 32));
                tail.remove_prefix(count);
                if (count == 8 && !tail.empty() && static_cast<unsigned>(tail.front() - '0') < 10) {
                    out = 10 * out + (tail.front() - '0');
                    tail.remove_prefix(1);
                }
                // All callers require punctuation immediately after the number.
                return true;
            }
        }
        if (tail.empty() || tail.front() < '0' || tail.front() > '9') return false;
        unsigned count = 1;
        out = tail.front() - '0';
        while (count < tail.size() && count < 8) {
            unsigned digit = static_cast<unsigned>(tail[count] - '0');
            if (digit > 9) break;
            out = 10 * out + digit;
            ++count;
        }
        if (count > 1 && tail.front() == '0') return false;
        tail.remove_prefix(count);
        return true;
    }
    bool fast_binder(std::string_view tail, Op op, Id id) {
        Id body, name, type;
        if (!(take(tail, R"("default")") || take(tail, R"("implicit")") ||
              take(tail, R"("instImplicit")") || take(tail, R"("strictImplicit")")) ||
            !take(tail, R"(,"body":)") || !natural(tail, body) ||
            !take(tail, R"(,"name":)") || !natural(tail, name) ||
            !take(tail, R"(,"type":)") || !natural(tail, type)) return false;
        if (op == Op::Pi) {
            if (!take(tail, R"(},"ie":)") || !natural(tail, id) || tail != "}") return false;
        } else if (tail != "}}") return false;
        next(id, kernel.terms.size());
        index(name, names.size(), "unknown name index");
        kernel.make(op, index(type, kernel.terms.size(), "unknown expression index"),
                    index(body, kernel.terms.size(), "unknown expression index"));
        return true;
    }
    bool fast_const(std::string_view tail) {
        // No table writes until the entire record and all references match.
        Id name, id, count = 0;
        std::array<Id, 8> levels;
        if (!natural(tail, name) || !take(tail, R"(,"us":[)")) return false;
        if (!tail.starts_with(']')) {
            do {
                if (count == levels.size() || !natural(tail, levels[count])) return false;
                ++count;
            } while (take(tail, ","));
        }
        if (!take(tail, R"(]},"ie":)") || !natural(tail, id) || tail != "}") return false;
        next(id, kernel.terms.size());
        Id canonical = names[index(name, names.size(), "unknown name index")];
        for (Id i = 0; i < count; ++i) index(levels[i], kernel.levels.size(), "unknown level index");
        const auto start = static_cast<Id>(kernel.arguments.size());
        kernel.arguments.insert(kernel.arguments.end(), levels.begin(), levels.begin() + count);
        kernel.make(Op::Const, canonical, start, count);
        return true;
    }
    bool fast_name(std::string_view tail) {
        Id id, parent;
        std::string_view label;
        if (!natural(tail, id)) return false;
        bool str = take(tail, R"(,"str":{"pre":)");
        if (str) {
            if (!natural(tail, parent) || !take(tail, R"(,"str":")") || !tail.ends_with("\"}}")) return false;
            label = tail.substr(0, tail.size() - 3);
            // Escapes and non-ASCII must go through JSON decoding and UTF-8 validation.
            for (unsigned char c : label)
                if (c < 0x20 || c >= 0x80 || c == '\\' || c == '"') return false;
        } else {
            if (!take(tail, R"(,"num":{"i":)")) return false;
            auto digits = tail;
            Id n;
            if (!natural(tail, n)) return false;
            label = digits.substr(0, digits.size() - tail.size());
            if (!take(tail, R"(,"pre":)") || !natural(tail, parent) || tail != "}}") return false;
        }
        next(id, names.size());
        add_name(names[index(parent, names.size(), "unknown name index")], str, label);
        return true;
    }
    bool fast_expr(std::string_view tail) {
        // Only exact, complete encodings take this route. All other key orders
        // and whitespace layouts are processed by the JSON tape.
        Id id, a, b;
        if (take(tail, R"({"app":{"arg":)")) {
#if defined(SCOPECHECK_SIMD_READER)
#if !defined(__SSSE3__)
#error "SCOPECHECK_SIMD_READER requires SSSE3 (-mssse3)"
#endif
            if (!app_fields(tail, b, a, id))
#endif
            {
                if (!natural(tail, b) || !take(tail, R"(,"fn":)") || !natural(tail, a) ||
                    !take(tail, R"(},"ie":)") || !natural(tail, id) || tail != "}") return false;
            }
            next(id, kernel.terms.size());
            index(a, kernel.terms.size(), "unknown function index");
            index(b, kernel.terms.size(), "unknown argument index");
            if (kernel.terms.size() >= missing) throw Decline("expression table limit");
            const auto fn = kernel.terms[a], arg = kernel.terms[b];
            kernel.terms.emplace_back(Op::App, std::max<Id>(fn.loose, arg.loose),
                                      fn.polymorphic || arg.polymorphic, a, b, fn.op == Op::App ? fn.c : a);
        } else if (take(tail, R"({"forallE":{"binderInfo":)")) {
            if (!fast_binder(tail, Op::Pi, 0)) return false;
        } else if (take(tail, R"({"const":{"name":)")) {
            if (!fast_const(tail)) return false;
        } else if (take(tail, R"({"in":)")) {
            if (!fast_name(tail)) return false;
        } else if (take(tail, R"({"bvar":)")) {
            if (!natural(tail, a) || !take(tail, R"(,"ie":)") || !natural(tail, id) || tail != "}") return false;
            next(id, kernel.terms.size());
            kernel.make(Op::Bound, a);
        } else if (take(tail, R"({"ie":)")) {
            if (!natural(tail, id)) return false;
            if (take(tail, R"(,"lam":{"binderInfo":)")) {
                if (!fast_binder(tail, Op::Lam, id)) return false;
            } else {
                if (!take(tail, R"(,"sort":)") || !natural(tail, a) || tail != "}") return false;
                next(id, kernel.terms.size());
                kernel.make(Op::Sort, index(a, kernel.levels.size(), "unknown sort level"));
            }
        } else {
            return false;
        }
        ++fast_records;
        return true;
    }
};

} // namespace arena

int main(int argc, char* argv[]) {
    bool load_only = false, stats = false, line_reader = false, wide_caches = false;
    size_t progress_every = 0;
    bool progress_cpu = false;
    bool progress_work = false;
    unsigned batch_call_bits = 0, batch_call_values = 0;
    std::vector<size_t> phase_checkpoints;
    const char* path = nullptr;
    arena::Export export_file;
    for (int i = 1; i < argc; ++i) try {
        std::string_view arg(argv[i]);
#ifdef SCOPECHECK_ARENA
        if (arg.starts_with("--diagnose-")) throw arena::FixedOptionConflict{};
#endif
        if (arg == "--load-only") load_only = true;
        else if (arg == "--stats") stats = true;
        else if (arg == "--phase-times") export_file.measure_phases = export_file.kernel.measure_conversion_time = true;
        else if (arg == "--declaration-times") export_file.measure_declarations = true;
        else if (arg == "--legacy-inductives") export_file.check_legacy_inductives = true;
        else if (arg == "--open-sites" || arg == "--open-lengths") {
            export_file.kernel.measure_open_lengths |= arg == "--open-lengths";
            export_file.kernel.measure_open_sites = true;
            export_file.kernel.measure_steps = true;
        }
        else if (arg == "--check-attempts") export_file.kernel.measure_check_attempts = true;
        else if (arg == "--application-prefix-stats") export_file.kernel.measure_application_prefixes = true;
        else if (arg.starts_with("--phase-checkpoint=")) {
            auto value = arg.substr(std::string_view("--phase-checkpoint=").size());
            size_t line = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), line);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || line == 0) {
                std::cerr << "expected a positive phase checkpoint line number\n";
                return 3;
            }
            phase_checkpoints.push_back(line);
            export_file.measure_phases = true;
            export_file.kernel.measure_conversion_time = true;
            export_file.kernel.measure_check_attempts = true;
            export_file.kernel.measure_steps = true;
        }
        else if (arg == "--generic-json") export_file.fast_json = false;
        else if (arg == "--full-walk") export_file.kernel.prune_substitution = false;
        else if (arg == "--uncached") export_file.kernel.memoize_inference = false;
        else if (arg == "--remember-closed-input-types") export_file.kernel.remember_closed_input_types = true;
        else if (arg == "--profile-closed-input-types") {
            export_file.kernel.remember_closed_input_types = true;
            export_file.kernel.profile_closed_input_types = true;
        }
        else if (arg == "--no-open-cache") export_file.kernel.memoize_open = false;
        else if (arg == "--close-cache") export_file.kernel.memoize_close = true;
        else if (arg == "--no-universe-cache") export_file.kernel.specialize_universes = false;
        else if (arg == "--no-conversion-cache") export_file.kernel.memoize_conversion = false;
        else if (arg == "--whnf-path-cache") export_file.kernel.memoize_whnf_path = true;
        else if (arg == "--checked-conversion-inference") export_file.kernel.checked_conversion_inference = true;
        else if (arg == "--project-before-beta") export_file.kernel.project_before_beta = true;
        else if (arg == "--cache-eta-context-failures") export_file.kernel.cache_eta_context_failures = true;
        else if (arg == "--stable-eta-contexts") export_file.kernel.stable_eta_contexts = true;
        else if (arg == "--track-eta-dependencies") export_file.kernel.track_eta_dependencies = true;
        else if (arg == "--cache-level-checks") export_file.kernel.cache_level_checks = true;
        else if (arg == "--guard-level-cases") export_file.kernel.guard_level_cases = true;
        else if (arg == "--rust-level-forms") {
#ifdef SCOPECHECK_RUST_UNIVERSES
            export_file.kernel.rust_level_forms = true;
#else
            std::cerr << "this build does not include the Rust universe normalizer\n";
            return 3;
#endif
        }
        else if (arg == "--compare-suspended-spines") export_file.kernel.compare_suspended_spines = true;
        else if (arg == "--bounded-spine-search") export_file.kernel.bounded_spine_search = true;
        else if (arg == "--stop-expired-whnf") export_file.kernel.stop_expired_whnf = true;
        else if (arg == "--soft-spine-limit") {
            export_file.kernel.bounded_spine_search = true;
            export_file.kernel.soft_spine_limit = true;
        }
        else if (arg == "--search-stats") {
            export_file.kernel.measure_search = true;
            export_file.kernel.measure_steps = true;
        }
        else if (arg == "--typed-spine-proofs") export_file.kernel.typed_spine_proofs = true;
        else if (arg == "--reverse-type-comparison") export_file.kernel.reverse_type_comparison = true;
        else if (arg == "--share-comparison-binders") export_file.kernel.share_comparison_binders = true;
        else if (arg == "--bidirectional-binders") export_file.kernel.bidirectional_binders = true;
        else if (arg == "--no-unbounded-spine-retry") export_file.kernel.retry_unbounded_spines = false;
        else if (arg == "--proof-aware-k") export_file.kernel.proof_aware_k = true;
        else if (arg == "--k-major-stats") export_file.kernel.measure_k_major = true;
        else if (arg == "--retry-iterative-declaration") export_file.kernel.retry_iterative_declaration = true;
        else if (arg == "--partial-recursor-eta") export_file.kernel.partial_recursor_eta = true;
        else if (arg == "--eta-function-results") export_file.kernel.eta_function_results = true;
        else if (arg == "--iterative-whnf-spines") export_file.kernel.iterative_whnf_spines = true;
        else if (arg == "--iterative-open") export_file.kernel.iterative_open = true;
        else if (arg == "--iterative-substitution") export_file.kernel.iterative_substitution = true;
        else if (arg == "--scoped-input-typing") export_file.kernel.scoped_input_typing = true;
        else if (arg == "--retry-scoped-input-typing") export_file.kernel.retry_scoped_input_typing = true;
        else if (arg == "--retry-eta-expansion") export_file.kernel.retry_eta_expansion = true;
        else if (arg == "--retry-suspended-spines") export_file.kernel.retry_suspended_spines = true;
        else if (arg == "--reject-disjoint-constructors") export_file.kernel.reject_disjoint_constructors = true;
        else if (arg == "--long-nat-chains") export_file.kernel.long_nat_chains = true;
        else if (arg == "--lazy-nat-successor") export_file.kernel.lazy_nat_successor = true;
        else if (arg == "--defer-closed-whnf") export_file.kernel.defer_closed_whnf = true;
        else if (arg == "--defer-scoped-whnf") export_file.kernel.defer_scoped_whnf = true;
        else if (arg == "--retry-scoped-whnf") export_file.kernel.retry_scoped_whnf = true;
        else if (arg == "--no-native-nat") export_file.kernel.native_naturals = false;
        else if (arg == "--native-big-nat") export_file.kernel.native_big_arithmetic = true;
        else if (arg == "--native-nat-division") export_file.kernel.native_nat_division = true;
        else if (arg == "--retry-binary-inputs") export_file.kernel.retry_binary_inputs = true;
        else if (arg == "--retry-held-arithmetic") export_file.kernel.retry_held_arithmetic = true;
        else if (arg == "--retry-iterative-typing") export_file.kernel.retry_iterative_typing = true;
        else if (arg == "--gmp-nat") {
#ifdef SCOPECHECK_GMP
            export_file.kernel.native_big_arithmetic = true;
            export_file.kernel.native_binary_arithmetic = true;
#else
            std::cerr << "this build of Scopecheck has no GMP support\n";
            return 3;
#endif
        }
        else if (arg == "--no-hold-numeric-head") export_file.kernel.hold_numeric_head = false;
        else if (arg == "--lazy-delta") export_file.kernel.lazy_delta = true;
        else if (arg == "--extended-lazy-delta") export_file.kernel.extended_lazy_delta = true;
        else if (arg == "--retry-extended-lazy-delta") export_file.kernel.retry_extended_lazy_delta = true;
        else if (arg == "--ranked-lazy-delta") export_file.kernel.ranked_lazy_delta = true;
        else if (arg == "--staged-delta") export_file.kernel.staged_delta = true;
        else if (arg == "--iterative-application") export_file.kernel.iterative_application = true;
        else if (arg == "--iterative-binders") export_file.kernel.iterative_binders = true;
        else if (arg == "--wide-caches") wide_caches = true;
        else if (arg == "--cache-failed-equalities") export_file.kernel.cache_failed_equalities = true;
        else if (arg == "--no-wide-retry") export_file.kernel.retry_wide_caches = false;
        else if (arg == "--recursive-proof-types") export_file.kernel.recursive_proof_types = true;
        else if (arg == "--eta-proof-fields") export_file.kernel.eta_proof_fields = true;
        else if (arg == "--prefer-proof-conversion") export_file.kernel.prefer_proof_conversion = true;
        else if (arg == "--prioritize-retries") export_file.kernel.prioritize_retries = true;
        else if (arg == "--recheck-eta-field-types") export_file.kernel.eta_known_sort = false;
        else if (arg == "--early-proof-comparison") export_file.kernel.early_proof_comparison = true;
        else if (arg == "--early-typed-proofs") export_file.kernel.early_typed_proofs = true;
        else if (arg == "--erase-annotations") export_file.kernel.erase_annotations = true;
        else if (arg == "--share-universes") export_file.kernel.share_universe_instantiations = true;
        else if (arg == "--no-share-universes") export_file.kernel.share_universe_instantiations = false;
        else if (arg == "--no-eta-proof-field-retry") export_file.kernel.retry_eta_proof_fields = false;
        else if (arg == "--no-recursive-proof-retry") export_file.kernel.retry_recursive_proof_types = false;
        else if (arg == "--diagnose-proof-types") export_file.diagnose_proof_types = true;
        else if (arg == "--diagnose-proof-fields") export_file.diagnose_proof_fields = true;
        else if (arg == "--diagnose-early-proofs") export_file.diagnose_early_proofs = true;
        else if (arg == "--diagnose-early-typed-proofs") export_file.diagnose_early_typed_proofs = true;
        else if (arg == "--diagnose-spine-closures") export_file.diagnose_spine_closures = true;
        else if (arg == "--diagnose-bounded-spines") export_file.diagnose_bounded_spines = true;
        else if (arg == "--diagnose-typed-spine-proofs") export_file.diagnose_typed_spine_proofs = true;
        else if (arg == "--diagnose-stable-eta-contexts") export_file.diagnose_stable_eta_contexts = true;
        else if (arg == "--diagnose-conversion-matrix") export_file.diagnose_conversion_matrix = true;
        else if (arg == "--diagnose-on-decline") export_file.diagnose_on_decline = true;
        else if (arg == "--diagnose-eq-trace") export_file.diagnose_eq_trace = true;
        else if (arg == "--diagnose-spine-levels") export_file.diagnose_spine_levels = true;
        else if (arg == "--diagnose-structural-spine-levels") export_file.diagnose_structural_spine_levels = true;
        else if (arg == "--diagnose-associative-terms") export_file.diagnose_associative_terms = true;
        else if (arg.starts_with("--diagnose-term-cache-ways=") || arg.starts_with("--diagnose-substitution-cache-ways=")) {
            auto value = arg.substr(arg.find('=') + 1);
            if (value != "1" && value != "2" && value != "4" && value != "8") {
                std::cerr << "expected 1, 2, 4, or 8 cache ways\n";
                return 3;
            }
            auto& ways = arg.starts_with("--diagnose-term-cache-ways=") ? export_file.diagnose_term_cache_ways :
                                                                          export_file.diagnose_substitution_cache_ways;
            ways = value.front() - '0';
        }
        else if (arg == "--diagnose-recent-terms") export_file.diagnose_recent_terms = true;
        else if (arg == "--diagnose-hold-predicate-projections") export_file.diagnose_hold_predicates = true;
        else if (arg == "--diagnose-binary-inputs") export_file.diagnose_binary_inputs = true;
        else if (arg == "--diagnose-held-arithmetic") export_file.diagnose_held_arithmetic = true;
        else if (arg == "--diagnose-held-iterations") export_file.diagnose_held_iterations = true;
        else if (arg == "--diagnose-reverse-types") export_file.diagnose_reverse_types = true;
        else if (arg == "--diagnose-shared-binders") export_file.diagnose_shared_binders = true;
        else if (arg == "--diagnose-bidirectional-binders") export_file.diagnose_bidirectional_binders = true;
        else if (arg == "--diagnose-unbounded-spines") export_file.diagnose_unbounded_spines = true;
        else if (arg == "--diagnose-proof-aware-k") export_file.diagnose_proof_aware_k = true;
        else if (arg == "--diagnose-iterative-whnf-spines") export_file.diagnose_iterative_whnf_spines = true;
        else if (arg == "--diagnose-iterative-application") export_file.diagnose_iterative_application = true;
        else if (arg == "--diagnose-iterative-binders") export_file.diagnose_iterative_binders = true;
        else if (arg == "--diagnose-iterative-open") export_file.diagnose_iterative_open = true;
        else if (arg == "--diagnose-resume-deep-comparisons") export_file.diagnose_resume_deep_comparisons = true;
        else if (arg == "--diagnose-close-cache") export_file.diagnose_close_cache = true;
        else if (arg == "--diagnose-long-nat-chains") export_file.diagnose_long_nat_chains = true;
        else if (arg == "--diagnose-lazy-nat-successor") export_file.diagnose_lazy_nat_successor = true;
        else if (arg == "--diagnose-deferred-whnf") export_file.diagnose_deferred_whnf = true;
        else if (arg == "--diagnose-scoped-whnf") export_file.diagnose_scoped_whnf = true;
        else if (arg == "--diagnose-extended-lazy-delta") export_file.diagnose_extended_lazy_delta = true;
        else if (arg == "--diagnose-ranked-lazy-delta") export_file.diagnose_ranked_lazy_delta = true;
        else if (arg.starts_with("--universe-cache-bits=") || arg.starts_with("--infer-cache-bits=")) {
            auto value = arg.substr(arg.find('=') + 1);
            unsigned bits = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), bits);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || bits < 12 || bits > 16) {
                std::cerr << "expected typing cache bits in [12, 16]\n";
                return 3;
            }
            export_file.kernel.configure_typing_cache(arg.starts_with("--universe-"), bits);
        }
        else if (arg.starts_with("--wide-cache-bits=")) {
            auto value = arg.substr(arg.find('=') + 1);
            unsigned bits = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), bits);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || bits < 16 || bits > 22) {
                std::cerr << "expected wide cache bits in [16, 22]\n";
                return 3;
            }
            export_file.kernel.wide_cache_bits = bits;
        }
        else if (arg.starts_with("--spine-grace=") || arg.starts_with("--spine-work=") ||
                 arg.starts_with("--work-budget=") || arg.starts_with("--diagnose-work=") ||
                 arg.starts_with("--proof-retry-work=") || arg.starts_with("--scoped-retry-work=")) {
            auto value = arg.substr(arg.find('=') + 1);
            unsigned budget = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), budget);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || budget == 0) {
                std::cerr << "expected a positive work budget\n";
                return 3;
            }
            if (arg.starts_with("--diagnose-work=")) export_file.diagnose_work = budget;
            else if (arg.starts_with("--spine-grace=")) {
                if (budget > 4096) {
                    std::cerr << "expected spine grace in [1, 4096]\n";
                    return 3;
                }
                export_file.kernel.spine_grace = budget;
            }
            else if (arg.starts_with("--spine-work=")) {
                export_file.kernel.spine_work = budget;
                export_file.kernel.bounded_spine_search = true;
            }
            else if (arg.starts_with("--proof-retry-work=")) export_file.kernel.proof_retry_budget = budget;
            else if (arg.starts_with("--scoped-retry-work=")) {
                export_file.kernel.scoped_retry_budget = budget;
                export_file.kernel.retry_scoped_whnf = true;
            }
            else export_file.kernel.work_budget = budget;
        }
        else if (arg == "--no-spine-first") export_file.kernel.spine_first = false;
        else if (arg == "--structural-spine-levels") export_file.kernel.compare_spine_levels = false;
        else if (arg == "--sequential-iota") export_file.kernel.batch_iota = false;
        else if (arg == "--sequential-beta") export_file.kernel.batch_beta = false;
        else if (arg == "--beta-closures") export_file.kernel.beta_closures = true;
        else if (arg == "--beta-iota-branch") export_file.kernel.beta_iota_branch = true;
        else if (arg == "--direct-iota") export_file.kernel.direct_iota = true;
        else if (arg == "--fused-beta-substitution") export_file.kernel.fused_beta_substitution = true;
        else if (arg == "--no-beta-retry") export_file.kernel.retry_beta = false;
        else if (arg == "--batch-open-cache") export_file.kernel.memoize_batch_open = true;
        else if (arg == "--batch-visit-stats") {
            export_file.kernel.measure_batch_calls = true;
            export_file.kernel.measure_steps = true;
        }
        else if (arg.starts_with("--batch-call-bits=") || arg.starts_with("--batch-call-values=")) {
            const bool bits = arg.starts_with("--batch-call-bits=");
            auto value = arg.substr(arg.find('=') + 1);
            unsigned n = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), n);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() ||
                (bits ? n < 12 || n > 18 : !n || n > arena::Kernel::batch_call_capacity)) {
                std::cerr << (bits ? "expected 12 to 18 batch call cache bits\n"
                                   : "expected 1 to 12 batch call values\n");
                return 3;
            }
            if (bits) batch_call_bits = n;
            else batch_call_values = n;
        }
        else if (arg.starts_with("--batch-cache-bits=")) {
            auto value = arg.substr(std::string_view("--batch-cache-bits=").size());
            unsigned bits = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), bits);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || bits < 12 || bits > 18) {
                std::cerr << "expected 12 to 18 bits for the batch substitution cache\n";
                return 3;
            }
            export_file.kernel.batch_open_cache_bits = bits;
        }
        else if (arg.starts_with("--batch-open-after=")) {
            auto value = arg.substr(std::string_view("--batch-open-after=").size());
            unsigned threshold = 0;
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), threshold);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size()) {
                std::cerr << "expected a batch substitution cache threshold\n";
                return 3;
            }
            export_file.kernel.batch_open_threshold = threshold;
            export_file.kernel.memoize_batch_open = true;
        }
        else if (arg == "--fused-open-cache") export_file.kernel.memoize_fused_open = true;
        else if (arg == "--trim-batch-open") export_file.kernel.trim_batch_open = true;
        else if (arg == "--batch-infer-application") export_file.kernel.batch_infer_application = true;
        else if (arg == "--batch-binders") export_file.kernel.batch_binders = true;
        else if (arg == "--batch-checked-application") export_file.kernel.batch_checked_application = true;
        else if (arg == "--no-intern-temporary") export_file.kernel.intern_temporary = false;
        else if (arg == "--line-reader") line_reader = true;
        else if (arg.starts_with("--progress-every=")) {
            auto value = arg.substr(std::string_view("--progress-every=").size());
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), progress_every);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || progress_every == 0) {
                std::cerr << "expected a positive progress interval\n";
                return 3;
            }
        }
        else if (arg == "--progress-cpu") progress_cpu = true;
        else if (arg == "--progress-work") {
            progress_cpu = progress_work = true;
            export_file.kernel.measure_steps = true;
        }
        else if (arg.starts_with("--diagnose-line=")) {
            auto value = arg.substr(std::string_view("--diagnose-line=").size());
            auto parsed = std::from_chars(value.data(), value.data() + value.size(), export_file.diagnose_line);
            if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || !export_file.diagnose_line) {
                std::cerr << "expected a positive diagnostic line number\n";
                return 3;
            }
        }
        else if (!path && !arg.starts_with("--")) path = argv[i];
        else {
            std::cerr << "usage: scopecheck [--load-only] [--stats] [--progress-every=N] [--progress-cpu] "
                         "[--progress-work] [--phase-times] "
                         "[--declaration-times] [--open-sites] [--open-lengths] [--legacy-inductives] "
                         "[--check-attempts] [--phase-checkpoint=N] [--application-prefix-stats] "
                         "[--generic-json] [--full-walk] "
                         "[--uncached] [--remember-closed-input-types] [--profile-closed-input-types] "
                         "[--no-open-cache] [--no-universe-cache] "
                         "[--close-cache] [--diagnose-close-cache] "
                         "[--no-conversion-cache] [--whnf-path-cache] "
                         "[--no-native-nat] [--native-big-nat] [--gmp-nat] [--native-nat-division] "
                         "[--retry-binary-inputs] [--retry-held-arithmetic] [--retry-iterative-typing] [--no-hold-numeric-head] "
                         "[--no-spine-first] [--structural-spine-levels] [--lazy-delta] [--extended-lazy-delta] "
                         "[--ranked-lazy-delta] [--staged-delta] "
                         "[--iterative-application] [--iterative-binders] [--wide-caches] [--wide-cache-bits=N] "
                         "[--cache-failed-equalities] [--infer-cache-bits=N] [--universe-cache-bits=N] "
                         "[--checked-conversion-inference] [--project-before-beta] [--cache-eta-context-failures] "
                         "[--stable-eta-contexts] [--track-eta-dependencies] [--diagnose-stable-eta-contexts] "
                         "[--diagnose-conversion-matrix] [--diagnose-on-decline] "
                         "[--cache-level-checks] [--guard-level-cases] [--rust-level-forms] "
                         "[--compare-suspended-spines] [--bounded-spine-search] [--spine-work=N] "
                         "[--typed-spine-proofs] [--diagnose-typed-spine-proofs] "
                         "[--reverse-type-comparison] [--share-comparison-binders] [--bidirectional-binders] "
                         "[--no-unbounded-spine-retry] [--proof-aware-k] [--k-major-stats] "
                         "[--retry-iterative-declaration] [--partial-recursor-eta] [--eta-function-results] "
                         "[--iterative-whnf-spines] [--iterative-open] [--iterative-substitution] "
                         "[--scoped-input-typing] [--retry-scoped-input-typing] [--retry-eta-expansion] "
                         "[--retry-suspended-spines] "
                         "[--diagnose-resume-deep-comparisons] [--reject-disjoint-constructors] "
                         "[--long-nat-chains] [--retry-extended-lazy-delta] "
                         "[--lazy-nat-successor] [--defer-closed-whnf] [--defer-scoped-whnf] [--retry-scoped-whnf] "
                         "[--no-wide-retry] [--recursive-proof-types] [--eta-proof-fields] [--recheck-eta-field-types] "
                         "[--prefer-proof-conversion] [--prioritize-retries] "
                         "[--no-eta-proof-field-retry] [--no-recursive-proof-retry] "
                         "[--sequential-iota] [--sequential-beta] [--beta-closures] [--beta-iota-branch] [--direct-iota] "
                         "[--fused-beta-substitution] [--no-beta-retry] "
                         "[--batch-open-cache] [--batch-open-after=N] [--batch-cache-bits=N] [--batch-visit-stats] "
                         "[--batch-call-bits=N] [--batch-call-values=N] "
                         "[--fused-open-cache] [--trim-batch-open] "
                         "[--batch-infer-application] [--batch-binders] [--batch-checked-application] [--no-intern-temporary] "
                         "[--early-proof-comparison] [--early-typed-proofs] [--erase-annotations] "
                         "[--soft-spine-limit] [--stop-expired-whnf] [--spine-grace=N] [--search-stats] "
                         "[--no-share-universes] [--line-reader] [--diagnose-line=N] "
                         "[--diagnose-proof-types] [--diagnose-proof-fields] [--diagnose-early-proofs] "
                         "[--diagnose-early-typed-proofs] [--diagnose-spine-closures] [--diagnose-bounded-spines] "
                         "[--diagnose-eq-trace] [--diagnose-spine-levels] [--diagnose-structural-spine-levels] "
                         "[--diagnose-associative-terms] [--diagnose-term-cache-ways=N] "
                         "[--diagnose-substitution-cache-ways=N] [--diagnose-recent-terms] "
                         "[--diagnose-hold-predicate-projections] "
                         "[--diagnose-reverse-types] [--diagnose-shared-binders] [--diagnose-bidirectional-binders] "
                         "[--diagnose-unbounded-spines] [--diagnose-proof-aware-k] [--diagnose-iterative-whnf-spines] "
                         "[--diagnose-iterative-application] [--diagnose-iterative-binders] [--diagnose-iterative-open] "
                         "[--diagnose-long-nat-chains] [--diagnose-lazy-nat-successor] [--diagnose-deferred-whnf] "
                         "[--diagnose-scoped-whnf] [--diagnose-extended-lazy-delta] [--diagnose-ranked-lazy-delta] "
                         "[--diagnose-binary-inputs] [--diagnose-held-arithmetic] [--diagnose-held-iterations] "
                         "[--work-budget=N] [--diagnose-work=N] [--proof-retry-work=N] "
                         "[--scoped-retry-work=N] export.ndjson\n";
            return 3;
        }
    }
    catch (const arena::FixedOptionConflict& conflict) {
        std::cerr << argv[i] << ": " << conflict.what() << '\n';
        return 3;
    }
    if (batch_call_values && !batch_call_bits) {
        std::cerr << "--batch-call-values requires --batch-call-bits\n";
        return 3;
    }
    if (batch_call_values) export_file.kernel.batch_call_limit = batch_call_values;
    if (!path) { std::cerr << "expected an export file path\n"; return 3; }
    if (load_only && (export_file.diagnose_line || export_file.diagnose_on_decline)) {
        std::cerr << "diagnosis requires a checked prefix\n";
        return 3;
    }
    std::ifstream input(path, std::ios::binary);
    if (!input) { std::cerr << "could not open the export\n"; return 3; }
    const auto start = std::chrono::steady_clock::now();
    try {
        if (batch_call_bits) export_file.kernel.enable_batch_calls(batch_call_bits);
        if (wide_caches) export_file.kernel.enable_wide_caches();
        auto cpu_start = progress_cpu || export_file.measure_phases || export_file.measure_declarations
                         ? std::clock() : std::clock_t{};
        auto print_phases = [&] {
            auto cpu_end = std::clock();
            if (cpu_start == std::clock_t(-1) || cpu_end == std::clock_t(-1)) {
                std::cerr << "CPU phase timing is unavailable\n";
                return;
            }
            double total = static_cast<double>(cpu_end - cpu_start) / CLOCKS_PER_SEC;
            double kernel = static_cast<double>(export_file.kernel_cpu_ticks) / CLOCKS_PER_SEC;
            double conversion = static_cast<double>(export_file.kernel.conversion_cpu_ticks) / CLOCKS_PER_SEC;
            std::cerr << "cpu_seconds input_and_terms=" << total - kernel
                      << " conversion=" << conversion << " other_kernel=" << kernel - conversion
                      << " total=" << total << '\n';
        };
        std::sort(phase_checkpoints.begin(), phase_checkpoints.end());
        phase_checkpoints.erase(std::unique(phase_checkpoints.begin(), phase_checkpoints.end()), phase_checkpoints.end());
        auto phase_checkpoint = phase_checkpoints.begin();
        size_t next_progress = progress_every;
        arena::read_records(input, [&](std::string_view line) {
            if (line.size() > arena::max_line) throw arena::Decline("line length limit");
            export_file.line(line, load_only);
            if (export_file.lines == next_progress) {
                std::cerr << (load_only ? "parsed_lines=" : "checked_lines=") << export_file.lines
                          << " declarations=" << export_file.declarations;
                if (progress_cpu) {
                    auto cpu_now = std::clock();
                    if (cpu_start != std::clock_t(-1) && cpu_now >= cpu_start)
                        std::cerr << " cpu=" << static_cast<double>(cpu_now - cpu_start) / CLOCKS_PER_SEC;
                    std::cerr << " eta_cutoffs=" << export_file.kernel.eta_cycle_cutoffs
                              << " sequential_retries=" << export_file.kernel.sequential_retries
                              << " reused_temporary=" << export_file.kernel.reused_temporary;
#ifdef __linux__
                    rusage usage{};
                    if (getrusage(RUSAGE_SELF, &usage) == 0) std::cerr << " max_rss_kib=" << usage.ru_maxrss;
#endif
                }
                if (progress_work) {
                    std::cerr << " generated_temporary=" << export_file.kernel.measured_temporary_nodes;
                    for (size_t j = 0; j < arena::Kernel::work_names.size(); ++j)
                        std::cerr << ' ' << arena::Kernel::work_names[j] << '=' << export_file.kernel.measured_steps[j];
                }
                std::cerr << '\n';
                if (progress_work && export_file.kernel.measure_check_attempts) {
                    std::cerr << "check_attempt_checkpoint lines=" << export_file.lines << '\n';
                    export_file.kernel.print_check_attempts(std::cerr);
                }
                next_progress += progress_every;
            }
            if (phase_checkpoint != phase_checkpoints.end() && export_file.lines == *phase_checkpoint) {
                std::cerr << "phase_checkpoint lines=" << export_file.lines
                          << " declarations=" << export_file.declarations << '\n';
                print_phases();
                std::cerr << "checkpoint_work";
                for (size_t j = 0; j < arena::Kernel::work_names.size(); ++j)
                    std::cerr << ' ' << arena::Kernel::work_names[j] << '=' << export_file.kernel.measured_steps[j];
                std::cerr << " reused_temporary=" << export_file.kernel.reused_temporary
                          << " generated_temporary=" << export_file.kernel.measured_temporary_nodes
                          << " eta_cutoffs=" << export_file.kernel.eta_cycle_cutoffs
                          << " sequential_retries=" << export_file.kernel.sequential_retries << '\n';
                export_file.kernel.print_check_attempts(std::cerr);
                ++phase_checkpoint;
            }
        }, line_reader);
        if (!input.eof() || input.bad()) { std::cerr << "read error\n"; return 3; }
        if (export_file.diagnose_line) { std::cerr << "diagnostic line was not a supported declaration\n"; return 2; }
        export_file.finish();
#ifdef SCOPECHECK_NODE_PROFILE
        export_file.kernel.terms.total.print(0);
#endif
        if (export_file.kernel.measure_k_major) {
            const auto& k = export_file.kernel.k_major;
            std::cerr << "k_major calls=" << k.calls << " whnf_work=" << k.whnf_work
                      << " resolved=" << k.resolved << " resolved_work=" << k.resolved_work << '\n';
        }
        if (export_file.measure_phases) print_phases();
        if (export_file.measure_declarations) {
            auto cpu_end = std::clock();
            auto measured = cpu_start != std::clock_t(-1) && cpu_end != std::clock_t(-1) ? cpu_end - cpu_start : 0;
            export_file.print_declaration_times(measured);
        }
        if (export_file.kernel.measure_open_sites) {
            uint64_t attributed = 0;
            std::cerr << "open_work";
            for (size_t i = 0; i < arena::Kernel::open_sites.size(); ++i) {
                auto count = export_file.kernel.measured_open_sites[i];
                attributed += count;
                std::cerr << ' ' << arena::Kernel::open_sites[i] << '=' << count;
            }
            auto total = export_file.kernel.measured_steps[static_cast<size_t>(arena::Kernel::Work::Open)];
            std::cerr << " other=" << total - attributed << " total=" << total << '\n';
        }
        export_file.kernel.print_batch_calls(std::cerr);
        if (export_file.kernel.measure_search) {
            const auto& k = export_file.kernel;
            std::cerr << "search soft=" << k.soft_expirations << " throws=" << k.hard_unwinds
                      << " stopped_whnf=" << k.stopped_whnf
                      << " no_reentry=" << k.no_reentry << " reentry_le_8_64_512_2048_4096=";
            for (auto n : k.reentry_work) std::cerr << n << ' ';
            std::cerr << "let_open=" << k.let_open_work << " beta_open=" << k.beta_open_work << '\n';
            auto report = [](const char* name, const auto& v) {
                std::cerr << name << " hit=" << v.hit << " cold=" << v.cold << " collision=" << v.collision << '\n';
            };
            report("infer_table", k.infer_events);
            report("universe_table", k.specialize_events);
        }
        if (export_file.kernel.measure_open_lengths) {
            const auto& k = export_file.kernel;
            for (unsigned j = 0; j < k.open_lengths.size(); ++j)
                for (unsigned i = 1; i < k.open_lengths[j].size(); ++i) {
                    const auto& bin = k.open_lengths[j][i];
                    std::cerr << "open_length site=" << (j ? "checked_apply" : "binder")
                              << " length=" << i << " calls=" << bin.calls << " visits=" << bin.visits << '\n';
                }
            std::cerr << "checked_cache verified=" << k.checked_verified_hits << " checked=" << k.checked_hits
                      << " misses=" << k.checked_misses << '\n';
        }
        if (export_file.kernel.measure_application_prefixes)
            std::cerr << "application_prefix_checks=" << export_file.kernel.application_prefix_checks
                      << " application_prefix_type_checks=" << export_file.kernel.application_prefix_type_checks
                      << " application_prefix_type_successes=" << export_file.kernel.application_prefix_type_successes << '\n';
        if (export_file.kernel.profile_closed_input_types) {
            const auto& profile = export_file.kernel.closed_input_profile;
            std::cerr << "closed_input_profile unique=" << profile.unique << " repeat_declaration=" << profile.repeat_declaration
                      << " payload_bytes=" << profile.payload_bytes << " unmeasured_payloads=" << profile.unmeasured_payloads
                      << " gap_at_most_32=" << profile.declaration_gaps[0] << " gap_at_most_1024=" << profile.declaration_gaps[1]
                      << " gap_over_1024=" << profile.declaration_gaps[2]
                      << " inclusive_repeat_cpu=" << static_cast<double>(profile.repeat_cpu) / CLOCKS_PER_SEC << '\n';
        }
        if (stats || load_only) {
            auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            std::cerr << "lines=" << export_file.lines << " declarations=" << export_file.declarations
                      << " fast_records=" << export_file.fast_records << " pruned=" << export_file.kernel.pruned
                      << " reused=" << export_file.kernel.reused
                      << " reused_closed_input_types=" << export_file.kernel.reused_closed_input_types
                      << " saved_closed_input_types=" << export_file.kernel.saved_closed_input_types
                      << " temporary_closed_input_types=" << export_file.kernel.temporary_closed_input_types
                      << " reused_open=" << export_file.kernel.reused_open
                      << " reused_close=" << export_file.kernel.reused_close
                      << " reused_universes=" << export_file.kernel.reused_universes
                      << " rust_level_forms=" << export_file.kernel.rustic_level_forms
                      << " reused_conversion=" << export_file.kernel.reused_conversion
                      << " native_nat_steps=" << export_file.kernel.native_nat_steps
                      << " native_big_nat_steps=" << export_file.kernel.native_big_nat_steps
                      << " native_binary_nat_steps=" << export_file.kernel.native_binary_nat_steps
                      << " native_division_steps=" << export_file.kernel.native_division_steps
                      << " binary_input_retries=" << export_file.kernel.binary_input_retries
                      << " div_certificate=" << std::quoted(export_file.kernel.div_certificate)
                      << " mod_certificate=" << std::quoted(export_file.kernel.mod_certificate)
                      << " native_nat_mask=" << export_file.kernel.native_flags()
                      << " congruent_before_unfold=" << export_file.kernel.congruent_before_unfold
                      << " simultaneous_iota=" << export_file.kernel.simultaneous_iota
                      << " direct_iota_steps=" << export_file.kernel.direct_iota_steps
                      << " simultaneous_beta=" << export_file.kernel.simultaneous_beta
                      << " sequential_retries=" << export_file.kernel.sequential_retries
                      << " numeric_head_retries=" << export_file.kernel.numeric_head_retries
                      << " lazy_delta_successes=" << export_file.kernel.lazy_delta_successes
                      << " wide_cache_retries=" << export_file.kernel.wide_cache_retries
                      << " eta_proof_field_retries=" << export_file.kernel.eta_proof_field_retries
                      << " inductive_retries=" << export_file.kernel.inductive_retries
                      << " eta_cycle_cutoffs=" << export_file.kernel.eta_cycle_cutoffs
                      << " fused_projections=" << export_file.kernel.fused_projections
                      << " suspended_spine_successes=" << export_file.kernel.suspended_spine_successes
                      << " spine_search_cutoffs=" << export_file.kernel.spine_search_cutoffs
                      << " proof_aware_k_reductions=" << export_file.kernel.proof_aware_k_reductions
                      << " iterative_declaration_retries=" << export_file.kernel.iterative_declaration_retries
                      << " telescope_fallbacks=" << export_file.kernel.telescope_fallbacks
                      << " deferred_whnf_tasks=" << export_file.kernel.deferred_whnf_tasks
                      << " reused_batch_open=" << export_file.kernel.reused_batch_open
                      << " reused_batch_calls=" << export_file.kernel.reused_batch_calls
                      << " charged_batch_work=" << export_file.kernel.charged_batch_work
                      << " reused_temporary=" << export_file.kernel.reused_temporary
                      << " seconds=" << elapsed << '\n';
        }
        if (export_file.kernel.measure_check_attempts) export_file.kernel.print_check_attempts(std::cerr);
        return load_only ? 2 : 0;
    } catch (const arena::DiagnosticComplete&) {
        export_file.kernel.print_batch_calls(std::cerr);
        return 2;
    } catch (const arena::Invalid& e) {
        std::cerr << path << ':' << export_file.lines << ": " << e.what() << '\n';
        if (export_file.kernel.measure_search)
            std::cerr << "search soft=" << export_file.kernel.soft_expirations
                      << " throws=" << export_file.kernel.hard_unwinds << '\n';
        if (stats && export_file.kernel.native_nat_division)
            std::cerr << "native_division_steps=" << export_file.kernel.native_division_steps
                      << " div_certificate=" << std::quoted(export_file.kernel.div_certificate)
                      << " mod_certificate=" << std::quoted(export_file.kernel.mod_certificate) << '\n';
        if (export_file.kernel.measure_check_attempts) export_file.kernel.print_check_attempts(std::cerr);
        export_file.kernel.print_batch_calls(std::cerr);
        return 1;
    } catch (const arena::Decline& e) {
        std::cerr << path << ':' << export_file.lines << ": " << e.what() << '\n';
        if (export_file.kernel.measure_search)
            std::cerr << "search soft=" << export_file.kernel.soft_expirations
                      << " throws=" << export_file.kernel.hard_unwinds << '\n';
        if (stats) std::cerr << "native_nat_mask=" << export_file.kernel.native_flags()
                             << " native_nat_steps=" << export_file.kernel.native_nat_steps
                             << " native_big_nat_steps=" << export_file.kernel.native_big_nat_steps
                             << " native_binary_nat_steps=" << export_file.kernel.native_binary_nat_steps
                             << " native_division_steps=" << export_file.kernel.native_division_steps
                             << " binary_input_retries=" << export_file.kernel.binary_input_retries
                             << " div_certificate=" << std::quoted(export_file.kernel.div_certificate)
                             << " mod_certificate=" << std::quoted(export_file.kernel.mod_certificate)
                             << " congruent_before_unfold=" << export_file.kernel.congruent_before_unfold
                             << " simultaneous_iota=" << export_file.kernel.simultaneous_iota
                             << " simultaneous_beta=" << export_file.kernel.simultaneous_beta
                             << " fused_projections=" << export_file.kernel.fused_projections
                             << " suspended_spine_successes=" << export_file.kernel.suspended_spine_successes
                             << " spine_search_cutoffs=" << export_file.kernel.spine_search_cutoffs
                             << " proof_aware_k_reductions=" << export_file.kernel.proof_aware_k_reductions
                             << " iterative_declaration_retries=" << export_file.kernel.iterative_declaration_retries
                             << " telescope_fallbacks=" << export_file.kernel.telescope_fallbacks
                             << " deferred_whnf_tasks=" << export_file.kernel.deferred_whnf_tasks
                             << " sequential_retries=" << export_file.kernel.sequential_retries
                             << " reused_temporary=" << export_file.kernel.reused_temporary << '\n';
        if (export_file.kernel.measure_check_attempts) export_file.kernel.print_check_attempts(std::cerr);
        export_file.kernel.print_batch_calls(std::cerr);
        return 2;
    } catch (const std::exception& e) {
        std::cerr << path << ':' << export_file.lines << ": " << e.what() << '\n';
        return 3;
    }
}
