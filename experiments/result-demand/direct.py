"""Run after reuse.py. Compare a spine by reading argument IDs backwards.
Do not enter a lambda/Pi or look through a universe substitution.
"""
from pathlib import Path
p=Path("kernel.hpp")
s=p.read_text()
def change(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s=s.replace(a,b)
change('    void check_body(const Decl& declaration){', r'''    bool direct_domain(Id raw,Id actual,const Id* end,size_t size,unsigned& fuel) const {
        for(;;){
            const auto l=terms[raw];
            if(!l.loose) return raw==actual;
            if(l.op==Op::Bound) return l.a<size && end[-1-int(l.a)]==actual;
            if(!fuel || l.op!=Op::App) return false;
            const auto r=terms[actual];
            if(r.op!=Op::App) return false;
            --fuel;
            if(!direct_domain(l.b,r.b,end,size,fuel)) return false;
            raw=l.a;
            actual=r.a;
        }
    }
    void check_body(const Decl& declaration){''')
change('((domain.loose && applied) || (domain.polymorphic && delayed))',
       'domain.op==Op::App && domain.loose && domain.loose<=applied && !(domain.polymorphic && delayed)')
i=s.index('                Fuel budget{128};')
j=s.index('                if(!ok) check_types',i)
s=s[:i]+'''                unsigned budget=32;
                bool ok=!spine_expired && direct_domain(binder.a,actual,arguments.data()+applied,applied,budget);
                steps_taken+=32-budget;
                exhausted+=!budget && !ok;
'''+s[j:]
p.write_text(s)
