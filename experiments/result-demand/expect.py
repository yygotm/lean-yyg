"""Experiment only. Insert an expected-domain comparison in a fresh source tree."""
from pathlib import Path
p=Path("kernel.hpp")
s=p.read_text()

def replace(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)

at='    void check_body(const Decl& declaration) {'
replace(at,'''#include "form.hpp"
    uint64_t requests=0, domain_hits=0, steps_taken=0, exhausted=0, repeated=0;
    bool fast_domain=false, probed=false;
    void check_body(const Decl& declaration){
        if(!batch_binders || !batch_checked_application || first_failure!=AttemptFailure::Count ||
           defer_closed_whnf || defer_scoped_whnf || iterative_application || scoped_input_typing)
            return original_check_body(declaration);
        probed=false;
        fast_domain=true;
        struct Exit {bool& b; ~Exit(){b=false;}} reset{fast_domain};
        try {return original_check_body(declaration);}
        catch(const Decline&){if(!probed) throw;}
        catch(const Invalid&){if(!probed) throw;}
        fast_domain=false;
        ++repeated;
        first_failure=AttemptFailure::Count;
        original_check_body(declaration);
    }
    void original_check_body(const Decl& declaration) {''')
replace('    void finish() const {',r'''    void finish() const {
        std::cerr<<"domain "<<requests<<' '<<domain_hits<<' '<<steps_taken<<' '<<exhausted<<' '<<repeated<<'\n';''')
replace('            check_type(argument, materialize(binder.a), depth + 1);',r'''            auto domain=terms[binder.a];
            if(fast_domain && testing_body && !spine_fuel_floor && !spine_expired &&
               terms[argument].op!=Op::Lam &&
               ((domain.loose && applied) || (domain.polymorphic && delayed))) {
                probed=true;
                Id actual=infer(argument,depth+2);
                ++requests;
                Fuel budget{128};
                bool ok=!spine_expired && match_form({binder.a,std::span(arguments).first(applied),delayed,fn.b},
                                                     {actual,{},nullptr,0},0,0,budget);
                steps_taken+=128-budget.left;
                exhausted+=budget.exhausted;
                if(!ok) check_types(actual,materialize(binder.a),depth+1);
                else {
                    ++domain_hits;
#ifdef DOMAIN_ORACLE
                    Id expected=materialize(binder.a);
                    if(!same_shape(actual,expected,depth+1)) std::abort();
#endif
                }
            } else check_type(argument, materialize(binder.a), depth + 1);''')
p.write_text(s)
