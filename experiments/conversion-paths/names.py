"""Replace the recursive name search with a work list scoped to one query."""
from pathlib import Path
p=Path("inductive.hpp")
s=p.read_text()
i=s.index('inline bool Kernel::mentions(Id id, Id name, unsigned depth) {')
j=s.index('inline bool Kernel::same_shape',i)
assert s.count('mentions(')==8 and s.count('mentions(expression, groups[i].type.name, 0)')==1
p.write_text(s[:i]+'''inline bool Kernel::mentions(Id id, Id name, unsigned depth) {
    // An occurrence is syntactic: changing binder depth does not rename a
    // constant or a projection. No visited state escapes this query.
    std::vector<Id> todo{id};
    std::unordered_set<Id> seen;
    while (!todo.empty()) {
        Id term=todo.back();
        todo.pop_back();
        if (!seen.insert(term).second) continue;
        step(depth);
        auto e=terms[term];
        switch (e.op) {
        case Op::Const:
            if (e.a==name) return true;
            break;
        case Op::Let:
            todo.push_back(e.c);
            [[fallthrough]];
        case Op::App: case Op::Lam: case Op::Pi:
            todo.push_back(e.b);
            todo.push_back(e.a);
            break;
        case Op::Proj:
            if (e.a==name) return true;
            todo.push_back(e.c);
            break;
        default: break;
        }
    }
    return false;
}

'''+s[j:])
