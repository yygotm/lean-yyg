"""Instrument the paired experiment. Only universe equality may refine same_shape."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
for rhs in ('wanted','expected'):
    expr=f'!same_shape(actual,{rhs},depth+1)'
    assert s.count(expr)==1
    s=s.replace(expr,f'!confirmed(actual,{rhs},depth+1)')
s=s.replace('    struct ParentGoal {',r'''    uint64_t normalized=0;
    bool shape_levels(Id a,Id b,unsigned depth){
        if(a==b) return true;
        step(depth);
        auto l=terms[a],r=terms[b];
        if(l.op!=r.op) return false;
        auto universe=[&](Id x,Id y){
            validate_level(x,depth+1);
            validate_level(y,depth+1);
            return level_equal(x,y);
        };
        switch(l.op){
        case Op::Sort: return universe(l.a,r.a);
        case Op::Const:
            if(l.a!=r.a || l.c!=r.c) return false;
            for(Id i=0;i<l.c;++i)
                if(!universe(arguments[l.b+i],arguments[r.b+i])) return false;
            return true;
        case Op::Pi: case Op::Lam: case Op::App:
            return shape_levels(l.a,r.a,depth+1)&&shape_levels(l.b,r.b,depth+1);
        case Op::Proj: return l.a==r.a && l.b==r.b && shape_levels(l.c,r.c,depth+1);
        default: return same_shape(a,b,depth);
        }
    }
    bool confirmed(Id a,Id b,unsigned depth){
        if(same_shape(a,b,depth)) return true;
        ++normalized;
        return shape_levels(a,b,depth);
    }
    struct ParentGoal {''')
s=s.replace('        std::cerr<<"paired "',r'''        std::cerr<<"normalized "<<normalized<<'\n';
        std::cerr<<"paired "''')
p.write_text(s)
