// Linux x86-64. Test entry points directly, independently of parser/retry policy.
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <pthread.h>
#include <sys/mman.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <memory>

namespace arena {
struct BatchCallTests {
    static constexpr size_t size = 8u<<20;
    struct Case { int mode; unsigned count; bool declined=false; };
    static void require(bool ok){ if (!ok) std::abort(); }
    static void run(Kernel& k, Case& test){
        // Build two separate, structurally identical Pi towers as input.
        Id type=k.make(Op::Sort,0);
        Id left=type,right=type,fnType=type;
        for(unsigned i=0;i<test.count;++i){
            left=k.make(Op::Pi,type,left);
            right=k.make(Op::Pi,type,right);
            fnType=k.make(Op::Pi,type,fnType);
        }
        auto saved=k.begin_declaration({});
        k.fuel=8000000;
        Id f=k.local(k.make(Op::Pi,type,type)), p=k.local(type);
        Id x=test.mode==0?p:k.local(fnType);
        for(unsigned i=0;i<test.count;++i) x=test.mode==0?k.apply(f,x):k.apply(x,p);
        try {
            switch(test.mode){
            case 0: require(k.infer(x,0)==type); break;
            case 1: require(k.whnf(x,0,true)==x); break;
            case 2: require(k.compare(left,right,0,false,false)); break;
            }
        } catch(const Decline& e){
            require(std::strcmp(e.what(),"kernel recursion depth limit")==0);
            test.declined=true;
        }
        k.end_declaration(saved);
    }
    static void* worker(void* user){
        auto k=std::make_unique<Kernel>();
        run(*k,*static_cast<Case*>(user));
        return nullptr;
    }
    static void probe(int mode,unsigned n,bool limit){
        Case test{mode,n};
        const size_t page=sysconf(_SC_PAGESIZE);
        const size_t bytes=size+page*2;
        auto map=static_cast<unsigned char*>(mmap(nullptr,bytes,PROT_NONE,MAP_PRIVATE|MAP_ANONYMOUS,-1,0));
        require(map!=MAP_FAILED);
        auto low=map+page;
        require(mprotect(low,size,PROT_READ|PROT_WRITE)==0);
        std::memset(low,0xa5,size);
        pthread_attr_t a;
        pthread_t t;
        require(!pthread_attr_init(&a));
        require(!pthread_attr_setstack(&a,low,size));
        observed_depth=0;
        require(!pthread_create(&t,&a,worker,&test));
        require(!pthread_join(t,nullptr));
        require(!pthread_attr_destroy(&a));
        size_t margin=0;
        while(margin<size && low[margin]==0xa5) ++margin;
        constexpr const char* names[]={"infer","whnf","compare"};
        std::printf("%s\t%u\t%s\t%u\t%s\t%zu\t%zu\n",
            names[mode],n,
            test.declined?"depth-limit":"ok",observed_depth,Kernel::work_names[observed_kind],
            size-margin,margin);
        std::fflush(stdout);
        require(!munmap(map,bytes));
        require(limit==test.declined && (!limit || observed_depth==Kernel::max_depth));
        if(n>100 && !limit) require(observed_depth>=Kernel::max_depth-2);
    }
};
}

int main(){
    std::puts("entry\tnesting\tresult\tdepth\tdeepest_step\ttouched_bytes\tuntouched_bytes");
    for(int i=0;i<3;++i){
        arena::BatchCallTests::probe(i,100,false);
        arena::BatchCallTests::probe(i,i==0?511:1024,false);
        arena::BatchCallTests::probe(i,i==0?512:1025,true);
        arena::BatchCallTests::probe(i,1500,true);
    }
}
