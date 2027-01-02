// Compare raw substitutions, including syntactic terms without a type.
#include <literals.hpp>
#include <stdexcept>
#include <iostream>

namespace arena {
struct OneTest {
    static void require(bool ok) { if (!ok) throw std::runtime_error("hole mismatch"); }
    static bool same(Kernel& k,Id a,Id b) {
        if (a==b) return true;
        const auto x=k.terms[a],y=k.terms[b];
        if (x.op!=y.op || x.loose!=y.loose) return false;
        switch(x.op) {
        case Op::Let:
            if (!same(k,x.c,y.c)) return false;
            [[fallthrough]];
        case Op::Lam: case Op::Pi: case Op::App:
            return same(k,x.a,y.a) && same(k,x.b,y.b);
        case Op::Proj: return x.a==y.a && x.b==y.b && same(k,x.c,y.c);
        default: return x.a==y.a && x.b==y.b && x.c==y.c;
        }
    }
    static void run() {
        auto owner=std::make_unique<Kernel>();
        auto& k=*owner;
        unsigned cases=0,fall=0;
        for (Id generation=0;generation<8;++generation) {
            if (generation==4) k.epoch=std::numeric_limits<Id>::max();
            const auto saved=k.begin_declaration({});
            k.fuel=8000000;
            k.testing_body=true;
            k.batch_binders=k.batch_checked_application=true;
            auto b=[&](Id i){return k.make(Op::Bound,i);};
            auto a=[&](Id f,Id x){return k.apply(f,x);};
            auto lam=[&](Id x,Id y){return k.make(Op::Lam,x,y);};
            Id f=k.make(Op::Local,100+generation),u=k.make(Op::Local,1);
            Id x=b(0),y=b(1),fx=a(f,x),fy=a(f,y);
            Id dependent=k.make(Op::Pi,fx,lam(y,a(b(2),x)));
            std::vector<Id> roots{x,fx,a(fx,fx),a(x,fx),lam(fx,a(x,fy)),dependent,
                k.make(Op::Proj,3,1,fx),k.make(Op::Let,x,fx,a(y,x)),
                lam(f,a(y,x)),lam(x,x),f,y,lam(f,b(2)),a(x,y)};
            for (Id n=2;n<=48;++n) {
                Id body=a(b(n),a(b(n-1),x));
                for (Id j=n;j;--j) body=lam(b(j-1),body);
                roots.push_back(body);
            }
            std::vector<Id> expected;
            for (Id root:roots)
                for (Id value:{f,u,lam(u,x),a(f,u),x,y})
                    expected.push_back(k.open(root,value,0,0));
            require(!k.wide_cache_active);
            k.open_cache.fill({});
            size_t i=0;
            for (Id root:roots) {
                for (Id value:{f,u,lam(u,x),a(f,u),x,y}) {
                    const auto before=k.single_roots;
                    const bool enabled=k.terms[root].loose==1 && k.terms[value].loose==0;
                    Id actual=k.open_at(Kernel::OpenSite::Reduction,root,value,0);
                    require(k.single_roots==before+enabled);
                    require(same(k,actual,expected[i++]));
                    if (enabled) ++cases; else ++fall;
                }
            }
            k.end_declaration(saved);
        }
        require(cases && fall);
        std::cout<<"specialized="<<cases<<" generic="<<fall<<"\n";
    }
};
}
int main(){arena::OneTest::run();}
