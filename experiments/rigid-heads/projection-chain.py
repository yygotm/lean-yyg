"""Optional experiment. Follow definition aliases only under delta projection."""
from pathlib import Path

for filename in ("kernel.hpp", "inductive.hpp"):
    p = Path(filename)
    s = p.read_text()
    old = "Id project_definition_field(Id major," if filename=="kernel.hpp" else "Id Kernel::project_definition_field(Id major,"
    assert s.count(old)==1
    s = s.replace(old,old.replace("Id major,", "Id major, Id& next,"))
    if filename=="inductive.hpp":
        call = """        Id field = project_definition_field(projection.c, s, projection.b, depth + 1);
        if (field != missing) return field;"""
        assert s.count(call)==1
        s = s.replace(call, """        // Keep the original major for ordinary WHNF on any miss.
        Id major = projection.c;
        for (unsigned n=0; n<16; ++n) {
            Id next = missing;
            Id field = project_definition_field(major, next, s, projection.b, depth+1);
            if (field!=missing) return field;
            if (next==missing || spine_expired || cancel_whnf) break;
            major=next;
        }""")
        guard = "    if (constructor.op != Op::Const || constructor.a != structure.ctor) return missing;"
        assert s.count(guard)==1
        s = s.replace(guard, """    if (constructor.op != Op::Const) return missing;
    if (constructor.a != structure.ctor) {
        if (spine_expired || cancel_whnf || certified_numeric_head(head) ||
            certified_numeric_head(constructor) ||
            (hold_predicate_projections && held_predicate_projection(*definition))) return missing;
        auto* target=env.find(constructor.a);
        if (!target || target->kind!=DeclKind::Def || target->params.size()!=constructor.c ||
            (hold_predicate_projections && held_predicate_projection(*target))) return missing;
        step(depth,Work::Whnf);
        delta_event(head);
        std::reverse(args.begin(),args.begin()+count);
        Id value=instantiate(body,definition->params,head.b,depth+1);
        next=count ? open_many(value,std::span(args).first(count),depth+1) : value;
        return missing;
    }""")
    p.write_text(s)
