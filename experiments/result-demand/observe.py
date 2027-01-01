"""Instrument ordinary type materialization without changing its outcome."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def change(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s=s.replace(a,b)
anchor='    Id infer_application_telescope(Id id, unsigned depth) {'
change(anchor, '#include "form.hpp"\n#include "observe.hpp"\n'+anchor)
change('    void finish() const {','    void finish() const {\n        show_demand();')
change('            check_type(argument, materialize(binder.a), depth + 1);','''            {
                auto before=terms.size();
                unsigned start=fuel;
                Id actual_domain=materialize(binder.a);
                Target t{argument,{binder.a,std::span(arguments).first(applied),delayed,fn.b},
                         depth+2,terms.size()-before,start-fuel};
                RestoreTarget restore{*this,target};
                target=&t;
                check_type(argument,actual_domain,depth+1);
            }''')
change('        return materialize(cursor_type);','''        auto before=terms.size();
        unsigned start=fuel;
        Id result=materialize(cursor_type);
        watch_result(id,result,{cursor_type,std::span(arguments).first(applied),delayed,fn.b},
                     depth,terms.size()-before,start-fuel);
        return result;''')
for at,idx,slot in [('if (measure_open_lengths) ++checked_verified_hits;','id','verified'),
                    ('cache_event(Cache::Infer, true, true);','id','slot'),
                    ('cursor_type = cached.type;','head','cached'),
                    ('type = slot.type;\n                        break;', 'cursor','slot')]:
    change(at,f'demand({idx},{slot}.type);\n            '+at)
change('        if (++epoch == 0) {','        if (++epoch == 0) {\n            watches.clear();')
p.write_text(s)
