#pragma once

#include <charconv>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace arena {

using Id = uint32_t;
struct Invalid : std::runtime_error { using runtime_error::runtime_error; };
struct Decline : std::runtime_error { using runtime_error::runtime_error; };

// A line is a preorder tape. Each item's end points past its subtree.
// String contents are decoded into a single line-local buffer.
class Json {
public:
    enum class Kind { Object, Array, String, Number, Boolean, Null };
    struct Item { Kind kind; Id end, start, size; };

    void parse(std::string_view line) {
        source = line;
        pos = 0;
        tape.clear();
        strings.clear();
        value(0);
        space();
        require(pos == source.size(), "extra JSON input");
        require(tape.front().kind == Kind::Object, "expected a JSON object");
    }

    static void require(bool condition, const char* message) {
        if (!condition) throw Invalid(message);
    }

    Kind kind(Id id) const { return tape[id].kind; }
    Id end(Id id) const { return tape[id].end; }
    Id length(Id id) const { return tape[id].size; }
    std::string_view string(Id id) const {
        require(kind(id) == Kind::String, "expected a JSON string");
        return std::string_view(strings).substr(tape[id].start, tape[id].size);
    }
    std::string_view digits(Id id) const {
        require(kind(id) == Kind::Number, "expected a JSON number");
        auto token = source.substr(tape[id].start, tape[id].size);
        require(token.find_first_not_of("0123456789") == token.npos, "expected a natural number");
        return token;
    }
    Id number(Id id) const {
        auto token = digits(id);
        Id out = 0;
        if (std::from_chars(token.data(), token.data() + token.size(), out).ec != std::errc{})
            throw Decline("integer exceeds the 32-bit representation");
        return out;
    }
    bool boolean(Id id) const {
        require(kind(id) == Kind::Boolean, "expected a JSON boolean");
        return tape[id].size != 0;
    }
    Id find(Id obj, std::string_view key) const {
        require(kind(obj) == Kind::Object, "expected a JSON object");
        for (Id k = obj + 1; k < end(obj); k = end(k + 1))
            if (string(k) == key) return k + 1;
        return 0;
    }
    Id field(Id obj, std::string_view key) const {
        Id result = find(obj, key);
        require(result != 0, "missing JSON field");
        return result;
    }
    void fields(Id obj, std::initializer_list<std::string_view> keys) const {
        require(kind(obj) == Kind::Object && length(obj) == keys.size(), "unexpected JSON fields");
        for (auto key : keys) field(obj, key);
    }
    template<class F> void array(Id id, F apply) const {
        require(kind(id) == Kind::Array, "expected a JSON array");
        for (Id i = id + 1; i < end(id); i = end(i)) apply(i);
    }

private:
    std::string_view source;
    size_t pos = 0;
    std::vector<Item> tape;
    std::string strings;

