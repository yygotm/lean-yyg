#include "app_fields.hpp"

#if !defined(__linux__) || !defined(__SSSE3__)
#error "Build this differential test on Linux with -mssse3"
#endif

#include <array>
#include <charconv>
#include <iostream>
#include <string>

using Values = std::array<std::uint32_t, 3>;

bool reference(std::string_view s, Values& out) {
    constexpr std::string_view separators[] = {R"(,"fn":)", R"(},"ie":)", "}"};
    for (unsigned i = 0; i < 3; ++i) {
        const auto result = std::from_chars(s.data(), s.data() + s.size(), out[i]);
        auto n = result.ptr - s.data();
        if (result.ec != std::errc{} || n > 8 || (n > 1 && s.front() == '0')) return false;
        s.remove_prefix(n);
        if (!s.starts_with(separators[i])) return false;
        s.remove_prefix(separators[i].size());
    }
    return s.empty();
}

int main() {
    unsigned long tests = 0;
    auto check = [&](std::string_view input) {
        ++tests;
        Values parsed{}, expected{};
        bool valid = reference(input, expected);
        bool hit = arena::app_fields(input, parsed[0], parsed[1], parsed[2]);
        if (valid != hit || (valid && parsed != expected)) {
            std::cerr << "Mismatch at test " << tests << " length " << input.size() << '\n';
            return false;
        }
        return true;
    };
    for (unsigned a = 1; a <= 8; ++a)
        for (unsigned b = 1; b <= 8; ++b)
            for (unsigned c = 1; c <= 8; ++c) {
                auto s = std::string("12345678", a) + R"(,"fn":)" + std::string("98765432", b)
                         + R"(},"ie":)" + std::string("90817263", c) + "}";
                if (!check(s) || !check(s + " ")) return 1;
                for (size_t i = 0; i < s.size(); ++i) {
                    if (!check(s.substr(0, i))) return 1;
                    char saved = s[i];
                    for (int byte = 0; byte < 256; ++byte) {
                        s[i] = static_cast<char>(byte);
                        if (!check(s)) return 1;
                    }
                    s[i] = saved;
                }
            }
    std::cout << "matched=" << tests << '\n';
}
