#pragma once

#if defined(__SSSE3__)
#include <bit>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <tmmintrin.h>

namespace arena {

inline bool app_fields(std::string_view tail, std::uint32_t& arg, std::uint32_t& fn, std::uint32_t& id) {
    // Up to eight digits per field. Read in eight-byte lanes without
    // requiring padding at the end of a record.
    if (tail.size() < 17 || tail.size() > 38 || tail.back() != '}') return false;
    auto field = [](const char* start) { return _mm_loadu_si64(start); };
    auto width = [](__m128i data) {
        // Only '0'..'9' map to signed bytes 118..127.
        auto shifted = _mm_add_epi8(data, _mm_set1_epi8(118 - '0'));
        return std::countr_one(static_cast<unsigned>(_mm_movemask_epi8(
            _mm_cmpgt_epi8(shifted, _mm_set1_epi8(117)))));
    };
    const char* p = tail.data();
    auto x = field(p);
    int a = width(x);
    if (!a || (a > 1 && *p == '0') || tail.size() < std::size_t(a + 16) ||
        std::memcmp(p + a, R"(,"fn":)", 6)) return false;
    const char* q = p + a + 6;
    auto y = field(q);
    int b = width(y), c = int(tail.size()) - 14 - a - b;
    if (!b || (b > 1 && *q == '0') || c < 1 || c > 8 ||
        std::memcmp(q + b, R"(},"ie":)", 7)) return false;
    // Right align the last field, masking punctuation to ASCII zeros.
    const char* end = p + tail.size() - 1;
    if (c > 1 && end[-c] == '0') return false;
    auto z = field(end - 8);
    auto align = [](int len) {
        return _mm_add_epi8(_mm_set_epi64x(0, 0x0706050403020100LL), _mm_set1_epi8(len - 8));
    };
    auto xy = _mm_unpacklo_epi64(x, y);
    // Bit 3 selects the second lane without clearing the sign bit that
    // requests zero-fill for positions preceding its first digit.
    auto mask = _mm_unpacklo_epi64(align(a), _mm_or_si128(align(b), _mm_set1_epi8(8)));
    auto digits = _mm_shuffle_epi8(_mm_sub_epi8(xy, _mm_set1_epi8('0')), mask);
    auto last = _mm_andnot_si128(_mm_cmpgt_epi8(_mm_setzero_si128(), align(c)),
                                _mm_sub_epi8(z, _mm_set1_epi8('0')));
    auto valid = _mm_cmpgt_epi8(_mm_add_epi8(last, _mm_set1_epi8(118)), _mm_set1_epi8(117));
    if ((_mm_movemask_epi8(valid) & 255) != 255) return false;
    auto groups = [](__m128i v) {
        auto pairs = _mm_maddubs_epi16(v, _mm_set1_epi16(0x010a));
        return _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
    };
    auto all = _mm_packs_epi32(groups(digits), groups(last));
    auto numbers = _mm_madd_epi16(all, _mm_set1_epi32(0x00012710));
    arg = _mm_cvtsi128_si32(numbers);
    fn = _mm_cvtsi128_si32(_mm_srli_si128(numbers, 4));
    id = _mm_cvtsi128_si32(_mm_srli_si128(numbers, 8));
    return true;
}

} // namespace arena
#endif
