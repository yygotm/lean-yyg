"""Specialize canonical binder records in a fresh copy of selector-src."""
from pathlib import Path

src = Path('record.hpp').read_text()
field = src[src.index("    auto field ="):src.index("    __m128i a,b,c;")]
groups = src[src.index("    auto groups ="):src.index("    auto packed =")]
# Reuse the same SSSE3 decimal decoder as the application reader.
impl = r'''
    // p points into the contiguous portion of the current read buffer.
    // Reject incomplete spellings before any change to tables or counters.
    unsigned scan_binder(const char* start, size_t available) {
        if (available<128) return 0;
        const char* p=start;
        auto match=[&](const auto& pattern){
            constexpr size_t n=sizeof(pattern)-1;
            if (std::memcmp(p,pattern,n)) return false;
            p+=n;
            return true;
        };
        bool lam=match(R"({"ie":)");
        if(!lam && !match(R"({"forallE":{"binderInfo":)")) return 0;
@field@
        __m128i body, name, type, id;
        unsigned hb, hn, ht, hi;
        auto decimal=[&](__m128i& bytes,unsigned& high){
            unsigned n=field(p,bytes,high);
            p+=n;
            return n!=0;
        };
        if(lam && (!decimal(id,hi) || !match(R"(,"lam":{"binderInfo":)"))) return 0;
        if(!(match(R"("default","body":)") || match(R"("implicit","body":)") ||
             match(R"("instImplicit","body":)") || match(R"("strictImplicit","body":)"))) return 0;
        if(!decimal(body,hb) || !match(R"(,"name":)") || !decimal(name,hn) ||
           !match(R"(,"type":)") || !decimal(type,ht)) return 0;
        if(!lam && (!match(R"(},"ie":)") || !decimal(id,hi))) return 0;
        if(!match("}") || (lam && !match("}")) || !match("\n")) return 0;
@groups@
        auto packed=_mm_packs_epi32(groups(_mm_unpacklo_epi64(body,name)),
                                    groups(_mm_unpacklo_epi64(type,id)));
        auto numbers=_mm_madd_epi16(packed,_mm_set1_epi32(0x00012710));
        auto b=hb+unsigned(_mm_cvtsi128_si32(numbers));
        auto n=hn+unsigned(_mm_cvtsi128_si32(_mm_srli_si128(numbers,4)));
        auto t=ht+unsigned(_mm_cvtsi128_si32(_mm_srli_si128(numbers,8)));
        auto i=hi+unsigned(_mm_cvtsi128_si32(_mm_srli_si128(numbers,12)));
        if(i!=kernel.terms.size() || i>=missing || b>=i || t>=i || n>=names.size()) return 0;
        auto x=kernel.terms[t], y=kernel.terms[b];
        kernel.terms.emplace_back(lam?Op::Lam:Op::Pi,
            std::max<Id>(x.loose,y.loose?y.loose-1:0),
            x.polymorphic || y.polymorphic,t,b,0);
        ++lines;
        ++fast_records;
        return unsigned(p-start);
    }
'''.replace('@field@',field.rstrip()).replace('@groups@',groups.rstrip())
p=Path('main.cpp')
s=p.read_text()
start=s.index('    const char* scan_apps(')
end=s.index('    void line(',start)
block=s[start:end].replace('        AppRecord data;', '        for(;;){\n        AppRecord data;')
block=block.replace('        return p;', '''        unsigned n=scan_binder(p,size_t(end-p));
        if(!n) return p;
        p+=n;
        }''')
assert block.count('scan_binder')==1
p.write_text(s[:start]+impl+block+s[end:])
