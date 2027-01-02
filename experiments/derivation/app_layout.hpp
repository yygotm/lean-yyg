#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <immintrin.h>
#include "scalar_record.hpp"

namespace arena {
namespace layout {
// A small layout compiler for the first two fields. For each width
// pair it produces a byte grammar and a pair of digit selectors.
struct alignas(32) Format {
    std::array<char,32> grammar{};
    std::array<unsigned char,32> select{};
};
consteval auto build() {
    std::array<Format,64> table{};
    for(unsigned a=1;a<=8;++a) for(unsigned b=1;b<=8;++b) {
        auto& f=table[8*(a-1)+b-1];
        f.select.fill(128);
        unsigned n=0;
        for(unsigned j=0;j<a;++j) {
            f.select[8-a+j]=n;
            f.grammar[n++]='0';
        }
        for(char c:R"(,"fn":)") if(c) f.grammar[n++]=c;
        for(unsigned j=0;j<b;++j) {
            f.select[24-b+j]=n-7;
            f.grammar[n++]='0';
        }
        for(char c:R"(},"ie":)") if(c) f.grammar[n++]=c;
    }
    return table;
}
inline constexpr auto formats=build();
} // namespace layout

inline unsigned read_app_record(const char* s,size_t available,AppRecord& out) {
    if(available<64 || std::memcmp(s,R"({"app":{"arg":)",14)) return 0;
    auto p=s+14;
    const auto block=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(p));
    auto zero=_mm256_set1_epi8('0');
    auto digits=_mm256_sub_epi8(block,zero);
    auto decimal=_mm256_cmpeq_epi8(_mm256_min_epu8(digits,_mm256_set1_epi8(9)),digits);
    unsigned m=unsigned(_mm256_movemask_epi8(decimal));
    unsigned a=std::countr_one(m);
    if(a-1>=8) return read_app_general(s,available,out);
    unsigned b=std::countr_one(m>>(a+6));
    if(b-1>=8) return read_app_general(s,available,out);

    auto& f=layout::formats[8*(a-1)+b-1];
    auto norm=_mm256_blendv_epi8(block,zero,decimal);
    auto pattern=_mm256_load_si256(reinterpret_cast<const __m256i*>(f.grammar.data()));
    unsigned matches=unsigned(_mm256_movemask_epi8(_mm256_cmpeq_epi8(norm,pattern)));
    unsigned off=a+b+13; // 15..29
    if((~matches&((1u<<off)-1)) || (a>1 && p[0]=='0') || (b>1 && p[a+6]=='0')) return 0;
    auto last=p+off;
    auto z=_mm_sub_epi8(_mm_loadu_si128(reinterpret_cast<const __m128i*>(last)),_mm_set1_epi8('0'));
    unsigned c=std::countr_one(unsigned(_mm_movemask_epi8(
        _mm_cmpeq_epi8(_mm_min_epu8(z,_mm_set1_epi8(9)),z))));
    if(c-1>=8) return read_app_general(s,available,out);
    if((c>1 && last[0]=='0') || last[c]!='}' || last[c+1]!='\n') return 0;
    auto lo=_mm256_castsi256_si128(digits);
    auto hi=_mm_alignr_epi8(_mm256_extracti128_si256(digits,1),lo,7);
    auto both=_mm256_inserti128_si256(_mm256_castsi128_si256(lo),hi,1);
    auto pick=_mm256_load_si256(reinterpret_cast<const __m256i*>(f.select.data()));
    auto pair=_mm256_shuffle_epi8(both,pick);
    static constexpr unsigned char pad[]={128,128,128,128,128,128,128,128,0,1,2,3,4,5,6,7};
    auto third=_mm_shuffle_epi8(z,_mm_loadu_si64(pad+c));
    auto numbers=_mm256_blend_epi32(pair,_mm256_castsi128_si256(_mm_slli_si128(third,8)),12);
    auto tens=_mm256_maddubs_epi16(numbers,_mm256_set1_epi16(0x010a));
    auto groups=_mm256_madd_epi16(tens,_mm256_set1_epi32(0x00010064));
    auto halves=_mm_packs_epi32(_mm256_castsi256_si128(groups),_mm256_extracti128_si256(groups,1));
    auto result=_mm_madd_epi16(halves,_mm_set1_epi32(0x00012710));
    out={unsigned(_mm_cvtsi128_si32(result)),unsigned(_mm_extract_epi32(result,2)),
         unsigned(_mm_extract_epi32(result,1))};
    return unsigned(last+c+2-s);
}
} // namespace arena
