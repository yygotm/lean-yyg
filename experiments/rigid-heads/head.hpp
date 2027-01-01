enum class HeadKey : unsigned {
    Local, Axiom, Thm, Opaque, Definition, Annotation, Recursor, Quotient, Arithmetic,
    Unknown, Projection, Lambda, Other, Count
};
static constexpr std::array head_labels{
    "local","axiom","thm","opaque","definition","annotation","recursor","quotient",
    "arithmetic","unknown","projection","lambda","other"
};
HeadKey classify(Expr h)const{
    if(h.op==Op::Local) return HeadKey::Local;
    if(h.op==Op::Proj) return HeadKey::Projection;
    if(h.op==Op::Lam) return HeadKey::Lambda;
    if(h.op!=Op::Const) return HeadKey::Other;
    auto decl=env.find(h.a);
    if(!decl || decl->params.size()!=h.c) return HeadKey::Unknown;
    if(recursors.contains(h.a)) return HeadKey::Recursor;
    if(h.a==quot_names[2] || h.a==quot_names[3]) return HeadKey::Quotient;
    if(certified_numeric_head(h)) return HeadKey::Arithmetic;
    if(h.a==out_param || h.a==semi_out_param || h.a==opt_param || h.a==auto_param)
        return HeadKey::Annotation;
    switch(decl->kind){
        case DeclKind::Def: return HeadKey::Definition;
        case DeclKind::Thm: return HeadKey::Thm;
        case DeclKind::Axiom: return HeadKey::Axiom;
        default: return HeadKey::Opaque;
    }
}
static bool rigid(HeadKey h){return h<=HeadKey::Opaque;}
