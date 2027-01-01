#ifdef NDEBUG
#error assertions required
#endif
#define main ayu_main
#include "main.cpp"
#undef main
#include <cassert>
#include <sstream>
using namespace std::literals;

static std::string binder(bool lam, unsigned i, const std::string& info,
                          unsigned b, unsigned t, unsigned name=1) {
    auto fields=R"("binderInfo":")"s+info+R"(","body":)"+std::to_string(b)+
        R"(,"name":)"+std::to_string(name)+R"(,"type":)"+std::to_string(t);
    return lam ? R"({"ie":)"s+std::to_string(i)+R"(,"lam":{)"+fields+"}}\n" :
        R"({"forallE":{)"s+fields+R"(},"ie":)"+std::to_string(i)+"}\n";
}
int main(){
    const std::string labels[]={"default","implicit","instImplicit","strictImplicit"};
    auto s=R"({"meta":{"exporter":{"name":"test","version":"1"},"format":{"version":"3.2.0"},"lean":{"githash":"test","version":"test"}}})"s+"\n";
    s+=R"({"in":1,"str":{"pre":0,"str":"u"}})"s+"\n"+R"({"il":1,"param":1})"+"\n";
    s+=R"({"ie":0,"sort":1})"s+"\n"+R"({"bvar":34,"ie":1})"+"\n";
    constexpr unsigned count=30000;
    for(unsigned i=2;i<count;++i){
        if(i%41==0) s+=R"({"app":{"arg":1,"fn":)"s+std::to_string(i-1)+R"(},"ie":)"+std::to_string(i)+"}\n";
        else {
            if(i%113==0) s+=" ";
            s+=binder(i&1,i,labels[(i/2)%4],i-1,i%19?i/2:0);
        }
    }
    s.pop_back();
    auto slow=std::make_unique<arena::Export>();
    auto fast=std::make_unique<arena::Export>();
    slow->fast_json=false;
    auto read=[&](auto& e){
        size_t hits=0;
        std::istringstream is(s);
        arena::read_records(is,[&](std::string_view line){e.line(line,true);},false,
            [&](const char* a,const char* z){
                auto n=e.lines;
                auto end=e.scan_apps(a,z);
                hits+=e.lines-n;
                return end;
            });
        return hits;
    };
    assert(read(*slow)==0);
    auto hits=read(*fast);
    assert(hits>29000 && slow->lines==fast->lines && fast->lines==count+3);
    auto& x=slow->kernel.terms;
    auto& y=fast->kernel.terms;
    assert(x.size()==count && y.size()==count);
    for(unsigned i=0;i<count;++i){
        auto a=x[i], b=y[i];
        assert(a.op==b.op && a.a==b.a && a.b==b.b && a.c==b.c &&
               a.loose==b.loose && a.polymorphic==b.polymorphic);
    }
    unsigned misses=0;
    auto reject=[&](std::string r){
        r.append(160,' ');
        auto before=fast->fast_records;
        assert(fast->scan_binder(r.data(),r.size())==0);
        assert(fast->lines==count+3 && y.size()==count && fast->fast_records==before);
        ++misses;
    };
    for(bool lam:{false,true}) for(auto info:labels){
        auto good=binder(lam,count,info,count-1,0);
        assert(fast->scan_binder(good.data(),good.size())==0);
        for(size_t j=0;j<good.size();++j){
            auto bad=good; bad[j]='\0'; reject(bad);
        }
        auto leading=good; leading.insert(good.find("29999"),"0"); reject(leading);
        reject(binder(lam,count+1,info,0,0));
        reject(binder(lam,count-1,info,0,0));
        reject(binder(lam,count,info,count,0));
        reject(binder(lam,count,info,0,count));
        reject(binder(lam,count,info,0,0,2));
        reject(binder(lam,count,info,0,1000000000));
    }
    std::cout<<"matched "<<count<<" scanned "<<hits<<" fallback "<<misses<<"\n";
}
