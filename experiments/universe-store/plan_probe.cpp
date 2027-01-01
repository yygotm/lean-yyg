#ifdef NDEBUG
#error Use an assertions-enabled build
#endif
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <cassert>
#include <random>

namespace arena {
struct BatchCallTests {
    static void run(Kernel& k) {
        k.enable_batch_calls(12);
        k.batch_calls.resize(1);
        k.memoize_batch_open = true;
        k.batch_open_threshold = 64;
        std::mt19937 rng(0x71573211);
        auto var = [&](Id i) { return k.make(Op::Bound,i); };
        Id base=k.make(Op::Nat,2);
        auto eq = [&](auto&& self,Id l,Id r)->bool {
            if (l==r) return true;
            auto a=k.terms[l], b=k.terms[r];
            if (a.op!=b.op || a.loose!=b.loose || a.polymorphic!=b.polymorphic) return false;
            switch(a.op) {
            case Op::App: case Op::Lam: case Op::Pi:
                return self(self,a.a,b.a) && self(self,a.b,b.b);
            case Op::Let: return self(self,a.a,b.a) && self(self,a.b,b.b) && self(self,a.c,b.c);
            case Op::Proj: return a.a==b.a && a.b==b.b && self(self,a.c,b.c);
            default: return a.a==b.a && a.b==b.b && a.c==b.c;
            }
        };
#ifdef SCOPECHECK_TEST_INCREMENTAL
        // Input syntax survives across declarations, scratch arguments do not.
        // Exercise both ends of the mask, the same node at different binder
        // depths, and a projection whose metadata cannot be a register.
        auto shared=k.apply(var(31),var(0));
        auto major=k.make(Op::Proj,0x10000001u,7,shared);
        auto nested=k.make(Op::Let,base,shared,k.make(Op::Lam,var(1),shared));
        Id body=k.apply(major,nested);
        for (int j=0;j<32;++j) body=k.apply(body,k.apply(var(j),shared));
        for (int attempt=0;attempt<3;++attempt) {
            if (attempt==2) k.epoch=~Id{0};
            auto mark=k.begin_declaration({});
            std::array<Id,32> current{};
            for (int j=0;j<32;++j) current[j]=k.make(Op::Nat,1000*attempt+20+j);
            for (int j=-1;j<64;++j) {
                if (j>=0) current[j%32]=k.make(Op::Nat,1000*attempt+100+j);
                auto issued=k.plan_runs, reused=k.skipped;
                k.fuel=8000000;
                Id got=k.planned_open(body,current,2);
                auto spent=8000000-k.fuel;
                k.begin_batch_open();
                k.fuel=8000000;
                Id wanted=k.open_batch_term(body,current,0,2);
                assert(eq(eq,got,wanted) && spent==8000000-k.fuel);
                if (j<0) assert(k.skipped==reused);
                if (j>0) assert(k.plan_runs==issued+1);
                if (j==10) assert(k.skipped>reused);
            }
            k.end_declaration(mark);
        }
        std::cout<<"incremental skips="<<k.skipped<<"\n";
#endif
        auto saved=k.begin_declaration({});
        std::array<Id,32> args;
        auto verify = [&](Id root, unsigned n, bool exercise) {
            auto before=k.plan_runs;
            for (int i=0;i<4;++i) {
                k.fuel=8000000;
                for (auto& v:args) v=k.make(Op::Nat,rng()%1000);
                if (!exercise) args[n-1]=var(0);
                auto inputs=std::span(args).first(n);
                Id result=k.planned_open(root,inputs,4);
                auto used=8000000-k.fuel;
                k.begin_batch_open();
                k.fuel=8000000;
                Id ref=k.open_batch_term(root,inputs,0,4);
                assert(eq(eq,ref,result));
                assert(used==8000000-k.fuel);
            }
            assert(exercise ? k.plan_runs>before : k.plan_runs==before);
        };
        // These are syntax trees, not assumed well-typed declarations.
        // Exercise capture, sharing at distinct depths and projection tags.
        for (unsigned n=1;n<=32;++n) for (unsigned j=0;j<64;++j) {
            auto build=[&](auto&& self,unsigned d,unsigned cut)->Id {
                if (!d) return var(rng()%(n+cut));
                auto x=self(self,d-1,cut);
                switch(rng()%6) {
                case 0:return k.make(Op::Let,base,x,self(self,d-1,cut+1));
                case 1:return k.make(Op::Lam,x,self(self,d-1,cut+1));
                case 2:return k.make(Op::Pi,x,self(self,d-1,cut+1));
                case 3:return k.make(Op::Proj,7,3,x);
                case 4:return k.apply(x,x);
                default:return k.apply(x,self(self,d-1,cut));
                }
            };
            Id u=build(build,6,0);
            Id root=k.apply(u,k.make(Op::Lam,base,u));
            for (unsigned i=0;i<5;++i) root=k.apply(root,var(i%n));
            verify(root,n,true);
            verify(root,n,false);
        }
        Id r=var(0);
        for (int i=0;i<16;++i) r=k.apply(r,var(0));
        verify(r,1,true);
        auto runs=k.plan_runs;
        args[0]=base;
        k.fuel=3;
        try { k.planned_open(r,std::span(args).first(1),4); assert(false); }
        catch (const Decline&) {}
        assert(k.plan_runs==runs);
        k.fuel=8000000;
        try { k.planned_open(r,std::span(args).first(1),Kernel::max_depth-1); assert(false); }
        catch (const Decline&) {}
        assert(k.plan_runs==runs);
        k.spine_fuel_floor=100;
        k.fuel=103;
        try { k.planned_open(r,std::span(args).first(1),4); assert(false); }
        catch (const Kernel::SpineSearchLimit&) {}
        assert(k.plan_runs==runs && k.fuel==100);
        k.spine_fuel_floor=0;
        k.fuel=8000000;
        // No truncation of indices above the register window, or of
        // residual binders when given fewer values than the root needs.
        std::array<Id,33> extra{};
        extra.fill(base);
        extra.front()=k.make(Op::Nat,41);
        Id high=k.apply(r,var(32));
        for (int i=0;i<2;++i) {
            assert(k.terms[k.planned_open(high,extra,1)].b==extra.front());
            auto v=k.planned_open(high,std::span(args).first(1),1);
            auto b=k.terms[k.terms[v].b];
            assert(b.op==Op::Bound && b.a==31);
        }
        assert(k.plan_runs==runs);
        Id tall=r;
        for (int j=0;j<130;++j) tall=k.apply(tall,var(0));
        for (int i=0;i<3;++i) {
            Id result=k.planned_open(tall,std::span(args).first(1),4);
            assert(k.terms[result].b==base);
        }
        assert(k.plan_runs==runs);
        k.end_declaration(saved);
        // Use the same numeric ID for two different expression shapes.
        Id recycled=missing;
        for (int i=0;i<2;++i) {
            saved=k.begin_declaration({});
            Id x=var(0);
            for (int j=0;j<9;++j) x=i ? k.apply(base,x) : k.apply(x,base);
            if (!i) recycled=x;
            assert(x==recycled);
            auto n=k.plan_runs;
            verify(x,1,true);
            assert(k.plan_runs==n+3);
            k.end_declaration(saved);
        }
        saved=k.begin_declaration({});
        k.fuel=8000000;
        // Force both the compiler's stamp wrap and code-pool eviction.
        k.program.resize(Kernel::pool_limit);
        k.compile_stamp=~Id{0};
        Id fresh=var(0);
        for (int i=0;i<12;++i) fresh=k.apply(fresh,k.make(Op::Lam,base,var(1)));
        verify(fresh,1,true);
        assert(k.compile_stamp==1 && k.program.size()<Kernel::max_emit);
        k.end_declaration(saved);
        std::cout<<"OK compiled="<<k.compiled<<" runs="<<k.plan_runs<<"\n";
    }
};
}
int main(){ arena::BatchCallTests::run(*std::make_unique<arena::Kernel>()); }
