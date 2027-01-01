#ifdef NDEBUG
#error Assertions are required
#endif
#define main scopecheck_main
#include "main.cpp"
#undef main
#include <cassert>
#include <sstream>
using namespace std::literals;

int main() {
    auto header = R"({"meta":{"exporter":{"name":"test","version":"1"},"format":{"version":"3.2.0"},"lean":{"githash":"test","version":"test"}}})"s+"\n";
    auto app = [](unsigned n) {
        return R"({"app":{"arg":)"s+std::to_string((n*41u+29u)%n)
               +R"(,"fn":)"+std::to_string(n-1)+R"(},"ie":)"+std::to_string(n)+"}\n";
    };
    auto ref=std::make_unique<arena::Export>();
    auto fast=std::make_unique<arena::Export>();
    ref->fast_json=false;
    auto stream = header + R"({"bvar":21,"ie":0})" + "\n" + R"({"ie":1,"sort":0})" + "\n";
    size_t seen=0;
    for(unsigned i=2;i<20000;i++) {
        if(i%463==0) stream+=" ";
        stream+=app(i);
    }
    stream.pop_back(); // no final LF
    auto read=[&](auto& file) {
        std::istringstream input(stream);
        arena::read_records(input,[&](std::string_view line){file.line(line,true);},false,
            [&](const char* p,const char* end) {
                auto n=file.lines;
                auto result=file.scan_apps(p,end);
                if(file.fast_json) seen+=file.lines-n;
                else assert(p==result);
                return result;
            });
    };
    read(*ref);
    read(*fast);
    assert(seen>19000 && ref->lines==fast->lines && fast->lines==20001);
    auto& a=ref->kernel.terms;
    auto& b=fast->kernel.terms;
    assert(a.size()==20000 && a.size()==b.size());
    for(unsigned i=0;i<a.size();++i) {
        auto x=a[i], y=b[i];
        assert(x.op==y.op && x.a==y.a && x.b==y.b && x.c==y.c &&
               x.loose==y.loose && x.polymorphic==y.polymorphic);
    }
    auto bad=app(20000);
    auto check=[&](std::string record) {
        record+=app(20001)+app(20002);
        auto p=record.data();
        auto end=fast->scan_apps(p,p+record.size());
        assert(end==p && fast->lines==20001 && b.size()==20000);
    };
    check(app(19999)); // duplicate
    check(app(20001)); // gap
    check(R"({"app":{"arg":20000,"fn":0},"ie":20000})"s+"\n");
    check(R"({"app":{"arg":0,"fn":20000},"ie":20000})"s+"\n");
    for(size_t i=0;i<bad.size();++i) {
        auto broken=bad;
        broken[i]='\0';
        check(broken);
    }
    std::cout<<"verified="<<a.size()<<" scanned="<<seen<<" fallbacks="<<bad.size()+4<<"\n";
}
