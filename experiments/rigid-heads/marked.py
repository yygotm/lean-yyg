"""Precompute neutral head modes, scoped to actual declaration lifetime."""
from pathlib import Path
p=Path("kernel.hpp")
s=p.read_text()
def edit(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)

edit('        env.emplace(name, std::move(declaration));',
     '        env.emplace(name, std::move(declaration), neutral_candidate(name));')
edit('    class Environment {\n    public:','''    // Exclude special primitives even before their shape is certified.
    bool neutral_candidate(Id n) const {
        return n!=out_param && n!=semi_out_param && n!=opt_param && n!=auto_param &&
            n!=nat_add && n!=nat_mul && n!=nat_pow && n!=nat_beq && n!=nat_ble &&
            n!=nat_sub && n!=nat_shift_left && n!=nat_shift_right && n!=nat_div &&
            n!=nat_mod_core && n!=quot_names[2] && n!=quot_names[3];
    }
    class Environment {
        // 0 = no shortcut, otherwise arity in the high bits and
        // 1 = no delta only, 2 = either mode. No term IDs are retained.
        std::vector<Id> normal;
    public:
        bool neutral(Expr head,bool delta) const {
            if (head.op==Op::Local) return true;
            if (head.op!=Op::Const || head.a>=normal.size()) return false;
            Id n=normal[head.a];
            return (n>>2)==head.c && (n&3u)>static_cast<Id>(delta);
        }''')
edit('                index[declarations.back().name] = missing;',
     '''                normal[declarations.back().name]=0;
                index[declarations.back().name] = missing;''')
edit('        void emplace(Id name, Decl declaration) {',
     '''        void emplace(Id name, Decl declaration, bool ordinary=false) {
            if (name>=normal.size()) normal.resize(static_cast<size_t>(name)+1);
            normal[name]=0;
            if (ordinary && declaration.params.size()<=(missing>>2))
                normal[name]=(static_cast<Id>(declaration.params.size())<<2) |
                             (declaration.kind==DeclKind::Def ? 1u : 2u);''')
i=s.index('    bool fixed_application(')
j=s.index('    Id whnf(',i)
s=s[:i]+'''    bool fixed_application(Id id, bool delta) const {
        auto head=terms[terms[id].c];
        bool skip=env.neutral(head,delta);
#ifdef CHECK_RIGID
        auto key=classify(head);
        if (skip && !(rigid(key) || (!delta && key==HeadKey::Definition))) std::abort();
#endif
        return skip;
    }
'''+s[j:]
p.write_text(s)
p=Path('inductive.hpp')
s=p.read_text()
for k in ['member.type','ctor.decl']:
    edit(f'env.emplace({k}.name, {k});',
         f'env.emplace({k}.name, {k}, neutral_candidate({k}.name));')
# Quotients, ordinary and auxiliary recursors deliberately keep the default.
p.write_text(s)
