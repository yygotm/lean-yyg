// Internal syntactic occurrence tests, independent of how declarations are checked.
#define SCOPECHECK_TEST_BATCH_CALLS
#include "literals.hpp"
#include <memory>
#include <iostream>

namespace arena {
struct BatchCallTests {
    static void check(bool ok){if(!ok) std::abort();}
    static void run(Kernel& k) {
        Id leaf=k.make(Op::Const,17),other=k.make(Op::Const,21);
        Id shared=leaf;
        for(int i=0;i<42;++i) shared=k.make(Op::App,shared,shared);
        Id projection=k.make(Op::Proj,27,1,shared);
        Id root=k.make(Op::Let,shared,projection,k.make(Op::Lam,shared,k.make(Op::Pi,shared,other)));
        auto saved=k.begin_declaration({});
        k.fuel=1000;
        check(!k.mentions(root,19,0));
        std::cout<<"absent work="<<1000-k.fuel<<"\n";
        check(k.mentions(root,21,0)); // right branch after a shared non-occurrence
        check(k.mentions(root,27,0));
        check(k.mentions(projection,17,0));
        check(!k.mentions(leaf,27,0));
        check(k.mentions(k.make(Op::Let,leaf,other,leaf),21,0));
        bool stopped=false;
        k.fuel=3;
        try { (void)k.mentions(root,19,0); }
        catch(const Decline& ex){stopped=std::string_view(ex.what())=="kernel work limit";}
        check(stopped);
        k.fuel=1000;
        check(k.mentions(root,21,0));
        k.end_declaration(saved);

        // Reusing an ID after rollback must not reuse the earlier answer.
        Id id=0;
        for(Id name:{29u,31u}){
            saved=k.begin_declaration({});
            Id cur=k.make(Op::Const,name);
            if(id) check(cur==id);
            id=cur;
            check(k.mentions(cur,29,0)==(name==29));
            k.end_declaration(saved);
        }
        std::cout<<"DAG checks passed\n";
    }
};
}
int main(){arena::BatchCallTests::run(*std::make_unique<arena::Kernel>());}
