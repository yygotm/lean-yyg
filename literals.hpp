#pragma once

#include "naturals.hpp"

namespace arena {

inline Id Kernel::literal_type(Op op, unsigned depth) {
    bool string = op == Op::String;
    auto& certified = string ? string_certified : bytes_certified;
    auto name = [&](LiteralName item) { return literal_names[item]; };
    Id family = name(string ? StringName : ByteArrayName);
    if (certified) return make(Op::Const, family);
    Json::require(!string || !incompatible_string_literal,
                  "string literal conflicts with the declared String type");

    Id constructor = name(string ? StringMk : ByteArrayMk);
    auto structure = structures.find(family);
    if (structure == structures.end() || structure->second.ctor != constructor ||
        structure->second.parameters != 0 || structure->second.fields != (string ? 2u : 1u) ||
        !structure->second.eta)
        throw Decline("literal requires a checked constructor signature");

    step(depth);
    Id type_level = level(LevelKind::Succ, 0);
    auto offset = static_cast<Id>(arguments.size());
    arguments.push_back(0);
    arguments.push_back(type_level);
    auto universe_const = [&](Id n) { return make(Op::Const, n, offset, 1); };
    auto constant_named = [&](LiteralName item) {
        Id n = name(item);
        if (!env.find(n)) throw Decline("literal prerequisites are not in the environment");
        return make(Op::Const, n);
    };
    Id expected = make(Op::Const, family);
    Id ctor = make(Op::Const, constructor);
    Id witness;
    if (string) {
        if (!eq_certified) throw Decline("string literal requires checked equality");
        Id byte_array = constant_named(ByteArrayName);
        Id predicate = constant_named(IsValidUtf8);
        Id signature = make(Op::Pi, byte_array, make(Op::Pi, apply(predicate, make(Op::Bound, 0)), expected));
        if (!same_shape(env.at(constructor).type, signature, depth))
            throw Decline("string literal constructor has a different signature");
        Id char_type = constant_named(CharName);
        Id empty = apply(universe_const(name(ListNil)), char_type);
        Id encoding = apply(constant_named(Utf8Encode), empty);
        Id refl = apply_all(make(Op::Const, eq_refl, offset + 1, 1), {byte_array, encoding});
        Id valid = apply_all(constant_named(IsValidUtf8Intro), {encoding, empty, refl});
        witness = apply_all(ctor, {encoding, valid});
    } else {
        Id uint8 = constant_named(UInt8Name);
        Id array = apply(universe_const(name(ArrayName)), uint8);
        if (!same_shape(env.at(constructor).type, make(Op::Pi, array, expected), depth))
            throw Decline("byte array literal constructor has a different signature");
        Id empty = apply(universe_const(name(ListNil)), uint8);
        Id array_value = apply_all(universe_const(name(ArrayMk)), {uint8, empty});
        witness = apply(ctor, array_value);
    }
    // The byte payload stays opaque here. The checked witness justifies
    // introducing an inhabitant without adding a new axiom.
    try {
        check_type(witness, expected, depth);
    } catch (const Invalid&) {
        throw Decline("literal inhabitance witness failed");
    }
    certified = true;
    return expected;
}

inline Id Kernel::literal_data_field(Id structure, Id term, unsigned depth) {
    auto value = terms[term];
    auto name = [&](LiteralName item) { return literal_names[item]; };
    if (value.op == Op::String && structure == name(StringName) && string_certified) {
        // The parser stores Unicode strings as their UTF-8 bytes. Byte-array
        // literals use the same internal payload after decoding the export hex.
        literal_type(Op::Bytes, depth + 1);
        return make(Op::Bytes, value.a);
    }
    if (value.op != Op::Bytes || structure != name(ByteArrayName)) return missing;
    literal_type(Op::Bytes, depth + 1);

    auto universe = static_cast<Id>(arguments.size());
    arguments.push_back(0);
    auto polymorphic = [&](LiteralName item) { return make(Op::Const, name(item), universe, 1); };
    auto has_type = [&](LiteralName item, Id expected, bool poly) {
        const auto* declaration = env.find(name(item));
        if (!declaration || declaration->params.size() != (poly ? 1u : 0u)) return false;
        Id actual = poly ? instantiate(declaration->type, declaration->params, universe, depth + 1) : declaration->type;
        return same_shape(actual, expected, depth + 1);
    };
    Id type = make(Op::Sort, level(LevelKind::Succ, 0));
    Id u8 = make(Op::Const, name(UInt8Name));
    Id list = polymorphic(ListName), array = polymorphic(ArrayName);
    auto list_of = [&](Id index) { return apply(list, make(Op::Bound, index)); };
    Id nil_type = make(Op::Pi, type, list_of(0));
    Id array_type = make(Op::Pi, type, make(Op::Pi, list_of(0), apply(array, make(Op::Bound, 1))));
    if (!has_type(ListNil, nil_type, true) || !has_type(ArrayMk, array_type, true)) return missing;
    Id elements = apply(polymorphic(ListNil), u8);
    const auto& bytes = literal_values[value.a];
    if (!bytes.empty()) {
        Id cons_type = make(Op::Pi, type, make(Op::Pi, make(Op::Bound, 0), make(Op::Pi, list_of(1), list_of(2))));
        if (!nat_certified || !has_type(ListCons, cons_type, true) ||
            !has_type(UInt8OfNat, make(Op::Pi, make(Op::Const, nat_name), u8), false)) return missing;
        Id cons = apply(polymorphic(ListCons), u8);
        Id of_nat = make(Op::Const, name(UInt8OfNat));
        for (auto byte = bytes.rbegin(); byte != bytes.rend(); ++byte) {
            step(depth);
            Id element = apply(of_nat, make(Op::Nat, static_cast<unsigned char>(*byte)));
            elements = apply(apply(cons, element), elements);
        }
    }
    return apply_all(polymorphic(ArrayMk), {u8, elements});
}

} // namespace arena
