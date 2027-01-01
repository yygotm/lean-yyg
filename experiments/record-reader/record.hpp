#pragma once
#include <bit>
#include <cstdint>
#include <cstring>
#include <tmmintrin.h>

namespace arena {
struct AppRecord {
    uint32_t arg, fn, id;
};

// Read a complete canonical application, including LF. The caller owns
// at least 64 contiguous, initialized bytes. Failure consumes no input.
inline unsigned read_app_record(const char* start, size_t available, AppRecord& out) {
    if (available < 64 || std::memcmp(start, R"({"app":{"arg":)", 14)) return 0;
    const char* p = start+14;
    auto field = [](const char* s, __m128i& digits, unsigned& high) {
        // Width detection sees the complete digit run, not just its low bytes.
        auto bytes = _mm_loadu_si128(reinterpret_cast<const __m128i*>(s));
        auto valid = _mm_cmpgt_epi8(_mm_add_epi8(bytes,_mm_set1_epi8(118-'0')),
                                    _mm_set1_epi8(117));
        unsigned width = std::countr_one(unsigned(_mm_movemask_epi8(valid)));
        if (width-1 >= 9 || (s[0]=='0' && width>1)) return 0u;
        // Select the low eight decimal digits, with zero fill on the left.
        static constexpr unsigned char align[] = {
            128,128,128,128,128,128,128,128,0,1,2,3,4,5,6,7,8
        };
        auto mask = _mm_loadu_si64(align+width);
        digits = _mm_shuffle_epi8(_mm_sub_epi8(bytes,_mm_set1_epi8('0')),mask);
        high = width==9 ? unsigned(s[0]-'0') * 100000000u : 0u;
        return width;
    };
    __m128i a,b,c;
    unsigned ha,hb,hc;
    auto n = field(p,a,ha);
    if (!n || std::memcmp(p+n,R"(,"fn":)",6)) return 0;
    p += n+6;
    n = field(p,b,hb);
    if (!n || std::memcmp(p+n,R"(},"ie":)",7)) return 0;
    p += n+7;
    // The last load starts at most 45 bytes from start.
    n = field(p,c,hc);
    if (!n || p[n]!='}' || p[n+1]!='\n') return 0;
    auto groups = [](__m128i v) {
        auto pairs = _mm_maddubs_epi16(v, _mm_set1_epi16(0x010a));
        return _mm_madd_epi16(pairs, _mm_set1_epi32(0x00010064));
    };
    auto packed = _mm_packs_epi32(groups(_mm_unpacklo_epi64(a,b)),groups(c));
    auto values = _mm_madd_epi16(packed,_mm_set1_epi32(0x00012710));
    out.arg = ha + unsigned(_mm_cvtsi128_si32(values));
    out.fn = hb + unsigned(_mm_cvtsi128_si32(_mm_srli_si128(values,4)));
    out.id = hc + unsigned(_mm_cvtsi128_si32(_mm_srli_si128(values,8)));
    return unsigned(p + n + 2 - start);
}
} // namespace arena
