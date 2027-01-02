// Storage-level test: no type judgement is inferred from these synthetic IDs.
#include <literals.hpp>
#include <stdexcept>

namespace arena {
struct ReuseProbe {
    static void expect(bool ok,const char* detail) {
        if (!ok) throw std::runtime_error(detail);
    }
    static void run(bool fail,bool wrap) {
        auto owner=std::make_unique<Kernel>();
        auto& k=*owner;
        auto saved=k.begin_declaration({});
        auto a=k.make(Op::Local,2),b=k.make(Op::Local,4);
        auto prior=k.apply(a,b);
        expect(k.epoch==1 && k.frontier_of(prior)==5,"initial generation");
        expect(k.apply(a,b)==prior,"same pair");
        try {
            if (fail) throw Decline("injected failure");
            k.end_declaration(saved);
        } catch(const Decline&) {
            k.end_declaration(saved);
        }
        expect(k.terms.size()==saved.terms,"arena reset");
        if (wrap) k.epoch=std::numeric_limits<Id>::max();
        saved=k.begin_declaration({});
        auto x=k.make(Op::Local,10),y=k.make(Op::Local,17);
        auto sentinel=k.make(Op::Local,42);
        expect(a==x && b==y && prior==sentinel,"allocation sequence changed");
        expect(k.frontier_of(sentinel)==43,"stale local frontier");
        auto current=k.apply(x,y);
        expect(current!=sentinel && k.terms[current].op==Op::App,"stale pair");
        expect(k.frontier_of(current)==18,"current local frontier");
        auto t=k.make(Op::Let,x,current,sentinel);
        expect(k.frontier_of(t)==43,"let body");
        auto p=k.make(Op::Proj,9,0,t);
        expect(k.frontier_of(p)==43,"projection major");
        auto rev=k.apply(y,x);
        expect(rev!=current && k.terms[rev].a==y,"ordered pair");
        // Recursor parameter changes advance the epoch without rewinding terms.
        k.set_params({1});
        expect(k.frontier_of(p)==43,"scope after parameter change");
        auto fresh=k.apply(x,y);
        expect(fresh!=current && k.frontier_of(fresh)==18,"parameter transition");
        k.end_declaration(saved);
    }
};
}
int main() {
    try {
        for(bool wrap: {false,true})
            for(bool fail: {false,true}) arena::ReuseProbe::run(fail,wrap);
        std::cout<<"ok: four scratch lifetimes\n";
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<e.what()<<"\n";
        return 1;
    }
}
