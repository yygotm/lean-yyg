"""Run after expect.py and reuse.py. Direct parent-child checking.
A successful direct match is never published as a concrete type.
"""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def change(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)

change('    Id infer_application_telescope(Id id, unsigned depth) {', r'''    struct ParentGoal {
        Form domain;
        bool proved=false;
    };
    uint64_t pairs=0, pair_hits=0, pair_steps=0;
    Id infer_application_telescope(Id id, unsigned depth, ParentGoal* parent=nullptr) {''')
change('        std::cerr<<"domain "', r'''        std::cerr<<"paired "<<pairs<<' '<<pair_hits<<' '<<pair_steps<<'\n';
        std::cerr<<"domain "''')
change('        if (count < 3) return missing;', '''        if (count < 3) return missing;
        if(parent){
            record_deep_inference(id,depth);
            step(depth,Work::Infer);
        }''')
change('                Id actual=infer(argument,depth+2);',r'''                Id actual=missing;
                auto a=terms[argument];
                if(batch_infer_application && memoize_inference && !collect_closed_input_types &&
                   !a.loose && a.op==Op::App && terms[a.a].op==Op::App &&
                   terms[terms[a.a].a].op==Op::App) {
                    auto& slot=inference_cache[(argument*2654435761u)>>inference_shift];
                    if(slot.epoch!=epoch || slot.term!=argument) {
                        ParentGoal goal{{binder.a,std::span(arguments).first(applied),delayed,fn.b}};
                        actual=infer_application_telescope(argument,depth+2,&goal);
                        if(goal.proved) {
#ifdef DOMAIN_ORACLE
                            Id wanted=materialize(binder.a);
                            if(actual==missing || !same_shape(actual,wanted,depth+1)) std::abort();
#endif
                            arguments[applied++]=argument;
                            cursor_type=binder.b;
                            continue;
                        }
                        if(actual!=missing && !spine_expired) slot={epoch,argument,actual};
                    }
                }
                if(actual==missing) actual=infer(argument,depth+2);''')
change('        return materialize(cursor_type);', r'''        if(parent && !spine_expired) {
            ++pairs;
            Fuel budget{128};
            parent->proved=match_form({cursor_type,std::span(arguments).first(applied),delayed,fn.b},
                                      parent->domain,0,0,budget);
            pair_steps+=128-budget.left;
            if(parent->proved) {
                ++pair_hits;
#ifndef DOMAIN_ORACLE
                return missing;
#endif
            }
        }
        return materialize(cursor_type);''')
p.write_text(s)
