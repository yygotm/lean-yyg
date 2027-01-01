// Walk a chain of *checked* projection bodies. Preserve the raw field
// before opening any lambda-bound arguments. No persistent cache.
Id select_path(const Structure& outer, Id field, Expr first, Id major, unsigned depth) {
    struct Want { const Structure* s; Id index; };
    Want pending[12]={{&outer,field}};
    unsigned n=1;
    Id inputs[32];
    unsigned used=0;
    for (;;) {
        if (n==std::size(pending) || spine_expired) return missing;
        auto it=structures.find(first.a);
        if (it==structures.end() || first.b>=it->second.fields) return missing;
        pending[n++]={&it->second,first.b};
        auto e=terms[major];
        auto head=e.op==Op::App?terms[e.c]:e;
        if (head.op!=Op::Const) return missing;
        const auto* d=env.find(head.a);
        if (!d || d->kind!=DeclKind::Def || d->params.size()!=head.c) return missing;
        Id body=d->value;
        used=0;
        for(Id i=major;terms[i].op==Op::App;i=terms[i].a) {
            if (used==std::size(inputs) || terms[body].op!=Op::Lam) return missing;
            step(depth,Work::Beta);
            if(spine_expired) return missing;
            inputs[used++]=terms[i].b;
            body=terms[body].b;
        }
        auto raw=terms[body];
        if(raw.op==Op::Proj && terms[raw.c].op==Op::Bound){
            auto idx=terms[raw.c].a;
            if(idx>=used) return missing;
            major=inputs[idx];
            first=raw;
            continue;
        }
        while(n){
            auto [s,index]=pending[--n];
            auto ctor=terms[body];
            if(ctor.op!=Op::App) return missing;
            auto root=terms[ctor.c];
            if(root.op!=Op::Const || root.a!=s->ctor) return missing;
            Id pos=0, selected=missing;
            for(Id i=body;terms[i].op==Op::App;i=terms[i].a){
                step(depth);
                if(spine_expired) return missing;
                if(pos==s->fields-1-index) selected=terms[i].b;
                ++pos;
            }
            if(pos!=s->parameters+s->fields || selected==missing) return missing;
            body=selected;
        }
        ++path_hits;
        delta_event(head);
        if(terms[body].op==Op::Bound && terms[body].a<used) return inputs[terms[body].a];
        body=instantiate(body,d->params,head.b,depth+1);
        std::reverse(inputs,inputs+used);
        return used?open_many(body,std::span(inputs).first(used),depth+1):body;
    }
}
