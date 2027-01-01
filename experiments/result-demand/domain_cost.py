"""Run after observe.py. Keep all decisions and materializations of the control.
Measure the domains that the one-sided matcher would avoid on its original path.
"""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def change(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s=s.replace(a,b)

change('#include "observe.hpp"','#include "observe.hpp"\n    ValueCost domains, skipped_domains;')
change('        show_demand();', '''        show_demand();
        domains.print("candidates");
        skipped_domains.print("hits");''')
change('        check_types(infer(term, depth + 1), expected, depth);', '''        Id inferred=infer(term,depth+1);
        if(target && target->term==term && target->depth==depth+1 && testing_body &&
           !spine_expired && !spine_fuel_floor && batch_binders && batch_checked_application &&
           first_failure==AttemptFailure::Count && !defer_closed_whnf && !defer_scoped_whnf &&
           !iterative_application && !scoped_input_typing && terms[term].op!=Op::Lam) {
            const Form& goal=target->expected;
            auto e=terms[goal.body];
            if((e.loose && !goal.values.empty()) || (e.polymorphic && goal.owner)) {
                Fuel f{128};
                bool hit=match_form(goal,{inferred,{},nullptr,0},0,0,f);
                domains.add(0,0,target,128-f.left);
                if(hit) skipped_domains.add(0,0,target,128-f.left);
            }
        }
        check_types(inferred, expected, depth);''')
p.write_text(s)
