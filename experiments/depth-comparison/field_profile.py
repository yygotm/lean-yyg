"""Measure the work spent in outermost projection requests with the actual evaluator."""
from pathlib import Path
kernel=Path("kernel.hpp")
s=kernel.read_text()
def change(a,b):
    global s
    assert s.count(a)==1, a
    s=s.replace(a,b)
change('    Id project(Expr projection, unsigned depth, bool delta);','''
    struct ProjectionCost { uint64_t calls=0,work=0,created=0; };
    ProjectionCost projections[2][8][3]{};
    bool in_projection=false;
    Id project(Expr projection, unsigned depth, bool delta);
    Id project_measured(Expr projection, unsigned depth, bool delta);
    void show_projections() const {
        for(int d=0;d<2;++d) for(int i=0;i<8;++i) for(int j=0;j<3;++j){
            auto c=projections[d][i][j];
            if(c.calls) std::cerr<<"field "<<d<<' '<<i<<' '<<j<<' '<<c.calls<<' '<<c.work<<' '<<c.created<<'\\n';
        }
    }''')
change('void finish() const {','void finish() const { show_projections();')
kernel.write_text(s)
p=Path('inductive.hpp')
s=p.read_text()
change('inline Id Kernel::project(Expr projection, unsigned depth, bool delta) {', '''
inline Id Kernel::project(Expr projection, unsigned depth, bool delta) {
    if(in_projection) return project_measured(projection,depth,delta);
    in_projection=true;
    unsigned tag=0;
    auto e=terms[projection.c];
    auto head=e.op==Op::App?terms[e.c]:e;
    if(head.op==Op::Proj) tag=1;
    if(head.op==Op::Const){
        auto d=env.find(head.a);
        if(d && d->kind==DeclKind::Def){
            auto body=terms[d->value];
            while(body.op==Op::Lam) body=terms[body.b];
            auto out=body.op==Op::App?terms[body.c]:body;
            if(out.op==Op::Proj) tag=terms[out.c].op==Op::Bound?2:3;
            else if(out.op==Op::Const){
                auto next=env.find(out.a);
                tag=next && next->kind==DeclKind::Def ? 4 : 5;
            }else tag=6;
        }else tag=7;
    }
    auto before=fuel,sz=Id(terms.size());
    auto account=[&](int outcome){
        auto& c=projections[delta][tag][outcome];
        ++c.calls;
        if(fuel>before || terms.size()<sz) std::abort();
        c.work+=before-fuel;
        c.created+=terms.size()-sz;
        in_projection=false;
    };
    try {
        Id result=project_measured(projection,depth,delta);
        account(result!=missing);
        return result;
    } catch(...){ account(2); throw; }
}
inline Id Kernel::project_measured(Expr projection, unsigned depth, bool delta) {''')
p.write_text(s)