    char peek() const { return pos < source.size() ? source[pos] : '\0'; }
    void space() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\r') ++pos;
    }
    bool eat(char c) {
        if (peek() != c) return false;
        ++pos;
        return true;
    }
    void need(char c) { require(eat(c), "unexpected JSON punctuation"); }
    bool literal(std::string_view token) {
        if (!source.substr(pos).starts_with(token)) return false;
        pos += token.size();
        return true;
    }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    void digits() {
        require(digit(peek()), "missing JSON digits");
        while (digit(peek())) ++pos;
    }
    uint32_t hex4() {
        uint32_t out = 0;
        for (int i = 0; i < 4; ++i) {
            char c = peek();
            require(digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'), "invalid JSON escape");
            out = 16 * out + (digit(c) ? c - '0' : (c | 32) - 'a' + 10);
            ++pos;
        }
        return out;
    }
    void utf8(uint32_t cp) {
        if (cp < 0x80) { strings.push_back(static_cast<char>(cp)); return; }
        int shift = cp < 0x800 ? 6 : cp < 0x10000 ? 12 : 18;
        unsigned lead = shift == 6 ? 0xc0 : shift == 12 ? 0xe0 : 0xf0;
        strings.push_back(static_cast<char>(lead | (cp >> shift)));
        for (shift -= 6; shift >= 0; shift -= 6)
            strings.push_back(static_cast<char>(0x80 | ((cp >> shift) & 63)));
    }
    void escaped() {
        char c = peek();
        ++pos;
        switch (c) {
        case '"': case '\\': case '/': strings.push_back(c); return;
        case 'b': strings.push_back('\b'); return;
        case 'f': strings.push_back('\f'); return;
        case 'n': strings.push_back('\n'); return;
        case 'r': strings.push_back('\r'); return;
        case 't': strings.push_back('\t'); return;
        case 'u': {
            uint32_t cp = hex4();
            if (cp >= 0xd800 && cp <= 0xdbff) {
                require(literal("\\u"), "missing low surrogate");
                uint32_t low = hex4();
                require(low >= 0xdc00 && low <= 0xdfff, "invalid low surrogate");
                cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
            }
            require(cp < 0xdc00 || cp > 0xdfff, "isolated low surrogate");
            utf8(cp);
            return;
        }
        default: throw Invalid("unknown JSON escape");
        }
    }
    void raw_utf8(unsigned char first) {
        require(first >= 0xc2 && first <= 0xf4, "invalid UTF-8 lead byte");
        unsigned count = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
        uint32_t cp = first & (127 >> (count + 1));
        for (unsigned i = 0; i < count; ++i) {
            auto next = static_cast<unsigned char>(peek());
            require((next & 0xc0) == 0x80, "invalid UTF-8 continuation");
            cp = (cp << 6) | (next & 63);
            ++pos;
        }
        require(cp >= (count == 1 ? 0x80u : count == 2 ? 0x800u : 0x10000u) &&
                cp <= 0x10ffff && (cp < 0xd800 || cp > 0xdfff), "invalid UTF-8 scalar");
        utf8(cp);
    }
    void string_value(Id id) {
        Id start = static_cast<Id>(strings.size());
        while (!eat('"')) {
            unsigned char c = peek();
            require(c >= 0x20, "unterminated JSON string or control character");
            ++pos;
            if (c == '\\') escaped();
            else if (c < 0x80) strings.push_back(static_cast<char>(c));
            else raw_utf8(c);
        }
        tape[id] = {Kind::String, id + 1, start, static_cast<Id>(strings.size()) - start};
    }
    void compound(Id id, bool object, unsigned depth) {
        const char close = object ? '}' : ']';
        Id count = 0;
        space();
        if (!eat(close)) {
            do {
                space();
                if (object) {
                    need('"');
                    const Id key = static_cast<Id>(tape.size());
                    tape.emplace_back();
                    string_value(key);
                    for (Id previous = id + 1; previous < key; previous = end(previous + 1))
                        require(string(previous) != string(key), "duplicate JSON key");
                    space();
                    need(':');
                }
                value(depth + 1);
                ++count;
                space();
                if (eat(close)) break;
                need(',');
            } while (true);
        }
        tape[id] = {object ? Kind::Object : Kind::Array, static_cast<Id>(tape.size()), 0, count};
    }
    void value(unsigned depth) {
        if (depth == 64) throw Decline("JSON nesting limit");
        space();
        Id id = static_cast<Id>(tape.size());
        tape.emplace_back();
        if (eat('{')) return compound(id, true, depth);
        if (eat('[')) return compound(id, false, depth);
        if (eat('"')) return string_value(id);
        if (literal("true")) { tape[id] = {Kind::Boolean, id + 1, 0, 1}; return; }
        if (literal("false")) { tape[id] = {Kind::Boolean, id + 1, 0, 0}; return; }
        if (literal("null")) { tape[id] = {Kind::Null, id + 1, 0, 0}; return; }
        auto start = static_cast<Id>(pos);
        eat('-');
        if (!eat('0')) digits();
        if (eat('.')) digits();
        if (eat('e') || eat('E')) {
            if (!eat('+')) eat('-');
            digits();
        }
        tape[id] = {Kind::Number, id + 1, start, static_cast<Id>(pos) - start};
    }
};

} // namespace arena
