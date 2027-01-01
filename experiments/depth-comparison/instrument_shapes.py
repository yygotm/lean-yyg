"""Apply after instrument_costs.py, only to a private diagnostic build."""
from pathlib import Path
p = Path('kernel.hpp')
s = p.read_text()
def change(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s = s.replace(a,b)

# Retain the actual dual arena (including its pinned high side).
a = s.index('#ifdef SCOPECHECK_NODE_PROFILE\n// Diagnostic')
b = s.index('#define SCOPE_TERM_ROLE(role)',a)
c = s.index('class Kernel {')
profile = s[a:b].replace('std::vector<Expr>', 'DualArena<Expr,1u<<28,1u<<26>')
profile = profile[:profile.index('    struct Hash')] + r'''
    struct Root {
        Id a,b;
        size_t start,end;
        unsigned work,route,beta=0,iota=0,proj=0;
        std::vector<Id> delta;
    };
    std::vector<Root> roots;
    bool tracking=false;
    struct { void print(int) const {} } total;
    uint64_t input_line=0;
    size_t base=0;
    mutable std::vector<unsigned char> origin;
    void start(){ base=size(); origin.clear(); roots.clear(); tracking=false; }
    void watch(){
        tracking=true;
        origin.resize(size()-base);
    }
    void record(bool sub){
        if (!tracking) return;
        origin.push_back(sub);
        if (origin.size()!=size()-base) std::abort();
    }
    void touch(size_t i) const {
        if (tracking && role==Inspect && i>=base && i-base<origin.size() && origin[i-base])
            origin[i-base]=2;
    }
    Expr& operator[](size_t i){touch(i);return data_[i];}
    const Expr& operator[](size_t i) const {touch(i);return data_[i];}
    int64_t head(Id id) const {
        auto e=data_[id];
        if(e.op==Op::App) e=data_[e.c];
        return e.op==Op::Const ? int64_t(e.a) : -1-int64_t(e.op);
    }
    void finish(){
        tracking=false;
        for(auto& r:roots){
            if (r.route!=1 && r.route!=2) continue;
            size_t made=0,read=0;
            for(auto i=r.start;i<r.end;++i){
                made+=origin[i]!=0;
                read+=origin[i]==2;
            }
            std::cerr<<"shape "<<r.a<<' '<<r.b<<' '<<r.work<<' '<<head(r.a)<<' '<<head(r.b)
                     <<' '<<made<<' '<<read<<' '<<r.beta<<' '<<r.iota<<' '<<r.proj;
            for (auto id:r.delta) std::cerr<<' '<<id;
            std::cerr<<'\n';
        }
    }
};
#endif
'''
s=s[:a]+'#ifdef SCOPECHECK_NODE_PROFILE\n'+s[b:c]+profile+s[c:]
change('if (in_declaration) terms.origin.push_back(', 'if (in_declaration) terms.record(')
change('costs.begin(declaration,fuel);','costs.begin(declaration,fuel);\n        if(costs.selected) terms.watch();')
change('if (costs.root) ++costs.delta;', '''if (costs.root) {
            ++costs.delta;
            if(terms.tracking) terms.roots.back().delta.push_back(constant.a);
        }''')
change('if (costs.root && (work==Work::Beta', '''if(costs.root && terms.tracking){
            auto& r=terms.roots.back();
            r.beta+=work==Work::Beta;
            r.iota+=work==Work::Iota;
        }
        if (costs.root && (work==Work::Beta''')
change('if (profiling) ++profiling->projections;',
       'if(costs.root && terms.tracking) ++terms.roots.back().proj;\n                if (profiling) ++profiling->projections;')
p.write_text(s)

p=Path('costs.hpp')
s=p.read_text()
change('c.root=true;', '''c.root=true;
        if(c.selected) terms.roots.push_back({actual,expected,terms.origin.size(),0,0,0});''')
change('c.one.rows[cls].add(r);','''if(c.selected){
                auto& entry=terms.roots.back();
                entry.end=terms.origin.size();
                entry.work=r.work;
                entry.route=cls;
                if(entry.delta.size()!=r.opened) std::abort();
            }
            c.one.rows[cls].add(r);''')
p.write_text(s)
