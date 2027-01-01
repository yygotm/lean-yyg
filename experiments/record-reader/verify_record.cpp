#include "record.hpp"
#include <charconv>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

using namespace std::literals;

unsigned reference(std::string_view line, arena::AppRecord& out) {
    auto size=line.size();
    auto take=[&](std::string_view part) {
        if (!line.starts_with(part)) return false;
        line.remove_prefix(part.size());
        return true;
    };
    auto number=[&](uint32_t& x) {
        auto r=std::from_chars(line.data(), line.data()+line.size(), x);
        size_t n=r.ptr-line.data();
        if (r.ec!=std::errc{} || !n || n>9 || (n>1 && line.front()=='0')) return false;
        line.remove_prefix(n);
        return true;
    };
    if (size<64 || !take(R"({"app":{"arg":)") || !number(out.arg) ||
        !take(R"(,"fn":)") || !number(out.fn) || !take(R"(},"ie":)") ||
        !number(out.id) || !take("}\n")) return 0;
    return size-line.size();
}
int main() {
    size_t count=0, hits=0;
    auto check=[&](std::string_view view) {
        arena::AppRecord got{}, want{};
        auto n=arena::read_app_record(view.data(),view.size(),got);
        auto m=reference(view,want);
        ++count;
        hits+=n!=0;
        if (n!=m || (n && (got.id!=want.id || got.fn!=want.fn || got.arg!=want.arg))) {
            std::cerr<<"mismatch "<<count<<" "<<n<<" "<<m<<"\n";
            std::exit(1);
        }
    };
    for (unsigned i=1;i<=9;++i) for (unsigned j=1;j<=9;++j) for (unsigned k=1;k<=9;++k) {
        auto s=R"({"app":{"arg":)"s+std::string("123456789",i)+R"(,"fn":)"+std::string("987654321",j)
            +R"(},"ie":)"+std::string("900020017",k)+"}\n";
        auto length=s.size();
        s.resize(64,'0');
        check(s);
        for (unsigned n=0;n<64;n++) check(std::string_view(s.data(),n));
        for (size_t pos=0;pos<length;++pos) {
            char c=s[pos];
            for (int byte=0;byte<256;++byte) {s[pos]=char(byte);check(s);}
            s[pos]=c;
        }
    }
    for (auto first : {"", "0", "00", "01", "999999999", "1000000000", "4294967296", "1e2", "12.0"}) {
        auto s=R"({"app":{"arg":)"s+first+R"(,"fn":0},"ie":0})"+"\n";
        s.resize(80,' ');
        check(s);
    }
    std::cout<<"matched="<<count<<" hits="<<hits<<"\n";
}
