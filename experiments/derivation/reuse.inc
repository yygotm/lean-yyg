// Additional members of ContextCore. IDs are allocated monotonically until
// the next bank reset. A stale key is never sufficient to reuse a derivation.
struct Ticket { U bank=0,owner=0; V request{},answer{}; };
struct Vars { U key=0,bits=0; bool valid=false; };
struct NameMap { U bank=0, id=0; };
struct Alias { U bank=0, ordinal=0, id=0; };
std::array<Ticket,65536> certificates{};
std::array<Vars,32768> programs{};
std::array<NameMap,4096> by_names{};
std::array<Alias,8192> by_local{};
std::vector<unsigned char> committed;
std::vector<U> names;
U bank=0, ordinal=0;
public:
uint64_t across=0, changed=0, consult=0, operations=0, derived=0, resets=0;

private:
void prepare() {
    if(!bank || committed.size()>=65536 || bindings.size()+locals.size()+
          actual.size()+universe.size()+mappings.size()>1048576) {
        if(++bank==0) {
            certificates.fill({}); by_names.fill({}); by_local.fill({});
            uslots.fill({});levels.fill({}); bank=1;
        }
        ++resets;
        interned.clear();
        committed.assign(1,0);
        bindings.assign(1,Binding{{},0});
        locals.clear();actual.clear();names.clear();
        mappings.assign(1,Inst{0,0});
        universe.assign(1,Univ{LevelKind::Zero,0,0});
    }
    ordinal=0;
    across=changed=consult=operations=derived=0;
    committed.push_back(0);
    stack.clear();
}

// Intern a complete ordered name -> universe assignment, never a pointer to
// a declaration. Zero is reserved for a genuinely empty assignment.
U freeze(const Decl& d,U start) {
    U n=U(d.params.size());
    if(!n) return 0;
    U h=n;
    for(U i=0;i<n;++i) h=(h*65599u+d.params[i])*16777619u+actual[start+i];
    auto& slot=by_names[(h^(h>>16))&4095];
    if(slot.bank==bank) {
        auto prev=mappings[slot.id];
        if(prev.count==n && std::equal(d.params.begin(),d.params.end(),names.begin()+prev.start)
            && std::equal(actual.begin()+start,actual.end(),actual.begin()+prev.start)) {
            actual.resize(start);
            return slot.id;
        }
    }
    names.insert(names.end(),d.params.begin(),d.params.end());
    slot={bank,U(mappings.size())};
    mappings.push_back({start,n});
    return slot.id;
}

// A binder's ordinal is unique within an attempt, including sibling
// branches. Cross-attempt reuse requires an identical domain as well.
V parameter(V dom) {
    U at=++ordinal;
    auto& slot=by_local[(at*131u+dom.id*97u+dom.ctx+dom.us*19u)&8191];
    if(slot.bank==bank && slot.ordinal==at && locals[slot.id]==dom)
        return {local,slot.id,0};
    slot={bank,at,U(locals.size())};
    locals.push_back(dom);
    return {local,slot.id,0};
}

// Compile a 32-position verification program on conflict, never on a
// compulsory miss. A 1 compares that slot, a 0 advances without comparing.
// Unknowns bail out to ordinary inference rather than truncating a program.
bool compile(U id,U& bits,U depth,U& left) {
    auto e=in.terms[id];
    if(!e.loose) { bits=0;return true; }
    if(e.loose>32 || depth>=48 || !left) return false;
    auto& code=programs[(id*2654435761u)>>17];
    if(code.valid && code.key==id) {bits=code.bits;return true;}
    --left; ++operations;
    U a=0,b=0,c=0;
    auto visit=[&](U child,U& dest) {return compile(child,dest,depth+1,left);};
    switch(e.op) {
        case Op::Bound:
            if(e.a>=32) return false;
            bits=1u<<e.a;
            break;
        case Op::App:
            if(!visit(e.a,a)||!visit(e.b,b)) return false;
            bits=a|b;
            break;
        case Op::Lam: case Op::Pi:
            if(!visit(e.a,a)||!visit(e.b,b)) return false;
            bits=a|(b>>1);
            break;
        case Op::Let:
            if(!visit(e.a,a)||!visit(e.b,b)||!visit(e.c,c)) return false;
            bits=a|b|(c>>1);
            break;
        case Op::Proj:
            if(!visit(e.c,c)) return false;
            bits=c;
            break;
        default:return false;
    }
    code={id,bits,true};
    return true;
}

bool consistent(U id,U x,U y) {
    ++consult;
    U bits=0,left=96;
    if(!compile(id,bits,0,left)) return false;
    while(bits && x!=y) {
        if(!x||!y) return false;
        auto q=bindings[x], r=bindings[y];
        if((bits&1) && q.value!=r.value) return false;
        bits>>=1; x=q.parent; y=r.parent;
    }
    return true;
}

Ticket& ticket(V v) {
    return certificates[((v.id*2654435761u+v.us*239u)>>16)];
}
bool obtain(V v,V& answer) {
    auto& t=ticket(v);
    if(t.bank!=bank || t.request.id!=v.id || t.request.us!=v.us) return false;
    bool past=t.owner+1!=committed.size();
    if(past && !committed[t.owner]) return false;
    if(t.request.ctx!=v.ctx) {
        if(!consistent(v.id,t.request.ctx,v.ctx)) return false;
        ++changed;
    }
    if(past) ++across;
    ++derived;
    answer=t.answer;
    return true;
}
void give(V v,V answer) {
    ticket(v)={bank,U(committed.size()-1),v,answer};
}
